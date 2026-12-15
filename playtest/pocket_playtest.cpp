// Headless bot playtest of the Argo pocket (world/pocket, docs/pocket.md).
//
// Plays many seeded missions. Seven scripted Argo strategies face eight scripted
// real-time strategies (some degenerate: they feed the pocket nonsense). Every
// tick the harness checks the pocket against an independent model of what it
// should report, and every pairing is replayed to check determinism. At the end
// it prints which mechanics were reached, balance numbers per pairing, FINDINGS.
//
// Usage: playtest_pocket [--seeds N] [--seed0 S] [--verbose]
//   --seeds N   games per (Argo strategy, intruder strategy) pairing; default 300
// Exit status: 0 clean; 1 an invariant, determinism or scenario check failed, or a
// mechanic was never reached; 2 bad command line.
//
// Marked (guess): harness assumptions that docs/pocket.md does not specify: how
// fast and how hard intruders shoot back, how they walk, and the order in which
// Pocket::submit reports errors (taken from the code, not the doc).
#include <algorithm>
#include <array>
#include <chrono>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <map>
#include <optional>
#include <span>
#include <string>
#include <vector>

#include "mission.h"
#include "pocket.h"

using namespace gorgo::pocket;

namespace {

constexpr int N = kGrid;

// ---- small helpers ---------------------------------------------------------------------------

struct Rng {
    uint64_t s;
    uint64_t next() {
        s += 0x9E3779B97F4A7C15ull;
        uint64_t z = s;
        z = (z ^ (z >> 30)) * 0xBF58476D1CE4E5B9ull;
        z = (z ^ (z >> 27)) * 0x94D049BB133111EBull;
        return z ^ (z >> 31);
    }
    int below(int n) { return static_cast<int>((next() >> 11) % static_cast<uint64_t>(n)); }
};

struct C {
    int x = 0, y = 0;
    bool operator==(const C&) const = default;
};
int cheb(C a, C b) { return std::max(std::abs(a.x - b.x), std::abs(a.y - b.y)); }
size_t idx(C c) { return static_cast<size_t>(c.y * N + c.x); }

constexpr int DX[4] = {0, 1, 0, -1};
constexpr int DY[4] = {-1, 0, 1, 0};

void centre_of(const Config& cfg, C c, int64_t& x, int64_t& y) {
    x = cfg.centre_x_cm + (c.x - N / 2) * kCellCm + kCellCm / 2;
    y = cfg.centre_y_cm + (c.y - N / 2) * kCellCm + kCellCm / 2;
}

// --extreme: far-corner intruders use the full int32 range. Pocket::inside() overflows int64 there
// (UBSan aborts), so by default the corners stay within +-1e9 cm and the overflow is reported as a finding.
bool g_extreme = false;

int32_t clamp32(int64_t v) { return static_cast<int32_t>(std::clamp<int64_t>(v, INT32_MIN, INT32_MAX)); }

// Integer Bresenham, mirroring the pocket's own (private) sight test (guess: used only to decide
// whether an intruder may shoot back and which intruders the Argo can see).
bool los(const Pocket& p, C a, C b) {
    const int dx = std::abs(b.x - a.x), dy = std::abs(b.y - a.y);
    const int sx = a.x < b.x ? 1 : -1, sy = a.y < b.y ? 1 : -1;
    int err = dx - dy, x = a.x, y = a.y;
    while (x != b.x || y != b.y) {
        const int e2 = 2 * err;
        if (e2 > -dy) { err -= dy; x += sx; }
        if (e2 < dx) { err += dx; y += sy; }
        if ((x != b.x || y != b.y) && !p.walkable(x, y)) return false;
    }
    return true;
}

std::vector<int16_t> distance_field(const Pocket& p, C goal) {
    std::vector<int16_t> d(static_cast<size_t>(N) * N, -1);
    if (!p.walkable(goal.x, goal.y)) return d;
    std::vector<C> q{goal};
    d[idx(goal)] = 0;
    for (size_t i = 0; i < q.size(); ++i)
        for (int k = 0; k < 4; ++k) {
            const C n{q[i].x + DX[k], q[i].y + DY[k]};
            if (!p.walkable(n.x, n.y) || d[idx(n)] >= 0) continue;
            d[idx(n)] = static_cast<int16_t>(d[idx(q[i])] + 1);
            q.push_back(n);
        }
    return d;
}

// ---- strategies -----------------------------------------------------------------------------

enum class Argo { Rusher, OverwatchTurtle, CoverAdvance, FocusFire, Split, Idle, SpamInvalid, Wanderer, kCount };
enum class Intr { Sprint, Camp, Snipe, CoverHug, InOut, Swarm, Still, Loiter, Degenerate, kCount };
constexpr size_t kArgo = static_cast<size_t>(Argo::kCount), kIntr = static_cast<size_t>(Intr::kCount);
const char* const kArgoName[] = {"rusher", "ow-turtle", "cover-adv", "focus-fire", "split", "idle", "spam-invalid", "wanderer"};
const char* const kIntrName[] = {"sprint", "camp", "snipe", "cover-hug", "in-out", "swarm", "still", "loiter", "degenerate"};

// Intruder combat (guess): a javelin-like 30 damage every 11 ticks (0.55 s) at 60% to the nearest Argo
// unit in range 12 cells with sight. Intruders have 100 hp (the hero's) and die when the Argo's
// reported hits (after the damage cap) bring them to 0; a dead intruder is out of the world for
// kRespawnTicks (5 s, as a hero) and then returns at its entry point. Walking speed 30 cm/tick = 6 m/s at 20 Hz.
constexpr int kShotCooldown = 11, kShotPct = 60, kWalkCmPerTick = 30, kShotRange = 12;
int g_shot_damage = 20;
int g_swarm_size = 4;   // --swarm-size N (entry cap prototype)
int g_splash_pct = 0;   // --splash PCT: Argo hits also hurt intruders within 3 cells for PCT% (area attack prototype)  // --shot-damage N (the old harness used 6)
constexpr int kIntruderHp = 100, kRespawnTicks = 100;
constexpr uint32_t kPlanAt = 100;  // Argo plans this many ticks into the open window (guess)

// ---- reporting -------------------------------------------------------------------------------

struct Coverage {
    bool status_open = false, won = false, won_by_mission = false, won_by_complete = false, wiped = false, expired = false;
    bool ow_armed = false, ow_fired = false, ow_lapsed = false, capped = false;
    bool entered = false, left = false, held_inc = false, held_reset_contest = false, held_reset_left = false;
    bool speed_full = false, speed_slow = false;
    std::array<bool, 6> submit{};  // indexed by Submit
};

struct Stat {
    int games = 0, won = 0, wiped = 0, expired = 0;
    uint64_t ticks_closed = 0;
    long argo_damage = 0, intruder_damage = 0, argo_hits = 0, capped_hits = 0, intruder_deaths = 0;
};

struct Report {
    Coverage cov;
    Stat stats[kArgo][kIntr];
    int failures = 0;
    std::vector<std::string> messages;
    void fail(const std::string& what) {
        ++failures;
        if (messages.size() < 30) messages.push_back(what);
    }
};

const char* const kSubmitName[] = {"ok", "no-such-unit", "unit-dead", "too-many", "bad-cell", "closed"};

struct GameResult {
    Status status = Status::kOpen;
    uint64_t ticks = 0;
    uint64_t trace = 0;  // folds every tick's state hash, every hit and the held counter
};

// Pocket::submit reports errors in this order (guess: read from pocket.cpp, not specified in the doc).
Submit expected_submit(const Pocket& p, unsigned unit, const std::vector<Order>& orders) {
    if (p.status() != Status::kOpen) return Submit::kClosed;
    if (unit >= p.units().size()) return Submit::kNoSuchUnit;
    if (!p.units()[unit].alive()) return Submit::kUnitDead;
    if (orders.size() > static_cast<size_t>(kMaxOrders)) return Submit::kTooMany;
    for (const Order& o : orders)
        if (o.kind == OrderKind::kMove && !p.walkable(o.cx, o.cy)) return Submit::kBadCell;
    return Submit::kOk;
}

Order mv(C c) { return {OrderKind::kMove, static_cast<uint8_t>(c.x), static_cast<uint8_t>(c.y), 0}; }
Order atk(uint16_t id) { return {OrderKind::kAttack, 0, 0, id}; }
Order ow() { return {OrderKind::kOverwatch, 0, 0, 0}; }

// ---- one game --------------------------------------------------------------------------------

struct Actor {
    uint16_t id = 0;
    int64_t x = 0, y = 0;
    int64_t home_x = 0, home_y = 0;  // outside the disc
    bool shoots = true;
    int cd = 0;
    int hp = kIntruderHp;
    int respawn_in = 0;  // > 0 while dead
    bool dead() const { return respawn_in > 0; }
};

class Game {
public:
    Game(Report& rep, Argo a, Intr i, uint64_t seed, bool verbose)
        : rep_(rep), argo_(a), intr_(i), seed_(seed), rng_{seed * 0x9E3779B97F4A7C15ull + 17}, verbose_(verbose) {
        tag_ = std::string(kArgoName[static_cast<size_t>(a)]) + " vs " + kIntrName[static_cast<size_t>(i)] + " seed " + std::to_string(seed);
    }
    GameResult play(Stat* stat);

private:
    Report& rep_;
    Argo argo_;
    Intr intr_;
    uint64_t seed_;
    Rng rng_;
    bool verbose_;
    std::string tag_;
    std::optional<Mission> mission_;
    std::vector<Actor> actors_;
    std::vector<Intruder> out_;                // what the pocket was last given
    std::vector<uint16_t> inside_prev_;        // ids inside the disc on the previous tick
    std::map<size_t, std::vector<int16_t>> fields_;
    std::map<std::pair<uint64_t, uint16_t>, int32_t> dealt_;  // (round, target) -> damage reported
    C snipe_spot_, hug_spot_;
    uint64_t t_ = 0;  // ticks played
    long argo_dmg_ = 0, intr_dmg_ = 0, hits_ = 0, capped_ = 0, deaths_ = 0;
    int spam_round_ = 0;

