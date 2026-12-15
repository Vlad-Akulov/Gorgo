// Deterministic roaming-monster route follower.
//
// Integer / fixed-point only. A Route is a closed polyline in centimetres
// walked at constant speed with optional pauses at waypoints. Position and
// heading are a pure function of (route, seed, tick), so the server and every
// client compute the same value and only occasional corrections need to be
// replicated. The Agent adds an aggro / leash state machine on top.
//
// Time model: all segment durations are whole ticks (ceil of length / speed),
// so the cycle length is an exact integer and wraparound is exact.
#pragma once

#include <cstdint>
#include <optional>
#include <span>
#include <string_view>
#include <vector>

#include "gorgo/net/byte_stream.h"

namespace gorgo::wander {

struct Point {
    int32_t x = 0;  // centimetres
    int32_t y = 0;
    friend bool operator==(const Point&, const Point&) = default;
};

// Limits that make every intermediate product fit in 64 bits.
inline constexpr int32_t kCoordLimit = 1 << 22;  // |x|,|y| <= ~41.9 km
inline constexpr size_t kMaxWaypoints = 4096;
inline constexpr uint32_t kMaxSpeedCmps = 100000;
inline constexpr uint32_t kMaxPauseTicks = 1u << 30;
inline constexpr uint32_t kMaxTickHz = 1000;

// Integer helpers (exposed for tests).
uint64_t isqrt(uint64_t v);                    // floor(sqrt(v))
uint64_t splitmix64(uint64_t x);               // seed scrambler
// Per-match route seed: splitmix64(base ^ match_seed). `base` is the map.json
// per-monster `seed`; `match_seed` is chosen by the server per match and shared
// with clients. Server and clients must feed this value to Route::sample.
uint64_t effective_route_seed(uint64_t base, uint64_t match_seed);
// Strict parse of a canonical decimal u64 (as stored in map.json): digits only,
// no sign, no whitespace, no leading zeros except "0" itself, value <= 2^64-1.
// Sets *ok (if non-null) and returns 0 on failure.
uint64_t parse_seed(std::string_view decimal, bool* ok = nullptr);
uint16_t atan2_turns(int64_t dy, int64_t dx);  // 65536 == full turn, 0 == +x, CCW
void heading_dir(uint16_t heading, int32_t& cx, int32_t& cy);  // unit vector, Q14

struct RouteConfig {
    std::vector<Point> points;  // closed: last connects back to first
    uint32_t speed_cmps = 0;    // patrol speed, cm per second
    uint32_t tick_hz = 20;
    uint32_t pause_ticks = 0;   // uniform pause at every waypoint...
    std::vector<uint32_t> pause_per_waypoint;  // ...or per waypoint (overrides if non-empty)
};

enum class RouteError : uint8_t {
    kOk, kTooFewPoints, kTooManyPoints, kOutOfRange, kZeroLengthSegment,
    kBadSpeed, kBadTickHz, kBadPause,
};

struct Sample {
    Point pos;
    uint16_t heading = 0;       // 65536 == 360 degrees
    bool moving = false;        // false while paused at a waypoint
    uint16_t segment = 0;       // segment travelled / just completed
    uint16_t next_waypoint = 0; // waypoint being approached (or next after the pause)
    uint64_t eta_ticks = 0;     // ticks until arrival at next_waypoint (includes pause left)
    uint64_t pause_left = 0;    // ticks until moving again (0 when moving)
};

class Route {
public:
    // Validates and precomputes the timeline. Returns nullopt on error.
    static std::optional<Route> make(const RouteConfig& cfg, RouteError* err = nullptr);

    size_t waypoint_count() const { return pts_.size(); }
    uint64_t cycle_ticks() const { return cum_.back(); }
    uint32_t speed_cmps() const { return speed_; }
    uint32_t tick_hz() const { return hz_; }
    uint64_t length_cm() const { return length_; }
    uint64_t segment_ticks(size_t i) const { return seg_ticks_[i]; }
    uint64_t segment_length_cm(size_t i) const { return seg_len_[i]; }
    std::span<const Point> points() const { return pts_; }

    // Waypoint index the monster starts on for a seed.
    uint16_t start_index(uint64_t seed) const;

    // Pure function of (route, seed, tick). Any tick value is valid.
    Sample sample(uint64_t seed, uint64_t tick) const;

