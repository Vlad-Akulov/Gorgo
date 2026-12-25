// Who is friend and who is enemy. See docs/features/relations.md.
#include <algorithm>

#include "gorgo/game/sim.h"
#include "sim_tuning.h"

namespace gorgo::game {

namespace {
constexpr float kWarnEveryS = 8.0f;  // a friend's blows are reported no more often than this
}

Stance Sim::stance(uint8_t from, Faction to) const {
    if (from >= players_.size() || size_t(to) >= kStanceSlots) return Stance::Neutral;
    if (players_[from].faction == to) return Stance::Friendly;
    return players_[from].toward[size_t(to)];
}

bool Sim::hostile(uint8_t from, uint8_t to) const {
    return from < players_.size() && to < players_.size() && players_[from].faction != players_[to].faction && stance(from, players_[to].faction) == Stance::Enemy;
}

bool Sim::friendly(uint8_t from, uint8_t to) const {
    return from < players_.size() && to < players_.size() && players_[from].faction != players_[to].faction && stance(from, players_[to].faction) == Stance::Friendly;
}

bool Sim::trade_open(Faction a, Faction b) const {
    for (const Player& p : players_)
        if ((p.faction == a && stance(p.index, b) == Stance::Enemy) || (p.faction == b && stance(p.index, a) == Stance::Enemy)) return false;
    return true;
}

CommandResult Sim::set_stance(uint8_t player_index, Faction to, Stance want) {
    if (player_index >= players_.size() || uint8_t(want) > uint8_t(Stance::Enemy)) return CommandResult::Invalid;
    Player& p = players_[player_index];
    if (to == p.faction || std::none_of(players_.begin(), players_.end(), [&](const Player& q) { return q.faction == to; })) return CommandResult::Invalid;
    if (p.toward[size_t(to)] == want) return CommandResult::Ok;
    p.toward[size_t(to)] = want;
    emit({Event::Type::Stance, uint32_t(p.faction), uint32_t(to), {}, {}, int(want)});
    return CommandResult::Ok;
}

// Something of the victim's was hit. Neutral becomes enemy by itself; a friend is only warned about. The Gods have no
// army to fight back against, so their blows change nothing: each seat decides that for itself.
void Sim::provoke(uint8_t victim, uint8_t attacker) {
    if (victim >= players_.size() || attacker >= players_.size()) return;
    Player& p = players_[victim];
    const Faction who = players_[attacker].faction;
    if (who == p.faction || who == Faction::Gods) return;
    break_oath(victim, attacker);
    if (p.faction == Faction::Merchants && who == Faction::Sparta) p.struck = 30.0f;
    Stance& s = p.toward[size_t(who)];
    if (s == Stance::Neutral) {
        s = Stance::Enemy;
        emit({Event::Type::Stance, uint32_t(p.faction), uint32_t(who), {}, {}, int(Stance::Enemy) | kStanceByBlow});
    } else if (s == Stance::Friendly && p.wronged < kConductBrokenS - kWarnEveryS) {
        p.wronged = kConductBrokenS;
        emit({Event::Type::Stance, uint32_t(p.faction), uint32_t(who), {}, {}, int(Stance::Friendly) | kStanceByBlow});
    }
}

// The Gods' strikes pass over those they hold friendly.
bool Sim::gods_spare(uint8_t owner) const {
    for (const Player& p : players_)
        if (p.faction == Faction::Gods) return friendly(p.index, owner);
    return false;
}

bool Sim::gods_spare_side(Faction f) const {
    for (const Player& p : players_)
        if (p.faction == f) return gods_spare(p.index);
    return false;
}

}  // namespace gorgo::game
