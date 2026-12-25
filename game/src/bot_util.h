// Small things the bot's files share.
#pragma once

#include <cstdint>

#include "gorgo/game/bots.h"

namespace gorgo::game {

inline constexpr float kTwoPi = 6.2831853f;

// A number in [0, 1) from the bot's own seeded stream (advances `s`).
inline float unit(uint64_t& s) {
    uint64_t z = (s += 0x9E3779B97F4A7C15ull);
    z = (z ^ (z >> 30)) * 0xBF58476D1CE4E5B9ull;
    z = (z ^ (z >> 27)) * 0x94D049BB133111EBull;
    return float(double((z ^ (z >> 31)) >> 11) * (1.0 / 9007199254740992.0));
}

// Thebes' finished forge, for the sacred fire. null: they have none.
inline const Building* theban_forge(const Sim& sim) {
    for (const auto& [id, b] : sim.buildings())
        if (b.kind == BuildingKind::Forge && b.hp > 0 && b.build_left <= 0 && b.owner < sim.player_count() && sim.player(b.owner)->faction == Faction::Thebes) return &b;
    return nullptr;
}

}  // namespace gorgo::game