    // Public schedule: ticks from `tick` until the monster next arrives at
    // waypoint `wp` (0 if it arrives on exactly this tick). Absolute arrival
    // tick = tick + result.
    uint64_t ticks_until_arrival(uint64_t seed, uint64_t tick, uint16_t wp) const;

private:
    std::vector<Point> pts_;
    std::vector<uint64_t> seg_len_;    // cm, ceil
    std::vector<uint64_t> seg_ticks_;
    std::vector<uint64_t> cum_;        // n+1 entries; segment i starts at cum_[i]
    std::vector<uint32_t> pause_;      // pause at waypoint i (after arriving)
    std::vector<uint16_t> seg_heading_;
    uint32_t speed_ = 0, hz_ = 0;
    uint64_t length_ = 0;
};

enum class Mode : uint8_t { kPatrol = 0, kChase = 1, kReturn = 2 };

struct AggroConfig {
    uint32_t aggro_radius_cm = 0;    // enter chase when target closer than this
    uint32_t leash_radius_cm = 0;    // drop chase when target farther (must be > aggro: hysteresis)
    uint32_t tether_radius_cm = 0;   // drop chase when monster is this far from its schedule point
    uint32_t reaggro_radius_cm = 0;  // while returning, re-aggro only inside this (<= aggro)
    uint32_t melee_radius_cm = 0;    // stop closing in at this distance
    uint32_t snap_radius_cm = 0;     // return finishes inside this distance of the schedule point
    uint32_t chase_speed_cmps = 0;
    uint32_t return_speed_cmps = 0;  // must exceed route patrol speed
};

bool valid(const AggroConfig& a, const Route& r);

// Wire format: exactly 24 bytes, little-endian via gorgo::net.
struct PackedState {
    uint64_t tick = 0;
    int32_t x = 0, y = 0;     // cm
    uint16_t id = 0;
    uint16_t heading = 0;
    uint16_t next_waypoint = 0;
    uint8_t mode = 0;         // Mode
    uint8_t flags = 0;        // bit0 moving
    friend bool operator==(const PackedState&, const PackedState&) = default;
};
inline constexpr size_t kPackedSize = 24;
static_assert(sizeof(PackedState) == 24, "PackedState must stay <= 24 bytes");
inline constexpr uint8_t kFlagMoving = 1;

void pack(const PackedState& s, gorgo::net::ByteWriter& w);
// Returns false (and leaves out untouched) on short buffer or invalid fields.
bool unpack(gorgo::net::ByteReader& r, PackedState& out);

// Client-side dead reckoning: patrol state is recomputed from the route (exact);
// chase/return are extrapolated along the heading at the given speed.
PackedState extrapolate(const Route& route, uint64_t seed, const AggroConfig& cfg,
                        const PackedState& s, uint64_t to_tick);

class Agent {
public:
    Agent(const Route* route, uint64_t seed, uint16_t id, const AggroConfig& cfg, uint64_t start_tick = 0);

    // Advance exactly one tick. `target` is the nearest threat, if any.
    void step(std::optional<Point> target);

    // Moves the monster (a dash, a knock-back); the schedule is unaffected, so it still returns to it from here.
    void set_position(Point p) { qx_ = int64_t(p.x) * 256, qy_ = int64_t(p.y) * 256; }
    // Gives up a chase now (no-op otherwise): the monster walks back to its schedule like a leash break.
    void force_return() { if (mode_ == Mode::kChase) mode_ = Mode::kReturn; }
    void set_heading(uint16_t h) { heading_ = h; }
    uint64_t tick() const { return tick_; }
    Mode mode() const { return mode_; }
    Point position() const { return {int32_t(qx_ >> 8), int32_t(qy_ >> 8)}; }
    PackedState pack_state() const;

private:
    void move_toward(int64_t gx_q8, int64_t gy_q8, uint32_t speed_cmps, uint32_t stop_cm);
    const Route* route_;
    uint64_t seed_;
    uint16_t id_;
    AggroConfig cfg_;
    uint64_t tick_;
    Mode mode_ = Mode::kPatrol;
    int64_t qx_ = 0, qy_ = 0;  // Q8 centimetres
    uint16_t heading_ = 0;
    bool moving_ = true;
};

}  // namespace gorgo::wander