    Pocket& pocket() { return mission_->pocket(); }
    const Config& cfg() { return pocket().config(); }
    C objective() { return {mission_->arena().objective_x, mission_->arena().objective_y}; }
    C unit_cell(size_t i) { return {pocket().units()[i].cx, pocket().units()[i].cy}; }
    void fail(const std::string& what) { rep_.fail(tag_ + ": " + what); }
    void apply_hits(const StepEvents& ev);

    const std::vector<int16_t>& field(C goal) {
        auto it = fields_.find(idx(goal));
        if (it == fields_.end()) it = fields_.emplace(idx(goal), distance_field(pocket(), goal)).first;
        return it->second;
    }

    // intruders
    void setup_actors();
    void walk_to_point(Actor& a, int64_t px, int64_t py, int speed);
    void walk_to_cell(Actor& a, C goal, int speed);
    std::optional<C> cell_of_actor(const Actor& a) { return cell_of(a.x, a.y); }
    std::optional<C> cell_of(int64_t x, int64_t y) {
        auto c = pocket().cell_of(clamp32(x), clamp32(y));
        if (!c || x != clamp32(x) || y != clamp32(y)) return std::nullopt;
        return C{c->first, c->second};
    }
    std::optional<C> nearest_alive_unit(C from);
    void move_intruders();
    void intruders_shoot();
    // argo
    std::vector<Intruder> visible_to_argo();
    void send(size_t unit, const std::vector<Order>& orders);
    void plan_argo();
    std::vector<Order> rush(size_t u, const std::vector<Intruder>& vis);
    std::vector<Order> turtle(size_t u, const std::vector<Intruder>& vis);
    std::vector<Order> cover_advance(size_t u, const std::vector<Intruder>& vis);
    std::optional<C> nearest_cover(C from, int within, C toward);
    // checks
    struct Before {
        uint64_t tick;
        Status status;
        uint32_t held;
        std::vector<Unit> units;
        std::vector<bool> armed;
        Phase phase;
    };
    void check(const StepEvents& ev, const Before& b);
};

std::optional<C> Game::nearest_alive_unit(C from) {
    std::optional<C> best;
    int bd = 1 << 30;
    for (size_t i = 0; i < pocket().units().size(); ++i) {
        if (!pocket().units()[i].alive()) continue;
        const int d = cheb(from, unit_cell(i));
        if (d < bd) bd = d, best = unit_cell(i);
    }
    return best;
}

void Game::setup_actors() {
    const double pi = 3.14159265358979;
    auto outside = [&](uint16_t id, bool shoots) {
        const double ang = rng_.below(3600) * pi / 1800.0;
        Actor a;
        a.id = id;
        a.shoots = shoots;
        a.x = cfg().centre_x_cm + static_cast<int64_t>((cfg().radius_cm + 1500) * std::cos(ang));
        a.y = cfg().centre_y_cm + static_cast<int64_t>((cfg().radius_cm + 1500) * std::sin(ang));
        a.home_x = a.x, a.home_y = a.y;
        return a;
    };
    const C land = unit_cell(0), obj = objective();
    // Sniper spot: the walkable cell farthest from the centre that still sees the landing zone in range.
    snipe_spot_ = {obj.x + 6, obj.y};
    int64_t far = -1;
    for (int y = 0; y < N; ++y)
        for (int x = 0; x < N; ++x) {
            const C c{x, y};
            if (!pocket().walkable(x, y) || cheb(c, land) > kShotRange || cheb(c, land) < 4 || !los(pocket(), c, land)) continue;
            const int64_t d = static_cast<int64_t>(x - N / 2) * (x - N / 2) + static_cast<int64_t>(y - N / 2) * (y - N / 2);
            if (d > far) far = d, snipe_spot_ = c;
        }
    hug_spot_ = nearest_cover(obj, N, obj).value_or(C{obj.x + 4, obj.y});
    switch (intr_) {
        case Intr::Loiter: {  // unarmed, stands on the objective: contests the hold without fighting
            Actor a = outside(1, false);
            actors_.push_back(a);
            break;
        }
        case Intr::Sprint: case Intr::Camp: case Intr::Snipe: case Intr::CoverHug: case Intr::InOut:
            actors_.push_back(outside(1, true));
            break;
        case Intr::Swarm:
            for (uint16_t i = 1; i <= static_cast<uint16_t>(g_swarm_size); ++i) actors_.push_back(outside(i, true));
            break;
        case Intr::Still: {  // 8 steps from the landing zone along the way to the objective; never shoots
            const auto& f = field(obj);
            C c = land;
            for (int s = 0; s < 8 && f[idx(c)] > 0; ++s)
                for (int k = 0; k < 4; ++k) {
                    const C n{c.x + DX[k], c.y + DY[k]};
                    if (pocket().walkable(n.x, n.y) && f[idx(n)] == f[idx(c)] - 1) { c = n; break; }
                }
            Actor a;
            a.id = 1;
            a.shoots = false;
            centre_of(cfg(), c, a.x, a.y);
            a.home_x = a.x, a.home_y = a.y;
            actors_.push_back(a);
            break;
        }
        case Intr::Degenerate: case Intr::kCount: break;  // built each tick
    }
}

void Game::walk_to_point(Actor& a, int64_t px, int64_t py, int speed) {
    const int64_t dx = px - a.x, dy = py - a.y;
    const double len = std::sqrt(static_cast<double>(dx) * dx + static_cast<double>(dy) * dy);
    if (len < 1) return;
    if (len <= speed) { a.x = px, a.y = py; return; }
    a.x += static_cast<int64_t>(std::llround(dx * speed / len));
    a.y += static_cast<int64_t>(std::llround(dy * speed / len));
}

// Follows the distance field when standing on a walkable cell; walks straight otherwise (outside the disc).
void Game::walk_to_cell(Actor& a, C goal, int speed) {
    int64_t gx, gy;
    centre_of(cfg(), goal, gx, gy);
    const auto c = cell_of_actor(a);
    if (!c || !pocket().walkable(c->x, c->y)) return walk_to_point(a, gx, gy, speed);
    if (*c == goal) return walk_to_point(a, gx, gy, speed);
    const auto& f = field(goal);
    if (f[idx(*c)] < 0) return walk_to_point(a, gx, gy, speed);
    for (int k = 0; k < 4; ++k) {
        const C n{c->x + DX[k], c->y + DY[k]};
        if (!pocket().walkable(n.x, n.y) || f[idx(n)] != f[idx(*c)] - 1) continue;
        int64_t nx, ny;
        centre_of(cfg(), n, nx, ny);
        return walk_to_point(a, nx, ny, speed);
    }
}

void Game::move_intruders() {
    const int speed = kWalkCmPerTick * static_cast<int>(pocket().intruder_speed_pct()) / 100;
    const C obj = objective();
    out_.clear();
    if (intr_ == Intr::Degenerate) {
        // Nonsense input: extreme coordinates, id 0 and 65535, duplicate ids, ids that change every tick,
        // teleporting between the pocket and the far corners, a point exactly on the disc edge.
        const uint64_t tick = pocket().tick();
        int64_t ox, oy;
        centre_of(cfg(), obj, ox, oy);
        out_.push_back({0, clamp32(ox), clamp32(oy)});
        out_.push_back({65535, clamp32(ox + 200), clamp32(oy)});
        const int32_t hi = g_extreme ? INT32_MAX : 1000000000, lo = g_extreme ? INT32_MIN : -1000000000;
        out_.push_back({9, hi, hi});
        out_.push_back({10, lo, lo});
        out_.push_back({11, lo, hi});
        out_.push_back({12, clamp32(ox), clamp32(oy + 400)});
        out_.push_back({12, clamp32(ox + 3000), clamp32(oy - 1000)});  // duplicate id, other place
        out_.push_back({static_cast<uint16_t>(100 + tick % 5), clamp32(ox - 800), clamp32(oy)});  // flapping id
        out_.push_back({13, clamp32(static_cast<int64_t>(cfg().centre_x_cm) + cfg().radius_cm), cfg().centre_y_cm});  // exactly on the edge
        out_.push_back({14, clamp32(static_cast<int64_t>(cfg().centre_x_cm) + cfg().radius_cm + 1), cfg().centre_y_cm});  // one cm outside
        if (tick % 7 == 0) actors_.assign(1, Actor{15, ox, oy, 0, 0, false, 0});
        if (actors_.empty()) actors_.push_back(Actor{15, ox, oy, 0, 0, false, 0});
        if (tick % 7 == 0) {  // teleport
            actors_[0].x = cfg().centre_x_cm + (rng_.below(16000) - 8000);
            actors_[0].y = cfg().centre_y_cm + (rng_.below(16000) - 8000);
        }
        out_.push_back({15, clamp32(actors_[0].x), clamp32(actors_[0].y)});
        return;
    }
    for (Actor& a : actors_) {
        if (a.dead()) {
            if (--a.respawn_in == 0) a.hp = kIntruderHp, a.x = a.home_x, a.y = a.home_y;
            continue;
        }
        const auto me = cell_of_actor(a);
        switch (intr_) {
            case Intr::Sprint: case Intr::Swarm: {
                const C from = me.value_or(obj);
                if (auto u = nearest_alive_unit(from); u && !(me && cheb(*me, *u) <= 3)) walk_to_cell(a, *u, speed);
                break;
            }
            case Intr::Camp: case Intr::Loiter: walk_to_cell(a, {obj.x + 2, obj.y}, speed); break;
            case Intr::Snipe: walk_to_cell(a, snipe_spot_, speed); break;
            case Intr::CoverHug: {
                if (t_ % 120 == 0)  // hop to the cover cell nearest the Argo
                    if (auto u = nearest_alive_unit(me.value_or(obj)))
                        if (auto c = nearest_cover(*u, N, *u); c) hug_spot_ = *c;
                walk_to_cell(a, hug_spot_, speed);
                break;
            }
            case Intr::InOut:  // 80 ticks in, 80 ticks out, repeatedly
                if ((t_ / 80) % 2 == 0) walk_to_cell(a, {obj.x + 3, obj.y}, speed);
                else walk_to_point(a, a.home_x, a.home_y, speed);
                break;
            default: break;  // Still
        }
        out_.push_back({a.id, clamp32(a.x), clamp32(a.y)});
    }
}

// Real-time players are not the pocket's to kill, so the harness applies what the pocket reports.
void Game::apply_hits(const StepEvents& ev) {
    if (intr_ == Intr::Degenerate) return;  // its ids are nonsense on purpose
    for (const Hit& h : ev.hits)
        for (Actor& a : actors_) {
            if (a.id != h.target || a.dead()) continue;
            a.hp -= h.damage;
            if (a.hp <= 0) a.respawn_in = kRespawnTicks, ++deaths_;
            if (g_splash_pct > 0 && h.damage > 0) {
                const auto at = cell_of_actor(a);
                for (Actor& o : actors_) {
                    if (&o == &a || o.dead() || !at) continue;
                    const auto oc = cell_of_actor(o);
                    if (!oc || cheb(*at, *oc) > 3) continue;
                    o.hp -= h.damage * g_splash_pct / 100;
                    if (o.hp <= 0) o.respawn_in = kRespawnTicks, ++deaths_;
                }
            }
        }
}

void Game::intruders_shoot() {
    for (Actor& a : actors_) {
        if (!a.shoots || a.dead()) continue;
        const auto me = cell_of_actor(a);
        if (!me || !pocket().inside(clamp32(a.x), clamp32(a.y))) continue;
        if (--a.cd > 0) continue;
        int best = -1, bd = 1 << 30;
        for (size_t i = 0; i < pocket().units().size(); ++i) {
            if (!pocket().units()[i].alive()) continue;
            const int d = cheb(*me, unit_cell(i));
            if (d <= kShotRange && d < bd && los(pocket(), *me, unit_cell(i))) bd = d, best = static_cast<int>(i);
        }
        if (best < 0) { a.cd = 0; continue; }
        a.cd = kShotCooldown;
        if (rng_.below(100) >= kShotPct) continue;
        const int hp_before = pocket().units()[static_cast<size_t>(best)].hp;
        pocket().damage_unit(static_cast<unsigned>(best), g_shot_damage);
        intr_dmg_ += hp_before - pocket().units()[static_cast<size_t>(best)].hp;
    }
}

// ---- the Argo ---------------------------------------------------------------------------------

std::vector<Intruder> Game::visible_to_argo() {
    std::vector<Intruder> vis;
    for (const Intruder& in : out_) {
        if (!pocket().inside(in.x_cm, in.y_cm)) continue;
        const auto c = cell_of(in.x_cm, in.y_cm);
        if (!c) continue;
        bool seen = false;
        for (size_t i = 0; i < pocket().units().size() && !seen; ++i)
            seen = pocket().units()[i].alive() && cheb(*c, unit_cell(i)) <= cfg().range_cells && los(pocket(), unit_cell(i), *c);
        if (seen) vis.push_back(in);
    }
    std::sort(vis.begin(), vis.end(), [](const Intruder& a, const Intruder& b) { return a.id < b.id; });
    vis.erase(std::unique(vis.begin(), vis.end(), [](const Intruder& a, const Intruder& b) { return a.id == b.id; }), vis.end());
    return vis;
}

void Game::send(size_t unit, const std::vector<Order>& orders) {
    const Submit want = expected_submit(pocket(), static_cast<unsigned>(unit), orders);
    const Submit got = pocket().submit(static_cast<unsigned>(unit), orders);
    rep_.cov.submit[static_cast<size_t>(got)] = true;
    if (got != want)
        fail(std::string("submit returned ") + kSubmitName[static_cast<size_t>(got)] + ", expected " + kSubmitName[static_cast<size_t>(want)]);
}

// Nearest covered, walkable cell within `within` (Chebyshev) of `from` that is nearer `toward` than `from` is.
std::optional<C> Game::nearest_cover(C from, int within, C toward) {
    std::optional<C> best;
    int bd = 1 << 30;
    for (int y = 0; y < N; ++y)
        for (int x = 0; x < N; ++x) {
            const C c{x, y};
            if (!pocket().covered(x, y) || !pocket().walkable(x, y) || cheb(c, from) > within) continue;
            const int d = cheb(c, toward) * 64 + cheb(c, from);
            if (d < bd) bd = d, best = c;
        }
    return best;
}

std::vector<Order> Game::rush(size_t u, const std::vector<Intruder>& vis) {
    static const int off[4][2] = {{0, 0}, {1, 0}, {-1, 0}, {0, 1}};
    const C o = objective();
    std::vector<Order> r{mv({o.x + off[u][0], o.y + off[u][1]})};
    if (!vis.empty()) r.push_back(atk(vis.front().id));
    return r;
}

std::vector<Order> Game::turtle(size_t u, const std::vector<Intruder>& vis) {
    std::vector<Order> r;
    const C me = unit_cell(u);
    if (!pocket().covered(me.x, me.y))
        if (auto c = nearest_cover(me, 4, me)) r.push_back(mv(*c));
    r.push_back(ow());
    for (size_t k = 0; k < 2 && !vis.empty(); ++k) r.push_back(atk(vis.front().id));
    return r;
}

std::vector<Order> Game::cover_advance(size_t u, const std::vector<Intruder>& vis) {
    const C me = unit_cell(u), o = objective();
    std::vector<Order> r;
    auto c = nearest_cover(me, 5, o);
    if (c && cheb(*c, o) < cheb(me, o)) r.push_back(mv(*c));
    else r.push_back(mv(o));
    if (!vis.empty()) r.push_back(atk(vis.front().id));
    return r;
}

void Game::plan_argo() {
    const auto vis = visible_to_argo();
    for (size_t u = 0; u < pocket().units().size(); ++u) {
        switch (argo_) {
            case Argo::Rusher: send(u, rush(u, vis)); break;
            case Argo::OverwatchTurtle: send(u, turtle(u, vis)); break;
            case Argo::CoverAdvance: send(u, cover_advance(u, vis)); break;
            case Argo::FocusFire: {
                if (vis.empty()) { send(u, rush(u, vis)); break; }
                send(u, {atk(vis.front().id), atk(vis.front().id), atk(vis.front().id)});
                break;
            }
            case Argo::Split: send(u, u < 2 ? rush(u, vis) : turtle(u, vis)); break;
            case Argo::Wanderer: {  // takes the objective, then walks back to the landing zone once a turn has been held
                if (mission_->turns_held() > 0) {
                    const auto& st = mission_->arena().starts[u];
                    send(u, {mv({st.first, st.second})});
                } else {
                    send(u, rush(u, vis));
                }
                break;
            }
            case Argo::Idle: break;
            case Argo::SpamInvalid: {
                // Every submit error in turn, on every unit; every third round also a real advance.
                switch ((spam_round_ + static_cast<int>(u)) % 4) {
                    case 0: send(u, {mv({0, 0})}); break;                                  // outside the disc: bad cell
                    case 1: send(u, std::vector<Order>(kMaxOrders + 1, ow())); break;     // too many
                    case 2: send(u, {mv({255, 255})}); break;                              // far outside the grid
                    default: send(u, rush(u, vis)); break;
                }
                send(pocket().units().size() + u, {ow()});  // no such unit
                send(u, std::vector<Order>(kMaxOrders, ow()));  // exactly the limit: ok
                break;
            }
            case Argo::kCount: break;
        }
    }
    ++spam_round_;
}

// ---- per-tick checks -------------------------------------------------------------------------

void Game::check(const StepEvents& ev, const Before& b) {
    Pocket& p = pocket();
    const Config& c = cfg();
    Coverage& cov = rep_.cov;
    const bool closed_now = p.status() != Status::kOpen;

    if (p.tick() != b.tick + 1) fail("tick did not advance by one");
    const Clock before = clock_at(c, p.opened_tick(), b.tick), after = clock_at(c, p.opened_tick(), p.tick());
    const Clock live = p.clock();
    if (live.round != after.round || live.phase != after.phase || live.ticks_left != after.ticks_left) fail("clock() disagrees with clock_at");
    if (after.ticks_in_phase + after.ticks_left != (after.phase == Phase::kOpen ? c.open_ticks : c.argo_turn_ticks)) fail("clock phase length wrong");
    if (p.status() == Status::kExpired) {
        if (p.tick() - p.opened_tick() != c.lifetime_ticks) fail("expired at the wrong tick");
        return;  // the pocket returns early on expiry: no events, no unit work
    }
    if (p.tick() - p.opened_tick() >= c.lifetime_ticks) fail("still open past its lifetime");
    if (ev.phase_changed != (before.phase != after.phase)) fail("phase_changed disagrees with the clock");

    // Who is inside: events must be the exact set difference of the ids given.
    std::vector<uint16_t> inside_now;
    for (const Intruder& in : out_) if (p.inside(in.x_cm, in.y_cm)) inside_now.push_back(in.id);
    std::sort(inside_now.begin(), inside_now.end());
    inside_now.erase(std::unique(inside_now.begin(), inside_now.end()), inside_now.end());
    std::vector<uint16_t> want_in, want_out;
    std::set_difference(inside_now.begin(), inside_now.end(), inside_prev_.begin(), inside_prev_.end(), std::back_inserter(want_in));
    std::set_difference(inside_prev_.begin(), inside_prev_.end(), inside_now.begin(), inside_now.end(), std::back_inserter(want_out));
    if (ev.entered != want_in) fail("entered events do not match the ids that crossed in");
    if (ev.left != want_out) fail("left events do not match the ids that crossed out");
    cov.entered = cov.entered || !ev.entered.empty();
    cov.left = cov.left || !ev.left.empty();
    inside_prev_ = inside_now;

    // Units.
    for (size_t i = 0; i < p.units().size(); ++i) {
        const Unit& u = p.units()[i];
        const Unit& o = b.units[i];
        if (u.hp < 0 || u.hp > c.unit_hp) fail("unit hp out of range");
        if (u.hp > o.hp) fail("unit hp went up");
        if (u.ap > c.ap_per_turn) fail("unit ap above the per-turn allowance");
        if (u.alive() && !p.walkable(u.cx, u.cy)) fail("living unit on a blocked cell");
        if (!o.alive() && (u.cx != o.cx || u.cy != o.cy || u.hp != 0)) fail("dead unit moved or revived");
        if (cheb({u.cx, u.cy}, {o.cx, o.cy}) > 1 || (u.cx != o.cx && u.cy != o.cy)) fail("unit moved more than one cell in a tick");
        for (size_t j = i + 1; j < p.units().size(); ++j)
            if (u.alive() && p.units()[j].alive() && u.cx == p.units()[j].cx && u.cy == p.units()[j].cy) fail("two living units share a cell");
        if (p.unit_armed(i)) {
            if (!u.alive()) fail("a dead unit is armed");
            cov.ow_armed = true;
        }
        if (ev.phase_changed && after.phase == Phase::kArgoTurn && b.armed[i] && !p.unit_armed(i)) cov.ow_lapsed = true;
        if (ev.phase_changed && after.phase == Phase::kArgoTurn && p.unit_armed(i)) fail("overwatch survived into the Argo turn");
    }
    // Hits: bounds, the per-target-per-round cap, targets that exist.
    for (const Hit& h : ev.hits) {
        ++hits_;
        if (h.unit >= p.units().size()) { fail("hit from a unit that does not exist"); continue; }
        if (!p.units()[h.unit].alive()) fail("a dead unit scored a hit");
        if (h.damage < 0 || h.damage > c.damage) fail("hit damage out of range");
        if (h.capped != (h.damage < c.damage)) fail("capped flag disagrees with the damage");
        if (!std::binary_search(inside_now.begin(), inside_now.end(), h.target)) fail("hit on an id that is not inside the disc");
        int32_t& sum = dealt_[{after.round, h.target}];
        sum += h.damage;
        if (sum > c.max_damage_per_target_per_round) fail("per-target damage cap exceeded in one round");
        argo_dmg_ += h.damage;
        if (h.capped) { ++capped_; cov.capped = true; }
        if (h.overwatch) cov.ow_fired = true;
    }

    // Status moves forward only (we only ever call step() on an open pocket).
    if (b.status != Status::kOpen) fail("stepped a closed pocket");

    // Mission hold counter, recomputed independently.
    const uint32_t need = 2;  // objective_turns in the spec below
    const uint32_t held = mission_->turns_held();
    if (ev.phase_changed && after.phase == Phase::kOpen) {
        bool unit_on = false, contested = false;
        for (const Unit& u : p.units()) unit_on = unit_on || (u.alive() && u.cx == objective().x && u.cy == objective().y);
        for (const Intruder& in : out_) {
            const auto ic = p.cell_of(in.x_cm, in.y_cm);
            contested = contested || (ic && p.inside(in.x_cm, in.y_cm) &&
                                      std::max(std::abs(ic->first - objective().x), std::abs(ic->second - objective().y)) <= Mission::kContestCells);
        }
        const uint32_t want = (unit_on && !contested) ? b.held + 1 : 0;
        if (held != want) fail("turns_held is " + std::to_string(held) + ", expected " + std::to_string(want));
        if (want > b.held) cov.held_inc = true;
        if (b.held > 0 && want == 0 && unit_on && contested) cov.held_reset_contest = true;
        if (b.held > 0 && want == 0 && !unit_on) cov.held_reset_left = true;
        if ((want >= need) != (p.status() == Status::kWon)) fail("mission win does not match the hold counter");
    } else if (held != b.held) {
        fail("turns_held changed outside a turn boundary");
    }
    if (closed_now && p.status() == Status::kWon) cov.won_by_mission = true;
}

GameResult Game::play(Stat* stat) {
    MissionSpec spec;
    spec.seed = seed_;
    spec.site_x_cm = static_cast<int32_t>((seed_ % 7) * 100000) - 300000;
    spec.site_y_cm = static_cast<int32_t>((seed_ % 5) * 70000) - 140000;
    spec.open_tick = 1000 + seed_ * 13;
    spec.units = 4;
    spec.objective_turns = 2;
    mission_ = Mission::spawn(spec);
    GameResult res;
    if (!mission_) { fail("Mission::spawn refused a valid spec"); return res; }
    setup_actors();
    rep_.cov.status_open = true;

    const uint64_t guard = cfg().lifetime_ticks + 10;
    uint64_t h = 0xcbf29ce484222325ull;
    auto fold = [&h](uint64_t v) { h = (h ^ v) * 0x100000001b3ull; };
    for (; t_ < guard && pocket().status() == Status::kOpen; ++t_) {
        Pocket& p = pocket();
        const Clock now = p.clock();
        if (now.phase == Phase::kOpen && now.ticks_in_phase == kPlanAt) plan_argo();
        const uint32_t pct = p.intruder_speed_pct();
        if (pct != (now.phase == Phase::kArgoTurn ? cfg().intruder_speed_pct_during_turn : 100u)) fail("intruder_speed_pct wrong for the phase");
        (pct == 100 ? rep_.cov.speed_full : rep_.cov.speed_slow) = true;
        move_intruders();
        intruders_shoot();
        if (p.status() != Status::kOpen) { res.status = p.status(); break; }  // intruders wiped the Argo before the step
        Before b{p.tick(), p.status(), mission_->turns_held(), {p.units().begin(), p.units().end()}, {}, now.phase};
        for (size_t i = 0; i < p.units().size(); ++i) b.armed.push_back(p.unit_armed(i));
        const StepEvents ev = mission_->step(out_);
        apply_hits(ev);
        check(ev, b);
        fold(p.state_hash());
        fold(ev.hits.size() * 1000003 + mission_->turns_held());
        for (const Hit& hit : ev.hits) fold((static_cast<uint64_t>(hit.unit) << 32) ^ (static_cast<uint64_t>(hit.target) << 8) ^ static_cast<uint64_t>(hit.damage));
    }
    Pocket& p = pocket();
    if (p.status() == Status::kOpen) fail("pocket still open after its lifetime (hang)");
    res.status = p.status();
    res.ticks = t_;
    res.trace = h;
    fold(static_cast<uint64_t>(res.status));
    res.trace = h;

    // A closed pocket does nothing.
    {
        const uint64_t hash = p.state_hash(), tick = p.tick();
        const std::vector<Order> one{ow()};
        const Submit s = p.submit(0, one);
        rep_.cov.submit[static_cast<size_t>(s)] = true;
        if (s != Submit::kClosed) fail("submit on a closed pocket was not kClosed");
        p.damage_unit(0, 5);
        p.complete();
        const StepEvents ev = p.step(out_);
        if (!ev.hits.empty() || !ev.entered.empty() || !ev.left.empty() || ev.phase_changed) fail("closed pocket produced events");
        if (p.state_hash() != hash || p.tick() != tick) fail("closed pocket changed state");
    }

    Coverage& cov = rep_.cov;
    switch (res.status) {
        case Status::kWon: cov.won = true; break;
        case Status::kWiped: cov.wiped = true; break;
        case Status::kExpired: cov.expired = true; break;
        case Status::kOpen: break;
    }
    if (stat) {
        ++stat->games;
        stat->won += res.status == Status::kWon;
        stat->wiped += res.status == Status::kWiped;
        stat->expired += res.status == Status::kExpired;
        stat->ticks_closed += res.ticks;
        stat->argo_damage += argo_dmg_;
        stat->intruder_damage += intr_dmg_;
        stat->intruder_deaths += deaths_;
        stat->argo_hits += hits_;
        stat->capped_hits += capped_;
    }
    if (verbose_)
        std::printf("  %-40s status=%d ticks=%llu hits=%ld capped=%ld argo_dmg=%ld intr_dmg=%ld\n", tag_.c_str(), static_cast<int>(res.status),
                    static_cast<unsigned long long>(res.ticks), hits_, capped_, argo_dmg_, intr_dmg_);
    return res;
}

// ---- scenarios (run once) ---------------------------------------------------------------------

Mission spawn_ok(Report& rep, uint64_t seed) {
    MissionSpec spec;
    spec.seed = seed;
    auto m = Mission::spawn(spec);
    if (!m) {
        std::fprintf(stderr, "Mission::spawn refused the default spec\n");
        rep.fail("Mission::spawn refused the default spec");
        std::exit(1);
    }
    return std::move(*m);
}

void scenario_lifecycle(Report& rep) {
    const std::vector<Intruder> none;
    {  // complete() on an open pocket wins; everything after is inert
        Mission m = spawn_ok(rep, 1);
        Pocket& p = m.pocket();
        for (int i = 0; i < 10; ++i) m.step(none);
        if (p.status() != Status::kOpen) rep.fail("lifecycle: not open after 10 ticks");
        p.complete();
        if (p.status() != Status::kWon) rep.fail("lifecycle: complete() did not win");
        else rep.cov.won_by_complete = true;
        rep.cov.won = true;
        const uint64_t hsh = p.state_hash();
        p.damage_unit(0, 100);
        p.complete();
        m.step(none);
        if (p.state_hash() != hsh || p.status() != Status::kWon) rep.fail("lifecycle: a won pocket changed");
    }
    {  // killing every unit wipes; complete() afterwards changes nothing; hp never rises
        Mission m = spawn_ok(rep, 2);
        Pocket& p = m.pocket();
        p.damage_unit(0, 0);
        p.damage_unit(0, -50);
        p.damage_unit(99, 10);
        if (p.units()[0].hp != p.config().unit_hp) rep.fail("lifecycle: non-positive or bad-unit damage changed hp");
        for (unsigned i = 0; i < p.units().size(); ++i) {
            if (p.status() != Status::kOpen) rep.fail("lifecycle: wiped before the last unit died");
            p.damage_unit(i, 10000);
        }
        if (p.status() != Status::kWiped) rep.fail("lifecycle: all units dead but not wiped");
        p.complete();
        if (p.status() != Status::kWiped) rep.fail("lifecycle: complete() overrode wiped");
        rep.cov.wiped = true;
    }
    {  // idle for the full lifetime: expires at exactly lifetime_ticks
        Mission m = spawn_ok(rep, 3);
        Pocket& p = m.pocket();
        const uint32_t life = p.config().lifetime_ticks;
        for (uint32_t i = 0; i + 1 < life; ++i) m.step(none);
        if (p.status() != Status::kOpen) rep.fail("lifecycle: expired early");
        m.step(none);
        if (p.status() != Status::kExpired) rep.fail("lifecycle: not expired at lifetime_ticks");
        else rep.cov.expired = true;
    }
    {  // cover cuts damage to an Argo unit by cover_damage_cut_pct; open ground does not
        Config cfg;
        std::vector<uint8_t> blocked(static_cast<size_t>(N) * N, 0), cover(static_cast<size_t>(N) * N, 0);
        cover[static_cast<size_t>(32 * N + 32)] = 1;
        const std::pair<uint8_t, uint8_t> starts[] = {{32, 32}, {33, 32}};
        auto p = Pocket::open(cfg, 7, 0, blocked, starts, cover);
        if (!p) { rep.fail("lifecycle: could not open a plain arena"); return; }
        p->damage_unit(0, 20);
        p->damage_unit(1, 20);
        const int in_cover = cfg.unit_hp - static_cast<int>(20 * (100 - cfg.cover_damage_cut_pct) / 100);
        if (p->units()[0].hp != in_cover) rep.fail("lifecycle: damage to a unit in cover is not cut by cover_damage_cut_pct");
        if (p->units()[1].hp != cfg.unit_hp - 20) rep.fail("lifecycle: damage on open ground was altered");
    }
}

void scenario_rejections(Report& rep) {
    const std::vector<uint8_t> clear(static_cast<size_t>(N) * N, 0);
    const std::pair<uint8_t, uint8_t> one[] = {{32, 32}};
    auto refuses = [&](const char* what, const Config& cfg, std::vector<uint8_t> blocked, std::vector<std::pair<uint8_t, uint8_t>> starts) {
        if (Pocket::open(cfg, 1, 0, std::move(blocked), starts)) rep.fail(std::string("rejections: Pocket::open accepted ") + what);
    };
    if (!Pocket::open(Config{}, 1, 0, clear, one)) rep.fail("rejections: a valid pocket was refused");
    Config c;
    c = Config{}; c.open_ticks = 0; refuses("open_ticks 0", c, clear, {{32, 32}});
    c = Config{}; c.argo_turn_ticks = 0; refuses("argo_turn_ticks 0", c, clear, {{32, 32}});
    c = Config{}; c.radius_cm = 0; refuses("radius 0", c, clear, {{32, 32}});
    c = Config{}; c.radius_cm = 6401; refuses("radius over the grid", c, clear, {{32, 32}});
    c = Config{}; c.hit_pct = 101; refuses("hit_pct 101", c, clear, {{32, 32}});
    c = Config{}; c.unit_hp = 0; refuses("unit_hp 0", c, clear, {{32, 32}});
    c = Config{}; c.overwatch_arm_ticks = 0; refuses("overwatch_arm_ticks 0", c, clear, {{32, 32}});
    refuses("a short blocked mask", Config{}, std::vector<uint8_t>(10, 0), {{32, 32}});
    refuses("no starts", Config{}, clear, {});
    refuses("five starts", Config{}, clear, {{30, 32}, {31, 32}, {32, 32}, {33, 32}, {34, 32}});
    refuses("a start outside the disc", Config{}, clear, {{0, 0}});
    refuses("a start outside the grid", Config{}, clear, {{64, 64}});
    refuses("two units on one cell", Config{}, clear, {{32, 32}, {32, 32}});
    std::vector<uint8_t> wall = clear;
    wall[static_cast<size_t>(32 * N + 32)] = 1;
    refuses("a start on a wall", Config{}, wall, {{32, 32}});
    MissionSpec s;
    s.units = 0;
    if (Mission::spawn(s)) rep.fail("rejections: Mission::spawn accepted 0 units");
    s.units = kMaxUnits + 1;
    if (Mission::spawn(s)) rep.fail("rejections: Mission::spawn accepted too many units");
    s = MissionSpec{};
    s.objective_turns = 0;
    if (Mission::spawn(s)) rep.fail("rejections: Mission::spawn accepted objective_turns 0");
    // The arena generator's promises, over many seeds.
    for (uint64_t seed = 0; seed < 200; ++seed) {
        const Config cfg;
        const Arena a = generate_arena(seed, cfg, 4);
        auto p = Pocket::open(cfg, seed, 0, a.blocked, a.starts, a.cover);
        if (!p) { rep.fail("arena " + std::to_string(seed) + ": starts rejected by the pocket"); continue; }
        if (!p->walkable(a.objective_x, a.objective_y)) rep.fail("arena " + std::to_string(seed) + ": objective not walkable");
        const auto d = distance_field(*p, {a.objective_x, a.objective_y});
        for (int y = 0; y < N; ++y)
            for (int x = 0; x < N; ++x)
                if (p->walkable(x, y) && d[idx({x, y})] < 0) rep.fail("arena " + std::to_string(seed) + ": a walkable cell is cut off from the objective");
        for (auto [sx, sy] : a.starts)
            if (d[idx({sx, sy})] < 0) rep.fail("arena " + std::to_string(seed) + ": a start cannot reach the objective");
        if (a.cover.size() != static_cast<size_t>(N) * N) rep.fail("arena: cover mask wrong size");
        if (generate_arena(seed, cfg, 4).blocked != a.blocked) rep.fail("arena " + std::to_string(seed) + ": generation is not deterministic");
    }
}

struct CoverResult { double open_rate = 0, cover_rate = 0; long open_shots = 0, cover_shots = 0; };

// A unit fires at an intruder standing still, once on open ground and once in cover; the hit rates
// must differ by about cover_hit_penalty_pct. Shots are counted from AP spent (2 each); the cap is lifted.
CoverResult scenario_cover(Report& rep) {
    CoverResult res;
    for (int in_cover = 0; in_cover < 2; ++in_cover) {
        long shots = 0, hit = 0;
        for (uint64_t seed = 0; seed < 600; ++seed) {
            Config cfg;
            cfg.max_damage_per_target_per_round = 1 << 20;
            cfg.damage = 1;
            cfg.unit_hp = 30000;
            std::vector<uint8_t> blocked(static_cast<size_t>(N) * N, 0), cover(static_cast<size_t>(N) * N, 0);
            cover[static_cast<size_t>(32 * N + 36)] = 1;
            const std::pair<uint8_t, uint8_t> start[] = {{30, 32}};
            auto p = Pocket::open(cfg, seed, 0, blocked, start, cover);
            if (!p) { rep.fail("cover scenario: open failed"); return res; }
            const C at{in_cover ? 36 : 35, 32};
            int64_t x, y;
            centre_of(cfg, at, x, y);
            const Intruder target{1, clamp32(x), clamp32(y)};
            std::vector<Order> orders(3, atk(1));
            p->submit(0, orders);
            for (int t = 0; t < 240; ++t) {
                const StepEvents ev = p->step(std::span<const Intruder>(&target, 1));
                for (const Hit& h : ev.hits) hit += !h.overwatch;
            }
            shots += (cfg.ap_per_turn - p->units()[0].ap) / cfg.attack_ap;
        }
        (in_cover ? res.cover_shots : res.open_shots) = shots;
        (in_cover ? res.cover_rate : res.open_rate) = shots ? 100.0 * static_cast<double>(hit) / static_cast<double>(shots) : 0;
    }
    if (res.open_shots == 0 || res.cover_shots == 0) rep.fail("cover scenario: no shots were fired");
    if (res.cover_rate > res.open_rate - 10.0) rep.fail("cover does not lower the hit rate by about the configured penalty");
    return res;
}

}  // namespace

