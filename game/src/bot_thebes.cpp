// The bot Thebes (bots.h): its shop, builders, Workers, Traders and waves.
#include "gorgo/game/bots.h"
#include "gorgo/game/maze_host.h"
#include <tuple>
#include <algorithm>
#include <cmath>
#include <iterator>
#include <map>
#include "bot_util.h"
#include "sim_tuning.h"
#include "gorgo/game/weapons.h"

namespace gorgo::game {

// ---- Thebes at the shop: drills and upgrades, bought by sending one unit there ----------------------------------------

void Bot::thebes_shop(Sim& sim, uint8_t player) {
    const Player& p = *sim.player(player);
    if (!sim.shop().exists() || !sim.shop_open()) return;
    static const Item kWishes[] = {Item::ShieldwallDrill, Item::ForcedMarch, Item::BronzePlates, Item::BruteDrill};
    const double keep = double(100 - sim.standing_pct(player)) / 100.0;
    const Item* wish = nullptr;
    for (const Item& w : kWishes) {
        const ItemInfo* it = item_info(uint32_t(w));
        if (!it) continue;
        const int level = p.upgrades[size_t(w)];
        if (level >= it->max_level || sim.season() < it->min_season[level]) continue;
        if ((w == Item::ShieldwallDrill || w == Item::BruteDrill) && (sim.config().economy.scarce || (!sim.in_buildup() && !sim.config().economy.tiered))) continue;
        if (p.bronze >= (sim.config().economy.scarce ? std::max(1, it->cost[level] / 12) + 6.0 : it->cost[level] * keep + 40.0)) {  // keep a little for units
            wish = &w;
            break;
        }
    }
    if (!wish) {  // nothing to buy: the buyer goes home and joins the next wave
        if (buyer_) dispatched_.erase(buyer_);
        buyer_ = 0;
        return;
    }
    Command buy;
    buy.type = Command::Type::Buy;
    buy.building = uint32_t(*wish);
    const CommandResult r = sim.command(player, buy);
    if (r != CommandResult::OutOfReach) return;  // bought (or refused for another reason): nothing to walk for
    if (buyer_ && sim.units().count(buyer_) == 0) buyer_ = 0;
    if (!buyer_)
        for (const auto& [id, u] : sim.units())
            if (u.owner == player && u.kind == UnitKind::Runner && u.hp > 0 && !dispatched_.count(id)) {
                buyer_ = id;
                dispatched_.insert(id);
                break;
            }
    if (buyer_) {
        Command mv;
        mv.type = Command::Type::Move;
        mv.target = sim.shop().pos;
        mv.units = {buyer_};
        sim.command(player, mv);
    }
}

// Tiered economy: a Sawmill first (wood), the blueprints are bought in thebes_shop, then a Barracks and a Pit once they are on offer.
void Bot::thebes_build(Sim& sim, uint8_t player) {
    const Player& p = *sim.player(player);
    int count[16] = {};
    int workers = 0;
    Vec2 anchor = sim.map().start("thebes");
    for (const auto& [id, b] : sim.buildings())
        if (b.owner == player && b.hp > 0) ++count[int(b.kind) & 15], anchor = b.pos;
    for (const auto& [id, u] : sim.units()) workers += u.owner == player && u.kind == UnitKind::Worker && u.hp > 0;
    BuildingKind want = BuildingKind::ToothField;
    bool any = false;
    const EconomyConfig& ec = sim.config().economy;
    auto has = [&](int bronze, int wood) { return p.bronze >= bronze && p.wood >= wood; };
    // (No blueprints in the scarce economy.)
    const bool may_barracks = ec.scarce || p.upgrades[size_t(Item::ShieldwallDrill)];
    const bool may_pit = ec.scarce || p.upgrades[size_t(Item::BruteDrill)];
    const TanneryConfig& tc = sim.config().tannery;
    bool corinth_plays = false, athens_plays = false;
    for (size_t i = 0; i < sim.player_count(); ++i) {
        corinth_plays |= sim.player(uint8_t(i))->faction == Faction::Merchants;
        athens_plays |= sim.player(uint8_t(i))->faction == Faction::Athens;
    }
    if (count[int(BuildingKind::ToothField)] == 0 && (sim.free_build(player, BuildingKind::ToothField) || has(ec.scarce ? 6 : 90, ec.field_wood))) any = true;  // nothing trains without one
    else if (count[int(BuildingKind::Tannery)] == 0 && p.pelts > 0 && ec.tiered && has(tc.tannery_bronze, tc.tannery_wood)) want = BuildingKind::Tannery, any = true;
    else if (count[int(BuildingKind::Sawmill)] == 0 && workers >= 2 && (sim.free_build(player, BuildingKind::Sawmill) || has(ec.sawmill_bronze, 0))) want = BuildingKind::Sawmill, any = true;
    else if (count[int(BuildingKind::Barracks)] == 0 && may_barracks && has(ec.barracks_bronze, ec.barracks_wood)) want = BuildingKind::Barracks, any = true;
    else if (count[int(BuildingKind::Pit)] == 0 && may_pit && has(ec.pit_bronze, ec.pit_wood) && (!ec.scarce || count[int(BuildingKind::Barracks)] > 0)) want = BuildingKind::Pit, any = true;
    else if (ec.scarce && count[int(BuildingKind::Forge)] == 0 && count[int(BuildingKind::Barracks)] > 0 && corinth_plays && has(ec.forge_bronze, ec.forge_wood)) want = BuildingKind::Forge, any = true;
    // (The doctrines are bought with Athens' Arms, so the Library is for a match they are in.)
    else if (ec.scarce && count[int(BuildingKind::Library)] == 0 && count[int(BuildingKind::Barracks)] > 0 && athens_plays && has(ec.library_bronze, ec.library_wood)) want = BuildingKind::Library, any = true;
    // (The first Tannery is worth Kleos, so it goes up once the town stands, pelts or no pelts.)
    else if (ec.scarce && count[int(BuildingKind::Tannery)] == 0 && count[int(BuildingKind::Barracks)] > 0 && sim.population(player) >= 14 && has(tc.tannery_bronze, tc.tannery_wood)) want = BuildingKind::Tannery, any = true;
    // Room running out and a bar to spare: a house.
    else if (count[int(BuildingKind::Barracks)] > 0 && count[int(BuildingKind::House)] < ec.max_houses && p.adamant > 0 && sim.population(player) + 3 >= sim.population_cap(player) && has(ec.house_bronze, ec.house_wood)) want = BuildingKind::House, any = true;
    else if (count[int(BuildingKind::Sawmill)] == 1 && workers >= 6 && has(ec.scarce ? 10 : 200, 0)) want = BuildingKind::Sawmill, any = true;
    // Scarce: hold the fighters back until the wood and the spear house stand.
    saving_ = ec.scarce && workers >= 2 && (count[int(BuildingKind::Sawmill)] == 0 || (count[int(BuildingKind::Barracks)] == 0 && workers >= 3));
    if (ec.scarce && p.arms < sim.config().doctrine.arms_cost && sim.population(player) >= 12 && p.bronze < 2 * sim.config().athens.arm_price + 4)  // an army stands: put the price of two Arms by
        for (const auto& [id, b] : sim.buildings()) saving_ |= b.kind == BuildingKind::Workshop && b.hp > 0 && b.stock > 0;
    for (size_t i = 0; i < sim.player_count(); ++i) {  // and put silver by for what the Spartan is selling
        const Player& s = *sim.player(uint8_t(i));
        if (s.faction != Faction::Sparta || !ec.scarce || sim.population(player) < 8) continue;
        saving_ |= (s.adamant > 0 && p.bronze < sim.config().adamant.price) || (s.pelts > 0 && p.bronze < sim.config().tannery.pelt_price);
    }
    if (ec.scarce && p.adamant > 0 && count[int(BuildingKind::Pit)] > 0 && p.bronze < sim.price_of(UnitKind::Brute, false).silver) saving_ = true;  // a bar waits: put a Brute's silver by
    if (!any) return;
    for (int i = 0; i < 8; ++i) {
        Command c;
        c.type = Command::Type::Build;
        c.building = uint32_t(want);
        const float ang = float(i) * 0.9f + float(sow_counter_);
        c.target = sim.map().nearest_walkable(anchor + Vec2{std::cos(ang), std::sin(ang)} * 9.0f);
        if (sim.command(player, c) == CommandResult::Ok) return;
    }
}

// Workers only do what they are told, so a bot tells them: one to each site going up, the rest to the Farms, or to the
// mines with a third of them on wood.
void Bot::task_workers(Sim& sim, uint8_t player) {
    const Player& p = *sim.player(player);
    const EconomyConfig& ec = sim.config().economy;
    std::vector<const Unit*> workers;
    std::map<uint32_t, int> on;  // Workers tasked to each job
    for (const auto& [id, u] : sim.units())
        if (u.owner == player && u.kind == UnitKind::Worker && u.hp > 0 && !work_hands_.count(id)) workers.push_back(&u), ++on[u.job];
    auto send = [&](const Unit& u, Vec2 to) {
        Command c;
        c.type = Command::Type::Move;
        c.units = {u.id};
        c.target = to;
        sim.command(player, c);
    };
    for (const auto& [id, b] : sim.buildings()) {
        if (b.owner != player || b.hp <= 0 || b.build_left <= 0 || on[id] > 0) continue;
        const Unit* pick = nullptr;
        auto rank = [&](const Unit& u) { return distance(u.pos, b.pos) + (u.job ? 1000.0f : 0.0f); };  // the idle before the busy
        for (const Unit* u : workers)
            if (!pick || rank(*u) < rank(*pick)) pick = u;
        if (pick) {
            --on[pick->job], ++on[id];
            send(*pick, b.pos);
            return;  // one order per thought: the next look sees it
        }
    }
    auto finished = [&](uint32_t job, BuildingKind kind) {
        const auto it = sim.buildings().find(job);
        return it != sim.buildings().end() && it->second.kind == kind && it->second.build_left <= 0 && it->second.hp > 0;
    };
    // The nearest of this kind of place with room for another Worker.
    auto open_building = [&](const Unit& u, BuildingKind kind, int room) {
        const Building* best = nullptr;
        for (const auto& [id, b] : sim.buildings())
            if (b.owner == player && b.hp > 0 && b.kind == kind && b.build_left <= 0 && on[id] < room && (!best || distance(u.pos, b.pos) < distance(u.pos, best->pos))) best = &b;
        return best;
    };
    auto open_mine = [&](const Unit& u) {
        const Node* best = nullptr;
        for (const auto& [id, n] : sim.nodes())
            if (n.owner == Faction::Thebes && on[id] < tuning::kWorkersPerMine && (!best || distance(u.pos, n.pos) < distance(u.pos, best->pos))) best = &n;
        return best;
    };
    int cutting = 0;
    for (const Unit* u : workers) cutting += finished(u->job, BuildingKind::Sawmill);
    const bool short_of_wood = ec.scarce ? cutting < int(workers.size() + 1) / 3 : ec.tiered && p.wood < p.bronze * 0.6 + 40.0;
    for (const Unit* u : workers) {
        const bool idle = u->job == 0 && u->order == Unit::Order::Idle;
        if (p.faction == Faction::Athens) {
            const auto shop = sim.buildings().find(sim.craftsman());
            const bool ore = shop != sim.buildings().end() && shop->second.ore_thebes + shop->second.ore_merchants > 0;
            const bool at_shop = shop != sim.buildings().end() && u->job == shop->first;
            if (ore && !at_shop && on[shop->first] < sim.config().adamant.craftsman_workers) {  // the bar comes before the Grain
                send(*u, shop->second.pos), ++on[shop->first];
                return;
            }
            if (!idle && !(at_shop && !ore)) continue;
            if (const Building* farm = open_building(*u, BuildingKind::Farm, sim.config().athens.workers_per_farm)) send(*u, farm->pos), ++on[farm->id];
            continue;
        }
        // A fire in the forge and ore to smelt on it: hands to the forge while it burns, and back to work after.
        const Building* forge = theban_forge(sim);
        const bool fire_here = forge && forge->fire > 0 && forge->ore_thebes > 0;
        if (forge && forge->ore_thebes > 0 && forge->fire <= 0 && !sim.merchant().fire_asked) {  // ore and no fire: ask Corinth
            Command ask;
            ask.type = Command::Type::Trade;
            ask.building = kAskFireAct;
            sim.command(player, ask);
        }
        if (fire_here && u->job != forge->id && on[forge->id] < sim.config().adamant.forge_workers) {
            send(*u, forge->pos), ++on[forge->id];
            return;
        }
        if (forge && u->job == forge->id) {
            if (fire_here) continue;
            if (const Node* mine = open_mine(*u)) send(*u, mine->pos), ++on[mine->id];
            continue;
        }
        const bool mining = sim.nodes().count(u->job) > 0;
        if (!idle && !(mining && short_of_wood)) continue;
        if (short_of_wood)
            if (const Building* mill = open_building(*u, BuildingKind::Sawmill, ec.workers_per_sawmill)) {
                send(*u, mill->pos), ++on[mill->id];
                return;  // one miner to the saws at a time
            }
        if (!idle) continue;
        if (const Node* mine = open_mine(*u)) send(*u, mine->pos), ++on[mine->id];
        else if (const Building* mill = open_building(*u, BuildingKind::Sawmill, ec.workers_per_sawmill)) send(*u, mill->pos), ++on[mill->id];
    }
}

// A city takes Corinth's loan when it is short of Silver and has a Trader out to earn it back with.
void Bot::take_loan(Sim& sim, uint8_t player) {
    const Player& p = *sim.player(player);
    if (sim.loan(p.faction).state != LoanState::Offered || p.bronze >= 8) return;
    for (const auto& [id, u] : sim.units()) {
        if (u.owner != player || u.kind != UnitKind::Trader || u.hp <= 0) continue;
        Command c;
        c.type = Command::Type::Trade;
        c.building = kLoanAct;
        sim.command(player, c);
        return;
    }
}

// Traders only run the routes they are given, so a bot gives them: Athens' carry Grain from a Farm, or one goes for
// timber when a forge is bare; Thebes' first buys Athenian Grain, the next works the Exchange or a post.
void Bot::route_traders(Sim& sim, uint8_t player) {
    using Place = Sim::PlaceKind;
    const Player& p = *sim.player(player);
    const AthensConfig& a = sim.config().athens;
    bool bare_forge = false;
    for (const auto& [id, b] : sim.buildings())
        bare_forge |= b.kind == BuildingKind::Workshop && b.owner == player && b.hp > 0 && b.build_left <= 0 && b.timber <= 0 && (b.input >= a.grain_per_arm || b.stock > 0);
    bare_forge |= sim.pact().state == PactState::Running && sim.pact().kind == PactKind::Timber;
    // Thebes sell wood that is piling up, while Athens can pay and have a Workshop short of it.
    bool sell_wood = false;
    if (p.faction == Faction::Thebes && p.wood >= a.timber_reserve + 2 && sim.trade_open(Faction::Thebes, Faction::Athens))
        for (const auto& [id, b] : sim.buildings())
            sell_wood |= b.kind == BuildingKind::Workshop && b.hp > 0 && b.build_left <= 0 && b.timber < a.timber_wanted && sim.player(b.owner)->faction == Faction::Athens &&
                         sim.player(b.owner)->bronze >= a.timber_silver_kept + a.timber_price;
    // Thebes: one Trader runs raw ore while there is any to carry: a couple banked in the forge for the sacred fire,
    // the rest to Athens' Craftsman.
    uint32_t ore_runner = 0, shop = 0;
    if (p.faction == Faction::Thebes) {
        const Building* forge = theban_forge(sim);
        const uint32_t craftsman = sim.trade_open(Faction::Thebes, Faction::Athens) ? sim.craftsman() : 0;
        shop = forge && (forge->ore_thebes < 2 || !craftsman) ? forge->id : craftsman;
    }
    if (shop)
        for (const auto& [id, u] : sim.units()) {
            if (u.owner != player || u.kind != UnitKind::Trader || u.hp <= 0) continue;
            if (u.ore || (u.route[1] == Sim::kOreRun && sim.ore_at_mines() > 0)) {
                ore_runner = id;
                break;
            }
            if (!ore_runner && sim.ore_at_mines() > 0 && u.cargo == 0 && u.timber == 0) ore_runner = id;
        }
    int n = 0;
    for (const auto& [id, u] : sim.units()) {
        if (u.owner != player || u.kind != UnitKind::Trader || u.hp <= 0 || id == offering_cart_ || id == hand_) continue;
        if (id == ore_runner) {
            if (u.route[1] != Sim::kOreRun || (!u.ore && u.route[0] != shop)) {
                Command c;
                c.type = Command::Type::Move;
                c.units = {id};
                c.target = sim.place_pos(shop);
                sim.command(player, c);
            }
            continue;
        }
        const int k = n++;
        const bool hauling = pact_wants(sim, player, PactTask::Cargo);
        const bool on_road = u.route[0] && u.route[1] && Place(u.kinds[0]) == Place::Post && Place(u.kinds[1]) != Place::Port;
        if ((u.cargo > 0 || u.timber > 0) && u.route[0] && !(hauling && on_road)) continue;  // finish the run first
        // The road between a post and the Exchange pays for the walking: the Traders past those with other work run it.
        // (Scarce economy only: a couple of silver is nothing in classic money.)
        // A pact for cargo wants loads delivered, and the road back and forth delivers none: everyone to the port runs.
        const bool road = !hauling && sim.config().economy.scarce && sim.shop().exists() && (p.faction == Faction::Athens ? k >= 2 : k >= 1 && !(k == 1 && sim.pact().state == PactState::Running && sim.pact().kind == PactKind::Grain));
        if (road) {
            if (u.route[0] && Place(u.kinds[0]) == Place::Post && Place(u.kinds[1]) == Place::Exchange) continue;
            if (const uint32_t post = sim.nearest_place(player, Place::Post, u.pos)) {
                Command c;
                c.type = Command::Type::Move;
                c.units = {id};
                c.target = sim.place_pos(post);
                sim.command(player, c);
                c.target = sim.shop().pos;
                c.building = 1;  // (the second end, as Shift does)
                sim.command(player, c);
                continue;
            }
        }
        std::vector<Place> wants;
        if (p.faction == Faction::Athens) {
            if (k == 0 && bare_forge && p.bronze >= a.timber_price) wants = {Place::Sawmill, Place::Farm};
            else wants = {Place::Farm, Place::Post};
        } else {
            const bool hungry = p.wants_rations || (sim.pact().state == PactState::Running && sim.pact().kind == PactKind::Grain);
            if (k == 0 && !hauling && sell_wood && !(sim.pact().state == PactState::Running && sim.pact().kind == PactKind::Grain)) wants = {Place::Sawmill, Place::Farm};
            else if (hauling) wants = {Place::Post, Place::Farm};  // the short run, and the most loads
            else if (k == 0 || hungry) wants = {Place::Farm, Place::Post};
            else if (sim.merchant().warehouse > 0) wants = {Place::Exchange, Place::Post};
            else wants = {Place::Post, Place::Farm};
        }
        for (Place kind : wants) {
            const uint32_t to = sim.nearest_place(player, kind, u.pos);
            if (!to) continue;
            if (u.route[0] && Place(u.kinds[0]) == kind && !(hauling && on_road)) break;  // already on it
            Command c;
            c.type = Command::Type::Move;
            c.units = {id};
            c.target = sim.place_pos(to);
            sim.command(player, c);
            break;
        }
    }
}

// ---- Thebes: raise units, gather a wave, send shields and brutes at the front, runners wide --------

void Bot::do_works(Sim& sim, uint8_t player) {
    const Sim::Deal* work = nullptr;
    for (const auto& d : sim.deals())
        if (d.active && d.target == player && d.terms.task >= PactTask::ShrineWood && d.terms.task != PactTask::BloodPrice && d.terms.task != PactTask::HidePelts) work = &d;  // (the Spartan's is an errand)
    const PactTask task = work ? work->terms.task : PactTask::ShrineWood;
    const bool altar = task == PactTask::Sacrifice || task == PactTask::Tithe;
    for (auto it = work_hands_.begin(); it != work_hands_.end();) {
        const auto u = sim.units().find(*it);
        if (!work || u == sim.units().end() || u->second.hp <= 0) dispatched_.erase(*it), it = work_hands_.erase(it);
        else ++it;
    }
    if (!work) return;
    if (task >= PactTask::NightRaid) return do_quest(sim, player, *work);
    const size_t want = altar ? size_t(std::max(0.0f, float(work->terms.goal) - work->done)) : task == PactTask::Muster ? size_t(work->terms.goal) : 3;
    const auto fits = [&](const Unit& u) {
        if (task == PactTask::Sacrifice) return u.kind == UnitKind::Brute;
        if (task == PactTask::Tithe) return (u.kind == UnitKind::Guard || u.kind == UnitKind::Cutthroat) && !u.giant;
        if (task == PactTask::Muster) return u.kind == UnitKind::Shieldwall || u.kind == UnitKind::Hoplite;
        if (task == PactTask::TollSilver) return is_hired(u.kind);
        return u.kind == UnitKind::Worker;
    };
    for (const auto& [id, u] : sim.units())
        if (work_hands_.size() < want && u.owner == player && u.hp > 0 && fits(u)) work_hands_.insert(id), dispatched_.insert(id);
    const Vec2 site = sim.work_site(work->terms.task);
    for (uint32_t id : work_hands_) {
        const Unit& u = sim.units().at(id);
        if (distance(u.pos, site) <= sim.config().world_events.work_reach - 2.0f) continue;
        if (u.order == Unit::Order::Move && distance(u.goal, site) < 6.0f) continue;  // already on the way
        Command c;
        c.type = Command::Type::Move;
        c.units = {id};
        c.target = site;
        sim.command(player, c);
    }
}

// A quest, as a city or Corinth goes about it: one carrier sent from place to place, a unit to each place at once, or
// whoever can fight sent at the animal.
void Bot::do_quest(Sim& sim, uint8_t player, const Sim::Deal& d) {
    const PactTask task = d.terms.task;
    const bool hunt = task == PactTask::ChimeraHunt;
    const auto fits = [&](const Unit& u) {
        if (task == PactTask::Lyre) return u.kind == UnitKind::Drummer;
        if (task == PactTask::Isthmian) return u.kind == UnitKind::Trader;
        if (hunt) return is_hired(u.kind) || is_fighter(u.kind);
        return u.kind != UnitKind::Trader;
    };
    const size_t want = hunt ? 12 : task == PactTask::Lyre || task == PactTask::League ? size_t(d.terms.goal) : 1;
    if (d.bearer && sim.units().count(d.bearer) && !hunt) work_hands_.insert(d.bearer), dispatched_.insert(d.bearer);
    for (const auto& [id, u] : sim.units())
        if (work_hands_.size() < want && u.owner == player && u.hp > 0 && fits(u)) work_hands_.insert(id), dispatched_.insert(id);
    int place = 0;
    for (uint32_t id : work_hands_) {
        const Unit& u = sim.units().at(id);
        const Vec2 site = task == PactTask::League ? sim.quest_stop(task, place++ % d.terms.goal) : sim.deal_site(d);
        if (distance(u.pos, site) <= (hunt ? 2.0f : sim.config().world_events.work_reach - 2.0f)) continue;
        if (u.order != Unit::Order::Idle && distance(u.goal, site) < 6.0f) continue;  // already on the way
        Command c;
        c.type = hunt ? Command::Type::AttackMove : Command::Type::Move;
        c.units = {id};
        c.target = site;
        sim.command(player, c);
    }
}

void Bot::think_thebes(Sim& sim, uint8_t player) {
    if (clock_ < next_decision_) return;
    next_decision_ = clock_ + 0.5;
    task_workers(sim, player);
    route_traders(sim, player);
    take_loan(sim, player);
    thebes_arms(sim, player);
    thebes_raid(sim, player);
    thebes_doctrine(sim, player);
    // Sign a pact it can meet: silver for the Arms, or a Sawmill (and wood it is willing to sell) for the timber.
    if (const Pact& pact = sim.pact(); pact.state == PactState::Offered && !pact.thebes_signed) {
        bool mill = false;
        for (const auto& [id, b] : sim.buildings()) mill |= b.owner == player && b.hp > 0 && b.kind == BuildingKind::Sawmill;
        bool cart = false;
        for (const auto& [id, u] : sim.units()) cart |= u.owner == player && u.hp > 0 && u.kind == UnitKind::Trader;
        const bool able = pact.kind == PactKind::Arms     ? sim.player(player)->bronze >= 2 * sim.workshop_arm_price()
                          : pact.kind == PactKind::Timber ? mill
                                                          : cart && sim.player(player)->bronze >= double(pact.need * sim.config().athens.farm_price);
        if (able) {
            Command c;
            c.type = Command::Type::Trade;
            c.building = kPactAct;
            sim.command(player, c);
        }
    }
    // An army in the field wants feeding; otherwise the Grain is worth more sold.
    // Unless there is a festival on and Corinth is no threat: then it sells for double.
    const bool festival = sim.merchant().festival_left > 0 && sim.kleos(Faction::Merchants) <= sim.kleos(Faction::Thebes);
    if (const bool eat = sim.population(player) >= 12 && !festival && !pact_wants(sim, player, PactTask::Cargo); eat != sim.player(player)->wants_rations) {
        Command c;
        c.type = Command::Type::Trade;
        c.building = eat ? kRationsAct + 1 : kRationsAct;
        sim.command(player, c);
    }

    // Workers first: Bronze comes from them. Four early, up to six once the mines are ours.
    {
        int workers = 0, queued = 0;
        for (const auto& [id, u] : sim.units())
            if (u.owner == player && u.kind == UnitKind::Worker) ++workers;
        for (const auto& [id, b] : sim.buildings())
            if (b.owner == player)
                for (const auto& q : b.queue) queued += q == UnitKind::Worker;
        const int want = sim.config().economy.scarce ? (saving_ ? 3 : 6) : (clock_ < 120 ? 5 : 8);
        if (workers + queued < want) {
            for (const auto& [id, b] : sim.buildings()) {
                if (b.kind != BuildingKind::ToothField || b.owner != player || b.build_left > 0 || b.queue.size() >= 2) continue;
                Command c;
                c.type = Command::Type::Sow;
                c.building = id;
                c.kind = UnitKind::Worker;
                if (sim.command(player, c) == CommandResult::Ok) break;
            }
        }
    }

    if (sim.config().economy.tiered) thebes_build(sim, player);
    thebes_tower(sim, player);
    thebes_escorts(sim, player);
    thebes_shop(sim, player);

    // Trade: one Trader for Grain and one on the paying road, once there is Bronze to spare; a third when the purse is fat.
    const double k = sim.config().economy.scarce ? 1.0 / 15.0 : 1.0;
    if (sim.player(player)->bronze >= 60 * k && sim.port().exists()) {
        int traders = 0;
        for (const auto& [uid, u] : sim.units()) traders += u.owner == player && u.hp > 0 && u.kind == UnitKind::Trader;
        for (const auto& [bid, b] : sim.buildings())
            if (b.owner == player)
                for (const auto& q : b.queue) traders += q == UnitKind::Trader;
        const int few = sim.config().economy.scarce ? 2 : 1;  // the second runs the paying road
        const bool have = traders >= (sim.player(player)->bronze >= 160 * k ? few + 1 : few);
        if (!have)
            for (const auto& [id, b] : sim.buildings()) {
                if (b.kind != BuildingKind::ToothField || b.owner != player || b.build_left > 0 || b.queue.size() >= 2) continue;
                Command c;
                c.type = Command::Type::Sow;
                c.building = id;
                c.kind = UnitKind::Trader;
                if (sim.command(player, c) == CommandResult::Ok) break;
            }
    }

    // Mix: mostly runners and shieldwalls, a brute now and then to anchor.
    for (const auto& [id, b] : sim.buildings()) {
        if ((saving_ && !(b.kind == BuildingKind::Pit && sim.player(player)->adamant > 0)) || !Sim::raises_units(b.kind) || b.owner != player || b.build_left > 0 || b.queue.size() >= 2) continue;
        Command c;
        c.type = Command::Type::Sow;
        c.building = id;
        const int n = sow_counter_;
        if (sim.config().economy.tiered) {  // each building raises its own troops
            if (b.kind == BuildingKind::ToothField) {
                if (!sim.config().economy.scarce && (sim.player(player)->bronze < 200 || sim.population(player) >= 36) && (sim.upgrade_level(player, Item::ShieldwallDrill) == 0 || sim.upgrade_level(player, Item::BruteDrill) == 0)) continue;  // saving for a sawmill, blueprints and troop houses
                c.kind = UnitKind::Runner;
                int runners = 0;
                bool pit = false;
                for (const auto& [uid, u] : sim.units()) runners += u.owner == player && u.kind == UnitKind::Runner;
                for (const auto& [bid, o] : sim.buildings()) pit |= o.owner == player && (o.kind == BuildingKind::Pit || o.kind == BuildingKind::Barracks) && o.build_left <= 0;
                if (pit && runners >= 12) continue;  // leave room in the city for spears and the Pit's troops
            }
            else if (b.kind == BuildingKind::Barracks) {  // a Slinger to every three spears, counted: the shared sow counter can stick on one
                int spears = 0, slings = 0;
                for (const auto& [uid, u] : sim.units()) spears += u.owner == player && u.kind == UnitKind::Shieldwall, slings += u.owner == player && u.kind == UnitKind::Slinger;
                bool pit = false;
                int drummers = 0;
                for (const auto& [bid, o] : sim.buildings()) pit |= o.owner == player && o.kind == BuildingKind::Pit && o.build_left <= 0;
                for (const auto& [uid, u] : sim.units()) drummers += u.owner == player && u.kind == UnitKind::Drummer;
                if (pit && spears >= 4 && drummers < 3 && sim.unit_unlocked(player, UnitKind::Drummer)) continue;  // the next place is a Drummer's
                c.kind = (spears >= 3 * (slings + 1) && sim.unit_unlocked(player, UnitKind::Slinger)) ? UnitKind::Slinger : UnitKind::Shieldwall;
            }
            else {  // the Pit: three Drummers first, then what adamantium buys (two Ballistas, then Brutes; a waiting tower comes before both)
                int engines = 0, drummers = 0;
                for (const auto& [uid, u] : sim.units()) engines += u.owner == player && u.kind == UnitKind::Ballista, drummers += u.owner == player && u.kind == UnitKind::Drummer;
                const bool drum = sim.unit_unlocked(player, UnitKind::Drummer);
                const bool bar = !sim.config().economy.scarce || (sim.player(player)->adamant > 0 && !tower_wanted_);
                if (drum && (drummers < 3 || (!bar && drummers < 6))) c.kind = UnitKind::Drummer;
                else if (bar) c.kind = engines < 2 && sim.player(player)->adamant > 0 ? UnitKind::Ballista : UnitKind::Brute;
                else continue;
            }
            if (sim.command(player, c) == CommandResult::Ok) ++sow_counter_;
            continue;
        }
        if (style_.brute_every > 0 && n % style_.brute_every == style_.brute_every - 1) c.kind = UnitKind::Brute;
        else if (n % 7 == 3 && sim.unit_unlocked(player, UnitKind::Slinger)) c.kind = UnitKind::Slinger;   // support troops once the build-up is over
        else if (n % 11 == 5 && sim.unit_unlocked(player, UnitKind::Drummer)) c.kind = UnitKind::Drummer;
        else c.kind = (n % 2 == 0) ? UnitKind::Runner : UnitKind::Shieldwall;
        if (sim.command(player, c) == CommandResult::Ok) ++sow_counter_;
    }

    // Expand: a third tooth field once there is Bronze to spare, beside the first one.
    if (style_.expand && sim.player(player)->bronze >= (sim.config().economy.scarce ? 14 : 150)) {
        size_t fields = 0;
        Vec2 anchor;
        for (const auto& [id, b] : sim.buildings())
            if (b.kind == BuildingKind::ToothField && b.owner == player) ++fields, anchor = b.pos;
        if (fields >= 2 && fields < 3) {
            Command c;
            c.type = Command::Type::Build;
            c.target = sim.map().nearest_walkable(anchor + Vec2{noise() > 0 ? 9.0f : -9.0f, 8.0f});
            sim.command(player, c);
        }
    }

    // Beacons: a small squad of fighters holds each one, so the swarm splits into a few posts and a main body.
    if (!sim.beacons().empty() && clock_ > 60) {
        // With a pact for a lit beacon, one squad gets the men first, and more of them: the one nearest home.
        const Beacon* sworn = nullptr;
        if (pact_wants(sim, player, PactTask::BeaconLit))
            for (const Beacon& bc : sim.beacons())
                if (!sworn || distance(bc.pos, sim.map().start("thebes")) < distance(sworn->pos, sim.map().start("thebes"))) sworn = &bc;
        if (sworn)
            for (auto& [id, squad] : beacon_squads_)
                if (id != sworn->id)
                    for (uint32_t u : squad) dispatched_.erase(u);
        if (sworn)
            for (auto& [id, squad] : beacon_squads_)
                if (id != sworn->id) squad.clear();
        // All of them at once stops everyone else scoring: a comeback, so the last is only taken while Thebes are behind.
        const int ours = sim.kleos(Faction::Thebes);
        const bool behind = ours < std::max({sim.kleos(Faction::Sparta), sim.kleos(Faction::Athens), sim.kleos(Faction::Merchants)});
        const Beacon* spare = nullptr;
        if (!behind)
            for (const Beacon& bc : sim.beacons())
                if (!spare || distance(bc.pos, sim.map().start("thebes")) > distance(spare->pos, sim.map().start("thebes"))) spare = &bc;
        if (spare) {
            for (uint32_t u : beacon_squads_[spare->id]) dispatched_.erase(u);
            beacon_squads_[spare->id].clear();
        }
        for (const Beacon& bc : sim.beacons()) {
            if ((sworn && &bc != sworn) || &bc == spare) continue;
            auto& squad = beacon_squads_[bc.id];
            for (auto it = squad.begin(); it != squad.end();) it = (sim.units().count(*it) && sim.units().at(*it).hp > 0) ? std::next(it) : squad.erase(it);
            for (const auto& [id, u] : sim.units()) {
                if (squad.size() >= (sworn ? 10u : 5u)) break;
                if (u.owner != player || u.hp <= 0 || dispatched_.count(id)) continue;
                if (u.kind != UnitKind::Shieldwall && u.kind != UnitKind::Runner && u.kind != UnitKind::Brute) continue;
                squad.insert(id), dispatched_.insert(id);
            }
            if (squad.empty()) continue;
            Command c;
            c.type = Command::Type::AttackMove;
            c.target = bc.pos;
            c.units.assign(squad.begin(), squad.end());
            if (!bc.lit || bc.light > 0) sim.command(player, c);
            else {  // lit: stand guard, reissued so a squad pushed off comes back
                bool far = false;
                for (uint32_t id : squad) far |= distance(sim.units().at(id).pos, bc.pos) > 6.0f;
                if (far) sim.command(player, c);
            }
        }
    }

    // Hold: a runner stands at each mine of ours that nobody works, since only a held mine counts toward Kleos.
    if (sim.season() > sim.config().trade.buildup_seasons) {
        for (const auto& [id, n] : sim.nodes()) {
            uint32_t& guard = mine_guards_[id];
            const auto it = sim.units().find(guard);
            if (guard && (it == sim.units().end() || it->second.hp <= 0 || n.owner != Faction::Thebes)) dispatched_.erase(guard), guard = 0;
            if (n.owner != Faction::Thebes) continue;
            if (!guard) {
                bool held = false;
                for (const auto& [uid, u] : sim.units()) held |= u.owner == player && u.hp > 0 && distance(u.pos, n.pos) <= 8.0f;
                if (held) continue;
                for (const auto& [uid, u] : sim.units())
                    if (u.owner == player && u.kind == UnitKind::Runner && u.hp > 0 && !dispatched_.count(uid)) {
                        guard = uid, dispatched_.insert(uid);
                        break;
                    }
            }
            if (!guard || distance(sim.units().at(guard).pos, n.pos) <= 5.0f) continue;
            Command c;
            c.type = Command::Type::Move;
            c.target = n.pos;
            c.units = {guard};
            sim.command(player, c);
        }
    }

    // Claim: a pair of runners walks to the nearest mine that is nobody's (the far half of the map).
    if (style_.expand) {
        for (auto it = claimers_.begin(); it != claimers_.end();)
            it = sim.units().count(*it) ? std::next(it) : claimers_.erase(it);
        const Vec2 home0 = sim.map().start("thebes");
        const Node* target = nullptr;
        for (const auto& [id, n] : sim.nodes())
            if (n.owner != Faction::Thebes && (!target || distance(n.pos, home0) < distance(target->pos, home0))) target = &n;
        if (target && claimers_.size() < 2) {
            for (const auto& [id, u] : sim.units())
                if (u.owner == player && u.kind == UnitKind::Runner && !dispatched_.count(id) && claimers_.size() < 2) {
                    claimers_.insert(id);
                    dispatched_.insert(id);
                }
        }
        if (target && !claimers_.empty()) {
            Command c;
            c.type = Command::Type::Move;
            c.target = target->pos;
            c.units.assign(claimers_.begin(), claimers_.end());
            sim.command(player, c);
        } else if (!target && !claimers_.empty()) {
            Command c;  // everything is claimed: come home and join the next wave
            c.type = Command::Type::Move;
            c.target = sim.map().start("thebes");
            c.units.assign(claimers_.begin(), claimers_.end());
            sim.command(player, c);
            for (uint32_t id : claimers_) dispatched_.erase(id);
            claimers_.clear();
        }
    }

    contest_event(sim, player);

    if (clock_ < next_orders_) return;
    next_orders_ = clock_ + style_.order_period;

    // Go for the nearest Spartan Standard; otherwise take the nearest mine Thebes does not hold, or the middle of the
    // map. (Never the Spartan's start: armies parked there killed him as fast as he stood up.)
    const Vec2 home = sim.map().start("thebes");
    Vec2 goal = sim.shop().exists() ? sim.shop().pos : (home + sim.map().start("sparta")) * 0.5f;
    float near_mine = 1e30f;
    for (const auto& [nid, n] : sim.nodes())
        if (n.owner != Faction::Thebes && distance(n.pos, home) < near_mine) near_mine = distance(n.pos, home), goal = n.pos;
    float best = 1e30f;
    for (const auto& [id, b] : sim.buildings()) {
        if (b.kind != BuildingKind::Standard) continue;
        const float d = distance(b.pos, home);
        if (d < best) best = d, goal = b.pos;
    }

    auto send = [&](const std::vector<uint32_t>& ids, Command::Type type, Vec2 target) {
        for (size_t i = 0; i < ids.size(); i += 64) {
            Command c;
            c.type = type;
            c.target = target;
            c.units.assign(ids.begin() + long(i), ids.begin() + long(std::min(ids.size(), i + 64)));
            sim.command(player, c);
        }
    };
    auto alive = [&](std::vector<uint32_t>& ids) {
        ids.erase(std::remove_if(ids.begin(), ids.end(), [&](uint32_t id) { return sim.units().count(id) == 0; }), ids.end());
    };

    // A Drummer raised after its wave was mustered joins one still forming, or one near enough to catch: it never
    // crosses the map alone.
    for (auto w = waves_.rbegin(); w != waves_.rend(); ++w) {
        const std::vector<uint32_t>& front = w->anchors.empty() ? w->swarm : w->anchors;
        const auto lead = front.empty() ? sim.units().end() : sim.units().find(front.front());
        if (lead == sim.units().end()) continue;
        for (const auto& [id, u] : sim.units())
            if (u.owner == player && u.kind == UnitKind::Drummer && !dispatched_.count(id) && (!w->launched || distance(u.pos, lead->second.pos) < 40.0f))
                w->drums.push_back(id), dispatched_.insert(id);
    }

    // Waves in flight: march to a staging point (units are different speeds, so they would
    // otherwise arrive one at a time and die one at a time), then hit together.
    for (Wave& w : waves_) {
        alive(w.anchors);
        alive(w.swarm);
        alive(w.drums);
        const std::vector<uint32_t>& front = w.anchors.empty() ? w.swarm : w.anchors;
        if (!front.empty() && !w.drums.empty()) {  // well inside earshot, and the fighters between them and trouble
            Vec2 middle{0, 0};
            for (uint32_t id : front) middle = middle + sim.units().at(id).pos;
            middle = middle * (1.0f / float(front.size()));
            send(w.drums, Command::Type::Move, sim.map().nearest_walkable(middle - normalized(goal - middle) * 7.0f));
        }
        if (w.launched) {
            // The army marches at the Drummers' pace: whoever has got well ahead of them stops until they are up.
            std::set<uint32_t> waiting;
            if (!w.drums.empty()) {
                Vec2 beat{0, 0};
                for (uint32_t id : w.drums) beat = beat + sim.units().at(id).pos;
                beat = beat * (1.0f / float(w.drums.size()));
                Command halt;
                halt.type = Command::Type::Stop;
                for (auto* ids : {&w.anchors, &w.swarm})
                    for (uint32_t id : *ids) {
                        const Unit& u = sim.units().at(id);
                        const float lead = distance(beat, goal) - distance(u.pos, goal);
                        if (lead <= 10.0f || distance(u.pos, beat) > 120.0f) continue;  // (too far gone to be worth waiting)
                        waiting.insert(id);
                        if (u.order == Unit::Order::AttackMove && halt.units.size() < 64) halt.units.push_back(id);
                    }
                if (!halt.units.empty()) sim.command(player, halt);
            }
            // stragglers that went idle join the attack
            Command regroup;
            regroup.type = Command::Type::AttackMove;
            regroup.target = goal;
            for (auto* ids : {&w.anchors, &w.swarm})
                for (uint32_t id : *ids)
                    if (sim.units().at(id).order == Unit::Order::Idle && !waiting.count(id) && regroup.units.size() < 64) regroup.units.push_back(id);
            if (!regroup.units.empty()) sim.command(player, regroup);
            continue;
        }
        int total = 0, ready = 0;
        for (uint32_t id : w.anchors) ++total, ready += distance(sim.units().at(id).pos, w.stage) < 16.0f;
        for (uint32_t id : w.swarm) ++total, ready += distance(sim.units().at(id).pos, w.stage_flank) < 16.0f;
        bool drums_up = true;  // and it does not set out ahead of its Drummers
        for (uint32_t id : w.drums) drums_up &= distance(sim.units().at(id).pos, w.stage) < 24.0f;
        if (total > 0 && ((ready * 10 >= total * 8 && drums_up) || clock_ - w.t0 > (w.drums.empty() ? 45.0 : 90.0))) {
            w.launched = true;
            send(w.anchors, Command::Type::AttackMove, goal);
            send(w.swarm, Command::Type::AttackMove, goal);
        }
    }
    for (const Wave& w : waves_)
        if (w.anchors.empty() && w.swarm.empty())
            for (uint32_t id : w.drums) dispatched_.erase(id);  // nobody left to drum for: they join the next wave
    waves_.erase(std::remove_if(waves_.begin(), waves_.end(), [](const Wave& w) { return w.anchors.empty() && w.swarm.empty(); }), waves_.end());

    // A new wave forms once enough units stand at home.
    std::vector<uint32_t> fresh;
    for (const auto& [id, u] : sim.units())
        if (u.owner == player && is_fighter(u.kind) && !dispatched_.count(id)) fresh.push_back(id);  // Traders stay at their trade
    if (int(fresh.size()) < style_.wave_size) return;

    Wave w;
    w.t0 = clock_;
    for (uint32_t id : fresh) {
        const UnitKind kind = sim.units().at(id).kind;
        (kind == UnitKind::Runner ? w.swarm : kind == UnitKind::Drummer ? w.drums : w.anchors).push_back(id);
        dispatched_.insert(id);
    }
    // Staging point: 60 m short of the goal along the real route.
    w.stage = goal;
    {
        const auto route = sim.map().find_path(home, goal);
        float remaining = 60.0f;
        Vec2 at = goal;
        for (size_t i = route.size(); i-- > 0;) {
            const Vec2 from = i > 0 ? route[i - 1] : home;
            const float seg = distance(route[i], from);
            if (seg >= remaining) {
                at = route[i] + normalized(from - route[i]) * remaining;
                break;
            }
            remaining -= seg;
            at = from;
        }
        w.stage = sim.map().nearest_walkable(at);
    }
    w.stage_flank = w.stage;
    if (style_.flank) {
        const Vec2 dir = normalized(goal - w.stage);
        const Vec2 side{-dir.y, dir.x};
        const float sgn = noise() > 0 ? 1.0f : -1.0f;
        const Vec2 wp = sim.map().nearest_walkable(w.stage + side * (sgn * 24.0f));
        if (sim.map().path_length(w.stage, wp) >= 0 && sim.map().path_length(w.stage, wp) < 80.0f) w.stage_flank = wp;
    }
    send(w.anchors, Command::Type::Move, w.stage);
    send(w.swarm, Command::Type::Move, w.stage_flank);
    send(w.drums, Command::Type::Move, w.stage);
    waves_.push_back(std::move(w));
}

}  // namespace gorgo::game
