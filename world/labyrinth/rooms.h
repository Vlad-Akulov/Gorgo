// The Labyrinth as the myth tells it: many rooms joined by hallways, that rearrange while you walk. It produces the same
// cell layout as fair_labyrinth (so the tile map, the Minotaur and the clients read it unchanged), from two inputs: the
// match seed and which hallways are open right now. The server changes the second; everything else follows from it.
//
// Rooms stand on a 7 x 7 lattice, 6 cells apart: each is 3 x 3 cells (11 m across), the middle one is the 5 x 5 chamber.
// 84 hallways (3 m wide) can join neighbouring rooms. Cells in no room and no open hallway are solid rock (walls == 0).
#pragma once
#include <array>
#include <cstdint>

#include "fair_labyrinth.h"

namespace gorgo::labyrinth::rooms {

inline constexpr int kRooms = 7;                 // per side
inline constexpr int kRoomCount = kRooms * kRooms;
inline constexpr int kPitch = 6;                 // cells between room centres
inline constexpr int kLinks = 2 * kRooms * (kRooms - 1);
// Extra passage bit (beside N=1 E=2 S=4 W=8): the 1 m post at the cell's south-east corner is gone (an open floor).
inline constexpr uint8_t kOpenPost = 16;

inline int centre_cell(int room_coord) { return 2 + kPitch * room_coord; }
inline int room_index(int i, int j) { return j * kRooms + i; }
// The two rooms a hallway joins (a is west or north of b).
struct Ends { int a, b; };
Ends ends(int link);

// Which hallways are open: bit `link`.
struct Links {
    uint64_t lo = 0;
    uint32_t hi = 0;
    bool get(int k) const { return k < 64 ? (lo >> k) & 1 : (hi >> (k - 64)) & 1; }
    void set(int k, bool v) {
        if (k < 64) lo = v ? lo | (1ull << k) : lo & ~(1ull << k);
        else hi = v ? hi | (1u << (k - 64)) : hi & ~(1u << (k - 64));
    }
    friend bool operator==(const Links&, const Links&) = default;
};

// New hallways: those in `frozen` keep their state in `now`, the others are redrawn. Every room stays reachable (a frozen
// closed hallway is opened only when there is no other way).
Links reshuffle(const Links& now, const Links& frozen, uint64_t rng_seed);
Links initial(uint64_t match_seed, uint32_t season);
// How a room is laid out inside: clear floor, four pillars, or walls between some of its cells. Every layout keeps the
// middle and the four hallway mouths joined, and no layout ever changes.
enum class Shape : uint8_t { Clear, Pillared, Pinwheel, Galleries };
Shape shape(uint64_t match_seed, int room);

fair::Layout build(uint64_t match_seed, const std::array<bool, 4>& shaft_open, const Links& links);

}  // namespace gorgo::labyrinth::rooms
