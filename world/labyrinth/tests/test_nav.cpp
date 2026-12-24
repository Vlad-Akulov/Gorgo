#include "nav.h"

#include <array>
#include <cstdio>
#include <cstdlib>
#include <set>

using namespace gorgo::labyrinth;

static int g_fail = 0;
#define CHECK(c) do { if (!(c)) { std::printf("FAIL %s:%d %s\n", __FILE__, __LINE__, #c); ++g_fail; } } while (0)

static MinotaurState at_cell(int cell, Mode mode = Mode::kPatrol, uint8_t dir = 0, uint64_t rng = 99) {
    MinotaurState s;
    s.x = cell_centre_cm(cell % fair::kSize);
    s.y = cell_centre_cm(cell / fair::kSize);
    s.mode = mode;
    s.dir = dir;
    s.rng = rng;
    return s;
}

static Intruder at_cell_intruder(int cell, uint16_t id, bool loud = false) {
    return {id, cell_centre_cm(cell % fair::kSize), cell_centre_cm(cell / fair::kSize), loud};
}

struct World {
    fair::Layout layout;
    NavGraph graph;
    MinotaurConfig cfg;
    explicit World(uint64_t seed, uint32_t season = 0) : layout(fair::generate(seed, season)), graph(layout) {
        // The rule tests pin their own hearing so retuning the defaults cannot break them.
        cfg.hear_quiet_cells = 6;
        cfg.sight_cells = 12;
    }
};

// A cell with an open straight run of at least `len` cells to the east.
static bool find_run(const NavGraph& g, int len, int& start, int& end) {
    for (int c = 0; c < kCells; ++c) {
        int cur = c, n = 0;
        while (n < len && g.neighbour(cur, 1) >= 0) { cur = g.neighbour(cur, 1); ++n; }
        if (n == len) { start = c; end = cur; return true; }
    }
    return false;
}

static void test_patrol_soak() {
    for (uint64_t seed = 1; seed <= 6; ++seed) {
        World w(seed * 7919, static_cast<uint32_t>(seed));
        Minotaur m(&w.graph, w.cfg, seed);
        std::set<int> visited;
        for (int t = 0; t < 60000; ++t) {
            auto r = m.step({});
            CHECK(!r.hit);
            CHECK(plausible(w.graph, w.cfg, m.state()));
            visited.insert(m.cell());
            if (g_fail) return;
        }
        CHECK(m.state().mode == Mode::kPatrol);
        CHECK(visited.size() > 150);                 // it actually roams
        for (int c : visited) CHECK(w.graph.depth(c) >= 0);
    }
}

static void test_determinism_and_restore() {
    World w(12345, 2);
    std::array<Intruder, 2> script{{{1, 0, 0, false}, {2, 0, 0, true}}};
    auto intruders = [&](uint64_t t) {  // wanders deterministically along a loop of cells
        int a = static_cast<int>((t / 40) % 700), b = static_cast<int>((t / 25) % 900);
        script[0] = at_cell_intruder(a + 100, 1);
        script[1] = at_cell_intruder(b + 300, 2, (t / 100) % 2 == 0);
        return std::span<const Intruder>(script);
    };
    Minotaur a(&w.graph, w.cfg, 777), b(&w.graph, w.cfg, 777);
    for (uint64_t t = 0; t < 3000; ++t) { a.step(intruders(t)); b.step(intruders(t)); }
    CHECK(a.state() == b.state());

    // Replicate through the wire and carry on: the restored copy must agree forever.
    std::array<uint8_t, 64> buf{};
    gorgo::net::ByteWriter wr(buf);
    pack(a.state(), wr);
    CHECK(wr.size() == kStateBytes);
    gorgo::net::ByteReader rd(std::span<const uint8_t>(buf.data(), wr.size()));
    MinotaurState got;
    CHECK(unpack(rd, got) && got == a.state());
    auto c = Minotaur::restore(&w.graph, w.cfg, got);
    CHECK(c.has_value());
    for (uint64_t t = 3000; t < 9000 && c; ++t) {
        auto ra = a.step(intruders(t)), rc = c->step(intruders(t));
        CHECK(ra.hit == rc.hit);
        CHECK(a.state() == c->state());
        if (g_fail) return;
    }
    CHECK(a.state().tick == 9000);
}

