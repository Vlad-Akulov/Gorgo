// Plays whole bot-only matches, one per processor core, as fast as they will go, and adds up what happened. Every match is
// a real GameServer with nobody connected, so it is the game as played: same rules, same bots, every seat filled.
// See docs/features/mass-sim.md.
//
//   gorgo_sim [--matches N] [--minutes M] [--jobs J] [--seed S] [--pace quick|standard|long] [--fresh-maps]
//             [--map maps/proto0.json] [--out sim-results] [--no-match-logs] [--all-events]
//
// Each run makes a folder in --out: report.html (graphs), summary.txt, matches.csv, offerings.csv, and in matches/ each
// match's events and Kleos logs.
#include <algorithm>
#include <array>
#include <atomic>
#include <chrono>
#include <csignal>
#include <cstdio>
#include <cstdlib>
#include <ctime>
#include <exception>
#include <filesystem>
#include <map>
#include <memory>
#include <mutex>
#include <stdexcept>
#include <string>
#include <thread>
#include <vector>

#include "gorgo/game/game_server.h"
#include "sim_log.h"

using namespace gorgo;
using namespace gorgo::game;
using namespace gorgo::game::massim;
using Clock = std::chrono::steady_clock;

namespace {

std::atomic<bool> g_stop{false};
void on_signal(int) { g_stop = true; }

// Nobody is on the other end.
class NoNetwork final : public net::Transport {
public:
    bool send(const net::Address&, std::span<const uint8_t>) override { return true; }
    int receive(net::Address&, std::span<uint8_t>) override { return -1; }
};

struct Options {
    bool match_logs = true, all_events = false;
};

struct Result {
    uint32_t seed = 0;
    Faction winner = Faction::None;
    double seconds = 0;
    bool by_goal = false;
    int kleos[kSides] = {};
    std::map<std::string, double> sources[kSides];         // exact source -> Kleos this match
    std::vector<double> curve[kSides];                     // Kleos held at the end of each minute
    std::map<std::string, std::array<int, kSides + 1>> events;  // name -> times, by side (last: nobody's)
    std::vector<Offer> offers;
};

struct OfferTotal {
    int offered = 0, taken = 0, finished = 0, failed = 0, unfinished = 0;
    double finish_s = 0;  // from taking it to finishing it, added up
};

struct Totals {
    int matches = 0, by_goal = 0, draws = 0, failed = 0;
    double seconds = 0, longest = 0;
    int wins[kSides] = {};
    long long kleos[kSides] = {};
    std::map<std::string, double> sources[kSides];
    std::vector<double> curve[kSides];
    std::map<std::string, std::array<long long, kSides + 1>> events;
    std::map<std::pair<size_t, int>, OfferTotal> offers;  // (side, task)
    std::vector<std::pair<int, int>> lengths;             // seconds, winner's side index or -1

