#include "fair_labyrinth.h"

#include <cstdio>
#include <fstream>
#include <sstream>
#include <string>

using namespace gorgo::labyrinth::fair;

static int g_fail = 0;
#define CHECK(c) do { if (!(c)) { std::printf("FAIL %s:%d %s\n", __FILE__, __LINE__, #c); ++g_fail; } } while (0)

int main() {
    std::ifstream f(GORGO_FAIR_GOLDEN);
    CHECK(f.is_open());
    std::string line;
    int rows = 0;
    while (std::getline(f, line)) {
        if (line.empty() || line[0] == '#') continue;
        std::istringstream is(line);
        unsigned long long seed = 0, expect = 0;
        unsigned season = 0;
        std::string hex;
        is >> seed >> season >> hex;
        expect = std::stoull(hex, nullptr, 16);
        Layout l = generate(seed, season);
        if (hash(l) != expect) std::printf("golden mismatch seed=%llu season=%u\n", seed, season);
        CHECK(hash(l) == expect);
        CHECK(hash(generate(seed, season)) == hash(l));  // deterministic
        auto d = depths(l);
        for (int v : d) CHECK(v >= 0 && v <= 70);        // connected, bounded depth
        CHECK(l.shaft_spread <= kFairTol);
        CHECK(l.gate_spread <= kFairTol);
        int open = 0;
        for (bool o : l.shaft_open) open += o;
        CHECK(open == 2);
        // edge consistency
        for (int y = 0; y < kSize; ++y)
            for (int x = 0; x < kSize; ++x) {
                auto w = l.walls[static_cast<std::size_t>(y) * kSize + x];
                if (w & 2) CHECK(x + 1 < kSize && (l.walls[static_cast<std::size_t>(y) * kSize + x + 1] & 8));
                if (w & 4) CHECK(y + 1 < kSize && (l.walls[static_cast<std::size_t>(y + 1) * kSize + x] & 1));
            }
        ++rows;
    }
    CHECK(rows >= 8);
    Layout a = generate(7, 0), b = generate(7, 1);
    CHECK(hash(a) != hash(b));
    if (g_fail) { std::printf("%d failures\n", g_fail); return 1; }
    std::printf("fair labyrinth: %d golden rows ok\n", rows);
    return 0;
}
