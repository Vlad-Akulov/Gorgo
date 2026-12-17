// gorgo_client_bridge: a game client for the Godot front end. It speaks the
// game protocol to the server and JSON datagrams on loopback to Godot.
// Protocol: docs/bridge.md.
#include <chrono>
#include <memory>
#include <csignal>
#include <cstdlib>
#include <cstdio>
#include <cstring>
#include <string>
#include <thread>

#include "bridge_json.h"
#include "bridge_pocket.h"
#include "gorgo/net/udp_socket.h"

using namespace gorgo;
using namespace gorgo::game;
using Clock = std::chrono::steady_clock;

namespace {
volatile std::sig_atomic_t g_stop = 0;
void on_signal(int) { g_stop = 1; }

double seconds_since(Clock::time_point t0) { return std::chrono::duration<double>(Clock::now() - t0).count(); }

void usage() {
    std::fprintf(stderr, "usage: gorgo_client_bridge --server host:port [--faction sparta|thebes|argo|gods|merchants|odysseus|daedalus|spectator]  (omit it and Godot picks the seat with a hello message) [--listen-port 7101] [--godot-port 7102] [--name NAME] [--maps-dir maps]\n");
}
}  // namespace

int main(int argc, char** argv) {
    std::string server = "127.0.0.1:7000", name = "player";
    Faction faction = Faction::Sparta;
    bool have_faction = false;  // no --faction: the seat is chosen by Godot
    int listen_port = 7101, godot_port = 7102;
    std::string maps_dir = "maps";
    for (int i = 1; i < argc; ++i) {
        const std::string a = argv[i];
        auto next = [&]() -> const char* { return i + 1 < argc ? argv[++i] : (usage(), std::exit(2), nullptr); };
        if (a == "--server") server = next();
        else if (a == "--faction") {
            const std::string f = next();
            if (f == "sparta") faction = Faction::Sparta;
            else if (f == "thebes") faction = Faction::Thebes;
            else if (f == "argo") faction = Faction::Argo;
            else if (f == "gods") faction = Faction::Gods;
            else if (f == "merchants") faction = Faction::Merchants;
            else if (f == "spectator") faction = Faction::Spectator;
            else if (f == "odysseus") faction = Faction::Odysseus;
            else if (f == "daedalus") faction = Faction::Daedalus;
            else return usage(), 2;
            have_faction = true;
        } else if (a == "--listen-port") listen_port = std::atoi(next());
        else if (a == "--godot-port") godot_port = std::atoi(next());
        else if (a == "--name") name = next();
        else if (a == "--maps-dir") maps_dir = next();
        else return usage(), 2;
    }
    auto server_addr = net::Address::parse(server);
    if (!server_addr || listen_port < 1 || listen_port > 65535 || godot_port < 1 || godot_port > 65535) return usage(), 2;
    std::signal(SIGINT, on_signal);
    std::signal(SIGTERM, on_signal);

    std::string err;
    net::UdpSocket::Options net_opts;
    net_opts.dual_stack = false;
    auto net_sock = net::UdpSocket::open(net::Address::ipv4(0, 0, 0, 0, 0), net_opts, &err);
    if (!net_sock) return std::fprintf(stderr, "cannot open network socket: %s\n", err.c_str()), 1;
    auto local_sock = net::UdpSocket::open(net::Address::ipv4(127, 0, 0, 1, uint16_t(listen_port)), net_opts, &err);
    if (!local_sock) return std::fprintf(stderr, "cannot listen on 127.0.0.1:%d: %s\n", listen_port, err.c_str()), 1;
    const net::Address godot = net::Address::ipv4(127, 0, 0, 1, uint16_t(godot_port));

    const auto t0 = Clock::now();
    std::unique_ptr<GameClient> client_ptr;
    auto start_client = [&](Faction f) {
        GameClientConfig cfg;
        cfg.faction = f;
        cfg.name = name;
        if (client_ptr) client_ptr->disconnect();
        client_ptr.reset();  // drops the old connection first (the server frees the seat on timeout)
        client_ptr = std::make_unique<GameClient>(*net_sock, cfg);
        client_ptr->connect(*server_addr, seconds_since(t0));
        faction = f;
        have_faction = true;
        std::fprintf(stderr, "bridge: joining as %s\n", to_string(f));
    };

    auto send_text = [&](const std::string& s) {
        if (s.size() < 60000) local_sock->send(godot, {reinterpret_cast<const uint8_t*>(s.data()), s.size()});
    };

    bool map_loaded = false, map_failed = false;
    uint32_t last_pred_seq = ~0u;
    HeroInput last_input;
    bool have_input = false, was_connected = false, sent_welcome = false;
    std::shared_ptr<const GameMap> surface_map;
    std::string maze_text;  // the Labyrinth message, built once per match
    double last_input_sent = 0, last_world = 0, last_status = -10;
    uint32_t last_tick = ~0u;
    std::optional<DenyReason> last_denied;
    std::optional<PocketArenaMsg> last_arena;
    std::vector<uint8_t> buf(2048);

    if (have_faction) start_client(faction);
    std::fprintf(stderr, "bridge: server %s as %s; Godot -> 127.0.0.1:%d, bridge listens on 127.0.0.1:%d\n", server.c_str(), have_faction ? to_string(faction) : "(seat chosen by Godot)", godot_port, listen_port);
    while (!g_stop) {
        const double now = seconds_since(t0);

        // From Godot.
        net::Address from;
        for (int n = 0; n < 256; ++n) {
            const int got = local_sock->receive(from, buf);
            if (got <= 0) break;
            if (from.to_string().rfind("127.0.0.1:", 0) != 0) continue;  // loopback only
            std::string error;
            auto j = Json::parse({reinterpret_cast<const char*>(buf.data()), size_t(got)}, &error);
            if (!j || !j->is_object()) continue;
            const Json* t = j->find("t");
            if (!t || !t->as_string()) continue;
            if (*t->as_string() == "hello") {  // {"t":"hello","faction":N}: join (or switch to) seat N
                auto fv = j->find("faction");
                const std::optional<double> num = fv ? fv->as_number() : std::nullopt;
                if (num && *num >= 1 && *num <= 8 && (!client_ptr || Faction(int(*num)) != faction)) {
                    start_client(Faction(int(*num)));
                    map_loaded = map_failed = false;
                    surface_map.reset();
                    maze_text.clear();
                    sent_welcome = was_connected = have_input = false;
                    last_tick = ~0u;
                    last_pred_seq = ~0u;
                    last_denied.reset();
                    last_arena.reset();
                    last_status = -10;
                }
                continue;
            }
            if (!client_ptr) continue;
            GameClient& client = *client_ptr;
            if (*t->as_string() == "input") {
                if (auto in = bridge::parse_input(*j)) {
                    last_input = *in;
                    have_input = true;
                    client.set_input(last_input);
                    last_input_sent = now;
                }
            } else if (*t->as_string() == "cmd") {
                if (auto c = bridge::parse_command(*j)) client.send_command(*c);
            } else if (*t->as_string() == "pocket_orders") {
                if (auto o = bridge::parse_pocket_orders(*j)) client.send_pocket_orders(*o);
            }
        }
        if (!client_ptr) {  // no seat yet: tell Godot we are here and waiting
            if (now - last_status >= 1.0) {
                send_text(bridge::status_json(false, std::nullopt));
                last_status = now;
            }
            std::this_thread::sleep_for(std::chrono::milliseconds(5));
            continue;
        }
        GameClient& client = *client_ptr;
        client.update(now);
        // Keep the hero moving if Godot is quiet (a stall must not drop the input stream).
        if (have_input && now - last_input_sent >= 0.016) {
            client.set_input(last_input);
            last_input_sent = now;
        }

        // The hero is predicted locally, which needs the map the server named.
        if (client.welcome() && !map_loaded && !map_failed) {
            std::string error;
            const std::string path = maps_dir + "/" + client.welcome()->map + ".json";
            if (auto m = GameMap::load_file(path, &error)) {
                surface_map = std::make_shared<const GameMap>(std::move(*m));
                client.set_map(surface_map);
                map_loaded = true;
            } else {
                std::fprintf(stderr, "bridge: cannot load %s (%s); hero prediction is off\n", path.c_str(), error.c_str());
                map_failed = true;
            }
        }
        if (!client.welcome()) map_loaded = map_failed = false, maze_text.clear();  // a new match may use another map

        // To Godot.
        const bool connected = client.connected() && client.welcome().has_value();
        if (client.welcome() && !sent_welcome) {
            send_text(bridge::welcome_json(*client.welcome()));
            if (maze_text.empty() && surface_map && client.welcome()->maze) maze_text = bridge::maze_json(*client.welcome(), *surface_map);
            if (!maze_text.empty()) send_text(maze_text);
            sent_welcome = true;
        }
        if (!client.welcome()) sent_welcome = false;
        if (connected != was_connected || client.denied() != last_denied || now - last_status >= 1.0) {
            send_text(bridge::status_json(connected, client.denied()));
            was_connected = connected;
            last_denied = client.denied();
            last_status = now;
            if (client.pocket_arena()) send_text(bridge::pocket_arena_json(*client.pocket_arena()));  // likewise
            sent_welcome = false;  // repeat the welcome with each status, so a Godot started later still gets it
        }
        const auto local = client.predicted_hero();
        const uint32_t pred_seq = local ? local->seq : 0;
        if (connected && (client.world().tick != last_tick || pred_seq != last_pred_seq) && now - last_world >= 1.0 / 60.0 - 0.001) {
            send_text(bridge::world_json(client.world(), local));
            last_tick = client.world().tick;
            last_pred_seq = pred_seq;
            last_world = now;
        }
        if (connected && client.pocket_arena() && client.pocket_arena() != last_arena) {
            last_arena = client.pocket_arena();
            send_text(bridge::pocket_arena_json(*last_arena));
        }
        for (const PocketStateMsg& st : client.take_pocket_states()) send_text(bridge::pocket_state_json(st));
        if (auto ev = client.take_events(); !ev.empty()) send_text(bridge::events_json(ev));
        for (CommandResult r : client.take_command_results()) send_text(bridge::cmd_result_json(r));

        std::this_thread::sleep_for(std::chrono::milliseconds(1));
    }
    return 0;
}
