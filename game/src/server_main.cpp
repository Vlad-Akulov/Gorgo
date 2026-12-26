// gorgo_server: the authoritative game server over UDP.
#include <chrono>
#include <csignal>
#include <cstdio>
#include <filesystem>
#include <string>
#include <thread>

#include "gorgo/game/game_server.h"
#include "gorgo/net/nap.h"
#include "gorgo/net/udp_socket.h"

#ifdef _WIN32
#ifndef NOMINMAX
#define NOMINMAX
#endif
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <windows.h>
#endif

using namespace gorgo;
using namespace gorgo::game;
using Clock = std::chrono::steady_clock;

namespace {
volatile std::sig_atomic_t g_stop = 0;
void on_signal(int) { g_stop = 1; }
#ifdef _WIN32
// Ctrl+C, or the console window was closed. Windows kills the process as soon as this returns for a closed window,
// so it holds on (on its own thread) while main says goodbye and exits.
BOOL WINAPI on_console(DWORD) {
    g_stop = 1;
    Sleep(4000);
    return TRUE;
}
#endif
}  // namespace

int main(int argc, char** argv) {
    std::string map_path = "maps/proto0.json";
    int port = 7000;
    bool pocket_demo = false;
    bool classic_economy = false;
    std::string pace = "standard";
    bool hades = false;  // the trial underworld, docs/features/hades.md
    bool fresh_maps = false;  // a generated map per match, docs/features/fresh-maps.md
    bool maze = true;  // the Labyrinth layer is on by default now (--no-maze turns it off)
    int monster_damage_pct = 100, monster_kleos_pct = 100;
    bool no_gods_bot = false;
    int match_seconds = 0;  // 0: what --pace says
    std::string stop_file;  // the Windows launcher cannot signal us: it makes this file to ask for a clean shutdown
    std::string kleos_log_dir;  // debug: a record of every Kleos point, one file per match
    std::string monsters_path, behavior_dir = "assets/behavior";
    for (int i = 1; i < argc; ++i) {
        const std::string a = argv[i];
        if (a == "--pocket-demo") pocket_demo = true;
        else if (a == "--maze") maze = true;
        else if (a == "--no-maze") maze = false;
        else if (a == "--hades") hades = true;
        else if (a == "--fresh-maps") fresh_maps = true;
        else if (a == "--classic-economy") classic_economy = true;
        else if (a == "--pace" && i + 1 < argc) pace = argv[++i];
        else if (a == "--no-gods-bot") no_gods_bot = true;
        else if (a == "--stop-file" && i + 1 < argc) stop_file = argv[++i];
        else if (a == "--match-seconds" && i + 1 < argc) match_seconds = std::atoi(argv[++i]);  // short matches, for testing match end and rematch
        else if (a == "--kleos-log" && i + 1 < argc) kleos_log_dir = argv[++i];
        else if (a == "--map" && i + 1 < argc) map_path = argv[++i];
        else if (a == "--port" && i + 1 < argc) port = std::atoi(argv[++i]);
        else if (a == "--monster-damage-pct" && i + 1 < argc) monster_damage_pct = std::atoi(argv[++i]);
        else if (a == "--monster-kleos-pct" && i + 1 < argc) monster_kleos_pct = std::atoi(argv[++i]);
        else if (a == "--monsters" && i + 1 < argc) monsters_path = argv[++i];
        else if (a == "--behavior-dir" && i + 1 < argc) behavior_dir = argv[++i];
        else {
            std::fprintf(stderr, "usage: gorgo_server [--map maps/proto0.json] [--port 7000] [--pocket-demo] [--no-maze] [--hades] [--fresh-maps] [--no-gods-bot] [--match-seconds N] [--stop-file PATH] [--kleos-log DIR] [--classic-economy] [--pace quick|standard|long] [--monsters maps/<name>/map.json] [--behavior-dir assets/behavior] [--monster-damage-pct 100] [--monster-kleos-pct 100]\n");
            return 2;
        }
    }
    if (port < 1 || port > 65535) return std::fprintf(stderr, "bad port\n"), 2;
    if (!std::filesystem::exists(map_path) && map_path == "maps/proto0.json") {
        std::fprintf(stderr, "maps/proto0.json not found, using game/tests/data/test_arena.json\n");
        map_path = "game/tests/data/test_arena.json";
    }
    std::string err;
    auto map = GameMap::load_file(map_path, &err);
    if (!map) return std::fprintf(stderr, "cannot load map %s: %s\n", map_path.c_str(), err.c_str()), 1;
    for (const auto& p : map->prototype_problems()) std::fprintf(stderr, "map warning: %s\n", p.c_str());

    net::UdpSocket::Options opts;
    opts.dual_stack = false;
    auto sock = net::UdpSocket::open(net::Address::ipv4(0, 0, 0, 0, uint16_t(port)), opts, &err);
    if (!sock) return std::fprintf(stderr, "cannot bind UDP port %d: %s (is another server still running? try --port)\n", port, err.c_str()), 1;

    GameServerConfig cfg;
    cfg.pocket_demo = pocket_demo;
    cfg.kleos_log_dir = kleos_log_dir;
    if (pocket_demo) cfg.pocket_guards = 2, cfg.pocket_rest_s = 40.0f;  // one star after another, each defended
    cfg.maze = maze;
    cfg.hades = maze && hades;
    cfg.fresh_maps = fresh_maps;
    // Match seeds follow from this one. Left fixed, every restart of the server replayed the same first match: the same
    // weapons on sale, the same Labyrinth and monster routes. It also told a client that stayed open that nothing had changed.
    cfg.base_seed = uint32_t(net::secure_random_u64());
    // One setting for the length of a match: the Kleos goal and the clock scale together (earn rates are the same, so a longer
    // match is a bigger goal). quick = the old test pace (180 Kleos, 15 min), standard = 2x, long = 3x.
    if (pace == "quick") cfg.sim.kleos_goal = 180, cfg.sim.match_seconds = 900.0f;
    else if (pace == "long") cfg.sim.kleos_goal = 540, cfg.sim.match_seconds = 2100.0f;
    else if (pace == "standard") cfg.sim.kleos_goal = 360, cfg.sim.match_seconds = 1500.0f;
    else {
        std::fprintf(stderr, "--pace must be quick, standard or long\n");
        return 2;
    }
    if (match_seconds > 0) cfg.sim.match_seconds = float(match_seconds);
    cfg.sim.world_events.take_turns = true;  // events and the nations' pacts alternate
    cfg.sim.economy.tiered = !classic_economy;  // wood, sawmills and blueprints (docs/prototype.md)
    cfg.sim.economy.scarce = !classic_economy;  // small prices and a slow start (docs/features/scarce-economy.md)
    cfg.sim.neutral_start = true;  // nobody is at war until they say so or are hit (docs/features/relations.md)
    cfg.gods_bot = !no_gods_bot;
    if (!monsters_path.empty()) {  // roaming monsters from a map's `monsters` list; the map must share the sim map's frame
        cfg.monsters = MonsterHost::load(monsters_path, behavior_dir, &err);
        if (!cfg.monsters) return std::fprintf(stderr, "cannot load monsters %s: %s\n", monsters_path.c_str(), err.c_str()), 1;
        cfg.monsters->set_damage_pct(monster_damage_pct);
        cfg.monster_hero_kill_kleos_pct = monster_kleos_pct;
        std::printf("gorgo_server: %zu roaming monsters from %s\n", cfg.monsters->size(), monsters_path.c_str());
    }
    cfg.map_name = std::filesystem::path(map_path).stem().string();  // clients load maps/<name>.json
    // A real secret per run: handshake tokens cannot be forged from a previous run.
    cfg.secret = {net::secure_random_u64(), net::secure_random_u64()};
    GameServer server(*sock, std::make_shared<const GameMap>(std::move(*map)), cfg);

    std::signal(SIGINT, on_signal);
    std::signal(SIGTERM, on_signal);
#ifdef _WIN32
    SetConsoleCtrlHandler(on_console, TRUE);
#endif
    std::error_code ignored;
    if (!stop_file.empty()) std::filesystem::remove(stop_file, ignored);  // left over from an earlier run
    std::printf("gorgo_server: map '%s' on UDP port %d\n", fresh_maps ? "fresh every match" : cfg.map_name.c_str(), port);
    std::fflush(stdout);

    const auto t0 = Clock::now();
    double next_status = 10, next_stop_look = 0;
    uint64_t other_versions = 0;
    while (!g_stop) {
        const double now = std::chrono::duration<double>(Clock::now() - t0).count();
        server.update(now);
        if (server.net().other_version_requests() > 0 && other_versions == 0) {
            other_versions = server.net().other_version_requests();
            std::printf("gorgo_server: a client built from a different version tried to join; pull and rebuild both\n");
            std::fflush(stdout);
        }
        if (now >= next_status) {
            next_status += 10;
            const Sim& s = server.sim();
            std::printf("[%6.0fs] humans=%zu phase=%u tick=%llu units=%zu kleos S=%d T=%d matches=%llu\n", now, server.humans(), s.phase(),
                        (unsigned long long)s.tick_count(), s.units().size(), s.kleos(Faction::Sparta), s.kleos(Faction::Thebes),
                        (unsigned long long)server.matches_started());
            std::fflush(stdout);
        }
        if (!stop_file.empty() && now >= next_stop_look) {
            next_stop_look = now + 0.1;
            if (std::filesystem::exists(stop_file, ignored)) g_stop = 1;
        }
        net::nap();
    }
    std::printf("gorgo_server: shutting down\n");
    server.announce_closing();  // so friends hear the host closed, and do not just see the connection drop
    const auto seconds = [&] { return std::chrono::duration<double>(Clock::now() - t0).count(); };
    for (const double until = seconds() + 0.4; seconds() < until; net::nap()) server.update(seconds());
    server.save_kleos_log_once();
    server.close();
    return 0;
}
