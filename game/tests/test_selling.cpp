// Every place the Spartan can sell: what is paid for leaves his pack, and stays gone.
#include <memory>

#include "gorgo/game/sim.h"
#include "test.h"

using namespace gorgo::game;

namespace {

struct Rig {
    Sim sim;
    uint8_t sp = 0, th = 0, at = 0;
    uint32_t hero = 0;
    static std::shared_ptr<const GameMap> arena() {
        std::string err;
        auto m = GameMap::load_file(std::string(GORGO_TEST_DATA) + "/test_arena.json", &err);
        if (!m) gorgo::test::fail(__FILE__, __LINE__, "cannot load arena: " + err);
        return std::make_shared<const GameMap>(std::move(*m));
    }
    static SimConfig cfg() {
        SimConfig c;
        c.match_seconds = 3000.0f;
        c.trade.has_port_spot = true;
        c.trade.port_spot = {100.0f, 130.0f};
        return c;
    }
    Rig() : sim(arena(), cfg()) {
        sp = sim.add_player(Faction::Sparta, "s", false);
        th = sim.add_player(Faction::Thebes, "t", false);
        at = sim.add_player(Faction::Athens, "a", false);
        sim.begin_match();
        hero = sim.player(sp)->hero;
    }
    CommandResult sell(uint32_t where) {
        Command c;
        c.type = Command::Type::Sell;
        c.building = where;
        return sim.command(sp, c);
    }
    // Stands where he sold for a few seconds: nothing may come back.
    void stays_empty() {
        for (int i = 0, n = int(5 * sim.config().tick_hz); i < n; ++i) sim.tick();
        CHECK_EQ(sim.goods(sp), 0);
        CHECK(sell(0) != CommandResult::Ok);
    }
};

}  // namespace

TEST(selling_at_a_trade_post_cannot_be_repeated_with_the_same_goods) {
    Rig r;
    CHECK(!r.sim.posts().empty());
    const Vec2 post = r.sim.posts().front().pos;
    CHECK(r.sim.teleport_hero(r.hero, post));
    r.sim.tick();  // he helps himself to what the post grew, which is fair
    r.sim.give_goods_for_tests(r.sp, 3);
    CHECK(r.sell(0) == CommandResult::Ok);
    CHECK_EQ(r.sim.goods(r.sp), 0);
    r.stays_empty();
}

TEST(selling_at_a_trade_post_pays_double_under_the_olympic_truce) {
    double got[2];
    for (int truce = 0; truce < 2; ++truce) {
        Rig r;
        CHECK(r.sim.teleport_hero(r.hero, r.sim.posts().front().pos));
        if (truce) r.sim.start_world_event(WorldEventKind::OlympicTruce);
        for (int i = 0, n = int((r.sim.config().world_events.truce_warn_s + 1) * r.sim.config().tick_hz); i < n; ++i) r.sim.tick();
        CHECK(r.sim.teleport_hero(r.hero, r.sim.posts().front().pos));
        r.sim.give_goods_for_tests(r.sp, 3);
        const double before = r.sim.player(r.sp)->drachma;
        CHECK(r.sell(0) == CommandResult::Ok);
        got[truce] = r.sim.player(r.sp)->drachma - before;
    }
    CHECK(got[0] > 0);
    CHECK_EQ(got[1], 2 * got[0]);
}

TEST(selling_at_the_dock_takes_the_goods) {
    Rig r;
    CHECK(r.sim.teleport_hero(r.hero, r.sim.port().pos));
    r.sim.give_goods_for_tests(r.sp, 5);
    CHECK(r.sell(0) == CommandResult::Ok);
    r.stays_empty();
}

TEST(selling_over_the_exchange_counter_takes_the_goods) {
    Rig r;
    CHECK(r.sim.teleport_hero(r.hero, r.sim.shop().pos));
    r.sim.give_goods_for_tests(r.sp, 5);
    CHECK(r.sell(0) == CommandResult::Ok);
    r.stays_empty();
}

TEST(selling_to_a_trader_on_the_road_takes_the_goods) {
    Rig r;
    const Vec2 road{100.0f, 100.0f};
    CHECK(r.sim.teleport_hero(r.hero, road));
    const uint32_t cart = r.sim.spawn_unit(r.th, UnitKind::Trader, road + Vec2{2.0f, 0.0f});
    r.sim.give_silver_for_tests(r.th, 500);
    r.sim.give_goods_for_tests(r.sp, 5);
    CHECK(r.sell(cart) == CommandResult::Ok);
    CHECK_EQ(r.sim.goods(r.sp), 0);
    CHECK(r.sell(cart) != CommandResult::Ok);
}

TEST(selling_pelts_and_adamantium_takes_exactly_what_the_city_pays_for) {
    for (const uint32_t where : {kPeltsToThebes, kPeltsToAthens, kAdamantToThebes, kAdamantToAthens}) {
        Rig r;
        CHECK(r.sim.teleport_hero(r.hero, r.sim.shop().pos));
        r.sim.give_silver_for_tests(r.th, 5000);
        r.sim.give_silver_for_tests(r.at, 5000);
        const bool pelts = where == kPeltsToThebes || where == kPeltsToAthens;
        if (pelts) r.sim.give_pelts_for_tests(r.sp, 2);
        else r.sim.give_adamant_for_tests(r.sp, 2);
        CHECK(r.sell(where) == CommandResult::Ok);
        CHECK_EQ(pelts ? r.sim.player(r.sp)->pelts : r.sim.player(r.sp)->adamant, 0);
        CHECK(r.sell(where) != CommandResult::Ok);
    }
}

TEST(selling_into_the_merchants_warehouse_takes_the_goods) {
    Rig r;
    CHECK(r.sim.add_player(Faction::Merchants, "m", false) != 255);
    CHECK(r.sim.teleport_hero(r.hero, r.sim.shop().pos));
    r.sim.give_goods_for_tests(r.sp, 5);
    CHECK(r.sell(0) == CommandResult::Ok);
    CHECK_EQ(r.sim.merchant().warehouse, 5);
    r.stays_empty();
}
