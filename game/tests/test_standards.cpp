// The Spartan's Standard (docs/features/standards.md): ordered, collected at the dock, carried, planted, taken.
#include <memory>

#include "gorgo/game/sim.h"
#include "gorgo/game/weapons.h"
#include "test.h"

using namespace gorgo::game;

namespace {
std::shared_ptr<const GameMap> island() {
    std::string err;
    auto m = GameMap::load_file(std::string(GORGO_MAPS_DIR) + "/proto0.json", &err);
    if (!m) gorgo::test::fail(__FILE__, __LINE__, "cannot load map: " + err);
    return std::make_shared<const GameMap>(std::move(*m));
}
struct Rig {
    Sim sim;
    uint8_t sp, th;
    static SimConfig cfg() {
        SimConfig c;
        c.match_seconds = 3000.0f;
        c.kleos_goal = 100000;
        return c;
    }
    Rig() : sim(island(), cfg()) {
        sp = sim.add_player(Faction::Sparta, "s", false);
        th = sim.add_player(Faction::Thebes, "t", false);
        sim.begin_match();
    }
    void run(double s) {
        for (int i = 0, n = int(s * sim.config().tick_hz); i < n; ++i) sim.tick();
    }
    Hero& hero() { return const_cast<Hero&>(sim.heroes().begin()->second); }
    const Player& me() { return *sim.player(sp); }
    void press_plant() {
        HeroInput in;
        in.buttons = 0;
        sim.set_hero_input(sp, in);
        run(0.1);
        in.buttons = kBtnPlant;
        sim.set_hero_input(sp, in);
        run(0.1);
    }
    const Building* standing() const {
        for (const auto& [id, b] : sim.buildings())
            if (b.kind == BuildingKind::Standard && b.hp > 0) return &b;
        return nullptr;
    }
};
}  // namespace

TEST(standard_is_ordered_lands_at_the_dock_and_is_taken_up_there) {
    Rig r;
    r.sim.give_drachma_for_tests(r.sp, 100);
    r.hero().pos = r.sim.shop().pos;
    Command buy;
    buy.type = Command::Type::Buy;
    buy.building = kStandardItem;
    CHECK(r.sim.command(r.sp, buy) == CommandResult::Ok);
    CHECK(r.me().banner == Banner::Coming);
    CHECK(r.sim.command(r.sp, buy) == CommandResult::Invalid);  // one at a time
    r.run(26.0);
    CHECK(r.me().banner == Banner::Waiting);
    r.hero().pos = r.me().banner_at;
    r.run(0.1);
    CHECK(r.me().banner == Banner::Carried);
}

TEST(standard_dropped_when_he_dies_can_be_trampled_by_a_foe) {
    Rig r;
    r.sim.give_standard_for_tests(r.sp);
    const Vec2 field = r.hero().pos;
    r.sim.hurt_hero(r.hero().id, 100000, 0);
    r.run(0.1);
    CHECK(r.me().banner == Banner::Fallen);
    const int kleos = r.sim.kleos(Faction::Thebes);
    r.sim.spawn_unit_for_tests(r.th, UnitKind::Runner, field);
    r.run(6.5);
    CHECK(r.me().banner == Banner::None);
    CHECK(r.sim.kleos(Faction::Thebes) >= kleos + 10);
}

TEST(standard_planted_is_taken_by_holding_its_ground_not_by_blows) {
    Rig r;
    r.sim.give_standard_for_tests(r.sp);
    r.press_plant();
    CHECK(r.standing() != nullptr);
    const Vec2 at = r.standing()->pos;
    r.hero().pos = at + Vec2{30, 0};
    r.sim.spawn_unit_for_tests(r.th, UnitKind::Runner, at);
    r.run(3.0);
    CHECK(r.standing() != nullptr);
    CHECK(r.standing()->hp < 400);  // half way: the bar says so
    r.run(3.5);
    CHECK(r.standing() == nullptr);
    CHECK_EQ(int(r.me().standards), 0);
}

TEST(standard_by_a_trade_post_takes_a_toll_of_passing_traders) {
    Rig r;
    CHECK(!r.sim.posts().empty());
    r.sim.give_standard_for_tests(r.sp);
    r.hero().pos = r.sim.posts()[0].pos + Vec2{-1.5f, 0};
    r.hero().yaw = 0;
    r.press_plant();
    CHECK(r.standing() != nullptr);
    CHECK(r.sim.standard_claim(*r.standing()) == Claim::Post);
    const Vec2 at = r.standing()->pos;
    r.hero().pos = at + Vec2{60, 0};
    r.sim.give_silver_for_tests(r.th, 10);
    r.sim.give_drachma_for_tests(r.sp, 0);
    r.sim.spawn_unit_for_tests(r.th, UnitKind::Trader, at + Vec2{2, 0});
    r.run(1.0);
    CHECK(r.sim.player(r.sp)->drachma >= 5);
}

TEST(standard_is_neither_taken_nor_takes_a_toll_under_the_olympic_truce) {
    Rig r;
    r.sim.give_standard_for_tests(r.sp);
    r.hero().pos = r.sim.posts()[0].pos + Vec2{-1.5f, 0};
    r.hero().yaw = 0;
    r.press_plant();
    CHECK(r.standing() != nullptr);
    const Vec2 at = r.standing()->pos;
    r.hero().pos = at + Vec2{60, 0};
    r.sim.start_world_event(WorldEventKind::OlympicTruce);
    r.run(11.0);
    CHECK(r.sim.truce_on());
    r.sim.give_drachma_for_tests(r.sp, 0);
    r.sim.spawn_unit_for_tests(r.th, UnitKind::Runner, at);
    r.sim.spawn_unit_for_tests(r.th, UnitKind::Trader, at + Vec2{2, 0});
    r.run(10.0);
    CHECK(r.standing() != nullptr);
    CHECK_EQ(r.sim.player(r.sp)->drachma, 0);  // no toll taken
    CHECK(r.sim.truce_holds(r.th, r.sp));
}
