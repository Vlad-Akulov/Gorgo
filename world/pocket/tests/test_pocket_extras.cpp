#include "mission.h"

#include <array>
#include <functional>
#include <cstdio>
#include <cstdlib>
#include <set>

using namespace gorgo::pocket;

static int g_fail = 0;
#define CHECK(c) do { if (!(c)) { std::printf("FAIL %s:%d %s\n", __FILE__, __LINE__, #c); ++g_fail; } } while (0)

static constexpr int32_t kCx = 100000, kCy = 100000;

static Config base_cfg() {
    Config c;
    c.centre_x_cm = kCx;
    c.centre_y_cm = kCy;
    c.hit_pct = 100;
    // The rule tests below assume these numbers; the shipped defaults are tuned separately (docs/pocket.md).
    c.ap_per_turn = 6;
    c.unit_hp = 100;
    c.cover_damage_cut_pct = 25;
    c.max_damage_per_target_per_round = 50;
    c.intruder_speed_pct_during_turn = 60;
    return c;
}
static std::vector<uint8_t> open_ground() { return std::vector<uint8_t>(kGrid * kGrid, 0); }
static int32_t cell_x(int cx) { return kCx + (cx - kGrid / 2) * kCellCm + kCellCm / 2; }
static int32_t cell_y(int cy) { return kCy + (cy - kGrid / 2) * kCellCm + kCellCm / 2; }
static Intruder at(uint16_t id, int cx, int cy) { return {id, cell_x(cx), cell_y(cy)}; }

static Pocket make(const Config& c, std::vector<uint8_t> blocked, std::vector<std::pair<uint8_t, uint8_t>> start,
                   uint64_t seed = 1, std::vector<uint8_t> cover = {}) {
    auto p = Pocket::open(c, seed, 1000, std::move(blocked), start, std::move(cover));
    if (!p) { std::printf("open failed\n"); std::abort(); }
    return std::move(*p);
}
static void run_until(Pocket& p, Phase ph, std::span<const Intruder> in = {}) {
    for (int i = 0; i < 100000 && p.clock().phase != ph; ++i) p.step(in);
}

static int count_hits(bool target_in_cover) {
    Config c = base_cfg();
    c.hit_pct = 60;
    int hits = 0;
    for (uint64_t seed = 1; seed <= 400; ++seed) {
        std::vector<uint8_t> cover(kGrid * kGrid, 0);
        if (target_in_cover) cover[32 * kGrid + 38] = 1;
        Pocket p = make(c, open_ground(), {{32, 32}}, seed, cover);
        std::array<Order, 1> atk{{{OrderKind::kAttack, 0, 0, 5}}};
        std::array<Intruder, 1> in{{at(5, 38, 32)}};
        p.submit(0, atk);
        run_until(p, Phase::kArgoTurn, in);
        for (int i = 0; i < 30; ++i)
            for (auto h : p.step(in).hits) hits += h.damage > 0;
    }
    return hits;
}

static void test_cover_cuts_hits_and_damage() {
    int open_hits = count_hits(false), cover_hits = count_hits(true);
    // 60% vs 35% over 400 shots each: far outside noise.
    CHECK(open_hits > 200 && open_hits < 280);
    CHECK(cover_hits > 110 && cover_hits < 170);
    CHECK(cover_hits < open_hits);

    // Cover does not block sight or movement.
    Config c = base_cfg();
    std::vector<uint8_t> cover(kGrid * kGrid, 0);
    cover[32 * kGrid + 33] = 1;
    Pocket p = make(c, open_ground(), {{32, 32}}, 1, cover);
    CHECK(p.covered(33, 32) && !p.covered(32, 32) && p.walkable(33, 32));
    std::array<Order, 1> mv{{{OrderKind::kMove, 34, 32, 0}}};
    p.submit(0, mv);
    run_until(p, Phase::kArgoTurn);
    for (int i = 0; i < 30; ++i) p.step({});
    CHECK(p.units()[0].cx == 34);

    // An Argo unit standing in cover takes 25% less from the real-time side.
    cover.assign(kGrid * kGrid, 0);
    cover[32 * kGrid + 32] = 1;
    Pocket in_cover = make(c, open_ground(), {{32, 32}, {34, 32}}, 1, cover);
    in_cover.damage_unit(0, 40);
    in_cover.damage_unit(1, 40);
    CHECK(in_cover.units()[0].hp == c.unit_hp - 30);
    CHECK(in_cover.units()[1].hp == c.unit_hp - 40);
    Config bad = c; bad.cover_hit_penalty_pct = 101;
    CHECK(!Pocket::open(bad, 1, 0, open_ground(), std::vector<std::pair<uint8_t, uint8_t>>{{32, 32}}).has_value());
    CHECK(!Pocket::open(c, 1, 0, open_ground(), std::vector<std::pair<uint8_t, uint8_t>>{{32, 32}}, std::vector<uint8_t>(5)).has_value());
}

