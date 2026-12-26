// gorgo_client_bridge: a game client for the Godot front end. It speaks the
// game protocol to the server and JSON datagrams on loopback to Godot.
// Protocol: docs/bridge.md.
#include <chrono>
#include <cinttypes>
#include <memory>
#include <csignal>
#include <cstdlib>
#include <cstdio>
#include <cstring>
#include <string>
#include <thread>

#include "bridge_json.h"
#include "bridge_pocket.h"
#include "gorgo/game/mapgen.h"
#include "gorgo/net/nap.h"
#include "gorgo/net/hash.h"
#include "gorgo/net/udp_socket.h"

using namespace gorgo;
using namespace gorgo::game;
using Clock = std::chrono::steady_clock;

namespace {
volatile std::sig_atomic_t g_stop = 0;
void on_signal(int) { g_stop = 1; }

const char* problem_text(LinkProblem p) {
    switch (p) {
        case LinkProblem::NoAnswer: return "no answer from the server (is it running, and is --server right?)";
        case LinkProblem::WrongVersion: return "the server is a different version of the game: pull and rebuild both";
        case LinkProblem::Lost: return "lost the server, reconnecting";
        case LinkProblem::ServerFull: return "the server is full";
        case LinkProblem::HostClosed: return "the host closed the game";
        case LinkProblem::None: break;
    }
    return "connected";
}

double seconds_since(Clock::time_point t0) { return std::chrono::duration<double>(Clock::now() - t0).count(); }

void usage() {
    std::fprintf(stderr, "usage: gorgo_client_bridge --server host:port [--faction sparta|thebes|argo|merchants|athens|spectator]  (omit it and Godot picks the seat with a hello message) [--listen-port 7101] [--godot-port 7102] [--name NAME] [--maps-dir maps] [--key-file ~/.gorgo_seat_<listen-port>]\n");
}
// The secret that gets this player their seat back after a crash, kept between runs. One per listen port, so two bridges
// on one machine are two players.
uint64_t load_seat_key(const std::string& path) {
    uint64_t key = 0;
    if (FILE* f = std::fopen(path.c_str(), "r")) {
        if (std::fscanf(f, "%" SCNx64, &key) != 1) key = 0;
        std::fclose(f);
    }
    if (key != 0) return key;
    key = net::secure_random_u64() | 1;
    if (FILE* f = std::fopen(path.c_str(), "w")) {
        std::fprintf(f, "%" PRIx64 "\n", key);
        std::fclose(f);
    } else {
        std::fprintf(stderr, "bridge: cannot write %s; restarting the bridge will not get your seat back\n", path.c_str());
    }
    return key;
}

std::string default_key_file(int listen_port) {
    const char* home = std::getenv("HOME");
    if (!home) home = std::getenv("USERPROFILE");
    return std::string(home ? home : ".") + "/.gorgo_seat_" + std::to_string(listen_port);
}
}  // namespace

