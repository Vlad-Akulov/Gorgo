#include "pocket.h"

#include <array>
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
    c.damage = 25;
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

static Pocket make(const Config& c, std::vector<uint8_t> blocked, std::vector<std::pair<uint8_t, uint8_t>> start, uint64_t seed = 1) {
    auto p = Pocket::open(c, seed, 1000, std::move(blocked), start);
    if (!p) { std::printf("open failed\n"); std::abort(); }
    return std::move(*p);
}

static void run_until(Pocket& p, Phase ph, std::span<const Intruder> in = {}) {
    for (int i = 0; i < 100000 && p.clock().phase != ph; ++i) p.step(in);
}

static void test_clock_is_pure() {
    Config c = base_cfg();
    Clock a = clock_at(c, 1000, 1000);
    CHECK(a.round == 0 && a.phase == Phase::kOpen && a.ticks_in_phase == 0 && a.ticks_left == c.open_ticks);
    Clock b = clock_at(c, 1000, 1000 + c.open_ticks - 1);
    CHECK(b.phase == Phase::kOpen && b.ticks_left == 1);
    Clock t = clock_at(c, 1000, 1000 + c.open_ticks);
    CHECK(t.phase == Phase::kArgoTurn && t.ticks_in_phase == 0 && t.ticks_left == c.argo_turn_ticks);
    Clock n = clock_at(c, 1000, 1000 + c.open_ticks + c.argo_turn_ticks);
    CHECK(n.round == 1 && n.phase == Phase::kOpen);
    CHECK(clock_at(c, 1000, 5).round == 0);  // before opening: clamps
    // The pocket's own clock equals the pure one at every tick.
    Pocket p = make(c, open_ground(), {{32, 32}});
    for (int i = 0; i < 1000; ++i) {
        p.step({});
        Clock x = clock_at(c, 1000, p.tick()), y = p.clock();
        CHECK(x.round == y.round && x.phase == y.phase && x.ticks_left == y.ticks_left);
    }
}

static void test_open_validation() {
    Config c = base_cfg();
    std::vector<std::pair<uint8_t, uint8_t>> ok{{32, 32}};
    CHECK(Pocket::open(c, 1, 0, open_ground(), ok).has_value());
    CHECK(!Pocket::open(c, 1, 0, std::vector<uint8_t>(10), ok).has_value());
    CHECK(!Pocket::open(c, 1, 0, open_ground(), {}).has_value());
    std::vector<std::pair<uint8_t, uint8_t>> corner{{0, 0}};   // outside the disc
    CHECK(!Pocket::open(c, 1, 0, open_ground(), corner).has_value());
    std::vector<std::pair<uint8_t, uint8_t>> dup{{32, 32}, {32, 32}};
    CHECK(!Pocket::open(c, 1, 0, open_ground(), dup).has_value());
    std::vector<std::pair<uint8_t, uint8_t>> five{{30, 32}, {31, 32}, {32, 32}, {33, 32}, {34, 32}};
    CHECK(!Pocket::open(c, 1, 0, open_ground(), five).has_value());
    auto wall = open_ground(); wall[32 * kGrid + 32] = 1;
    CHECK(!Pocket::open(c, 1, 0, wall, ok).has_value());
    Config bad = c; bad.radius_cm = 7000; CHECK(!Pocket::open(bad, 1, 0, open_ground(), ok).has_value());
    bad = c; bad.hit_pct = 101; CHECK(!Pocket::open(bad, 1, 0, open_ground(), ok).has_value());
    bad = c; bad.open_ticks = 0; CHECK(!Pocket::open(bad, 1, 0, open_ground(), ok).has_value());
}

static void test_submit_rules() {
    Pocket p = make(base_cfg(), open_ground(), {{32, 32}, {33, 32}});
    std::array<Order, 1> mv{{{OrderKind::kMove, 35, 32, 0}}};
    CHECK(p.submit(0, mv) == Submit::kOk);
    CHECK(p.submit(2, mv) == Submit::kNoSuchUnit);
    std::vector<Order> many(kMaxOrders + 1, mv[0]);
    CHECK(p.submit(0, many) == Submit::kTooMany);
    std::array<Order, 1> wallcell{{{OrderKind::kMove, 0, 0, 0}}};  // outside the disc
    CHECK(p.submit(0, wallcell) == Submit::kBadCell);
    p.damage_unit(1, 1000);
    CHECK(p.submit(1, mv) == Submit::kUnitDead);
    p.complete();
    CHECK(p.submit(0, mv) == Submit::kClosed);
}

