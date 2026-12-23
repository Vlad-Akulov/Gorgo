// Athens: farms, workshops, grain traders and what the Thebes buy from them. See athens.h and docs/features/athens.md.
#include <algorithm>
#include <cmath>

#include "gorgo/game/sim.h"

namespace gorgo::game {

namespace {
constexpr int kBuildingHp = 500;
constexpr int kTimberStack = 12;       // wood a Workshop can stack
constexpr float kBuildTime = 10.0f;
constexpr float kBuildReach = 30.0f;   // a new building goes up within this of something already theirs
constexpr float kClearance = 5.0f;     // not on top of another building
}  // namespace

bool Sim::athens_present() const {
    for (const Player& p : players_)
        if (p.faction == Faction::Athens) return true;
    return false;
}

bool Sim::timber_refused() const {
    for (const Player& p : players_)
        if (p.faction == Faction::Thebes && !p.sells_timber) return true;
    return false;
}

int Sim::loaded_carts(Faction city) const {
    int n = 0;
    for (const auto& [id, u] : units_)
        n += u.kind == UnitKind::Trader && u.hp > 0 && (u.cargo > 0 || u.timber > 0) && u.owner < players_.size() && players_[u.owner].faction == city;
    return n;
}

bool Sim::grain_kept() const {
    for (const Player& p : players_)
        if (p.faction == Faction::Athens && p.grain_kept) return true;
    return false;
}

// Shutting Thebes out (no Arms, or no Grain) makes the road a fair place to help themselves: a Theban fighter beside an
// unguarded Athenian cart takes what it carries. Grain is sold for silver, timber goes back on the Theban pile.
void Sim::tick_seizures() {
    if (!grain_kept() && arms_policy() != ArmsPolicy::Refuse) return;
    const AthensConfig& a = config_.athens;
    auto fighter_near = [&](Faction city, Vec2 at, float reach) -> const Unit* {
        for (const auto& [id, u] : units_)
            if (u.hp > 0 && u.kind != UnitKind::Trader && u.kind != UnitKind::Worker && u.owner < players_.size() && players_[u.owner].faction == city && distance(u.pos, at) <= reach)
                return &u;
        return nullptr;
    };
    for (auto& [id, cart] : units_) {
        if (cart.kind != UnitKind::Trader || cart.hp <= 0 || (cart.cargo <= 0 && cart.timber <= 0) || cart.owner >= players_.size() || players_[cart.owner].faction != Faction::Athens) continue;
        const Unit* taker = fighter_near(Faction::Thebes, cart.pos, a.seize_reach);
        if (!taker || fighter_near(Faction::Athens, cart.pos, a.guard_reach)) continue;
        Player& thief = players_[taker->owner];
        thief.bronze += double(cart.cargo * config_.trade.port_bronze);
        thief.wood += cart.timber;
        emit({Event::Type::CartSeized, id, taker->owner, cart.pos, {}, cart.cargo + cart.timber});
        cart.cargo = 0, cart.timber = 0;
    }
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
int Sim::harbour_fee(int pay, Faction seller) {
    if (!has_merchants()) return pay;
    // Smugglers slip past a raised fee as they do past a raised price.
    const int pct = seller == Faction::Thebes && smuggling() ? std::min(100, merchant_.price_pct[5]) : merchant_.price_pct[5];
    const int fee = pay * config_.athens.harbour_fee_pct * pct / 10000;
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
    if (c.building == kHireGuardAct) return hire_guard(player_index);
    if (c.building == kOfferingAct) return offering(player_index);
    if (c.building == kGrainAct || c.building == kGrainAct + 1) {
        const bool keep = c.building == kGrainAct + 1;
        if (keep != p.grain_kept) emit({Event::Type::GrainBan, uint32_t(keep), player_index, {}, {}, 0});
        p.grain_kept = keep;
        return CommandResult::Ok;
    }
    if (c.building == kForgeAct || c.building == kForgeAct + 1) {
        p.market_first = c.building == kForgeAct + 1;
        return CommandResult::Ok;
    }
    if (c.building < kArmsPolicyAct || c.building > kArmsPolicyAct + 2) return CommandResult::Invalid;
    const ArmsPolicy want = ArmsPolicy(c.building - kArmsPolicyAct);
    if (want == p.arms_policy) return CommandResult::Ok;
    if (p.arms_policy_cd > 0) return CommandResult::QueueFull;
    p.arms_policy = want;
    p.arms_policy_cd = config_.athens.arms_policy_cooldown_s;
    const int price = want == ArmsPolicy::Refuse ? 0 : workshop_arm_price();
    emit({Event::Type::ArmsPolicy, uint32_t(want), player_index, {}, {}, price});
    return CommandResult::Ok;
}

void Sim::tick_athens(float dt) {
    if (!athens_present()) return;
    const AthensConfig& a = config_.athens;
    const float harvest = athens_mult() * float(event_pct(WorldEventKind::Harvest)) / 100.0f;  // a bad or a bumper harvest moves the Farms too
    for (auto& [id, b] : buildings_) {
        if (b.hp <= 0 || b.build_left > 0 || b.owner >= players_.size() || players_[b.owner].faction != Faction::Athens) continue;
        if (stillness_left_ > 0) continue;  // the Gods hold the Farms and forges still
        if (b.kind == BuildingKind::Farm) {
            const int tenders = std::min(workers_near(b.pos, a.tend_radius, 0, Faction::Athens), a.workers_per_farm);
            if (b.stock >= a.farm_cap || tenders <= 0) continue;
            b.prod += dt * float(tenders) * harvest;
            if (b.prod >= a.grain_s) b.prod = 0, ++b.stock;
        } else if (b.kind == BuildingKind::Workshop) {
            if (b.input < a.grain_per_arm || b.stock >= a.arms_cap) continue;
            b.prod += dt;
            if (b.prod < a.arm_s) continue;
            b.prod = 0, b.input -= a.grain_per_arm;
            const int made = b.timber > 0 ? 2 : 1;  // Theban timber keeps the forge hot: twice the Arms from the same Grain
            if (b.timber > 0) --b.timber;
            b.stock = std::min(a.arms_cap, b.stock + made);
        }
    }
    for (Player& p : players_) p.arms_policy_cd = std::max(0.0f, p.arms_policy_cd - dt), p.offering_cd = std::max(0.0f, p.offering_cd - dt);
    // The Thebes buy Arms by standing a unit at a Workshop (the same way they trade at the shop), at Athens' price.
    const bool refused = arms_policy() == ArmsPolicy::Refuse;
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
            merchant_sale(price);
            emit({Event::Type::ArmsBought, 0, buyer.index, shop_.pos, {}, price});
            continue;
        }
        for (auto& [id, w] : buildings_) {
            if (w.kind != BuildingKind::Workshop || w.hp <= 0 || w.build_left > 0 || w.stock <= 0 || !standing_at(w.pos, a.reach)) continue;
            buyer.bronze -= price;
            --w.stock;
            ++buyer.arms;
            players_[w.owner].bronze += price;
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
        const int k = std::min(n - placed, kTimberStack - b.timber);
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
    add_kleos(p.faction, a.offering_kleos);
    const Vec2 home = map_->start(p.faction == Faction::Athens ? "athens" : "thebes");  // where its tripod stands
    emit({Event::Type::Offering, 0, player_index, home, {}, a.offering_kleos});
    return CommandResult::Ok;
}

// Theban timber, for an Athenian Trader with empty hands: a Workshop with Grain work and no wood is the reason to go.
// One Trader fetches at a time, so the Grain keeps moving. Returns whether this Trader is busy with it.
bool Sim::fetch_timber(Unit& u) {
    const AthensConfig& a = config_.athens;
    Player& owner = players_[u.owner];
    auto stop = [&] {
        u.timber_run = false;
        return false;
    };
    const bool owed = pact_.state == PactState::Running && pact_.kind == PactKind::Timber;
    bool wanted = false;
    for (const auto& [id, b] : buildings_)
        wanted |= b.kind == BuildingKind::Workshop && b.owner == u.owner && b.hp > 0 && b.build_left <= 0 && (owed ? b.timber < kTimberStack : b.timber <= 0 && (b.input >= a.grain_per_arm || b.stock > 0));
    if (!wanted || owner.bronze < a.timber_price) return stop();
    for (const auto& [id, o] : units_)
        if (id != u.id && o.owner == u.owner && o.hp > 0 && (o.timber_run || o.timber > 0)) return stop();
    Building* mill = nullptr;
    float best = a.farm_search_m;
    for (auto& [id, b] : buildings_) {
        if (b.kind != BuildingKind::Sawmill || b.hp <= 0 || b.build_left > 0 || b.owner >= players_.size()) continue;
        const Player& seller = players_[b.owner];
        if (seller.faction != Faction::Thebes || !seller.sells_timber || seller.wood < double(a.timber_reserve + 1)) continue;
        const float d = distance(u.pos, b.pos);
        if (d < best) best = d, mill = &b;
    }
    if (!mill) return stop();
    u.timber_run = true;
    if (best > a.reach) {
        u.order = Unit::Order::Move, u.goal = mill->pos, u.path.clear(), u.repath_in = 0;
        return true;
    }
    Player& seller = players_[mill->owner];
    const int n = std::min({a.timber_load, int(seller.wood) - a.timber_reserve, int(owner.bronze) / std::max(1, a.timber_price)});
    u.timber_run = false;
    if (n <= 0) return false;
    seller.wood -= n;
    seller.bronze += double(n * a.timber_price);
    owner.bronze -= double(n * a.timber_price);
    u.timber = n;
    pact_delivery(PactKind::Timber, n);
    emit({Event::Type::TimberSold, mill->id, mill->owner, mill->pos, {}, n * a.timber_price});
    return true;
}

// An Athenian Trader carries Grain from the Farms to the Workshop (while it has room) and the rest to the port.
void Sim::tick_athenian_trader(Unit& u) {
    const AthensConfig& a = config_.athens;
    const TradeConfig& t = config_.trade;
    auto go = [&](Vec2 to) { u.order = Unit::Order::Move, u.goal = to, u.path.clear(), u.repath_in = 0; };
    Player& owner = players_[u.owner];
    if (u.timber > 0) {
        Building* wk = nullptr;
        for (auto& [id, b] : buildings_)
            if (b.kind == BuildingKind::Workshop && b.owner == u.owner && b.hp > 0 && b.build_left <= 0 && b.timber < kTimberStack &&
                (!wk || distance(u.pos, b.pos) < distance(u.pos, wk->pos)))
                wk = &b;
        if (wk) {  // with nowhere to stack it, it rides along and the Grain still moves
            if (distance(u.pos, wk->pos) > a.reach) return go(wk->pos);
            const int n = std::min(u.timber, kTimberStack - wk->timber);
            wk->timber += n;
            u.timber -= n;
            return;
        }
    }
    if (u.cargo <= 0 && fetch_timber(u)) return;
    if (u.cargo > 0) {
        Building* wk = nullptr;
        for (auto& [id, b] : buildings_)
            if (!owner.market_first && b.kind == BuildingKind::Workshop && b.owner == u.owner && b.hp > 0 && b.build_left <= 0 && b.input < a.workshop_grain_cap && b.stock < a.arms_cap &&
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
        const int pay = u.cargo * t.port_bronze * (100 + a.port_bonus_pct) / 100 * event_pct(WorldEventKind::MarketDay) / 100;
        const int got = harbour_fee(pay, Faction::Athens);
        owner.bronze += double(got);
        festival_sale(owner, u.cargo);
        port_.sold += u.cargo;
        athens_sale(u.cargo, 0);
        u.cargo = 0;
        emit({Event::Type::PortSale, u.id, u.owner, port_.pos, {}, got});
        return;
    }
    Building* farm = nullptr;
    float best = a.farm_search_m;  // from the port back to the Farms is further than a walk between posts
    for (auto& [id, b] : buildings_) {
        if (b.kind != BuildingKind::Farm || b.owner != u.owner || b.hp <= 0 || b.stock <= 0) continue;
        const float d = distance(u.pos, b.pos);
        if (d < best) best = d, farm = &b;
    }
    if (!farm) return;
    if (best > a.reach) return go(farm->pos);
    bool forge_wants = false;  // the Workshop is next door; the port is a long walk, worth only a proper load
    for (const auto& [id, b] : buildings_)
        forge_wants |= !owner.market_first && b.kind == BuildingKind::Workshop && b.owner == u.owner && b.hp > 0 && b.build_left <= 0 && b.input < a.workshop_grain_cap && b.stock < a.arms_cap;
    if (!forge_wants && farm->stock < a.port_load) return;
    const int n = std::min(farm->stock, t.trader_cargo_cap);
    farm->stock -= n;
    u.cargo = n;
}

// A Theban Trader buys Grain at an Athenian Farm (cheaper than the port pays, so the walk to the port is its profit).
bool Sim::theban_trader_farm(Unit& u) {
    const AthensConfig& a = config_.athens;
    Player& owner = players_[u.owner];
    if (owner.faction == Faction::Thebes && grain_kept()) return false;  // closed to them; the posts still trade
    Building* farm = nullptr;
    float best = a.farm_search_m;  // the cities are far apart: a Theban Trader will cross the map for Grain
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
    u.grain = true;
    athens_sale(n, 0);
    if (owner.faction == Faction::Thebes) pact_delivery(PactKind::Grain, n);
    emit({Event::Type::GrainSold, farm->id, farm->owner, farm->pos, {}, n * a.farm_price});
    return true;
}

}  // namespace gorgo::game
