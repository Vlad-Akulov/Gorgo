// Headless playtest of the Sparta-vs-Thebes prototype (game/src/sim.cpp).
//
// Plays many whole matches straight on the Sim (no network) with scripted
// strategies on both sides, checks invariants every few ticks, checks that
// every mechanic is actually reached, and prints a balance report.
//
//   playtest_match [--map maps/proto0.json] [--seeds 4] [--seed0 1] [--jobs N]
//                  [--seconds 600] [--format 1v1|2v2|all] [--verbose] [--monsters map.json] [--monster-damage-pct N] [--monster-kleos-pct N] [--behavior-dir D]
//
// Exit code 1: an invariant broke, a replay differed (nondeterminism), or a
// mechanic was never reached. Run it under a sanitizer build to catch UB.
//
// Guesses (also marked where used): a strategy is "dominant" if it wins more
// than 85% of matches against every non-idle opponent, or "unbeatable" if it
// loses none against anyone; a stall is 90 s with no hit or kill.
#include <algorithm>
#include <atomic>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <functional>
#include <limits>
#include <map>
#include <memory>
#include <mutex>
#include <string>
#include <thread>
#include <unordered_map>
#include <vector>

#include "gorgo/game/bots.h"
#include "gorgo/game/monsters.h"
#include "gorgo/game/sim.h"

using namespace gorgo::game;

namespace {

// ---- small deterministic RNG (so a seed always replays the same match) --------------
struct Rng {
    uint64_t s;
    explicit Rng(uint64_t seed) : s(seed * 0x9E3779B97F4A7C15ull + 0x1234567ull) { next(); next(); }
    uint64_t next() {
        s ^= s << 13, s ^= s >> 7, s ^= s << 17;
        return s;
    }
    float unit() { return float(next() >> 40) / float(1 << 24); }
    float range(float a, float b) { return a + (b - a) * unit(); }
    int below(int n) { return int(next() % uint64_t(n)); }
};

// ---- strategies -------------------------------------------------------------------------

enum SpartaStrat { kSpBaseline, kSpRush, kSpTurtle, kSpKite, kSpFarm, kSpHunter, kSpChaos, kSpIdle, kSpCount };
enum ThebesStrat { kTbBaseline, kTbRush, kTbTurtle, kTbHoard, kTbHarass, kTbHeroHunt, kTbChaos, kTbIdle, kTbCount };
const char* const kSpNames[] = {"baseline", "rush", "turtle", "kite", "farm", "hunter", "chaos", "idle"};
const char* const kTbNames[] = {"baseline", "rush", "turtle", "hoard", "harass", "herohunt", "chaos", "idle"};
static_assert(std::size(kSpNames) == kSpCount && std::size(kTbNames) == kTbCount);

struct Agent {
    virtual ~Agent() = default;
    virtual void act(Sim& sim, uint8_t player) = 0;
};

// Walks a hero along find_path routes; the same trick the stock bot uses.
struct Walker {
    std::vector<Vec2> route;
    size_t index = 0;
    Vec2 goal{-1e9f, -1e9f};
    double age = 0;
    // Sets move/yaw in `in` to head for `to`. Returns true when close enough.
    bool go(const Sim& sim, const Hero& h, Vec2 to, HeroInput& in, float arrive = 3.0f) {
        to = sim.map().nearest_walkable(to);
        if (distance(h.pos, to) < arrive) return true;
        age += sim.dt();
        if (route.empty() || index >= route.size() || distance(goal, to) > 1.0f || age > 1.5) {
            route = sim.map().find_path(h.pos, to);
            index = 0, goal = to, age = 0;
        }
        while (index < route.size() && distance(h.pos, route[index]) < 1.2f) ++index;
        if (index < route.size()) {
            in.yaw = yaw_for(route[index] - h.pos);
            in.move_y = 127;
        }
        return false;
    }
};

// What a hero can shoot at: nearest unit or Theban building with a clear line.
struct Sight {
    bool found = false;
    Vec2 pos;
    float dist = 1e30f;
    bool unit = false;
};
Sight look(const Sim& sim, const Hero& h, float max_range, bool want_buildings) {
    Sight s;
    auto consider = [&](Vec2 p, bool unit) {
        const float d = distance(p, h.pos);
        if (d >= s.dist || d > max_range) return;
        if (sim.map().ray_distance(h.pos, normalized(p - h.pos), d) < d - 0.5f) return;
        s = {true, p, d, unit};
    };
    for (const auto& [id, u] : sim.units()) consider(u.pos, true);
    if (want_buildings)
        for (const auto& [id, b] : sim.buildings())
            if (b.kind == BuildingKind::ToothField) consider(b.pos, false);
    return s;
}

struct SpartaAgent : Agent {
    SpartaStrat strat;
    Rng rng;
    Bot baseline;
    Walker walker;
    double clock = 0, flip_at = 0;
    float strafe = 1;
    float jitter;
    SpartaAgent(SpartaStrat s, uint64_t seed) : strat(s), rng(seed), jitter(rng.range(0.8f, 1.3f)) {}

