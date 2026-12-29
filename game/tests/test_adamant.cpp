// Raw adamantium (docs/features/adamantium.md): dug up in Theban mines or shipped to the dock, carried to Athens'
// Craftsman and refined there, a bar each.
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <memory>

#include "gorgo/game/bots.h"
#include "gorgo/game/sim.h"
#include "test.h"

using namespace gorgo::game;

namespace {

std::shared_ptr<const GameMap> arena() {
    std::string err;
    auto m = GameMap::load_file(std::string(GORGO_TEST_DATA) + "/test_arena.json", &err);
    if (!m) gorgo::test::fail(__FILE__, __LINE__, "cannot load arena: " + err);
    return std::make_shared<const GameMap>(std::move(*m));
}

struct Rig {
    Sim sim;
    uint8_t th = 0, at = 0, me = 0;
    static SimConfig cfg(float dig_s, bool fires, bool relic) {
        SimConfig c;
        if (!fires) c.trade.beacons.count = 0;
        c.economy.scarce = true;
        apply_scarce(c);
        c.match_seconds = 3000.0f;
        c.kleos_goal = 100000;
        c.adamant.ore_dig_s = dig_s;
        c.world_events.enabled = false;  // nothing random: these follow one ore from end to end
        c.objectives.relic_wake_s = relic ? 0.0f : 100000.0f;  // in play from the start, as most bot timings here assume
        return c;
    }
    explicit Rig(float dig_s = 6.0f, bool fires = true, bool relic = true) : sim(arena(), cfg(dig_s, fires, relic)) {
        th = sim.add_player(Faction::Thebes, "t", false);
        at = sim.add_player(Faction::Athens, "a", false);
        me = sim.add_player(Faction::Merchants, "m", false);
        sim.begin_match();
    }
    Player& p(uint8_t i) { return *const_cast<Player*>(sim.player(i)); }
    void run(double seconds) {
        for (int i = 0, n = int(seconds * sim.config().tick_hz); i < n; ++i) sim.tick();
    }
    CommandResult order(uint8_t who, std::vector<uint32_t> units, Vec2 to) {
        Command c;
        c.type = Command::Type::Move;
        c.units = std::move(units);
        c.target = to;
        return sim.command(who, c);
    }
    CommandResult trade(uint8_t who, MerchantAction a, float x = 0) {
        Command c;
        c.type = Command::Type::Trade;
        c.building = uint32_t(a);
        c.target = {x, 0};
        return sim.command(who, c);
    }
    Vec2 town(uint8_t who) const {
        for (const auto& [id, b] : sim.buildings())
            if (b.owner == who) return b.pos;
        return {};
    }
    // Athens' Craftsman, raised and finished beside one of its people.
    const Building* craftsman() {
        p(at).bronze = 100;
        for (float d = 6.0f; d < 30.0f; d += 4.0f)
            for (float a = 0; a < 6.2f; a += 0.7f) {
                Command c;
                c.type = Command::Type::Build;
                c.building = 10;
                c.target = town(at) + Vec2{std::cos(a), std::sin(a)} * d;
                if (sim.command(at, c) == CommandResult::Ok) {
                    CHECK(order(at, workers(at, 1, c.target), c.target) == CommandResult::Ok);  // a builder raises it
                    run(40);
                    return &sim.buildings().at(sim.craftsman());
                }
            }
        gorgo::test::fail(__FILE__, __LINE__, "nowhere to raise the Craftsman");
        return nullptr;
    }
    std::vector<uint32_t> workers(uint8_t who, int n, Vec2 at_spot) {
        std::vector<uint32_t> out;
        for (int i = 0; i < n; ++i) out.push_back(sim.spawn_unit_for_tests(who, UnitKind::Worker, at_spot + Vec2{float(i), 1.0f}));
        return out;
    }
};

}  // namespace

TEST(ore_turns_up_only_while_theban_workers_are_in_a_mine_and_two_is_the_most) {
    Rig r;
    r.run(30);
    CHECK_EQ(r.sim.ore_at_mines(), 0);  // nobody underground
    const Vec2 mine = r.sim.nodes().begin()->second.pos;
    CHECK(r.order(r.th, r.workers(r.th, 3, mine), mine) == CommandResult::Ok);
    r.run(60);
    CHECK(r.sim.ore_at_mines() >= 1);
    CHECK(r.sim.ore_at_mines() <= 2);
}

