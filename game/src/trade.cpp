// The Sim's seasons, Shrines and shop. See trade.h.
#include <algorithm>
#include <cmath>

#include "gorgo/game/sim.h"

namespace gorgo::game {

namespace {
const ItemInfo kItems[] = {
    {Item::HeroHp, Faction::Sparta, 5, {40, 70, 110, 170, 250}, {1, 1, 2, 3, 4}, "Linothorax"},
    {Item::JavelinDamage, Faction::Sparta, 5, {50, 80, 120, 180, 260}, {1, 1, 2, 3, 4}, "Whetted bronze"},
    {Item::JavelinSpeed, Faction::Sparta, 5, {40, 70, 110, 170, 250}, {1, 1, 2, 3, 4}, "Leather grip"},
    {Item::Armor, Faction::Sparta, 4, {60, 100, 160, 240, 0}, {1, 2, 3, 4, 0}, "Bronze greaves"},
    {Item::Regen, Faction::Sparta, 3, {70, 120, 190, 0, 0}, {1, 2, 3, 0, 0}, "Healing salve"},
    {Item::BashPower, Faction::Sparta, 3, {50, 90, 150, 0, 0}, {1, 2, 3, 0, 0}, "Ram shield"},
    {Item::Spoils, Faction::Sparta, 3, {60, 110, 180, 0, 0}, {2, 3, 4, 0, 0}, "Merchant's eye"},
    {Item::Respawn, Faction::Sparta, 3, {50, 90, 150, 0, 0}, {1, 2, 3, 0, 0}, "Hearth vow"},
    {Item::JavelinRange, Faction::Sparta, 3, {50, 90, 150, 0, 0}, {1, 2, 3, 0, 0}, "Long cord"},
    {Item::ShieldwallDrill, Faction::Thebes, 1, {150, 0, 0, 0, 0}, {1, 0, 0, 0, 0}, "Barracks blueprint"},
    {Item::BruteDrill, Faction::Thebes, 1, {250, 0, 0, 0, 0}, {1, 0, 0, 0, 0}, "Pit blueprint"},
    {Item::ForcedMarch, Faction::Thebes, 3, {120, 180, 260, 0, 0}, {1, 1, 2, 0, 0}, "Forced march"},
    {Item::BronzePlates, Faction::Thebes, 3, {150, 220, 300, 0, 0}, {1, 1, 2, 0, 0}, "Bronze plates"},
};
}  // namespace

const ItemInfo* item_info(uint32_t id) {
    for (const ItemInfo& i : kItems)
        if (uint32_t(i.id) == id) return &i;
    return nullptr;
}

int Sim::season() const {
    const float elapsed = std::max(0.0f, config_.match_seconds - seconds_left_);
    return 1 + int(elapsed / std::max(1.0f, config_.trade.season_seconds));
}

bool Sim::in_buildup() const { return season() <= config_.trade.buildup_seasons; }

int Sim::upgrade_level(uint8_t player, Item item) const {
    return player < players_.size() ? players_[player].upgrades[size_t(item)] : 0;
}

bool Sim::unit_unlocked(uint8_t player, UnitKind kind) const {
    if (player < players_.size() && players_[player].faction == Faction::Athens) return true;  // no build-up for them: trade is their pace
    if (kind == UnitKind::Trader) return true;
    if (kind != UnitKind::Shieldwall && kind != UnitKind::Brute && kind != UnitKind::Slinger && kind != UnitKind::Drummer && kind != UnitKind::Ballista) return true;
    if (!in_buildup()) return true;
    if (config_.economy.tiered && (kind == UnitKind::Shieldwall || kind == UnitKind::Brute)) return true;  // the Barracks and the Pit are the gate
    if (kind == UnitKind::Slinger || kind == UnitKind::Drummer || kind == UnitKind::Ballista) return false;  // the new troops arrive when the build-up ends (guess)
    return upgrade_level(player, kind == UnitKind::Shieldwall ? Item::ShieldwallDrill : Item::BruteDrill) > 0;
}

int Sim::hero_max_hp(uint8_t player) const {
    int hp = kHeroBaseHp + config_.trade.hero_hp_per_level * upgrade_level(player, Item::HeroHp);
    hp = hp * (100 + boon(player, PactBoon::Health)) / 100;
    return hp;
}
int Sim::javelin_damage(uint8_t player) const {
    const int d = kJavelinBaseDamage + config_.trade.javelin_damage_per_level * upgrade_level(player, Item::JavelinDamage);
    return d * (100 + boon(player, PactBoon::Damage)) / 100;
}
float Sim::javelin_period(uint8_t player) const {
    const int cut = std::min(60, config_.trade.javelin_cooldown_cut_pct * upgrade_level(player, Item::JavelinSpeed));
    return kJavelinPeriod * float(100 - cut) / 100.0f;
}
float Sim::unit_speed_mult(uint8_t player) const {
    if (player < players_.size() && players_[player].faction == Faction::Merchants) return 0.01f * config_.trade.caravan_speed_pct * 0.01f * float(100 + boon(player, PactBoon::March));  // caravans plod
    return 0.01f * float(100 + boon(player, PactBoon::March)) * (1.0f + 0.01f * float(config_.trade.unit_speed_pct_per_level * upgrade_level(player, Item::ForcedMarch))) * (doctrine_of(player) == 3 ? float(config_.doctrine.hounds_speed_pct) / 100.0f : 1.0f);
}
int Sim::unit_hp_bonus(uint8_t player, UnitKind kind) const {
    const int banner = kind != UnitKind::Worker && kind != UnitKind::Trader ? boon(player, PactBoon::SoldierHealth) : 0;
    return stats_of(kind).hp * (config_.trade.unit_hp_pct_per_level * upgrade_level(player, Item::BronzePlates) + banner) / 100;
}

float Sim::javelin_range(uint8_t player) const { return kJavelinBaseRange + config_.trade.range_per_level * float(upgrade_level(player, Item::JavelinRange)); }
int Sim::armor_pct(uint8_t player) const {
    return std::min(80, config_.trade.armor_pct_per_level * upgrade_level(player, Item::Armor) + boon(player, PactBoon::Armour));
}
float Sim::regen_per_s(uint8_t player) const {
    return config_.trade.regen_per_level * float(upgrade_level(player, Item::Regen)) + (config_.economy.scarce ? config_.economy.scarce_hero_regen : 0.0f);
}
int Sim::bash_damage(uint8_t player) const { return kBashBaseDamage * (100 + config_.trade.bash_pct_per_level * upgrade_level(player, Item::BashPower)) / 100; }
float Sim::respawn_mult(uint8_t player) const { return float(100 - std::min(80, config_.trade.respawn_cut_pct_per_level * upgrade_level(player, Item::Respawn))) / 100.0f; }
// Drachma earned by a Spartan, with Merchant's eye applied.
double Sim::spartan_income(uint8_t player, int base) const { return double(base) * (100 + config_.trade.spoils_pct_per_level * upgrade_level(player, Item::Spoils)) / 100.0 * lean_mult(player); }
int Sim::standing_pct(uint8_t player) const {
    if (player >= players_.size()) return 0;
    return std::min(config_.trade.standing_max_pct, int(players_[player].spent / std::max(1, config_.trade.standing_spend_per_pct)));
}
int Sim::item_price(uint8_t player, const ItemInfo& item, int level) const {
    const int fever = market_left_ > 0 && !gods_spare(player) ? 100 + config_.gods.market_price_pct : 100;  // Market fever
    return std::max(1, int(int64_t(config_.economy.scarce && item.buyer == Faction::Thebes ? std::max(1, item.cost[level] / 12) : item.cost[level]) * (100 - standing_pct(player)) * fever * markup_pct(false, item.buyer) / 1000000));
}

Sim::ShopPrices Sim::shop_prices() const {
    const auto fever = [&](Faction f) { return market_left_ > 0 && !gods_spare_side(f) ? 100 + config_.gods.market_price_pct : 100; };
    ShopPrices out;
    out.sparta_pct = fever(Faction::Sparta) * markup_pct(false, Faction::Sparta) / 100;
    out.thebes_pct = fever(Faction::Thebes) * markup_pct(false, Faction::Thebes) / 100;
    out.weapon_pct = markup_pct(true, Faction::Sparta);
    for (int slot = 0; slot < kWeaponOffers; ++slot)
        if (withheld(true, slot, Faction::Sparta)) out.withheld |= uint8_t(1u << slot);
    if (withheld(false, 0, Faction::Sparta)) out.withheld |= 8;
    if (withheld(false, 0, Faction::Thebes)) out.withheld |= 16;
    return out;
}

bool Sim::shop_open() const { return shop_.exists() && shop_.closed <= 0; }

// Shrines and the shop stand where the map says, or at fixed fractions of the map: shrines on the Spartan's half, the
// shop on the middle line near the chokepoint (guess: the contested ground, so the Thebes caravan has to cross it).
void Sim::init_trade() {
    const TradeConfig& t = config_.trade;
    // Where the config names no spots, a map that does (a generated one) is followed.
    const auto marked = [this](const char* type, int count) {
        std::vector<Vec2> out;
        for (const Feature* f : map_->features_of(type))
            if (int(out.size()) < count) out.push_back(map_->tile_center(f->tx, f->ty));
        return out;
    };
    std::vector<Vec2> spots = t.shrine_spots;
    if (spots.empty()) spots = marked("shrine", t.shrine_count);
    if (spots.empty()) {
        const float w = map_->world_width(), h = map_->world_height();
        const Vec2 frac[] = {{0.25f, 0.72f}, {0.75f, 0.72f}, {0.5f, 0.62f}, {0.2f, 0.45f}, {0.8f, 0.45f}, {0.5f, 0.85f}, {0.35f, 0.55f}, {0.65f, 0.55f}};
        for (int i = 0; i < t.shrine_count && i < 8; ++i) spots.push_back({frac[i].x * w, frac[i].y * h});
    }
    for (const Vec2& s : spots) {
        Shrine sh;
        sh.id = new_id();
        sh.pos = map_->nearest_walkable(s);
        shrines_[sh.id] = sh;
    }
    {
        std::vector<Vec2> post_at = t.post_spots;
        if (post_at.empty()) post_at = marked("trade_post", t.post_count);
        if (post_at.empty()) {
            const float w = map_->world_width(), h = map_->world_height();
            const Vec2 frac[] = {{0.3f, 0.33f}, {0.72f, 0.4f}, {0.22f, 0.66f}, {0.78f, 0.62f}};
            for (int i = 0; i < t.post_count && i < 4; ++i) post_at.push_back({frac[i].x * w, frac[i].y * h});
        }
        for (const Vec2& pp : post_at) {
            TradePost tp;
            tp.id = new_id();
            tp.pos = map_->nearest_walkable(pp);
            tp.stock = t.post_stock_cap / 2;
            posts_.push_back(tp);
        }
    }
    {
        std::vector<Vec2> at = t.beacons.spots;
        if (at.empty()) at = marked("beacon", t.beacons.count);
        if (at.empty()) {
            const float w = map_->world_width(), h = map_->world_height();
            const Vec2 frac[] = {{0.16f, 0.5f}, {0.84f, 0.5f}, {0.5f, 0.72f}, {0.5f, 0.3f}};
            for (int i = 0; i < t.beacons.count && i < 4; ++i) at.push_back({frac[i].x * w, frac[i].y * h});
        }
        for (const Vec2& pp : at) {
            Beacon b;
            b.id = new_id();
            b.pos = map_->nearest_walkable(pp);
            beacons_.push_back(b);
        }
    }
    port_.id = new_id();
    Vec2 harbour{0.1f * map_->world_width(), 0.42f * map_->world_height()};
    if (auto f = map_->features_of("port"); !f.empty()) harbour = map_->tile_center(f[0]->tx, f[0]->ty);
    port_.pos = map_->nearest_walkable(t.has_port_spot ? t.port_spot : harbour);
    chart_sea_lane();
    shop_.id = new_id();
    if (t.has_shop_spot) {
        shop_.pos = map_->nearest_walkable(t.shop_spot);
    } else {
        Vec2 c = {map_->world_width() * 0.5f, map_->world_height() * 0.5f};
        if (auto f = map_->features_of("chokepoint"); !f.empty()) c = map_->tile_center(f[0]->tx, f[0]->ty);
        shop_.pos = map_->nearest_walkable(c + Vec2{0, 14.0f});
    }
}

// The berth is the water tile nearest the port; the lane runs from it to the farthest water within reach of a voyage.
void Sim::chart_sea_lane() {
    sea_lane_.clear();
    const int w = map_->width(), h = map_->height();
    const auto wet = [&](int x, int y) { const TerrainType* t = map_->terrain_at_tile(x, y); return t && t->name == "water"; };
    int berth = -1;
    float best = 1e30f;
    for (int y = 0; y < h; ++y)
        for (int x = 0; x < w; ++x)
            if (wet(x, y) && distance(map_->tile_center(x, y), port_.pos) < best) best = distance(map_->tile_center(x, y), port_.pos), berth = y * w + x;
    if (berth < 0) return;
    const int reach = std::max(2, int(96.0f / map_->tile_size()));
    std::vector<int> from(size_t(w) * size_t(h), -1), steps(size_t(w) * size_t(h), -1), open{berth};
    steps[size_t(berth)] = 0;
    int far = berth;
    for (size_t i = 0; i < open.size(); ++i) {
        const int c = open[i];
        if (distance(map_->tile_center(c % w, c / w), port_.pos) > distance(map_->tile_center(far % w, far / w), port_.pos)) far = c;
        if (steps[size_t(c)] >= reach) continue;
        const int dirs[4][2] = {{1, 0}, {-1, 0}, {0, 1}, {0, -1}};
        for (const auto& d : dirs) {
            const int x = c % w + d[0], y = c / w + d[1];
            if (!wet(x, y) || steps[size_t(y * w + x)] >= 0) continue;
            steps[size_t(y * w + x)] = steps[size_t(c)] + 1;
            from[size_t(y * w + x)] = c;
            open.push_back(y * w + x);
        }
    }
    for (int c = far; c >= 0; c = from[size_t(c)]) sea_lane_.insert(sea_lane_.begin(), map_->tile_center(c % w, c / w));
}

// A ship sails out along the lane for the first half of its voyage and home along it for the second.
bool Sim::ship_at(size_t i, Vec2& out) const {
    if (sea_lane_.empty() || i >= merchant_.ships.size()) return false;
    const float gone = std::clamp(1.0f - merchant_.ships[i] / std::max(0.1f, config_.merchants.ship_s), 0.0f, 1.0f);
    const float along = (gone < 0.5f ? gone * 2.0f : 2.0f - gone * 2.0f) * float(sea_lane_.size() - 1);
    const size_t a = std::min(size_t(along), sea_lane_.size() - 1), b = std::min(a + 1, sea_lane_.size() - 1);
    out = sea_lane_[a] + (sea_lane_[b] - sea_lane_[a]) * (along - float(a));
    return true;
}

void Sim::tick_trade(float dt) {
    const TradeConfig& t = config_.trade;
    shop_.closed = std::max(0.0f, shop_.closed - dt);
    for (TradePost& tp : posts_) {  // the posts grow goods
        // The Spartan hero walking up to a post helps himself to its goods (a raid on the trade routes).
        tp.sold = std::min(tp.sold, tp.stock);  // (Traders have carried some off)
        if (tp.stock > tp.sold) {
            for (const auto& [hid, h] : heroes_) {
                if (!h.alive || in_maze(h.pos) || distance(h.pos, tp.pos) > t.post_reach || h.owner >= players_.size()) continue;
                Player& sp = players_[h.owner];
                const int take = std::min(tp.stock - tp.sold, t.goods_cap - sp.goods);
                if (take <= 0) continue;
                tp.stock -= take;
                sp.goods += take;
                if (take >= 4) add_kleos(players_[h.owner].faction, t.post_raid_kleos);
                emit({Event::Type::GoodsSold, tp.id, h.owner, tp.pos, {}, 0});  // (reused as a pickup cue: value 0 = taken, not sold)
                break;
            }
        }
        if (tp.stock >= t.post_stock_cap) continue;
        tp.regen += dt;
        if (tp.regen >= t.post_regen_s) tp.regen = 0, ++tp.stock;
    }
    tick_beacons(dt);
    for (auto& [id, s] : shrines_) {
        if (s.cooldown > 0) {
            s.cooldown = std::max(0.0f, s.cooldown - dt);
            continue;
        }
        const Hero* taker = nullptr;
        for (const auto& [hid, h] : heroes_)
            if (h.alive && !in_maze(h.pos) && distance(h.pos, s.pos) <= t.shrine_radius) taker = &h;
        bool contested = false;
        for (const auto& [uid, u] : units_)
            if (u.hp > 0 && distance(u.pos, s.pos) <= t.shrine_radius + 3.0f) contested = true;
        if (taker && !contested) {
            s.progress += dt;
        } else {
            s.progress = std::max(0.0f, s.progress - 0.5f * dt);  // leaving lets it drift back, slowly
            continue;
        }
        if (s.progress < t.shrine_capture_s) continue;
        s.progress = 0;
        s.cooldown = t.shrine_cooldown_s;
        const int fest = event_pct(WorldEventKind::Festival);  // a festival doubles it
        const int drachma = t.shrine_drachma * fest / 100, kleos = t.shrine_kleos * fest / 100;
        if (taker->owner < players_.size()) players_[taker->owner].drachma += spartan_income(taker->owner, drachma);
        gods_share(drachma);
        add_kleos(taker->owner < players_.size() ? players_[taker->owner].faction : Faction::Sparta, kleos, KleosFrom::Holdings);
        emit({Event::Type::ShrineTaken, s.id, taker->owner, s.pos, {}, drachma});
    }
}

// The shop's till, taken by whoever is standing at it (the caller checks reach): the Spartan's Loot.
WeaponDef Sim::weapon_on_sale(int slot) const {
    uint32_t rolls = 0;
    for (const Player& p : players_)
        if (p.faction == Faction::Sparta) rolls += p.rerolls;
    return weapon_offer(config_.weapon_seed + rolls * 0x9E3779B9u, slot);
}

int Sim::reroll_price() const {
    int rolls = 0;
    for (const Player& p : players_)
        if (p.faction == Faction::Sparta) rolls += p.rerolls;
    return kRerollPrice + kRerollStep * rolls;
}

CommandResult Sim::loot_shop(uint8_t player_index) {
    const TradeConfig& t = config_.trade;
    Player& p = players_[player_index];
    if (!shop_.exists()) return CommandResult::Invalid;
    if (season() < t.loot_season) return CommandResult::Locked;
    if (shop_.closed > 0 || shop_.till <= 0) return CommandResult::ShopClosed;
    const int guarded = std::max(0, 100 - config_.merchants.guard_loot_cut_pct * merchant_.guards);
    const int take = shop_.till * t.loot_percent / 100 * guarded / 100;
    shop_.till -= take;
    for (Player& mp : players_)
        if (mp.faction == Faction::Merchants) mp.bronze = std::max(0.0, mp.bronze - take * config_.merchants.loot_loss_pct / 100.0);
    shop_.closed = t.shop_closed_s;
    ++shop_.loots;
    for (Player& mp : players_)
        if (mp.faction == Faction::Merchants) mp.struck = 30.0f;  // robbery ends the truce at the counter
    p.drachma += take;
    p.maze_map = true;  // the Exchange keeps a chart of the Labyrinth among its stock
    add_kleos(players_[player_index].faction, t.loot_kleos);
    emit({Event::Type::ShopLooted, shop_.id, player_index, shop_.pos, {}, take});
    return CommandResult::Ok;
}

int Sim::goods_to_merchants(const Player& seller) const {
    if (!has_merchants()) return seller.goods;
    const MerchantConfig& mc = config_.merchants;
    int n = seller.goods;
    for (const Player& q : players_)
        if (q.faction == Faction::Merchants) n = std::min({n, int(q.bronze) / std::max(1, mc.goods_buy_silver), mc.warehouse_cap - merchant_.warehouse});
    return std::max(0, n);
}

int Sim::goods_to_trader(const Player& seller, const Unit& trader) const {
    const TradeConfig& t = config_.trade;
    const Player& buyer = players_[trader.owner];
    return std::max(0, std::min({seller.goods, t.trader_cargo_cap - trader.cargo, int(buyer.bronze) / std::max(1, t.trader_buy_bronze)}));
}

const TradePost* Sim::post_in_reach(Vec2 at) const {
    const float reach = config_.trade.spartan_market_reach;
    const TradePost* tp = nullptr;
    for (const TradePost& q : posts_)
        if (distance(q.pos, at) <= reach && (!tp || distance(q.pos, at) < distance(tp->pos, at))) tp = &q;
    if (tp && port_.exists() && distance(port_.pos, at) <= reach && distance(port_.pos, at) < distance(tp->pos, at)) return nullptr;
    return tp;
}

Sim::SaleRoom Sim::sale_room(uint8_t player_index) const {
    SaleRoom out;
    if (player_index >= players_.size()) return out;
    const Player& p = players_[player_index];
    const Hero* h = nullptr;
    if (const auto it = heroes_.find(p.hero); it != heroes_.end()) h = &it->second;
    if (p.faction != Faction::Sparta || !h || !h->alive || in_maze(h->pos)) return out;
    out.lean = lean_mult(player_index) < 1.0f;
    const TradeConfig& t = config_.trade;
    // The same buyer the trading screen names: the Exchange, else the nearest Trader, else a post or the dock.
    const Unit* trader = nullptr;
    for (const auto& [id, u] : units_)
        if (u.kind == UnitKind::Trader && u.hp > 0 && distance(u.pos, h->pos) <= t.trader_reach &&
            (!trader || distance(u.pos, h->pos) < distance(trader->pos, h->pos))) trader = &u;
    if (shop_.exists() && distance(h->pos, shop_.pos) <= t.shop_reach) {
        out.goods = goods_to_merchants(p);
    } else if (trader) {
        out.goods = goods_to_trader(p, *trader);
    } else if (const TradePost* tp = post_in_reach(h->pos)) {
        out.goods = std::max(0, std::min(p.goods, t.post_stock_max - tp->stock));
    } else {
        out.goods = world_event_active(WorldEventKind::SeaStorm) ? 0 : p.goods;  // the storm has shut the dock
    }
    for (const Player& city : players_) {
        if (city.faction != Faction::Thebes && city.faction != Faction::Athens) continue;
        const int i = city.faction == Faction::Thebes ? 0 : 1;
        out.pelts[i] = pelts_taken(p, city);
        out.bars[i] = bars_taken(p, city, 0);
        const int price = config_.tannery.pelt_price * (offers_conduct(city.index) ? 2 : 1);
        out.bars_after[i] = bars_taken(p, city, double(out.pelts[i]) * price);
    }
    return out;
}

CommandResult Sim::trade_command(uint8_t player_index, const Command& c) {
    Player& p = players_[player_index];
    const TradeConfig& t = config_.trade;
    if (!shop_.exists()) return CommandResult::Invalid;
    // Who is at the shop: a Spartan's hero, or any living Theban unit (the caravan).
    bool present = false;
    if (p.faction == Faction::Sparta) {
        const Hero* h = hero_of(player_index);
        present = h && h->alive && !in_maze(h->pos) && distance(h->pos, shop_.pos) <= t.shop_reach;
    } else if (p.faction == Faction::Thebes) {
        for (const auto& [id, u] : units_)
            if (u.owner == player_index && u.hp > 0 && distance(u.pos, shop_.pos) <= t.shop_reach) present = true;
    } else {
        return CommandResult::NotAllowed;
    }

    if (c.type == Command::Type::Loot) {
        if (p.faction != Faction::Sparta) return CommandResult::NotAllowed;
        if (season() < t.loot_season) return CommandResult::Locked;
        if (!present) return CommandResult::OutOfReach;
        return loot_shop(player_index);
    }

    if (c.type == Command::Type::Sell) {  // {building = 0: the shop, else a Trader's unit id}
        if (p.faction != Faction::Sparta) return CommandResult::NotAllowed;
        const Hero* h = hero_of(player_index);
        if (c.building == kPeltsToThebes || c.building == kPeltsToAthens) {  // pelts: only over the Exchange's counter
            if (!h || !h->alive || !present) return CommandResult::OutOfReach;
            if (shop_.closed > 0) return CommandResult::ShopClosed;
            return sell_pelts(player_index, c.building == kPeltsToThebes ? Faction::Thebes : Faction::Athens);
        }
        if (c.building == kAdamantToThebes || c.building == kAdamantToAthens) {
            if (!h || !h->alive || !present) return CommandResult::OutOfReach;
            if (shop_.closed > 0) return CommandResult::ShopClosed;
            return sell_adamant(player_index, c.building == kAdamantToThebes ? Faction::Thebes : Faction::Athens);
        }
        if (!h || !h->alive || in_maze(h->pos) || p.goods <= 0) return CommandResult::Invalid;
        if (c.building == 0 && !present) {  // not at the shop: a post or the dock buys too
            TradePost* tp = const_cast<TradePost*>(post_in_reach(h->pos));
            const bool at_port = port_.exists() && distance(port_.pos, h->pos) <= t.spartan_market_reach;
            if (!tp && !at_port) return CommandResult::OutOfReach;
            if (!tp && world_event_active(WorldEventKind::SeaStorm)) return CommandResult::ShopClosed;  // the storm has shut the dock
            int n = p.goods;
            int pay = 0;
            if (!tp) {
                pay = n * t.port_sell_drachma * event_pct(WorldEventKind::MarketDay) / 100;
                port_.sold += n;
                emit({Event::Type::GoodsSold, port_.id, player_index, port_.pos, {}, pay});
            } else {
                n = std::min(n, t.post_stock_max - tp->stock);
                if (n <= 0) return CommandResult::Invalid;  // the stall is full
                tp->stock += n;
                tp->sold += n;
                pay = n * t.post_sell_drachma;
                emit({Event::Type::GoodsSold, tp->id, player_index, tp->pos, {}, pay});
            }
            p.goods -= n;
            p.drachma += spartan_income(player_index, pay);
            gods_share(pay);
            return CommandResult::Ok;
        }
        if (c.building == 0) {
            if (!present) return CommandResult::OutOfReach;
            if (shop_.closed > 0) return CommandResult::ShopClosed;
            int n = p.goods;
            if (has_merchants()) {  // the merchants buy the goods into their warehouse, as much as their purse and the shelves allow
                const MerchantConfig& mc = config_.merchants;
                Player* mp = nullptr;
                for (Player& q : players_)
                    if (q.faction == Faction::Merchants) mp = &q;
                n = goods_to_merchants(p);
                if (n <= 0) return CommandResult::CannotAfford;
                mp->bronze -= double(n) * mc.goods_buy_silver;
                merchant_.warehouse += n;
                sale_to(*mp, double(n) * mc.goods_buy_silver);
            }
            const int pay = n * t.shop_goods_drachma;
            p.goods -= n;
            p.drachma += spartan_income(player_index, pay);
            gods_share(pay);
            emit({Event::Type::GoodsSold, 0, player_index, shop_.pos, {}, pay});
            return CommandResult::Ok;
        }
        auto it = units_.find(c.building);
        if (it == units_.end() || it->second.kind != UnitKind::Trader || it->second.hp <= 0) return CommandResult::Invalid;
        Unit& tr = it->second;
        if (distance(tr.pos, h->pos) > t.trader_reach) return CommandResult::OutOfReach;
        Player& buyer = players_[tr.owner];
        int n = goods_to_trader(p, tr);
        if (n <= 0) return tr.cargo >= t.trader_cargo_cap ? CommandResult::Invalid : CommandResult::CannotAfford;
        buyer.bronze -= double(n * t.trader_buy_bronze);
        sale_to(buyer, double(n * t.trader_buy_bronze));
        p.goods -= n;
        tr.cargo += n;
        tr.grain = false;  // a mixed load is goods, not food
        const int pay = n * t.trader_goods_drachma;
        p.drachma += spartan_income(player_index, pay);
        gods_share(pay);
        emit({Event::Type::GoodsSold, tr.id, player_index, tr.pos, {}, pay});
        return CommandResult::Ok;
    }

    if (c.building >= kSpawnItemBase && c.building < kSpawnItemBase + uint32_t(kSpawnPlaces)) {  // where to stand up
        Hero* h = hero_of(player_index);
        if (p.faction != Faction::Sparta || !h || h->alive) return CommandResult::Invalid;
        h->spawn_choice = uint8_t(c.building - kSpawnItemBase + 1);
        return CommandResult::Ok;
    }
    if (c.building == kRerollItem) {  // other weapons on the counter; the ones already bought stay his
        if (p.faction != Faction::Sparta) return CommandResult::Invalid;
        if (!present) return CommandResult::OutOfReach;
        if (shop_.closed > 0) return CommandResult::ShopClosed;
        const int price = std::max(1, reroll_price() * markup_pct(true, Faction::Sparta) / 100);
        if (p.drachma < price) return CommandResult::CannotAfford;
        p.drachma -= price;
        p.spent += price;
        shop_.till += price;
        merchant_sale(price, false);
        p.rerolls = uint8_t(std::min(p.rerolls + 1, 255));
        emit({Event::Type::Bought, c.building, player_index, shop_.pos, {}, 1});
        return CommandResult::Ok;
    }
    if (c.building >= kWeaponItemBase && c.building < kWeaponItemBase + kWeaponOffers) {  // one of the match's weapons
        if (p.faction != Faction::Sparta) return CommandResult::Invalid;
        if (!present) return CommandResult::OutOfReach;
        if (shop_.closed > 0) return CommandResult::ShopClosed;
        const int slot = int(c.building - kWeaponItemBase);
        const WeaponDef offer = weapon_on_sale(slot);
        if (p.owns(offer)) return CommandResult::Invalid;
        static constexpr int kWeaponPrice[kWeaponOffers] = {70, 110, 150};
        if (withheld(true, slot, Faction::Sparta)) return CommandResult::ShopClosed;
        const int price = std::max(1, kWeaponPrice[slot] * markup_pct(true, Faction::Sparta) / 100);
        if (p.drachma < price) return CommandResult::CannotAfford;
        p.drachma -= price;
        p.spent += price;
        shop_.till += price;
        merchant_sale(price, false);
        p.arsenal[size_t(offer.base)] = uint8_t(offer.effect);  // one of each kind: a new Bow replaces the old Bow
        if (Hero* h = hero_of(player_index)) h->weapon = uint8_t(offer.base);  // bought weapons go straight into the hand
        emit({Event::Type::Bought, c.building, player_index, shop_.pos, {}, 1});
        return CommandResult::Ok;
    }
    const ItemInfo* item = item_info(c.building);
    if (!item || item->buyer != p.faction) return CommandResult::Invalid;
    if (!present) return CommandResult::OutOfReach;
    if (shop_.closed > 0 || withheld(false, 0, p.faction)) return CommandResult::ShopClosed;
    uint8_t& level = p.upgrades[size_t(item->id)];
    if (level >= item->max_level) return CommandResult::Invalid;
    // A drill is pointless once the build-up is over (everything is unlocked): refuse rather than waste Bronze.
    if ((item->id == Item::ShieldwallDrill || item->id == Item::BruteDrill) && !in_buildup() && !config_.economy.tiered) return CommandResult::Invalid;
    if (season() < item->min_season[level]) return CommandResult::Locked;  // this tier is not on sale yet
    const int cost = item_price(player_index, *item, level);
    double& purse = p.faction == Faction::Sparta ? p.drachma : p.bronze;
    if (purse < cost) return CommandResult::CannotAfford;
    purse -= cost;
    // Scarce Theban prices are a twelfth of the Exchange's scale; what the counter, the Gods and the Merchants see is not.
    const int worth = config_.economy.scarce && p.faction == Faction::Thebes ? cost * 12 : cost;
    p.spent += worth;
    add_devotion(double(worth) * config_.gods.tithe_pct / 100.0);  // the gods take their tithe
    shop_.till += worth;
    merchant_sale(worth, p.faction != Faction::Sparta);
    ++level;
    if (item->id == Item::HeroHp) {  // the extra health arrives at once, not at the next respawn
        if (Hero* h = hero_of(player_index)) h->hp += config_.trade.hero_hp_per_level;
    }
    emit({Event::Type::Bought, uint32_t(item->id), player_index, shop_.pos, {}, level});
    return CommandResult::Ok;
}

}  // namespace gorgo::game