int main(int argc, char** argv) {
    std::string server = "127.0.0.1:7000", name = "player";
    Faction faction = Faction::Sparta;
    bool have_faction = false;  // no --faction: the seat is chosen by Godot
    int listen_port = 7101, godot_port = 7102;
    std::string maps_dir = "maps", key_file;
    for (int i = 1; i < argc; ++i) {
        const std::string a = argv[i];
        auto next = [&]() -> const char* { return i + 1 < argc ? argv[++i] : (usage(), std::exit(2), nullptr); };
        if (a == "--server") server = next();
        else if (a == "--faction") {
            const std::string f = next();
            if (f == "sparta") faction = Faction::Sparta;
            else if (f == "thebes") faction = Faction::Thebes;
            else if (f == "argo") faction = Faction::Argo;
            else if (f == "merchants") faction = Faction::Merchants;
            else if (f == "spectator") faction = Faction::Spectator;
            else if (f == "athens") faction = Faction::Athens;
            else return usage(), 2;
            have_faction = true;
        } else if (a == "--listen-port") listen_port = std::atoi(next());
        else if (a == "--godot-port") godot_port = std::atoi(next());
        else if (a == "--name") name = next();
        else if (a == "--maps-dir") maps_dir = next();
        else if (a == "--key-file") key_file = next();
        else return usage(), 2;
    }
    auto server_addr = net::Address::parse(server);
    if (!server_addr)
        return std::fprintf(stderr, "bad --server '%s': give an IP address and port, like 192.168.1.20:7000\n", server.c_str()), 2;
    if (listen_port < 1 || listen_port > 65535 || godot_port < 1 || godot_port > 65535) return usage(), 2;
    const uint64_t seat_key = load_seat_key(key_file.empty() ? default_key_file(listen_port) : key_file);
    std::signal(SIGINT, on_signal);
    std::signal(SIGTERM, on_signal);

    std::string err;
    net::UdpSocket::Options net_opts;
    net_opts.dual_stack = false;
    auto net_sock = net::UdpSocket::open(net::Address::ipv4(0, 0, 0, 0, 0), net_opts, &err);
    if (!net_sock) return std::fprintf(stderr, "cannot open network socket: %s\n", err.c_str()), 1;
    auto local_sock = net::UdpSocket::open(net::Address::ipv4(127, 0, 0, 1, uint16_t(listen_port)), net_opts, &err);
    if (!local_sock) return std::fprintf(stderr, "cannot listen on 127.0.0.1:%d: %s (is another bridge still running?)\n", listen_port, err.c_str()), 1;
    const net::Address godot = net::Address::ipv4(127, 0, 0, 1, uint16_t(godot_port));

    const auto t0 = Clock::now();
    std::unique_ptr<GameClient> client_ptr;
    auto start_client = [&](Faction f) {
        GameClientConfig cfg;
        cfg.faction = f;
        cfg.name = name;
        cfg.key = seat_key;
        if (client_ptr) client_ptr->disconnect();
        client_ptr.reset();  // drops the old connection first
        client_ptr = std::make_unique<GameClient>(*net_sock, cfg);
        client_ptr->connect(*server_addr, seconds_since(t0));
        faction = f;
        have_faction = true;
        if (f == Faction::None) std::fprintf(stderr, "bridge: in the menu\n");
        else std::fprintf(stderr, "bridge: joining as %s\n", to_string(f));
    };

    auto send_text = [&](const std::string& s) {
        if (s.size() < 60000) local_sock->send(godot, {reinterpret_cast<const uint8_t*>(s.data()), s.size()});
    };

    bool map_loaded = false, map_failed = false;
    uint32_t last_pred_seq = ~0u;
    HeroInput last_input;
    bool have_input = false, was_connected = false, sent_welcome = false;
    std::shared_ptr<GameMap> surface_map;
    std::shared_ptr<const GameMap> pristine_map;  // as loaded: the server placed the Labyrinth gates on this one
    uint64_t map_match = 0;                       // the match `surface_map` has been reshaped for
    std::string map_file;   // the name Godot loads the match's map by
    std::string maze_text;  // the Labyrinth message, rebuilt when its hallways move
    labyrinth::rooms::Links maze_text_links;
    uint8_t maze_text_build = 0;
    double last_input_sent = 0, last_world = 0, last_status = -10;
    uint32_t last_tick = ~0u;
    std::optional<DenyReason> last_denied;
    LinkProblem last_problem = LinkProblem::None;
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
            // {"t":"server","addr":"IP:PORT"}: the menu's choice of whose game to play. The next hello or lobby connects there.
            if (*t->as_string() == "server") {
                const Json* a = j->find("addr");
                const auto want = a && a->as_string() ? net::Address::parse(*a->as_string()) : std::nullopt;
                if (!want || want->to_string() == server_addr->to_string()) continue;
                server_addr = want;
                if (client_ptr) client_ptr->disconnect();
                client_ptr.reset();
                std::fprintf(stderr, "bridge: server %s\n", want->to_string().c_str());
                continue;
            }
            // {"t":"hello","faction":N}: join (or switch to) seat N. {"t":"lobby"}: the menu is up, so leave any seat
            // and only watch who holds which.
            const bool lobby = *t->as_string() == "lobby";
            if (lobby || *t->as_string() == "hello") {
                auto fv = j->find("faction");
                const std::optional<double> num = fv ? fv->as_number() : std::nullopt;
                if (!lobby && !(num && *num >= 1 && *num <= 8)) continue;
                const Faction want = lobby ? Faction::None : Faction(int(*num));
                if (client_ptr && want == faction) continue;
                start_client(want);
                map_loaded = map_failed = false;
                surface_map.reset();
                maze_text.clear();
                sent_welcome = was_connected = have_input = false;
                last_tick = ~0u;
                last_pred_seq = ~0u;
                last_denied.reset();
                last_arena.reset();
                last_status = -10;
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
                else {  // say so on the player's screen: a dropped order must never look like a dead key
                    std::fprintf(stderr, "bridge: ignored a command it cannot read: %.*s\n", got, reinterpret_cast<const char*>(buf.data()));
                    send_text(bridge::cmd_result_json(CommandResult::Invalid));
                }
            } else if (*t->as_string() == "pocket_orders") {
                if (auto o = bridge::parse_pocket_orders(*j)) client.send_pocket_orders(*o);
                else std::fprintf(stderr, "bridge: ignored pocket orders it cannot read: %.*s\n", got, reinterpret_cast<const char*>(buf.data()));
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
        // A rematch on the same connection: last match's crags and rivers must not stay in the prediction map.
        if (client.welcome() && map_loaded && client.welcome()->seed != map_match) map_loaded = false, maze_text.clear();
        if (client.welcome() && !map_loaded && !map_failed) {
            std::string error;
            // A fresh map is not on disk yet: make it from the match seed, where Godot will look for it.
            const bool fresh = client.welcome()->map == kFreshMapName;
            map_file = fresh ? write_generated_map(maps_dir, client.welcome()->seed) : client.welcome()->map;
            const std::string path = maps_dir + "/" + map_file + ".json";
            auto m = fresh ? generate_map(client.welcome()->seed) : GameMap::load_file(path, &error);
            if (fresh && map_file.empty()) m.reset(), error = "cannot write it";
            if (m) {
                pristine_map = std::make_shared<const GameMap>(*m);
                surface_map = std::make_shared<GameMap>(std::move(*m));
                map_match = client.welcome()->seed;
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
            Welcome told = *client.welcome();
            if (told.map == kFreshMapName) told.map = map_file;
            send_text(bridge::welcome_json(told));
            if (surface_map && client.welcome()->maze && (maze_text.empty() || !(maze_text_links == client.maze_links()) || maze_text_build != client.maze_build())) {
                maze_text_links = client.maze_links();
                maze_text_build = client.maze_build();
                maze_text = bridge::maze_json(*client.welcome(), *pristine_map, &maze_text_links, maze_text_build);
            }
            if (!maze_text.empty()) send_text(maze_text);
            sent_welcome = true;
        }
        if (!client.welcome()) sent_welcome = false;
        if (client.link_problem() != last_problem && client.link_problem() != LinkProblem::None)
            std::fprintf(stderr, "bridge: %s\n", problem_text(client.link_problem()));
        if (connected != was_connected || client.denied() != last_denied || client.link_problem() != last_problem || now - last_status >= 1.0) {
            send_text(bridge::status_json(connected, client.denied(), client.link_problem()));
            was_connected = connected;
            last_denied = client.denied();
            last_problem = client.link_problem();
            last_status = now;
            if (client.pocket_arena()) send_text(bridge::pocket_arena_json(*client.pocket_arena()));  // likewise
            sent_welcome = false;  // repeat the welcome with each status, so a Godot started later still gets it
            if (client.seats()) send_text(bridge::seats_json(*client.seats()));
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

        net::nap();
    }
    if (client_ptr) client_ptr->disconnect();  // leaving on purpose: free the seat instead of having it held
    return 0;
}
