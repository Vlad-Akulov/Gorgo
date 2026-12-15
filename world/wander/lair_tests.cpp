// Lair wander tests. `lair_tests --vectors` prints the pinned vector table (to refresh the copy in
// client/godot_map/tests/run_monsters_tests.gd, which must produce the same numbers).
#include <cstdio>
#include <cstring>
#include <map>

#include "behavior.h"

using namespace gorgo::wander;

static int g_fail = 0;
#define CHECK(...)                                                                \
    do {                                                                          \
        if (!(__VA_ARGS__)) {                                                     \
            std::printf("FAIL %s:%d: %s\n", __FILE__, __LINE__, #__VA_ARGS__);    \
            ++g_fail;                                                             \
        }                                                                         \
    } while (0)

static const std::string kRoot = GORGO_REPO_ROOT;

// Synthetic ground shared with the Godot test: 60x60 tiles of 1600 cm, a hole every few tiles.
static GroundMask synthetic_mask() {
    GroundMask m;
    m.width = m.height = 60;
    m.tile_cm = 1600;
    m.ok.resize(60 * 60);
    for (int ty = 0; ty < 60; ++ty)
        for (int tx = 0; tx < 60; ++tx) m.ok[size_t(ty * 60 + tx)] = (tx * 7 + ty * 13) % 5 != 0;
    return m;
}

struct VecCase {
    const char* name;
    bool ground;
    Point center;
    uint32_t radius_cm, speed_cmps, pause_ticks;
    uint64_t seed;
};
// Ground cases start on a good tile: (50400, 52000) is tile (31,32), (7*31+13*32)%5 = 3. (48000, 48000) is a hole.
static const VecCase kCases[] = {
    {"open_r30m", false, {51200, 51200}, 3000, 150, 100, 1},
    {"open_big_seed", false, {51200, 51200}, 21000, 100, 400, 0xFFFFFFFFFFFFFFFFull},
    {"ground_r30m", true, {50400, 52000}, 3000, 150, 100, 7},
    {"ground_r100m", true, {50400, 52000}, 10000, 200, 60, 123456789ull},
    {"ground_fast", true, {52000, 49500}, 5000, 900, 0, 42},
};
static const uint64_t kTicks[] = {0, 1, 2, 19, 20, 100, 399, 400, 1000, 4567, 12345, 99999, 1000003, 987654321};

static void print_vectors() {
    GroundMask m = synthetic_mask();
    for (const VecCase& c : kCases) {
        LairConfig cfg{c.center, c.radius_cm, c.speed_cmps, 20, c.pause_ticks, c.ground ? &m : nullptr};
        auto w = LairWander::make(cfg);
        for (uint64_t t : kTicks) {
            LairSample s = w->sample(c.seed, t);
            std::printf("\t[\"%s\", %llu, %llu, %d, %d, %u, %d],\n", c.name, (unsigned long long)c.seed,
                        (unsigned long long)t, s.pos.x, s.pos.y, unsigned(s.heading), s.moving ? 1 : 0);
        }
    }
}

// Pinned output of the C++ code; the Godot test carries the same table.
// [case, seed, tick, x_cm, y_cm, heading, moving]
struct Vec { const char* name; uint64_t seed, tick; int32_t x, y; unsigned heading; int moving; };
#include "lair_vectors.inc"

static const VecCase* find_case(const char* name) {
    for (const VecCase& c : kCases)
        if (!std::strcmp(c.name, name)) return &c;
    return nullptr;
}

static void test_vectors() {
    GroundMask m = synthetic_mask();
    size_t n = 0;
    for (const auto& v : kVec) {
        const VecCase* c = find_case(v.name);
        CHECK(c != nullptr);
        if (!c) continue;
        LairConfig cfg{c->center, c->radius_cm, c->speed_cmps, 20, c->pause_ticks, c->ground ? &m : nullptr};
        auto w = LairWander::make(cfg);
        LairSample s = w->sample(v.seed, v.tick);
        bool ok = s.pos.x == v.x && s.pos.y == v.y && s.heading == v.heading && s.moving == (v.moving != 0);
        if (!ok) std::printf("  vector %s seed=%llu tick=%llu: got (%d,%d) h=%u m=%d\n", v.name, (unsigned long long)v.seed,
                             (unsigned long long)v.tick, s.pos.x, s.pos.y, unsigned(s.heading), s.moving);
        CHECK(ok);
        ++n;
    }
    CHECK(n == sizeof(kCases) / sizeof(kCases[0]) * (sizeof(kTicks) / sizeof(kTicks[0])));
}

// Legs are probed every metre, so a position may clip a bad tile's corner: allow 1 m of slack.
static bool near_ground(const GroundMask& m, Point p) {
    if (m.at(p)) return true;
    for (int dx = -100; dx <= 100; dx += 100)
        for (int dy = -100; dy <= 100; dy += 100)
            if (m.at({p.x + dx, p.y + dy}) && dx * dx + dy * dy <= 100 * 100 * 2) return true;
    return false;
}

static void test_properties() {
    GroundMask m = synthetic_mask();
    for (const VecCase& c : kCases) {
        LairConfig cfg{c.center, c.radius_cm, c.speed_cmps, 20, c.pause_ticks, c.ground ? &m : nullptr};
        auto w = LairWander::make(cfg);
        CHECK(w.has_value());
        const int64_t R = c.radius_cm;
        const int64_t step_q = int64_t(c.speed_cmps) * 256 / 20 + 256;  // cm/tick, Q8, a little slack
        LairSample prev = w->sample(c.seed, 0);
        size_t moved = 0;
        for (uint64_t t = 1; t < 40000; ++t) {
            LairSample s = w->sample(c.seed, t);
            int64_t dx = int64_t(s.pos.x) - c.center.x, dy = int64_t(s.pos.y) - c.center.y;
            if (dx * dx + dy * dy > R * R) { CHECK(false); break; }
            int64_t ex = int64_t(s.pos.x) - prev.pos.x, ey = int64_t(s.pos.y) - prev.pos.y;
            if (isqrt(uint64_t(ex * ex + ey * ey)) * 256 > uint64_t(step_q)) { CHECK(false); break; }
            if (c.ground && !near_ground(m, s.pos)) { CHECK(false); break; }
            if (s.pos != prev.pos) ++moved;
            // pure function: the same call twice agrees, and an independent instance agrees
            if (t % 997 == 0) CHECK(w->sample(c.seed, t) == LairWander::make(cfg)->sample(c.seed, t));
            prev = s;
        }
        CHECK(moved > 1000);
        // different seeds take different trips
        CHECK(!(w->sample(c.seed, 5000) == w->sample(c.seed + 1, 5000)) || !(w->sample(c.seed, 9000) == w->sample(c.seed + 1, 9000)));
    }
}

static void test_make_errors() {
    LairConfig ok{{0, 0}, 1000, 100, 20, 10, nullptr};
    LairError e;
    CHECK(LairWander::make(ok, &e) && e == LairError::kOk);
    LairConfig c = ok;
    c.radius_cm = 0;      CHECK(!LairWander::make(c, &e) && e == LairError::kBadRadius);
    c = ok; c.speed_cmps = 0;   CHECK(!LairWander::make(c, &e) && e == LairError::kBadSpeed);
    c = ok; c.tick_hz = 0;      CHECK(!LairWander::make(c, &e) && e == LairError::kBadTickHz);
    c = ok; c.pause_ticks = kMaxPauseTicks + 1; CHECK(!LairWander::make(c, &e) && e == LairError::kBadPause);
    c = ok; c.center = {kCoordLimit, 0};        CHECK(!LairWander::make(c, &e) && e == LairError::kOutOfRange);
    // a centre on bad ground never leaves it
    GroundMask m = synthetic_mask();
    LairConfig stuck{{48000, 48000}, 3000, 150, 20, 100, &m};  // tile (30,30) is a hole
    auto w = LairWander::make(stuck);
    CHECK(w && w->sample(3, 777).pos == stuck.center && !w->sample(3, 777).moving);
}

static void test_wire_state() {
    LairConfig cfg{{50400, 52000}, 3000, 150, 20, 100, nullptr};
    auto w = LairWander::make(cfg);
    for (uint64_t t : {0ull, 37ull, 400ull, 12345ull}) {
        PackedState s = lair_state(*w, 99, 7, t), back;
        uint8_t buf[kPackedSize];
        gorgo::net::ByteWriter wr{std::span<uint8_t>(buf)};
        pack(s, wr);
        gorgo::net::ByteReader rd{std::span<const uint8_t>(buf)};
        CHECK(unpack(rd, back) && back == s);
        LairSample ls = w->sample(99, t);
        CHECK(s.x == ls.pos.x && s.y == ls.pos.y && s.heading == ls.heading && ((s.flags & kFlagMoving) != 0) == ls.moving);
        CHECK(s.id == 7 && s.mode == uint8_t(Mode::kPatrol) && s.tick == t);
    }
}

static std::map<std::string, MonsterBehavior> load_real() {
    std::map<std::string, MonsterBehavior> b;
    std::string err;
    CHECK(load_behavior_dir(kRoot + "/assets/behavior", b, &err));
    return b;
}

// Real maps: every lair the loader plans becomes a wanderer that stays in its radius and on its ground.
static void test_real_maps() {
    auto beh = load_real();
    for (const char* name : {"troy_proto", "arcadia_proto", "archipelago_proto", "crete_proto"}) {
        const std::string path = kRoot + "/maps/" + name + "/map.json";
        SpawnPlan plan;
        std::string err;
        CHECK(plan_spawns(path, beh, 1234, plan, &err));
        GroundMask land, sea;
        CHECK(load_ground_mask(path, GroundKind::kLand, land, &err));
        CHECK(load_ground_mask(path, GroundKind::kSea, sea, &err));
        for (const LairSpec& l : plan.lairs) {
            const GroundMask* g = l.layer == "sea" ? &sea : &land;
            auto w = make_lair(l, g, &err);
            CHECK(w.has_value());
            if (!w) continue;
            int64_t R = l.wander_radius_cm;
            size_t away = 0;
            for (uint64_t t = 0; t < 60000; t += 3) {
                LairSample s = w->sample(l.seed, t);
                int64_t dx = int64_t(s.pos.x) - l.pos.x, dy = int64_t(s.pos.y) - l.pos.y;
                CHECK(dx * dx + dy * dy <= R * R);
                CHECK(near_ground(*g, s.pos) || s.pos == l.pos);
                if (s.pos != l.pos) ++away;
            }
            if (g->at(l.pos)) CHECK(away > 1000);  // a lair on valid ground actually roams
            else std::printf("  note: %s/%s lair centre is off its ground mask, stays put\n", name, l.map_id.c_str());
        }
    }
    GroundMask bad;
    std::string err;
    CHECK(!load_ground_mask(kRoot + "/maps/proto0.json", GroundKind::kLand, bad, &err));
    CHECK(!load_ground_mask(kRoot + "/maps/nope/map.json", GroundKind::kLand, bad, &err));
}

int main(int argc, char** argv) {
    if (argc > 1 && !std::strcmp(argv[1], "--vectors")) { print_vectors(); return 0; }
    test_vectors();
    test_properties();
    test_make_errors();
    test_wire_state();
    test_real_maps();
    if (g_fail) { std::printf("%d check(s) FAILED\n", g_fail); return 1; }
    std::printf("lair_tests: all passed\n");
    return 0;
}