namespace gorgo::game {

// A Trader never fights. A city's follows the route it was given (routes.cpp). A Merchants' caravan runs itself: loaded
// it walks to the neutral port and sells, empty it works the Farms and posts. (Orders still win: this acts on an idle one.)
void Sim::tick_trader(Unit& u) {
    if (u.order != Unit::Order::Idle || !port_.exists()) return;
    if (players_[u.owner].faction != Faction::Merchants) return run_route(u);  // a city's Trader goes only where it is told
    const TradeConfig& t = config_.trade;
    const Vec2 home = shop_.pos;
    auto go = [&](Vec2 to) { u.order = Unit::Order::Move, u.goal = to, u.path.clear(), u.repath_in = 0; };
    if (u.cargo > 0) {
        if (distance(u.pos, port_.pos) <= t.port_reach) {
            if (world_event_active(WorldEventKind::SeaStorm)) return;  // the port is shut: wait out the storm
            const int pay = u.cargo * t.port_bronze * event_pct(WorldEventKind::MarketDay) / 100;
            const int got = pay;
            players_[u.owner].bronze += double(got);
            if (u.grain) festival_sale(players_[u.owner], u.cargo);
            const double profit = double(u.cargo) * std::max(0, t.port_bronze - t.post_buy_price);  // beyond its cost price: the Merchants' profit
            merchant_.earned += profit;
            merchant_.kleos_carry += profit;
            port_.sold += u.cargo;
            pact_progress(u.owner, PactTask::Cargo, float(u.cargo));
            u.cargo = 0, u.grain = false;
            emit({Event::Type::PortSale, u.id, u.owner, port_.pos, {}, got});
        } else {
            go(port_.pos);
        }
        return;
    }
    // Empty: at a post with goods, buy; else walk to the nearest post that has some; else go back to the Exchange, where
    // tick_merchants loads it from the warehouse.
    Player& owner = players_[u.owner];
    if (athens_present() && theban_trader_farm(u)) return;  // (Merchants' caravans buy Athenian Grain too, with Silver)
    TradePost* near_post = nullptr;
    float best = t.post_search_m;
    for (TradePost& tp : posts_) {
        if (tp.stock <= 0) continue;
        const float d = distance(u.pos, tp.pos);
        if (d < best) best = d, near_post = &tp;
    }
    if (near_post) {
        if (best <= t.post_reach) {
            const int n = std::min({near_post->stock, t.trader_cargo_cap, int(owner.bronze) / std::max(1, t.post_buy_price)});
            if (n > 0) {
                owner.bronze -= double(n) * t.post_buy_price;
                near_post->stock -= n;
                u.cargo = n;
                return;
            }
        } else if (owner.bronze >= t.post_buy_price) {
            go(near_post->pos);
            return;
        }
    }
    if (distance(u.pos, port_.pos) <= t.port_reach + 8.0f) go(home);
}

}  // namespace gorgo::game

