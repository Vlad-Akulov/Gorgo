// The Hydra (docs/features/hydra.md): wakes late, strikes all round, grows its heads back, drops adamantium.
#include <memory>

#include "gorgo/game/sim.h"
#include "test.h"

using namespace gorgo::game;

namespace {

std::shared_ptr<const GameMap> map_at(const std::string& path) {
    std::string err;
    auto m = GameMap::load_file(path, &err);
    if (!m) gorgo::test::fail(__FILE__, __LINE__, "cannot load " + path + ": " + err);
    return std::make_shared<const GameMap>(std::move(*m));
}

void run(Sim& s, double seconds) {
    for (int i = 0, n = int(seconds * s.config().tick_hz); i < n; ++i) s.tick();
}

struct Rig {
    Sim sim;
    uint8_t sp = 0, th = 0;
    uint32_t hero = 0, hydra = 0;
    static SimConfig quiet() {
        SimConfig c;
        c.objectives.hydra_at = 0;  // placed by hand
        c.objectives.beast_count = 0;
        c.objectives.relic_enabled = c.objectives.riddle_enabled = false;
        c.world_events.enabled = false;
        return c;
    }
    Rig() : sim(map_at(std::string(GORGO_TEST_DATA) + "/test_arena.json"), quiet()) {
        sp = sim.add_player(Faction::Sparta, "s", false);
        th = sim.add_player(Faction::Thebes, "t", false);
        sim.begin_match();
        hero = sim.player(sp)->hero;
        hydra = sim.add_maze_beast({60.0f, 40.0f}, kHydra);
    }
    const Beast& beast() const { return sim.beasts().at(hydra); }
    int head() const { return sim.config().objectives.beast_hp * 15 / 2 / kHydraHeads; }
    int cut() const {
        int n = 0;
        for (const HydraHead& h : beast().heads) n += h.hp <= 0;
        return n;
    }
    // one throw from 12 m west of wherever it stands
    void throw_once() {
        sim.mend_hero(hero, 1000);
        const bool west = beast().pos.x > 25.0f;  // from whichever side has room
        sim.teleport_hero(hero, beast().pos + Vec2{west ? -12.0f : 12.0f, 0});
        HeroInput in;
        in.yaw = uint16_t(west ? 0 : 32768);  // 65536 to the turn
        in.buttons = kBtnFire;
        sim.set_hero_input(sp, in);
        run(sim, 0.1);
        in.buttons = 0;  // let go, still facing it: the throw leaves a moment later
        sim.set_hero_input(sp, in);
        run(sim, 0.9);
    }
    void cut_a_head() {
        const int want = cut() + 1;
        for (int i = 0; i < 12 && cut() < want; ++i) throw_once();
    }
};

}  // namespace

TEST(hydra_grows_a_cut_head_back_after_a_few_seconds) {
    Rig r;
    const int full = r.beast().hp;
    r.cut_a_head();
    CHECK(r.beast().hp <= full - r.head());
    CHECK(r.beast().regrow > 0);
    r.sim.teleport_hero(r.hero, r.beast().pos + Vec2{-40.0f, 0});
    run(r.sim, kHydraRegrow + 1.0f);
    CHECK_EQ(r.cut(), 0);  // whole heads again (a head that was only wounded stays wounded)
    CHECK(r.beast().hp > full - r.head());
}

TEST(hydra_stumps_seared_by_a_bash_stay_off) {
    Rig r;
    const int full = r.beast().hp;
    r.cut_a_head();
    r.sim.teleport_hero(r.hero, r.beast().pos + Vec2{-3.0f, 0});
    HeroInput bash;
    bash.yaw = 0;
    bash.buttons = kBtnBash;
    r.sim.set_hero_input(r.sp, bash);
    run(r.sim, 0.1);
    CHECK_EQ(r.cut(), 1);
    CHECK(r.beast().heads[0].seared || r.beast().heads[1].seared || r.beast().heads[2].seared || r.beast().heads[3].seared || r.beast().heads[4].seared);
    r.sim.set_hero_input(r.sp, HeroInput{});
    r.sim.teleport_hero(r.hero, r.beast().pos + Vec2{-40.0f, 0});
    run(r.sim, kHydraRegrow + 1.0f);
    CHECK(r.beast().hp <= full - r.head());
}

TEST(hydra_swings_its_heads_one_after_another_at_whatever_is_in_reach) {
    Rig r;
    r.sim.teleport_hero(r.hero, r.beast().pos + Vec2{0, 3.5f});
    const int full = r.sim.heroes().at(r.hero).hp;
    int most = 0;
    for (int i = 0; i < 180; ++i) {
        r.sim.tick();
        int up = 0;
        for (int h = 0; h < 3; ++h) up += r.beast().heads[h].windup > 0;
        most = std::max(most, up);
    }
    CHECK(most >= 2);  // the next draws back before the first has landed
    CHECK(r.sim.heroes().at(r.hero).hp < full);
}

TEST(hydra_spits_fire_at_a_spartan_out_of_its_necks_reach_and_a_step_aside_dodges_it) {
    for (const bool moves : {false, true}) {
        Rig r;
        r.sim.teleport_hero(r.hero, r.beast().pos + Vec2{12.0f, 0});
        const int full = r.sim.heroes().at(r.hero).hp;
        bool spat = false;
        for (int i = 0; i < 180 && !spat; ++i) {
            r.sim.tick();
            for (const auto& p : r.sim.projectiles()) spat |= p.shot == kFireCode;
        }
        CHECK(spat);
        if (moves) r.sim.teleport_hero(r.hero, r.sim.heroes().at(r.hero).pos + Vec2{0, 3.0f});
        run(r.sim, 1.1);
        CHECK_EQ(r.sim.heroes().at(r.hero).hp < full, !moves);
    }
}