TEST(theban_ore_refined_at_the_craftsman_gives_both_cities_a_bar) {
    Rig r(100000.0f);
    const Building* shop = r.craftsman();
    const uint32_t mine_id = r.sim.nodes().begin()->first;
    const Vec2 mine = r.sim.nodes().begin()->second.pos;
    r.sim.dig_ore_for_tests(mine_id);
    const uint32_t trader = r.sim.spawn_unit_for_tests(r.th, UnitKind::Trader, mine + Vec2{12.0f, 0});
    CHECK(r.order(r.th, {trader}, shop->pos) == CommandResult::Ok);  // one order covers both ends
    r.run(200);
    CHECK_EQ(shop->ore_thebes, 1);
    CHECK(!r.sim.units().at(trader).ore);
    CHECK_EQ(r.p(r.th).adamant, 0);  // unrefined until Workers are put on it
    const auto hands = r.workers(r.at, 4, shop->pos);
    r.order(r.at, hands, shop->pos);
    CHECK_EQ(r.sim.hands_on(shop->id), 3);  // the fourth is refused
    r.run(40);
    CHECK_EQ(shop->ore_thebes, 0);
    CHECK_EQ(r.p(r.th).adamant, 1);
    CHECK_EQ(r.p(r.at).adamant, 1);
}

TEST(ore_is_lost_with_the_trader_that_carries_it) {
    Rig r(100000.0f);
    const Building* shop = r.craftsman();
    const uint32_t mine_id = r.sim.nodes().begin()->first;
    const Vec2 mine = r.sim.nodes().begin()->second.pos;
    r.sim.dig_ore_for_tests(mine_id);
    const uint32_t trader = r.sim.spawn_unit_for_tests(r.th, UnitKind::Trader, mine + Vec2{2.0f, 0});
    CHECK(r.order(r.th, {trader}, mine) == CommandResult::Ok);  // the mine with ore in it means the same run
    r.run(10);
    CHECK(r.sim.units().at(trader).ore);
    Command c;
    c.type = Command::Type::Disband;
    c.units = {trader};
    CHECK(r.sim.command(r.th, c) == CommandResult::Ok);
    r.run(1);
    CHECK_EQ(r.sim.ore_at_mines(), 0);
    CHECK_EQ(shop->ore_thebes, 0);
}

TEST(merchants_ship_ore_in_carry_it_over_and_sell_their_bar) {
    Rig r(100000.0f);
    const Building* shop = r.craftsman();
    CHECK(r.sim.port().exists());
    r.p(r.me).bronze = 40;
    CHECK(r.trade(r.me, MerchantAction::Ore) == CommandResult::Ok);
    CHECK_EQ(int(r.p(r.me).bronze), 36);
    CHECK(r.trade(r.me, MerchantAction::Ore) == CommandResult::QueueFull);  // one on the way at a time
    const uint32_t cart = r.sim.spawn_unit_for_tests(r.me, UnitKind::Trader, r.sim.port().pos + Vec2{0, -10.0f});
    CHECK(r.order(r.me, {cart}, shop->pos) == CommandResult::Ok);
    const_cast<Unit&>(r.sim.units().at(cart)).hp = 1000000;  // (beasts on the road are not what is tested)
    r.run(260);  // it waits at the dock for the landing, then walks it over at half speed
    CHECK_EQ(shop->ore_merchants, 1);
    const int athens_before = r.p(r.at).adamant;
    r.order(r.at, r.workers(r.at, 3, shop->pos), shop->pos);
    r.run(15);
    CHECK_EQ(r.p(r.at).adamant, athens_before + 1);
    CHECK_EQ(r.p(r.me).adamant, 1);
    r.p(r.th).bronze = 3;
    CHECK(r.trade(r.me, MerchantAction::SellBar, 1) == CommandResult::CannotAfford);
    r.p(r.th).bronze = 12;
    const double purse = r.p(r.me).bronze;
    CHECK(r.trade(r.me, MerchantAction::SellBar, 1) == CommandResult::Ok);
    CHECK_EQ(r.p(r.th).adamant, 1);
    CHECK_EQ(r.p(r.me).adamant, 0);
    CHECK_EQ(int(r.p(r.me).bronze - purse), 10);
    r.p(r.me).adamant = 1, r.p(r.th).adamant = 2, r.p(r.th).bronze = 50;  // a city with bars to spare is not charged
    CHECK(r.trade(r.me, MerchantAction::SellBar, 1) == CommandResult::QueueFull);
    CHECK_EQ(int(r.p(r.th).bronze), 50);
}

