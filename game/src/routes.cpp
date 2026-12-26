// Trade routes: a city's Trader does what it was told and nothing else (docs/features/trade-routes.md). An order onto a
// place (a trade post, the port, the Exchange, a Farm, a Workshop, a Sawmill, home) makes a route between that place and
// its other end, which the Trader then runs until ordered otherwise. Merchants' caravans are sent the same way; they can
// also carry what the cities sell (Athenian Grain, Theban timber) and make double the profit at the port.
#include <algorithm>

#include "gorgo/game/sim.h"
#include "sim_tuning.h"

namespace gorgo::game {

namespace {
constexpr float kPlacePick = 5.0f;  // an order this near a place means that place
constexpr float kPortPick = 12.0f;  // ...the port from farther: its quay and piers are wide
constexpr int kBlockedTries = 3;    // walks that got no nearer before the place counts as cut off
}  // namespace

Sim::PlaceKind Sim::place_kind(uint8_t player, uint32_t id) const {
    if (!id) return PlaceKind::None;
    if (port_.exists() && id == port_.id) return PlaceKind::Port;
    if (shop_.exists() && id == shop_.id) return PlaceKind::Exchange;
    for (const TradePost& tp : posts_)
        if (tp.id == id) return PlaceKind::Post;
    if (shrines_.count(id))
        return players_[player].faction == Faction::Thebes || players_[player].faction == Faction::Athens || players_[player].faction == Faction::Merchants ? PlaceKind::Shrine : PlaceKind::None;
    if (const auto n = nodes_.find(id); n != nodes_.end())  // a mine means something to a Trader only while ore lies there
        return players_[player].faction == Faction::Thebes && n->second.ore ? PlaceKind::Mine : PlaceKind::None;
    const auto it = buildings_.find(id);
    if (it == buildings_.end() || it->second.hp <= 0 || it->second.build_left > 0 || it->second.owner >= players_.size()) return PlaceKind::None;
    const Building& b = it->second;
    if (b.kind == BuildingKind::Craftsman)
        return players_[player].faction == Faction::Thebes || players_[player].faction == Faction::Merchants ? PlaceKind::Craftsman : PlaceKind::None;
    const Faction mine = players_[player].faction, theirs = players_[b.owner].faction;
    if (b.kind == BuildingKind::Forge)  // Corinth bring it the fire, its own Traders the ore
        return theirs == Faction::Thebes && (mine == Faction::Merchants || it->second.owner == player) ? PlaceKind::Forge : PlaceKind::None;
    if (mine == Faction::Thebes) {
        if (b.kind == BuildingKind::Farm && theirs == Faction::Athens) return PlaceKind::Farm;
        if (b.kind == BuildingKind::ToothField && b.owner == player) return PlaceKind::Home;
        if (b.kind == BuildingKind::Sawmill && b.owner == player) return PlaceKind::Sawmill;  // spare wood, sold to Athens
        if (b.kind == BuildingKind::Workshop && theirs == Faction::Athens) return PlaceKind::Workshop;
    } else if (mine == Faction::Athens) {
        if (b.kind == BuildingKind::Farm && b.owner == player) return PlaceKind::Farm;
        if (b.kind == BuildingKind::Workshop && b.owner == player) return PlaceKind::Workshop;
        if (b.kind == BuildingKind::Sawmill && theirs == Faction::Thebes) return PlaceKind::Sawmill;
    } else if (mine == Faction::Merchants) {
        if (b.kind == BuildingKind::Farm && theirs == Faction::Athens) return PlaceKind::Farm;
        if (b.kind == BuildingKind::Sawmill && theirs == Faction::Thebes) return PlaceKind::Sawmill;
    }
    return PlaceKind::None;
}

Vec2 Sim::place_pos(uint32_t id) const {
    if (id == port_.id) return port_.pos;
    if (id == shop_.id) return shop_.pos;
    for (const TradePost& tp : posts_)
        if (tp.id == id) return tp.pos;
    if (const auto s = shrines_.find(id); s != shrines_.end()) return s->second.pos;
    if (const auto n = nodes_.find(id); n != nodes_.end()) return n->second.pos;
    const auto it = buildings_.find(id);
    return it != buildings_.end() ? it->second.pos : Vec2{};
}

// Closed to this Trader: the owner is an enemy, or (a Theban Sawmill) Thebes will not sell this side timber.
bool Sim::place_closed(uint8_t player, uint32_t id) const {
    const PlaceKind k = place_kind(player, id);
    if (k == PlaceKind::None) return true;
    if (k == PlaceKind::Farm || k == PlaceKind::Sawmill || k == PlaceKind::Workshop || k == PlaceKind::Craftsman || k == PlaceKind::Forge) {
        const Faction mine = players_[player].faction, theirs = players_[buildings_.at(id).owner].faction;
        return mine != theirs && (!trade_open(mine, theirs) || (k == PlaceKind::Sawmill && theirs == Faction::Thebes && timber_refused(mine)));
    }
    return false;
}

// The nearest usable place of this kind, or 0.
uint32_t Sim::nearest_place(uint8_t player, PlaceKind kind, Vec2 from, uint32_t not_a, uint32_t not_b) const {
    uint32_t best = 0;
    float best_d = 0;
    auto consider = [&](uint32_t id, Vec2 at) {
        if (id == not_a || id == not_b || place_kind(player, id) != kind || place_closed(player, id)) return;
        const float d = distance(from, at);
        if (!best || d < best_d) best = id, best_d = d;
    };
    if (port_.exists()) consider(port_.id, port_.pos);
    if (shop_.exists()) consider(shop_.id, shop_.pos);
    for (const TradePost& tp : posts_) consider(tp.id, tp.pos);
    for (const auto& [id, b] : buildings_) consider(id, b.pos);
    return best;
}

uint32_t Sim::place_at(uint8_t player, Vec2 at) const {
    uint32_t best = 0;
    float best_d = 0;
    auto consider = [&](uint32_t id, Vec2 p, float reach) {
        const float d = distance(at, p);
        if (d <= reach && place_kind(player, id) != PlaceKind::None && (!best || d < best_d)) best = id, best_d = d;
    };
    if (port_.exists()) {
        consider(port_.id, port_.pos, kPortPick);
        if (map_->on_dock(at)) consider(port_.id, port_.pos, 1e9f);  // anywhere along the dock is the port
    }
    if (shop_.exists()) consider(shop_.id, shop_.pos, config_.trade.shop_reach);
    for (const TradePost& tp : posts_) consider(tp.id, tp.pos, kPlacePick);
    for (const auto& [id, b] : buildings_) consider(id, b.pos, kPlacePick);
    for (const auto& [id, n] : nodes_) consider(id, n.pos, kPlacePick);
    for (const auto& [id, s] : shrines_) consider(id, s.pos, kPlacePick);
    return best;
}

// The other end of a route from one click: goods go to the port, a sink is fed from the nearest source.
uint32_t Sim::other_end(uint8_t player, uint32_t place) const {
    const bool athens = players_[player].faction == Faction::Athens;
    const Vec2 at = place_pos(place);
    auto near_of = [&](PlaceKind k) { return nearest_place(player, k, at); };
    switch (place_kind(player, place)) {
        case PlaceKind::Post:
        case PlaceKind::Exchange: return port_.id;
        case PlaceKind::Farm: return athens ? kForgeOrPort : port_.id;
        case PlaceKind::Port:
            if (players_[player].faction == Faction::Merchants) {  // the cities' goods first
                if (const uint32_t farm = near_of(PlaceKind::Farm); farm && !place_closed(player, farm)) return farm;
                if (const uint32_t mill = near_of(PlaceKind::Sawmill); mill && !place_closed(player, mill)) return mill;
            }
            if (const uint32_t farm = near_of(PlaceKind::Farm); athens && farm) return farm;
            return near_of(PlaceKind::Post);
        case PlaceKind::Home: return near_of(PlaceKind::Farm);
        case PlaceKind::Workshop: return near_of(players_[player].faction == Faction::Thebes ? PlaceKind::Sawmill : PlaceKind::Farm);
        case PlaceKind::Sawmill: return players_[player].faction == Faction::Merchants ? port_.id : near_of(PlaceKind::Workshop);
        case PlaceKind::Shrine:  // where the offering is fetched from (Corinth's silver: the walk from their counter)
            return players_[player].faction == Faction::Merchants ? shop_.id : near_of(athens ? PlaceKind::Farm : PlaceKind::Sawmill);
        default: return 0;
    }
}

// The order itself. `second` (Shift) keeps the first end and sets the other.
void Sim::set_route(Unit& u, uint32_t place, bool second) {
    // The Craftsman, the Theban forge or a mine with raw ore in it means the ore run for a Trader, and a forge means the
    // fire run for a caravan: the one order covers both ends. An ore from a mine goes to the forge if Thebes have one.
    const PlaceKind k = place_kind(u.owner, place);
    const bool caravan = players_[u.owner].faction == Faction::Merchants;
    if (k == PlaceKind::Craftsman || k == PlaceKind::Mine || k == PlaceKind::Forge) {
        const uint32_t forge = caravan ? 0 : forge_of_thebes();
        const uint32_t shop = k != PlaceKind::Mine ? place : forge && buildings_.at(forge).owner == u.owner ? forge : craftsman();
        const bool open = shop && !place_closed(u.owner, shop);
        u.route[0] = open ? shop : 0;
        u.route[1] = !open ? 0 : k == PlaceKind::Forge && caravan ? kFireRun : kOreRun;
        u.kinds[0] = u.kinds[1] = 0;
        u.leg = 0, u.blocked = 0, u.tried = 0, u.road_from = 0;
        return;
    }
    if (second && (u.route[1] == kOreRun || u.route[1] == kFireRun)) second = false;
    if (second && place && u.route[0] && u.route[0] != place) {
        u.route[1] = place;
    } else {
        u.route[0] = place;
        u.route[1] = place ? other_end(u.owner, place) : 0;
    }
    u.leg = second && place && u.route[1] == place ? 1 : 0;
    // An offering is fetched before it is carried: a Trader with nothing for the shrine goes to the source first.
    for (int i = 0; i < 2; ++i)
        if (u.route[1] && place_kind(u.owner, u.route[i]) == PlaceKind::Shrine) {
            const Faction f = players_[u.owner].faction;
            const bool laden = f == Faction::Thebes ? u.timber >= offering_cost(u.owner) : f != Faction::Athens || (u.grain && u.cargo >= offering_cost(u.owner));
            if (!laden) u.leg = uint8_t(1 - i);
        }
    for (int i = 0; i < 2; ++i) u.kinds[i] = uint8_t(place_kind(u.owner, u.route[i]));
    u.blocked = 0, u.tried = 0, u.road_from = 0, u.loading = 0;
}

bool Sim::on_road(const Unit& u) const {
    if (!u.route[0] || !u.route[1] || u.route[0] == u.route[1]) return false;
    const PlaceKind a = place_kind(u.owner, u.route[0]), b = place_kind(u.owner, u.route[1]);
    return (a == PlaceKind::Post && (b == PlaceKind::Post || b == PlaceKind::Exchange)) || (a == PlaceKind::Exchange && b == PlaceKind::Post);
}

// Paid on arrival only, and only for having come from the other end: a Trader killed on the way earns nothing.
void Sim::pay_road(Unit& u, uint32_t here) {
    const TradeConfig& t = config_.trade;
    const uint32_t from = u.road_from;
    u.road_from = here;
    if (from != u.route[1 - u.leg]) return;
    int ahead = 0;
    for (const auto& [id, o] : units_) ahead += id < u.id && o.owner == u.owner && o.kind == UnitKind::Trader && o.hp > 0 && on_road(o);
    if (ahead >= t.road_traders) return;
    const bool exchange = place_kind(u.owner, from) == PlaceKind::Exchange || place_kind(u.owner, here) == PlaceKind::Exchange;
    const int silver = int(distance(place_pos(from), place_pos(here)) / std::max(1.0f, exchange ? t.road_exchange_m : t.road_post_m));
    if (silver <= 0) return;
    players_[u.owner].bronze += double(silver);
    emit({Event::Type::PortSale, u.id, u.owner, place_pos(here), {}, silver});  // (the same "silver came in" as a sale)
}

// Another market for an end of the route that is gone, closed or cut off.
uint32_t Sim::substitute(const Unit& u, uint32_t lost, PlaceKind kind) const {
    const uint32_t other = u.route[1 - u.leg];
    if (const uint32_t same = nearest_place(u.owner, kind, u.pos, lost, other)) return same;
    switch (kind) {
        case PlaceKind::Workshop:
            if (players_[u.owner].faction == Faction::Thebes) return 0;  // its wood is no good anywhere else
            [[fallthrough]];
        case PlaceKind::Home: return other == port_.id || lost == port_.id ? 0 : port_.id;
        case PlaceKind::Port:
        case PlaceKind::Exchange:
        case PlaceKind::Farm: return players_[u.owner].faction != Faction::Athens || kind != PlaceKind::Farm ? nearest_place(u.owner, PlaceKind::Post, u.pos, lost, other) : 0;
        default: return 0;
    }
}

// What a post pays for goods brought from elsewhere: the further they came against the run to the port, the nearer the port's price.
int Sim::post_price(uint32_t from, Vec2 here) const {
    const TradeConfig& t = config_.trade;
    if (!from) return t.post_buy_price;
    const Vec2 a = place_pos(from);
    const float share = std::min(1.0f, distance(a, here) / std::max(1.0f, distance(a, port_.pos)));
    return t.post_buy_price + int(float(t.port_bronze - t.post_buy_price) * share);
}

// Trades at the place the Trader is standing at. True once it has nothing more to do there.
bool Sim::trade_at(Unit& u, uint32_t id) {
    const AthensConfig& a = config_.athens;
    const TradeConfig& t = config_.trade;
    Player& owner = players_[u.owner];
    const bool athens = owner.faction == Faction::Athens, caravan = owner.faction == Faction::Merchants;
    const int room = std::max(0, t.trader_cargo_cap - u.cargo);
    const bool offering = place_kind(u.owner, u.route[1 - u.leg]) == PlaceKind::Shrine;  // this end fetches for a shrine
    switch (place_kind(u.owner, id)) {
        case PlaceKind::Shrine: return make_offering(u, id);
        case PlaceKind::Port: {
            const int load = u.cargo + (caravan ? u.timber : 0);
            if (load <= 0) return true;
            if (world_event_active(WorldEventKind::SeaStorm)) return false;  // the port is shut: wait out the storm
            if (caravan && blockaded()) return false;  // it waits for the port to be cleared
            if (caravan && decreed()) {  // turned away: it waits for the Decree to lapse
                if (!u.turned_away)
                    for (Player& p : players_)
                        if (p.faction == Faction::Athens) p.doctrine_tally += 1;
                u.turned_away = true;
                return false;
            }
            if (caravan) u.turned_away = false;
            if (caravan) {  // Corinth's own caravan: no fee, double the margin, and the margin counts toward their Deed
                const int margin = std::max(0, t.port_bronze - t.post_buy_price);
                const int pay = sale_pay(u.owner, load * (t.port_bronze + margin) * sale_pct() / 100);
                owner.bronze += double(pay) * corinth_mult();
                if (u.grain) festival_sale(owner, u.cargo);
                merchant_.earned += double(load * margin * 2) * corinth_mult();
                corinth_carry(double(load * margin * 2) * corinth_mult(), u.grain ? "Corinth caravan sold Grain at the port" : "Corinth caravan sold goods at the port");
                port_.sold += load;
                pact_progress(u.owner, PactTask::Cargo, float(load));
                u.cargo = 0, u.timber = 0, u.grain = false, u.from = 0;
                emit({Event::Type::PortSale, u.id, u.owner, port_.pos, {}, pay});
                return true;
            }
            const int got = city_port_sale(u.owner, u.cargo, u.grain);
            pact_progress(u.owner, PactTask::Cargo, float(u.cargo));
            u.cargo = 0, u.grain = false, u.from = 0;
            emit({Event::Type::PortSale, u.id, u.owner, port_.pos, {}, got});
            return true;
        }
        case PlaceKind::Post: {
            TradePost* post = nullptr;
            for (TradePost& tp : posts_)
                if (tp.id == id) post = &tp;
            bool sold = false;
            if (u.cargo > 0 && u.from != id) {
                const int pay = sale_pay(u.owner, u.cargo * post_price(u.from, post->pos) * sale_pct() / 100);
                const int got = caravan ? int(pay * corinth_mult()) : harbour_fee(pay, owner.faction);
                owner.bronze += double(got);
                if (!caravan) monopoly_cut(u.owner, got), repay_from_sale(u.owner, got);
                pact_progress(u.owner, PactTask::Cargo, float(u.cargo));
                u.cargo = 0, u.grain = false, u.from = 0;
                sold = true;
                emit({Event::Type::PortSale, u.id, u.owner, post->pos, {}, got});
            }
            // On the Exchange road it buys nothing here: what a post sells it cannot be sold back there.
            const bool to_exchange = place_kind(u.owner, u.route[1 - u.leg]) == PlaceKind::Exchange;
            const int n = to_exchange ? 0 : std::min({post->stock, std::max(0, t.trader_cargo_cap - u.cargo), int(owner.bronze) / std::max(1, t.post_buy_price)});
            if (n > 0) {
                owner.bronze -= double(n) * t.post_buy_price;
                post->stock -= n;
                u.cargo += n;
                u.grain = false, u.from = id;
            }
            return sold || u.cargo > 0;
        }
        case PlaceKind::Exchange:  // tick_merchants loads any Trader standing here
            if (u.cargo > 0 && !u.from) u.from = id;
            return offering || u.cargo > 0;
        case PlaceKind::Farm: {
            if (offering && athens) {  // exactly the offering, topped up from what is already aboard
                Building& field = buildings_.at(id);
                const int need = offering_cost(u.owner) - (u.grain ? u.cargo : 0);
                if (need <= 0) return true;
                if (u.cargo > 0 && !u.grain) {  // other goods cannot ride with the Grain: they are sold back at what a post asks
                    owner.bronze += double(u.cargo * t.post_buy_price);
                    u.cargo = 0, u.from = 0;
                    return false;
                }
                if (field.stock < need || room < need) return false;
                field.stock -= need;
                u.cargo += need, u.grain = true, u.from = id;
                return true;
            }
            if (u.cargo > 0) return true;
            Building& farm = buildings_.at(id);
            if (athens) {
                const bool forge = place_kind(u.owner, u.route[1]) == PlaceKind::Workshop || (u.route[1] == kForgeOrPort && forge_wants(u.owner));
                if (farm.stock <= 0 || (!forge && farm.stock < a.port_load)) return false;  // the port is a long walk: a proper load
                const int n = std::min(farm.stock, room);
                farm.stock -= n;
                u.cargo = n;
            } else {
                const int n = std::min({farm.stock, room, int(owner.bronze) / std::max(1, a.farm_price)});
                if (n <= 0) return false;
                owner.bronze -= double(n) * a.farm_price;
                players_[farm.owner].bronze += double(n) * a.farm_price;
                repay_from_sale(farm.owner, n * a.farm_price);
                farm.stock -= n;
                u.cargo = n;
                athens_sale(n, 0);
                if (!caravan) pact_delivery(PactKind::Grain, n);  // the cities' pacts are between the two of them
                emit({Event::Type::GrainSold, farm.id, farm.owner, farm.pos, {}, n * a.farm_price});
            }
            u.grain = true, u.from = id;
            return true;
        }
        case PlaceKind::Workshop: {
            Building& wk = buildings_.at(id);
            if (owner.faction == Faction::Thebes) {  // Athens pay for the wood: only up to what they want stacked, and never their last Silver
                Player& buyer = players_[wk.owner];
                const int n = std::min({u.timber, a.timber_wanted - wk.timber, (int(buyer.bronze) - a.timber_silver_kept) / std::max(1, a.timber_price)});
                if (u.timber <= 0) return true;
                if (n <= 0) return false;
                buyer.bronze -= double(n * a.timber_price);
                owner.bronze += double(n * a.timber_price);
                repay_from_sale(u.owner, n * a.timber_price);
                wk.timber += n, u.timber -= n;
                pact_delivery(PactKind::Timber, n);
                pact_progress(u.owner, PactTask::Cargo, float(n));
                emit({Event::Type::TimberSold, wk.id, u.owner, wk.pos, {}, n * a.timber_price});
                return u.timber <= 0;
            }
            if (const int n = std::min(u.timber, tuning::kTimberStack - wk.timber); n > 0) wk.timber += n, u.timber -= n, pact_progress(u.owner, PactTask::Cargo, float(n));
            if (u.cargo <= 0 || !u.grain) return true;
            const int n = std::min(u.cargo, a.workshop_grain_cap - wk.input);
            if (n <= 0 || wk.stock >= a.arms_cap) return false;
            wk.input += n;
            u.cargo -= n;
            pact_progress(u.owner, PactTask::Cargo, float(n));
            emit({Event::Type::GrainDelivered, u.id, u.owner, wk.pos, {}, n});
            return u.cargo <= 0;
        }
        case PlaceKind::Sawmill: {
            Building& mill = buildings_.at(id);
            if (offering && mill.owner == u.owner) {
                const int need = offering_cost(u.owner) - u.timber;
                if (need <= 0) return true;
                if (int(owner.wood) < need) return false;
                owner.wood -= need;
                u.timber += need;
                return true;
            }
            if (u.timber > 0) return true;
            if (mill.owner == u.owner) {  // our own wood, to carry to Athens (none while they have no Workshop to take it)
                // (only for a Workshop: wood taken anywhere else would ride on the cart for good)
                if (u.route[1] && PlaceKind(u.kinds[u.leg ^ 1]) != PlaceKind::Workshop) return true;
                const int n = u.route[1] ? std::min(a.timber_load, int(owner.wood) - a.timber_reserve) : 0;
                if (n <= 0) return false;
                owner.wood -= n;
                u.timber = n;
                return true;
            }
            Player& seller = players_[mill.owner];
            const int n = std::min({caravan ? t.trader_cargo_cap - u.cargo : a.timber_load, int(seller.wood) - a.timber_reserve, int(owner.bronze) / std::max(1, a.timber_price)});
            if (n <= 0) return false;
            seller.wood -= n;
            seller.bronze += double(n * a.timber_price);
            repay_from_sale(mill.owner, n * a.timber_price);
            owner.bronze -= double(n * a.timber_price);
            u.timber = n;
            if (!caravan) pact_delivery(PactKind::Timber, n);
            emit({Event::Type::TimberSold, mill.id, mill.owner, mill.pos, {}, n * a.timber_price});
            return true;
        }
        case PlaceKind::Home: {
            if (u.cargo <= 0 || !u.grain) return true;
            if (owner.fed_left > a.ration_cap_s - a.ration_s_per_grain) return false;  // the city is still full
            pact_progress(u.owner, PactTask::Cargo, float(u.cargo));
            owner.fed_left = std::min(a.ration_cap_s, owner.fed_left + float(u.cargo) * a.ration_s_per_grain);
            u.cargo = 0, u.grain = false, u.from = 0;
            emit({Event::Type::RationsIn, id, u.owner, place_pos(id), {}, int(owner.fed_left)});
            return true;
        }
        default: return true;
    }
}

// A Workshop of this player with room for Grain, the nearest to `from` (none while the market comes first).
uint32_t Sim::hungry_forge(uint8_t player, Vec2 from) const {
    const AthensConfig& a = config_.athens;
    if (players_[player].market_first) return 0;
    uint32_t best = 0;
    for (const auto& [id, b] : buildings_)
        if (b.kind == BuildingKind::Workshop && b.owner == player && b.hp > 0 && b.build_left <= 0 && b.input < a.workshop_grain_cap && b.stock < a.arms_cap &&
            (!best || distance(from, b.pos) < distance(from, buildings_.at(best).pos)))
            best = id;
    return best;
}

bool Sim::forge_wants(uint8_t player) const { return hungry_forge(player, {}) != 0; }

void Sim::run_route(Unit& u) {
    if (!u.route[0]) return;
    if (u.route[1] == kOreRun) return run_ore(u);
    if (u.route[1] == kFireRun) return run_fire(u);
    if (!u.route[1]) {
        u.leg = 0;
        // A Theban Trader at its Sawmill waits for Athens to have a Workshop, then carries to it.
        if (PlaceKind(u.kinds[0]) == PlaceKind::Sawmill && players_[u.owner].faction == Faction::Thebes)
            if ((u.route[1] = other_end(u.owner, u.route[0]))) u.kinds[1] = uint8_t(PlaceKind::Workshop);
    }
    uint32_t stop = u.route[u.leg];
    if (stop == kForgeOrPort) {  // an Athenian Farm run: the forge while it has room, the rest to the port
        const uint32_t forge = u.grain && u.cargo > 0 ? hungry_forge(u.owner, u.pos) : 0;
        stop = forge ? forge : port_.id;
    } else {
        const PlaceKind kind = PlaceKind(u.kinds[u.leg]);
        if (place_closed(u.owner, stop)) {
            const uint32_t next = substitute(u, stop, kind);
            if (!next) {  // no other market: it waits for orders
                u.route[0] = u.route[1] = 0;
                return;
            }
            u.route[u.leg] = next;
            u.kinds[u.leg] = uint8_t(place_kind(u.owner, next));
            return;
        }
    }
    const Vec2 at = place_pos(stop);
    // (A Theban Grain load goes home to be eaten while the city asks for it, wherever it was bound.)
    if (u.cargo > 0 && u.grain && stop == port_.id && players_[u.owner].faction == Faction::Thebes && bring_rations(u)) {
        if (u.cargo <= 0) u.leg = 0;
        return;
    }
    const PlaceKind kind = place_kind(u.owner, stop);
    const float reach = kind == PlaceKind::Port       ? config_.trade.port_reach
                        : kind == PlaceKind::Post     ? config_.trade.post_reach
                        : kind == PlaceKind::Exchange ? config_.trade.shop_reach
                        : kind == PlaceKind::Shrine   ? config_.trade.shrine_radius
                                                      : config_.athens.reach;
    const float d = distance(u.pos, at);
    if (d > reach) {
        u.blocked = d < u.tried - 2.0f ? 0 : u.blocked + 1;
        u.tried = d;
        if (u.blocked > kBlockedTries && u.route[u.leg] != kForgeOrPort) {  // cut off: find another market
            const uint32_t next = substitute(u, stop, kind);
            u.blocked = 0;
            if (!next) u.route[0] = u.route[1] = 0;
            else u.route[u.leg] = next, u.kinds[u.leg] = uint8_t(place_kind(u.owner, next));
            return;
        }
        u.order = Unit::Order::Move, u.goal = at, u.path.clear(), u.repath_in = 0;
        return;
    }
    u.blocked = 0, u.tried = 0;
    const bool road = on_road(u);  // a road pays for the walking: it never waits at an end for goods
    const bool done = trade_at(u, stop);
    if (road) pay_road(u, stop);
    if ((road || done) && u.route[1]) {
        u.leg = uint8_t(1 - u.leg);
        if (u.chariot) u.loading = config_.merchants.chariot_load_s;  // the one time it is easy to catch
    }
}

}  // namespace gorgo::game
