// Headless playtest of the Labyrinth Minotaur AI and the roaming-monster Agent.
//
// Plays many seeded games (a fair layout per seed, a scripted intruder
// strategy per game) and checks:
//   * no crash or hang (every game has a tick cap);
//   * the Minotaur state stays plausible() and survives pack/unpack;
//   * determinism: the same seed and inputs give the same trace twice;
//   * restore() from a mid-game state continues identically;
//   * coverage: every Mode is reached, catches happen, the feed pause happens,
//     fail_attempt() escalates to kMaxLevel and higher levels are stronger.
// It then prints balance numbers per strategy and per level, and a FINDINGS
// section for dominant or useless strategies and odd behaviour.
//
// Exit status: 0 clean, 1 an invariant or coverage check failed, 2 bad usage.
//
// Guesses (not from the design docs, tune freely):
//   * tick rate 20 Hz (the nav.h comments); a game is capped at 3 minutes.
//   * intruder speeds: sprint 30 cm/tick (6 m/s, loud), walk 20, sneak 12
//     (quiet). Corridor movement only, along cell centres.
//   * the goal is reaching the chamber (depth 0); entrances are the two gates
//     (N and S edge middles) and the open shafts, as in fair_labyrinth.cpp.
//   * dominant: goal rate > 90% or catch-free rate < 5%, as the task asked.
//
// Usage: playtest_labyrinth [--seeds N] [--seed0 S] [--verbose] [--extreme]
//   --extreme sends intruders at INT32_MIN/MAX; under UBSan that aborts today (known finding).

#include <algorithm>
#include <array>
#include <climits>
#include <cmath>
#include <cstdarg>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <map>
#include <optional>
#include <string>
#include <vector>

#include "gorgo/net/byte_stream.h"
#include "nav.h"
#include "wander.h"

namespace lab = gorgo::labyrinth;
namespace fair = gorgo::labyrinth::fair;
namespace wander = gorgo::wander;

namespace {

constexpr uint64_t kTickCap = 20 * 60 * 3;
constexpr int kN = fair::kSize;
constexpr int kChamberCell = fair::kCentre * kN + fair::kCentre;

// ---- report ----------------------------------------------------------------------

struct Report {
    std::vector<std::string> failures, findings;
    void fail(std::string s) {
        if (failures.size() < 40) failures.push_back(std::move(s));
    }
    void finding(std::string s) { findings.push_back(std::move(s)); }
};
Report g_report;
bool g_extreme = false;  // --extreme: huge-coordinate intruders use the full int32 range

#if defined(__GNUC__)
std::string fmt(const char* f, ...) __attribute__((format(printf, 1, 2)));
#endif
std::string fmt(const char* f, ...) {
    char buf[512];
    va_list ap;
    va_start(ap, f);
    std::vsnprintf(buf, sizeof buf, f, ap);
    va_end(ap);
    return buf;
}

uint64_t mix(uint64_t h, uint64_t v) {
    h ^= v + 0x9E3779B97F4A7C15ull + (h << 6) + (h >> 2);
    return h * 0xFF51AFD7ED558CCDull;
}

struct Rng {
    uint64_t s;
    uint64_t next() {
        s += 0x9E3779B97F4A7C15ull;
        uint64_t z = s;
        z = (z ^ (z >> 30)) * 0xBF58476D1CE4E5B9ull;
        z = (z ^ (z >> 27)) * 0x94D049BB133111EBull;
        return z ^ (z >> 31);
    }
    uint32_t below(uint32_t n) { return uint32_t(next() % n); }
};

// ---- one layout ----------------------------------------------------------------------

struct World {
    fair::Layout layout;
    lab::NavGraph graph;
    std::vector<int> entrances;  // cells: gates, then open shafts
    std::vector<std::vector<int16_t>> fields;  // lazily built distance fields by goal cell

    explicit World(fair::Layout l) : layout(std::move(l)), graph(layout), fields(lab::kCells) {
        const int last = kN - 1, c = fair::kCentre;
        entrances = {c, last * kN + c};  // gate N, gate S
        const std::array<int, 4> shafts = {0, last, last * kN + last, last * kN};  // nw, ne, se, sw
        for (int i = 0; i < 4; ++i)
            if (layout.shaft_open[size_t(i)]) entrances.push_back(shafts[size_t(i)]);
    }
    const std::vector<int16_t>& field(int goal) {
        auto& f = fields[size_t(goal)];
        if (f.empty()) f = graph.distance_field(goal);
        return f;
    }
};

// ---- intruders -----------------------------------------------------------------------

struct Pilot {
    uint16_t id = 0;
    int32_t x = 0, y = 0;
    int32_t tx = 0, ty = 0;  // the centre being walked to
    bool loud = false;
    uint32_t speed = 0;
    bool alive = true, reached = false;