static void test_moves_and_ap() {
    Config c = base_cfg();
    Pocket p = make(c, open_ground(), {{32, 32}});
    std::array<Order, 1> far{{{OrderKind::kMove, 32 + 7, 32, 0}}};   // 7 cells > 6 AP: goes as far as it can
    CHECK(p.submit(0, far) == Submit::kOk);
    run_until(p, Phase::kArgoTurn);
    for (int i = 0; i < 90; ++i) p.step({});
    CHECK(p.units()[0].cx == 38 && p.units()[0].ap == 0);             // 6 cells, then out of AP

    std::array<Order, 2> two{{{OrderKind::kMove, 32 + 4, 32, 0}, {OrderKind::kMove, 32 + 4, 32 + 2, 0}}};
    p = make(c, open_ground(), {{32, 32}});
    CHECK(p.submit(0, two) == Submit::kOk);
    for (int i = 0; i < 100; ++i) p.step({});
    CHECK(p.clock().phase == Phase::kOpen);                         // still planning: nothing moved
    CHECK(p.units()[0].cx == 32);
    run_until(p, Phase::kArgoTurn);
    for (uint32_t i = 0; i < c.move_ticks_per_cell * 4; ++i) p.step({});
    CHECK(p.units()[0].cx == 36 && p.units()[0].cy == 32);          // 4 cells in 20 ticks
    CHECK(p.units()[0].ap == 2);
    for (uint32_t i = 0; i < c.move_ticks_per_cell * 2 + 1; ++i) p.step({});  // +1: an order starts the tick after the last finished
    CHECK(p.units()[0].cy == 34 && p.units()[0].ap == 0);
    // AP refills next round.
    run_until(p, Phase::kOpen);
    run_until(p, Phase::kArgoTurn);
    p.step({});
    CHECK(p.units()[0].ap == c.ap_per_turn);
}

static void test_turn_end_discards_and_never_stalls() {
    Config c = base_cfg();
    c.argo_turn_ticks = 21;  // one tick to start, then exactly 4 cells fit
    Pocket p = make(c, open_ground(), {{32, 32}});
    std::array<Order, 1> mv{{{OrderKind::kMove, 38, 32, 0}}};
    CHECK(p.submit(0, mv) == Submit::kOk);
    run_until(p, Phase::kArgoTurn);
    run_until(p, Phase::kOpen);
    CHECK(p.units()[0].cx == 36);                    // got 4 cells, then the turn ended
    run_until(p, Phase::kArgoTurn);
    for (int i = 0; i < 21; ++i) p.step({});
    CHECK(p.units()[0].cx == 36);                    // the rest was dropped, not resumed
    // Ten rounds with no orders at all: the clock keeps running and the pocket stays open.
    Pocket q = make(base_cfg(), open_ground(), {{32, 32}});
    for (int i = 0; i < 10 * 240; ++i) q.step({});
    CHECK(q.status() == Status::kOpen && q.clock().round == 10);
}

static void test_attack_rules() {
    Config c = base_cfg();
    Pocket p = make(c, open_ground(), {{32, 32}});
    std::array<Order, 1> atk{{{OrderKind::kAttack, 0, 0, 5}}};
    std::array<Intruder, 1> in{{at(5, 38, 32)}};   // 6 cells away, clear line
    CHECK(p.submit(0, atk) == Submit::kOk);
    run_until(p, Phase::kArgoTurn, in);
    std::vector<Hit> hits;
    for (int i = 0; i < 30; ++i) for (auto h : p.step(in).hits) hits.push_back(h);
    CHECK(hits.size() == 1 && hits[0].target == 5 && hits[0].damage == c.damage && !hits[0].capped);
    CHECK(p.units()[0].ap == c.ap_per_turn - c.attack_ap);

    // Out of range: skipped, free.
    p = make(c, open_ground(), {{32, 32}});
    std::array<Intruder, 1> far{{at(5, 32 + c.range_cells + 1, 32)}};
    p.submit(0, atk);
    run_until(p, Phase::kArgoTurn, far);
    for (int i = 0; i < 30; ++i) CHECK(p.step(far).hits.empty());
    CHECK(p.units()[0].ap == c.ap_per_turn);

    // A wall in the way blocks the shot (and costs nothing).
    auto blocked = open_ground();
    blocked[32 * kGrid + 35] = 1;
    p = make(c, blocked, {{32, 32}});
    p.submit(0, atk);
    run_until(p, Phase::kArgoTurn, in);
    for (int i = 0; i < 30; ++i) CHECK(p.step(in).hits.empty());
    CHECK(p.units()[0].ap == c.ap_per_turn);

    // The target walks out of sight while the shot is being taken: no hit, but the AP is spent.
    p = make(c, open_ground(), {{32, 32}});
    p.submit(0, atk);
    run_until(p, Phase::kArgoTurn, in);
    for (int i = 0; i < 3; ++i) p.step(in);
    std::array<Intruder, 1> gone{{at(5, 32 + 20, 32)}};
    for (int i = 0; i < 30; ++i) CHECK(p.step(gone).hits.empty());
    CHECK(p.units()[0].ap == c.ap_per_turn - c.attack_ap);

    // Unknown target id: skipped.
    p = make(c, open_ground(), {{32, 32}});
    p.submit(0, atk);
    run_until(p, Phase::kArgoTurn, far);
    for (int i = 0; i < 30; ++i) CHECK(p.step({}).hits.empty());
}

