// Raw adamantium, the bar two seats make between them (docs/features/adamantium.md). Theban miners turn up a raw ore now
// and then, or the Merchants pay for one to be shipped in. A Trader carries it to Athens' Craftsman, whose Workers refine
// it, and Athens and whoever brought it each get a bar.
#include <algorithm>
#include <utility>

#include "gorgo/game/sim.h"
#include "sim_tuning.h"

namespace gorgo::game {

namespace {
int bars_up(int held, int n) { return std::min(255, held + n); }
}  // namespace

uint32_t Sim::craftsman() const {
    for (const auto& [id, b] : buildings_)
        if (b.kind == BuildingKind::Craftsman && b.hp > 0 && b.build_left <= 0) return id;
    return 0;
}

int Sim::ore_at_mines() const {
    int n = 0;
    for (const auto& [id, node] : nodes_) n += node.ore;
    return n;
}

bool Sim::ore_stop(const Unit& u, Vec2& at) const {
    if (u.bar) {  // home with it, whatever else it was doing
        at = shop_.pos;
        return shop_.exists();
    }
    if (u.route[1] == kFireRun) {
        const auto forge = buildings_.find(u.route[0]);
        if (forge == buildings_.end()) return false;
        // With the fire: to the forge. Then wait by it while it burns, and collect Corinth's share when it is out.
        if (u.fire > 0 || forge->second.fire > 0 || forge->second.bars_merchants > 0) {
            at = forge->second.pos;
            return true;
        }
        if ((!merchant_.fire_at_dock && merchant_.fire_due <= 0) || !port_.exists()) return false;
        at = port_.pos;
        return true;
    }
    if (u.ore) {
        if (!u.route[0]) return false;
        at = place_pos(u.route[0]);
        return true;
    }
    if (players_[u.owner].faction == Faction::Merchants) {
        if ((merchant_.ore_at_dock <= 0 && merchant_.ore_due <= 0) || !port_.exists()) return false;  // one on the way is met at the dock
        at = port_.pos;
        return true;
    }
    bool found = false;
    for (const auto& [id, n] : nodes_)
        if (n.ore && (!found || distance(u.pos, n.pos) < distance(u.pos, at))) at = n.pos, found = true;
    return found;
}

// A Trader on the run: fetch a raw ore, carry it to the Craftsman, fetch the next. With none to fetch it waits.
void Sim::run_ore(Unit& u) {
    const PlaceKind end = place_kind(u.owner, u.route[0]);
    if ((end != PlaceKind::Craftsman && end != PlaceKind::Forge) || place_closed(u.owner, u.route[0])) {
        const uint32_t next = craftsman();
        if (!next || place_closed(u.owner, next)) {
            u.route[0] = u.route[1] = 0;
            return;
        }
        u.route[0] = next;
    }
    Vec2 at;
    if (!ore_stop(u, at)) return;
    if (u.bar) {
        if (distance(u.pos, at) > config_.trade.shop_reach) u.order = Unit::Order::Move, u.goal = map_->nearest_walkable(at), u.path.clear(), u.repath_in = 0;
        return;
    }
    const bool merchant = players_[u.owner].faction == Faction::Merchants;
    const float reach = u.ore ? config_.athens.reach : merchant ? config_.trade.port_reach : tuning::kMineRadius;
    if (distance(u.pos, at) > reach) {
        u.order = Unit::Order::Move, u.goal = map_->nearest_walkable(at), u.path.clear(), u.repath_in = 0;
        return;
    }
    if (u.ore) {
        Building& shop = buildings_.at(u.route[0]);  // (a forge only ever takes Theban ore)
        ++(merchant ? shop.ore_merchants : shop.ore_thebes);
        u.ore = false;
        emit({Event::Type::Adamant, kOreDelivered, u.owner, shop.pos, {}, int(players_[u.owner].faction)});
        return;
    }
    if (merchant) {
        if (merchant_.ore_at_dock <= 0) return;  // still at sea
        --merchant_.ore_at_dock;
    } else {
        for (auto& [id, n] : nodes_)
            if (n.ore && distance(u.pos, n.pos) <= tuning::kMineRadius) {
                n.ore = false;
                break;
            }
    }
    u.ore = true;
}

uint32_t Sim::forge_of_thebes() const {
    for (const auto& [id, b] : buildings_)
        if (b.kind == BuildingKind::Forge && b.hp > 0 && b.build_left <= 0 && b.owner < players_.size() && players_[b.owner].faction == Faction::Thebes) return id;
    return 0;
}

// A caravan on the fire run: fetch the fire at the dock, leave it in the Theban forge, wait while it burns, carry
// Corinth's bars home, and go again when another fire has been bought.
void Sim::run_fire(Unit& u) {
    if (!u.bar && (place_kind(u.owner, u.route[0]) != PlaceKind::Forge || place_closed(u.owner, u.route[0]))) {
        const uint32_t next = forge_of_thebes();
        if (!next || place_closed(u.owner, next)) {
            u.route[0] = u.route[1] = 0;
            return;
        }
        u.route[0] = next;
    }
    Vec2 at;
    if (!ore_stop(u, at)) return;
    const bool to_port = !u.bar && u.fire <= 0 && at == port_.pos;
    const float reach = u.bar ? config_.trade.shop_reach : to_port ? config_.trade.port_reach : config_.athens.reach;
    if (distance(u.pos, at) > reach) {
        u.order = Unit::Order::Move, u.goal = map_->nearest_walkable(at), u.path.clear(), u.repath_in = 0;
        return;
    }
    if (u.bar) return;
    if (to_port) {
        if (merchant_.fire_at_dock && !u.ore) {
            merchant_.fire_at_dock = false;
            u.fire = config_.adamant.fire_s;
            emit({Event::Type::Adamant, kFireTaken, u.owner, port_.pos, {}, int(u.fire)});
        }
        return;
    }
    Building& forge = buildings_.at(u.route[0]);
    if (u.fire > 0) {
        forge.fire = u.fire, u.fire = 0;
        for (const Player& p : players_)
            if (p.index == forge.owner || p.index == u.owner) emit({Event::Type::Adamant, kFireLit, p.index, forge.pos, {}, int(forge.fire)});
    } else if (forge.fire <= 0 && forge.bars_merchants > 0) {
        u.bar = std::exchange(forge.bars_merchants, 0);
    }
}

void Sim::tick_fire(float dt) {
    const AdamantConfig& a = config_.adamant;
    if (merchant_.fire_asked && !forge_of_thebes()) merchant_.fire_asked = false;  // nowhere left to bring it
    if (merchant_.fire_due > 0) {
        merchant_.fire_due -= dt;
        if (merchant_.fire_due <= 0) {
            merchant_.fire_due = 0;
            merchant_.fire_at_dock = true;
            for (const Player& p : players_)
                if (p.faction == Faction::Merchants) emit({Event::Type::Adamant, kFireLanded, p.index, port_.pos, {}, 0});
        }
    }
    for (auto& [id, u] : units_) {
        if (u.hp <= 0) {
            if (u.fire > 0) u.fire = 0, emit({Event::Type::Adamant, kFireLost, u.owner, u.pos, {}, 0});
            if (u.bar) u.bar = 0, emit({Event::Type::Adamant, kOreLost, u.owner, u.pos, {}, -1});  // (a bar, not ore)
            continue;
        }
        if (u.bar && shop_.exists() && distance(u.pos, shop_.pos) <= config_.trade.shop_reach) {
            players_[u.owner].adamant = bars_up(players_[u.owner].adamant, u.bar);
            u.bar = 0;
            emit({Event::Type::Adamant, kBarHome, u.owner, shop_.pos, {}, players_[u.owner].adamant});
        }
    }
    for (auto& [id, b] : buildings_) {
        if (b.kind != BuildingKind::Forge || b.hp <= 0 || b.fire <= 0) continue;
        if (b.ore_thebes > 0 && !(stillness_left_ > 0 && !gods_spare(b.owner))) {
            b.prod += dt * float(std::min(workers_on(id, b.pos, config_.athens.tend_radius), a.forge_workers));
            if (b.prod >= a.smelt_s) {
                b.prod = 0, --b.ore_thebes, ++b.bars_merchants;
                players_[b.owner].adamant = bars_up(players_[b.owner].adamant, 1);
                emit({Event::Type::Adamant, kFireSmelted, b.owner, b.pos, {}, int(Faction::Thebes)});
                for (const Player& p : players_)
                    if (p.faction == Faction::Merchants) emit({Event::Type::Adamant, kFireSmelted, p.index, b.pos, {}, int(Faction::Merchants)});
            }
        }
        b.fire -= dt;
        if (b.fire <= 0) {
            b.fire = 0, b.prod = 0;  // the ore stays for the next one
            emit({Event::Type::Adamant, kFireOut, b.owner, b.pos, {}, 0});
        }
    }
}

CommandResult Sim::order_fire(uint8_t player_index) {
    Player& p = players_[player_index];
    const AdamantConfig& a = config_.adamant;
    bool thebes = false;
    for (const Player& q : players_) thebes |= q.faction == Faction::Thebes;
    if (!config_.economy.scarce || !thebes || !port_.exists()) return CommandResult::Invalid;
    if (merchant_.fire_due > 0 || merchant_.fire_at_dock) return CommandResult::QueueFull;
    if (!forge_of_thebes()) return CommandResult::NotAllowed;  // nowhere to take it: do not take their Silver
    if (p.bronze < a.fire_price) return CommandResult::CannotAfford;
    p.bronze -= a.fire_price;
    merchant_.fire_due = a.fire_ship_s;
    merchant_.fire_asked = false;
    emit({Event::Type::Adamant, kFireOrdered, player_index, port_.pos, {}, a.fire_price});
    return CommandResult::Ok;
}

// Thebes call for the fire: only Corinth can bring one, so this puts the wish in front of them.
CommandResult Sim::ask_fire(uint8_t player_index) {
    bool corinth = false;
    for (const Player& q : players_) corinth |= q.faction == Faction::Merchants;
    const Building* forge = nullptr;
    for (const auto& [id, b] : buildings_)
        if (b.kind == BuildingKind::Forge && b.owner == player_index && b.hp > 0 && b.build_left <= 0) forge = &b;
    if (!config_.economy.scarce || !corinth || !port_.exists() || !forge) return CommandResult::Invalid;
    if (merchant_.fire_asked) {
        merchant_.fire_asked = false;
        return CommandResult::Ok;
    }
    bool coming = forge->fire > 0 || merchant_.fire_due > 0 || merchant_.fire_at_dock;
    for (const auto& [id, u] : units_) coming |= u.fire > 0 && u.hp > 0;
    if (coming) return CommandResult::QueueFull;
    merchant_.fire_asked = true;
    emit({Event::Type::Adamant, kFireAsked, player_index, forge->pos, {}, 0});
    return CommandResult::Ok;
}

void Sim::tick_ore(float dt) {
    for (auto& [id, u] : units_)  // whoever dies with an ore loses it
        if (u.hp <= 0 && u.ore) u.ore = false, emit({Event::Type::Adamant, kOreLost, u.owner, u.pos, {}, int(players_[u.owner].faction)});
    if (!config_.economy.scarce) return;
    tick_fire(dt);
    bool corinth = false;
    for (const Player& p : players_) corinth |= p.faction == Faction::Merchants;
    if (!athens_present() && !corinth) return;  // nobody to make a bar with
    const AdamantConfig& a = config_.adamant;

    if (merchant_.ore_due > 0) {
        merchant_.ore_due -= dt;
        if (merchant_.ore_due <= 0) {
            merchant_.ore_due = 0;
            ++merchant_.ore_at_dock;
            for (const Player& p : players_)
                if (p.faction == Faction::Merchants) emit({Event::Type::Adamant, kOreLanded, p.index, port_.pos, {}, 0});
        }
    }

    for (const Player& miner : players_) {
        if (miner.faction != Faction::Thebes || ore_at_mines() >= a.ore_max) continue;
        std::vector<uint32_t> worked;  // one entry a Worker underground, naming its mine
        for (const auto& [id, u] : units_) {
            if (u.owner != miner.index || u.kind != UnitKind::Worker || u.hp <= 0) continue;
            const auto n = nodes_.find(u.job);
            if (n != nodes_.end() && n->second.owner == Faction::Thebes && distance(u.pos, n->second.pos) <= tuning::kMineRadius) worked.push_back(u.job);
        }
        if (worked.empty()) continue;
        ore_work_ += dt * float(worked.size());
        if (ore_work_ < ore_next_) continue;
        ore_rng_ ^= ore_rng_ << 13, ore_rng_ ^= ore_rng_ >> 7, ore_rng_ ^= ore_rng_ << 17;
        std::vector<uint32_t> bare;
        for (uint32_t id : worked)
            if (!nodes_.at(id).ore) bare.push_back(id);
        if (bare.empty()) continue;
        Node& n = nodes_.at(bare[size_t(ore_rng_ % bare.size())]);
        n.ore = true;
        ore_work_ = 0;
        ore_next_ = a.ore_dig_s * (2.0f + 2.0f * float((ore_rng_ >> 20) % 1000) / 1000.0f) / 3.0f;
        emit({Event::Type::Adamant, kOreDug, miner.index, n.pos, {}, ore_at_mines()});
    }

    for (auto& [id, b] : buildings_) {
        if (b.kind != BuildingKind::Craftsman || b.hp <= 0 || b.build_left > 0 || b.ore_thebes + b.ore_merchants <= 0) continue;
        if (stillness_left_ > 0 && !gods_spare(b.owner)) continue;
        const int hands = std::min(workers_on(id, b.pos, config_.athens.tend_radius), a.craftsman_workers);
        if (hands <= 0) continue;
        b.prod += dt * float(hands);
        if (b.prod < a.refine_s) continue;
        b.prod = 0;
        const Faction sharer = b.ore_thebes > 0 ? Faction::Thebes : Faction::Merchants;
        --(b.ore_thebes > 0 ? b.ore_thebes : b.ore_merchants);
        players_[b.owner].adamant = bars_up(players_[b.owner].adamant, 1);
        for (Player& p : players_)
            if (p.faction == sharer) {
                p.adamant = bars_up(p.adamant, 1);
                emit({Event::Type::Adamant, kOreRefined, p.index, b.pos, {}, int(sharer)});
            }
    }
}

CommandResult Sim::order_ore(uint8_t player_index) {
    Player& p = players_[player_index];
    const AdamantConfig& a = config_.adamant;
    if (!config_.economy.scarce || !athens_present() || !port_.exists()) return CommandResult::Invalid;
    if (merchant_.ore_due > 0 || merchant_.ore_at_dock >= a.ore_dock_max) return CommandResult::QueueFull;
    if (!craftsman()) return CommandResult::NotAllowed;  // nowhere to take it: do not take their Silver
    if (p.bronze < a.ore_price) return CommandResult::CannotAfford;
    p.bronze -= a.ore_price;
    merchant_.ore_due = a.ore_ship_s;
    emit({Event::Type::Adamant, kOreOrdered, player_index, port_.pos, {}, a.ore_price});
    return CommandResult::Ok;
}

// The Merchants' own bar, sold to a city for what it can pay in its small change.
CommandResult Sim::sell_bar(uint8_t player_index, Faction to) {
    Player& p = players_[player_index];
    if (p.adamant <= 0 || !trade_open(Faction::Merchants, to)) return CommandResult::Invalid;
    const int price = config_.adamant.bar_sale;
    for (Player& city : players_) {
        if (city.faction != to) continue;
        if (city.adamant >= config_.adamant.bar_sale_room) return CommandResult::QueueFull;
        if (city.bronze < price) return CommandResult::CannotAfford;
        city.bronze -= price;
        ++city.adamant;
        --p.adamant;
        p.bronze += price * corinth_mult();
        const int margin = std::max(0, price - config_.adamant.ore_price);  // counted double towards Kleos, as a caravan's is
        merchant_.earned += double(margin * 2) * corinth_mult();
        corinth_carry(double(margin * 2) * corinth_mult(), {"adamantium bar sold", to});
        emit({Event::Type::Adamant, kOreSold, player_index, shop_.pos, {}, int(to)});
        return CommandResult::Ok;
    }
    return CommandResult::Invalid;
}

}  // namespace gorgo::game
