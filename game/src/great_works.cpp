// The nations' turns and their great works (docs/features/great-works.md). World events and the nations take turns:
// after each event one seat is offered a pact, in a fixed order round the table. A nation's first turns bring its great
// works: a heavy price for a power that lasts the match.
#include <algorithm>
#include <cmath>

#include "gorgo/game/sim.h"

namespace gorgo::game {

// The client knows tasks by number: deal_popup.gd (TASKS, LONG_TASK), god_fx.gd (WOOD_TASK) and sites.gd.
static_assert(int(PactTask::Relic) == 10 && int(PactTask::ShrineWood) == 15 && int(PactTask::Sacrifice) == 16 && int(PactTask::HidePelts) == 22,
              "a task's number moved: move it in the client too");

namespace {
// Every great work: who is offered it, the task that pays for it (and how much of it, from the config), and the boon.
// The client's words for them are in deal_popup.gd, the site markers and hand-overs below.
struct Work {
    Faction who;
    PactTask task;
    int WorldEventConfig::* goal;
    PactBoon boon;
};
constexpr Work kWorks[] = {
    {Faction::Thebes, PactTask::ShrineWood, &WorldEventConfig::shrine_wood, PactBoon::Builders},
    {Faction::Thebes, PactTask::Sacrifice, &WorldEventConfig::sacrifice_brutes, PactBoon::SureBolts},
    {Faction::Athens, PactTask::Muster, &WorldEventConfig::muster_pikes, PactBoon::Swift},
    {Faction::Merchants, PactTask::Tithe, &WorldEventConfig::tithe_guards, PactBoon::Cyclopes},
    {Faction::Sparta, PactTask::BloodPrice, &WorldEventConfig::blood_s, PactBoon::Titan},
    {Faction::Athens, PactTask::WallArms, &WorldEventConfig::walls_arms, PactBoon::Walls},
    {Faction::Merchants, PactTask::TollSilver, &WorldEventConfig::toll_silver, PactBoon::Sisyphus},
    {Faction::Sparta, PactTask::HidePelts, &WorldEventConfig::hide_pelts, PactBoon::Nemean},
    {Faction::Sparta, PactTask::Monsters, &WorldEventConfig::thunder_kills, PactBoon::Thunder},
    {Faction::Thebes, PactTask::Raise, &WorldEventConfig::teeth_people, PactBoon::Teeth},
    {Faction::Athens, PactTask::Cargo, &WorldEventConfig::bounty_cargo, PactBoon::Bounty},
    {Faction::Merchants, PactTask::Cargo, &WorldEventConfig::monopoly_cargo, PactBoon::Monopoly},
    {Faction::Sparta, PactTask::NightRaid, &WorldEventConfig::raid_stops, PactBoon::WoodenHorse},
    {Faction::Sparta, PactTask::BoarHunt, &WorldEventConfig::quarry, PactBoon::Hunter},
    {Faction::Thebes, PactTask::Necklace, &WorldEventConfig::necklace_legs, PactBoon::HarmoniaGift},
    {Faction::Thebes, PactTask::Lyre, &WorldEventConfig::lyre_drums, PactBoon::AmphionWalls},
    {Faction::Athens, PactTask::TorchRace, &WorldEventConfig::torch_legs, PactBoon::Firebrands},
    {Faction::Athens, PactTask::League, &WorldEventConfig::league_places, PactBoon::Tribute},
    {Faction::Merchants, PactTask::ChimeraHunt, &WorldEventConfig::quarry, PactBoon::Pegasus},
    {Faction::Merchants, PactTask::Isthmian, &WorldEventConfig::lap_legs, PactBoon::Crown},
};
static_assert(std::size(kWorks) <= 32, "works_offered_ holds a bit for each");
}  // namespace

// Thebes' road goes to the shrine nearest the map's bottom left, and its sacrifice to the open ground before Athens.
// The others are sent to the shrine farthest from where they start.
Vec2 Sim::work_site(PactTask task) const {
    if (task == PactTask::Sacrifice) {
        const Vec2 camp = map_->has_start("athens") ? map_->start("athens") : map_->start("thebes");
        return map_->nearest_walkable(camp + Vec2{0.0f, 20.0f});
    }
    const Vec2 from = task == PactTask::Muster || task == PactTask::WallArms ? (map_->has_start("athens") ? map_->start("athens") : map_->start("thebes"))
                      : task == PactTask::Tithe || task == PactTask::TollSilver ? shop_.pos
                                                : map_->start("sparta");
    Vec2 best{};
    float score = -1e30f;
    for (const auto& [id, s] : shrines_) {
        const float far = task == PactTask::ShrineWood ? s.pos.y - s.pos.x : distance(s.pos, from);
        if (far > score) score = far, best = s.pos;
    }
    return best;
}

bool Sim::offer_great_work(uint8_t player) {
    if (player >= players_.size() || player >= 8) return false;
    std::vector<int> open;
    for (int i = 0; i < int(std::size(kWorks)); ++i) {
        const Work& w = kWorks[i];
        if (w.who != players_[player].faction || (works_offered_[player] & (1u << i))) continue;
        if (w.task >= PactTask::ShrineWood && w.task < PactTask::NightRaid && w.task != PactTask::Sacrifice && shrines_.empty()) continue;
        if (w.task >= PactTask::NightRaid && !quest_open(player, w.task)) continue;
        if (w.task == PactTask::ShrineWood && !config_.economy.tiered) continue;
        if ((w.task == PactTask::Tithe || w.task == PactTask::TollSilver) && !shop_.exists()) continue;
        if (w.task == PactTask::WallArms && !map_->has_start("athens")) continue;
        // Brutes come from a Pit: without one the offer would be thrown away.
        if (w.task == PactTask::Sacrifice && config_.economy.scarce && std::none_of(buildings_.begin(), buildings_.end(), [&](const auto& b) {
                return b.second.kind == BuildingKind::Pit && b.second.owner == player && b.second.hp > 0 && b.second.build_left <= 0;
            })) continue;
        open.push_back(i);
    }
    if (open.empty()) return false;
    const int pick = open[std::min(open.size() - 1, size_t(world_rand() * float(open.size())))];
    works_offered_[player] |= 1u << pick;
    PactTerms t;
    t.task = kWorks[pick].task;
    t.boon = kWorks[pick].boon;
    t.goal = config_.world_events.*kWorks[pick].goal;
    t.amount = 1;  // there or not: the boon has no size
    push_offer(player, t, false);
    return true;
}

// The next seat in the order that has nothing on offer or under way: its great work, or else a pact.
void Sim::nation_turn() {
    if (turn_order_.empty()) {
        for (uint8_t i = 0; i < players_.size() && i < 8; ++i)
            for (Faction f : kPactSeats)
                if (players_[i].faction == f) turn_order_.push_back(i);
        for (size_t i = turn_order_.size(); i > 1; --i) std::swap(turn_order_[i - 1], turn_order_[std::min(i - 1, size_t(world_rand() * float(i)))]);
    }
    for (size_t tries = 0; tries < turn_order_.size(); ++tries) {
        const uint8_t seat = turn_order_[turns_taken_++ % turn_order_.size()];
        // The sacrifice is a long vow: it does not hold up the city's other turns.
        if (std::any_of(deals_.begin(), deals_.end(), [&](const Deal& d) { return d.target == seat && !(d.active && d.terms.task == PactTask::Sacrifice); })) continue;
        if (offer_great_work(seat)) return;
        if (const std::optional<PactTerms> terms = roll_pact(seat)) push_offer(seat, *terms, false);
        return;
    }
}

// Wood is carried up by whoever stands at the shrine; Brutes who reach the altar are taken.
void Sim::tick_great_works(float dt) {
    const WorldEventConfig& c = config_.world_events;
    if (pigs()) return;  // a pig hauls no wood, stands to no muster and is no sacrifice
    for (Deal& d : deals_) {
        if (!d.active || d.terms.task < PactTask::ShrineWood) continue;
        if (d.terms.task >= PactTask::NightRaid) {
            tick_quest(d);
            continue;
        }
        const Vec2 site = work_site(d.terms.task);
        const float goal = float(d.terms.goal);
        if (d.terms.task == PactTask::BloodPrice) {  // he has to stay for all of it
            bool there = false;
            for (const auto& [id, h] : heroes_) there |= h.owner == d.target && h.alive && distance(h.pos, site) <= c.work_reach;
            d.done = there ? std::min(goal, d.done + dt) : 0.0f;
            continue;
        }
        if (d.terms.task == PactTask::HidePelts || d.terms.task == PactTask::WallArms) {  // handed over one by one
            Player& p = players_[d.target];
            bool there = false;
            if (d.terms.task == PactTask::HidePelts)
                for (const auto& [id, h] : heroes_) there |= h.owner == d.target && h.alive && distance(h.pos, site) <= c.work_reach;
            else
                for (const auto& [id, u] : units_) there |= u.owner == d.target && u.hp > 0 && !is_fighter(u.kind) && distance(u.pos, site) <= c.work_reach;
            // His pelts are on him. An Athenian Arm is on a Workshop's rack, not in any purse.
            int* purse = &p.pelts;
            if (d.terms.task == PactTask::WallArms) {
                purse = nullptr;
                for (auto& [id, b] : buildings_)
                    if (b.kind == BuildingKind::Workshop && b.owner == d.target && b.hp > 0 && b.stock > 0) purse = &b.stock;
            }
            if (!there || !purse || *purse <= 0) {
                d.done = std::floor(d.done);
                continue;
            }
            const float next = d.done + dt * (d.terms.task == PactTask::HidePelts ? c.hide_pelts_per_s : c.walls_arms_per_s);
            if (std::floor(next + 0.001f) > std::floor(d.done + 0.001f)) --*purse, d.done = std::floor(next + 0.001f);
            else d.done = next;
            continue;
        }
        if (d.terms.task == PactTask::TollSilver) {
            Player& p = players_[d.target];
            for (const auto& [id, u] : units_) {
                if (u.owner != d.target || u.hp <= 0 || distance(u.pos, site) > c.work_reach) continue;
                const double give = std::min({p.bronze, double(c.toll_silver_per_s * dt), double(goal - d.done)});
                if (give <= 0) break;
                p.bronze -= give;
                d.done += float(give);
                if (goal - d.done < 0.01f) d.done = goal;
            }
            continue;
        }
        if (d.terms.task == PactTask::Muster) {  // all at once
            int n = 0;
            for (const auto& [id, u] : units_) n += u.owner == d.target && u.hp > 0 && is_spearman(u.kind) && distance(u.pos, site) <= c.work_reach;
            d.done = std::min(goal, float(n));
            continue;
        }
        for (auto& [id, u] : units_) {
            if (u.owner != d.target || u.hp <= 0 || distance(u.pos, site) > c.work_reach || d.done >= goal) continue;
            if (d.terms.task == PactTask::Sacrifice || d.terms.task == PactTask::Tithe) {
                if (d.terms.task == PactTask::Sacrifice ? u.kind != UnitKind::Brute : !is_hired(u.kind) || u.giant) continue;
                u.hp = 0;  // given, not lost: nothing comes back for it
                d.done += 1.0f;
            } else if (!is_fighter(u.kind)) {
                Player& p = players_[d.target];
                const double give = std::min({p.wood, double(c.shrine_wood_per_s * dt), double(goal - d.done)});
                if (give <= 0) continue;
                p.wood -= give;
                d.done += float(give);
                if (goal - d.done < 0.01f) d.done = goal;
            }
        }
    }
}

// What a finished work leaves standing. (The Builders' Road is a trade post as well as a boon.)
void Sim::finish_great_work(const Deal& d) {
    if (d.terms.task == PactTask::WallArms) plan_walls();
    if (d.terms.task == PactTask::BloodPrice)
        for (auto& [id, h] : heroes_)
            if (h.owner == d.target) h.hp = std::min(h.hp, hero_max_hp(d.target));
    if (d.terms.task == PactTask::Tithe) {
        for (int i = 0; i < 2; ++i) {
            const uint32_t id = spawn_unit(d.target, UnitKind::Guard, shop_.pos + Vec2{-4.0f, float(i) * 3.0f});
            Unit* u = find_unit(id);
            u->giant = true;
            u->hp *= config_.world_events.cyclops_hp_times;
            emit({Event::Type::UnitSown, id, d.target, u->pos, {}, int(UnitKind::Guard)});
        }
    }
    if (d.terms.task != PactTask::ShrineWood) return;
    TradePost post;
    post.id = new_id();
    post.pos = map_->nearest_walkable(work_site(d.terms.task) + Vec2{10.0f, 0.0f});
    post.stock = config_.trade.post_stock_cap / 2;
    posts_.push_back(post);
}

// Hermes' Monopoly: what a city is paid for a sale, Corinth is paid a share of as well (new silver, not the city's).
void Sim::monopoly_cut(uint8_t seller, int paid) {
    if (players_[seller].faction == Faction::Athens && decreed()) return;  // the Megarian Decree: nothing of Athens' is Corinth's
    for (const Player& p : players_) {
        if (p.faction != Faction::Merchants || p.index == seller || !blessed(p.index, PactBoon::Monopoly)) continue;
        const double cut = double(paid) * config_.world_events.monopoly_pct / 100.0;
        players_[p.index].bronze += cut;
        merchant_.earned += cut;
        corinth_carry(cut, {"Hermes' Monopoly share of a sale", faction_of(seller)});
    }
}

// Dragon's Teeth: where a foe's soldier falls, one of the city's comes up (no further past its cap than the config says).
void Sim::sow_teeth(uint8_t player, Vec2 at) {
    if (population(player) >= population_cap(player) + size_t(config_.world_events.teeth_room)) return;
    const uint32_t id = spawn_unit(player, UnitKind::Runner, map_->nearest_walkable(at));
    find_unit(id)->sown = true;
    emit({Event::Type::UnitSown, id, player, find_unit(id)->pos, {}, int(UnitKind::Runner)});
}

// The Builders' Road: a Theban who falls gives back what they cost.
void Sim::refund(const Unit& u) {
    if (u.sown || u.owner >= players_.size() || !blessed(u.owner, PactBoon::Builders)) return;  // the sown cost nothing
    const UnitPrice price = price_of(u.kind, false);
    Player& p = players_[u.owner];
    p.bronze += double(price.silver);
    p.wood += double(price.wood);
    p.adamant = std::min(15, p.adamant + price.adamant);
}

float Sim::reach_of(const Unit& u) const {
    return stats_of(u.kind).reach * (u.kind == UnitKind::Ballista && blessed(u.owner, PactBoon::SureBolts) ? 2.0f : 1.0f);
}

}  // namespace gorgo::game
