// Pacts (docs/features/god-pacts.md): a task, and a boon that lasts the match once it is done.
#include <algorithm>

#include "gorgo/game/sim.h"

namespace gorgo::game {

namespace {
bool plays(Faction f) { return f == Faction::Sparta || f == Faction::Thebes || f == Faction::Athens || f == Faction::Merchants; }
}  // namespace

int Sim::deal_progress(const Deal& d) const { return int(d.done); }

bool Sim::blessed(uint8_t player, PactBoon boon) const {
    for (const Blessing& b : blessings_)
        if (b.target == player && deal_info(uint32_t(b.id))->boon == boon) return true;
    return false;
}

// Not one the seat holds or is already being asked about; the Descent needs a Labyrinth to drop into.
bool Sim::can_offer(uint8_t player, const DealInfo& info) const {
    if (info.target != players_[player].faction || blessed(player, info.boon)) return false;
    if (info.id == DealId::MinosDescent && portals_.empty()) return false;
    for (const Deal& d : deals_)
        if (d.target == player && d.id == info.id && d.active) return false;
    return true;
}

void Sim::push_offer(uint8_t player, DealId id, bool from_gods) {
    Deal d;
    d.row = new_id();
    d.id = id;
    d.target = player;
    d.from_gods = from_gods;
    d.left = config_.gods.deal_offer_s;
    deals_.push_back(d);
}

// A seat has at most one offer to answer, one of the Gods' pacts and one of the oracle's.
CommandResult Sim::deal_offer(Player& gods, uint32_t id) {
    const DealInfo* info = deal_info(id);
    if (!info) return CommandResult::Invalid;
    int target = -1;
    for (uint8_t i = 0; i < players_.size(); ++i)
        if (players_[i].faction == info->target) { target = i; break; }
    if (target < 0 || !can_offer(uint8_t(target), *info)) return CommandResult::Invalid;
    for (const Deal& d : deals_)
        if (d.target == target && d.from_gods) return CommandResult::Invalid;
    if (deal_cd_ > 0) return CommandResult::OnCooldown;
    if (gods.devotion < config_.gods.deal_cost) return CommandResult::CannotAfford;
    gods.devotion -= config_.gods.deal_cost;
    deal_cd_ = config_.gods.deal_cooldown_s;
    // The Gods speak over the oracle: its unanswered offer gives way.
    deals_.erase(std::remove_if(deals_.begin(), deals_.end(), [&](const Deal& d) { return d.target == target && !d.active; }), deals_.end());
    push_offer(uint8_t(target), info->id, true);
    return CommandResult::Ok;
}

CommandResult Sim::deal_reply(uint8_t player, bool accept) {
    for (size_t i = 0; i < deals_.size(); ++i) {
        Deal& d = deals_[i];
        if (d.target != player || d.active) continue;
        if (!accept) {
            if (d.from_gods) add_devotion(config_.gods.deal_cost);  // refused: the Gods get their Devotion back
            else oracle_wait_[player] = config_.gods.pact_gap_s;
            end_deal(i);
            return CommandResult::Ok;
        }
        d.active = true;
        d.left = config_.gods.deal_vow_s;
        add_devotion(config_.gods.deal_taken_devotion);
        if (d.id == DealId::MinosDescent) {  // taken at its word: down into the Labyrinth, whole
            if (Hero* h = hero_of(player); h && h->alive && !portals_.empty()) {
                h->pos = portals_.front().inside;
                h->vel = {};
                h->dash_left = 0;
                h->hp = hero_max_hp(player);
            }
        }
        return CommandResult::Ok;
    }
    return CommandResult::Invalid;
}

void Sim::pact_progress(uint8_t player, PactTask task, float n) {
    for (Deal& d : deals_)
        if (d.active && d.target == player && deal_info(uint32_t(d.id))->task == task) d.done += n;
}

void Sim::complete_deal(size_t index) {
    const Deal d = deals_[index];
    const PactBoon boon = deal_info(uint32_t(d.id))->boon;
    std::vector<std::pair<uint32_t, int>> before;
    for (const auto& [id, u] : units_)
        if (u.owner == d.target) before.push_back({id, unit_hp_bonus(u.owner, u.kind)});
    blessings_.push_back({d.row, d.id, d.target});
    for (const auto& [id, bonus] : before)  // the new strength is felt at once
        if (Unit& u = units_.at(id); u.hp > 0) u.hp += unit_hp_bonus(u.owner, u.kind) - bonus;
    if (boon == PactBoon::Health)
        if (Hero* h = hero_of(d.target); h && h->alive) h->hp = hero_max_hp(d.target);
    add_devotion(d.from_gods ? config_.gods.deal_kept_devotion : config_.gods.oracle_kept_devotion);
    add_kleos(players_[d.target].faction, config_.gods.deal_kept_kleos, KleosFrom::Pacts);
    if (!d.from_gods) oracle_wait_[d.target] = config_.gods.pact_gap_s;
    end_deal(index);
}

// A missed pact of the Gods': the oath-breaker's own curse (the same ones the Gods cast by hand).
void Sim::apply_deal_wrath(const Deal& d) {
    const GodConfig& g = config_.gods;
    switch (players_[d.target].faction) {
        case Faction::Sparta: lame_left_ = std::max(lame_left_, g.lame_s); break;
        case Faction::Thebes: harvest_left_ = std::max(harvest_left_, g.harvest_s); break;
        case Faction::Athens: forge_wrath_left_ = std::max(forge_wrath_left_, g.harvest_s); break;
        default: market_left_ = std::max(market_left_, g.market_s); break;
    }
}

void Sim::end_deal(size_t index) { deals_.erase(deals_.begin() + std::ptrdiff_t(index)); }

// The oracle: every playing seat without a free pact hears of the next one it does not yet hold.
void Sim::tick_oracle(float dt) {
    if (!config_.gods.oracle_pacts) return;
    for (uint8_t i = 0; i < players_.size() && i < 8; ++i) {
        if (!plays(players_[i].faction)) continue;
        bool busy = false;
        for (const Deal& d : deals_) busy |= d.target == i && (!d.active || !d.from_gods);
        if (busy || (oracle_wait_[i] -= dt) > 0) continue;
        std::vector<DealId> can;
        for (const DealInfo& info : kDeals)
            if (can_offer(i, info)) can.push_back(info.id);
        if (!can.empty()) push_offer(i, can[oracle_next_[i]++ % can.size()], false);
    }
}

void Sim::tick_deals(float dt) {
    deal_cd_ = std::max(0.0f, deal_cd_ - dt);
    tick_oracle(dt);
    for (size_t i = deals_.size(); i-- > 0;) {
        Deal& d = deals_[i];
        d.left -= dt;
        if (!d.active) {
            if (players_[d.target].bot) {  // a bot seat takes what it can do (it cannot find its way in the Labyrinth)
                deal_reply(d.target, d.id != DealId::MinosDescent);
            } else if (d.left <= 0) {  // it lapsed
                if (d.from_gods) add_devotion(config_.gods.deal_cost);
                else oracle_wait_[d.target] = config_.gods.pact_gap_s;
                end_deal(i);
            }
            continue;
        }
        if (d.done >= float(deal_info(uint32_t(d.id))->goal)) {
            complete_deal(i);
        } else if (d.left <= 0) {
            if (d.from_gods) apply_deal_wrath(d), add_devotion(config_.gods.deal_broken_devotion);
            else oracle_wait_[d.target] = config_.gods.pact_gap_s;
            end_deal(i);
        }
    }
}

// What the Spartan sells to `buyer` pays it back with interest while Hermes' Road is theirs.
void Sim::sale_to(Player& buyer, double paid) {
    if (blessed(buyer.index, PactBoon::SalesGold)) buyer.bronze += paid * config_.gods.pact_sales_pct / 100.0;
}

}  // namespace gorgo::game
