// Thebes' counter doctrines: scout the Spartan's habit, answer it with Arms. See athens.h (DoctrineConfig).
#include <algorithm>
#include <cmath>

#include "gorgo/game/sim.h"

namespace gorgo::game {

int Sim::threat() const {
    const DoctrineConfig& d = config_.doctrine;
    if (harvest_left_ > 0) return 4;  // the Gods have cursed the harvest
    if (has_merchants() && (merchant_.price_pct[2] > 100 || merchant_.price_pct[4] > 100 || merchant_.price_pct[5] > 100 || (merchant_.withheld & 0x30))) return 5;  // the Merchants are squeezing Thebes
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
            if (p.doctrine == 4) p.doctrine_tally += std::max(0.0f, harvest_left_), harvest_left_ = 0;  // Hecatomb: the gods are bought off
            p.doctrine_left -= dt;
            if (p.doctrine_left <= 0) end_doctrine(p, false);
        } else if (p.doctrine_cd > 0) {
            p.doctrine_cd = std::max(0.0f, p.doctrine_cd - dt);
        }
    }
}

void Sim::end_doctrine(Player& p, bool broken) {
    emit({Event::Type::Doctrine, p.doctrine, p.index, {}, {}, broken ? 2 : 0});
    emit({Event::Type::DoctrineResult, p.doctrine, p.index, {}, {}, int(std::lround(p.doctrine_tally))});
    p.doctrine_left = 0, p.doctrine = 0, p.doctrine_cd = config_.doctrine.cooldown_s;
}

// Command::Type::Trade from a Theban player: building = the doctrine (1 Phalanx, 2 Sappers, 3 Hounds, 4 Hecatomb, 5 Smugglers).
CommandResult Sim::doctrine_command(uint8_t player_index, const Command& c) {
    Player& p = players_[player_index];
    if (c.building == kPactAct) return pact_command(player_index);
    if (c.building == kHireGuardAct) return hire_guard(player_index, c.target.x == 1.0f);
    if (c.building == kPoachAct) return poach_guard(player_index, uint32_t(std::max(0.0f, c.target.x)));
    if (c.building == kOfferingAct) return offering(player_index);
    if (c.building == kRationsAct || c.building == kRationsAct + 1) {  // what becomes of Athenian Grain
        p.wants_rations = c.building == kRationsAct + 1;
        return CommandResult::Ok;
    }
    if (c.building < 1 || c.building > 5) return CommandResult::Invalid;
    if (!may_order_city(player_index)) return CommandResult::Locked;  // doctrines are taken at the Library
    if (p.doctrine_left > 0 || p.doctrine_cd > 0) return CommandResult::QueueFull;
    if (p.arms < config_.doctrine.arms_cost) return CommandResult::CannotAfford;
    p.arms -= config_.doctrine.arms_cost;
    p.doctrine = uint8_t(c.building);
    p.doctrine_left = config_.doctrine.duration_s;
    p.doctrine_tally = 0;
    if (p.doctrine == 4) p.doctrine_tally = std::max(0.0f, harvest_left_), harvest_left_ = 0;
    emit({Event::Type::Doctrine, p.doctrine, p.index, {}, {}, 1});
    return CommandResult::Ok;
}

bool Sim::smuggling() const {
    for (const Player& p : players_)
        if (p.faction == Faction::Thebes && p.doctrine_left > 0 && p.doctrine == 5) return true;
    return false;
}

}  // namespace gorgo::game