namespace {
// A Theban forge, finished, beside their town.
const Building* raise_forge(Rig& r) {
    r.p(r.th).bronze = 100, r.p(r.th).wood = 100;
    for (float d = 6.0f; d < 30.0f; d += 4.0f)
        for (float a = 0; a < 6.2f; a += 0.7f) {
            Command c;
            c.type = Command::Type::Build;
            c.building = uint32_t(BuildingKind::Forge);
            c.target = r.town(r.th) + Vec2{std::cos(a), std::sin(a)} * d;
            if (r.sim.command(r.th, c) != CommandResult::Ok) continue;
            CHECK(r.order(r.th, r.workers(r.th, 1, c.target), c.target) == CommandResult::Ok);
            r.run(60);
            for (const auto& [id, b] : r.sim.buildings())
                if (b.kind == BuildingKind::Forge && b.build_left <= 0) return &b;
        }
    gorgo::test::fail(__FILE__, __LINE__, "nowhere to raise the forge");
    return nullptr;
}

// A Theban Trader carries the ore from a mine to the forge.
void stock_forge(Rig& r, const Building* forge) {
    const int had = forge->ore_thebes;
    const uint32_t mine = r.sim.nodes().begin()->first;
    r.sim.dig_ore_for_tests(mine);
    const uint32_t trader = r.sim.spawn_unit_for_tests(r.th, UnitKind::Trader, forge->pos + Vec2{0, -3.0f});
    CHECK(r.order(r.th, {trader}, r.sim.nodes().at(mine).pos) == CommandResult::Ok);
    for (int i = 0; i < 3000 && forge->ore_thebes == had; ++i) r.run(0.1);
    CHECK_EQ(forge->ore_thebes, had + 1);
    CHECK_EQ(r.sim.ore_at_mines(), 0);
}

// Corinth buys a fire and sends a caravan from beside the dock to the forge; returns it once the fire is delivered.
uint32_t bring_fire(Rig& r, const Building* forge) {
    r.p(r.me).bronze = 40;
    CHECK(r.trade(r.me, MerchantAction::Fire) == CommandResult::Ok);
    CHECK(r.trade(r.me, MerchantAction::Fire) == CommandResult::QueueFull);
    const uint32_t cart = r.sim.spawn_unit_for_tests(r.me, UnitKind::Trader, r.sim.port().pos + Vec2{0, -8.0f});
    const_cast<Unit&>(r.sim.units().at(cart)).hp = 1000000;  // (beasts on the road are not what is tested)
    CHECK(r.order(r.me, {cart}, forge->pos) == CommandResult::Ok);
    for (int i = 0; i < 2400 && forge->fire <= 0; ++i) r.run(0.1);
    CHECK(forge->fire > 0);
    CHECK(r.sim.units().at(cart).fire <= 0);
    return cart;
}
}  // namespace

TEST(sacred_fire_smelts_every_stored_ore_and_corinth_carries_its_bars_home) {
    Rig r(100000.0f);
    const Building* forge = raise_forge(r);
    stock_forge(r, forge);
    stock_forge(r, forge);
    const uint32_t cart = bring_fire(r, forge);
    CHECK(forge->fire > r.sim.config().adamant.fire_s - 5.0f);  // the walk costs none of it
    r.run(5);
    CHECK_EQ(r.p(r.th).adamant, 0);  // nothing without Workers
    const auto hands = r.workers(r.th, 4, forge->pos);
    r.order(r.th, hands, forge->pos);
    CHECK_EQ(r.sim.hands_on(forge->id), 3);
    r.run(25);
    CHECK_EQ(r.p(r.th).adamant, 2);
    CHECK_EQ(forge->ore_thebes, 0);
    CHECK_EQ(forge->bars_merchants, 2);
    CHECK_EQ(r.p(r.me).adamant, 0);  // theirs only once it is home
    r.run(r.sim.config().adamant.fire_s);
    for (int i = 0; i < 240 && r.p(r.me).adamant == 0; ++i) r.run(1);
    CHECK_EQ(r.p(r.me).adamant, 2);
    CHECK_EQ(forge->bars_merchants, 0);
}

