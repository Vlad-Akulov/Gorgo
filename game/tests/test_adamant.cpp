// Raw adamantium (docs/features/adamantium.md): dug up in Theban mines or shipped to the dock, carried to Athens'
// Craftsman and refined there, a bar each.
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
    static SimConfig cfg(float dig_s) {
        SimConfig c;
        c.economy.scarce = true;
        apply_scarce(c);
        c.match_seconds = 3000.0f;
        c.kleos_goal = 100000;
        c.adamant.ore_dig_s = dig_s;
        return c;
    }
    explicit Rig(float dig_s = 6.0f) : sim(arena(), cfg(dig_s)) {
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
    CHECK_EQ(int(r.p(r.me).bronze), 10);
    CHECK(r.trade(r.me, MerchantAction::Ore) == CommandResult::QueueFull);  // one on the way at a time
    const uint32_t cart = r.sim.spawn_unit_for_tests(r.me, UnitKind::Trader, r.sim.port().pos + Vec2{0, -10.0f});
    CHECK(r.order(r.me, {cart}, shop->pos) == CommandResult::Ok);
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

TEST(bots_run_both_ore_routes) {
    Rig r(60.0f);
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
