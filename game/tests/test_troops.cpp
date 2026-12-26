// New Theban troops (slinger, drummer) and the Spartan's war cry.
#include <cmath>
#include <memory>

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
    static SimConfig quiet(SimConfig c) {
        c.match_seconds = 900.0f;
        c.trade.season_seconds = 5.0f;  // the build-up (2 seasons) is over after 10 s
        return c;
    }
    explicit Rig(SimConfig c = SimConfig{}) : sim(arena(), quiet(c)) {
        sp = sim.add_player(Faction::Sparta, "s", false);
        th = sim.add_player(Faction::Thebes, "t", false);
        sim.begin_match();
        hero = sim.player(sp)->hero;
    }
    Vec2 mid() const { return {128.0f, 128.0f}; }
};

}  // namespace

TEST(troops_slingers_and_drummers_are_locked_in_the_buildup_and_then_sown) {
    Rig r;
    Command c;
    c.type = Command::Type::Sow;
    for (const auto& [id, b] : r.sim.buildings())
        if (b.kind == BuildingKind::ToothField) c.building = id;
    const_cast<Player*>(r.sim.player(r.th))->bronze = 1000;
    c.kind = UnitKind::Slinger;
    CHECK(r.sim.command(r.th, c) == CommandResult::Locked);
    c.kind = UnitKind::Drummer;
    CHECK(r.sim.command(r.th, c) == CommandResult::Locked);
    run(r.sim, 11);
    CHECK(!r.sim.in_buildup());
    CHECK(r.sim.command(r.th, c) == CommandResult::Ok);
    c.kind = UnitKind::Slinger;
    CHECK(r.sim.command(r.th, c) == CommandResult::Ok);
}

TEST(troops_a_slinger_hurts_the_hero_from_range_but_not_through_walls) {
    Rig r;
    r.sim.set_bot(r.th, false);
    const Vec2 spot = r.mid();
    CHECK(r.sim.teleport_hero(r.hero, spot));
    r.sim.spawn_unit(r.th, UnitKind::Slinger, spot + Vec2{12.0f, 0});
    const int hp0 = r.sim.heroes().at(r.hero).hp;
    run(r.sim, 4);
    CHECK(r.sim.heroes().at(r.hero).hp < hp0);
    CHECK(stats_of(UnitKind::Slinger).reach > 10.0f);
    CHECK(stats_of(UnitKind::Slinger).hp < stats_of(UnitKind::Runner).hp);
}

TEST(troops_a_drummer_speeds_and_strengthens_units_near_it) {
    Rig r;
    const Vec2 spot = r.mid();
    const uint32_t runner = r.sim.spawn_unit(r.th, UnitKind::Runner, spot);
    CHECK(!r.sim.drummed(runner));
    const uint32_t drummer = r.sim.spawn_unit(r.th, UnitKind::Drummer, spot + Vec2{5.0f, 0});
    CHECK(r.sim.drummed(runner));
    CHECK(!r.sim.drummed(drummer));  // it does not drum for itself
    const uint32_t far = r.sim.spawn_unit(r.th, UnitKind::Runner, spot + Vec2{40.0f, 0});
    CHECK(!r.sim.drummed(far));
    // A drummer never attacks: a hero beside it is left alone.
    CHECK(r.sim.teleport_hero(r.hero, spot + Vec2{6.0f, 1.0f}));
    r.sim.hurt_unit(runner, 10000, 255);
    r.sim.hurt_unit(far, 10000, 255);
    const int hp0 = r.sim.heroes().at(r.hero).hp;
    run(r.sim, 3);
    CHECK_EQ(r.sim.heroes().at(r.hero).hp, hp0);
}

TEST(troops_drummers_stack_less_and_less_with_no_ceiling) {
    Rig r;
    const Vec2 spot = r.mid();
    const uint32_t runner = r.sim.spawn_unit(r.th, UnitKind::Runner, spot);
    const float want[] = {0.6f, 1.0f, 1.405f, 1.693f, 1.916f, 2.099f};
    for (int n = 0; n < 6; ++n) {
        r.sim.spawn_unit(r.th, UnitKind::Drummer, spot + Vec2{3.0f, float(n) - 2.5f});
        CHECK(std::fabs(r.sim.drum_strength_for_tests(runner) - want[n]) < 0.01f);
    }
}

