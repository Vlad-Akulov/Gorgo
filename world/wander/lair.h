// Deterministic lair wandering for position-only (non-anchored) monsters.
//
// A lair monster lives at a centre point and makes round trips: out to a seeded point inside its
// wander radius, a pause, and back, one trip per fixed-length slot, then rests at the centre until
// the slot ends. Like Route, integer-only and a pure function of (config, seed, tick), so server
// and clients compute the same position and only occasional corrections need replicating.
// The Godot client mirrors this in client/godot_map/monsters/lair_wander.gd; both are checked
// against the same vectors (lair_tests.cpp, run_monsters_tests.gd).
#pragma once

#include <cstdint>
#include <optional>
#include <string>
#include <vector>

#include "wander.h"

namespace gorgo::wander {

// Which tiles a lair monster may walk on: one flag per map tile (row-major from the NW corner).
struct GroundMask {
    int32_t width = 0, height = 0;  // tiles
    int32_t tile_cm = 0;
    std::vector<uint8_t> ok;        // 1 = allowed
    bool at(Point p) const;         // false outside the map
};

struct LairConfig {
    Point center;               // cm
    uint32_t radius_cm = 0;     // wander radius (= the behaviour's tether radius)
    uint32_t speed_cmps = 0;    // patrol speed
    uint32_t tick_hz = 20;
    uint32_t pause_ticks = 0;   // rest at the far point
    const GroundMask* ground = nullptr;  // optional; each leg is probed every metre, so a monster
                                         // can clip a corner of a bad tile by under a metre
};

enum class LairError : uint8_t { kOk, kBadRadius, kBadSpeed, kBadTickHz, kBadPause, kOutOfRange };

struct LairSample {
    Point pos;
    uint16_t heading = 0;  // 65536 == 360 degrees, as Sample
    bool moving = false;
    friend bool operator==(const LairSample&, const LairSample&) = default;
};

class LairWander {
public:
    static std::optional<LairWander> make(const LairConfig& cfg, LairError* err = nullptr);

    const LairConfig& config() const { return cfg_; }
    uint64_t slot_ticks() const { return slot_; }
    // Far point of trip `k` (the centre if no valid point was found).
    Point target(uint64_t seed, uint64_t k) const;
    // Pure function of (config, seed, tick). Valid for tick < 2^40.
    LairSample sample(uint64_t seed, uint64_t tick) const;

private:
    LairConfig cfg_;
    uint64_t leg_max_ = 0, slot_ = 0;
};

// Wire state of a lair monster at `tick` (patrol mode, next_waypoint 0): what the server broadcasts
// and what clients extrapolate from. Clients recompute patrol exactly from (seed, tick).
PackedState lair_state(const LairWander& w, uint64_t seed, uint16_t id, uint64_t tick);

}  // namespace gorgo::wander
