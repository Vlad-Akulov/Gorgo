// The Merchants' seat: markup, boycott, ships, guards. See merchants.h.
#include <algorithm>
#include <cmath>

#include "gorgo/game/sim.h"

namespace gorgo::game {

bool Sim::has_merchants() const {
    for (const Player& p : players_)
        if (p.faction == Faction::Merchants) return true;
    return false;
}

int Sim::markup_pct(bool weapon, Faction buyer) const {
    if (buyer == Faction::Thebes && smuggling()) return std::min(100, merchant_.price_pct[weapon ? 3 : 2]);
    return merchant_.price_pct[weapon ? 3 : (buyer == Faction::Sparta ? 1 : 2)];
}

bool Sim::withheld(bool weapon, int slot, Faction buyer) const {
    if (buyer == Faction::Thebes && smuggling()) return false;
    const uint8_t w = merchant_.withheld;
    if (weapon) return (w >> std::clamp(slot, 0, 2)) & 1;
    return (w >> (buyer == Faction::Sparta ? 3 : 4)) & 1;
}

// The counter took `paid`; the merchants keep their cut. It counts toward their Deed only if `deed`: what the Spartan
// spends on himself pays Corinth but earns it no glory (they did nothing for it).
void Sim::merchant_sale(int paid, KleosWhy why, bool deed) {
    for (Player& p : players_) {
        if (p.faction != Faction::Merchants) continue;
        const double cut = double(paid) * config_.merchants.cut_pct / 100.0 * lean_mult(p.index) * corinth_mult();
        p.bronze += cut;
        merchant_.earned += cut;
        if (deed) corinth_carry(cut, why);
    }
}

void Sim::tick_merchants(float dt) {
    merchant_.festival_rest = std::max(0.0f, merchant_.festival_rest - dt);
    if (merchant_.festival_left > 0) {
        merchant_.festival_left -= dt;
        if (merchant_.festival_left <= 0) {
            merchant_.festival_left = 0;
            merchant_.festival_rest = config_.merchants.festival_rest_s;
            emit({Event::Type::Festival, 2, 255, port_.pos, {}, merchant_.festival_load});
        }
    }
    if (!has_merchants()) return;
    const MerchantConfig& m = config_.merchants;
    int guards = 0;  // the counter that blunts a loot is the number of guards still standing
    for (const auto& [uid, gu] : units_)  // (a city's hired guard does not stand at the counter)
        guards += is_hired(gu.kind) && gu.hp > 0 && gu.owner < players_.size() && players_[gu.owner].faction == Faction::Merchants;
    merchant_.guards = guards;
    for (size_t i = 0; i < merchant_.ships.size();) {
        float& left = merchant_.ships[i].left;
        const bool shut_out = blockaded() && left <= std::max(dt, config_.merchants.ship_s * 0.15f);  // it waits offshore
        if ((stillness_left_ <= 0 || gods_spare_side(Faction::Merchants)) && !(decreed() && left <= dt) && !shut_out) left -= dt;  // becalmed, or held off the port by Athens' Decree
        if (left > 0) {
            ++i;
            continue;
        }
        const Ship ship = merchant_.ships[i];
        merchant_.ships.erase(merchant_.ships.begin() + long(i));
        const Import cargo = ship.cargo;
        const int share = std::clamp((port_.sold - ship.sailed_at) * m.ship_share, 0, m.ship_share_max);
        const int owed = ship.on_credit ? m.ship_cost : 0;
        const int held = ship.aboard;
        const int pay = m.ship_pay + share + held * m.ship_good_pay;
        ++merchant_.trips;
        for (const Player& p : players_)
            if (p.faction == Faction::Merchants) pact_progress(p.index, PactTask::Cargo, 5);
        if (cargo != Import::Silver && land_import(cargo)) continue;
        const bool lean = lean_left_ > 0 && !gods_spare_side(Faction::Merchants);
        const double profit = (double(pay) * (lean ? double(config_.gods.harvest_income_pct) / 100.0 : 1.0) - double(m.ship_cost) - double(held * m.goods_buy_silver)) * corinth_mult();
        const double over = std::max(0.0, profit - double(m.ship_profit_max));
        for (Player& p : players_)
            if (p.faction == Faction::Merchants) p.bronze += std::max(0.0, double(sale_pay(p.index, pay)) * double(lean_mult(p.index)) * corinth_mult() - owed - over);
        merchant_.earned += profit - over;
        corinth_carry(profit - over, "supply ship came in");
    }
    // The standing order: a free berth is filled as soon as it can be paid for (or on credit, with nothing at sea).
    if (merchant_.withheld & kStandingShips)
        for (const Player& p : players_)
            if (p.faction == Faction::Merchants) send_ship(p.index);
    // A Theban Trader at the shop buys what the warehouse holds.
    if (merchant_.warehouse > 0 && shop_.exists() && (!((merchant_.withheld >> 5) & 1) || smuggling()) && shop_.closed <= 0) {
        const int price = std::max(1, m.goods_sell_bronze * (smuggling() ? std::min(100, merchant_.price_pct[4]) : merchant_.price_pct[4]) / 100);
        for (auto& [id, u] : units_) {
            if (merchant_.warehouse <= 0) break;
            if (u.kind != UnitKind::Trader || u.hp <= 0 || u.cargo >= config_.trade.trader_cargo_cap || distance(u.pos, shop_.pos) > config_.trade.shop_reach) continue;
            Player& buyer = players_[u.owner];
            if (buyer.faction == Faction::Merchants) {  // a caravan of their own loads from the warehouse for nothing
                const int n = std::min(config_.trade.trader_cargo_cap - u.cargo, merchant_.warehouse);
                u.cargo += n;
                merchant_.warehouse -= n;
                continue;
            }
            const int n = std::min({config_.trade.trader_cargo_cap - u.cargo, merchant_.warehouse, int(buyer.bronze) / price});
            if (n <= 0) continue;
            buyer.bronze -= double(n) * price;
            u.cargo += n;
            u.grain = false;  // a mixed load is goods, not food
            merchant_.warehouse -= n;
            emit({Event::Type::GoodsSold, u.id, u.owner, shop_.pos, {}, -n * price});  // (a negative value: bought from the warehouse)
            const double profit = double(n) * std::max(0, price - m.goods_buy_silver);
            for (Player& p : players_)
                if (p.faction == Faction::Merchants) p.bronze += double(n) * price * corinth_mult();  // Bronze changes hands at par for Silver
            merchant_.earned += profit * corinth_mult();
            corinth_carry(profit * corinth_mult(), {"warehouse goods sold to a Trader", buyer.faction});
        }
    }
    const int k = int(merchant_.kleos_carry / std::max(1, m.silver_per_kleos));
    if (k > 0) {
        merchant_.kleos_carry -= double(k) * m.silver_per_kleos;
        add_kleos(Faction::Merchants, k, nullptr, KleosFrom::Trade);  // (each silver source is already on record)
    }
}

CommandResult Sim::send_ship(uint8_t player_index) {
    Player& p = players_[player_index];
    const MerchantConfig& m = config_.merchants;
    if (int(merchant_.ships.size()) >= m.max_ships) return CommandResult::QueueFull;
    // Never stuck: with no ship out and too little to fit one out, one sails on credit.
    const bool credit = p.bronze < m.ship_cost;
    if (credit && !merchant_.ships.empty()) return CommandResult::CannotAfford;
    if (!credit) p.bronze -= m.ship_cost;
    const int load = std::min(merchant_.warehouse, m.ship_hold);
    merchant_.warehouse -= load;
    merchant_.ships.push_back({new_id(), m.ship_s, Import::Silver, port_.sold, load, credit});
    return CommandResult::Ok;
}

CommandResult Sim::merchant_command(uint8_t player_index, const Command& c) {
    Player& p = players_[player_index];
    if (p.faction != Faction::Merchants) return CommandResult::NotAllowed;
    const MerchantConfig& m = config_.merchants;
    switch (MerchantAction(c.building)) {
        case MerchantAction::SetPrice: {
            const int group = int(std::lround(c.target.x)), pct = int(std::lround(c.target.y));
            if (!std::isfinite(c.target.x) || !std::isfinite(c.target.y) || group < 1 || group > 5 || pct < m.min_markup_pct || pct > m.max_markup_pct) return CommandResult::Invalid;
            if (group == 5 && pct != merchant_.price_pct[5])  // the cities are told: it is their money
                emit({Event::Type::HarbourFee, 0, player_index, port_.pos, {}, config_.athens.harbour_fee_pct * pct / 100});
            merchant_.price_pct[group] = pct;
            return CommandResult::Ok;
        }
        case MerchantAction::Withhold: {
            const int bit = int(std::lround(c.target.x));
            if (!std::isfinite(c.target.x) || bit < 0 || bit > 5) return CommandResult::Invalid;
            if (c.target.y >= 0.5f) merchant_.withheld = uint8_t(merchant_.withheld | (1u << bit));
            else merchant_.withheld = uint8_t(merchant_.withheld & ~(1u << bit));
            return CommandResult::Ok;
        }
        case MerchantAction::Ship: return send_ship(player_index);
        case MerchantAction::Standing:
            merchant_.withheld = uint8_t(merchant_.withheld ^ kStandingShips);
            return CommandResult::Ok;
        case MerchantAction::Import: {
            const int what = int(std::lround(c.target.x));
            if (!config_.economy.scarce || !std::isfinite(c.target.x) || what < 1 || what > 2) return CommandResult::Invalid;
            const Faction to = what == 1 ? Faction::Thebes : Faction::Athens;
            if (std::none_of(players_.begin(), players_.end(), [to](const Player& q) { return q.faction == to; })) return CommandResult::Invalid;
            if (int(merchant_.ships.size()) >= m.max_ships) return CommandResult::QueueFull;
            if (p.bronze < m.import_cost) return CommandResult::CannotAfford;
            p.bronze -= m.import_cost;
            merchant_.ships.push_back({new_id(), m.ship_s, Import(what), port_.sold, 0, false});
            return CommandResult::Ok;
        }
        case MerchantAction::Caravan: {
            int alive = 0;
            for (const auto& [id, u] : units_) alive += u.owner == player_index && u.hp > 0 && u.kind == UnitKind::Trader;
            if (alive >= m.max_caravans || !shop_.exists()) return CommandResult::QueueFull;
            if (p.bronze < m.caravan_cost) return CommandResult::CannotAfford;
            p.bronze -= m.caravan_cost;
            const uint32_t id = spawn_unit(player_index, UnitKind::Trader, shop_.pos + Vec2{3.0f, 0});
            emit({Event::Type::UnitSown, id, player_index, find_unit(id)->pos, {}, int(UnitKind::Trader)});  // the far views' horn
            pact_progress(player_index, PactTask::Raise);
            return CommandResult::Ok;
        }
        case MerchantAction::Guard: {
            const bool knife = c.target.x == 1.0f;
            const int cost = knife ? m.cutthroat_cost : m.guard_cost;
            if (merchant_.guards + int(returns_.size()) >= m.max_guards || !shop_.exists()) return CommandResult::Invalid;
            if (p.bronze < cost) return CommandResult::CannotAfford;
            p.bronze -= cost;
            // A real unit: the Merchants steer it like Thebes steer theirs.
            const UnitKind blade = knife ? UnitKind::Cutthroat : UnitKind::Guard;
            const uint32_t id = spawn_unit(player_index, blade, shop_.pos + Vec2{-3.0f, 0});
            emit({Event::Type::UnitSown, id, player_index, find_unit(id)->pos, {}, int(blade)});
            ++merchant_.guards;
            pact_progress(player_index, PactTask::Raise);
            return CommandResult::Ok;
        }
        case MerchantAction::Lend: {
            const int to = int(std::lround(c.target.x));
            if (!std::isfinite(c.target.x) || to < 1 || to > 2) return CommandResult::Invalid;
            return offer_loan(player_index, to == 1 ? Faction::Thebes : Faction::Athens);
        }
        case MerchantAction::Ore: return order_ore(player_index);
        case MerchantAction::Fire: return order_fire(player_index);
        case MerchantAction::SellBar: {
            const int to = int(std::lround(c.target.x));
            if (!std::isfinite(c.target.x) || to < 1 || to > 2) return CommandResult::Invalid;
            return sell_bar(player_index, to == 1 ? Faction::Thebes : Faction::Athens);
        }
        case MerchantAction::Festival:
            if (!athens_present()) return CommandResult::Invalid;  // the Grain it wants is Athenian
            if (blockaded()) return CommandResult::Invalid;
            if (merchant_.festival_left > 0 || merchant_.festival_rest > 0) return CommandResult::OnCooldown;
            if (p.bronze < festival_price()) return CommandResult::CannotAfford;
            p.bronze -= festival_price();
            ++merchant_.festivals;
            merchant_.festival_left = m.festival_s;
            merchant_.festival_load = 0;
            emit({Event::Type::Festival, 1, player_index, port_.pos, {}, int(m.festival_s)});
            return CommandResult::Ok;
    }
    return CommandResult::Invalid;
}

// An import comes in: the city takes what it has room for and Corinth is praised. False when nothing could be
// handed over, and the ship sells abroad like any other.
bool Sim::land_import(Import cargo) {
    const MerchantConfig& m = config_.merchants;
    const bool arms = cargo == Import::ArmsForThebes;
    for (uint8_t i = 0; i < players_.size(); ++i) {
        Player& q = players_[i];
        if (q.faction != (arms ? Faction::Thebes : Faction::Athens) || !trade_open(q.faction, Faction::Merchants)) continue;
        const int n = arms ? std::min(m.import_arms, config_.athens.theban_arms_cap - q.arms) : stack_timber(i, m.import_timber);
        if (n <= 0) return false;
        if (arms) q.arms += n;
        add_kleos(Faction::Merchants, m.import_kleos, {"import landed", faction_of(i)}, KleosFrom::Trade);
        emit({Event::Type::ImportLanded, uint32_t(cargo), i, port_.pos, {}, n});
        return true;
    }
    return false;
}

// A city's load (or a caravan's Grain) reaching the port during a festival: the seller is paid as much again, and Corinth
// gets the glory.
void Sim::festival_sale(Player& seller, int load) {
    if (merchant_.festival_left <= 0 || load <= 0) return;
    seller.bronze += double(load * config_.trade.port_bronze);
    const int per = std::max(1, config_.merchants.festival_load_per_kleos);
    const int before = merchant_.festival_load / per;
    if (blockaded()) return;  // the seller is still paid: Corinth is not there to be praised
    merchant_.festival_load += load;
    add_kleos(Faction::Merchants, merchant_.festival_load / per - before, {"festival: a load reached the port", seller.faction}, KleosFrom::Trade);
}

// A city with Silver to spare buys a blade from the Merchants: a guard of its own, outside the population cap.
CommandResult Sim::hire_guard(uint8_t player_index, bool knife) {
    Player& p = players_[player_index];
    const MerchantConfig& m = config_.merchants;
    if (!config_.economy.scarce || !has_merchants() || !trade_open(p.faction, Faction::Merchants)) return CommandResult::NotAllowed;
    const int cost = knife ? m.cutthroat_hire : m.hire_cost;
    if (hired_alive(player_index) >= m.hired_guards) return CommandResult::QueueFull;
    if (p.bronze < cost) return CommandResult::CannotAfford;
    p.bronze -= cost;
    for (Player& q : players_)
        if (q.faction == Faction::Merchants) q.bronze += cost * corinth_mult();
    merchant_.earned += cost / 2;  // (the other half is the hireling's wages: no Kleos in it)
    corinth_carry(cost / 2 * corinth_mult(), {"guard hired by a city", p.faction});
    const Vec2 home = map_->start(p.faction == Faction::Athens ? "athens" : "thebes");
    const uint32_t id = spawn_unit(player_index, knife ? UnitKind::Cutthroat : UnitKind::Guard, home + Vec2{4.0f, 6.0f});
    emit({Event::Type::GuardHired, id, player_index, home, {}, cost});
    return CommandResult::Ok;
}

int Sim::hired_alive(uint8_t player_index) const {
    int n = 0;
    for (const auto& [id, u] : units_) n += u.owner == player_index && u.hp > 0 && is_hired(u.kind);
    return n;
}

// A blade goes to whoever pays: a city buys one of the Merchants' own from under them, face to face. The silver is the
// hireling's, so Corinth sees none of it. Enemies of Corinth cannot bargain: they fight.
CommandResult Sim::poach_guard(uint8_t player_index, uint32_t unit) {
    Player& p = players_[player_index];
    const MerchantConfig& m = config_.merchants;
    if (!config_.economy.scarce || !has_merchants() || !trade_open(p.faction, Faction::Merchants)) return CommandResult::NotAllowed;
    Unit* u = find_unit(unit);
    if (!u || u->hp <= 0 || !is_hired(u->kind) || u->owner >= players_.size() || players_[u->owner].faction != Faction::Merchants) return CommandResult::Invalid;
    if (hired_alive(player_index) >= m.hired_guards) return CommandResult::QueueFull;
    bool near = false;
    for (const auto& [id, o] : units_) near |= o.owner == player_index && o.hp > 0 && distance(o.pos, u->pos) <= m.poach_reach;
    if (!near) return CommandResult::OutOfReach;
    const int cost = (u->kind == UnitKind::Cutthroat ? m.cutthroat_hire : m.hire_cost) + m.poach_premium;
    if (p.bronze < cost) return CommandResult::CannotAfford;
    p.bronze -= cost;
    u->owner = player_index;
    u->order = Unit::Order::Idle;
    u->target = 0, u->escort = 0, u->hunting = false, u->resume_attack_move = false;
    u->path.clear(), u->path_index = 0;
    emit({Event::Type::GuardHired, u->id, player_index, u->pos, {}, -cost});
    return CommandResult::Ok;
}

}  // namespace gorgo::game