TEST(sacred_fire_goes_out_and_thebes_keep_their_ore) {
    Rig r(100000.0f);
    const Building* forge = raise_forge(r);
    stock_forge(r, forge);
    bring_fire(r, forge);
    r.run(r.sim.config().adamant.fire_s + 1);
    CHECK(forge->fire <= 0);
    CHECK_EQ(forge->ore_thebes, 1);
    CHECK_EQ(r.p(r.th).adamant, 0);
}

TEST(corinth_is_not_charged_for_cargo_nobody_can_take) {
    Rig r(100000.0f);
    r.p(r.me).bronze = 100;
    CHECK(r.trade(r.me, MerchantAction::Ore) == CommandResult::NotAllowed);   // no Craftsman yet
    CHECK(r.trade(r.me, MerchantAction::Fire) == CommandResult::NotAllowed);  // no forge yet
    CHECK_EQ(int(r.p(r.me).bronze), 100);
    r.craftsman();
    raise_forge(r);
    CHECK(r.trade(r.me, MerchantAction::Ore) == CommandResult::Ok);
    CHECK(r.trade(r.me, MerchantAction::Fire) == CommandResult::Ok);
}

TEST(a_dead_caravan_says_who_killed_it_and_what_it_carried) {
    Rig r(100000.0f);
    for (const uint8_t killer : {r.th, uint8_t(255)}) {
        const uint32_t cart = r.sim.spawn_unit_for_tests(r.me, UnitKind::Trader, r.sim.port().pos + Vec2{0, -8.0f});
        const_cast<Unit&>(r.sim.units().at(cart)).cargo = 3;
        r.sim.take_events();
        r.sim.damage_unit_for_tests(cart, 100000, killer);
        bool said = false;
        for (const Event& e : r.sim.take_events())
            if (e.type == Event::Type::Raided) {
                said = true;
                CHECK_EQ(int(e.dir.x), killer == 255 ? 0 : int(Faction::Thebes));
                CHECK_EQ(e.value, 3);
            }
        CHECK(said);
    }
}

TEST(thebes_ask_for_the_fire_and_a_bot_corinth_buys_it) {
    Rig r(100000.0f);
    Command ask;
    ask.type = Command::Type::Trade;
    ask.building = kAskFireAct;
    CHECK(r.sim.command(r.th, ask) == CommandResult::Invalid);  // no forge to bring it to
    raise_forge(r);
    CHECK(r.sim.command(r.th, ask) == CommandResult::Ok);
    CHECK(r.sim.merchant().fire_asked);
    CHECK(r.sim.command(r.th, ask) == CommandResult::Ok);  // again takes it back
    CHECK(!r.sim.merchant().fire_asked);
    CHECK(r.sim.command(r.th, ask) == CommandResult::Ok);
    r.p(r.me).bronze = r.sim.config().adamant.fire_price;  // only just enough, and no ore waiting yet
    Bot corinth(4);
    for (int i = 0; i < 100 && r.sim.merchant().fire_asked; ++i) corinth.think(r.sim, r.me), r.sim.tick();
    CHECK(!r.sim.merchant().fire_asked);
    CHECK(r.sim.merchant().fire_due > 0);
    CHECK(r.sim.command(r.th, ask) == CommandResult::QueueFull);
}

TEST(thebes_request_for_the_fire_goes_with_the_forge) {
    Rig r(100000.0f);
    const Building* forge = raise_forge(r);
    Command ask;
    ask.type = Command::Type::Trade;
    ask.building = kAskFireAct;
    CHECK(r.sim.command(r.th, ask) == CommandResult::Ok);
    r.sim.damage_building_for_tests(forge->id, 100000, 255);
    r.sim.tick();
    CHECK(!r.sim.merchant().fire_asked);
}

TEST(bots_run_the_sacred_fire) {
    // No watch-fires, and no Palladium: a bot Corinth with a horde goes to war over either, which shuts the route.
    Rig r(60.0f, false, false);
    raise_forge(r);  // (when a bot raises its own turns on how the whole match ran; the route is what is tested here)
    Bot thebes(2), corinth(4);
    int smelted = 0, home = 0;
    for (int i = 0, n = int(1500 * r.sim.config().tick_hz); i < n; ++i) {
        thebes.think(r.sim, r.th);
        corinth.think(r.sim, r.me);
        r.sim.tick();
        for (const Event& e : r.sim.take_events())
            if (e.type == Event::Type::Adamant) smelted += e.a == kFireSmelted, home += e.a == kBarHome;
    }
    std::printf("fire smelts %d, bars home %d, ore %d\n", smelted, home, r.sim.ore_at_mines());
    CHECK(smelted > 0);
    CHECK(home > 0);
}

