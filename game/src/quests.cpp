// The nations' quests (docs/features/quests.md). They are offered with the great works (great_works.cpp) and pay the same
// way, but each is done in its own fashion: a road walked by one carrier, several places held at one moment, or one great
// animal to bring down.
#include <algorithm>
#include <cmath>

#include "gorgo/game/sim.h"
#include "sim_tuning.h"

namespace gorgo::game {

namespace {
bool is_quarry(PactTask t) { return t == PactTask::BoarHunt || t == PactTask::ChimeraHunt; }
bool is_carried(PactTask t) { return t == PactTask::Necklace || t == PactTask::TorchRace || t == PactTask::Isthmian; }
}  // namespace

bool Sim::quest_open(uint8_t player, PactTask task) const {
    const bool thebes = map_->has_start("thebes");
    switch (task) {
        case PactTask::NightRaid: return thebes && map_->has_start("sparta");
        case PactTask::BoarHunt: return !shrines_.empty();
        case PactTask::Necklace: return thebes && !shrines_.empty();
        case PactTask::Lyre:  // Drummers come from a Pit: without one the offer would be thrown away
            return thebes && !shrines_.empty() && (!config_.economy.scarce || std::any_of(buildings_.begin(), buildings_.end(), [&](const auto& b) {
                       return b.second.kind == BuildingKind::Pit && b.second.owner == player && b.second.hp > 0 && b.second.build_left <= 0;
                   }));
        case PactTask::TorchRace: return map_->has_start("athens") && shrines_.size() >= 2;
        case PactTask::League: return shop_.exists() && thebes && map_->has_start("sparta");
        case PactTask::ChimeraHunt: return shop_.exists() && !shrines_.empty();
        case PactTask::Isthmian: return shop_.exists() && shrines_.size() >= 2;
        default: return false;
    }
}

// Where each quest goes, in order. "Far" is the shrine farthest from where the road starts, "across" the one farthest
// from that.
Vec2 Sim::quest_stop(PactTask task, int leg) const {
    const auto farthest = [&](Vec2 from) {
        Vec2 best = from;
        float score = -1.0f;
        for (const auto& [id, s] : shrines_)
            if (distance(s.pos, from) > score) score = distance(s.pos, from), best = s.pos;
        return best;
    };
    const auto start = [&](const char* side) { return map_->has_start(side) ? map_->start(side) : shop_.pos; };
    Vec2 at{};
    switch (task) {
        case PactTask::NightRaid: at = leg <= 0 ? start("thebes") : leg == 1 ? start(map_->has_start("athens") ? "athens" : "thebes") : start("sparta"); break;
        case PactTask::BoarHunt: at = farthest(start("sparta")); break;
        case PactTask::Necklace: at = leg <= 0 ? farthest(start("thebes")) : start("thebes"); break;
        case PactTask::Lyre: at = farthest(start("thebes")); break;
        case PactTask::TorchRace: at = leg == 1 ? farthest(start("athens")) : leg == 2 ? farthest(farthest(start("athens"))) : start("athens"); break;
        case PactTask::League: at = leg <= 0 ? shop_.pos : leg == 1 ? start("thebes") : start("sparta"); break;
        case PactTask::ChimeraHunt: at = farthest(shop_.pos); break;
        case PactTask::Isthmian: at = leg <= 0 ? farthest(shop_.pos) : leg == 1 ? farthest(farthest(shop_.pos)) : shop_.pos; break;
        default: break;
    }
    return map_->nearest_walkable(at);
}

Vec2 Sim::deal_site(const Deal& d) const {
    const PactTask task = d.terms.task;
    if (task < PactTask::NightRaid) return work_site(task);
    if (is_quarry(task)) {
        const auto b = beasts_.find(d.bearer);
        return b != beasts_.end() ? b->second.pos : quest_stop(task, 0);
    }
    if (task == PactTask::TorchRace && !d.bearer && d.done >= 1) return d.drop;
    if (task == PactTask::League) {  // the first place nobody of theirs stands at
        for (int i = 0; i < d.terms.goal; ++i) {
            const Vec2 at = quest_stop(task, i);
            if (std::none_of(units_.begin(), units_.end(), [&](const auto& u) {
                    return u.second.owner == d.target && u.second.hp > 0 && distance(u.second.pos, at) <= config_.world_events.work_reach;
                }))
                return at;
        }
        return quest_stop(task, 0);
    }
    return quest_stop(task, std::min(int(d.done), d.terms.goal - 1));
}

std::optional<Vec2> Sim::carried(const Deal& d) const {
    if (!is_carried(d.terms.task) || !d.bearer) return std::nullopt;
    const auto u = units_.find(d.bearer);
    if (u == units_.end() || u->second.hp <= 0) return std::nullopt;
    return u->second.pos;
}

void Sim::begin_quest(Deal& d) {
    if (!is_quarry(d.terms.task)) return;
    const WorldEventConfig& c = config_.world_events;
    Beast b;
    b.id = new_id();
    b.home = b.pos = quest_stop(d.terms.task, 0);
    b.kind = d.terms.task == PactTask::ChimeraHunt ? kChimera : uint8_t(0);
    b.might = d.terms.task == PactTask::ChimeraHunt ? c.chimera_might : c.boar_might;
    b.size = c.quarry_size;
    b.hp = int(float(beast_max_hp(b.kind)) * b.might);
    b.summoned = b.quarry = true;
    d.bearer = b.id;
    beasts_[b.id] = b;
}

// A hunt that ran out of time, or was passed over, takes its animal with it.
void Sim::end_quest(const Deal& d) {
    if (!is_quarry(d.terms.task) || !d.bearer) return;
    const auto b = beasts_.find(d.bearer);
    if (b != beasts_.end() && b->second.quarry && b->second.hp > 0) beasts_.erase(b);
}

// The last blow decides it: another side that gets there first ends the hunt.
void Sim::quarry_down(uint32_t beast, uint8_t attacker) {
    for (Deal& d : deals_) {
        if (!d.active || !is_quarry(d.terms.task) || d.bearer != beast) continue;
        if (attacker == d.target) d.done = float(d.terms.goal);
        else d.left = 0;
    }
}

void Sim::tick_quest(Deal& d) {
    const PactTask task = d.terms.task;
    const float reach = config_.world_events.work_reach;
    const int goal = d.terms.goal;
    if (is_quarry(task)) {
        const auto b = beasts_.find(d.bearer);
        if (d.done < float(goal) && (b == beasts_.end() || b->second.hp <= 0)) d.left = 0;  // gone without a blow to its name
        return;
    }
    if (task == PactTask::Lyre) {  // all at once
        const Vec2 at = quest_stop(task, 0);
        int n = 0;
        for (const auto& [id, u] : units_) n += u.owner == d.target && u.hp > 0 && u.kind == UnitKind::Drummer && distance(u.pos, at) <= reach;
        d.done = float(std::min(goal, n));
        return;
    }
    if (task == PactTask::League) {
        int held = 0;
        for (int i = 0; i < goal; ++i) {
            const Vec2 at = quest_stop(task, i);
            held += std::any_of(units_.begin(), units_.end(), [&](const auto& u) { return u.second.owner == d.target && u.second.hp > 0 && distance(u.second.pos, at) <= reach; });
        }
        d.done = float(held);
        return;
    }
    if (task == PactTask::NightRaid) {
        for (const auto& [id, h] : heroes_) {
            if (h.owner != d.target) continue;
            if (!h.alive) d.done = 0;  // one life, or back to the start
            else if (d.done < float(goal) && distance(h.pos, quest_stop(task, int(d.done))) <= reach) d.done += 1;
        }
        return;
    }
    if (d.bearer) {
        const Unit* u = find_unit(d.bearer);
        if (u && u->hp > 0 && u->owner == d.target) {
            d.drop = u->pos;
            if (d.done < float(goal) && distance(u->pos, quest_stop(task, int(d.done))) <= reach) d.done += 1;
            return;
        }
        d.bearer = 0;  // fallen: the torch lies where it dropped, everything else goes back to the start
        if (task != PactTask::TorchRace) d.done = 0;
    }
    const bool started = d.done >= 1;
    const Vec2 at = started ? d.drop : quest_stop(task, 0);
    for (const auto& [id, u] : units_) {
        if (u.owner != d.target || u.hp <= 0 || distance(u.pos, at) > reach || (task == PactTask::Isthmian && u.kind != UnitKind::Trader)) continue;
        d.bearer = id;
        d.drop = u.pos;
        if (!started) d.done = 1;
        return;
    }
}

void Sim::tick_quest_boons(float dt) {
    const WorldEventConfig& c = config_.world_events;
    for (Blessing& b : blessings_) {
        const bool harmonia = b.terms.boon == PactBoon::HarmoniaGift;
        if (!harmonia && b.terms.boon != PactBoon::Tribute) continue;
        const float every = harmonia ? c.harmonia_s : c.tribute_s;
        if ((b.acc += dt) < every) continue;
        b.acc -= every;
        Player& p = players_[b.target];
        if (harmonia) p.adamant = std::min(15, p.adamant + 1);
        else p.bronze += double(c.tribute_silver);
    }
}

// Artemis' Favour: whatever the Spartan kills heals him.
void Sim::hunter_heal(uint8_t player) {
    if (player >= players_.size() || players_[player].faction != Faction::Sparta || !blessed(player, PactBoon::Hunter)) return;
    if (Hero* h = hero_of(player); h && h->alive) h->hp = std::min(hero_max_hp(player), h->hp + config_.world_events.hunter_heal);
}

}  // namespace gorgo::game
