// Navigation graph over a fair::Layout, plus the Minotaur hunting AI.
//
// Everything is integer and a pure function of (layout, seed, inputs per tick),
// so the server and a replaying test agree bit for bit. The server replicates
// MinotaurState (35 bytes, one entity block per docs/network.md); a client can
// restore an Agent from it and carry on, or dead-reckon with extrapolate().
//
// Space: cell (cx, cy) has its centre at (cx*400+200, cy*400+200) cm in the
// Labyrinth's local frame (origin = NW corner of the grid, x east, y south).
// The Minotaur only ever moves along the lines joining the centres of
// neighbouring open cells, and makes every decision when it stands on a centre.
#pragma once

#include <cstdint>
#include <optional>
#include <span>
#include <vector>

#include "fair_labyrinth.h"
#include "gorgo/net/byte_stream.h"

namespace gorgo::labyrinth {

inline constexpr int kCellCm = 400;
inline constexpr int kCells = fair::kSize * fair::kSize;
inline constexpr int kExtentCm = fair::kSize * kCellCm;
inline constexpr uint16_t kNoCell = 0xFFFF;

// Directions: 0=N (y-1), 1=E (x+1), 2=S (y+1), 3=W (x-1); bit = 1<<dir.
inline constexpr int kDx[4] = {0, 1, 0, -1};
inline constexpr int kDy[4] = {-1, 0, 1, 0};

inline int cell_index(int cx, int cy) { return cy * fair::kSize + cx; }
inline int cell_centre_cm(int c) { return c * kCellCm + kCellCm / 2; }
int cell_of_cm(int32_t x_cm, int32_t y_cm);  // clamps into the grid

class NavGraph {
public:
    explicit NavGraph(const fair::Layout& layout);

    bool open(int cell, int dir) const { return (walls_[static_cast<size_t>(cell)] >> dir) & 1; }
    int neighbour(int cell, int dir) const;  // -1 if closed
    // Steps from every cell to `goal` (-1 unreachable; never happens on a valid layout).
    std::vector<int16_t> distance_field(int goal) const;
    // Lowest direction whose neighbour is one step nearer; -1 when already at the goal.
    int step_toward(int cell, const std::vector<int16_t>& field) const;
    // True if a and b share a row or column, are <= max_cells apart and every
    // cell edge between them is open.
    bool line_of_sight(int a, int b, int max_cells) const;
    // Direction of the straight line from a to b (0..3), -1 if not aligned.
    static int aligned_dir(int a, int b);
    // Steps from the chamber (precomputed).
    int depth(int cell) const { return depth_[static_cast<size_t>(cell)]; }

private:
    std::vector<uint8_t> walls_;
    std::vector<int16_t> depth_;
};

enum class Mode : uint8_t { kPatrol = 0, kTrack = 1, kCharge = 2, kStunned = 3, kRam = 4 };  // kRam: gathering at a wall he is about to break

struct Intruder {
    uint16_t id = 0;
    int32_t x_cm = 0, y_cm = 0;
    bool loud = false;  // sprinting, shooting, fighting: heard from further away
    bool marked = false;  // known wherever it is (it carries the king's gold)
};

struct MinotaurConfig {
    uint32_t patrol_cm_per_tick = 22;   // 3.6 m/s at 20 Hz
    uint32_t track_cm_per_tick = 28;
    uint32_t charge_cm_per_tick = 60;
    int sight_cells = 14;               // straight open corridor
    int hear_quiet_cells = 10;           // path distance
    int hear_loud_cells = 13;
    uint32_t track_memory_ticks = 240;  // keep hunting a noise this long
    uint32_t stun_ticks = 30;           // after charging into a wall
    uint32_t feed_ticks = 40;           // pause after catching someone
    uint32_t chain_charges = 0;         // charges it follows a missed one with, after only a short breather; none is steered
    uint32_t chain_stun_ticks = 14;     // that breather
    uint32_t melee_cm = 130;          // anyone this near is caught, whichever side of it they are
    uint32_t horns_cm = 340;          // and this far straight ahead: it gores from where its prey can see it coming
    int patrol_max_depth = 40;          // patrol targets within this many steps of the chamber
};

// The config at escalation `level` (0..kMaxLevel): each level is 10% faster,
// sees and hears one cell further, and recovers 8 ticks sooner (never below 10).
MinotaurConfig scaled(const MinotaurConfig& base, unsigned level);

struct MinotaurState {
    uint64_t tick = 0;
    uint64_t rng = 0;
    int32_t x = 0, y = 0;     // cm
    uint16_t goal = kNoCell;  // patrol waypoint / last known intruder cell
    uint16_t target_id = 0;   // intruder being charged
    uint32_t timer = 0;       // track memory, stun or feed ticks left
    Mode mode = Mode::kPatrol;
    uint8_t dir = 0;          // current movement / facing direction 0..3
    uint8_t attempts = 0;     // failed attempts against it so far (saturates at 255)
    friend bool operator==(const MinotaurState&, const MinotaurState&) = default;
};
inline constexpr size_t kStateBytes = 35;
inline constexpr uint8_t kMaxLevel = 5;  // attempts beyond this change nothing

void pack(const MinotaurState& s, gorgo::net::ByteWriter& w);
// False (out untouched) on a short buffer or any field outside its range.
bool unpack(gorgo::net::ByteReader& r, MinotaurState& out);
// True if the state is possible on this graph (on a centre line, cell in range, ...).
bool plausible(const NavGraph& g, const MinotaurConfig& cfg, const MinotaurState& s);

struct StepResult {
    std::optional<uint16_t> hit;  // intruder caught this tick
    bool mode_changed = false;
    bool rammed = false;          // the wind-up is over: the owner opens the wall now, he charges from the next tick
};

class Minotaur {
public:
    Minotaur(const NavGraph* graph, const MinotaurConfig& cfg, uint64_t seed);
    // Resume from replicated state; nullopt if implausible for this graph.
    static std::optional<Minotaur> restore(const NavGraph* graph, const MinotaurConfig& cfg,
                                           const MinotaurState& s);

