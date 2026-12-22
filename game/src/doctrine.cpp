// Thebes' counter doctrines: scout the Spartan's habit, answer it with Arms. See athens.h (DoctrineConfig).
#include <algorithm>
#include <cmath>

#include "gorgo/game/sim.h"

namespace gorgo::game {

int Sim::threat() const {
    const DoctrineConfig& d = config_.doctrine;
    int standards = 0;
    for (const Player& p : players_)
        if (p.faction == Faction::Sparta) standards += p.standards;
    if (standards > 0) return 2;
    if (intel_[2] >= d.raid_threshold) return 3;
    if (intel_[0] >= d.ranged_threshold) return 1;
    return 0;
}

void Sim::tick_doctrine(float dt) {
    const float fade = std::max(0.0f, 1.0f - dt / config_.doctrine.intel_window_s);
    for (float& v : intel_) v *= fade;
    for (Player& p : players_) {
        if (p.faction != Faction::Thebes) continue;
        if (p.doctrine_left > 0) {
            p.doctrine_left -= dt;
            if (p.doctrine_left <= 0) p.doctrine_left = 0, p.doctrine = 0, p.doctrine_cd = config_.doctrine.cooldown_s;
        } else if (p.doctrine_cd > 0) {
            p.doctrine_cd = std::max(0.0f, p.doctrine_cd - dt);
        }
    }
}

// Command::Type::Trade from a Theban player: building = the doctrine (1 Phalanx, 2 Sappers, 3 Hounds).
CommandResult Sim::doctrine_command(uint8_t player_index, const Command& c) {
    Player& p = players_[player_index];
    if (c.building < 1 || c.building > 3) return CommandResult::Invalid;
    if (p.doctrine_left > 0 || p.doctrine_cd > 0) return CommandResult::QueueFull;
    if (p.arms < config_.doctrine.arms_cost) return CommandResult::CannotAfford;
    p.arms -= config_.doctrine.arms_cost;
    p.doctrine = uint8_t(c.building);
    p.doctrine_left = config_.doctrine.duration_s;
    return CommandResult::Ok;
}

}  // namespace gorgo::game