    void act(Sim& sim, uint8_t player) override {
        clock += sim.dt();
        const Player* p = sim.player(player);
        if (!p || sim.phase() != kPhaseRunning) return;
        if (strat == kSpBaseline) return baseline.think(sim, player);
        if (strat == kSpIdle) return;
        auto hit = sim.heroes().find(p->hero);
        if (hit == sim.heroes().end() || !hit->second.alive) return;
        const Hero& h = hit->second;
        HeroInput in;
        in.seq = uint32_t(sim.tick_count());
        in.yaw = h.input.yaw;
        if (clock > flip_at) flip_at = clock + double(rng.range(0.6f, 1.6f)), strafe = -strafe;
        const Vec2 own = sim.map().start("sparta"), enemy = sim.map().start("thebes");

        switch (strat) {
            case kSpRush: {
                // Charge the enemy base; shoot tooth fields and anything in the way, bash when close.
                Sight s = look(sim, h, 40.0f, true);
                if (s.found) {
                    in.yaw = yaw_for(s.pos - h.pos);
                    in.buttons = kBtnFire | (s.dist < 3.5f ? kBtnBash : 0);
                    in.move_y = s.dist > 12.0f * jitter ? int8_t(127) : int8_t(0);
                    in.move_x = int8_t(90 * strafe);
                } else {
                    walker.go(sim, h, enemy, in, 6.0f);
                }
                break;
            }
            case kSpTurtle: {
                // Plant at the chokepoint, then hold with a second Standard behind the first.
                Sight s = look(sim, h, 40.0f, false);
                if (s.found) {
                    in.yaw = yaw_for(s.pos - h.pos);
                    in.buttons = kBtnFire | (s.dist < 3.5f ? kBtnBash : 0);
                    in.move_x = int8_t(100 * strafe);
                    in.move_y = s.dist < 10.0f ? int8_t(-127) : int8_t(0);
                } else {
                    Vec2 goal = own;
                    const auto chokes = sim.map().features_of("chokepoint");
                    if (!chokes.empty()) goal = sim.map().tile_center(chokes[0]->tx, chokes[0]->ty);
                    const bool there = walker.go(sim, h, goal + normalized(own - goal) * 8.0f, in);
                    if (there) in.buttons = (uint32_t(clock * 2) % 2) ? kBtnPlant : 0;
                }
                break;
            }
            case kSpKite: {
                // Keep 25-40 m from the nearest unit and fall back toward the Standard line.
                Sight s = look(sim, h, 45.0f, false);
                if (s.found) {
                    in.yaw = yaw_for(s.pos - h.pos);
                    in.buttons = kBtnFire;
                    if (s.dist < 25.0f) {
                        in.move_y = -127;
                    } else {
                        in.move_y = s.dist > 38.0f ? int8_t(60) : int8_t(0);
                    }
                    in.move_x = int8_t(70 * strafe);
                } else {
                    const bool there = walker.go(sim, h, own + normalized(enemy - own) * 20.0f, in);
                    if (there) in.buttons = (uint32_t(clock * 2) % 2) ? kBtnPlant : 0;
                }
                break;
            }
            case kSpFarm: {
                // Exploit probe: plant Standards beside our own spawn (as far from the enemy as the
                // spacing rule allows) and never leave. Does Kleos income alone win?
                Sight s = look(sim, h, 40.0f, false);
                const bool two = p->standards >= 2;
                if (s.found) {
                    in.yaw = yaw_for(s.pos - h.pos);
                    in.buttons = kBtnFire | (s.dist < 3.5f ? kBtnBash : 0);
                    in.move_x = int8_t(80 * strafe);
                } else if (!two) {
                    in.buttons = (uint32_t(clock * 2) % 2) ? kBtnPlant : 0;
                    // after the first one, step 22 m away for the second
                    if (p->standards == 1) walker.go(sim, h, own + normalized(own - enemy) * 22.0f, in, 1.0f);
                } else {
                    in.yaw = yaw_for(enemy - h.pos);
                }
                break;
            }
            case kSpHunter: {
                // Walk straight at the nearest unit or building, ignoring cover and range.
                Vec2 prey = enemy;
                float best = 1e30f;
                for (const auto& [id, u] : sim.units())
                    if (distance(u.pos, h.pos) < best) best = distance(u.pos, h.pos), prey = u.pos;
                for (const auto& [id, b] : sim.buildings())
                    if (b.kind == BuildingKind::ToothField && distance(b.pos, h.pos) < best) best = distance(b.pos, h.pos), prey = b.pos;
                in.yaw = yaw_for(prey - h.pos);
                in.buttons = kBtnFire | kBtnBash | ((uint32_t(clock * 3) % 5 == 0) ? kBtnJump : 0);
                if (best > 4.0f) walker.go(sim, h, prey, in, 2.0f), in.yaw = yaw_for(prey - h.pos);
                break;
            }
            case kSpChaos: {
                // Garbage in: every button, extreme axes, any yaw/pitch, regressing seq.
                in.move_x = int8_t(rng.below(256) - 128);  // includes -128
                in.move_y = int8_t(rng.below(256) - 128);
                in.yaw = uint16_t(rng.below(65536));
                in.pitch = int16_t(rng.below(65536) - 32768);
                in.buttons = uint8_t(rng.below(256));
                in.seq = uint32_t(rng.next());
                break;
            }
            default:
                break;
        }
        sim.set_hero_input(player, in);
    }
};

struct ThebesAgent : Agent {
    ThebesStrat strat;
    Rng rng;
    Bot baseline;
    double clock = 0, next_think = 0, next_order = 0;
    int counter = 0;
    uint64_t chaos_ok = 0;
    float jitter;
    ThebesAgent(ThebesStrat s, uint64_t seed) : strat(s), rng(seed ^ 0xABCDEFull), jitter(rng.range(0.8f, 1.3f)) {}

    static std::vector<uint32_t> own_units(const Sim& sim, uint8_t player, size_t cap = 64, bool only_kind = false, UnitKind kind = UnitKind::Runner) {
        std::vector<uint32_t> ids;
        for (const auto& [id, u] : sim.units())
            if (u.owner == player && u.kind != UnitKind::Worker && ids.size() < cap && (!only_kind || u.kind == kind)) ids.push_back(id);
        return ids;
    }
    static void sow(Sim& sim, uint8_t player, UnitKind kind, size_t max_queue = 3) {
        for (const auto& [id, b] : sim.buildings())
            if (b.kind == BuildingKind::ToothField && b.owner == player && b.queue.size() < max_queue) {
                Command c;
                c.type = Command::Type::Sow;
                c.building = id;
                c.kind = kind;
                if (sim.command(player, c) != CommandResult::Ok) return;
            }
    }
    static Vec2 hero_pos(const Sim& sim, bool& found) {
        found = false;
        for (const auto& [id, h] : sim.heroes())
            if (h.alive) return found = true, h.pos;
        return sim.map().start("sparta");
    }
    static void order(Sim& sim, uint8_t player, Command::Type t, std::vector<uint32_t> ids, Vec2 target) {
        if (ids.empty()) return;
        Command c;
        c.type = t;
        c.units = std::move(ids);
        c.target = target;
        sim.command(player, c);
    }