    void place(int cell) {
        x = tx = lab::cell_centre_cm(cell % kN);
        y = ty = lab::cell_centre_cm(cell / kN);
    }
    int cell() const { return lab::cell_of_cm(x, y); }
};

// Walks one tick along the nav graph toward `goal`; stops when there.
void walk(World& w, Pilot& p, int goal) {
    if (p.x == p.tx && p.y == p.ty) {
        int dir = w.graph.step_toward(p.cell(), w.field(goal));
        if (dir < 0) return;
        p.tx = p.x + lab::kDx[dir] * lab::kCellCm;
        p.ty = p.y + lab::kDy[dir] * lab::kCellCm;
    }
    int32_t budget = int32_t(p.speed);
    int32_t mx = std::clamp(p.tx - p.x, -budget, budget);
    p.x += mx;
    budget -= std::abs(mx);
    p.y += std::clamp(p.ty - p.y, -budget, budget);
}

enum class Strategy : uint8_t {
    Sprinter, Sneaker, Adaptive, Camper, Kiter, Idle, Corner, Group,
    OnStart, Teleport, Huge, DupId, Empty, Count_
};
constexpr size_t kStrategies = size_t(Strategy::Count_);
const char* name_of(Strategy s) {
    static const char* n[] = {"sprinter", "sneaker", "adaptive", "camper", "kiter", "idle", "corner", "group",
                              "on_start", "teleport", "huge_coords", "dup_ids", "empty"};
    return n[size_t(s)];
}
bool is_degenerate(Strategy s) { return s >= Strategy::OnStart; }

// ---- an episode -----------------------------------------------------------------------

struct Outcome {
    uint64_t trace = 0;
    uint64_t ticks = 0;
    int catches = 0;
    int64_t first_catch = -1;
    bool reached = false;
    int64_t reach_tick = -1;
    int escaped_all = 0;  // pilots alive at the end
    std::array<uint64_t, 4> mode_ticks{};
    int mode_changes = 0;
    std::vector<uint32_t> stun_lengths;   // observed stunned streaks after a catch
    std::vector<uint32_t> stun_expected;  // feed_ticks at the level after that catch
    bool restore_checked = false;
};

struct Episode {
    World& w;
    lab::Minotaur& mino;
    lab::MinotaurConfig cfg;
    Strategy strat;
    int entrance;  // index into w.entrances
    uint64_t seed;
    bool check_inner = true;  // plausible/pack/restore checks

