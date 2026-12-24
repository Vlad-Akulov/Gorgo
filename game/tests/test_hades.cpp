// Hades, the trial layer (hades.h).
#include <memory>

#include "gorgo/game/bots.h"
#include "gorgo/game/maze_host.h"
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

const Vec2 kShift{kMazeWorldX, 0};

struct Under {
    Sim sim{arena(), SimConfig{}};
    MazeHost host{1, 0, true};
    uint8_t sp = 0, th = 0;
    uint32_t hero = 0;
    Under() {
        sp = sim.add_player(Faction::Sparta, "s", false);
        th = sim.add_player(Faction::Thebes, "t", false);
        sim.begin_match();
        hero = sim.player(sp)->hero;
        std::vector<MazePortal> gates{{{40.0f, 40.0f}, host.entrance_positions()[0]}};
        sim.set_maze(host.map(), gates);
        sim.open_hades({80.0f, 80.0f});
    }
    void run(double seconds) {
        for (int i = 0, n = int(seconds * sim.config().tick_hz); i < n; ++i) sim.tick();
    }
    void use() {
        HeroInput in;
        in.buttons = kBtnUse;
        sim.set_hero_input(sp, in);
        sim.tick();
        sim.set_hero_input(sp, HeroInput{});
        sim.tick();
    }
    const Hero& h() const { return sim.heroes().at(hero); }
    void die(Vec2 at) {
        const uint32_t u = sim.spawn_unit(th, UnitKind::Runner, at);
        sim.damage_unit_for_tests(u, 100000, sp);
        run(0.1);
    }
    void stand(Vec2 local) { sim.teleport_hero(hero, local + kShift); }
    void gather() {
        const Vec2 rest = sim.shades().at(0).pos;
        sim.teleport_hero(hero, rest);
        run(0.1);
    }
    void bronze(double b) { const_cast<Player*>(sim.player(th))->bronze = b; }
};

}  // namespace

TEST(hades_the_cavern_is_one_piece_from_the_way_down_to_the_throne) {
    const MazeHost host{1, 0, true};
    const auto path = host.map()->find_path({hades::kArriveX, hades::kArriveY}, {hades::kThroneX, hades::kThroneY}, 0.4f);
    CHECK(!path.empty());
    CHECK(distance(path.back(), {hades::kThroneX, hades::kThroneY}) < 2.0f);
    CHECK(!host.map()->walkable({216.0f, 88.0f}));  // the Styx between the fords
    CHECK(MazeHost(1, 0).map()->width() < hades::kWestEdge);  // and none of it without the trial switched on
}

TEST(hades_a_fallen_city_soldier_waits_there_and_the_spartan_can_lead_him) {
    Under r;
    CHECK(r.sim.shades().empty());
    r.die({120.0f, 120.0f});
    CHECK_EQ(r.sim.shades().size(), size_t(1));
    CHECK(in_hades(r.sim.shades()[0].pos));
    r.gather();
    CHECK_EQ(r.sim.shades()[0].follows, r.hero);
    r.stand({hades::kArriveX, hades::kArriveY - 10});
    r.run(10);
    CHECK(distance(r.sim.shades()[0].pos, r.h().pos) < 3.0f);
}

TEST(hades_use_at_the_mouth_goes_down_and_back_up_and_the_city_buys_its_man_back) {
    Under r;
    r.die({120.0f, 120.0f});
    r.sim.teleport_hero(r.hero, r.sim.hades_mouth_pos());
    r.use();
    CHECK(in_hades(r.h().pos));
    r.gather();
    r.bronze(1000);
    const size_t units = r.sim.units().size();
    const double purse = r.sim.player(r.sp)->drachma, city = r.sim.player(r.th)->bronze;
    r.stand({hades::kArriveX, hades::kArriveY});
    r.use();
    CHECK(!in_maze(r.h().pos));
    CHECK(r.sim.shades().empty());
    CHECK(r.sim.units().size() == units + 1);
    CHECK(r.sim.player(r.sp)->drachma > purse);
    CHECK(r.sim.player(r.th)->bronze < city);
}

TEST(hades_a_city_that_cannot_pay_leaves_him_waiting) {
    Under r;
    r.die({120.0f, 120.0f});
    r.gather();
    r.bronze(0);
    r.stand({hades::kArriveX, hades::kArriveY});
    r.use();
    CHECK_EQ(r.sim.shades().size(), size_t(1));
    CHECK_EQ(r.sim.shades()[0].follows, 0u);
}

TEST(hades_shades_given_at_the_throne_are_worth_kleos) {
    Under r;
    r.die({120.0f, 120.0f});
    r.gather();
    const int before = r.sim.kleos(Faction::Sparta);
    r.stand({hades::kThroneX, hades::kThroneY + 2});
    r.use();
    CHECK(r.sim.shades().empty());
    CHECK_EQ(r.sim.kleos(Faction::Sparta), before + 1);
}

TEST(hades_a_bot_that_takes_the_seat_down_there_goes_back_up) {
    Under r;
    r.stand({hades::kThroneX, hades::kThroneY + 6});  // as far from the way up as it gets, over the river
    r.sim.set_bot(r.sp, true);
    Bot bot(3);
    for (int i = 0; i < 60 * 60 && in_maze(r.h().pos) && r.h().alive; ++i) {
        bot.think(r.sim, r.sp);
        r.sim.tick();
    }
    CHECK(!in_maze(r.h().pos));
}
