// Hades, a trial layer (server flag --hades, off by default; docs/features/hades.md): a cavern beside the Labyrinth where
// the cities' dead wait. It is stamped into the Labyrinth's own tile map, east of the maze, so walking, walls, shots and
// beasts below work there as they do in the Labyrinth. Coordinates here are that map's local metres; add kMazeWorldX in x
// for the world frame. client/scripts/fps/hades_view.gd draws the same numbers.
#pragma once

#include <string>
#include <vector>

#include "gorgo/game/map.h"

namespace gorgo::game::hades {

inline constexpr int kX0 = 186, kX1 = 246, kY0 = 40, kY1 = 130;  // the floor: [x0, x1) x [y0, y1) tiles
inline constexpr int kStyxY0 = 86, kStyxY1 = 92;                 // the river, crossed by two fords
inline constexpr int kFordW = 196, kFordE = 232, kFordWide = 4;
inline constexpr int kWestEdge = 175;                            // anything east of this column is Hades
inline constexpr int kWidthTiles = 256;
inline constexpr float kArriveX = 216.0f, kArriveY = 124.0f;     // where the Spartan comes down, and goes back up
inline constexpr float kThroneX = 216.0f, kThroneY = 46.0f;      // where shades are given to Hades
inline constexpr float kHoundX = 216.0f, kHoundY = 80.0f;        // Cerberus, on the dead's side of the river

inline bool floor_at(int x, int y) {
    if (x < kX0 || x >= kX1 || y < kY0 || y >= kY1) return false;
    if (y < kStyxY0 || y >= kStyxY1) return true;
    return (x >= kFordW && x < kFordW + kFordWide) || (x >= kFordE && x < kFordE + kFordWide);
}

}  // namespace gorgo::game::hades
