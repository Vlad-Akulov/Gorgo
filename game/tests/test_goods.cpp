// Goods: beasts drop them, the Spartan sells them to the shop or to a Theban Trader, loaded Traders walk to the port.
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

void run(Sim& s, double seconds) {
    for (int i = 0, n = int(seconds * s.config().tick_hz); i < n; ++i) s.tick();
}

struct Rig {
    Sim sim;
    uint8_t sp = 0, th = 0;
    uint32_t hero = 0;
    static SimConfig cfg() {
        SimConfig c;
        c.trade.has_port_spot = true;
        c.trade.post_count = 0;  // (the trade posts are tested in test_merchants.cpp)
        c.trade.port_spot = {100.0f, 130.0f};
        return c;
    }
    Rig() : sim(arena(), cfg()) {
        sp = sim.add_player(Faction::Sparta, "s", false);
        th = sim.add_player(Faction::Thebes, "t", false);
        sim.begin_match();
        sim.set_bot(th, false);
        hero = sim.player(sp)->hero;
    }
    Player* player(uint8_t i) { return const_cast<Player*>(sim.player(i)); }
    CommandResult sell(uint8_t who, uint32_t target = 0) {
        Command c;
        c.type = Command::Type::Sell;
        c.building = target;
        return sim.command(who, c);
    }
};

// A city's Trader does nothing until ordered: onto a place, and it works that route.
void order(Sim& s, uint8_t player, uint32_t unit, Vec2 to, bool then = false) {
    Command c;
    c.type = Command::Type::Move;
    c.units = {unit};
    c.target = to;
    c.building = then;
    CHECK(s.command(player, c) == CommandResult::Ok);
}

}  // namespace

TEST(goods_a_dead_beast_drops_goods) {
    Rig r;
    const uint32_t id = r.sim.beasts().begin()->first;
    CHECK(r.sim.hit_beast_for_tests(id, 100000, r.sp));
    CHECK_EQ(r.sim.goods(r.sp), r.sim.config().trade.goods_per_beast);
}

TEST(goods_the_shop_buys_them_cheaply_and_only_when_the_hero_is_there) {
    Rig r;
    r.sim.give_goods_for_tests(r.sp, 5);
    CHECK(r.sell(r.sp) == CommandResult::OutOfReach);
    CHECK(r.sim.teleport_hero(r.hero, r.sim.shop().pos));
    const double before = r.player(r.sp)->drachma;
    CHECK(r.sell(r.sp) == CommandResult::Ok);
    CHECK_EQ(r.sim.goods(r.sp), 0);
    CHECK(r.player(r.sp)->drachma >= before + 5 * r.sim.config().trade.shop_goods_drachma);
    CHECK(r.sell(r.sp) == CommandResult::Invalid);  // nothing left
    CHECK(r.sell(r.th) == CommandResult::NotAllowed);
}

TEST(goods_a_trader_pays_more_and_carries_them_to_the_port_for_bronze) {
    Rig r;
    const TradeConfig& t = r.sim.config().trade;
    const Vec2 at = {100.0f, 100.0f};
    CHECK(r.sim.teleport_hero(r.hero, at));
    const uint32_t tr = r.sim.spawn_unit(r.th, UnitKind::Trader, at + Vec2{2.0f, 0});
    r.sim.give_goods_for_tests(r.sp, 5);
    r.player(r.th)->bronze = 100;
    const double drachma = r.player(r.sp)->drachma;
    CHECK(r.sell(r.sp, tr) == CommandResult::Ok);
    CHECK_EQ(r.sim.goods(r.sp), 0);
    CHECK_EQ(r.sim.units().at(tr).cargo, 5);
    CHECK_EQ(r.player(r.th)->bronze, 100.0 - 5 * t.trader_buy_bronze);
    CHECK(r.player(r.sp)->drachma >= drachma + 5 * t.trader_goods_drachma);
    const double bronze = r.player(r.th)->bronze;
    run(r.sim, 5);
    CHECK_EQ(r.sim.units().at(tr).cargo, 5);  // it holds them until it is sent somewhere
    order(r.sim, r.th, tr, r.sim.port().pos);
    run(r.sim, 40);
    CHECK_EQ(r.sim.port().sold, 5);
    CHECK(r.player(r.th)->bronze >= bronze + 5 * t.port_bronze);  // (plus any mining income)
}

TEST(goods_a_trader_refuses_what_it_cannot_carry_or_pay_for_or_reach) {
    Rig r;
    const Vec2 at = {100.0f, 100.0f};
    CHECK(r.sim.teleport_hero(r.hero, at));
    const uint32_t tr = r.sim.spawn_unit(r.th, UnitKind::Trader, at + Vec2{30.0f, 0});
    r.sim.give_goods_for_tests(r.sp, 4);
    CHECK(r.sell(r.sp, tr) == CommandResult::OutOfReach);
    CHECK(r.sim.teleport_hero(r.hero, r.sim.units().at(tr).pos));
    r.player(r.th)->bronze = 0;
    CHECK(r.sell(r.sp, tr) == CommandResult::CannotAfford);
    CHECK(r.sell(r.sp, 99999) == CommandResult::Invalid);
    CHECK_EQ(r.sim.goods(r.sp), 4);
}

TEST(goods_killing_a_loaded_trader_is_plunder) {
    Rig r;
    const Vec2 at = {100.0f, 100.0f};
    CHECK(r.sim.teleport_hero(r.hero, at));
    const uint32_t tr = r.sim.spawn_unit(r.th, UnitKind::Trader, at + Vec2{2.0f, 0});
    r.sim.give_goods_for_tests(r.sp, 3);
    r.player(r.th)->bronze = 100;
    CHECK(r.sell(r.sp, tr) == CommandResult::Ok);
    CHECK_EQ(r.sim.goods(r.sp), 0);
    r.sim.hurt_unit(tr, 100000, r.sp);
    CHECK_EQ(r.sim.goods(r.sp), 3);
}

TEST(goods_the_theban_bot_raises_a_trader) {
    Sim sim(arena(), Rig::cfg());
    sim.add_player(Faction::Sparta, "s", false);
    const uint8_t th = sim.add_player(Faction::Thebes, "t", true);
    sim.begin_match();
    Bot bot(3);
    int traders = 0;
    for (int i = 0; i < 60 * 240 && traders == 0; ++i) {
        bot.think(sim, th);
        sim.tick();
        for (const auto& [id, u] : sim.units()) traders += u.kind == UnitKind::Trader;
    }
    CHECK(traders > 0);
}
