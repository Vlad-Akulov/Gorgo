// Wire format for the Argo pocket (docs/pocket.md): what the server tells
// clients about a pocket and the orders a client sends. Kept apart from
// messages.h so the pocket work does not collide with the rest of the protocol.
//
//   Down, reliable: PocketArena (once per client, the map of the pocket and its rules)
//                   PocketState (about 10 Hz, and at once when something happened)
//   Up, reliable:   PocketOrders (replaces one unit's queue; they run at the next Argo turn)
//
// Decoders never trust the bytes: anything malformed gives nullopt.
#pragma once

#include <cstdint>
#include <optional>
#include <span>
#include <vector>

#include "pocket.h"

namespace gorgo::game {

struct PocketArenaMsg {
    int32_t centre_x_cm = 0, centre_y_cm = 0, radius_cm = 0;
    uint64_t opened_tick = 0;               // in pocket ticks (20 Hz)
    uint16_t open_ticks = 0, argo_turn_ticks = 0;
    uint8_t ap_per_turn = 0, attack_ap = 0, overwatch_ap = 0, range_cells = 0, hit_pct = 0, overwatch_hit_pct = 0;
    uint8_t cover_hit_penalty_pct = 0, cover_damage_cut_pct = 0, intruder_speed_pct = 0;
    uint8_t objective_x = 0, objective_y = 0, units = 0;
    uint8_t patron = 0;                     // the Faction this voyage sails for
    std::vector<uint8_t> blocked, cover;    // 64*64 each, 1 = wall / cover (walls outside the disc are not sent)
    friend bool operator==(const PocketArenaMsg&, const PocketArenaMsg&) = default;
};

struct PocketUnitMsg {
    uint8_t cx = 0, cy = 0;
    int16_t hp = 0;
    uint8_t ap = 0;
    uint8_t flags = 0;                      // bit0 alive, bit1 overwatch armed
    friend bool operator==(const PocketUnitMsg&, const PocketUnitMsg&) = default;
};
struct PocketIntruderMsg {
    uint16_t id = 0;
    uint8_t cx = 0, cy = 0;
    uint8_t flags = 0;                      // bit0 loud
    friend bool operator==(const PocketIntruderMsg&, const PocketIntruderMsg&) = default;
};
struct PocketHitMsg {
    uint8_t unit = 0;
    uint16_t target = 0;
    int16_t damage = 0;
    uint8_t flags = 0;                      // bit0 capped, bit1 overwatch
    friend bool operator==(const PocketHitMsg&, const PocketHitMsg&) = default;
};
struct PocketStateMsg {
    uint8_t status = 0;                     // pocket::Status
    uint64_t tick = 0;                      // pocket tick; the clock is clock_at(open/turn ticks, opened_tick, tick)
    uint8_t turns_held = 0;
    std::vector<PocketUnitMsg> units;
    std::vector<PocketIntruderMsg> intruders;   // real-time players inside the disc
    std::vector<PocketHitMsg> hits;             // since the last state message
    friend bool operator==(const PocketStateMsg&, const PocketStateMsg&) = default;
};
struct PocketOrdersMsg {
    uint8_t unit = 0;
    std::vector<pocket::Order> orders;
};

inline constexpr size_t kPocketMaxIntruders = 32;
inline constexpr size_t kPocketMaxHits = 16;

std::vector<uint8_t> encode(const PocketArenaMsg& m);
std::vector<uint8_t> encode(const PocketStateMsg& m);
std::vector<uint8_t> encode(const PocketOrdersMsg& m);
std::optional<PocketArenaMsg> decode_pocket_arena(std::span<const uint8_t> m);
std::optional<PocketStateMsg> decode_pocket_state(std::span<const uint8_t> m);
std::optional<PocketOrdersMsg> decode_pocket_orders(std::span<const uint8_t> m);

}  // namespace gorgo::game