static void test_damage_cap_per_target() {
    Config c = base_cfg();   // 25 damage, cap 50 per round
    Pocket p = make(c, open_ground(), {{30, 32}, {30, 33}, {30, 31}, {30, 34}});
    std::array<Intruder, 1> in{{at(9, 38, 32)}};
    std::array<Order, 1> atk{{{OrderKind::kAttack, 0, 0, 9}}};
    for (unsigned u = 0; u < 4; ++u) CHECK(p.submit(u, atk) == Submit::kOk);
    run_until(p, Phase::kArgoTurn, in);
    int total = 0, capped = 0, shots = 0;
    for (int i = 0; i < 40; ++i)
        for (auto h : p.step(in).hits) { total += h.damage; capped += h.capped; ++shots; }
    CHECK(shots == 4);
    CHECK(total == c.max_damage_per_target_per_round);  // 4 hits rolled, only 50 got through
    CHECK(capped == 2);
    // Next round the cap is fresh.
    for (unsigned u = 0; u < 4; ++u) p.submit(u, atk);
    run_until(p, Phase::kOpen, in);
    run_until(p, Phase::kArgoTurn, in);
    int total2 = 0;
    for (int i = 0; i < 40; ++i) for (auto h : p.step(in).hits) total2 += h.damage;
    CHECK(total2 == c.max_damage_per_target_per_round);
}

static void test_capped_target_costs_no_ap() {
    Config c = base_cfg();   // cap 50: two hits of 25
    Pocket p = make(c, open_ground(), {{30, 32}, {30, 33}, {30, 31}}, 1);
    std::array<Intruder, 1> in{{at(9, 38, 32)}};
    std::array<Order, 1> atk{{{OrderKind::kAttack, 0, 0, 9}}};
    CHECK(p.submit(0, atk) == Submit::kOk);
    CHECK(p.submit(1, atk) == Submit::kOk);
    // Unit 2 walks first, so its attack starts after units 0 and 1 landed theirs: the target is at the cap.
    std::array<Order, 4> late{{{OrderKind::kMove, 30, 30, 0}, {OrderKind::kMove, 31, 30, 0}, {OrderKind::kMove, 32, 30, 0}, {OrderKind::kAttack, 0, 0, 9}}};
    CHECK(p.submit(2, late) == Submit::kOk);
    run_until(p, Phase::kArgoTurn, in);
    int total = 0;
    for (int i = 0; i < 80; ++i) for (auto h : p.step(in).hits) total += h.damage;
    CHECK(total == c.max_damage_per_target_per_round);
    CHECK(p.units()[2].ap == c.ap_per_turn - 3 - 0);   // three moves, and no AP spent on the wasted shot
}

static void test_extreme_coordinates() {
    Config c = base_cfg();
    Pocket p = make(c, open_ground(), {{32, 32}});
    CHECK(!p.inside(INT32_MAX, INT32_MAX));
    CHECK(!p.inside(INT32_MIN, INT32_MIN));
    CHECK(!p.inside(INT32_MIN, INT32_MAX));
    CHECK(!p.inside(c.centre_x_cm + c.radius_cm, c.centre_y_cm + 1));
    CHECK(p.inside(c.centre_x_cm + c.radius_cm, c.centre_y_cm));
    std::array<Intruder, 3> far{{{1, INT32_MAX, INT32_MAX}, {2, INT32_MIN, INT32_MIN}, {3, INT32_MIN, INT32_MAX}}};
    for (int i = 0; i < 400; ++i) p.step(far);
}

