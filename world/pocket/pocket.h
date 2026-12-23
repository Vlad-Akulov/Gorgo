// The Argo's turn-based "pocket": a 64 m disc around a mission site where the
// Argo player plays turns on a 2 m grid while real-time players can walk in.
// See docs/pocket.md for the rules, what is guessed, and why they are fair.
//
// Deterministic and integer only: state is a pure function of (config, seed,
// blocked mask, opened_tick, the orders submitted and the intruder positions
// given at each tick). Nothing here ever pauses or moves a real-time player;
// it only reports a speed factor, damage events and who is inside.
#pragma once

#include <cstdint>
#include <optional>
#include <span>
#include <vector>

#include "gorgo/net/byte_stream.h"

namespace gorgo::pocket {

inline constexpr int kGrid = 64;          // cells per side
inline constexpr int kCellCm = 200;       // 2 m cells
inline constexpr int kMaxUnits = 4;
inline constexpr int kMaxOrders = 8;

struct Config {
    int32_t centre_x_cm = 0, centre_y_cm = 0;  // world position of the site
    int32_t radius_cm = 6400;                   // 64 m disc
    // Round = open window (the Argo plans, the world runs at full speed) then the Argo turn.
    uint32_t open_ticks = 140;                  // 7 s at 20 Hz
    uint32_t argo_turn_ticks = 100;             // 5 s
    uint32_t lifetime_ticks = 20 * 60 * 3;      // 3 minutes, as in the original design
    // Action points per unit per round, and what things cost.
    uint8_t ap_per_turn = 8;
    uint8_t attack_ap = 2;
    uint32_t move_ticks_per_cell = 5;           // 2 m per 5 ticks = 8 m/s (guess)
    uint32_t attack_ticks = 10;
    int range_cells = 12;
    // Fairness knobs (all guesses, see docs/pocket.md).
    uint32_t hit_pct = 70;
    int32_t damage = 40;
    int32_t max_damage_per_target_per_round = 120;
    uint32_t intruder_speed_pct_during_turn = 50;
    int16_t unit_hp = 400;
    // Cover (low walls, rubble): applies to both sides equally.
    uint32_t cover_hit_penalty_pct = 25;   // off the hit chance of anything shooting at a unit in cover
    uint32_t cover_damage_cut_pct = 60;    // off damage_unit() amounts for an Argo unit in cover
    // Overwatch: spend AP to watch; the first mover that comes into sight gets one reaction shot.
    uint8_t overwatch_ap = 2;
    uint32_t overwatch_arm_ticks = 5;
    uint32_t overwatch_delay_ticks = 6;    // 0.3 s between trigger and shot: a chance to duck out
    uint32_t overwatch_hit_pct = 50;
};

enum class Phase : uint8_t { kOpen = 0, kArgoTurn = 1 };

struct Clock {
    uint64_t round = 0;
    Phase phase = Phase::kOpen;
    uint32_t ticks_in_phase = 0;
    uint32_t ticks_left = 0;
};
// Pure function of the tick, so every client can show the same clock from the
// replicated `opened_tick` alone.
Clock clock_at(const Config& cfg, uint64_t opened_tick, uint64_t tick);

struct Intruder {
    uint16_t id = 0;
    int32_t x_cm = 0, y_cm = 0;  // world position
};

enum class OrderKind : uint8_t { kMove = 0, kAttack = 1, kOverwatch = 2 };
struct Order {
    OrderKind kind = OrderKind::kMove;
    uint8_t cx = 0, cy = 0;   // kMove: destination cell
    uint16_t target = 0;      // kAttack: intruder id
};

enum class Submit : uint8_t { kOk, kNoSuchUnit, kUnitDead, kTooMany, kBadCell, kClosed };
enum class Status : uint8_t { kOpen = 0, kWon = 1, kWiped = 2, kExpired = 3 };

struct Hit {
    uint16_t unit = 0;
    uint16_t target = 0;
    int32_t damage = 0;      // after the per-round cap; may be 0 when capped
    bool capped = false;
    bool overwatch = false;
};

struct StepEvents {
    std::vector<Hit> hits;
    std::vector<uint16_t> entered, left;   // intruder ids crossing the disc edge
    bool phase_changed = false;
};

struct Unit {
    uint8_t cx = 0, cy = 0;
    int16_t hp = 0;
    uint8_t ap = 0;
    bool alive() const { return hp > 0; }
};

class Pocket {
public:
    // `blocked` is kGrid*kGrid bytes (nonzero = wall / deep water), row-major
    // from the NW corner of the 128 m square around the centre. Cells outside the
    // disc are always blocked. `start` gives each unit's cell (1..kMaxUnits).
    static std::optional<Pocket> open(const Config& cfg, uint64_t seed, uint64_t opened_tick,
                                      std::vector<uint8_t> blocked,
                                      std::span<const std::pair<uint8_t, uint8_t>> start,
                                      std::vector<uint8_t> cover = {});