TEST(bots_run_both_ore_routes) {
    Rig r(60.0f, false);  // no watch-fires: all lit, Athens and Corinth go to war over them, which shuts the route (test_fires.cpp)
    Bot thebes(2), athens(3), corinth(4);
    int refined[2] = {};
    for (int i = 0, n = int(1500 * r.sim.config().tick_hz); i < n; ++i) {
        thebes.think(r.sim, r.th);
        athens.think(r.sim, r.at);
        corinth.think(r.sim, r.me);
        r.sim.tick();
        for (const Event& e : r.sim.take_events())
            if (e.type == Event::Type::Adamant && e.a == kOreRefined) ++refined[e.value == int(Faction::Merchants)];
    }
    std::printf("bars refined with Thebes %d, with Corinth %d; craftsman %d, ore at mines %d, Corinth silver %.0f\n", refined[0], refined[1], int(r.sim.craftsman() != 0),
                r.sim.ore_at_mines(), r.sim.player(r.me)->bronze);
    CHECK(refined[0] > 0);
    CHECK(refined[1] > 0);
}

TEST(doctrines_and_city_orders_need_a_library_in_the_scarce_economy) {
    Rig r;
    r.sim.give_arms_for_tests(r.th, 2);
    Command phalanx, dear, market;
    phalanx.type = dear.type = market.type = Command::Type::Trade;
    phalanx.building = 1;
    dear.building = kArmsPolicyAct + uint32_t(ArmsPolicy::Dear);
    market.building = kForgeAct + 1;
    CHECK(r.sim.command(r.th, phalanx) == CommandResult::Locked);
    CHECK(r.sim.command(r.at, dear) == CommandResult::Ok);  // the price of Arms is set at the Workshop
    CHECK(r.sim.command(r.at, market) == CommandResult::Ok);  // where the Grain goes is trade, and needs none
    CHECK_EQ(r.p(r.th).arms, 2);  // nothing is paid for a refusal

    for (const uint8_t who : {r.th, r.at}) {
        r.p(who).bronze = 100, r.p(who).wood = 100;
        bool built = false;
        for (float a = 0; a < 6.2f && !built; a += 0.5f) {
            Command c;
            c.type = Command::Type::Build;
            c.building = uint32_t(BuildingKind::Library);
            c.target = r.town(who) + Vec2{std::cos(a), std::sin(a)} * 9.0f;
            built = r.sim.command(who, c) == CommandResult::Ok;
            if (built) {
                CHECK_EQ(r.sim.library_of(who), 0u);  // not until it stands
                r.order(who, r.workers(who, 1, c.target), c.target);
                CHECK(r.sim.command(who, c) == CommandResult::Invalid);  // one each
            }
        }
        CHECK(built);
    }
    r.run(40);
    CHECK(r.sim.library_of(r.th) != 0);
    CHECK(r.sim.library_of(r.at) != 0);
    CHECK(r.sim.command(r.th, phalanx) == CommandResult::Ok);
}

TEST(bot_cities_raise_libraries) {
    Rig r;
    Bot thebes(2), athens(3);
    for (int i = 0, n = int(1500 * r.sim.config().tick_hz); i < n && (!r.sim.library_of(r.th) || !r.sim.library_of(r.at)); ++i) {
        thebes.think(r.sim, r.th);
        athens.think(r.sim, r.at);
        r.sim.tick();
    }
    CHECK(r.sim.library_of(r.th) != 0);
    CHECK(r.sim.library_of(r.at) != 0);
}