    void act(Sim& sim, uint8_t player) override {
        clock += sim.dt();
        if (sim.phase() != kPhaseRunning) return;
        if (strat == kTbBaseline) return baseline.think(sim, player);
        if (strat == kTbIdle || clock < next_think) return;
        next_think = clock + double(0.5f * jitter);
        const Vec2 home = sim.map().start("thebes");
        const Player& p = *sim.player(player);
        bool found = false;
        const Vec2 hero = hero_pos(sim, found);

        {   // every non-baseline Theban strategy buys the same worker crew first
            int workers = 0;
            for (const auto& [id, u] : sim.units()) workers += (u.owner == player && u.kind == UnitKind::Worker);
            for (const auto& [id, b] : sim.buildings())
                if (b.owner == player) for (const auto& q : b.queue) workers += q == UnitKind::Worker;
            if (workers < 6) sow(sim, player, UnitKind::Worker, 2);
        }
        switch (strat) {
            case kTbRush:
                sow(sim, player, UnitKind::Runner, 4);
                if (clock >= next_order) {
                    next_order = clock + 1.0;
                    order(sim, player, Command::Type::AttackMove, own_units(sim, player), hero);
                }
                break;
            case kTbTurtle: {
                static const UnitKind plan[] = {UnitKind::Brute, UnitKind::Shieldwall, UnitKind::Shieldwall, UnitKind::Brute};
                sow(sim, player, plan[size_t(counter++) % 4], 2);
                // never leave: Idle units only defend against what comes within aggro range
                break;
            }
            case kTbHoard:
                // Save up, then spend everything in one burst and send the blob.
                if (p.bronze > 500 || counter > 0) {
                    counter = 1;
                    sow(sim, player, counter % 2 ? UnitKind::Brute : UnitKind::Shieldwall, 5);
                    counter += 2;
                    if (clock >= next_order && own_units(sim, player).size() >= 8) {
                        next_order = clock + 2.0;
                        order(sim, player, Command::Type::AttackMove, own_units(sim, player), sim.map().start("sparta"));
                    }
                }
                break;
            case kTbHarass: {
                // Raiders go for Standards (never the hero); the rest stay home.
                sow(sim, player, UnitKind::Runner, 3);
                if (clock >= next_order) {
                    next_order = clock + 2.0;
                    Vec2 target = sim.map().start("sparta");
                    bool have = false;
                    for (const auto& [id, b] : sim.buildings())
                        if (b.kind == BuildingKind::Standard) target = b.pos, have = true;
                    auto ids = own_units(sim, player);
                    if (have && ids.size() >= 3) {
                        ids.resize(3);
                        order(sim, player, Command::Type::Move, ids, target);  // Move, not AttackMove: slip past, units auto-engage on arrival
                    }
                }
                break;
            }
            case kTbHeroHunt:
                sow(sim, player, UnitKind(1 + counter++ % 3), 2);
                if (clock >= next_order) {
                    next_order = clock + 0.7;
                    order(sim, player, Command::Type::AttackMove, own_units(sim, player), hero);
                }
                break;
            case kTbChaos: {
                // Hostile client: nonsense, other players' ids, NaN, out of range, floods.
                for (int i = 0; i < 4; ++i) {
                    Command c;
                    c.type = Command::Type(rng.below(7));  // includes values that are not commands
                    const int n = rng.below(4) == 0 ? 100 : rng.below(5);
                    for (int k = 0; k < n; ++k) c.units.push_back(uint32_t(rng.below(rng.below(2) ? 50 : 100000)));
                    switch (rng.below(5)) {
                        case 0: c.target = {std::numeric_limits<float>::quiet_NaN(), 1}; break;
                        case 1: c.target = {1e30f, -1e30f}; break;
                        case 2: c.target = {-50, -50}; break;
                        case 3: c.target = {std::numeric_limits<float>::infinity(), 0}; break;
                        default: c.target = {rng.range(0, 400), rng.range(0, 400)}; break;
                    }
                    c.building = uint32_t(rng.below(60));
                    c.kind = UnitKind(rng.below(6));
                    if (rng.below(3) == 0) {  // sometimes act as a real Theban
                        for (const auto& [id, u] : sim.units())
                            if (c.units.size() < 70) c.units.push_back(id);
                    }
                    if (sim.command(uint8_t(rng.below(4) == 0 ? 200 : player), c) == CommandResult::Ok) ++chaos_ok;
                }
                (void)home;
                break;
            }
            default:
                break;
        }
    }
};

// ---- one match --------------------------------------------------------------------------

struct MatchSpec {
    SpartaStrat sparta;
    ThebesStrat thebes;
    int pairs;      // 1 = 1v1, 2 = 2 Spartans vs 2 Thebans
    uint64_t seed;
    float seconds;
};

// Optional roaming monsters (the server's MonsterHost, driven here exactly as GameServer::step_monsters does).
struct MonsterOpts {
    std::string path, behavior_dir = "assets/behavior";
    int damage_pct = 100, kleos_pct = 100;  // damage scale; percent of the hero-kill Kleos a monster kill gives Thebes
    bool on() const { return !path.empty(); }
} g_monsters;

struct Counters {
    uint64_t monster_hits_hero = 0, monster_hits_unit = 0, hero_deaths_to_monsters = 0, units_killed_by_monsters = 0, aggro_starts = 0;
    std::map<std::string, std::pair<double, double>> longest_run;  // monster id -> longest unbroken chase, return (seconds)
    double monster_busy_max = 0;  // longest unbroken stretch any monster spent out of patrol (chase or return), seconds