    Outcome run();
};

std::vector<lab::Intruder> to_intruders(const std::vector<Pilot>& ps) {
    std::vector<lab::Intruder> v;
    for (const Pilot& p : ps)
        if (p.alive) v.push_back({p.id, p.x, p.y, p.loud});
    return v;
}

uint64_t hash_state(const lab::MinotaurState& s) {
    uint64_t h = mix(s.tick, s.rng);
    h = mix(h, uint64_t(uint32_t(s.x)) << 32 | uint32_t(s.y));
    h = mix(h, uint64_t(s.goal) << 32 | uint64_t(s.target_id) << 16 | uint64_t(s.mode) << 8 | s.dir);
    return mix(mix(h, s.timer), s.attempts);
}

Outcome Episode::run() {
    Outcome out;
    Rng rng{seed * 7919 + uint64_t(strat) + 1};
    const int start_cell = w.entrances[size_t(entrance) % w.entrances.size()];
    std::vector<Pilot> ps;
    auto add = [&](int cell, bool loud, uint32_t speed) {
        Pilot p;
        p.id = uint16_t(ps.size() + 1);
        p.place(cell);
        p.loud = loud, p.speed = speed;
        ps.push_back(p);
    };

    // A cell on the way to the chamber at about `depth` steps out, for camping and kiting.
    auto cell_at_depth = [&](int from, int depth) {
        int c = from;
        for (int i = 0; i < 200 && w.graph.depth(c) > depth; ++i) {
            int d = w.graph.step_toward(c, w.field(kChamberCell));
            if (d < 0) break;
            c = w.graph.neighbour(c, d);
        }
        return c;
    };
    int deepest = 0;
    for (int c = 0; c < lab::kCells; ++c)
        if (w.graph.depth(c) > w.graph.depth(deepest)) deepest = c;

    int camp_cell = cell_at_depth(start_cell, 12), kite_goal = cell_at_depth(start_cell, 10);
    bool kite_out = true;
    int adapt_d = 99;  // path distance to the Minotaur, refreshed every 5 ticks
    switch (strat) {
        case Strategy::Sprinter: add(start_cell, true, 30); break;
        case Strategy::Sneaker: add(start_cell, false, 12); break;
        case Strategy::Adaptive: add(start_cell, false, 30); break;
        case Strategy::Camper: add(start_cell, false, 12); break;
        case Strategy::Kiter: add(start_cell, true, 30); break;
        case Strategy::Idle: add(start_cell, false, 0); break;
        case Strategy::Corner: add(start_cell, false, 20); break;
        case Strategy::Group:
            for (size_t i = 0; i < 4; ++i) add(w.entrances[(size_t(entrance) + i) % w.entrances.size()], i % 2 == 0, i % 2 == 0 ? 30 : 12);
            break;
        case Strategy::OnStart: add(kChamberCell, false, 0); break;
        case Strategy::Teleport: add(start_cell, true, 0); break;
        case Strategy::Huge: add(start_cell, true, 0); break;
        case Strategy::DupId: add(start_cell, true, 20), add(kChamberCell, false, 12), ps[0].id = ps[1].id = 7; break;
        case Strategy::Empty: break;
        default: break;
    }

    std::optional<lab::Minotaur> twin;  // restore() copy that must track `mino`
    int stun_streak = -1;               // ticks stunned since the last catch, -1 = not counting
    uint32_t stun_expect = 0;
    lab::Mode last_mode = mino.state().mode;
    const bool seeks_goal = strat == Strategy::Sprinter || strat == Strategy::Sneaker || strat == Strategy::Adaptive || strat == Strategy::Group;
    const unsigned cap_ticks = is_degenerate(strat) ? 1500 : unsigned(kTickCap);

    for (uint64_t t = 0; t < cap_ticks; ++t) {
        // --- intruder decisions
        const int mcell = mino.cell();
        for (Pilot& p : ps) {
            if (!p.alive) continue;
            switch (strat) {
                case Strategy::Sprinter: case Strategy::Sneaker: case Strategy::Group: case Strategy::DupId:
                    walk(w, p, kChamberCell);
                    break;
                case Strategy::Adaptive: {
                    if (t % 5 == 0) adapt_d = w.graph.distance_field(mcell)[size_t(p.cell())];
                    const int d = adapt_d;
                    if (d > 14) p.loud = true, p.speed = 30;
                    else if (d > 6) p.loud = false, p.speed = 12;
                    else p.loud = false, p.speed = 0;
                    walk(w, p, kChamberCell);
                    break;
                }
                case Strategy::Camper: walk(w, p, camp_cell); break;
                case Strategy::Kiter: {
                    int goal = kite_out ? kite_goal : start_cell;
                    if (p.x == p.tx && p.y == p.ty && p.cell() == goal) kite_out = !kite_out;
                    walk(w, p, kite_out ? kite_goal : start_cell);
                    break;
                }
                case Strategy::Corner: walk(w, p, deepest); break;
                case Strategy::Teleport:
                    p.x = int32_t(rng.below(uint32_t(lab::kExtentCm)));
                    p.y = int32_t(rng.below(uint32_t(lab::kExtentCm)));
                    p.loud = rng.below(2) != 0;
                    break;
                case Strategy::Huge: {
                    // Default stays inside +-1e9 cm: the full int32 range overflows `in.x_cm - s_.x` in nav.cpp (see FINDINGS).
                    static const int32_t big_in[] = {-1000000000, 1000000000, -1, 0, -999999999, 999999999};
                    static const int32_t big_ex[] = {INT32_MIN, INT32_MAX, -1, 0, INT32_MIN + 1, INT32_MAX - 1};
                    const int32_t* big = g_extreme ? big_ex : big_in;
                    p.x = big[rng.below(6)], p.y = big[rng.below(6)];
                    break;
                }
                default: break;
            }
            const bool seeks_chamber = strat == Strategy::Sprinter || strat == Strategy::Sneaker || strat == Strategy::Adaptive ||
                                       strat == Strategy::Group;
            if (seeks_chamber && w.graph.depth(p.cell()) == 0) {  // made it: leaves the maze
                p.reached = true, p.alive = false;
                if (!out.reached) out.reached = true, out.reach_tick = int64_t(t);
            }
        }

        std::vector<lab::Intruder> in = to_intruders(ps);
        if (seeks_goal && in.empty()) break;  // everyone is caught or inside the chamber

        // --- the Minotaur
        lab::StepResult r = mino.step(in);
        if (twin) {
            lab::StepResult r2 = twin->step(in);
            if (!(twin->state() == mino.state()) || r.hit != r2.hit || r.mode_changed != r2.mode_changed) {
                g_report.fail(fmt("restore(): clone diverged at tick %llu (%s, seed %llu)", (unsigned long long)t, name_of(strat), (unsigned long long)seed));
                twin.reset();
            }
        }
        const lab::MinotaurState& s = mino.state();
        out.trace = mix(out.trace, hash_state(s));
        out.trace = mix(out.trace, r.hit ? *r.hit : 0xFFFFFFFFull);
        out.mode_ticks[size_t(s.mode)]++;
        if (r.mode_changed) ++out.mode_changes;
        if (s.mode != last_mode && !r.mode_changed)
            g_report.fail(fmt("mode_changed not set on %d -> %d (%s, seed %llu)", int(last_mode), int(s.mode), name_of(strat), (unsigned long long)seed));
        last_mode = s.mode;

        if (stun_streak >= 0) {
            if (s.mode == lab::Mode::kStunned) ++stun_streak;
            else { out.stun_lengths.push_back(uint32_t(stun_streak)); out.stun_expected.push_back(stun_expect); stun_streak = -1; }
        }
        if (r.hit) {
            ++out.catches;
            if (out.first_catch < 0) out.first_catch = int64_t(t);
            stun_streak = 0;
            stun_expect = lab::scaled(cfg, s.attempts).feed_ticks;
            bool known = false;
            for (Pilot& p : ps)
                if (p.id == *r.hit && p.alive) { p.alive = false, known = true; break; }
            if (!known && strat != Strategy::OnStart && strat != Strategy::DupId)
                g_report.fail(fmt("hit names unknown intruder id %u (%s, seed %llu)", unsigned(*r.hit), name_of(strat), (unsigned long long)seed));
            if (strat != Strategy::Group && !is_degenerate(strat)) { out.ticks = t + 1; return out; }
        }

        if (check_inner) {
            if (t % 25 == 0 || r.hit) {
                if (!lab::plausible(w.graph, cfg, s))
                    g_report.fail(fmt("plausible() false at tick %llu (%s, seed %llu)", (unsigned long long)t, name_of(strat), (unsigned long long)seed));
                std::array<uint8_t, 64> buf{};
                gorgo::net::ByteWriter wr(buf);
                lab::pack(s, wr);
                lab::MinotaurState back;
                gorgo::net::ByteReader rd(wr.written());
                if (!wr.ok() || wr.size() != lab::kStateBytes || !lab::unpack(rd, back) || !(back == s))
                    g_report.fail(fmt("pack/unpack roundtrip failed at tick %llu (%s, seed %llu)", (unsigned long long)t, name_of(strat), (unsigned long long)seed));
            }
            if (t == 400 && !twin) {
                twin = lab::Minotaur::restore(&w.graph, cfg, s);
                out.restore_checked = true;
                if (!twin) g_report.fail(fmt("restore() refused a live state (%s, seed %llu)", name_of(strat), (unsigned long long)seed));
            }
        }
        out.ticks = t + 1;
    }
    for (const Pilot& p : ps) out.escaped_all += p.alive ? 1 : 0;
    return out;
}

// ---- aggregation -------------------------------------------------------------------------

struct Stats {
    int games = 0, caught = 0, reached = 0, uncaught_at_cap = 0;
    double catch_ticks = 0, reach_ticks = 0;
    void add(const Outcome& o) {
        ++games;
        if (o.catches > 0) ++caught, catch_ticks += double(o.first_catch);
        if (o.reached) ++reached, reach_ticks += double(o.reach_tick);
        if (o.catches == 0) ++uncaught_at_cap;
    }
    double pct(int n) const { return games ? 100.0 * n / games : 0.0; }
    double mean_catch() const { return caught ? catch_ticks / caught / 20.0 : 0.0; }
    double mean_reach() const { return reached ? reach_ticks / reached / 20.0 : 0.0; }
};

struct Args {
    int seeds = 60;
    uint64_t seed0 = 1;
    bool verbose = false;
};

lab::Minotaur make_minotaur(World& w, const lab::MinotaurConfig& cfg, uint64_t seed, unsigned level) {
    lab::Minotaur m(&w.graph, cfg, seed);
    for (unsigned i = 0; i < level; ++i) m.fail_attempt();
    return m;
}

// ---- roaming monsters (world/wander) ------------------------------------------------------

struct WanderResult {
    bool chase = false, ret = false, back_to_patrol = false;
};

uint64_t wander_trace(const wander::Route& route, uint64_t seed, const wander::AggroConfig& cfg, int scenario, uint64_t rseed,
                      WanderResult& res, int& extrap_mismatch) {
    wander::Agent a(&route, seed, 1, cfg, 0);
    Rng rng{rseed};
    uint64_t h = 0;
    wander::Mode prev = a.mode();
    bool seen_chase = false;
    int32_t tx = 0, ty = 0;
    for (uint64_t t = 0; t < 4000; ++t) {
        std::optional<wander::Point> target;
        const wander::Point mp = a.position();
        switch (scenario) {
            case 0: break;  // nobody around
            case 1:  // walks up to the monster, stands there for 5 s, then vanishes
                if (t >= 100 && t < 400) { if (t == 100) tx = mp.x + 1500, ty = mp.y; target = wander::Point{tx, ty}; }
                break;
            case 2: {  // runs away at 500 cm/s once chased
                if (t < 100) break;
                if (t == 100) tx = mp.x + 1500, ty = mp.y;
                if (seen_chase) { tx += tx >= mp.x ? 25 : -25; ty += ty >= mp.y ? 25 : -25; }
                target = wander::Point{tx, ty};
                break;
            }
            case 3: if (t % 2) target = wander::Point{mp.x + 100, mp.y}; break;  // flickers
            case 4: target = wander::Point{int32_t(rng.below(2) ? INT32_MAX : INT32_MIN), int32_t(rng.below(2) ? INT32_MAX : INT32_MIN)}; break;
            default: break;
        }
        a.step(target);
        if (a.mode() != prev) {
            if (a.mode() == wander::Mode::kChase) res.chase = true, seen_chase = true;
            if (a.mode() == wander::Mode::kReturn) res.ret = true;
            if (a.mode() == wander::Mode::kPatrol && prev == wander::Mode::kReturn) res.back_to_patrol = true;
            prev = a.mode();
        }
        wander::PackedState ps = a.pack_state();
        std::array<uint8_t, 32> buf{};
        gorgo::net::ByteWriter wr(buf);
        wander::pack(ps, wr);
        wander::PackedState back;
        gorgo::net::ByteReader rd(wr.written());
        if (wr.size() != wander::kPackedSize || !wander::unpack(rd, back) || !(back == ps))
            g_report.fail(fmt("wander pack/unpack roundtrip failed (scenario %d)", scenario));
        if (a.mode() == wander::Mode::kPatrol && t % 97 == 0) {
            wander::PackedState e = wander::extrapolate(route, seed, cfg, ps, ps.tick + 40);
            wander::Sample sm = route.sample(seed, ps.tick + 40);
            if (e.x != sm.pos.x || e.y != sm.pos.y) ++extrap_mismatch;
        }
        h = mix(mix(h, uint64_t(uint32_t(ps.x)) << 32 | uint32_t(ps.y)), uint64_t(ps.mode) << 16 | ps.heading);
    }
    return h;
}

void run_wander(const Args& args) {
    std::printf("\n== roaming monsters (wander::Agent), %d routes x 5 scenarios ==\n", args.seeds);
    int ran = 0, route_failed = 0, invalid_cfg = 0, patrol_off = 0, extrap_bad = 0;
    int chase = 0, ret = 0, back = 0, chase_cases = 0, kite_chase = 0, kite_ret = 0;
    for (int i = 0; i < args.seeds; ++i) {
        uint64_t seed = args.seed0 + uint64_t(i);
        Rng rng{seed * 31 + 5};
        wander::RouteConfig rc;
        size_t n = 3 + rng.below(6);
        double a0 = double(rng.below(628)) / 100.0;
        for (size_t k = 0; k < n; ++k) {  // points on a wobbly circle, so segments are never zero length
            double ang = a0 + 6.2831853 * double(k) / double(n);
            double rad = 3000.0 + double(rng.below(3000));
            rc.points.push_back({int32_t(rad * std::cos(ang)), int32_t(rad * std::sin(ang))});
        }
        rc.speed_cmps = 220, rc.tick_hz = 20, rc.pause_ticks = 80;
        auto route = wander::Route::make(rc);
        if (!route) { ++route_failed; continue; }
        // Numbers follow the wolf entry in assets/behavior/monsters_map.json (aggro 22 m, leash 40 m, ...).
        wander::AggroConfig ac;
        ac.aggro_radius_cm = 2200, ac.leash_radius_cm = 4000, ac.tether_radius_cm = 6500, ac.reaggro_radius_cm = 1600;
        ac.melee_radius_cm = 175, ac.snap_radius_cm = 100, ac.chase_speed_cmps = 850, ac.return_speed_cmps = 480;
        if (!wander::valid(ac, *route)) { ++invalid_cfg; continue; }
        uint64_t eseed = wander::effective_route_seed(seed, 99);
        for (int sc = 0; sc < 5; ++sc) {
            WanderResult r1, r2;
            int mism = 0;
            uint64_t h1 = wander_trace(*route, eseed, ac, sc, seed, r1, mism);
            int mism2 = 0;
            uint64_t h2 = wander_trace(*route, eseed, ac, sc, seed, r2, mism2);
            ++ran;
            if (h1 != h2) g_report.fail(fmt("wander Agent not deterministic (route seed %llu, scenario %d)", (unsigned long long)seed, sc));
            extrap_bad += mism;
            if (sc == 0) {
                // With nobody around the agent must sit exactly on the public schedule.
                wander::Agent a(&*route, eseed, 1, ac, 0);
                for (uint64_t t = 0; t < 600; ++t) {
                    a.step(std::nullopt);
                    wander::Sample s = route->sample(eseed, a.tick());
                    if (a.position().x != s.pos.x || a.position().y != s.pos.y) { ++patrol_off; break; }
                }
            }
            if (sc == 1) { ++chase_cases; chase += r1.chase; ret += r1.ret; back += r1.back_to_patrol; }
            if (sc == 2) { kite_chase += r1.chase; kite_ret += r1.ret; }
        }
    }
    std::printf("games run %d (route build failures %d, invalid aggro config %d)\n", ran, route_failed, invalid_cfg);
    std::printf("stand-and-vanish: chase reached %d/%d, return %d/%d, back to patrol %d/%d\n", chase, chase_cases, ret, chase_cases, back, chase_cases);
    std::printf("runaway target:   chase %d, return %d (of %d)\n", kite_chase, kite_ret, chase_cases);
    if (route_failed || invalid_cfg) g_report.fail(fmt("wander: %d routes failed to build, %d aggro configs invalid", route_failed, invalid_cfg));
    if (chase == 0) g_report.fail("wander: Chase mode never reached");
    if (ret == 0) g_report.fail("wander: Return mode never reached");
    if (back == 0) g_report.fail("wander: monster never got back to Patrol after a Return");
    if (patrol_off) g_report.finding(fmt("wander: with no target the Agent left the public schedule on %d of %d routes (clients would see a jump)", patrol_off, chase_cases));
    if (extrap_bad) g_report.finding(fmt("wander: extrapolate() of a Patrol state differed from Route::sample in %d checks", extrap_bad));
    if (kite_chase && !kite_ret) g_report.finding("wander: a target that outruns the leash never made the monster Return");
}

}  // namespace