static void test_intruders_are_never_touched() {
    Config c = base_cfg();
    Pocket p = make(c, open_ground(), {{32, 32}});
    CHECK(p.intruder_speed_pct() == 100);
    run_until(p, Phase::kArgoTurn);
    p.step({});
    CHECK(p.intruder_speed_pct() == c.intruder_speed_pct_during_turn);
    CHECK(c.intruder_speed_pct_during_turn >= 50);   // slowed, never frozen
    run_until(p, Phase::kOpen);
    CHECK(p.intruder_speed_pct() == 100);

    // Entering and leaving are reported, in any input order, once.
    p = make(c, open_ground(), {{32, 32}});
    std::array<Intruder, 3> a{{at(7, 32, 40), {3, kCx + 9000, kCy}, at(2, 30, 30)}};   // 3 is outside (90 m)
    auto e1 = p.step(a);
    CHECK((e1.entered == std::vector<uint16_t>{2, 7}));
    CHECK(p.step(a).entered.empty());
    std::array<Intruder, 3> b{{a[2], a[1], a[0]}};
    CHECK(p.step(b).entered.empty() && p.step(b).left.empty());
    std::array<Intruder, 1> only{{a[2]}};
    CHECK((p.step(only).left == std::vector<uint16_t>{7}));
}

static void test_determinism_and_seeds() {
    Config c = base_cfg();
    c.hit_pct = 50;
    auto run = [&](uint64_t seed) {
        Pocket p = make(c, open_ground(), {{30, 32}, {31, 33}}, seed);
        std::array<Order, 2> o{{{OrderKind::kAttack, 0, 0, 1}, {OrderKind::kMove, 36, 36, 0}}};
        p.submit(0, o); p.submit(1, o);
        uint64_t acc = 0;
        for (int t = 0; t < 3000; ++t) {
            std::array<Intruder, 1> in{{at(1, 34 + (t / 7) % 4, 32 + (t / 11) % 3)}};
            for (auto h : p.step(in).hits) acc = acc * 1315423911u + h.damage + 31u * h.unit;
            if (t % 240 == 0) { p.submit(0, o); p.submit(1, o); }
        }
        return std::make_pair(p.state_hash(), acc);
    };
    CHECK(run(7) == run(7));
    CHECK(run(7) != run(8));
}

static void test_close_conditions() {
    Config c = base_cfg();
    Pocket p = make(c, open_ground(), {{32, 32}, {33, 32}});
    p.damage_unit(0, 60);
    CHECK(p.status() == Status::kOpen && p.units()[0].alive());
    p.damage_unit(0, 60);
    CHECK(!p.units()[0].alive() && p.status() == Status::kOpen);
    p.damage_unit(1, 200);
    CHECK(p.status() == Status::kWiped);
    uint64_t h = p.state_hash();
    p.step({});
    CHECK(p.state_hash() == h);   // closed pockets do nothing

    p = make(c, open_ground(), {{32, 32}});
    p.complete();
    CHECK(p.status() == Status::kWon);
    p.damage_unit(0, 500);
    CHECK(p.status() == Status::kWon);   // a win stays a win

    p = make(c, open_ground(), {{32, 32}});
    for (uint32_t i = 0; i < c.lifetime_ticks + 5; ++i) p.step({});
    CHECK(p.status() == Status::kExpired);
}

static void test_public_state_wire() {
    Config c = base_cfg();
    Pocket p = make(c, open_ground(), {{32, 32}, {33, 32}, {34, 32}});
    p.damage_unit(1, 500);
    PublicState s = public_state(p);
    CHECK(s.units_alive_mask == 0b101 && s.radius_cm == 6400 && s.opened_tick == 1000);
    std::array<uint8_t, 64> buf{};
    gorgo::net::ByteWriter w(buf);
    pack(s, w);
    CHECK(w.size() == kPublicBytes);
    auto rt = [&](size_t cut, auto mutate) {
        std::array<uint8_t, 64> b2 = buf;
        mutate(b2);
        gorgo::net::ByteReader r(std::span<const uint8_t>(b2.data(), cut));
        PublicState o;
        return unpack(r, o);
    };
    CHECK(rt(kPublicBytes, [](auto&) {}));
    CHECK(!rt(kPublicBytes - 1, [](auto&) {}));
    CHECK(!rt(kPublicBytes, [](auto& b) { b[20] = 9; }));    // status
    CHECK(!rt(kPublicBytes, [](auto& b) { b[21] = 0x30; })); // alive mask
    CHECK(!rt(kPublicBytes, [](auto& b) { b[22] = 1; }));    // reserved
    CHECK(!rt(kPublicBytes, [](auto& b) { b[8] = b[9] = b[10] = b[11] = 0; }));  // radius 0
}

int main() {
    test_clock_is_pure();
    test_open_validation();
    test_submit_rules();
    test_moves_and_ap();
    test_turn_end_discards_and_never_stalls();
    test_attack_rules();
    test_damage_cap_per_target();
    test_capped_target_costs_no_ap();
    test_extreme_coordinates();
    test_intruders_are_never_touched();
    test_determinism_and_seeds();
    test_close_conditions();
    test_public_state_wire();
    if (g_fail) { std::printf("%d failures\n", g_fail); return 1; }
    std::printf("pocket: ok\n");
    return 0;
}
