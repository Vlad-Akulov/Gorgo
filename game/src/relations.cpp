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

bool Sim::timber_refused(Faction buyer) const {
    const int bit = buyer == Faction::Athens ? 1 : buyer == Faction::Merchants ? 2 : 0;
    for (const Player& p : players_)
        if (p.faction == Faction::Thebes) return (p.timber_refused & bit) != 0;
    return false;
}

CommandResult Sim::set_stance(uint8_t player_index, Faction to, Stance want) {
    if (player_index >= players_.size() || uint8_t(want) > uint8_t(Stance::Enemy)) return CommandResult::Invalid;
    Player& p = players_[player_index];
    if (to == p.faction || std::none_of(players_.begin(), players_.end(), [&](const Player& q) { return q.faction == to; })) return CommandResult::Invalid;
    p.by_blow &= uint16_t(~(1u << size_t(to)));  // chosen now, whatever it was before
    if (p.toward[size_t(to)] == want) return CommandResult::Ok;
    const bool peace = p.toward[size_t(to)] == Stance::Enemy;
    p.toward[size_t(to)] = want;
    emit({Event::Type::Stance, uint32_t(p.faction), uint32_t(to), {}, {}, int(want)});
    // Peace ends what the war started: whoever became an enemy only by being hit goes back to neutral with it.
    for (Player& q : players_) {
        if (!peace || q.faction != to || !(q.by_blow & (1u << size_t(p.faction)))) continue;
        q.by_blow &= uint16_t(~(1u << size_t(p.faction)));
        if (q.toward[size_t(p.faction)] != Stance::Enemy) continue;
        q.toward[size_t(p.faction)] = Stance::Neutral;
        emit({Event::Type::Stance, uint32_t(q.faction), uint32_t(p.faction), {}, {}, int(Stance::Neutral)});
    }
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
        p.by_blow |= uint16_t(1u << size_t(who));
        emit({Event::Type::Stance, uint32_t(p.faction), uint32_t(who), {}, {}, int(Stance::Enemy) | kStanceByBlow});
    } else if (s == Stance::Friendly && p.wronged < kConductBrokenS - kWarnEveryS) {
        p.wronged = kConductBrokenS;
        emit({Event::Type::Stance, uint32_t(p.faction), uint32_t(who), {}, {}, int(Stance::Friendly) | kStanceByBlow});
    }
}

// The Gods' strikes pass over those they hold friendly, and those who are far behind.
bool Sim::gods_spare(uint8_t owner) const {
    return gods_friend(owner) || (has_gods() && owner < players_.size() && far_behind(players_[owner].faction));
}

bool Sim::far_behind(Faction f) const {
    int lead = 0, last = 0;
    bool any = false;
    for (const Player& p : players_) {
        if (p.faction != Faction::Sparta && p.faction != Faction::Thebes && p.faction != Faction::Athens && p.faction != Faction::Merchants) continue;
        const int k = kleos(p.faction);
        lead = any ? std::max(lead, k) : k;
        last = any ? std::min(last, k) : k;
        any = true;
    }
    const int k = kleos(f);
    return any && lead - k >= config_.gods.pity_gap && (k <= last || k * 100 < lead * config_.gods.pity_pct);
}

bool Sim::spared_town_within(Vec2 at, float reach) const {
    for (const auto& [id, b] : buildings_)
        if (b.hp > 0 && b.kind != BuildingKind::Standard && b.owner < players_.size() && far_behind(players_[b.owner].faction) && distance(b.pos, at) <= reach) return true;
    return false;
}

bool Sim::gods_friend(uint8_t owner) const {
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