int main(int argc, char** argv) {
    Args args;
    for (int i = 1; i < argc; ++i) {
        std::string a = argv[i];
        if (a == "--seeds" && i + 1 < argc) args.seeds = std::atoi(argv[++i]);
        else if (a == "--seed0" && i + 1 < argc) args.seed0 = std::strtoull(argv[++i], nullptr, 10);
        else if (a == "--verbose") args.verbose = true;
        else if (a == "--extreme") g_extreme = true;
        else return std::fprintf(stderr, "usage: playtest_labyrinth [--seeds N] [--seed0 S] [--verbose] [--extreme]\n"), 2;
    }
    if (args.seeds < 1) return std::fprintf(stderr, "--seeds must be at least 1\n"), 2;

    const lab::MinotaurConfig cfg{};
    std::printf("playtest_labyrinth: %d seeds from %llu, tick cap %llu (3 min at 20 Hz)\n", args.seeds, (unsigned long long)args.seed0, (unsigned long long)kTickCap);

    // Level scaling is a pure function; check it is monotone before relying on it.
    for (unsigned l = 1; l <= lab::kMaxLevel + 2; ++l) {
        lab::MinotaurConfig a = lab::scaled(cfg, l - 1), b = lab::scaled(cfg, l);
        bool ok = b.charge_cm_per_tick >= a.charge_cm_per_tick && b.track_cm_per_tick >= a.track_cm_per_tick &&
                  b.sight_cells >= a.sight_cells && b.feed_ticks <= a.feed_ticks;
        if (!ok) g_report.fail(fmt("scaled(): level %u is weaker than level %u", l, l - 1));
        if (l > lab::kMaxLevel && b.charge_cm_per_tick != a.charge_cm_per_tick)
            g_report.fail("scaled(): levels above kMaxLevel still change the config");
    }

    std::array<Stats, kStrategies> by_strategy{};
    std::array<bool, 4> mode_seen{};
    std::array<uint64_t, 4> mode_ticks_total{};
    uint64_t games = 0, total_ticks = 0, catches = 0, mode_changes = 0, restore_checks = 0, det_fail = 0;
    std::vector<double> stun_obs;
    int stun_bad = 0, stun_total = 0;
    int unreachable_cells = 0, far_entrances = 0, entrances_total = 0;
    int max_entrance_depth = 0;
    std::map<int, Stats> by_entrance_kind;  // 0 gate, 1 shaft (sprinter + sneaker only)
    std::array<Stats, lab::kMaxLevel + 1> lvl_sprint{}, lvl_sneak{};
    int chain_runs = 0, chain_maxed = 0;
    uint64_t chain_attempts = 0;

    for (int si = 0; si < args.seeds; ++si) {
        const uint64_t seed = args.seed0 + uint64_t(si);
        World w(fair::generate(seed, uint32_t(seed % 4)));

        // Layout sanity: everything the nav graph can see must connect to the chamber.
        for (int c = 0; c < lab::kCells; ++c)
            if (w.graph.depth(c) < 0) { ++unreachable_cells; break; }
        for (int e : w.entrances) {
            ++entrances_total;
            int d = w.graph.depth(e);
            max_entrance_depth = std::max(max_entrance_depth, d);
            if (d < 0) g_report.fail(fmt("entrance cell %d unreachable (seed %llu)", e, (unsigned long long)seed));
            else if (d > cfg.patrol_max_depth) ++far_entrances;
        }

        for (size_t k = 0; k < kStrategies; ++k) {
            const Strategy st = Strategy(k);
            const int ent = int((uint64_t(si) + k) % w.entrances.size());
            lab::Minotaur proto = make_minotaur(w, cfg, seed, 0);
            lab::Minotaur m1 = proto, m2 = proto;
            Episode e1{w, m1, cfg, st, ent, seed, true};
            Episode e2{w, m2, cfg, st, ent, seed, false};
            Outcome o1 = e1.run();
            Outcome o2 = e2.run();
            if (o1.trace != o2.trace || o1.catches != o2.catches) {
                ++det_fail;
                g_report.fail(fmt("not deterministic: %s seed %llu", name_of(st), (unsigned long long)seed));
            }
            ++games;
            total_ticks += o1.ticks;
            catches += uint64_t(o1.catches);
            mode_changes += uint64_t(o1.mode_changes);
            restore_checks += o1.restore_checked ? 1 : 0;
            for (size_t m = 0; m < 4; ++m) mode_seen[m] |= o1.mode_ticks[m] > 0, mode_ticks_total[m] += o1.mode_ticks[m];
            by_strategy[k].add(o1);
            for (size_t j = 0; j < o1.stun_lengths.size(); ++j) {
                ++stun_total;
                // The first stunned tick is the catch tick itself, so expect feed_ticks - 1 or so (guess: tolerance 2).
                if (std::abs(int(o1.stun_lengths[j]) - int(o1.stun_expected[j])) > 2) ++stun_bad;
            }
            if (st == Strategy::Sprinter || st == Strategy::Sneaker) by_entrance_kind[ent < 2 ? 0 : 1].add(o1);
            if (args.verbose)
                std::printf("seed %llu %-11s entrance %d: catches %d first %lld reached %d ticks %llu\n", (unsigned long long)seed, name_of(st), ent,
                            o1.catches, (long long)o1.first_catch, int(o1.reached), (unsigned long long)o1.ticks);
        }

        // Per-level strength: a fresh Minotaur at each escalation level against a sprinter and a sneaker.
        for (unsigned l = 0; l <= lab::kMaxLevel; ++l) {
            for (Strategy st : {Strategy::Sprinter, Strategy::Sneaker}) {
                lab::Minotaur m = make_minotaur(w, cfg, seed, l);
                if (m.level() != l) g_report.fail(fmt("level() is %u after %u fail_attempt() calls", m.level(), l));
                Episode e{w, m, cfg, st, int(uint64_t(si) % w.entrances.size()), seed, false};
                Outcome o = e.run();
                (st == Strategy::Sprinter ? lvl_sprint : lvl_sneak)[l].add(o);
            }
        }

        // Escalation chain: one Minotaur and an endless supply of sprinters. Only catches
        // escalate it (a successful heist does not), so this measures how many attempts it takes.
        {
            lab::Minotaur m = make_minotaur(w, cfg, seed, 0);
            ++chain_runs;
            int attempts = 0;
            for (; attempts < 80 && m.level() < lab::kMaxLevel; ++attempts) {
                Episode e{w, m, cfg, Strategy::Sprinter, attempts % int(w.entrances.size()), seed + uint64_t(attempts), false};
                e.run();
            }
            if (m.level() == lab::kMaxLevel) ++chain_maxed, chain_attempts += attempts;
            // Catches past kMaxLevel must be harmless: push the counter well beyond and check it still plays.
            for (int i = 0; i < 300; ++i) m.fail_attempt();
            Episode e{w, m, cfg, Strategy::Sprinter, 0, seed, false};
            e.run();
            if (m.level() != lab::kMaxLevel || m.state().attempts != 255)
                g_report.fail(fmt("attempt counter did not saturate: level %u attempts %u", m.level(), unsigned(m.state().attempts)));
        }
    }

    // ---- report -----------------------------------------------------------------------
    std::printf("\n== totals ==\n");
    std::printf("games %llu, ticks %llu, catches %llu, mode changes %llu, restore() clones checked %llu\n", (unsigned long long)games, (unsigned long long)total_ticks,
                (unsigned long long)catches, (unsigned long long)mode_changes, (unsigned long long)restore_checks);
    const char* mode_name[] = {"patrol", "track", "charge", "stunned"};
    std::printf("ticks per mode:");
    for (size_t m = 0; m < 4; ++m) std::printf(" %s=%llu", mode_name[m], (unsigned long long)mode_ticks_total[m]);
    std::printf("\nfeed pause: %d of %d observed pauses matched the configured length (+-2)\n", stun_total - stun_bad, stun_total);
    std::printf("layouts: max entrance depth %d steps; %d of %d entrances are beyond the patrol range (%d steps)\n", max_entrance_depth, far_entrances, entrances_total, cfg.patrol_max_depth);

    std::printf("\n== per strategy (level 0, time in seconds) ==\n");
    std::printf("%-12s %6s %8s %10s %9s %10s\n", "strategy", "games", "caught%", "t-catch", "goal%", "t-goal");
    for (size_t k = 0; k < kStrategies; ++k) {
        const Stats& s = by_strategy[k];
        std::printf("%-12s %6d %7.1f%% %9.1fs %8.1f%% %9.1fs\n", name_of(Strategy(k)), s.games, s.pct(s.caught), s.mean_catch(), s.pct(s.reached), s.mean_reach());
    }
    std::printf("\n== per escalation level (fresh Minotaur, entrance rotating) ==\n");
    std::printf("%-5s | %-30s | %-30s\n", "level", "sprinter caught% t-catch goal%", "sneaker caught% t-catch goal%");
    for (unsigned l = 0; l <= lab::kMaxLevel; ++l) {
        const Stats &a = lvl_sprint[l], &b = lvl_sneak[l];
        std::printf("%-5u | %6.1f%% %8.1fs %8.1f%% | %6.1f%% %8.1fs %8.1f%%\n", l, a.pct(a.caught), a.mean_catch(), a.pct(a.reached), b.pct(b.caught), b.mean_catch(), b.pct(b.reached));
    }
    std::printf("\nescalation chain: %d/%d Minotaurs reached max level within 80 sprinter attempts (mean %.1f attempts)\n", chain_maxed, chain_runs,
                chain_maxed ? double(chain_attempts) / chain_maxed : 0.0);
    for (const auto& [kind, s] : by_entrance_kind)
        std::printf("entrance %-5s (sprinter+sneaker): caught %5.1f%%, goal %5.1f%% over %d games\n", kind == 0 ? "gate" : "shaft", s.pct(s.caught), s.pct(s.reached), s.games);

    run_wander(args);

    // ---- coverage checks (failures) ------------------------------------------------------
    for (size_t m = 0; m < 4; ++m)
        if (!mode_seen[m]) g_report.fail(fmt("Mode %s was never reached", mode_name[m]));
    if (catches == 0) g_report.fail("the Minotaur never caught anyone");
    if (mode_changes == 0) g_report.fail("mode_changed never fired");
    if (stun_total == 0) g_report.fail("no feed pause was ever observed");
    if (chain_maxed == 0) g_report.fail("fail_attempt() never escalated a Minotaur to kMaxLevel");
    if (unreachable_cells) g_report.fail(fmt("%d layouts have cells the nav graph cannot reach from the chamber", unreachable_cells));
    if (det_fail) g_report.fail(fmt("%llu determinism failures", (unsigned long long)det_fail));

    // ---- findings (judgement calls, do not change the exit status) ---------------------------
    for (size_t k = 0; k < kStrategies; ++k) {
        const Stats& s = by_strategy[k];
        const Strategy st = Strategy(k);
        if (is_degenerate(st) || s.games == 0) continue;
        const bool goal_strategy = st == Strategy::Sprinter || st == Strategy::Sneaker || st == Strategy::Adaptive || st == Strategy::Group;
        if (goal_strategy && s.pct(s.reached) > 90.0)
            g_report.finding(fmt("dominant: %s reaches the chamber in %.0f%% of games", name_of(st), s.pct(s.reached)));
        if (goal_strategy && s.pct(s.reached) < 5.0)
            g_report.finding(fmt("useless: %s reaches the chamber in only %.1f%% of games", name_of(st), s.pct(s.reached)));
        if (!goal_strategy && s.pct(s.uncaught_at_cap) < 5.0)
            g_report.finding(fmt("%s is caught in %.0f%% of games (hiding or kiting never works)", name_of(st), s.pct(s.caught)));
        if (!goal_strategy && s.pct(s.uncaught_at_cap) > 90.0)
            g_report.finding(fmt("dominant: %s goes uncaught in %.0f%% of games (safe to wait, no pressure to move)", name_of(st), s.pct(s.uncaught_at_cap)));
    }
    {
        const Stats& s = by_strategy[size_t(Strategy::OnStart)];
        if (s.games && s.caught < s.games)
            g_report.finding(fmt("standing on the Minotaur's start cell was not a catch in %d of %d games", s.games - s.caught, s.games));
    }
    for (unsigned l = 1; l <= lab::kMaxLevel; ++l) {
        if (lvl_sprint[l].pct(lvl_sprint[l].caught) + 2.0 < lvl_sprint[l - 1].pct(lvl_sprint[l - 1].caught))
            g_report.finding(fmt("escalation level %u catches sprinters less often than level %u (%.1f%% vs %.1f%%)", l, l - 1, lvl_sprint[l].pct(lvl_sprint[l].caught), lvl_sprint[l - 1].pct(lvl_sprint[l - 1].caught)));
    }
    if (lvl_sprint[lab::kMaxLevel].pct(lvl_sprint[lab::kMaxLevel].reached) > 0.8 * lvl_sprint[0].pct(lvl_sprint[0].reached) && lvl_sprint[0].reached > 0)
        g_report.finding(fmt("max escalation barely matters: sprinter goal rate %.1f%% at level 0 vs %.1f%% at level %u", lvl_sprint[0].pct(lvl_sprint[0].reached),
                             lvl_sprint[lab::kMaxLevel].pct(lvl_sprint[lab::kMaxLevel].reached), unsigned(lab::kMaxLevel)));
    if (far_entrances)
        g_report.finding(fmt("%d of %d entrances sit deeper than patrol_max_depth (%d), so the Minotaur never patrols near them and only hears intruders there", far_entrances, entrances_total, cfg.patrol_max_depth));
    if (stun_bad)
        g_report.finding(fmt("%d of %d feed pauses differ from the configured feed_ticks by more than 2 ticks", stun_bad, stun_total));
    if (!g_extreme)
        g_report.finding("Minotaur::step() overflows int32 (nav.cpp:301, `in.x_cm - s_.x`) for intruder coordinates near INT32_MIN/MAX: signed-overflow UB, "
                         "found by `--extreme` under UBSan. Harmless only while the server clamps positions; worth widening to int64 or clamping.");

    std::printf("\n== FINDINGS ==\n");
    if (g_report.findings.empty()) std::printf("(none)\n");
    for (const auto& f : g_report.findings) std::printf("- %s\n", f.c_str());
    std::printf("\n== CHECKS ==\n");
    if (g_report.failures.empty()) std::printf("all invariant and coverage checks passed\n");
    for (const auto& f : g_report.failures) std::printf("FAIL: %s\n", f.c_str());
    return g_report.failures.empty() ? 0 : 1;
}