    void add(const Result& r) {
        ++matches;
        by_goal += r.by_goal;
        seconds += r.seconds;
        longest = std::max(longest, r.seconds);
        lengths.push_back({int(r.seconds), side_index(r.winner)});
        for (size_t i = 0; i < kSides; ++i) {
            if (r.winner == kFactions[i]) ++wins[i];
            kleos[i] += r.kleos[i];
            for (const auto& [what, k] : r.sources[i]) sources[i][what] += k;
            if (curve[i].size() < r.curve[i].size()) curve[i].resize(r.curve[i].size());
            for (size_t m = 0; m < curve[i].size(); ++m) curve[i][m] += r.curve[i][m];
        }
        draws += side_index(r.winner) < 0;
        for (const auto& [name, by] : r.events)
            for (size_t i = 0; i < by.size(); ++i) events[name][i] += by[i];
        for (const Offer& o : r.offers) {
            const int i = side_index(o.side);
            if (i < 0) continue;
            OfferTotal& t = offers[{size_t(i), int(o.task)}];
            ++t.offered;
            t.taken += o.taken >= 0;
            if (o.finished) ++t.finished, t.finish_s += double(o.ended - std::max(0.0f, o.taken));
            else if (o.taken >= 0 && o.ended >= 0) ++t.failed;
            else if (o.taken >= 0) ++t.unfinished;
        }
    }
};

std::string report(const Totals& t, double wall, int jobs, const std::string& setup) {
    char line[256];
    std::string out;
    std::snprintf(line, sizeof line, "%d matches in %.0f s (%.1f a minute, %d at a time). %s\n", t.matches, wall, t.matches * 60.0 / std::max(wall, 0.001), jobs, setup.c_str());
    out += line;
    if (t.failed) out += std::to_string(t.failed) + " matches FAILED with an error (see above)\n";
    if (!t.matches) return out;
    const double n = t.matches;
    std::snprintf(line, sizeof line, "Mean length %d:%02d of game time. Ended on the Kleos goal: %.0f%%. No winner: %d.\n", int(t.seconds / n) / 60, int(t.seconds / n) % 60,
                  100.0 * t.by_goal / n, t.draws);
    out += line;
    out += "Side      Wins   Mean Kleos   Where it came from (mean a match)\n";
    for (size_t i = 0; i < kSides; ++i) {
        std::vector<std::pair<double, std::string>> top;
        for (const auto& [what, k] : t.sources[i]) top.push_back({k / n, what});
        std::sort(top.rbegin(), top.rend());
        std::string from;
        for (size_t j = 0; j < top.size() && j < 4; ++j) {
            std::snprintf(line, sizeof line, "%s%s %.0f", j ? ", " : "", top[j].second.c_str(), top[j].first);
            from += line;
        }
        std::snprintf(line, sizeof line, "%-8s %4.0f%%   %10.0f   ", side_label(kFactions[i]), 100.0 * t.wins[i] / n, double(t.kleos[i]) / n);
        out += line + from + "\n";
    }
    return out;
}

std::string quoted(const std::string& s) {
    std::string out = "\"";
    for (char c : s) {
        if (c == '"' || c == '\\') out += '\\';
        if (c == '<') out += "\\u003c";  // the data sits inside a <script>
        else out += c;
    }
    return out + "\"";
}

template <class T, class F>
std::string list(const T& items, F&& one) {
    std::string out = "[";
    for (const auto& item : items) {
        if (out.size() > 1) out += ",";
        out += one(item);
    }
    return out + "]";
}

std::string number(double v) {
    char out[32];
    std::snprintf(out, sizeof out, "%.6g", v);
    return out;
}

// The data report.html draws (game/tools/sim_report.html).
std::string report_json(const Totals& t, const std::string& setup) {
    const size_t sides[kSides] = {0, 1, 2, 3};
    const auto per_side = [&](auto&& f) { return list(sides, f); };
    std::string j = "{\"setup\":" + quoted(setup) + ",\"matches\":" + std::to_string(t.matches) + ",\"failed\":" + std::to_string(t.failed);
    j += ",\"byGoal\":" + std::to_string(t.by_goal) + ",\"draws\":" + std::to_string(t.draws) + ",\"seconds\":" + number(t.seconds) + ",\"longest\":" + number(t.longest);
    j += ",\"sides\":" + per_side([&](size_t i) { return quoted(side_label(kFactions[i])); });
    j += ",\"wins\":" + per_side([&](size_t i) { return std::to_string(t.wins[i]); });
    j += ",\"kleos\":" + per_side([&](size_t i) { return std::to_string(t.kleos[i]); });
    j += ",\"sources\":" + per_side([&](size_t i) { return list(t.sources[i], [](const auto& s) { return "[" + quoted(s.first) + "," + number(s.second) + "]"; }); });
    j += ",\"curve\":" + per_side([&](size_t i) { return list(t.curve[i], [](double v) { return number(v); }); });
    j += ",\"lengths\":" + list(t.lengths, [](const auto& l) { return "[" + std::to_string(l.first) + "," + std::to_string(l.second) + "]"; });
    j += ",\"events\":" + list(t.events, [](const auto& e) {
        return "[" + quoted(e.first) + "," + list(e.second, [](long long v) { return std::to_string(v); }) + "]";
    });
    j += ",\"offers\":" + list(t.offers, [](const auto& o) {
        const OfferTotal& v = o.second;
        return "[" + std::to_string(o.first.first) + "," + quoted(pick(kTaskNames, uint32_t(o.first.second))) + "," + std::to_string(v.offered) + "," + std::to_string(v.taken) + "," +
               std::to_string(v.finished) + "," + std::to_string(v.failed) + "," + std::to_string(v.unfinished) + "," + number(v.finish_s) + "]";
    });
    return j + "}";
}

bool write_file(const std::string& path, const std::string& text) {
    std::FILE* f = std::fopen(path.c_str(), "wb");
    if (!f) return false;
    const bool ok = std::fwrite(text.data(), 1, text.size(), f) == text.size();
    return std::fclose(f) == 0 && ok;
}

// False: stopped before the end (`r` is then not filled in). Throws if the match never ends or its logs cannot be written.
bool play(const std::shared_ptr<const GameMap>& map, GameServerConfig cfg, const Options& opt, const std::string& match_dir, uint32_t seed, const std::atomic<bool>& out_of_time,
          Result& r) {
    cfg.base_seed = seed;
    NoNetwork nowhere;
    GameServer server(nowhere, map, cfg);
    const long long limit = static_cast<long long>(double(cfg.sim.match_seconds + 600.0f) * cfg.sim.tick_hz);
    long long ticks = 0;
    OfferWatch watch;
    std::vector<EventRow> events;
    for (bool running = true; running;) {
        running = server.step_headless();
        const Sim& sim = server.sim();
        watch.look(sim);
        for (const Event& e : server.headless_events()) {
            const bool noise = shot_by_shot(e.type) && !opt.all_events;
            if (noise) continue;
            EventRow row = describe(sim, e);
            const int i = side_index(row.side);
            const bool named = e.type == Event::Type::WorldEvent || e.type == Event::Type::GodPower || e.type == Event::Type::Pact || e.type == Event::Type::Loan || e.type == Event::Type::UnitSown ||
                               e.type == Event::Type::Kill;
            std::string name = kEventNames[row.type];
            if (named && !row.detail.empty()) name += ": " + row.detail;
            ++r.events[name][i < 0 ? kSides : size_t(i)];
            if (opt.match_logs) events.push_back(std::move(row));
        }
        if (++ticks % 256 == 0 && (g_stop || out_of_time)) return false;
        if (ticks > limit) throw std::runtime_error("the match did not end 10 minutes after its clock ran out");
    }
    const Sim& sim = server.sim();
    r.seed = seed;
    r.winner = sim.winner();
    r.seconds = double(sim.match_elapsed());
    r.by_goal = sim.seconds_left() > 0.5f;
    r.offers = watch.offers();
    // Kleos at the end of every minute; a match that ended earlier keeps its final score, so the means stay comparable.
    const size_t minutes = size_t((cfg.sim.match_seconds + 600.0f) / 60.0f) + 1;
    for (size_t i = 0; i < kSides; ++i) r.kleos[i] = sim.kleos(kFactions[i]), r.curve[i].assign(minutes, 0.0);
    for (const KleosRow& row : sim.kleos_log()) {
        const int i = side_index(row.side);
        if (row.relic || i < 0) continue;
        r.sources[i][row.what ? row.what : "silver sales"] += row.kleos;
        r.curve[i][std::min(minutes - 1, size_t(std::max(0.0f, row.time) / 60.0f))] += row.kleos;
    }
    for (size_t i = 0; i < kSides; ++i)
        for (size_t m = 1; m < minutes; ++m) r.curve[i][m] += r.curve[i][m - 1];
    if (opt.match_logs) {
        const std::string base = match_dir + "/seed_" + std::to_string(seed);
        if (!write_file(base + "_events.csv", events_csv(events)) || !write_file(base + "_kleos.csv", kleos_csv(sim.kleos_log())) ||
            !write_file(base + "_kleos.txt", kleos_summary(sim)))
            throw std::runtime_error("could not write the match's logs (is the disk full?)");
    }
    return true;
}

}  // namespace

