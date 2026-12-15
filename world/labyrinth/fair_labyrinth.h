// C++ port of tools/labyrinth/gen.py: the fair, seasonal Labyrinth layout.
// Pure function of (match_seed, season). Integer arithmetic only, so the output
// is byte-identical to the Python reference (see fair_golden.txt).
// Passage bits per cell: N=1, E=2, S=4, W=8, set = open. Row-major, y south.
#pragma once
#include <array>
#include <cstdint>
#include <vector>

namespace gorgo::labyrinth::fair {

inline constexpr int kSize = 41;
inline constexpr int kCentre = 20;
inline constexpr int kChamberR = 2;   // 5x5 chamber, cells 18..22
inline constexpr int kFairTol = 4;    // max step spread among shafts, and among gates

struct Layout {
    std::vector<std::uint8_t> walls;      // kSize*kSize passage bits
    std::array<bool, 4> shaft_open{};     // nw, ne, se, sw
    int shaft_spread = 0, gate_spread = 0;
};

Layout generate(std::uint64_t match_seed, std::uint32_t season);

// Walking steps from the chamber to every cell (-1 if unreachable).
std::vector<int> depths(const Layout& l);

// FNV-1a 64 over the passage bytes, then the four shaft flags.
std::uint64_t hash(const Layout& l);

}  // namespace gorgo::labyrinth::fair