    // Advance exactly one tick. `intruders` may be in any order.
    StepResult step(std::span<const Intruder> intruders);

    // A failed attempt (a catch counts automatically; the server also calls this
    // when a party is wiped out elsewhere or gives up). Makes it stronger, up to kMaxLevel.
    void fail_attempt();
    // The hallways moved under it (same graph object, new walls): forget the goal and patrol what is reachable now.
    void relayout();
    // Break a wall: walk to the middle of `cell`, stand `windup` ticks facing `dir`, then charge through it. Sighting
    // someone on the way there, or catching them, calls it off.
    void ram(int cell, int dir, uint32_t windup);
    bool ramming() const { return ram_cell_ >= 0 || s_.mode == Mode::kRam; }
    // A heavy blow: stopped where it stands for a moment, any rush lost. Not while already stopped or breaking a wall.
    void stagger(uint32_t ticks);
    void set_chilled(bool chilled) { chilled_ = chilled; }  // moves at half pace (server side only)
    unsigned level() const { return s_.attempts < kMaxLevel ? s_.attempts : kMaxLevel; }

    const MinotaurState& state() const { return s_; }
    int cell() const { return cell_of_cm(s_.x, s_.y); }

private:
    Minotaur(const NavGraph* g, const MinotaurConfig& c, const MinotaurState& s, std::vector<uint16_t> patrol);
    bool at_centre() const;
    uint32_t speed() const;
    void decide(std::span<const Intruder> intruders, StepResult& res);
    void end_charge(StepResult& res);  // the charge ran out: the breather before the next, or the long stun
    void pick_patrol_goal(int from);
    uint64_t rand();

    const NavGraph* g_;
    MinotaurConfig cfg_;   // base values
    MinotaurConfig eff_;   // base values at the current level
    MinotaurState s_;
    std::vector<uint16_t> patrol_;  // cells eligible as patrol goals, ascending
    int ram_cell_ = -1;             // where he is going to break through from (server side only, like chained_)
    uint8_t ram_dir_ = 0;
    uint32_t ram_ticks_ = 0;
    bool chilled_ = false;
    uint32_t chained_ = 0;          // charges already followed up (server side only: not part of the state on the wire)
};

// Client dead reckoning between server states: walks along `dir` at the mode's
// speed and stops at the next cell centre (the next decision is unknowable).
MinotaurState extrapolate(const MinotaurConfig& cfg, const MinotaurState& s, uint64_t to_tick);

}  // namespace gorgo::labyrinth