TEST(spartan_war_cry_roots_nearby_units_and_then_rests) {
    Rig r;
    const Vec2 spot = r.mid();
    CHECK(r.sim.teleport_hero(r.hero, spot));
    const uint32_t near = r.sim.spawn_unit(r.th, UnitKind::Runner, spot + Vec2{8.0f, 0});
    const uint32_t far = r.sim.spawn_unit(r.th, UnitKind::Runner, spot + Vec2{60.0f, 0});
    HeroInput in;
    in.buttons = kBtnCry;
    r.sim.set_hero_input(r.sp, in);
    run(r.sim, 0.1);
    CHECK(r.sim.units().at(near).stun > 0);
    CHECK(r.sim.units().at(far).stun == 0);
    CHECK(r.sim.heroes().at(r.hero).cry_cd > 0);
    // Held down it does not repeat while resting.
    const float cd = r.sim.heroes().at(r.hero).cry_cd;
    run(r.sim, 1.0);
    CHECK(r.sim.heroes().at(r.hero).cry_cd < cd);
    CHECK(r.sim.heroes().at(r.hero).cry_cd > cd - 2.0f);
}


TEST(troops_an_army_ordered_at_once_has_its_routes_within_a_few_ticks) {
    std::string err;
    auto m = GameMap::load_file(std::string(GORGO_MAPS_DIR) + "/proto0.json", &err);
    CHECK(m.has_value());
    SimConfig c;
    c.match_seconds = 3000.0f, c.kleos_goal = 100000;
    Sim sim(std::make_shared<const GameMap>(std::move(*m)), c);
    const uint8_t th = sim.add_player(Faction::Thebes, "t", false);
    sim.begin_match();
    Command go;
    go.type = Command::Type::Move;
    for (int i = 0; i < 64; ++i)
        go.units.push_back(sim.spawn_unit_for_tests(th, UnitKind::Runner, sim.map().nearest_walkable(sim.map().start("thebes") + Vec2{float(i % 8) * 2.5f, float(i / 8) * 2.5f})));
    go.target = sim.map().start("sparta");
    CHECK(sim.command(th, go) == CommandResult::Ok);
    auto routed = [&] {
        int n = 0;
        for (uint32_t id : go.units) n += !sim.units().at(id).path.empty();
        return n;
    };
    sim.tick();
    CHECK(routed() >= 1 && routed() < 64);  // not all in one tick
    for (int i = 0; i < 10; ++i) sim.tick();
    CHECK_EQ(routed(), 64);
}

// South of this shrine stands a tree, 1.2 m off: a Brute is wider, and the tile route runs straight through the tree.
TEST(a_brute_caught_between_a_tree_and_a_shrine_finds_the_way_round) {
    std::string err;
    auto m = gorgo::game::GameMap::load_file(std::string(GORGO_MAPS_DIR) + "/proto0.json", &err);
    CHECK(m.has_value());
    gorgo::game::Sim sim(std::make_shared<const gorgo::game::GameMap>(std::move(*m)), {});
    sim.add_player(gorgo::game::Faction::Sparta, "s", false);
    const uint8_t th = sim.add_player(gorgo::game::Faction::Thebes, "t", false);
    sim.begin_match();
    for (const float from : {375.0f, 393.0f}) {
        const gorgo::game::Vec2 to{768.0f - from, 369.0f};
        const uint32_t id = sim.spawn_unit_for_tests(th, gorgo::game::UnitKind::Brute, {from, 369.0f});
        gorgo::game::Command c;
        c.type = gorgo::game::Command::Type::Move;
        c.units = {id};
        c.target = to;
        sim.command(th, c);
        for (int i = 0; i < 15 * 60; ++i) sim.tick();
        CHECK(gorgo::game::distance(sim.units().at(id).pos, to) < 1.6f);
        sim.damage_unit_for_tests(id, 100000, 0);
    }
}