    uint64_t fire = 0, hits = 0, kills_by_kind[4] = {}, tooth_fields_killed = 0, standards_planted = 0, standards_lost = 0, hero_deaths = 0,
             hero_respawns = 0, sown_by_kind[4] = {}, shield_blocks = 0, brute_back_hits = 0, bash_hits = 0, hero_hits_taken = 0, mine_changes = 0;
    uint64_t cmd_result[6] = {};
    bool kleos_goal_end = false, timeout_end = false, over = false;
    double first_blood = -1, duration = 0;
    int kleos_s = 0, kleos_t = 0;
    Faction winner = Faction::None;
    double bronze_spent_proxy = 0, max_bronze = 0;
    size_t peak_units = 0;
    double stall_max = 0;        // longest stretch with no hit or kill
    double stuck_unit_secs = 0;  // unit-seconds spent with a Move/AttackMove order and not moving
    uint64_t digest = 0;
    std::vector<std::string> violations;
};

struct Fail {
    std::string what;
};

uint64_t mix(uint64_t h, uint64_t v) { return (h ^ v) * 0x100000001B3ull + 0x9E37; }
uint64_t bits(float f) {
    uint32_t u;
    std::memcpy(&u, &f, 4);
    return u;
}

int32_t to_cm(float m) { return int32_t(std::lround(m * 100.0f)); }

// Mirrors GameServer::step_monsters: targets are living heroes (no respawn shield) and units.
void step_monsters(Sim& sim, MonsterHost& host, Counters& c, std::vector<double>& busy, std::vector<std::pair<double, double>>& run) {
    std::vector<MonsterHost::Target> targets;
    for (const auto& [id, h] : sim.heroes())
        if (h.alive && h.shield <= 0) targets.push_back({id, true, {to_cm(h.pos.x), to_cm(h.pos.y)}});
    for (const auto& [id, u] : sim.units())
        if (u.hp > 0) targets.push_back({id, false, {to_cm(u.pos.x), to_cm(u.pos.y)}});
    const uint64_t t20 = sim.tick_count() * 20 / uint64_t(sim.config().tick_hz);
    for (const MonsterHost::Hit& h : host.step(t20, targets)) {
        if (h.hero) {
            const auto it = sim.heroes().find(h.target);
            const bool was_alive = it != sim.heroes().end() && it->second.alive;
            if (sim.hurt_hero(h.target, h.damage, g_monsters.kleos_pct)) ++c.monster_hits_hero;
            if (was_alive && !sim.heroes().at(h.target).alive) ++c.hero_deaths_to_monsters;
        } else {
            const auto it = sim.units().find(h.target);
            const int hp = it == sim.units().end() ? 0 : it->second.hp;
            if (sim.hurt_unit(h.target, h.damage)) ++c.monster_hits_unit;
            if (hp > 0 && hp - h.damage <= 0) ++c.units_killed_by_monsters;
        }
    }
    for (size_t i = 0; i < host.size(); ++i) {
        const int mode = host.mode(i);  // wander::Mode: 0 patrol, 1 chase, 2 return
        auto& r = run[i];
        r.first = mode == 1 ? r.first + sim.dt() : 0;
        r.second = mode == 2 ? r.second + sim.dt() : 0;
        auto& best = c.longest_run[host.map_id(i)];
        best.first = std::max(best.first, r.first), best.second = std::max(best.second, r.second);
        if (mode != 0) {
            if (busy[i] == 0) ++c.aggro_starts;
            busy[i] += sim.dt();
            c.monster_busy_max = std::max(c.monster_busy_max, busy[i]);
        } else {
            busy[i] = 0;
        }
    }
}

Counters play(const std::shared_ptr<const GameMap>& map, const MatchSpec& spec) {
    Counters c;
    SimConfig cfg;
    cfg.match_seconds = spec.seconds;
    Sim sim(map, cfg);
    std::vector<std::unique_ptr<Agent>> agents;
    std::vector<uint8_t> seats;
    for (int i = 0; i < spec.pairs; ++i) {
        seats.push_back(sim.add_player(Faction::Sparta, "S" + std::to_string(i), true));
        agents.push_back(std::make_unique<SpartaAgent>(spec.sparta, spec.seed * 31 + uint64_t(i)));
        seats.push_back(sim.add_player(Faction::Thebes, "T" + std::to_string(i), true));
        agents.push_back(std::make_unique<ThebesAgent>(spec.thebes, spec.seed * 57 + uint64_t(i)));
    }
    for (uint8_t s : seats)
        if (s == 255) {
            c.violations.push_back("add_player refused a seat");
            return c;
        }
    sim.begin_match();

    std::unordered_map<uint32_t, UnitKind> kind_of;
    std::unordered_map<int, int> runner_hits;
    std::vector<int> shield_hits, brute_hits;
    int last_kleos_s = 0, last_kleos_t = 0;
    float last_seconds = sim.seconds_left();
    uint8_t last_phase = sim.phase();
    double since_combat = 0;
    std::unordered_map<uint32_t, int> unit_still;  // ticks a unit with a move order has not moved
    const uint64_t max_ticks = uint64_t(spec.seconds * float(cfg.tick_hz)) + 600;
    std::shared_ptr<MonsterHost> host;
    std::vector<double> busy;
    std::vector<std::pair<double, double>> run;
    if (g_monsters.on()) {
        std::string merr;
        host = MonsterHost::load(g_monsters.path, g_monsters.behavior_dir, &merr);
        if (!host || !host->reset(spec.seed * 2654435761ull + 7, &merr)) {
            c.violations.push_back("cannot load monsters: " + merr);
            return c;
        }
        host->set_damage_pct(g_monsters.damage_pct);
        host->set_map(map);
        busy.assign(host->size(), 0.0);
        run.assign(host->size(), {0.0, 0.0});
    }

    auto violate = [&](const std::string& m) {
        if (c.violations.size() < 8) c.violations.push_back(m + " @t=" + std::to_string(sim.tick_count()));
    };

    while (sim.phase() == kPhaseRunning && sim.tick_count() < max_ticks) {
        for (size_t i = 0; i < agents.size(); ++i) agents[i]->act(sim, seats[i]);
        if (host) step_monsters(sim, *host, c, busy, run);  // before the tick, as GameServer does: a unit it kills is swept by that tick
        sim.tick();
        const double now = double(sim.tick_count()) * sim.dt();

        bool combat = false;
        for (const Event& e : sim.take_events()) {
            switch (e.type) {
                case Event::Type::Fire: ++c.fire; break;
                case Event::Type::Hit: {
                    ++c.hits;
                    combat = true;
                    // Javelin damage is balance data, so it is learned rather than hard-coded: it is the
                    // value most often seen on Runners (nothing modifies it there). Shield and back hits
                    // are the Shieldwall hits below it and the Brute hits above twice it (see Sim::fire_javelin).
                    if (auto k = kind_of.find(e.a); k != kind_of.end()) {
                        if (k->second == UnitKind::Runner) ++runner_hits[e.value];
                        else if (k->second == UnitKind::Shieldwall) shield_hits.push_back(e.value);
                        else if (k->second == UnitKind::Brute) brute_hits.push_back(e.value);
                    }
                    if (sim.heroes().count(e.a)) ++c.hero_hits_taken;
                    break;
                }
                case Event::Type::Kill:
                    combat = true;
                    if (e.value >= 1 && e.value <= 3) ++c.kills_by_kind[e.value];
                    else if (e.value == 102) ++c.tooth_fields_killed;
                    if (c.first_blood < 0) c.first_blood = now;
                    break;
                case Event::Type::StandardPlanted: ++c.standards_planted; break;
                case Event::Type::StandardLost: ++c.standards_lost; combat = true; break;
                case Event::Type::HeroDied: ++c.hero_deaths; combat = true; break;
                case Event::Type::HeroRespawned: ++c.hero_respawns; break;
                case Event::Type::UnitSown:
                    if (e.value >= 1 && e.value <= 3) ++c.sown_by_kind[e.value];
                    kind_of[e.a] = UnitKind(e.value);
                    break;
                case Event::Type::MatchOver: break;
                case Event::Type::MineChanged: ++c.mine_changes; break;
                case Event::Type::GodPower:
                case Event::Type::PortSale:
                case Event::Type::GoodsSold:
            case Event::Type::WarCry:
            case Event::Type::ObjectiveDone:
            case Event::Type::ShrineTaken: case Event::Type::Bought: case Event::Type::ShopLooted:
            case Event::Type::ProjLaunch: case Event::Type::ProjLand: case Event::Type::Swing: break;
            }
        }
        since_combat = combat ? 0 : since_combat + sim.dt();
        c.stall_max = std::max(c.stall_max, since_combat);
        c.peak_units = std::max(c.peak_units, sim.units().size());

        // -- invariants, every 6 ticks (10 Hz) --
        if (sim.tick_count() % 6 == 0) {
            const int ks = sim.kleos(Faction::Sparta), kt = sim.kleos(Faction::Thebes);
            if (ks < last_kleos_s || kt < last_kleos_t) violate("Kleos went down");
            last_kleos_s = ks, last_kleos_t = kt;
            if (sim.seconds_left() > last_seconds + 1e-3f) violate("clock went up");
            last_seconds = sim.seconds_left();
            if (sim.phase() < last_phase) violate("phase went backwards");
            last_phase = sim.phase();
            const float W = map->world_width(), H = map->world_height();
            auto sane = [&](Vec2 p) { return std::isfinite(p.x) && std::isfinite(p.y) && p.x >= 0 && p.y >= 0 && p.x < W && p.y < H && map->walkable(p); };
            std::unordered_map<uint32_t, int> seen;
            for (const auto& [id, h] : sim.heroes()) {
                if (!sane(h.pos)) violate("hero " + std::to_string(id) + " out of bounds or inside a wall");
                if (h.hp < 0 || h.hp > 100) violate("hero hp out of range");
                if (h.alive != (h.hp > 0)) violate("hero alive flag disagrees with hp");
                if (h.z < 0 || !std::isfinite(h.z) || h.z > 20) violate("hero height out of range");
                ++seen[id];
            }
            for (const auto& [id, u] : sim.units()) {
                if (!sane(u.pos)) violate("unit " + std::to_string(id) + " out of bounds or inside a wall");
                if (u.hp <= 0 || u.hp > stats_of(u.kind).hp) violate("unit hp out of range");
                ++seen[id];
                const bool want_move = u.order == Unit::Order::Move || u.order == Unit::Order::AttackMove;
                int& st = unit_still[id];
                st = (want_move && !u.moving) ? st + 6 : 0;
                if (st > 0) c.stuck_unit_secs += 6 * sim.dt();
            }
            for (const auto& [id, b] : sim.buildings()) {
                if (b.hp <= 0) violate("dead building still listed");
                if (!sane(b.pos)) violate("building out of bounds");
                if (b.queue.size() > 5) violate("sow queue longer than the cap");
                ++seen[id];
            }
            for (const auto& [id, n] : sim.nodes()) ++seen[id];
            for (const auto& [id, n] : seen)
                if (n > 1) violate("duplicate entity id " + std::to_string(id));
            for (size_t i = 0; i < sim.player_count(); ++i) {
                const Player& p = *sim.player(uint8_t(i));
                if (p.bronze < -1e-6 || !std::isfinite(p.bronze)) violate("bronze negative or not finite");
                c.max_bronze = std::max(c.max_bronze, p.bronze);
                if (p.faction == Faction::Sparta) {
                    int actual = 0;
                    for (const auto& [id, b] : sim.buildings())
                        if (b.kind == BuildingKind::Standard && b.owner == p.index) ++actual;
                    if (actual != p.standards) violate("player.standards disagrees with the Standards on the map");
                    if (p.standards > 2) violate("more Standards than the cap");
                }
            }
        }
    }
    if (sim.phase() == kPhaseRunning) violate("match still running after the time limit plus slack (never ends)");
    // Pull remaining events (MatchOver is emitted on the last tick).
    for (const Event& e : sim.take_events())
        if (e.type == Event::Type::MatchOver) c.over = true;
    if (sim.phase() == kPhaseOver) c.over = true;

    {
        int base = 0, best = 0;
        for (const auto& [v, n] : runner_hits)
            if (n > best) best = n, base = v;
        if (base > 0) {
            for (int v : shield_hits) c.shield_blocks += v < base;
            for (int v : brute_hits) c.brute_back_hits += v >= 2 * base;
            for (int v : shield_hits) c.bash_hits += v == 40;  // Sim::bash damage; shown on Shieldwalls as it ignores shields
        }
    }
    c.duration = double(sim.tick_count()) * sim.dt();
    c.kleos_s = sim.kleos(Faction::Sparta), c.kleos_t = sim.kleos(Faction::Thebes);
    c.winner = sim.winner();
    c.kleos_goal_end = std::max(c.kleos_s, c.kleos_t) >= cfg.kleos_goal;
    c.timeout_end = sim.phase() == kPhaseOver && !c.kleos_goal_end;
    for (const auto& [id, h] : sim.heroes()) c.digest = mix(mix(c.digest, bits(h.pos.x)), bits(h.pos.y));
    for (const auto& [id, u] : sim.units()) c.digest = mix(mix(mix(c.digest, bits(u.pos.x)), bits(u.pos.y)), uint64_t(u.hp));
    c.digest = mix(mix(mix(c.digest, uint64_t(c.kleos_s)), uint64_t(c.kleos_t)), sim.tick_count());
    for (size_t i = 0; i < sim.player_count(); ++i) c.digest = mix(c.digest, bits(float(sim.player(uint8_t(i))->bronze)));
    // The chaos agent's command results, to check every CommandResult is reachable, come from a side channel below.
    return c;
}

// ---- reporting --------------------------------------------------------------------------

struct Agg {
    int n = 0, sparta_wins = 0, thebes_wins = 0, draws = 0, goal_ends = 0, timeouts = 0;
    double dur = 0, ks = 0, kt = 0, hero_deaths = 0, units_killed = 0, units_sown = 0, standards = 0, fields_lost = 0, stalls = 0;
    void add(const Counters& c) {
        ++n;
        hero_deaths += double(c.hero_deaths), standards += double(c.standards_planted), fields_lost += double(c.tooth_fields_killed);
        for (int k = 1; k <= 3; ++k) units_killed += double(c.kills_by_kind[k]), units_sown += double(c.sown_by_kind[k]);
        stalls += c.stall_max >= 90.0;
        if (c.winner == Faction::Sparta) ++sparta_wins;
        else if (c.winner == Faction::Thebes) ++thebes_wins;
        else ++draws;
        goal_ends += c.kleos_goal_end, timeouts += c.timeout_end;
        dur += c.duration, ks += c.kleos_s, kt += c.kleos_t;
    }
    double sw() const { return n ? 100.0 * sparta_wins / n : 0; }
    double tw() const { return n ? 100.0 * thebes_wins / n : 0; }
};

struct Args {
    std::string map = "maps/proto0.json";
    int seeds = 4;
    uint64_t seed0 = 1;
    int jobs = 0;
    float seconds = 600;
    std::string format = "all";
    bool verbose = false;
};

// Checks the CommandResult values directly on a throwaway sim (the matches only see them through the
// chaos agent, which discards them).
std::vector<std::string> probe_command_results(const std::shared_ptr<const GameMap>& map, bool seen[16]) {
    std::vector<std::string> bad;
    Sim sim(map);
    const uint8_t sp = sim.add_player(Faction::Sparta, "s", true), th = sim.add_player(Faction::Thebes, "t", true);
    Command sow;
    sow.type = Command::Type::Sow;
    sow.kind = UnitKind::Runner;
    auto mark = [&](CommandResult r) { seen[size_t(r)] = true; return r; };
    if (mark(sim.command(th, sow)) != CommandResult::MatchNotRunning) bad.push_back("command before the match starts should be MatchNotRunning");
    sim.begin_match();
    uint32_t field = 0;
    for (const auto& [id, b] : sim.buildings())
        if (b.kind == BuildingKind::ToothField) field = id;
    sow.building = field;
    if (mark(sim.command(sp, sow)) != CommandResult::NotAllowed) bad.push_back("a Spartan issuing RTS commands must be NotAllowed");
    if (mark(sim.command(99, sow)) != CommandResult::NotAllowed) bad.push_back("unknown player index must be NotAllowed");
    Command junk = sow;
    junk.building = 999999;
    if (mark(sim.command(th, junk)) != CommandResult::Invalid) bad.push_back("sow at a missing building must be Invalid");
    junk = sow;
    junk.kind = UnitKind(9);
    if (mark(sim.command(th, junk)) != CommandResult::Invalid) bad.push_back("sow of an unknown unit kind must be Invalid");
    Command mv;
    mv.type = Command::Type::Move;
    mv.target = {std::numeric_limits<float>::quiet_NaN(), 0};
    mv.units = {1};
    if (mark(sim.command(th, mv)) != CommandResult::Invalid) bad.push_back("NaN move target must be Invalid");
    int ok = 0;
    CommandResult last = CommandResult::Ok;
    for (int i = 0; i < 20 && last == CommandResult::Ok; ++i) last = mark(sim.command(th, sow)), ok += last == CommandResult::Ok;
    if (last != CommandResult::QueueFull && last != CommandResult::CannotAfford) bad.push_back("flooding sow orders never hit a limit");
    for (int i = 0; i < 40; ++i) sow.kind = UnitKind::Runner, mark(sim.command(th, sow));
    if (!seen[size_t(CommandResult::CannotAfford)]) {  // broke: a Runner is no longer affordable
        const_cast<Player*>(sim.player(th))->bronze = 0;
        for (const auto& [id, b] : sim.buildings())
            if (b.kind == BuildingKind::ToothField) { sow.building = id; sow.kind = UnitKind::Runner; for (int i = 0; i < 6; ++i) mark(sim.command(th, sow)); }
    }
    return bad;
}

}  // namespace