static void test_wire_rejects_garbage() {
    World w(5);
    MinotaurState good = at_cell(cell_index(20, 20));
    auto roundtrip = [&](const MinotaurState& s, size_t cut = kStateBytes) {
        std::array<uint8_t, 64> buf{};
        gorgo::net::ByteWriter wr(buf);
        pack(s, wr);
        gorgo::net::ByteReader rd(std::span<const uint8_t>(buf.data(), cut));
        MinotaurState out;
        return unpack(rd, out);
    };
    CHECK(roundtrip(good));
    CHECK(!roundtrip(good, kStateBytes - 1));
    MinotaurState bad = good; bad.dir = 4; CHECK(!roundtrip(bad));
    bad = good; bad.x = -1; CHECK(!roundtrip(bad));
    bad = good; bad.y = kExtentCm; CHECK(!roundtrip(bad));
    bad = good; bad.goal = kCells; CHECK(!roundtrip(bad));
    bad = good; bad.mode = static_cast<Mode>(9); CHECK(!roundtrip(bad));
    // Wire-valid but impossible: off the centre lines, or between two cells with a wall in the way.
    bad = good; bad.x += 37; bad.y += 11;
    CHECK(roundtrip(bad));
    CHECK(!plausible(w.graph, w.cfg, bad));
    CHECK(!Minotaur::restore(&w.graph, w.cfg, bad).has_value());
    for (int c = 0; c < kCells; ++c)
        if (w.graph.neighbour(c, 1) < 0 && c % fair::kSize + 1 < fair::kSize) {
            MinotaurState s = at_cell(c);
            s.x += 150;  // halfway toward a wall
            CHECK(!plausible(w.graph, w.cfg, s));
            break;
        }
}

static void test_line_of_sight() {
    World w(42);
    int a = 0, b = 0;
    CHECK(find_run(w.graph, 4, a, b));
    CHECK(w.graph.line_of_sight(a, b, 10));
    CHECK(!w.graph.line_of_sight(a, b, 3));  // too far
    // A wall between aligned cells blocks sight.
    bool blocked = false;
    for (int c = 0; c + 5 < kCells && !blocked; ++c)
        if (c % fair::kSize + 5 < fair::kSize) {
            bool open_all = true;
            for (int i = 0; i < 5; ++i) open_all = open_all && w.graph.open(c + i, 1);
            if (!open_all) { CHECK(!w.graph.line_of_sight(c, c + 5, 10)); blocked = true; }
        }
    CHECK(blocked);
    CHECK(!w.graph.line_of_sight(cell_index(1, 1), cell_index(2, 2), 10));  // not aligned
}

static void test_charge_and_catch() {
    World w(42);
    int a = 0, b = 0;
    CHECK(find_run(w.graph, 6, a, b));
    auto m = Minotaur::restore(&w.graph, w.cfg, at_cell(a, Mode::kPatrol, 1));
    CHECK(m.has_value());
    Intruder in = at_cell_intruder(b, 7);  // standing still at the far end, quiet
    int caught = -1;
    bool charged = false;
    for (int t = 0; t < 400 && caught < 0; ++t) {
        auto r = m->step(std::span<const Intruder>(&in, 1));
        charged = charged || m->state().mode == Mode::kCharge;
        if (r.hit) caught = t;
    }
    CHECK(charged);
    CHECK(caught >= 0);
    CHECK(m->state().mode == Mode::kStunned);  // feeding
    // Pace: 5 cells at ~45 cm/tick must take 40..60 ticks, far quicker than patrol (12 cm/tick).
    CHECK(caught > 30 && caught < 70);
}

// With a run of charges set, the first walls it meets cost it only a breather; the last one stuns it for long.
static void test_charges_in_a_run() {
    World w(42);
    w.cfg.chain_charges = 2;
    int wall = -1;
    for (int c = 0; c < kCells && wall < 0; ++c)
        if (w.graph.neighbour(c, 1) < 0 && w.graph.neighbour(c, 3) >= 0) wall = c;
    CHECK(wall >= 0);
    MinotaurState s = at_cell(wall, Mode::kCharge, 1);
    s.target_id = 7;
    auto m = Minotaur::restore(&w.graph, w.cfg, s);
    CHECK(m.has_value());
    m->step({});
    CHECK(m->state().mode == Mode::kStunned);
    CHECK(m->state().timer == w.cfg.chain_stun_ticks);
}