int main(int argc, char** argv) {
    long long matches = 0;  // 0: until stopped
    double minutes = 0;
    int jobs = int(std::max(1u, std::thread::hardware_concurrency()));
    uint32_t seed0 = 1;
    std::string pace = "standard", map_path = "maps/proto0.json", out_dir = "sim-results";
    bool fresh_maps = false;
    Options opt;
    for (int i = 1; i < argc; ++i) {
        const std::string a = argv[i];
        if (a == "--matches" && i + 1 < argc) matches = std::atoll(argv[++i]);
        else if (a == "--minutes" && i + 1 < argc) minutes = std::atof(argv[++i]);
        else if (a == "--jobs" && i + 1 < argc) jobs = std::max(1, std::atoi(argv[++i]));
        else if (a == "--seed" && i + 1 < argc) seed0 = uint32_t(std::strtoul(argv[++i], nullptr, 10));
        else if (a == "--pace" && i + 1 < argc) pace = argv[++i];
        else if (a == "--map" && i + 1 < argc) map_path = argv[++i];
        else if (a == "--out" && i + 1 < argc) out_dir = argv[++i];
        else if (a == "--fresh-maps") fresh_maps = true;
        else if (a == "--no-match-logs") opt.match_logs = false;
        else if (a == "--all-events") opt.all_events = true;
        else {
            std::fprintf(stderr, "usage: gorgo_sim [--matches N] [--minutes M] [--jobs J] [--seed S] [--pace quick|standard|long] [--fresh-maps] [--map maps/proto0.json] [--out sim-results] [--no-match-logs] [--all-events]\n");
            return 2;
        }
    }

    GameServerConfig cfg;  // as gorgo_server sets it up for tools\play.bat
    if (!apply_match_rules(cfg, pace)) return std::fprintf(stderr, "--pace must be quick, standard or long\n"), 2;
    cfg.maze = true;
    cfg.fresh_maps = fresh_maps;
    cfg.sim.kleos_log = true;
    // GameServer only turns the record on when it has a folder for it; nothing is written unless it is asked to save.
    cfg.kleos_log_dir = out_dir;

    std::string err;
    auto loaded = GameMap::load_file(map_path, &err);
    if (!loaded) return std::fprintf(stderr, "cannot load map %s: %s (run from the game's folder)\n", map_path.c_str(), err.c_str()), 1;
    const auto map = std::make_shared<const GameMap>(std::move(*loaded));

    std::string page;  // report.html without its data
    if (std::FILE* f = std::fopen("game/tools/sim_report.html", "rb")) {
        char buf[4096];
        for (size_t got; (got = std::fread(buf, 1, sizeof buf, f)) > 0;) page.append(buf, got);
        std::fclose(f);
    }
    const size_t slot = page.find("/*DATA*/null");
    if (slot == std::string::npos) return std::fprintf(stderr, "cannot read game/tools/sim_report.html (run from the game's folder)\n"), 1;

    char stamp[32];
    const std::time_t now = std::time(nullptr);
    std::strftime(stamp, sizeof stamp, "%Y-%m-%d_%H-%M-%S", std::localtime(&now));
    const std::string dir = out_dir + "/" + stamp, match_dir = dir + "/matches";
    std::error_code ec;
    std::filesystem::create_directories(opt.match_logs ? match_dir : dir, ec);
    std::FILE* csv = std::fopen((dir + "/matches.csv").c_str(), "w");
    std::FILE* offers_csv = std::fopen((dir + "/offerings.csv").c_str(), "w");
    if (!csv || !offers_csv) return std::fprintf(stderr, "cannot write into %s\n", dir.c_str()), 1;
    std::fprintf(csv, "seed,winner,seconds,ended_by");
    for (Faction f : kFactions) std::fprintf(csv, ",kleos_%s", side_label(f));
    std::fprintf(csv, "\n");
    std::fprintf(offers_csv, "seed,side,from,task,goal,boon,boon_amount,offered_s,taken_s,ended_s,progress,outcome\n");

    const std::string setup = "Pace " + pace + ", " + (fresh_maps ? std::string("a fresh map each match") : map_path) + ", first seed " + std::to_string(seed0) + ".";
    std::signal(SIGINT, on_signal);
    std::signal(SIGTERM, on_signal);
    std::printf("Playing bot matches, %d at a time. %s Ctrl+C stops.\nThe first results come when the first matches finish.\n", jobs, setup.c_str());
    std::fflush(stdout);

    std::mutex lock;
    Totals totals;
    std::atomic<long long> next{0};
    std::atomic<int> working{jobs};
    std::atomic<bool> out_of_time{false};
    const auto start = Clock::now();
    const auto wall = [&] { return std::chrono::duration<double>(Clock::now() - start).count(); };
    std::vector<std::thread> threads;
    for (int j = 0; j < jobs; ++j)
        threads.emplace_back([&] {
            while (!g_stop && !out_of_time) {
                const long long k = next++;
                if (matches > 0 && k >= matches) break;
                const uint32_t seed = seed0 + uint32_t(k);
                try {
                    Result r;
                    if (!play(map, cfg, opt, match_dir, seed, out_of_time, r)) break;
                    const std::lock_guard<std::mutex> hold(lock);
                    totals.add(r);
                    std::fprintf(csv, "%u,%s,%.0f,%s", r.seed, r.winner == Faction::None ? "none" : side_label(r.winner), r.seconds, r.by_goal ? "goal" : "clock");
                    for (int kleos : r.kleos) std::fprintf(csv, ",%d", kleos);
                    std::fprintf(csv, "\n");
                    std::fflush(csv);
                    for (const Offer& o : r.offers)
                        std::fprintf(offers_csv, "%u,%s,%s,\"%s\",%d,\"%s\",%d,%.0f,%.0f,%.0f,%.0f,%s\n", r.seed, side_label(o.side), o.from(), pick(kTaskNames, uint32_t(o.task)), o.goal,
                                     pick(kBoonNames, uint32_t(o.boon)), o.amount, double(o.offered), double(o.taken), double(o.ended), double(o.done), o.outcome());
                    std::fflush(offers_csv);
                } catch (const std::exception& e) {
                    const std::lock_guard<std::mutex> hold(lock);
                    ++totals.failed;
                    std::fprintf(stderr, "seed %u failed: %s\n", seed, e.what());
                }
            }
            --working;
        });

    // Also rewrites the summary and the graphs as it goes, so closing the window loses nothing.
    const auto write_reports = [&](const std::string& text) {
        std::string html = page;
        html.replace(slot, std::string("/*DATA*/null").size(), report_json(totals, setup));
        write_file(dir + "/summary.txt", text);
        write_file(dir + "/report.html", html);
    };
    double next_report = 30;
    int reported = 0;
    while (working > 0) {
        std::this_thread::sleep_for(std::chrono::milliseconds(200));
        if (minutes > 0 && wall() >= minutes * 60) out_of_time = true;
        if (wall() < next_report) continue;
        next_report += 30;
        const std::lock_guard<std::mutex> hold(lock);
        if (totals.matches == reported) continue;
        reported = totals.matches;
        const std::string text = report(totals, wall(), jobs, setup);
        std::printf("\n%s", text.c_str());
        std::fflush(stdout);
        write_reports(text);
    }
    for (std::thread& t : threads) t.join();
    std::fclose(csv);
    std::fclose(offers_csv);
    const std::string text = report(totals, wall(), jobs, setup);
    write_reports(text);
    std::printf("\n=== Final ===\n%s\nEverything is in %s\nGraphs: %s/report.html\n", text.c_str(), dir.c_str(), dir.c_str());
    return totals.failed ? 1 : 0;
}