namespace {

// A scarce match with Athens' Library standing and silver to spend.
void athens_library(Rig& r) {
    Building b;
    b.id = r.sim.reserve_ids(1);
    b.kind = BuildingKind::Library;
    b.faction = Faction::Thebes;
    b.owner = r.at;
    b.pos = r.town(r.at) + Vec2{9.0f, 0};
    b.hp = 500;
    r.sim.add_building_for_tests(b);
    r.p(r.at).bronze = 100;
}

CommandResult stratagem(Rig& r, uint32_t which) {
    Command c;
    c.type = Command::Type::Trade;
    c.building = which;
    return r.sim.command(r.at, c);
}

uint32_t first_of(Rig& r, uint8_t owner, BuildingKind kind) {
    for (const auto& [id, b] : r.sim.buildings())
        if (b.owner == owner && b.kind == kind) return id;
    return 0;
}

}  // namespace

TEST(athenian_stratagems_need_the_library_and_hold_one_at_a_time) {
    Rig r;
    r.p(r.at).bronze = 100;
    CHECK(stratagem(r, kPublicPorters) == CommandResult::Locked);
    athens_library(r);
    CHECK(stratagem(r, kPublicPorters) == CommandResult::Ok);
    CHECK_EQ(r.p(r.at).bronze, 100.0 - r.sim.config().stratagem.porters_silver);
    CHECK(stratagem(r, kMegarianDecree) == CommandResult::QueueFull);
    CHECK_EQ(r.sim.doctrine_of(r.at), int(kPublicPorters));
    r.run(r.sim.config().doctrine.duration_s + 1);
    CHECK_EQ(r.sim.doctrine_of(r.at), 0);
    r.run(r.sim.config().doctrine.cooldown_s + 1);
    CHECK(stratagem(r, kMegarianDecree) == CommandResult::Ok);
    CHECK(r.sim.decreed());
}

TEST(public_porters_carry_grain_to_the_workshop_with_no_trader) {
    Rig r;
    athens_library(r);
    const uint32_t farm = first_of(r, r.at, BuildingKind::Farm), shop = first_of(r, r.at, BuildingKind::Workshop);
    CHECK(farm != 0 && shop != 0);
    r.sim.give_grain_to_farm_for_tests(farm, 6);
    CHECK(stratagem(r, kPublicPorters) == CommandResult::Ok);
    r.run(20);
    const Building& w = r.sim.buildings().at(shop);
    CHECK_EQ(r.sim.buildings().at(farm).stock, 0);
    CHECK(w.input + w.stock * r.sim.config().athens.grain_per_arm >= 5);  // taken in, and worked into Arms
}

TEST(megarian_decree_turns_corinths_caravans_from_the_port) {
    Rig r;
    athens_library(r);
    const uint32_t cart = r.sim.spawn_unit_for_tests(r.me, UnitKind::Trader, r.sim.port().pos);
    r.sim.give_cargo_for_tests(cart, 3);
    CHECK(stratagem(r, kMegarianDecree) == CommandResult::Ok);
    const double before = r.p(r.me).bronze;
    CHECK(r.order(r.me, {cart}, r.sim.port().pos) == CommandResult::Ok);
    r.run(20);
    CHECK_EQ(r.sim.units().at(cart).cargo, 3);
    CHECK_EQ(r.p(r.me).bronze, before);
    r.run(r.sim.config().doctrine.duration_s);  // it lapses, and the waiting cargo is sold
    CHECK_EQ(r.sim.units().at(cart).cargo, 0);
    CHECK(r.p(r.me).bronze > before);
}

TEST(arms_convoy_sends_thebes_what_a_doctrine_takes) {
    Rig r;
    athens_library(r);
    const uint32_t shop = first_of(r, r.at, BuildingKind::Workshop);
    r.p(r.th).bronze = 100;
    CHECK(stratagem(r, kArmsConvoy) == CommandResult::CannotAfford);  // the Workshop is empty
    r.sim.give_stock_for_tests(shop, 5);
    const double paid = r.p(r.at).bronze;
    CHECK(stratagem(r, kArmsConvoy) == CommandResult::Ok);
    CHECK_EQ(r.p(r.th).arms, 2);
    CHECK_EQ(r.sim.buildings().at(shop).stock, 3);
    CHECK_EQ(r.p(r.at).bronze, paid + 2 * r.sim.workshop_arm_price());
}

TEST(the_athenian_bot_takes_a_stratagem) {
    Rig r;
    athens_library(r);
    r.sim.give_grain_to_farm_for_tests(first_of(r, r.at, BuildingKind::Farm), 8);
    Bot athens(3);
    athens.think(r.sim, r.at);
    CHECK(r.sim.doctrine_of(r.at) != 0);
}