// With a run of charges set, a charge under way holds its line though its prey stands in plain sight to one side.
static void test_a_committed_charge_cannot_be_steered() {
    World w(42);
    w.cfg.chain_charges = 2;
    int c = -1;
    for (int i = 0; i < kCells && c < 0; ++i)
        if (w.graph.neighbour(i, 1) >= 0 && w.graph.neighbour(i, 2) >= 0) c = i;
    CHECK(c >= 0);
    MinotaurState s = at_cell(c, Mode::kCharge, 1);
    s.target_id = 7;
    auto m = Minotaur::restore(&w.graph, w.cfg, s);
    CHECK(m.has_value());
    const Intruder aside = at_cell_intruder(w.graph.neighbour(c, 2), 7);
    m->step(std::span<const Intruder>(&aside, 1));
    CHECK(m->state().dir == 1 || m->state().mode == Mode::kStunned);  // on east, not turned south (or it caught them)
}

static void test_noise_tracking_and_deafness() {
    World w(9001);
    // Find a cell pair: path distance 5..8 and no line of sight.
    int me = cell_index(20, 20), target = -1;
    auto field = w.graph.distance_field(me);
    for (int c = 0; c < kCells && target < 0; ++c)
        if (field[static_cast<size_t>(c)] >= 5 && field[static_cast<size_t>(c)] <= 8 &&
            !w.graph.line_of_sight(me, c, 99) && c != me)
            target = c;
    CHECK(target >= 0);
    // Quiet: out of hearing range (3) -> ignored, still patrolling.
    {
        auto m = Minotaur::restore(&w.graph, w.cfg, at_cell(me));
        Intruder in = at_cell_intruder(target, 3, false);
        bool tracked = false;
        for (int t = 0; t < 2; ++t) { m->step(std::span<const Intruder>(&in, 1)); tracked = tracked || m->state().mode == Mode::kTrack; }
        CHECK(!tracked);
    }
    // Loud: heard (range 9) -> tracks, then arrives at or near the noise.
    {
        auto m = Minotaur::restore(&w.graph, w.cfg, at_cell(me));
        Intruder in = at_cell_intruder(target, 3, true);
        m->step(std::span<const Intruder>(&in, 1));
        CHECK(m->state().mode == Mode::kTrack);
        CHECK(m->state().goal == target);
        bool arrived = false;
        for (int t = 0; t < 300 && !arrived; ++t) {
            auto r = m->step(std::span<const Intruder>(&in, 1));
            arrived = r.hit.has_value() || m->cell() == target;
        }
        CHECK(arrived);
    }
}

static void test_loses_interest() {
    World w(42);
    int a = 0, b = 0;
    CHECK(find_run(w.graph, 6, a, b));
    auto m = Minotaur::restore(&w.graph, w.cfg, at_cell(a, Mode::kPatrol, 1));
    Intruder in = at_cell_intruder(b, 7);
    m->step(std::span<const Intruder>(&in, 1));
    CHECK(m->state().mode == Mode::kCharge);
    // The intruder vanishes. It charges on blind, hits a wall, is stunned, tracks, then gives up.
    std::set<Mode> seen_modes;
    for (int t = 0; t < 4000; ++t) {
        m->step({});
        seen_modes.insert(m->state().mode);
    }
    CHECK(seen_modes.count(Mode::kStunned) == 1);
    CHECK(seen_modes.count(Mode::kTrack) == 1);
    CHECK(m->state().mode == Mode::kPatrol);
}

static void test_many_intruders_is_order_independent() {
    World w(31337);
    int a = 0, b = 0;
    CHECK(find_run(w.graph, 6, a, b));
    std::array<Intruder, 3> fwd{{at_cell_intruder(b, 9), at_cell_intruder(b - 1, 4), at_cell_intruder(b - 3, 6, true)}};
    std::array<Intruder, 3> rev{{fwd[2], fwd[1], fwd[0]}};
    auto m1 = Minotaur::restore(&w.graph, w.cfg, at_cell(a, Mode::kPatrol, 1));
    auto m2 = Minotaur::restore(&w.graph, w.cfg, at_cell(a, Mode::kPatrol, 1));
    for (int t = 0; t < 300; ++t) {
        auto r1 = m1->step(fwd), r2 = m2->step(rev);
        CHECK(r1.hit == r2.hit);
        CHECK(m1->state() == m2->state());
    }
}