    // Queue orders for a unit (replaces its queue). Allowed any time while open;
    // they start running when the next Argo turn begins.
    Submit submit(unsigned unit, std::span<const Order> orders);

    // Advance one tick with every intruder currently anywhere in the world.
    StepEvents step(std::span<const Intruder> intruders);

    // The server reports damage the real-time side did to an Argo unit (cover cuts it).
    void damage_unit(unsigned unit, int32_t amount);
    // Extra action points every Argo unit gets at the start of its next turn (the game's provisions).
    void set_bonus_ap(uint8_t ap) { bonus_ap_ = ap; }
    uint8_t bonus_ap() const { return bonus_ap_; }
    // Mission objective reached.
    void complete();

    // Percent of normal speed real-time players inside the disc should move at
    // right now (100 in the open window, slower during the Argo turn).
    uint32_t intruder_speed_pct() const;

    uint64_t tick() const { return tick_; }
    Clock clock() const { return clock_at(cfg_, opened_, tick_); }
    Status status() const { return status_; }
    std::span<const Unit> units() const { return units_; }
    bool inside(int32_t x_cm, int32_t y_cm) const;
    bool walkable(int cx, int cy) const;
    bool covered(int cx, int cy) const;      // low cover: no effect on movement or sight
    bool line_of_sight(int ax, int ay, int bx, int by) const;  // walls block it
    bool unit_armed(unsigned unit) const { return unit < exec_.size() && exec_[unit].armed; }
    std::optional<std::pair<int, int>> cell_of(int32_t x_cm, int32_t y_cm) const;
    uint64_t state_hash() const;
    const Config& config() const { return cfg_; }
    uint64_t opened_tick() const { return opened_; }

private:
    Pocket() = default;
    void run_turn_tick(std::span<const Intruder> intruders, StepEvents& ev);
    bool at_cap(uint16_t intruder) const;   // already took this round's damage cap
    void resolve_shot(size_t unit, const Intruder& t, uint32_t hit_pct, bool overwatch, StepEvents& ev);
    void run_overwatch(std::span<const Intruder> intruders, StepEvents& ev);
    std::vector<uint16_t> find_path(int sx, int sy, int dx, int dy, int self) const;  // cell indices, excludes start

    Config cfg_;
    uint64_t seed_ = 0, opened_ = 0, tick_ = 0;
    Status status_ = Status::kOpen;
    uint8_t bonus_ap_ = 0;
    std::vector<uint8_t> blocked_, cover_;
    std::vector<Unit> units_;
    struct Exec {
        std::vector<Order> pending;  // submitted, starts at the next Argo turn
        std::vector<Order> queue;    // running this turn
        size_t head = 0;
        std::vector<uint16_t> path;  // remaining cell indices
        uint32_t timer = 0;          // ticks until the current action finishes a step
        bool attacking = false;
        bool arming = false;
        uint16_t attack_target = 0;
        bool armed = false;          // overwatch ready
        uint32_t ow_timer = 0;       // ticks until a triggered reaction shot lands
        uint16_t ow_target = 0;
    };
    std::vector<Exec> exec_;
    std::vector<uint16_t> inside_ids_;                     // sorted
    std::vector<std::pair<uint16_t, uint16_t>> last_cell_; // intruder id -> grid cell last tick, sorted
    std::vector<std::pair<uint16_t, int32_t>> dealt_;      // (target, damage this round), sorted by target
    uint64_t dealt_round_ = 0;
};

// Public block: what every client needs to draw the pocket and its clock.
// Fixed 24 bytes. The clock is derived from opened_tick, so it is not resent.
struct PublicState {
    int32_t centre_x_cm = 0, centre_y_cm = 0;
    int32_t radius_cm = 0;
    uint64_t opened_tick = 0;
    Status status = Status::kOpen;
    uint8_t units_alive_mask = 0;   // bit i = unit i alive
    uint16_t reserved = 0;
    friend bool operator==(const PublicState&, const PublicState&) = default;
};
inline constexpr size_t kPublicBytes = 24;
PublicState public_state(const Pocket& p);
void pack(const PublicState& s, gorgo::net::ByteWriter& w);
bool unpack(gorgo::net::ByteReader& r, PublicState& out);

}  // namespace gorgo::pocket