int main(int argc, char** argv) {
    int seeds = 40;
    uint64_t seed0 = 1;
    bool verbose = false;
    for (int i = 1; i < argc; ++i) {
        if (!std::strcmp(argv[i], "--seeds") && i + 1 < argc) seeds = std::atoi(argv[++i]);
        else if (!std::strcmp(argv[i], "--seed0") && i + 1 < argc) seed0 = std::strtoull(argv[++i], nullptr, 10);
        else if (!std::strcmp(argv[i], "--verbose")) verbose = true;
        else if (!std::strcmp(argv[i], "--extreme")) g_extreme = true;
        else if (!std::strcmp(argv[i], "--swarm-size") && i + 1 < argc) g_swarm_size = std::atoi(argv[++i]);
        else if (!std::strcmp(argv[i], "--splash") && i + 1 < argc) g_splash_pct = std::atoi(argv[++i]);
        else if (!std::strcmp(argv[i], "--shot-damage") && i + 1 < argc) g_shot_damage = std::atoi(argv[++i]);
        else {
            std::fprintf(stderr, "usage: playtest_pocket [--seeds N] [--seed0 S] [--verbose] [--extreme] [--shot-damage N] [--swarm-size N] [--splash PCT]\n");
            return 2;
        }
    }
    if (g_shot_damage < 1 || g_shot_damage > 1000) return std::fprintf(stderr, "--shot-damage must be 1..1000\n"), 2;
    if (seeds < 1) return std::fprintf(stderr, "--seeds must be at least 1\n"), 2;

    const auto t0 = std::chrono::steady_clock::now();
    auto* rep_ptr = new Report;
    Report& rep = *rep_ptr;
    int determinism_failures = 0;
    long games = 0;

    scenario_lifecycle(rep);
    scenario_rejections(rep);
    const CoverResult cover = scenario_cover(rep);

    for (size_t a = 0; a < kArgo; ++a)
        for (size_t i = 0; i < kIntr; ++i)
            for (int s = 0; s < seeds; ++s) {
                const uint64_t seed = seed0 + static_cast<uint64_t>(s);
                Game g1(rep, static_cast<Argo>(a), static_cast<Intr>(i), seed, verbose);
                const GameResult r1 = g1.play(&rep.stats[a][i]);
                ++games;
                // Replay with a fresh harness: same seed must give the same game (4 in 5 seeds, to save time).
                if (s % 5 != 4) {
                    Report scratch;
                    Game g2(scratch, static_cast<Argo>(a), static_cast<Intr>(i), seed, false);
                    const GameResult r2 = g2.play(nullptr);
                    if (r1.trace != r2.trace || r1.status != r2.status || r1.ticks != r2.ticks) {
                        ++determinism_failures;
                        rep.fail(std::string("determinism: ") + kArgoName[a] + " vs " + kIntrName[i] + " seed " + std::to_string(seed) + " differs on replay");
                    }
                }
            }

    // ---- output ----
    std::printf("Argo pocket playtest: %ld games (%d seeds x %zu x %zu pairings), %d replayed for determinism\n\n", games, seeds, kArgo, kIntr,
                static_cast<int>(games - games / 5));
    std::printf("Outcomes per pairing, Argo view: W won / X wiped / E expired (%%), mean ticks to close (20 ticks = 1 s)\n");
    std::printf("%-13s", "argo \\ intr");
    for (size_t i = 0; i < kIntr; ++i) std::printf("%-17s", kIntrName[i]);
    std::printf("\n");
    for (size_t a = 0; a < kArgo; ++a) {
        std::printf("%-13s", kArgoName[a]);
        for (size_t i = 0; i < kIntr; ++i) {
            const Stat& s = rep.stats[a][i];
            const double n = s.games ? s.games : 1;
            std::printf("%3.0f/%3.0f/%3.0f %4.0f  ", 100 * s.won / n, 100 * s.wiped / n, 100 * s.expired / n, static_cast<double>(s.ticks_closed) / n);
        }
        std::printf("\n");
    }
    std::printf("\nIntruder deaths per game (the Argo killing real-time players)\n");
    for (size_t a = 0; a < kArgo; ++a) {
        std::printf("%-13s", kArgoName[a]);
        for (size_t i = 0; i < kIntr; ++i) std::printf("%-17.2f", static_cast<double>(rep.stats[a][i].intruder_deaths) / (rep.stats[a][i].games ? rep.stats[a][i].games : 1));
        std::printf("\n");
    }
    std::printf("\nDamage per game (Argo dealt / intruders dealt to Argo), capped hits per game\n");
    for (size_t a = 0; a < kArgo; ++a) {
        std::printf("%-13s", kArgoName[a]);
        for (size_t i = 0; i < kIntr; ++i) {
            const Stat& s = rep.stats[a][i];
            const double n = s.games ? s.games : 1;
            std::printf("%4.0f/%-4.0f %4.1f   ", static_cast<double>(s.argo_damage) / n, static_cast<double>(s.intruder_damage) / n, static_cast<double>(s.capped_hits) / n);
        }
        std::printf("\n");
    }

    const Coverage& c = rep.cov;
    struct Row { const char* name; bool ok; };
    std::vector<Row> rows = {
        {"status Open observed", c.status_open}, {"status Won (objective held)", c.won_by_mission}, {"status Won (complete())", c.won_by_complete},
        {"status Wiped", c.wiped}, {"status Expired", c.expired}, {"overwatch armed", c.ow_armed}, {"overwatch fired a shot", c.ow_fired},
        {"overwatch lapsed at the turn", c.ow_lapsed}, {"damage cap triggered (Hit.capped)", c.capped},
        {"intruder entered the disc", c.entered}, {"intruder left the disc", c.left}, {"objective hold counter increased", c.held_inc},
        {"hold reset by a contesting intruder", c.held_reset_contest}, {"hold reset because the unit left", c.held_reset_left},
        {"intruder speed 100% in the open window", c.speed_full}, {"intruder slowed in the Argo turn", c.speed_slow},
    };
    for (size_t k = 0; k < c.submit.size(); ++k) rows.push_back({nullptr, c.submit[k]});
    std::printf("\nMechanics reached\n");
    int unreached = 0;
    for (size_t k = 0; k < rows.size(); ++k) {
        const std::string name = rows[k].name ? rows[k].name : std::string("Submit::") + kSubmitName[k - (rows.size() - c.submit.size())];
        std::printf("  [%s] %s\n", rows[k].ok ? "x" : " ", name.c_str());
        unreached += !rows[k].ok;
    }
    std::printf("Cover experiment: hit rate on open ground %.1f%% (%ld shots), in cover %.1f%% (%ld shots); config says %u%% and %u%%\n", cover.open_rate,
                cover.open_shots, cover.cover_rate, cover.cover_shots, Config{}.hit_pct, Config{}.hit_pct - Config{}.cover_hit_penalty_pct);

    // ---- findings ----
    std::vector<std::string> findings;
    auto pct = [](double part, double whole) { return whole > 0 ? 100.0 * part / whole : 0.0; };
    for (size_t a = 0; a < kArgo; ++a) {
        Stat t;
        for (size_t i = 0; i < kIntr; ++i) t.games += rep.stats[a][i].games, t.won += rep.stats[a][i].won, t.wiped += rep.stats[a][i].wiped, t.expired += rep.stats[a][i].expired;
        char buf[200];
        if (pct(t.won, t.games) > 90) std::snprintf(buf, sizeof buf, "Argo strategy '%s' wins %.0f%% of all games: dominant.", kArgoName[a], pct(t.won, t.games)), findings.emplace_back(buf);
        if (pct(t.wiped, t.games) > 90) std::snprintf(buf, sizeof buf, "Argo strategy '%s' is wiped in %.0f%% of all games: hopeless.", kArgoName[a], pct(t.wiped, t.games)), findings.emplace_back(buf);
        const bool advances = a == static_cast<size_t>(Argo::Rusher) || a == static_cast<size_t>(Argo::CoverAdvance) || a == static_cast<size_t>(Argo::Split);
        if (t.won == 0 && advances)
            findings.push_back(std::string("Argo strategy '") + kArgoName[a] + "' never completes the objective against anything.");
        const Stat& still = rep.stats[a][static_cast<size_t>(Intr::Still)];
        if (advances && still.won == 0)
            findings.push_back(std::string("Argo strategy '") + kArgoName[a] + "' cannot win even against a harmless idle intruder: objective timing may be too tight.");
    }
    for (size_t i = 0; i < kIntr; ++i) {
        Stat t;
        for (size_t a = 0; a < kArgo; ++a) t.games += rep.stats[a][i].games, t.won += rep.stats[a][i].won, t.wiped += rep.stats[a][i].wiped, t.expired += rep.stats[a][i].expired;
        char buf[200];
        if (pct(t.wiped, t.games) > 90) std::snprintf(buf, sizeof buf, "Intruder strategy '%s' wipes the Argo in %.0f%% of all games: dominant.", kIntrName[i], pct(t.wiped, t.games)), findings.emplace_back(buf);
        if (pct(t.won, t.games) > 90) std::snprintf(buf, sizeof buf, "Argo wins %.0f%% of games against intruder strategy '%s': it never stops the objective.", pct(t.won, t.games), kIntrName[i]), findings.emplace_back(buf);
    }
    for (size_t a = 0; a < kArgo; ++a)
        for (size_t i = 0; i < kIntr; ++i) {
            const Stat& s = rep.stats[a][i];
            if (!s.games) continue;
            const char* kind = pct(s.won, s.games) > 90 ? "Argo win" : pct(s.wiped, s.games) > 90 ? "Argo wipe" : nullptr;
            if (kind && a != static_cast<size_t>(Argo::Idle))
                findings.push_back(std::string("Pairing ") + kArgoName[a] + " vs " + kIntrName[i] + " is decided: " + kind + " in over 90% of games.");
        }
    {
        long hits = 0, capped = 0;
        for (size_t a = 0; a < kArgo; ++a)
            for (size_t i = 0; i < kIntr; ++i) hits += rep.stats[a][i].argo_hits, capped += rep.stats[a][i].capped_hits;
        char buf[200];
        std::snprintf(buf, sizeof buf, "The per-target damage cap swallowed %ld of %ld Argo hits (%.1f%%).", capped, hits, pct(static_cast<double>(capped), static_cast<double>(hits)));
        findings.emplace_back(buf);
    }
    if (std::abs(cover.open_rate - Config{}.hit_pct) > 8 || std::abs(cover.cover_rate - (Config{}.hit_pct - Config{}.cover_hit_penalty_pct)) > 8)
        findings.push_back("Observed hit rates differ from the configured hit_pct and cover penalty by more than 8 points.");
    if (!c.won_by_mission) findings.push_back("No Argo strategy won through the objective: the 'hold the objective' win condition is unreachable by these bots.");
    for (const Row& r : rows)
        if (!r.ok) findings.push_back(std::string("Unreached: ") + (r.name ? r.name : "a Submit result kind"));

    const double secs = std::chrono::duration<double>(std::chrono::steady_clock::now() - t0).count();
    std::printf("\nFailures: %d (determinism %d)\n", rep.failures, determinism_failures);
    for (const std::string& m : rep.messages) std::printf("  FAIL %s\n", m.c_str());
    std::printf("\nFINDINGS\n");
    if (findings.empty()) std::printf("  none\n");
    for (const std::string& f : findings) std::printf("  - %s\n", f.c_str());
    std::printf("\nruntime %.1f s\n", secs);
    const int status = (rep.failures > 0 || unreached > 0) ? 1 : 0;
    delete rep_ptr;
    return status;
}
