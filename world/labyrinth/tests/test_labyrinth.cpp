#include "labyrinth.h"

#include <cstdio>
#include <set>

using namespace gorgo::labyrinth;

static int g_fail = 0;
#define CHECK(c) do { if (!(c)) { std::printf("FAIL %s:%d %s\n", __FILE__, __LINE__, #c); ++g_fail; } } while (0)

static void check_invariants(const Labyrinth& l, int size) {
    CHECK(l.size == size);
    CHECK(l.floor.size() == static_cast<std::size_t>(size) * size);
    // border is wall
    for (int i = 0; i < size; ++i) {
        CHECK(!l.is_floor(i, 0)); CHECK(!l.is_floor(i, size - 1));
        CHECK(!l.is_floor(0, i)); CHECK(!l.is_floor(size - 1, i));
    }
    // all floor connected, gates and centre included
    CHECK(reachable_count(l, l.centre) == floor_count(l));
    CHECK(l.is_floor(l.gate_n.x, l.gate_n.y));
    CHECK(l.is_floor(l.gate_s.x, l.gate_s.y));
    CHECK(reachable_count(l, l.gate_n) == floor_count(l));
    CHECK(reachable_count(l, l.gate_s) == floor_count(l));
    // chamber fully floor
    for (int y = l.chamber_y0; y <= l.chamber_y1; ++y)
        for (int x = l.chamber_x0; x <= l.chamber_x1; ++x) CHECK(l.is_floor(x, y));
    // shafts: floor, in bounds, in own corner quadrant, near corner
    for (int i = 0; i < 4; ++i) {
        const Cell s = l.shafts[static_cast<std::size_t>(i)];
        CHECK(l.is_floor(s.x, s.y));
        CHECK((s.x < size / 2) == (i == 0 || i == 3));
        CHECK((s.y < size / 2) == (i == 0 || i == 1));
        const int ex = (s.x < size / 2) ? s.x : size - 1 - s.x;
        const int ey = (s.y < size / 2) ? s.y : size - 1 - s.y;
        CHECK(ex <= 7 && ey <= 7);
    }
    // braiding: more edges than a spanning tree => loops exist
    CHECK(l.loops_added >= 10);
}

int main() {
    // Gate offsets: map.json gives gate_n/gate_s at Knossos centre -/+ 48 m in y, cell_m 4 -> +-12 cells
    // (verified against the real map by check_map_gates.py, so no map position is hard-coded here).
    {
        Labyrinth l = generate(1, 1);
        CHECK(l.gate_n == (Cell{20, 8}));
        CHECK(l.gate_s == (Cell{20, 32}));
        CHECK(l.centre == (Cell{20, 20}));
    }

    // bad sizes
    CHECK(generate(1, 1, 40).size == 0);
    CHECK(generate(1, 1, 5).size == 0);

    // determinism
    for (std::uint64_t s : {0ULL, 1ULL, 0xFFFFFFFFFFFFFFFFULL, 123456789ULL}) {
        CHECK(hash(generate(s, 3)) == hash(generate(s, 3)));
        CHECK(generate(s, 3).floor == generate(s, 3).floor);
    }

    // seasons differ (and seeds differ)
    {
        std::set<std::uint64_t> hs;
        for (std::uint32_t season = 0; season < 64; ++season) hs.insert(hash(generate(42, season)));
        CHECK(hs.size() == 64);
        CHECK(hash(generate(42, 1)) != hash(generate(43, 1)));
    }

    // pinned golden hashes (platform independence)
    std::printf("golden: %llx %llx %llx %llx\n",
                (unsigned long long)hash(generate(0, 0)),
                (unsigned long long)hash(generate(42, 1)),
                (unsigned long long)hash(generate(0xDEADBEEFCAFEF00DULL, 7)),
                (unsigned long long)hash(generate(1, 1, 61)));
    CHECK(hash(generate(0, 0)) == 0xcd0a5230739a5cacULL);
    CHECK(hash(generate(42, 1)) == 0x4a2d11e167289474ULL);
    CHECK(hash(generate(0xDEADBEEFCAFEF00DULL, 7)) == 0x5b04f0239c99198aULL);
    CHECK(hash(generate(1, 1, 61)) == 0x46e8838b2a6c41e8ULL);

    // fuzz
    std::uint64_t rs = 99;
    for (int i = 0; i < 3000; ++i) {
        const std::uint64_t seed = splitmix64(rs);
        const std::uint32_t season = static_cast<std::uint32_t>(splitmix64(rs));
        check_invariants(generate(seed, season), 41);
    }
    for (int sz : {21, 23, 31, 41, 51, 81}) {
        for (int i = 0; i < 100; ++i)
            check_invariants(generate(splitmix64(rs), static_cast<std::uint32_t>(i), sz), sz);
    }

    if (g_fail) { std::printf("%d failures\n", g_fail); return 1; }
    std::printf("all ok\n");
    return 0;
}
