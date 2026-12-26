// Athens: farms, workshops, grain traders and what the Thebes buy from them. See athens.h and docs/features/athens.md.
#include <algorithm>
#include <cmath>

#include "gorgo/game/sim.h"
#include "sim_tuning.h"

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

int Sim::loaded_carts(Faction city) const {
    int n = 0;
    for (const auto& [id, u] : units_)
        n += u.kind == UnitKind::Trader && u.hp > 0 && (u.cargo > 0 || u.timber > 0) && u.owner < players_.size() && players_[u.owner].faction == city;
    return n;
}

bool Sim::rations_wanted() const {
    for (const Player& p : players_)
        if (p.faction == Faction::Thebes && p.wants_rations) return true;
    return false;
}

float Sim::fed_left() const {
    float s = 0;
    for (const Player& p : players_)
        if (p.faction == Faction::Thebes) s = std::max(s, p.fed_left);
    return s;
}

// A loaded Theban Trader takes Athenian Grain to the nearest tooth field, if the city wants it eaten and has room for it.
bool Sim::bring_rations(Unit& u) {
    const AthensConfig& a = config_.athens;
    Player& owner = players_[u.owner];
    if (!u.grain || !owner.wants_rations || owner.fed_left > a.ration_cap_s - a.ration_s_per_grain) return false;
    Building* home = nullptr;
    for (auto& [id, b] : buildings_)
        if (b.kind == BuildingKind::ToothField && b.owner == u.owner && b.hp > 0 && b.build_left <= 0 && (!home || distance(u.pos, b.pos) < distance(u.pos, home->pos))) home = &b;
    if (!home) return false;
    if (distance(u.pos, home->pos) > a.reach) {
        u.order = Unit::Order::Move, u.goal = home->pos, u.path.clear(), u.repath_in = 0;
        return true;
    }
    owner.fed_left = std::min(a.ration_cap_s, owner.fed_left + float(u.cargo) * a.ration_s_per_grain);
    u.cargo = 0, u.grain = false;
    emit({Event::Type::RationsIn, home->id, u.owner, home->pos, {}, int(owner.fed_left)});
    return true;
}

void Sim::tick_rations(float dt) {
    for (Player& p : players_) {
        if (p.fed_left <= 0) continue;
        p.fed_left = std::max(0.0f, p.fed_left - dt);
        p.ration_acc += dt;
        if (p.ration_acc < 1.0f) continue;
        p.ration_acc -= 1.0f;
        for (auto& [id, u] : units_)
            if (u.owner == p.index && u.hp > 0) u.hp = std::max(u.hp, std::min(u.hp + config_.athens.ration_heal, stats_of(u.kind).hp + unit_hp_bonus(u.owner, u.kind)));
    }
}