TEST(hydra_is_killed_head_by_head_and_a_throw_takes_the_head_it_flies_at) {
    Rig r;
    r.throw_once();
    int hurt = 0;
    for (const HydraHead& h : r.beast().heads) hurt += h.hp < r.head();
    CHECK_EQ(hurt, 1);
}

TEST(hydra_leaves_adamantium_to_the_spartan_who_kills_it) {
    Rig r;
    const int had = r.sim.player(r.sp)->adamant;
    for (int i = 0; i < 80 && r.sim.beasts().count(r.hydra); ++i) r.throw_once();
    CHECK(!r.sim.beasts().count(r.hydra));  // killed, and it does not come back
    CHECK_EQ(r.sim.player(r.sp)->adamant, had + kHydraBarsHero);
}

TEST(hydra_wakes_once_late_in_a_match_on_the_real_map) {
    SimConfig c;
    c.match_seconds = 100.0f;
    c.objectives.hydra_at = 0.2f;
    Sim sim(map_at(std::string(GORGO_MAPS_DIR) + "/proto0.json"), c);
    sim.add_player(Faction::Sparta, "s", false);
    sim.add_player(Faction::Thebes, "t", false);
    sim.begin_match();
    auto hydras = [&] {
        int n = 0;
        for (const auto& [id, b] : sim.beasts()) n += b.kind == kHydra;
        return n;
    };
    run(sim, 15);
    CHECK_EQ(hydras(), 0);
    const Vec2 hero = sim.heroes().begin()->second.pos;
    run(sim, 15);
    CHECK_EQ(hydras(), 1);
    for (const auto& [id, b] : sim.beasts()) {
        if (b.kind != kHydra) continue;
        CHECK(distance(b.pos, hero) > 55.0f);   // out of sight when it wakes
        CHECK(distance(b.pos, hero) < 180.0f);  // and near enough to be met
    }
}

TEST(hydra_is_attacked_by_fighters_that_stand_near_it_but_not_by_workers) {
    Rig r;
    const uint32_t slinger = r.sim.spawn_unit(r.th, UnitKind::Slinger, r.beast().pos + Vec2{7.0f, 0});
    const uint32_t worker = r.sim.spawn_unit(r.th, UnitKind::Worker, r.beast().pos + Vec2{0, 9.0f});
    run(r.sim, 0.2);
    CHECK_EQ(r.sim.units().at(slinger).target, r.hydra);
    CHECK(r.sim.units().at(worker).target != r.hydra);
}

TEST(hydra_never_stands_with_the_spartan_inside_it) {
    Rig r;
    r.sim.teleport_hero(r.hero, r.beast().pos + Vec2{0.5f, 0});
    run(r.sim, 0.5);
    CHECK(distance(r.sim.heroes().at(r.hero).pos, r.beast().pos) >= beast_kind(kHydra).body - 0.1f);
    r.sim.teleport_hero(r.hero, r.beast().pos + Vec2{-10.0f, 0});
    for (int i = 0; i < 180; ++i) {  // and closing on him, it stops short
        r.sim.mend_hero(r.hero, 1000);
        r.sim.tick();
    }
    CHECK(distance(r.sim.heroes().at(r.hero).pos, r.beast().pos) >= beast_kind(kHydra).body - 0.1f);
}

TEST(beasts_of_every_kind_stop_at_their_nose_and_still_bite) {
    for (uint8_t kind = 0; kind < kHydra; ++kind) {
        Rig r;
        const uint32_t id = r.sim.add_maze_beast({90.0f, 60.0f}, kind);
        r.sim.teleport_hero(r.hero, {80.0f, 60.0f});
        const int full = r.sim.heroes().at(r.hero).hp;
        bool bitten = false;
        float closest = 100.0f;
        for (int i = 0; i < 600; ++i) {
            r.sim.tick();
            const Beast& b = r.sim.beasts().at(id);
            if (b.rush_left <= 0 && b.windup <= 0 && i > 240) closest = std::min(closest, distance(b.pos, r.sim.heroes().at(r.hero).pos));
            bitten |= r.sim.heroes().at(r.hero).hp < full;
            r.sim.mend_hero(r.hero, 1000);
        }
        CHECK(bitten);
        CHECK(closest >= beast_kind(kind).body - 0.6f);
    }
}

TEST(hydra_keeps_wandering_the_real_map_without_snagging) {
    for (int seed : {3, 11, 29}) {
        SimConfig c;
        c.match_seconds = 1000.0f;
        c.objectives.hydra_at = 0.001f;
        c.weapon_seed = seed;
        c.world_events.enabled = false;
        Sim sim(map_at(std::string(GORGO_MAPS_DIR) + "/proto0.json"), c);
        sim.add_player(Faction::Sparta, "s", false);
        sim.add_player(Faction::Thebes, "t", false);
        sim.begin_match();
        run(sim, 5);
        uint32_t id = 0;
        for (const auto& [i, b] : sim.beasts())
            if (b.kind == kHydra) id = i;
        CHECK(id != 0);
        Vec2 was = sim.beasts().at(id).pos;
        for (int leg = 0; leg < 10; ++leg) {  // ten half minutes: it gets somewhere in every one
            float far = 0;
            for (int s = 0; s < 30; ++s) {
                run(sim, 1);
                far = std::max(far, distance(was, sim.beasts().at(id).pos));
            }
            CHECK(far > 8.0f);
            was = sim.beasts().at(id).pos;
        }
    }
}