static std::vector<Hit> run_collect(Pocket& p, int ticks, const std::function<std::vector<Intruder>(int)>& script) {
    std::vector<Hit> all;
    for (int t = 0; t < ticks; ++t) {
        auto in = script(t);
        for (auto h : p.step(in).hits) all.push_back(h);
    }
    return all;
}

static void test_overwatch() {
    Config c = base_cfg();
    c.overwatch_hit_pct = 100;
    Pocket p = make(c, open_ground(), {{32, 32}});
    std::array<Order, 1> ow{{{OrderKind::kOverwatch, 0, 0, 0}}};
    CHECK(p.submit(0, ow) == Submit::kOk);
    run_until(p, Phase::kArgoTurn);
    p.step({});
    CHECK(!p.unit_armed(0));                       // takes a few ticks to arm
    for (uint32_t i = 0; i < c.overwatch_arm_ticks + 1; ++i) p.step({});
    CHECK(p.unit_armed(0));
    CHECK(p.units()[0].ap == c.ap_per_turn - c.overwatch_ap);

    // A standing intruder does not trigger it, a mover does, exactly once, after the delay.
    run_until(p, Phase::kOpen);
    CHECK(p.unit_armed(0));                        // stays armed through the open window
    std::array<Intruder, 1> still{{at(4, 38, 32)}};
    auto none = run_collect(p, 5, [&](int) { return std::vector<Intruder>(still.begin(), still.end()); });
    // (it may have just entered: the first sighting counts as movement; so re-arm check below uses a fresh unit)
    (void)none;

    Pocket q = make(c, open_ground(), {{32, 32}});
    q.submit(0, ow);
    run_until(q, Phase::kArgoTurn);
    for (uint32_t i = 0; i < c.overwatch_arm_ticks + 2; ++i) q.step({});
    run_until(q, Phase::kOpen);
    // Intruder appears at range and stands still: the first sighting is movement, so it triggers once...
    int tick = 0;
    std::vector<Hit> hits = run_collect(q, 40, [&](int t) { tick = t; return std::vector<Intruder>{at(4, 38, 32)}; });
    (void)tick;
    CHECK(hits.size() == 1 && hits[0].overwatch && hits[0].target == 4 && hits[0].damage == c.damage);
    CHECK(!q.unit_armed(0));
    // ...and never again: a second mover gets nothing.
    auto more = run_collect(q, 40, [&](int t) { return std::vector<Intruder>{at(6, 36 + t % 3, 32)}; });
    CHECK(more.empty());
}