namespace gorgo::game {

constexpr float kMineHoldRadius = 8.0f;  // as near as a unit must be to hold a mine

int Sim::manned_mines() const {
    int n = 0;
    for (const auto& [id, node] : nodes_) {
        if (node.owner != Faction::Thebes) continue;
        bool there = false;
        for (const auto& [uid, u] : units_)
            there |= u.hp > 0 && u.owner < players_.size() && players_[u.owner].faction == Faction::Thebes && distance(u.pos, node.pos) <= kMineHoldRadius;
        n += there;
    }
    return n;
}

void Sim::tick_theban_goals(float dt) {
    const ThebanGoalsConfig& g = config_.trade.goals;
    for (const Player& p : players_) {
        if (p.faction != Faction::Thebes) continue;
        // The mines pay once the build-up is over and the Spartan can do something about them.
        if (season() > config_.trade.buildup_seasons) {
            mine_kleos_ += dt * float(manned_mines());
            while (mine_kleos_ >= g.mine_period_s) mine_kleos_ -= g.mine_period_s, add_kleos(Faction::Thebes, 1, KleosFrom::Holdings);
        }
        int units[8] = {}, built[10] = {};
        for (const auto& [id, u] : units_)
            if (u.owner == p.index && u.hp > 0 && size_t(u.kind) < 8) ++units[size_t(u.kind)];
        for (const auto& [id, b] : buildings_)
            if (b.owner == p.index && b.hp > 0 && b.build_left <= 0 && size_t(b.kind) < 10) ++built[size_t(b.kind)];
        auto grow = [&](int have, int& best, int cap, int halves, uint32_t what) {
            for (; best < have; ++best) {
                if (!growth_started_ || best >= cap || halves <= 0) continue;
                const int before = growth_halves_ / 2;
                growth_halves_ += halves;
                add_kleos(Faction::Thebes, growth_halves_ / 2 - before, KleosFrom::Holdings);
                emit({Event::Type::KleosGoal, what, p.index, {}, {}, halves});
            }
        };
        for (int k = 0; k < 8; ++k) grow(units[k], best_units_[k], 255, g.unit_halves[k], uint32_t(k));
        for (int k = 0; k < 10; ++k) grow(built[k], best_buildings_[k], g.buildings_paid, g.building_halves[k], uint32_t(100 + k));
        if (!growth_started_) std::copy(std::begin(units), std::end(units), std::begin(start_units_));
        growth_started_ = true;
    }
}

// Beacons: Theban fighters light them, the lone Spartan hero puts them out; lit ones pay Bronze and Kleos.
void Sim::tick_beacons(float dt) {
    const BeaconConfig& bc = config_.trade.beacons;
    if (std::any_of(beacons_.begin(), beacons_.end(), [](const Beacon& b) { return b.lit; }))
        for (const Player& p : players_)
            if (p.faction == Faction::Thebes) pact_progress(p.index, PactTask::BeaconLit, dt);
    for (Beacon& b : beacons_) {
        int fighters = 0;
        for (const auto& [uid, u] : units_)
            fighters += u.hp > 0 && u.kind != UnitKind::Worker && u.kind != UnitKind::Trader && distance(u.pos, b.pos) <= bc.radius;
        bool hero = false;
        for (const auto& [hid, h] : heroes_) hero |= h.alive && !in_maze(h.pos) && distance(h.pos, b.pos) <= bc.radius;
        if (!b.lit) {
            if (fighters >= bc.min_units && !hero) b.light += dt;
            else b.light = std::max(0.0f, b.light - 0.5f * dt);
            if (b.light >= bc.light_s) {
                b.lit = true, b.light = 0, b.douse = 0, b.tick = 0;
                emit({Event::Type::MineChanged, b.id, uint32_t(Faction::Thebes), b.pos, {}, 1});  // (reused as a cue)
            }
            continue;
        }
        for (Player& p : players_)
            if (p.faction == Faction::Thebes) p.bronze += double(bc.bronze_per_s * dt);
        b.tick += dt;
        if (b.tick >= bc.kleos_period_s) b.tick = 0, add_kleos(Faction::Thebes, 1, KleosFrom::Holdings);
        if (hero && fighters == 0) b.douse += dt;
        else b.douse = std::max(0.0f, b.douse - 0.5f * dt);
        if (b.douse >= bc.douse_s) {
            for (const auto& [hid, h] : heroes_)
                if (h.alive && !in_maze(h.pos) && distance(h.pos, b.pos) <= bc.radius) pact_progress(h.owner, PactTask::Douse);
            b.lit = false, b.douse = 0, b.light = 0;
            add_kleos(Faction::Sparta, bc.douse_kleos);
            emit({Event::Type::MineChanged, b.id, uint32_t(Faction::None), b.pos, {}, 2});
        }
    }
}

}  // namespace gorgo::game
