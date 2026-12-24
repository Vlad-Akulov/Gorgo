// The Spartos (docs/features/spartoi.md): the Labyrinth's own. It leaps with an overhead chop, and falls into bones that
// stand up once more unless a shield bash scatters them.
#include <memory>

#include "gorgo/game/sim.h"
#include "test.h"

using namespace gorgo::game;

namespace {

void run(Sim& s, double seconds) {
    for (int i = 0, n = int(seconds * s.config().tick_hz); i < n; ++i) s.tick();
}

struct Rig {
    Sim sim;
    uint8_t sp = 0, th = 0;
    uint32_t hero = 0, id = 0;
    static SimConfig quiet() {
        SimConfig c;
        c.objectives.beast_count = 0;
        c.objectives.hydra_at = 0;
        c.objectives.relic_enabled = c.objectives.riddle_enabled = false;
        c.world_events.enabled = false;
        return c;
    }
    static std::shared_ptr<const GameMap> arena() {
        std::string err;
        auto m = GameMap::load_file(std::string(GORGO_TEST_DATA) + "/test_arena.json", &err);
        if (!m) gorgo::test::fail(__FILE__, __LINE__, "cannot load the arena: " + err);
        return std::make_shared<const GameMap>(std::move(*m));
    }
    Rig() : sim(arena(), quiet()) {
        sp = sim.add_player(Faction::Sparta, "s", false);
        th = sim.add_player(Faction::Thebes, "t", false);
        sim.begin_match();
        hero = sim.player(sp)->hero;
        id = sim.add_maze_beast({60.0f, 40.0f}, kSpartos);
        run(sim, 4.0);  // past the hero's spawn shield
    }
    const Beast& beast() const { return sim.beasts().at(id); }
    const Hero& me() const { return sim.heroes().at(hero); }
    void stand(float west_m) { sim.teleport_hero(hero, beast().pos + Vec2{-west_m, 0}); }
    void kill_once() { sim.hit_beast_for_tests(id, beast().hp, sp); }
};

}  // namespace

TEST(spartos_stands_up_once_and_a_heap_of_bones_takes_no_harm) {
    Rig r;
    const int full = r.beast().hp;
    r.kill_once();
    CHECK(r.beast().hp > 0 && r.beast().pile > 0);
    r.sim.hit_beast_for_tests(r.id, 10000, r.sp);  // nothing but a shield
    CHECK(r.beast().pile > 0);
    r.stand(30.0f);
    run(r.sim, kPileTime + 0.2);
    CHECK(r.beast().pile == 0);
    CHECK(r.beast().hp == full * kRisenPercent / 100);
    r.kill_once();
    CHECK_EQ(r.beast().hp, 0);
}

TEST(spartos_bones_are_scattered_by_a_shield_bash) {
    Rig r;
    r.kill_once();
    r.stand(2.0f);
    HeroInput in;
    in.yaw = 0;  // facing east, at them
    in.buttons = kBtnBash;
    r.sim.set_hero_input(r.sp, in);
    run(r.sim, 0.2);
    CHECK_EQ(r.beast().hp, 0);
}

TEST(spartos_leaps_on_one_who_stands_still) {
    Rig r;
    r.stand(7.0f);
    const int before = r.me().hp;
    run(r.sim, kChopWindup + kChopLeap + 0.15);
    CHECK(r.me().hp <= before - kChopDamage);
    CHECK(distance(r.beast().pos, r.me().pos) < 3.5f);
}

TEST(spartos_chop_misses_one_who_steps_away_and_leaves_it_open) {
    Rig r;
    r.stand(7.0f);
    const int before = r.me().hp;
    run(r.sim, 0.2);
    CHECK(r.beast().windup > 0);
    r.sim.teleport_hero(r.hero, r.me().pos + Vec2{0, 12.0f});
    run(r.sim, kChopWindup + kChopLeap);
    CHECK_EQ(r.me().hp, before);
    CHECK(r.beast().winded > 0);
    const int hp = r.beast().hp;
    r.sim.hit_beast_for_tests(r.id, 10, r.sp);
    CHECK_EQ(r.beast().hp, hp - 20);
}

// One who stands still takes both leaps of the run and then the bones.
TEST(spartos_leaps_twice_and_then_flings_its_bones) {
    Rig r;
    r.stand(7.0f);
    const int before = r.me().hp;
    run(r.sim, kChopWindup + kChopLeap + 0.05);
    CHECK_EQ(before - r.me().hp, kChopDamage);
    CHECK(r.beast().windup > 0 && r.beast().combo == 1);
    run(r.sim, kChainWindup + kChopLeap + 0.05);
    CHECK_EQ(before - r.me().hp, 2 * kChopDamage);
    CHECK(r.beast().windup > 0 && r.beast().combo == kChopRun);
    CHECK_EQ(int(r.beast().alt), 3);  // the client sees it draw back to throw
    run(r.sim, kBoneWindup + 0.3);
    CHECK(before - r.me().hp > 2 * kChopDamage);
    CHECK(r.beast().winded == 0);  // the run found him
}

// A shield held to the bones turns them.
TEST(spartos_bones_ring_off_a_raised_shield) {
    Rig r;
    r.stand(7.0f);
    run(r.sim, kChopWindup + kChopLeap + kChainWindup + kChopLeap + 0.1);
    CHECK(r.beast().combo == kChopRun);
    const int before = r.me().hp;
    HeroInput in;
    in.yaw = 0;  // facing east, at it
    in.buttons = kBtnBash;  // held: the shield stays up
    r.sim.set_hero_input(r.sp, in);
    run(r.sim, kBoneWindup + 0.3);
    CHECK(r.beast().combo == 0);
    CHECK_EQ(r.me().hp, before);
}
