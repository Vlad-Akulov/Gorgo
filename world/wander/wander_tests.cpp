#include <cmath>
#include <cstdio>
#include <random>

#include "wander.h"

static constexpr double kPi = 3.14159265358979323846;

using namespace gorgo::wander;
using gorgo::net::ByteReader;
using gorgo::net::ByteWriter;

static int g_fail = 0;
#define CHECK(...)                                                            \
    do {                                                                      \
        if (!(__VA_ARGS__)) {                                                           \
            std::printf("FAIL %s:%d: %s\n", __FILE__, __LINE__, #__VA_ARGS__);          \
            ++g_fail;                                                         \
        }                                                                     \
    } while (0)

// Talos route from maps/crete_proto/map.json, metres -> cm.
static std::vector<Point> talos_points() {
    static const double m[16][2] = {
        {2676.9, 1147.6}, {2454.7, 1353.9}, {2046.2, 1435.5}, {1729.5, 1556.5},
        {1300.3, 1639.8}, {906.7, 1521.3}, {558.8, 1370.7}, {496.6, 1135.8},
        {541.6, 922.8}, {596.9, 696.6}, {906.7, 532.6}, {1324.9, 479.5},
        {1742.9, 461.6}, {2154.4, 532.6}, {2511.9, 679.7}, {2710.6, 902.6}};
    std::vector<Point> p;
    for (auto& a : m) p.push_back({int32_t(std::llround(a[0] * 100)), int32_t(std::llround(a[1] * 100))});
    return p;
}

static Route talos(uint32_t pause = 400) {
    RouteConfig c;
    c.points = talos_points();
    c.speed_cmps = 400;
    c.tick_hz = 20;
    c.pause_ticks = pause;
    return *Route::make(c);
}

static void test_math() {
    CHECK(isqrt(0) == 0 && isqrt(1) == 1 && isqrt(3) == 1 && isqrt(4) == 2);
    CHECK(isqrt(UINT64_MAX) == 4294967295ull);
    for (uint64_t v : {99ull, 100ull, 101ull, (1ull << 62), (1ull << 62) - 1}) {
        uint64_t r = isqrt(v);
        CHECK(r * r <= v && (r + 1) * (r + 1) > v);
    }
    // atan2 within 2 units (0.011 deg) of libm, all octants.
    std::mt19937_64 rng(5);
    int worst = 0;
    for (int i = 0; i < 20000; ++i) {
        int64_t dx = int64_t(rng() % 2000001) - 1000000, dy = int64_t(rng() % 2000001) - 1000000;
        if (!dx && !dy) continue;
        double a = std::atan2(double(dy), double(dx)) / (2 * kPi) * 65536.0;
        int exp = int(std::llround(a)) & 0xFFFF;
        int got = atan2_turns(dy, dx);
        int diff = std::abs(got - exp);
        diff = std::min(diff, 65536 - diff);
        worst = std::max(worst, diff);
    }
    CHECK(worst <= 2);
    CHECK(atan2_turns(0, 1) == 0 && atan2_turns(1, 0) == 16384 && atan2_turns(0, -1) == 32768 &&
          atan2_turns(-1, 0) == 49152);
    // heading_dir within 2/16384 of libm.
    for (int h = 0; h < 65536; h += 37) {
        int32_t cx, cy;
        heading_dir(uint16_t(h), cx, cy);
        double ang = h / 65536.0 * 2 * kPi;
        CHECK(std::abs(cx - std::cos(ang) * 16384) <= 3);
        CHECK(std::abs(cy - std::sin(ang) * 16384) <= 3);
    }
}

static void test_seeds() {
    // Known answers computed independently in Python (tools/map/seedutil.py splitmix64).
    const uint64_t bull = 10068515067245865239ull, talos_base = 12312590129566531529ull;
    const uint64_t ms[3] = {0, 1, 0xDEADBEEFCAFEF00Dull};
    const uint64_t eb[3] = {9768554983242368267ull, 17468528862071450936ull, 14349321108921733384ull};
    const uint64_t et[3] = {4047119577194751077ull, 13859456100931161585ull, 14364048470981542494ull};
    for (int i = 0; i < 3; ++i) {
        CHECK(effective_route_seed(bull, ms[i]) == eb[i]);
        CHECK(effective_route_seed(talos_base, ms[i]) == et[i]);
    }
    bool ok = false;
    CHECK(parse_seed("10068515067245865239", &ok) == bull && ok);
    CHECK(parse_seed("12312590129566531529", &ok) == talos_base && ok);
    CHECK(parse_seed("0", &ok) == 0 && ok);
    CHECK(parse_seed("18446744073709551615", &ok) == UINT64_MAX && ok);
    const char* bad[] = {"18446744073709551616", "99999999999999999999", "184467440737095516150", "",
                         "+1", "-1", "01", "00", " 1", "1 ", "1\n", "1a", "0x10", "\xD9\xA1"};
    for (const char* b : bad) {
        ok = true;
        CHECK(parse_seed(b, &ok) == 0 && !ok);
    }
    CHECK(parse_seed("5") == 5);  // ok pointer optional
}

static void test_validation() {
    RouteError e;
    RouteConfig c;
    c.speed_cmps = 100;
    CHECK(!Route::make(c, &e) && e == RouteError::kTooFewPoints);
    c.points = {{0, 0}, {0, 0}};
    CHECK(!Route::make(c, &e) && e == RouteError::kZeroLengthSegment);
    c.points = {{0, 0}, {kCoordLimit + 1, 0}};
    CHECK(!Route::make(c, &e) && e == RouteError::kOutOfRange);
    c.points = {{0, 0}, {10, 0}};
    c.speed_cmps = 0;
    CHECK(!Route::make(c, &e) && e == RouteError::kBadSpeed);
    c.speed_cmps = 10;
    c.tick_hz = 0;
    CHECK(!Route::make(c, &e) && e == RouteError::kBadTickHz);
    c.tick_hz = 20;
    c.pause_per_waypoint = {1};
    CHECK(!Route::make(c, &e) && e == RouteError::kBadPause);
    c.pause_per_waypoint.clear();
    CHECK(Route::make(c, &e) && e == RouteError::kOk);
}

// Golden values from the independent Python model (check_routes.py, print_goldens),
// for the asymmetric crete_proto (seed 32) Talos route.
static void test_golden() {
    Route r = talos();
    CHECK(r.cycle_ticks() == 34009);
    CHECK(r.segment_ticks(0) == 1517 && r.segment_ticks(1) == 2083 && r.segment_ticks(2) == 1696 &&
          r.segment_ticks(3) == 2187 && r.segment_ticks(7) == 1089);
    CHECK(r.start_index(7) == 7 && r.start_index(1) == 1 && r.start_index(42) == 5 && r.start_index(12345) == 0);
    struct G { uint64_t tick; int32_t x, y; bool moving; } g[] = {
        {0, 49660, 113580, true},
        {1, 49664, 113561, true},
        {1000, 53792, 94021, true},
        {34009, 49660, 113580, true},
        {34009ull * 1000 + 12345, 215440, 53260, false},
        {(1ull << 40) + 5, 201940, 50930, true},
    };
    for (auto& e : g) {
        Sample s = r.sample(7, e.tick);
        CHECK(s.pos.x == e.x && s.pos.y == e.y && s.moving == e.moving);
    }
    CHECK(splitmix64(0) == 0xE220A8397B1DCDAFull);
}

static void test_wraparound_and_purity() {
    Route r = talos();
    const uint64_t C = r.cycle_ticks();
    std::mt19937_64 rng(1);
    for (int i = 0; i < 2000; ++i) {
        uint64_t seed = rng(), t = rng();
        Sample a = r.sample(seed, t), b = r.sample(seed, t % C), c = r.sample(seed, t % C + C * 3);
        CHECK(a.pos == b.pos && b.pos == c.pos && a.heading == b.heading && a.eta_ticks == b.eta_ticks);
    }
    // Extreme ticks do not misbehave; last tick wraps to a valid state.
    Sample s = r.sample(3, UINT64_MAX);
    CHECK(s.next_waypoint < 16);
    // Loop closure: last segment leads back to waypoint 0 and continues.
    uint64_t last_arrive = r.ticks_until_arrival(0, 0, 0);
    Sample at0 = r.sample(0, last_arrive);
    CHECK(at0.pos == talos_points()[0]);
}

static void test_motion_continuity() {
    Route r = talos();
    const uint64_t seed = 99;
    Sample prev = r.sample(seed, 0);
    // cm moved per tick never exceeds speed/hz (+1 rounding), over 2 full loops incl. wrap.
    for (uint64_t t = 1; t < r.cycle_ticks() * 2 + 5; ++t) {
        Sample s = r.sample(seed, t);
        int64_t dx = s.pos.x - prev.pos.x, dy = s.pos.y - prev.pos.y;
        CHECK(dx * dx + dy * dy <= 21 * 21);
        if (!s.moving && !prev.moving) CHECK(dx == 0 && dy == 0);
        prev = s;
    }
}

static void test_pause_and_schedule() {
    Route r = talos(400);
    const uint64_t seed = 7;
    // Segment 7 ends at start (start index 7 begins moving segment 7), so first arrival ETA
    // equals its tick count; then 400 ticks paused.
    Sample s0 = r.sample(seed, 0);
    CHECK(s0.moving && s0.next_waypoint == 8 && s0.eta_ticks == r.segment_ticks(7));
    uint64_t arr = s0.eta_ticks;
    CHECK(r.ticks_until_arrival(seed, 0, 8) == arr);
    Sample p = r.sample(seed, arr);
    CHECK(!p.moving && p.pause_left == 400 && p.pos == talos_points()[8]);
    CHECK(p.next_waypoint == 9 && p.eta_ticks == 400 + r.segment_ticks(8));
    CHECK(r.sample(seed, arr + 399).pause_left == 1);
    Sample m = r.sample(seed, arr + 400);
    CHECK(m.moving && m.pause_left == 0);
    CHECK(p.heading == r.sample(seed, arr - 1).heading);  // keeps arrival heading while paused
    // Public schedule is consistent for every waypoint at random times.
    std::mt19937_64 rng(11);
    for (int i = 0; i < 1000; ++i) {
        uint64_t t = rng() >> 20;
        uint16_t wp = uint16_t(rng() % 16);
        uint64_t eta = r.ticks_until_arrival(seed, t, wp);
        CHECK(eta < r.cycle_ticks());
        CHECK(r.sample(seed, t + eta).pos == talos_points()[wp]);
        Sample now = r.sample(seed, t);
        CHECK(r.ticks_until_arrival(seed, t, now.next_waypoint) == now.eta_ticks % r.cycle_ticks());
    }
}

static void test_pause_two_point() {
    RouteConfig c;
    c.points = {{0, 0}, {1000, 0}};
    c.speed_cmps = 100;
    c.tick_hz = 10;
    c.pause_per_waypoint = {5, 20};
    Route r = *Route::make(c);
    CHECK(r.segment_ticks(0) == 100 && r.cycle_ticks() == 100 + 20 + 100 + 5);
}

static AggroConfig acfg() {
    AggroConfig a;
    a.aggro_radius_cm = 3000; a.leash_radius_cm = 6000; a.tether_radius_cm = 20000;
    a.reaggro_radius_cm = 1500; a.melee_radius_cm = 200; a.snap_radius_cm = 100;
    a.chase_speed_cmps = 800; a.return_speed_cmps = 1200;
    return a;
}

static int64_t dist(Point a, Point b) {
    int64_t dx = a.x - b.x, dy = a.y - b.y;
    return int64_t(isqrt(uint64_t(dx * dx + dy * dy)));
}

static void test_aggro() {
    Route r = talos();
    AggroConfig cfg = acfg();
    CHECK(valid(cfg, r));
    { AggroConfig bad = cfg; bad.leash_radius_cm = bad.aggro_radius_cm; CHECK(!valid(bad, r)); }
    { AggroConfig bad = cfg; bad.return_speed_cmps = 400; CHECK(!valid(bad, r)); }

    const uint64_t seed = 7;
    Agent a(&r, seed, 3, cfg);
    // Pure patrol: agent == sample.
    for (int i = 0; i < 100; ++i) {
        a.step(std::nullopt);
        CHECK(a.position() == r.sample(seed, a.tick()).pos && a.mode() == Mode::kPatrol);
    }
    // Hysteresis: target outside aggro radius but inside leash does not start a chase.
    Point me = a.position();
    a.step(Point{me.x + 4000, me.y});
    CHECK(a.mode() == Mode::kPatrol);
    // Target inside aggro: chase.
    me = a.position();
    Point tgt{me.x + 2500, me.y};
    a.step(tgt);
    CHECK(a.mode() == Mode::kChase);
    for (int i = 0; i < 100; ++i) a.step(tgt);
    CHECK(a.mode() == Mode::kChase);
    CHECK(dist(a.position(), tgt) <= 200 + 1);  // stops at melee radius
    // Target drifts to 4000 (outside aggro, inside leash): still chasing.
    Point far4{a.position().x + 4000, a.position().y};
    a.step(far4);
    CHECK(a.mode() == Mode::kChase);
    // Beyond leash: return.
    Point far{a.position().x + 7000, a.position().y};
    a.step(far);
    CHECK(a.mode() == Mode::kReturn);
    // While returning, a target between reaggro and aggro does NOT re-trigger.
    Point mid{a.position().x + 2500, a.position().y};
    a.step(mid);
    CHECK(a.mode() == Mode::kReturn);
    int guard = 0;
    while (a.mode() == Mode::kReturn && guard++ < 100000) a.step(std::nullopt);
    CHECK(a.mode() == Mode::kPatrol);
    a.step(std::nullopt);
    CHECK(a.position() == r.sample(seed, a.tick()).pos);
    // Tether: a runner luring the monster far away forces return.
    Agent b(&r, seed, 4, cfg);
    Point lure = b.position();
    bool returned = false;
    for (int i = 0; i < 5000 && !returned; ++i) {
        lure.x += 30;  // 600 cm/s runner, stays inside aggro/leash
        lure.y += 0;
        Point pos = b.position();
        Point t{pos.x + 2000, pos.y};  // always 2000 cm ahead of the monster
        b.step(t);
        returned = b.mode() == Mode::kReturn;
    }
    CHECK(returned);
    // Packed state reflects mode.
    CHECK(b.pack_state().mode == uint8_t(Mode::kReturn));
}

static void test_pack() {
    PackedState s;
    s.tick = 0x0102030405060708ull; s.x = -123456; s.y = 4000000; s.id = 513; s.heading = 40000;
    s.next_waypoint = 9; s.mode = 2; s.flags = kFlagMoving;
    uint8_t buf[kPackedSize];
    ByteWriter w(buf);
    pack(s, w);
    CHECK(w.ok() && w.size() == kPackedSize && kPackedSize <= 24);
    CHECK(buf[0] == 0x08 && buf[7] == 0x01);  // little-endian
    ByteReader rd(buf);
    PackedState o;
    CHECK(unpack(rd, o) && o == s && rd.at_end());
    // Short buffer fails both ways.
    uint8_t small[23];
    ByteWriter w2(small);
    pack(s, w2);
    CHECK(!w2.ok());
    ByteReader r2(std::span<const uint8_t>(buf, 23));
    PackedState o2;
    CHECK(!unpack(r2, o2));
    // Invalid mode / flags / range rejected.
    uint8_t bad[kPackedSize];
    std::memcpy(bad, buf, sizeof buf);
    bad[22] = 3;
    ByteReader r3(bad);
    CHECK(!unpack(r3, o2));
    std::memcpy(bad, buf, sizeof buf);
    bad[23] = 0x80;
    ByteReader r4(bad);
    CHECK(!unpack(r4, o2));
    // Random bytes never crash and accepted ones round-trip.
    std::mt19937_64 rng(77);
    for (int i = 0; i < 20000; ++i) {
        uint8_t rb[kPackedSize + 4];
        for (auto& b : rb) b = uint8_t(rng());
        ByteReader rr(std::span<const uint8_t>(rb, 1 + rng() % sizeof rb));
        PackedState p;
        if (unpack(rr, p)) {
            uint8_t out[kPackedSize];
            ByteWriter ww(out);
            pack(p, ww);
            CHECK(std::memcmp(out, rb, kPackedSize) == 0);
        }
    }
}

static void test_extrapolate() {
    Route r = talos();
    AggroConfig cfg = acfg();
    const uint64_t seed = 7;
    Agent a(&r, seed, 1, cfg);
    for (int i = 0; i < 50; ++i) a.step(std::nullopt);
    PackedState p = a.pack_state();
    PackedState e = extrapolate(r, seed, cfg, p, 5000);
    CHECK(e.tick == 5000 && Point{e.x, e.y} == r.sample(seed, 5000).pos);
    // Chase extrapolation tracks the real agent in a straight run.
    Point me = a.position();
    Point tgt{me.x, me.y + 2900};
    a.step(tgt);
    PackedState c = a.pack_state();
    CHECK(c.mode == uint8_t(Mode::kChase));
    Agent shadow = a;
    for (int i = 0; i < 40; ++i) shadow.step(tgt);
    PackedState ex = extrapolate(r, seed, cfg, c, c.tick + 40);
    CHECK(std::abs(ex.y - shadow.position().y) <= 40 && std::abs(ex.x - shadow.position().x) <= 40);
}

static void test_fuzz() {
    std::mt19937_64 rng(2024);
    for (int it = 0; it < 3000; ++it) {
        RouteConfig c;
        size_t n = 2 + rng() % (it % 50 == 0 ? 4095 : 12);
        bool extreme = it % 3 == 0;
        for (size_t i = 0; i < n; ++i) {
            auto coord = [&] {
                if (extreme) return (rng() & 1) ? kCoordLimit : -kCoordLimit;
                return int32_t(int64_t(rng() % (2 * kCoordLimit + 1)) - kCoordLimit);
            };
            Point p{coord(), coord()};
            if (i && p == c.points.back()) p.x = p.x == kCoordLimit ? p.x - 1 : p.x + 1;
            c.points.push_back(p);
        }
        if (c.points.front() == c.points.back()) c.points.back().y += c.points.back().y > 0 ? -1 : 1;
        c.speed_cmps = (rng() & 1) ? 1 : 1 + uint32_t(rng() % kMaxSpeedCmps);
        c.tick_hz = (rng() & 1) ? kMaxTickHz : 1 + uint32_t(rng() % kMaxTickHz);
        c.pause_ticks = (rng() & 1) ? kMaxPauseTicks : uint32_t(rng() % 1000);
        auto r = Route::make(c);
        if (!r) continue;  // duplicate-adjacent or similar; still must not crash
        for (int k = 0; k < 50; ++k) {
            uint64_t seed = rng(), t = (k & 1) ? rng() : UINT64_MAX - k;
            Sample s = r->sample(seed, t);
            CHECK(std::abs(int64_t(s.pos.x)) <= kCoordLimit && std::abs(int64_t(s.pos.y)) <= kCoordLimit);
            CHECK(s.next_waypoint < r->waypoint_count());
            uint16_t wp = uint16_t(rng() % r->waypoint_count());
            CHECK(r->ticks_until_arrival(seed, t, wp) < r->cycle_ticks());
        }
        // Agent with extreme targets.
        AggroConfig a = acfg();
        a.return_speed_cmps = std::max(a.return_speed_cmps, c.speed_cmps + 1);
        if (!valid(a, *r)) continue;
        Agent ag(&*r, rng(), 1, a);
        for (int k = 0; k < 200; ++k) {
            std::optional<Point> tg;
            if (rng() % 4) tg = Point{int32_t(rng()), int32_t(rng())};  // even out of range
            ag.step(tg);
            Point p = ag.position();
            CHECK(std::abs(int64_t(p.x)) <= kCoordLimit + 1 && std::abs(int64_t(p.y)) <= kCoordLimit + 1);
        }
    }
}

int main() {
    test_math();
    test_seeds();
    test_validation();
    test_golden();
    test_wraparound_and_purity();
    test_motion_continuity();
    test_pause_and_schedule();
    test_pause_two_point();
    test_aggro();
    test_pack();
    test_extrapolate();
    test_fuzz();
    if (g_fail) {
        std::printf("%d check(s) failed\n", g_fail);
        return 1;
    }
    std::printf("all wander tests passed\n");
    return 0;
}