static void test_extrapolate_stays_on_line() {
    World w(5);
    int a = 0, b = 0;
    CHECK(find_run(w.graph, 4, a, b));
    MinotaurState s = at_cell(a, Mode::kTrack, 1);
    MinotaurState e = extrapolate(w.cfg, s, s.tick + 1000);
    CHECK(e.tick == s.tick + 1000);
    CHECK(e.x == s.x + kCellCm);  // stops on the next centre
    CHECK(e.y == s.y);
    CHECK(extrapolate(w.cfg, s, 0) == s);  // never rewinds
}

static void test_escalation() {
    World w(42);
    auto distance_in = [&](Minotaur& m, int ticks) {  // total cm walked in `ticks` of patrol
        int64_t total = 0;
        MinotaurState prev = m.state();
        for (int t = 0; t < ticks; ++t) {
            m.step({});
            total += std::abs(m.state().x - prev.x) + std::abs(m.state().y - prev.y);
            prev = m.state();
        }
        return total;
    };
    Minotaur m0(&w.graph, w.cfg, 5), m5(&w.graph, w.cfg, 5), m50(&w.graph, w.cfg, 5);
    for (int i = 0; i < 5; ++i) m5.fail_attempt();
    for (int i = 0; i < 50; ++i) m50.fail_attempt();
    CHECK(m5.level() == 5 && m50.level() == 5 && m50.state().attempts == 50);
    int64_t d0 = distance_in(m0, 600), d5 = distance_in(m5, 600), d50 = distance_in(m50, 600);
    CHECK(d5 > d0 + d0 / 5);  // clearly faster
    CHECK(d5 == d50);         // saturates
    MinotaurConfig c5 = scaled(w.cfg, 5);
    CHECK(c5.sight_cells == w.cfg.sight_cells + 5 && c5.stun_ticks < w.cfg.stun_ticks && c5.stun_ticks >= 10);
    CHECK(scaled(w.cfg, 0).charge_cm_per_tick == w.cfg.charge_cm_per_tick);
    CHECK(scaled(w.cfg, 99).patrol_cm_per_tick == c5.patrol_cm_per_tick);

    // Every catch counts as a failed attempt, and the count survives replication.
    int a = 0, b = 0;
    CHECK(find_run(w.graph, 6, a, b));
    auto m = Minotaur::restore(&w.graph, w.cfg, at_cell(a, Mode::kPatrol, 1));
    Intruder in = at_cell_intruder(b, 7);
    for (int t = 0; t < 400 && m->state().attempts == 0; ++t) m->step(std::span<const Intruder>(&in, 1));
    CHECK(m->state().attempts == 1);
    std::array<uint8_t, 64> buf{};
    gorgo::net::ByteWriter wr(buf);
    pack(m->state(), wr);
    gorgo::net::ByteReader rd(std::span<const uint8_t>(buf.data(), wr.size()));
    MinotaurState got;
    CHECK(unpack(rd, got) && got.attempts == 1);
    auto back = Minotaur::restore(&w.graph, w.cfg, got);
    CHECK(back && back->level() == 1);
}

// Intruder coordinates anywhere in int32 (a bad or hostile position) must not overflow: UBSan aborts if they do.
static void test_extreme_intruder_coordinates() {
    World w(42);
    const int32_t hi = INT32_MAX, lo = INT32_MIN;
    std::array<Intruder, 4> far{{{1, hi, hi, true}, {2, lo, lo, true}, {3, lo, hi, false}, {4, hi, lo, false}}};
    Minotaur m(&w.graph, w.cfg, 5);
    for (int t = 0; t < 400; ++t) {
        auto r = m.step(far);
        CHECK(!r.hit.has_value());   // nobody that far away is ever caught
    }
}

int main() {
    test_extreme_intruder_coordinates();
    test_escalation();
    test_patrol_soak();
    test_determinism_and_restore();
    test_wire_rejects_garbage();
    test_line_of_sight();
    test_charge_and_catch();
    test_charges_in_a_run();
    test_a_committed_charge_cannot_be_steered();
    test_noise_tracking_and_deafness();
    test_loses_interest();
    test_many_intruders_is_order_independent();
    test_extrapolate_stays_on_line();
    if (g_fail) { std::printf("%d failures\n", g_fail); return 1; }
    std::printf("nav + minotaur: ok\n");
    return 0;
}