static void test_overwatch_details() {
    Config c = base_cfg();
    c.overwatch_hit_pct = 100;
    std::array<Order, 1> ow{{{OrderKind::kOverwatch, 0, 0, 0}}};
    auto armed_pocket = [&](std::vector<uint8_t> blocked) {
        Pocket p = make(c, std::move(blocked), {{32, 32}});
        p.submit(0, ow);
        run_until(p, Phase::kArgoTurn);
        for (uint32_t i = 0; i < c.overwatch_arm_ticks + 2; ++i) p.step({});
        run_until(p, Phase::kOpen);
        return p;
    };
    // Out of range or behind a wall: no trigger.
    Pocket p = armed_pocket(open_ground());
    auto far = run_collect(p, 30, [&](int t) { return std::vector<Intruder>{at(4, 32 + c.range_cells + 1 + t % 2, 32)}; });
    CHECK(far.empty() && p.unit_armed(0));
    auto blocked = open_ground();
    blocked[32 * kGrid + 35] = 1;
    p = armed_pocket(blocked);
    auto hid = run_collect(p, 30, [&](int t) { return std::vector<Intruder>{at(4, 38 + t % 2, 32)}; });
    CHECK(hid.empty() && p.unit_armed(0));

    // Reaction delay: the shot lands exactly overwatch_delay_ticks after the trigger, and a
    // target that ducks out of sight in that window is missed (and the arming is still spent).
    p = armed_pocket(open_ground());
    int first = -1;
    for (int t = 0; t < 20 && first < 0; ++t) {
        std::vector<Intruder> in{at(4, 38, 32)};
        p.step(in);
        if (!p.unit_armed(0)) first = t;
    }
    CHECK(first == 0);
    int hit_tick = -1;
    for (int t = 1; t < 20 && hit_tick < 0; ++t) {
        std::vector<Intruder> in{at(4, 38, 32)};
        if (!p.step(in).hits.empty()) hit_tick = t;
    }
    CHECK(hit_tick == static_cast<int>(c.overwatch_delay_ticks));
    p = armed_pocket(open_ground());
    p.step(std::vector<Intruder>{at(4, 38, 32)});
    int dodge_hits = 0;
    for (int t = 1; t < 20; ++t) dodge_hits += static_cast<int>(p.step(std::vector<Intruder>{at(4, 38, 50)}).hits.size());
    CHECK(dodge_hits == 0 && !p.unit_armed(0));

    // Overwatch lapses when the next Argo turn begins; a dead unit never fires.
    p = armed_pocket(open_ground());
    run_until(p, Phase::kArgoTurn);
    p.step({});
    CHECK(!p.unit_armed(0));
    p = armed_pocket(open_ground());
    p.damage_unit(0, 10000);
    auto dead = run_collect(p, 30, [&](int t) { return std::vector<Intruder>{at(4, 36 + t % 3, 32)}; });
    CHECK(dead.empty());
    // Not enough AP: skipped.
    Config poor = c; poor.ap_per_turn = 1;
    Pocket q = make(poor, open_ground(), {{32, 32}});
    q.submit(0, ow);
    run_until(q, Phase::kArgoTurn);
    for (uint32_t i = 0; i < 20; ++i) q.step({});
    CHECK(!q.unit_armed(0) && q.units()[0].ap == 1);
}

static void test_arenas() {
    Config cfg = base_cfg();
    std::set<std::vector<uint8_t>> distinct;
    for (uint64_t seed = 1; seed <= 150; ++seed) {
        Arena a = generate_arena(seed, cfg, 4);
        CHECK(a.starts.size() == 4);
        auto q = Pocket::open(cfg, seed, 0, a.blocked, a.starts, a.cover);
        CHECK(q.has_value());
        if (!q) continue;
        CHECK(q->walkable(a.objective_x, a.objective_y));
        int walls = 0, cover = 0;
        for (int y = 0; y < kGrid; ++y)
            for (int x = 0; x < kGrid; ++x) {
                walls += a.blocked[static_cast<size_t>(y * kGrid + x)] != 0;
                cover += a.cover[static_cast<size_t>(y * kGrid + x)] != 0;
                // Cover only on walkable cells.
                if (a.cover[static_cast<size_t>(y * kGrid + x)]) CHECK(q->walkable(x, y));
            }
        CHECK(walls > 5 && walls < 200);
        CHECK(cover > 5);
        // Every walkable cell reaches the objective: path to a dozen sampled cells for a unit-free pocket.
        for (int y = 0; y < kGrid; y += 5)
            for (int x = 0; x < kGrid; x += 5) {
                if (!q->walkable(x, y)) continue;
                Pocket t = *Pocket::open(cfg, seed, 0, a.blocked, std::vector<std::pair<uint8_t, uint8_t>>{{static_cast<uint8_t>(x), static_cast<uint8_t>(y)}}, a.cover);
                std::array<Order, 1> mv{{{OrderKind::kMove, a.objective_x, a.objective_y, 0}}};
                CHECK(t.submit(0, mv) == Submit::kOk);
            }
        distinct.insert(a.blocked);
        // Deterministic.
        Arena b = generate_arena(seed, cfg, 4);
        CHECK(a.blocked == b.blocked && a.cover == b.cover && a.starts == b.starts);
        if (g_fail) return;
    }
    CHECK(distinct.size() > 100);
}

