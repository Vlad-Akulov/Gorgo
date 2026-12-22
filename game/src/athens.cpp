// Athens: farms, workshops, grain traders and what the Thebes buy from them. See athens.h and docs/features/athens.md.
#include <algorithm>
#include <cmath>

#include "gorgo/game/sim.h"

namespace gorgo::game {

namespace {
constexpr int kBuildingHp = 500;
constexpr float kBuildTime = 10.0f;
constexpr float kBuildReach = 30.0f;   // a new building goes up within this of something already theirs
constexpr float kClearance = 5.0f;     // not on top of another building
}  // namespace

bool Sim::athens_present() const {
    for (const Player& p : players_)
        if (p.faction == Faction::Athens) return true;
    return false;
}

bool Sim::argo_provisions(bool consume) {
    const AthensConfig& a = config_.athens;
    if (!athens_present()) return false;
    int held = 0;
    for (const auto& [id, b] : buildings_)
        if (b.kind == BuildingKind::Farm && b.hp > 0) held += b.stock;
    if (held < a.argo_grain) return false;
    if (!consume) return true;
    int left = a.argo_grain;
    for (auto& [id, b] : buildings_) {
        if (left <= 0 || b.kind != BuildingKind::Farm || b.hp <= 0) continue;
        const int n = std::min(b.stock, left);
        b.stock -= n, left -= n;
    }
    for (Player& p : players_)
        if (p.faction == Faction::Athens) p.bronze += double(a.argo_grain * a.argo_price);
    athens_sale(a.argo_grain, 0);
    return true;
}

// Every sale a city makes at the port pays the Merchants a fee: their profit rides on others' trade.
int Sim::harbour_fee(int pay) {
    if (!has_merchants()) return pay;
    const int fee = pay * config_.athens.harbour_fee_pct / 100;
    for (Player& p : players_) {
        if (p.faction != Faction::Merchants) continue;
        p.bronze += double(fee);
        merchant_.earned += fee;
        merchant_.kleos_carry += fee;
    }
    return pay - fee;
}

// Trade the Athenian Deed counts: every `grain_per_kleos` Grain and `arms_per_kleos` Arms sold is one Kleos.
void Sim::athens_sale(int grain, int arms) {
    if (!athens_present()) return;
    const AthensConfig& a = config_.athens;
    athens_grain_progress_ += grain;
    athens_arms_progress_ += arms;
    const int k = int(athens_grain_progress_ / std::max(1, a.grain_per_kleos)) + int(athens_arms_progress_ / std::max(1, a.arms_per_kleos));
    if (k <= 0) return;
    athens_grain_progress_ -= std::floor(athens_grain_progress_ / std::max(1, a.grain_per_kleos)) * a.grain_per_kleos;
    athens_arms_progress_ -= std::floor(athens_arms_progress_ / std::max(1, a.arms_per_kleos)) * a.arms_per_kleos;
    add_kleos(Faction::Athens, k);
}

CommandResult Sim::build_athenian(uint8_t player_index, const Command& c) {
    Player& p = players_[player_index];
    const AthensConfig& a = config_.athens;
    if (!std::isfinite(c.target.x) || !std::isfinite(c.target.y) || !map_->walkable(c.target)) return CommandResult::Invalid;
    BuildingKind kind;
    int cost, limit;
    switch (c.building) {
        case 0: case 2: kind = BuildingKind::ToothField, cost = a.agora_cost, limit = a.max_agoras; break;  // the Agora is the tooth field of the wire
        case 7: kind = BuildingKind::Farm, cost = a.farm_cost, limit = a.max_farms; break;
        case 8: kind = BuildingKind::Workshop, cost = a.workshop_cost, limit = a.max_workshops; break;
        case 9: kind = BuildingKind::Tannery, cost = config_.tannery.athens_tannery_bronze, limit = 1; break;
        default: return CommandResult::Invalid;
    }
    int have = 0;
    bool near_own = false;
    for (const auto& [id, b] : buildings_) {
        if (b.owner != player_index || b.hp <= 0) continue;
        have += b.kind == kind;
        near_own |= distance(b.pos, c.target) <= kBuildReach;
    }
    for (const auto& [id, u] : units_) near_own |= u.owner == player_index && u.hp > 0 && distance(u.pos, c.target) <= kBuildReach;
    if (!near_own || have >= limit) return CommandResult::Invalid;
    for (const auto& [id, b] : buildings_)
        if (b.hp > 0 && distance(b.pos, c.target) < kClearance) return CommandResult::Invalid;
    if (p.bronze < cost) return CommandResult::CannotAfford;
    p.bronze -= cost;
    Building b;
    b.id = new_id();
    b.kind = kind;
    b.faction = Faction::Thebes;  // the RTS side tag: heroes, towers and fog treat every sown-unit seat alike
    b.owner = player_index;
    b.pos = c.target;
    b.hp = kBuildingHp;
    b.build_left = kBuildTime;
    buildings_[b.id] = b;
    return CommandResult::Ok;
}

void Sim::tick_athens(float dt) {
    if (!athens_present()) return;
    const AthensConfig& a = config_.athens;
    const float harvest = harvest_left_ > 0 ? float(config_.gods.harvest_income_pct) / 100.0f : 1.0f;  // a bad harvest stunts the Farms too
    for (auto& [id, b] : buildings_) {
        if (b.hp <= 0 || b.build_left > 0 || b.owner >= players_.size() || players_[b.owner].faction != Faction::Athens) continue;
        if (b.kind == BuildingKind::Farm) {
            const int tenders = std::min(workers_near(b.pos, a.tend_radius, 0, Faction::Athens), a.workers_per_farm);
            if (b.stock >= a.farm_cap || tenders <= 0) continue;
            b.prod += dt * float(tenders) * harvest;
            if (b.prod >= a.grain_s) b.prod = 0, ++b.stock;
        } else if (b.kind == BuildingKind::Workshop) {
            if (b.input < a.grain_per_arm || b.stock >= a.arms_cap) continue;
            b.prod += dt;
            if (b.prod >= a.arm_s) b.prod = 0, b.input -= a.grain_per_arm, ++b.stock;
        }
    }
    // The Thebes buy Arms by standing a unit at a Workshop (the same way they trade at the shop).
    for (Player& buyer : players_) {
        if (buyer.faction != Faction::Thebes || buyer.arms >= a.theban_arms_cap || buyer.bronze < a.arm_price) continue;
        for (auto& [id, w] : buildings_) {
            if (w.kind != BuildingKind::Workshop || w.hp <= 0 || w.build_left > 0 || w.stock <= 0) continue;
            bool there = false;
            for (const auto& [uid, u] : units_) there |= u.owner == buyer.index && u.hp > 0 && distance(u.pos, w.pos) <= a.reach;
            if (!there) continue;
            buyer.bronze -= a.arm_price;
            --w.stock;
            ++buyer.arms;
            players_[w.owner].bronze += a.arm_price;
            athens_sale(0, 1);
            emit({Event::Type::ArmsBought, w.id, buyer.index, w.pos, {}, a.arm_price});
            break;
        }
    }
}

// An Athenian Trader carries Grain from the Farms to the Workshop (while it has room) and the rest to the port.
void Sim::tick_athenian_trader(Unit& u) {
    const AthensConfig& a = config_.athens;
    const TradeConfig& t = config_.trade;
    auto go = [&](Vec2 to) { u.order = Unit::Order::Move, u.goal = to, u.path.clear(), u.repath_in = 0; };
    Player& owner = players_[u.owner];
    if (u.cargo > 0) {
        Building* wk = nullptr;
        for (auto& [id, b] : buildings_)
            if (b.kind == BuildingKind::Workshop && b.owner == u.owner && b.hp > 0 && b.build_left <= 0 && b.input < a.workshop_grain_cap && b.stock < a.arms_cap &&
                (!wk || distance(u.pos, b.pos) < distance(u.pos, wk->pos)))
                wk = &b;
        if (wk) {
            if (distance(u.pos, wk->pos) > a.reach) return go(wk->pos);
            const int n = std::min(u.cargo, a.workshop_grain_cap - wk->input);
            wk->input += n;
            u.cargo -= n;
            if (n > 0) emit({Event::Type::GrainDelivered, u.id, u.owner, wk->pos, {}, n});
            if (u.cargo > 0) go(port_.pos);
            return;
        }
        if (distance(u.pos, port_.pos) > t.port_reach) return go(port_.pos);
        if (world_event_active(WorldEventKind::SeaStorm)) return;
        const int pay = u.cargo * t.port_bronze * (100 + a.port_bonus_pct) / 100;
        const int got = harbour_fee(pay);
        owner.bronze += double(got);
        port_.sold += u.cargo;
        athens_sale(u.cargo, 0);
        u.cargo = 0;
        emit({Event::Type::PortSale, u.id, u.owner, port_.pos, {}, got});
        return;
    }
    Building* farm = nullptr;
    float best = t.post_search_m;
    for (auto& [id, b] : buildings_) {
        if (b.kind != BuildingKind::Farm || b.owner != u.owner || b.hp <= 0 || b.stock <= 0) continue;
        const float d = distance(u.pos, b.pos);
        if (d < best) best = d, farm = &b;
    }
    if (!farm) return;
    if (best > a.reach) return go(farm->pos);
    const int n = std::min(farm->stock, t.trader_cargo_cap);
    farm->stock -= n;
    u.cargo = n;
}

// A Theban Trader buys Grain at an Athenian Farm (cheaper than the port pays, so the walk to the port is its profit).
bool Sim::theban_trader_farm(Unit& u) {
    const AthensConfig& a = config_.athens;
    Player& owner = players_[u.owner];
    Building* farm = nullptr;
    float best = config_.trade.post_search_m;
    for (auto& [id, b] : buildings_) {
        if (b.kind != BuildingKind::Farm || b.hp <= 0 || b.stock <= 0 || b.build_left > 0) continue;
        const float d = distance(u.pos, b.pos);
        if (d < best) best = d, farm = &b;
    }
    if (!farm || owner.bronze < a.farm_price) return false;
    if (best > a.reach) {
        u.order = Unit::Order::Move, u.goal = farm->pos, u.path.clear(), u.repath_in = 0;
        return true;
    }
    const int n = std::min({farm->stock, config_.trade.trader_cargo_cap, int(owner.bronze) / a.farm_price});
    owner.bronze -= double(n) * a.farm_price;
    players_[farm->owner].bronze += double(n) * a.farm_price;
    farm->stock -= n;
    u.cargo = n;
    athens_sale(n, 0);
    emit({Event::Type::GrainSold, farm->id, farm->owner, farm->pos, {}, n * a.farm_price});
    return true;
}

}  // namespace gorgo::game