int Sim::athens_timber(uint8_t player) const {
    int n = 0;
    for (const auto& [id, b] : buildings_)
        if (b.kind == BuildingKind::Workshop && b.owner == player && b.hp > 0) n += b.timber;
    return n;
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
// What a city is paid for `load` sold at the port, by a Trader or its porters, and all that follows from the sale.
int Sim::city_port_sale(uint8_t player, int load, bool grain) {
    Player& owner = players_[player];
    const bool athenian_grain = grain && owner.faction == Faction::Athens;
    const int pay = load * config_.trade.port_bronze * (athenian_grain ? 100 + config_.athens.port_bonus_pct : 100) / 100 * sale_pct() / 100;
    const int got = harbour_fee(sale_pay(player, pay), owner.faction);
    owner.bronze += double(got);
    monopoly_cut(player, got);
    repay_from_sale(player, got);
    festival_sale(owner, load);
    port_.sold += load;
    if (athenian_grain) athens_sale(load, 0);
    return got;
}

int Sim::harbour_fee(int pay, Faction seller) {
    if (!has_merchants() || blockaded()) return pay;  // (nobody at the door to collect it)
    // Smugglers slip past a raised fee as they do past a raised price.
    const int pct = seller == Faction::Thebes && smuggling() ? std::min(100, merchant_.price_pct[5]) : merchant_.price_pct[5];
    if (seller == Faction::Athens && decreed()) return pay;  // the Decree: Corinth takes nothing from Athens
    const int fee = pay * config_.athens.harbour_fee_pct * pct / 10000;
    for (Player& p : players_) {
        if (p.faction != Faction::Merchants) continue;
        p.bronze += double(fee) * corinth_mult();
        merchant_.earned += fee * corinth_mult();
        corinth_carry(fee * corinth_mult(), {"harbour fee on a port sale", seller});
    }
    return pay - fee;
}

// Trade the Athenian Deed counts: every `grain_per_kleos` Grain sold is one Kleos, and every Arm is `arm_kleos`.
void Sim::athens_sale(int grain, int arms) {
    if (!athens_present()) return;
    const AthensConfig& a = config_.athens;
    const int per = std::max(1, a.grain_per_kleos);
    athens_grain_progress_ += float(grain) * a.grain_weight;
    const int whole = int(athens_grain_progress_ / per);
    athens_grain_progress_ -= whole * per;
    const int k = whole + arms * a.arm_kleos;
    if (k > 0) add_kleos(Faction::Athens, k, arms ? "Arms sold" : "Grain sold", KleosFrom::Trade);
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
        case 12: kind = BuildingKind::Library, cost = a.library_silver, limit = 1; break;
        case 13: kind = BuildingKind::House, cost = a.house_silver, limit = config_.economy.max_houses; break;
        case 10:  // only the scarce economy has raw ore to refine
            if (!config_.economy.scarce) return CommandResult::Invalid;
            kind = BuildingKind::Craftsman, cost = config_.adamant.craftsman_silver, limit = 1;
            break;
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
    near_own |= distance(map_->start(map_->has_start("athens") ? "athens" : "thebes"), c.target) <= kBuildReach;
    if (!near_own || have >= limit) return CommandResult::Invalid;
    for (const auto& [id, b] : buildings_)
        if (b.hp > 0 && distance(b.pos, c.target) < kClearance) return CommandResult::Invalid;
    if (free_build(player_index, kind)) cost = 0;
    const int bars = kind == BuildingKind::House ? 1 : 0;
    if (p.bronze < cost || p.adamant < bars) return CommandResult::CannotAfford;
    p.bronze -= cost;
    p.adamant -= bars;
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

uint32_t Sim::library_of(uint8_t player) const {
    for (const auto& [id, b] : buildings_)
        if (b.kind == BuildingKind::Library && b.owner == player && b.hp > 0 && b.build_left <= 0) return id;
    return 0;
}

ArmsPolicy Sim::arms_policy() const {
    for (const Player& p : players_)
        if (p.faction == Faction::Athens) return p.arms_policy;
    return ArmsPolicy::Fair;
}

// Command::Type::Trade from Athens: building = kArmsPolicyAct + ArmsPolicy (fair price, dear, sell Thebes nothing).
// Kept clear of the doctrine numbers, so that neither city can give the other's order.
CommandResult Sim::arms_policy_command(uint8_t player_index, const Command& c) {
    Player& p = players_[player_index];
    if (c.building == kPactAct) return pact_command(player_index);
    if (c.building == kHireGuardAct) return hire_guard(player_index, c.target.x == 1.0f);
    if (c.building == kPoachAct) return poach_guard(player_index, uint32_t(std::max(0.0f, c.target.x)));
    if (c.building == kOfferingAct) return offering(player_index);
    if (c.building == kForgeAct || c.building == kForgeAct + 1) {
        p.market_first = c.building == kForgeAct + 1;
        return CommandResult::Ok;
    }
    if (c.building >= kMegarianDecree && c.building <= kArmsConvoy) return stratagem_command(player_index, c);
    if (c.building < kArmsPolicyAct || c.building > kArmsPolicyAct + 1) return CommandResult::Invalid;
    const ArmsPolicy want = ArmsPolicy(c.building - kArmsPolicyAct);
    if (want == p.arms_policy) return CommandResult::Ok;
    if (p.arms_policy_cd > 0) return CommandResult::QueueFull;
    p.arms_policy = want;
    p.arms_policy_cd = config_.athens.arms_policy_cooldown_s;
    const int price = workshop_arm_price();
    emit({Event::Type::ArmsPolicy, uint32_t(want), player_index, {}, {}, price});
    return CommandResult::Ok;
}

void Sim::tick_athens(float dt) {
    if (!athens_present()) return;
    const AthensConfig& a = config_.athens;
    for (auto& [id, b] : buildings_) {
        if (b.hp <= 0 || b.build_left > 0 || b.owner >= players_.size() || players_[b.owner].faction != Faction::Athens) continue;
        if (stillness_left_ > 0 && !gods_spare(b.owner)) continue;  // the Gods hold the Farms and forges still
        const float harvest = athens_mult(b.owner);  // a bad harvest stunts the Farms too
        if (b.kind == BuildingKind::Farm) {
            // Demeter's Bounty: a Farm is as good as fully tended, with or without anyone at it.
            const int tenders = blessed(b.owner, PactBoon::Bounty) ? a.workers_per_farm : std::min(workers_on(id, b.pos, a.tend_radius), a.workers_per_farm);
            if (b.stock >= a.farm_cap || tenders <= 0) continue;
            b.prod += dt * float(tenders) * harvest;
            if (b.prod >= a.grain_s) b.prod = 0, ++b.stock;
        } else if (b.kind == BuildingKind::Workshop) {
            const bool bounty = blessed(b.owner, PactBoon::Bounty);  // ... and a forge needs no Grain
            if ((b.input < a.grain_per_arm && !bounty) || b.stock >= a.arms_cap) continue;
            b.prod += dt * float(100 + boon(b.owner, PactBoon::ForgeSpeed)) / 100.0f;
            if (b.prod < a.arm_s) continue;
            b.prod = 0, b.input = std::max(0, b.input - a.grain_per_arm);
            const int made = b.timber > 0 ? 2 : 1;  // Theban timber keeps the forge hot: twice the Arms from the same Grain
            if (b.timber > 0) --b.timber;
            pact_progress(b.owner, PactTask::ArmsForged, float(std::min(a.arms_cap - b.stock, made)));
            b.stock = std::min(a.arms_cap, b.stock + made);
        }
    }
    for (Player& p : players_) p.arms_policy_cd = std::max(0.0f, p.arms_policy_cd - dt), p.offering_cd = std::max(0.0f, p.offering_cd - dt);
    // The Thebes buy Arms by standing a unit at a Workshop (the same way they trade at the shop), at Athens' price.
    const bool refused = !trade_open(Faction::Athens, Faction::Thebes);
    const int price = refused ? a.smuggled_arm_price : workshop_arm_price();
    for (Player& buyer : players_) {
        if (buyer.faction != Faction::Thebes || buyer.arms >= a.theban_arms_cap || buyer.bronze < price) continue;
        auto standing_at = [&](Vec2 at, float reach) {
            for (const auto& [uid, u] : units_)
                if (u.owner == buyer.index && u.hp > 0 && distance(u.pos, at) <= reach) return true;
            return false;
        };
        if (refused) {  // the other way: smuggled through the Exchange, dearer, and the Merchants keep it
            // Only what one doctrine takes: units also come here to shop, and the counter never runs out of stock.
            if (buyer.arms >= config_.doctrine.arms_cost) continue;
            if (!shop_open() || !standing_at(shop_.pos, config_.trade.shop_reach)) continue;
            buyer.bronze -= price;
            ++buyer.arms;
            merchant_sale(price, {"shop counter cut: Arms smuggled", Faction::Thebes});
            emit({Event::Type::ArmsBought, 0, buyer.index, shop_.pos, {}, price});
            continue;
        }
        for (auto& [id, w] : buildings_) {
            if (w.kind != BuildingKind::Workshop || w.hp <= 0 || w.build_left > 0 || w.stock <= 0 || !standing_at(w.pos, a.reach)) continue;
            buyer.bronze -= price;
            --w.stock;
            ++buyer.arms;
            players_[w.owner].bronze += price;
            repay_from_sale(w.owner, price);
            athens_sale(0, 1);
            pact_delivery(PactKind::Arms, 1);
            emit({Event::Type::ArmsBought, w.id, buyer.index, w.pos, {}, price});
            break;
        }
    }
}

// Stacks timber at an Athenian player's Workshops (where an Arm's batch takes it from). Returns how much found room.
int Sim::stack_timber(uint8_t owner, int n) {
    int placed = 0;
    for (auto& [id, b] : buildings_) {
        if (b.kind != BuildingKind::Workshop || b.owner != owner || b.hp <= 0 || b.build_left > 0) continue;
        const int k = std::min(n - placed, tuning::kTimberStack - b.timber);
        if (k > 0) b.timber += k, placed += k;
    }
    return placed;
}

// A city with Silver to spare and the other city's goods buys glory with them: Thebes give Athenian Arms, Athens give
// Theban timber from a Workshop's stack.
CommandResult Sim::offering(uint8_t player_index) {
    Player& p = players_[player_index];
    const AthensConfig& a = config_.athens;
    if (!config_.economy.scarce) return CommandResult::NotAllowed;
    if (stance(player_index, Faction::Gods) == Stance::Enemy) return CommandResult::NotAllowed;  // Delphi takes nothing from a declared enemy
    if (p.offering_cd > 0) return CommandResult::OnCooldown;
    if (p.bronze < a.offering_silver) return CommandResult::CannotAfford;
    if (p.faction == Faction::Thebes) {
        if (p.arms < a.offering_arms) return CommandResult::CannotAfford;
        p.arms -= a.offering_arms;
    } else {
        int have = 0;
        for (const auto& [id, b] : buildings_)
            if (b.kind == BuildingKind::Workshop && b.owner == player_index && b.hp > 0) have += b.timber;
        if (have < a.offering_timber) return CommandResult::CannotAfford;
        int left = a.offering_timber;
        for (auto& [id, b] : buildings_) {
            if (b.kind != BuildingKind::Workshop || b.owner != player_index || b.hp <= 0) continue;
            const int k = std::min(left, b.timber);
            b.timber -= k, left -= k;
        }
    }
    p.bronze -= a.offering_silver;
    p.offering_cd = a.offering_rest_s;
    add_kleos(p.faction, a.offering_kleos, "Delphi offering", KleosFrom::Trade);
    const Vec2 home = map_->start(p.faction == Faction::Athens ? "athens" : "thebes");  // where its tripod stands
    emit({Event::Type::Offering, 0, player_index, home, {}, a.offering_kleos});
    Site tripod;  // where the client stands it: the silver on it is there to be taken while it burns
    tripod.id = new_id(), tripod.kind = SiteKind::Tripod, tripod.pos = home + Vec2{-9.0f, -11.0f};
    tripod.view_left = a.offering_rest_s;
    sites_.push_back(tripod);
    return CommandResult::Ok;
}

}  // namespace gorgo::game