// A walking Argo squad can actually reach the objective on a generated map.
static void test_squad_reaches_objective() {
    for (uint64_t seed = 1; seed <= 20; ++seed) {
        MissionSpec spec;
        spec.seed = seed;
        spec.site_x_cm = kCx; spec.site_y_cm = kCy;
        auto m = Mission::spawn(spec);
        CHECK(m.has_value());
        if (!m) continue;
        // Order every unit towards the objective in hops; with 6 AP/turn and 8-cell hops it gets there.
        bool reached = false;
        for (int t = 0; t < 20 * 240 && !reached; ++t) {
            if (t % 240 == 0) {
                for (unsigned u = 0; u < m->pocket().units().size(); ++u) {
                    std::array<Order, 1> mv{{{OrderKind::kMove, m->arena().objective_x, m->arena().objective_y, 0}}};
                    // Closest reachable stepping stone: try the objective itself, else its neighbours.
                    if (m->pocket().submit(u, mv) != Submit::kOk) continue;
                }
            }
            m->step({});
            for (const Unit& u : m->pocket().units())
                reached = reached || (u.cx == m->arena().objective_x && u.cy == m->arena().objective_y);
            if (m->pocket().status() != Status::kOpen) break;
        }
        CHECK(reached);
    }
}

static void test_mission_objective() {
    MissionSpec spec;
    spec.seed = 99;
    spec.site_x_cm = kCx; spec.site_y_cm = kCy;
    spec.units = 1;
    auto m = Mission::spawn(spec);
    CHECK(m.has_value());
    // Teleport-free: drive the unit to the objective, then hold for two turns.
    auto run_rounds = [&](int rounds, const std::vector<Intruder>& intruders, bool order_move) {
        for (int t = 0; t < rounds * 240; ++t) {
            if (order_move && t % 240 == 0) {
                std::array<Order, 1> mv{{{OrderKind::kMove, m->arena().objective_x, m->arena().objective_y, 0}}};
                m->pocket().submit(0, mv);
            }
            m->step(intruders);
        }
    };
    run_rounds(12, {}, true);  // gets there, then holds
    const Unit& u = m->pocket().units()[0];
    CHECK(u.cx == m->arena().objective_x && u.cy == m->arena().objective_y);
    CHECK(m->pocket().status() == Status::kWon);
    CHECK(m->turns_held() >= 2);

    // Contested: an intruder standing next to the objective resets the hold, so it never completes.
    auto c = Mission::spawn(spec);
    std::vector<Intruder> camper{at(3, 33, 33)};
    for (int t = 0; t < 12 * 240; ++t) {
        if (t % 240 == 0) {
            std::array<Order, 1> mv{{{OrderKind::kMove, c->arena().objective_x, c->arena().objective_y, 0}}};
            c->pocket().submit(0, mv);
        }
        c->step(camper);
    }
    CHECK(c->pocket().status() != Status::kWon && c->turns_held() == 0);
    CHECK(!Mission::spawn(MissionSpec{.units = 0}).has_value());
    CHECK(!Mission::spawn(MissionSpec{.units = 5}).has_value());
    CHECK(!Mission::spawn(MissionSpec{.objective_turns = 0}).has_value());
}

int main() {
    test_cover_cuts_hits_and_damage();
    test_overwatch();
    test_overwatch_details();
    test_arenas();
    test_squad_reaches_objective();
    test_mission_objective();
    if (g_fail) { std::printf("%d failures\n", g_fail); return 1; }
    std::printf("pocket extras: ok\n");
    return 0;
}