int main(int argc, char** argv) {
    Args a;
    for (int i = 1; i < argc; ++i) {
        const std::string s = argv[i];
        auto next = [&]() -> const char* { return i + 1 < argc ? argv[++i] : (std::fprintf(stderr, "missing value for %s\n", s.c_str()), std::exit(2), nullptr); };
        if (s == "--map") a.map = next();
        else if (s == "--seeds") a.seeds = std::atoi(next());
        else if (s == "--seed0") a.seed0 = std::strtoull(next(), nullptr, 10);
        else if (s == "--jobs") a.jobs = std::atoi(next());
        else if (s == "--seconds") a.seconds = float(std::atof(next()));
        else if (s == "--format") a.format = next();
        else if (s == "--monsters") g_monsters.path = next();
        else if (s == "--behavior-dir") g_monsters.behavior_dir = next();
        else if (s == "--monster-damage-pct") g_monsters.damage_pct = std::atoi(next());
        else if (s == "--monster-kleos-pct") g_monsters.kleos_pct = std::atoi(next());
        else if (s == "--verbose") a.verbose = true;
        else return std::fprintf(stderr, "usage: playtest_match [--map f] [--seeds N] [--seed0 S] [--jobs N] [--seconds T] [--format 1v1|2v2|all] [--verbose] [--monsters map.json] [--monster-damage-pct N] [--monster-kleos-pct N] [--behavior-dir D]\n"), 2;
    }
    if (a.seeds < 1 || a.seconds < 10 || (a.format != "all" && a.format != "1v1" && a.format != "2v2")) return std::fprintf(stderr, "bad arguments\n"), 2;
    std::string err;
    auto loaded = GameMap::load_file(a.map, &err);
    if (!loaded) return std::fprintf(stderr, "cannot load %s: %s\n", a.map.c_str(), err.c_str()), 2;
    const auto map = std::make_shared<const GameMap>(std::move(*loaded));

    std::vector<MatchSpec> specs;
    for (int pairs : {1, 2}) {
        if ((pairs == 1 && a.format == "2v2") || (pairs == 2 && a.format == "1v1")) continue;
        for (int sp = 0; sp < kSpCount; ++sp)
            for (int tb = 0; tb < kTbCount; ++tb)
                for (int k = 0; k < a.seeds; ++k) specs.push_back({SpartaStrat(sp), ThebesStrat(tb), pairs, a.seed0 + uint64_t(k), a.seconds});
    }
    std::vector<Counters> results(specs.size());
    std::vector<uint64_t> replay(specs.size(), 0);
    std::vector<char> replayed(specs.size(), 0);
    const int jobs = a.jobs > 0 ? a.jobs : int(std::max(1u, std::thread::hardware_concurrency()));
    std::atomic<size_t> cursor{0};
    std::atomic<int> crashed{0};
    const auto t0 = std::chrono::steady_clock::now();
    std::vector<std::thread> pool;
    for (int j = 0; j < jobs; ++j)
        pool.emplace_back([&] {
            for (size_t i; (i = cursor++) < specs.size();) {
                try {
                    results[i] = play(map, specs[i]);
                    if (i % 7 == 0) {  // replay a sample to prove the sim is deterministic
                        replay[i] = play(map, specs[i]).digest;
                        replayed[i] = 1;
                    }
                } catch (const std::exception& e) {
                    results[i].violations.push_back(std::string("exception: ") + e.what());
                    ++crashed;
                }
            }
        });
    for (auto& t : pool) t.join();
    const double wall = std::chrono::duration<double>(std::chrono::steady_clock::now() - t0).count();

    int failures = 0;
    std::vector<std::string> findings;
    std::printf("Gorgo prototype playtest: map %s, %zu matches (%d seeds, format %s), %.0fs match clock, %d threads, %.1fs wall\n\n", a.map.c_str(),
                specs.size(), a.seeds, a.format.c_str(), double(a.seconds), jobs, wall);

    // violations and determinism
    int nondeterministic = 0, violation_matches = 0;
    for (size_t i = 0; i < specs.size(); ++i) {
        if (replayed[i] && replay[i] != results[i].digest) {
            ++nondeterministic;
            std::printf("NONDETERMINISM: sparta=%s thebes=%s pairs=%d seed=%llu\n", kSpNames[specs[i].sparta], kTbNames[specs[i].thebes], specs[i].pairs,
                        (unsigned long long)specs[i].seed);
        }
        if (!results[i].violations.empty()) {
            ++violation_matches;
            if (violation_matches <= 10 || a.verbose)
                for (const auto& v : results[i].violations)
                    std::printf("INVARIANT: sparta=%s thebes=%s pairs=%d seed=%llu: %s\n", kSpNames[specs[i].sparta], kTbNames[specs[i].thebes],
                                specs[i].pairs, (unsigned long long)specs[i].seed, v.c_str());
        }
    }
    const int replays = int(std::count(replayed.begin(), replayed.end(), 1));
    std::printf("Invariants: %d of %zu matches broke one. Determinism: %d of %d replays differed.\n\n", violation_matches, specs.size(), nondeterministic, replays);
    failures += violation_matches + nondeterministic;

    // matrix
    Agg all;
    std::vector<std::vector<Agg>> m(kSpCount, std::vector<Agg>(kTbCount));
    std::vector<Agg> by_sp(kSpCount), by_tb(kTbCount);
    Counters sum;
    double stall_worst = 0, stuck_total = 0;
    size_t stall_matches = 0, trying_matches = 0, monsters_stuck = 0;
    for (size_t i = 0; i < specs.size(); ++i) {
        const Counters& c = results[i];
        m[specs[i].sparta][specs[i].thebes].add(c);
        by_sp[specs[i].sparta].add(c);
        by_tb[specs[i].thebes].add(c);
        all.add(c);
        sum.fire += c.fire, sum.hits += c.hits, sum.tooth_fields_killed += c.tooth_fields_killed, sum.standards_planted += c.standards_planted;
        sum.standards_lost += c.standards_lost, sum.hero_deaths += c.hero_deaths, sum.hero_respawns += c.hero_respawns;
        sum.shield_blocks += c.shield_blocks, sum.brute_back_hits += c.brute_back_hits, sum.bash_hits += c.bash_hits;
        sum.hero_hits_taken += c.hero_hits_taken, sum.mine_changes += c.mine_changes;
        for (int k = 1; k <= 3; ++k) sum.kills_by_kind[k] += c.kills_by_kind[k], sum.sown_by_kind[k] += c.sown_by_kind[k];
        sum.over |= c.over;
        sum.monster_hits_hero += c.monster_hits_hero, sum.monster_hits_unit += c.monster_hits_unit;
        sum.hero_deaths_to_monsters += c.hero_deaths_to_monsters, sum.units_killed_by_monsters += c.units_killed_by_monsters;
        sum.aggro_starts += c.aggro_starts;
        for (const auto& [id, r] : c.longest_run) {
            auto& b = sum.longest_run[id];
            b.first = std::max(b.first, r.first), b.second = std::max(b.second, r.second);
        }
        sum.monster_busy_max = std::max(sum.monster_busy_max, c.monster_busy_max);
        if (c.monster_busy_max > 60.0) ++monsters_stuck;
        // Stalls only count when both sides are actually trying (idle and chaos never engage).
        const bool trying = specs[i].sparta != kSpIdle && specs[i].sparta != kSpChaos && specs[i].thebes != kTbIdle && specs[i].thebes != kTbChaos;
        if (trying) stall_worst = std::max(stall_worst, c.stall_max), stall_matches += c.stall_max >= 90.0, ++trying_matches;
        stuck_total += c.stuck_unit_secs;
        sum.peak_units = std::max(sum.peak_units, c.peak_units);
    }

    std::printf("Sparta win %% (rows: Sparta strategy, columns: Thebes strategy; the rest are Thebes wins or draws)\n%-10s", "");
    for (int t = 0; t < kTbCount; ++t) std::printf("%9s", kTbNames[t]);
    std::printf("%9s\n", "ALL");
    for (int s = 0; s < kSpCount; ++s) {
        std::printf("%-10s", kSpNames[s]);
        for (int t = 0; t < kTbCount; ++t) std::printf("%8.0f%%", m[s][t].sw());
        std::printf("%8.0f%%\n", by_sp[s].sw());
    }
    std::printf("%-10s", "Thebes win");
    for (int t = 0; t < kTbCount; ++t) std::printf("%8.0f%%", by_tb[t].tw());
    std::printf("\n\n");

    std::printf("%-9s %-9s %6s %6s %6s %8s %8s\n", "side", "strategy", "win%", "draw%", "goal%", "avg kleos", "avg len");
    for (int s = 0; s < kSpCount; ++s)
        std::printf("%-9s %-9s %5.0f%% %5.0f%% %5.0f%% %9.0f %7.0fs\n", "Sparta", kSpNames[s], by_sp[s].sw(), 100.0 * by_sp[s].draws / by_sp[s].n,
                    100.0 * by_sp[s].goal_ends / by_sp[s].n, by_sp[s].ks / by_sp[s].n, by_sp[s].dur / by_sp[s].n);
    for (int t = 0; t < kTbCount; ++t)
        std::printf("%-9s %-9s %5.0f%% %5.0f%% %5.0f%% %9.0f %7.0fs\n", "Thebes", kTbNames[t], by_tb[t].tw(), 100.0 * by_tb[t].draws / by_tb[t].n,
                    100.0 * by_tb[t].goal_ends / by_tb[t].n, by_tb[t].kt / by_tb[t].n, by_tb[t].dur / by_tb[t].n);
    if (a.verbose) {
        std::printf("\nPer pairing (means per match): Sparta win%%, Kleos S/T, hero deaths, Theban units sown/killed, Standards planted, tooth fields lost, stalled%%\n");
        for (int sp = 0; sp < kSpCount; ++sp)
            for (int tb = 0; tb < kTbCount; ++tb) {
                const Agg& g = m[sp][tb];
                std::printf("  %-9s v %-9s %4.0f%%  %4.0f/%-4.0f deaths %5.1f  sown %6.1f killed %6.1f  standards %4.1f  fields lost %4.1f  stalled %3.0f%%\n", kSpNames[sp],
                            kTbNames[tb], g.sw(), g.ks / g.n, g.kt / g.n, g.hero_deaths / g.n, g.units_sown / g.n, g.units_killed / g.n, g.standards / g.n,
                            g.fields_lost / g.n, 100.0 * g.stalls / g.n);
            }
    }
    std::printf("\nHow matches ended: %.0f%% reached the Kleos goal, %.0f%% ran out of time (%.0f%% of all matches drawn). Sparta won %.0f%%, Thebes %.0f%%.\n",
                100.0 * all.goal_ends / all.n, 100.0 * all.timeouts / all.n, 100.0 * all.draws / all.n, all.sw(), all.tw());
    std::printf("Longest stretch with no hit or kill when both sides try: %.0fs. Matches with a stall over 90s: %zu of %zu. Unit-seconds spent stuck with a move order: %.0f.\n\n",
                stall_worst, stall_matches, trying_matches, stuck_total);

    // coverage
    bool seen[16] = {};
    for (const auto& b : probe_command_results(map, seen)) std::printf("COMMAND PROBE FAILED: %s\n", b.c_str()), ++failures;
    struct Cov {
        const char* name;
        uint64_t count;
    };
    const Cov cov[] = {
        {"javelins thrown", sum.fire},
        {"damage dealt (Hit events)", sum.hits},
        {"runners sown", sum.sown_by_kind[1]},
        {"shieldwalls sown", sum.sown_by_kind[2]},
        {"brutes sown", sum.sown_by_kind[3]},
        {"runners killed", sum.kills_by_kind[1]},
        {"shieldwalls killed", sum.kills_by_kind[2]},
        {"brutes killed", sum.kills_by_kind[3]},
        {"tooth fields destroyed", sum.tooth_fields_killed},
        {"Standards planted", sum.standards_planted},
        {"Standards destroyed", sum.standards_lost},
        {"hero deaths", sum.hero_deaths},
        {"hero respawns", sum.hero_respawns},
        {"shield blocked a javelin", sum.shield_blocks},
        {"brute hit in the back (x3)", sum.brute_back_hits},
        {"shield bash landed", sum.bash_hits},
        {"hero took damage", sum.hero_hits_taken},
        {"mine changed hands", sum.mine_changes},
        {"Sparta won", uint64_t(all.sparta_wins)},
        {"Thebes won", uint64_t(all.thebes_wins)},
        {"draw", uint64_t(all.draws)},
        {"ended on Kleos goal", uint64_t(all.goal_ends)},
        {"ended on the clock", uint64_t(all.timeouts)},
    };
    std::printf("Mechanics reached (across all matches)\n");
    int unreached = 0;
    for (const Cov& c : cov) {
        std::printf("  %-30s %10llu  %s\n", c.name, (unsigned long long)c.count, c.count ? "ok" : "NEVER REACHED");
        // Monsters can make a drawn match (Kleos level at the clock) practically unreachable; that is a result, not a gap.
        unreached += c.count == 0 && !(g_monsters.on() && std::strcmp(c.name, "draw") == 0);
    }
    static const char* const kRes[] = {"Ok", "NotAllowed", "Invalid", "CannotAfford", "QueueFull", "MatchNotRunning"};
    for (int r = 0; r < 6; ++r) {
        std::printf("  %-30s %10s  %s\n", (std::string("command result ") + kRes[r]).c_str(), seen[r] ? "yes" : "no", seen[r] ? "ok" : "NEVER REACHED");
        unreached += !seen[r];
    }
    std::printf("  peak units alive at once: %zu\n", sum.peak_units);
    if (g_monsters.on()) {
        std::printf("\nMonsters (%s, damage %d%%): %llu hits on heroes, %llu on units; heroes killed by monsters %llu (of %llu hero deaths); "
                    "units killed by monsters %llu; %llu aggro starts; longest unbroken chase/return %.0fs; %zu matches with a monster out of patrol over 60s.\n",
                    g_monsters.path.c_str(), g_monsters.damage_pct, (unsigned long long)sum.monster_hits_hero, (unsigned long long)sum.monster_hits_unit,
                    (unsigned long long)sum.hero_deaths_to_monsters, (unsigned long long)sum.hero_deaths, (unsigned long long)sum.units_killed_by_monsters,
                    (unsigned long long)sum.aggro_starts, sum.monster_busy_max, monsters_stuck);
        for (const auto& [id, r] : sum.longest_run) std::printf("  %-16s longest unbroken chase %6.1fs, return %6.1fs\n", id.c_str(), r.first, r.second);
        for (const auto& [id, r] : sum.longest_run)
            if (r.first == 0) findings.push_back("Monster '" + id + "' never entered chase in any match (out of everyone's reach, or its aggro never fires).");
        if (sum.aggro_starts == 0) { std::printf("  NEVER REACHED: no monster ever aggroed\n"); ++unreached; }
        if (sum.monster_hits_hero + sum.monster_hits_unit == 0) { std::printf("  NEVER REACHED: no monster hit anything\n"); ++unreached; }
        if (monsters_stuck > 0) findings.push_back("A monster stayed in chase or return for over 60 s in " + std::to_string(monsters_stuck) + " matches (stuck?).");
    }
    std::printf("\n");
    failures += unreached;

    // findings: guesses, flagged as such
    auto flag = [&](const std::string& s) { findings.push_back(s); };
    for (int s = 0; s < kSpCount; ++s) {
        if (s == kSpIdle) continue;
        bool beats_all = true, never_loses = true;
        for (int t = 0; t < kTbCount; ++t) {
            if (t == kTbIdle || t == kTbChaos) continue;
            beats_all &= m[s][t].sw() > 85.0;
            never_loses &= m[s][t].thebes_wins == 0;
        }
        if (beats_all) flag(std::string("Sparta '") + kSpNames[s] + "' wins over 85% against every real Thebes strategy: dominant.");
        else if (never_loses && by_sp[s].sw() > 50) flag(std::string("Sparta '") + kSpNames[s] + "' never lost to a real Thebes strategy.");
    }
    for (int t = 0; t < kTbCount; ++t) {
        if (t == kTbIdle) continue;
        bool beats_all = true;
        for (int s = 0; s < kSpCount; ++s) {
            if (s == kSpIdle || s == kSpChaos) continue;
            beats_all &= m[s][t].tw() > 85.0;
        }
        if (beats_all) flag(std::string("Thebes '") + kTbNames[t] + "' wins over 85% against every real Sparta strategy: dominant.");
    }
    if (by_sp[kSpIdle].sw() > 20) flag("An idle Spartan still wins " + std::to_string(int(by_sp[kSpIdle].sw())) + "% of matches.");
    if (by_tb[kTbIdle].tw() > 20) flag("An idle Theban still wins " + std::to_string(int(by_tb[kTbIdle].tw())) + "% of matches.");
    if (m[kSpIdle][kTbIdle].draws < m[kSpIdle][kTbIdle].n) flag("Idle versus idle should be a draw but is not: points come from nowhere.");
    if (all.timeouts * 2 > all.n) flag("More than half of all matches end on the clock, so the Kleos goal is rarely the way a match ends.");
    if (std::abs(all.sw() - all.tw()) > 40) flag("Overall win split is lopsided (" + std::to_string(int(all.sw())) + "% Sparta, " + std::to_string(int(all.tw())) + "% Thebes) across this strategy set.");
    if (stall_matches * 10 > trying_matches) flag("Over 10% of matches had a 90 s stretch with no hit or kill (stalls).");
    if (stuck_total > 600) flag("Units with a move order sat still for " + std::to_string(int(stuck_total)) + " unit-seconds in total: pathing may be getting stuck.");
    std::printf("FINDINGS (thresholds are guesses; see the file header)\n");
    if (findings.empty()) std::printf("  none\n");
    for (const auto& f : findings) std::printf("  - %s\n", f.c_str());
    std::printf("\n%s\n", failures ? "RESULT: FAIL" : "RESULT: ok");
    return failures ? 1 : 0;
}
