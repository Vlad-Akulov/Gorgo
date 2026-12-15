// Deterministic labyrinth generator. Pure function of (match_seed, season, size).
// Integer arithmetic only; own PRNG; identical output on every platform.
#pragma once
#include <array>
#include <cstdint>
#include <vector>

namespace gorgo::labyrinth {

inline constexpr int kDefaultSize = 41;  // cells per side (must be odd, >= 21)
inline constexpr int kCellMeters = 4;

struct Cell {
    int x = 0;
    int y = 0;
    friend bool operator==(Cell a, Cell b) { return a.x == b.x && a.y == b.y; }
};

struct Labyrinth {
    int size = 0;                      // width == height, in cells
    std::vector<std::uint8_t> floor;   // size*size, row-major (y*size+x); 1 = floor, 0 = wall
    Cell gate_n{};                     // matches map.json gate_n (centre - 12 cells in y)
    Cell gate_s{};                     // matches map.json gate_s (centre + 12 cells in y)
    Cell centre{};                     // middle of the goal chamber (Minotaur)
    int chamber_x0 = 0, chamber_y0 = 0, chamber_x1 = 0, chamber_y1 = 0;  // inclusive 5x5 rect
    std::array<Cell, 4> shafts{};      // candidates: NW, NE, SE, SW (order of map.json shaft_regions)
    int loops_added = 0;

    bool in_bounds(int x, int y) const { return x >= 0 && y >= 0 && x < size && y < size; }
    bool is_floor(int x, int y) const { return in_bounds(x, y) && floor[static_cast<std::size_t>(y) * size + x] != 0; }
};

// Returns an empty Labyrinth (size==0) if size is even or < 21.
Labyrinth generate(std::uint64_t match_seed, std::uint32_t season, int size = kDefaultSize);

// FNV-1a 64 over size, grid, gates, centre, shafts. Stable across platforms.
std::uint64_t hash(const Labyrinth& l);

// Number of floor cells reachable from `from` (4-neighbour). 0 if `from` is not floor.
int reachable_count(const Labyrinth& l, Cell from);
int floor_count(const Labyrinth& l);

// splitmix64, exposed for tests.
std::uint64_t splitmix64(std::uint64_t& state);

}  // namespace gorgo::labyrinth