namespace {
// Corinth with Hermes' Monopoly (any pact task would do to get there).
void bless_corinth(Rig& r) {
    r.sim.offer_pact(r.me, {PactTask::Monsters, 1, PactBoon::Monopoly, 1});
    r.sim.deal_reply_for_tests(r.me, true);
    r.sim.summon_beast_for_tests(r.town(r.th));
    r.sim.hit_beast_for_tests(r.sim.beasts().rbegin()->first, 100000, r.me);
    r.sim.tick();
}
// What Corinth is paid while Athens sells one cargo at the port.
double corinth_from_athens_sale(bool monopoly, bool decree, bool porters) {
    Rig r;
    athens_library(r);
    if (monopoly) {
        bless_corinth(r);
        CHECK(r.sim.blessed(r.me, PactBoon::Monopoly));
    }
    r.p(r.at).bronze = 500;
    if (decree) CHECK(stratagem(r, kMegarianDecree) == CommandResult::Ok);
    const double before = r.p(r.me).bronze;
    if (porters) {
        r.p(r.at).market_first = true;
        r.sim.give_grain_to_farm_for_tests(first_of(r, r.at, BuildingKind::Farm), 6);
        r.sim.give_grain_to_workshop_for_tests(first_of(r, r.at, BuildingKind::Workshop), 100);  // wants no more
        CHECK(stratagem(r, kPublicPorters) == CommandResult::Ok);
    } else {
        const uint32_t trader = r.sim.spawn_unit_for_tests(r.at, UnitKind::Trader, r.sim.port().pos);
        r.sim.give_cargo_for_tests(trader, 8);
        CHECK(r.order(r.at, {trader}, r.sim.port().pos) == CommandResult::Ok);
    }
    r.run(20);
    return r.p(r.me).bronze - before;
}
}  // namespace

TEST(hermes_monopoly_counts_the_porters_sales) { CHECK(corinth_from_athens_sale(true, false, true) > corinth_from_athens_sale(false, false, true)); }

TEST(megarian_decree_keeps_athens_sales_from_hermes_monopoly) {
    CHECK(corinth_from_athens_sale(true, false, false) > 0.0);
    CHECK_EQ(corinth_from_athens_sale(true, true, false), 0.0);
}

TEST(a_house_costs_a_bar_and_makes_room_for_five_in_either_city) {
    Rig r(100000.0f);
    for (const uint8_t who : {r.th, r.at}) {
        Command c;
        c.type = Command::Type::Build;
        c.building = uint32_t(BuildingKind::House);
        r.p(who).bronze = 100, r.p(who).wood = 100, r.p(who).adamant = 0;
        const size_t cap = r.sim.population_cap(who);
        bool up = false;
        for (float d = 6.0f; d < 30.0f && !up; d += 4.0f)
            for (float a = 0; a < 6.2f && !up; a += 0.7f) {
                c.target = r.town(who) + Vec2{std::cos(a), std::sin(a)} * d;
                r.p(who).adamant = 0;
                CHECK(r.sim.command(who, c) != CommandResult::Ok);  // no bar, no house
                r.p(who).adamant = 1;
                up = r.sim.command(who, c) == CommandResult::Ok;
            }
        CHECK(up);
        CHECK_EQ(r.p(who).adamant, 0);
        CHECK(r.sim.population_cap(who) == cap);  // not until it stands
        CHECK(r.order(who, r.workers(who, 1, c.target), c.target) == CommandResult::Ok);
        r.run(60);
        CHECK(r.sim.population_cap(who) == cap + 5);
    }
}

// Seen as the fire lying at the dock for six minutes: the bot's last caravan was dead and its silver went on ships first.
TEST(a_bot_corinth_with_no_caravan_left_raises_one_for_a_paid_fire_before_anything_else) {
    Rig r(100000.0f);
    const Building* forge = raise_forge(r);
    stock_forge(r, forge);
    r.p(r.me).bronze = 90;  // a ship would take 80 of it
    CHECK(r.trade(r.me, MerchantAction::Fire) == CommandResult::Ok);
    Bot corinth(4);
    for (int i = 0, n = int(200 * r.sim.config().tick_hz); i < n && forge->fire <= 0; ++i) corinth.think(r.sim, r.me), r.sim.tick();
    CHECK(forge->fire > 0);
}
