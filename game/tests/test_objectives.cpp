// Bounty beasts, the relic and the riddle (objectives.h).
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
    uint8_t sp = 0;
    uint32_t hero = 0;
    // The arena's Theban village is on the east edge, where the default relic spot would be inside tower range.
    static SimConfig safe(SimConfig c) {
        c.match_seconds = 600.0f;
        c.objectives.has_relic_spot = true;
        c.objectives.relic_wake_s = 0;
        c.objectives.relic_spot = {110.0f, 40.0f};
        return c;
    }
    explicit Rig(SimConfig c = SimConfig{}) : sim(arena(), safe(c)) {
        sp = sim.add_player(Faction::Sparta, "s", false);
        sim.add_player(Faction::Thebes, "t", false);
        sim.begin_match();
        hero = sim.player(sp)->hero;
    }
    const Beast& beast() const { return sim.beasts().begin()->second; }
};

}  // namespace

TEST(objectives_a_beast_dies_to_javelins_and_pays_a_bounty_then_returns) {
    Rig r;
    const Beast b = r.beast();
    const uint32_t id = b.id;
    const double d0 = r.sim.player(r.sp)->drachma;
    const int k0 = r.sim.kleos(Faction::Sparta);
    const int hp = r.sim.config().objectives.beast_hp;
    int hits = 0;
    while (r.sim.beasts().at(id).hp > 0 && hits < 20) {
        const Beast& cur = r.sim.beasts().at(id);
        CHECK(r.sim.teleport_hero(r.hero, cur.pos + Vec2{-12.0f, 0}));
        HeroInput in;
        in.yaw = 0;
        in.buttons = kBtnFire;
        r.sim.set_hero_input(r.sp, in);
        run(r.sim, 0.6);
        ++hits;
    }
    CHECK(r.sim.beasts().at(id).hp <= 0);
    CHECK(hits >= hp / r.sim.javelin_damage(r.sp));
    CHECK_EQ(r.sim.player(r.sp)->drachma, d0 + r.sim.config().objectives.beast_drachma);
    CHECK_EQ(r.sim.kleos(Faction::Sparta), k0 + r.sim.config().objectives.beast_kleos);
    HeroInput idle;
    r.sim.set_hero_input(r.sp, idle);
    run(r.sim, r.sim.config().objectives.beast_respawn_s + 1);
    CHECK(r.sim.beasts().at(id).hp > 0);
}

TEST(objectives_a_beast_bites_a_close_hero_but_never_catches_a_runner) {
    Rig r;
    const Beast b = r.beast();
    CHECK(r.sim.teleport_hero(r.hero, b.pos + Vec2{1.0f, 0}));
    const int hp0 = r.sim.heroes().at(r.hero).hp;
    run(r.sim, 3);
    CHECK(r.sim.heroes().at(r.hero).hp < hp0);
    CHECK(r.sim.config().objectives.beast_chase_speed < 12.0f);  // kHeroSpeed: a hero always outruns it
}

TEST(objectives_a_dropped_relic_goes_home_after_a_while) {
    Rig r;
    const Vec2 home = r.sim.relic().home;
    CHECK(r.sim.teleport_hero(r.hero, home));
    run(r.sim, 0.2);
    CHECK(r.sim.relic().carrier == r.hero);
    CHECK(r.sim.teleport_hero(r.hero, home + Vec2{-30.0f, 0}));
    run(r.sim, 0.2);
    CHECK(r.sim.hurt_hero(r.hero, 10000, 0));  // dies carrying it
    run(r.sim, 0.2);
    CHECK(r.sim.relic().carrier == 0);
    CHECK(distance(r.sim.relic().pos, home) > 5.0f);
    run(r.sim, r.sim.config().objectives.relic_drop_return_s + 1);
    CHECK(distance(r.sim.relic().pos, home) < 1.0f);
}

TEST(objectives_the_riddle_wants_the_stones_in_order) {
    Rig r;
    const auto& st = r.sim.stones();
    CHECK_EQ(st.size(), size_t(3));
    const double d0 = r.sim.player(r.sp)->drachma;
    auto step = [&](int i) {
        CHECK(r.sim.teleport_hero(r.hero, r.sim.stones()[size_t(i)].pos));
        run(r.sim, 0.2);
    };
    step(0);
    step(2);  // wrong: starts over
    CHECK_EQ(r.sim.riddle_next(), 1);
    CHECK(!r.sim.stones()[0].lit);
    step(0);
    step(1);
    CHECK_EQ(r.sim.riddle_next(), 3);
    CHECK_EQ(r.sim.player(r.sp)->drachma, d0);
    step(2);
    CHECK_EQ(r.sim.player(r.sp)->drachma, d0 + r.sim.config().objectives.riddle_drachma);
    CHECK_EQ(r.sim.riddle_next(), 1);
    CHECK(r.sim.riddle_cooldown() > 0);
    step(0);  // resting: nothing lights
    CHECK(!r.sim.stones()[0].lit);
}

TEST(objectives_the_riddle_times_out) {
    Rig r;
    CHECK(r.sim.teleport_hero(r.hero, r.sim.stones()[0].pos));
    run(r.sim, 0.2);
    CHECK(r.sim.stones()[0].lit);
    CHECK(r.sim.teleport_hero(r.hero, r.sim.stones()[0].pos + Vec2{0, -40.0f}));
    run(r.sim, r.sim.config().objectives.riddle_window_s + 1);
    CHECK(!r.sim.stones()[0].lit);
    CHECK_EQ(r.sim.riddle_next(), 1);
}

TEST(objectives_a_beast_roams_and_goes_for_units_of_any_side_which_fight_back) {
    SimConfig c;
    c.objectives.beast_count = 1;
    c.objectives.beast_spots = {{128.0f, 128.0f}};
    Rig r(c);
    float farthest = 0;
    for (int i = 0; i < 40 * 60; ++i) {
        r.sim.tick();
        farthest = std::max(farthest, distance(r.beast().pos, r.beast().home));
    }
    CHECK(farthest > 8.0f);
    const uint32_t id = r.sim.spawn_unit(1, UnitKind::Brute, r.beast().pos + Vec2{6.0f, 0});
    const int beast_hp = r.beast().hp;
    const int drachma = r.sim.player(r.sp)->drachma;
    run(r.sim, 6.0);
    CHECK(r.sim.units().at(id).hp < stats_of(UnitKind::Brute).hp);
    CHECK(r.beast().hp < beast_hp);
    run(r.sim, 20.0);
    CHECK_EQ(r.sim.player(r.sp)->drachma, drachma);  // the city's defence earns the Spartan nothing
}

TEST(objectives_each_beast_has_its_own_way_in) {
    for (uint8_t kind = 0; kind < 4; ++kind) {
        SimConfig c;
        c.objectives.beast_count = 1;
        c.objectives.beast_spots = {{128.0f, 128.0f}};
        c.objectives.beast_roam_radius = 0.0f;
        c.objectives.beast_pace_radius = 0.0f;
        Rig r(c);
        Beast& b = const_cast<Beast&>(r.beast());
        b.kind = kind;
        r.sim.teleport_hero(r.hero, b.pos + Vec2{7.0f, 0});
        const_cast<Hero&>(r.sim.heroes().at(r.hero)).shield = 0;
        bool wound = false, rushed = false;
        for (int i = 0; i < 200; ++i) {
            r.sim.tick();
            wound = wound || r.beast().windup > 0;
            rushed = rushed || r.beast().rush_left > 0;
        }
        CHECK(wound);
        CHECK(rushed);
        CHECK(r.sim.heroes().at(r.hero).hp < 100);  // standing still is no answer to any of them
    }
}

TEST(objectives_beasts_start_anywhere_wild_and_come_back_somewhere_else) {
    std::vector<Vec2> first;
    for (const uint32_t seed : {1u, 2u}) {
        SimConfig c;
        c.weapon_seed = seed;
        c.objectives.beast_respawn_s = 1.0f;
        std::string err;
        auto map = GameMap::load_file(std::string(GORGO_TEST_DATA) + "/test_arena.json", &err);
        CHECK(map.has_value());
        const auto m = std::make_shared<const GameMap>(std::move(*map));
        Sim sim(m, c);
        sim.add_player(Faction::Sparta, "s", false);
        sim.begin_match();
        CHECK(!sim.beasts().empty());
        for (const auto& [id, b] : sim.beasts()) CHECK(distance(b.pos, m->start("sparta")) > 70.0f);
        const uint32_t id = sim.beasts().begin()->first;
        const Vec2 was = sim.beasts().at(id).pos;
        first.push_back(was);
        sim.hit_beast_for_tests(id, 100000, 0);
        for (int i = 0; i < int(2.0f * c.tick_hz); ++i) sim.tick();
        CHECK(sim.beasts().at(id).hp > 0);
        CHECK(distance(sim.beasts().at(id).pos, was) > 10.0f);
    }
    CHECK(distance(first[0], first[1]) > 10.0f);  // another match, another place
}

TEST(objectives_a_chimera_breathes_fire_and_a_manticore_shoots_from_beyond_its_jaws) {
    for (const uint8_t kind : {kChimera, kManticore}) {
        Rig r;
        const Vec2 at = r.beast().pos;
        CHECK(r.sim.teleport_hero(r.hero, at + Vec2{5.5f, 0}));  // past any bite
        const uint32_t id = r.sim.add_maze_beast(at, kind);
        const int hp0 = r.sim.heroes().at(r.hero).hp;
        run(r.sim, 0.2);
        CHECK(r.sim.beasts().at(id).windup > 0);
        CHECK_EQ(r.sim.heroes().at(r.hero).hp, hp0);  // it shows itself before it strikes
        run(r.sim, 1.0);
        CHECK(r.sim.heroes().at(r.hero).hp < hp0);
    }
}

TEST(objectives_stepping_aside_while_a_chimera_draws_breath_escapes_the_fire) {
    Rig r;
    const Vec2 at = r.beast().pos;
    CHECK(r.sim.teleport_hero(r.hero, at + Vec2{5.5f, 0}));
    const uint32_t id = r.sim.add_maze_beast(at, kChimera);
    const int hp0 = r.sim.heroes().at(r.hero).hp;
    run(r.sim, 0.2);
    CHECK(r.sim.beasts().at(id).windup > 0);
    CHECK(r.sim.teleport_hero(r.hero, r.sim.beasts().at(id).pos + Vec2{0, 6.0f}));
    run(r.sim, 0.65);  // the fire has gone by, and it has not yet walked round to him
    CHECK_EQ(r.sim.heroes().at(r.hero).hp, hp0);
}

TEST(objectives_a_cyclops_bowls_a_boulder_that_takes_time_to_arrive) {
    Rig r;
    const Vec2 at = r.beast().pos;
    CHECK(r.sim.teleport_hero(r.hero, at + Vec2{12.0f, 0}));
    const uint32_t id = r.sim.add_maze_beast(at, kCyclops);
    const int hp0 = r.sim.heroes().at(r.hero).hp;
    run(r.sim, 1.2);  // heaving it up, then it is on its way
    CHECK(r.sim.beasts().at(id).rock_left > 0);
    CHECK_EQ(r.sim.heroes().at(r.hero).hp, hp0);
    run(r.sim, 1.0);
    CHECK(r.sim.heroes().at(r.hero).hp < hp0);
}

TEST(objectives_a_flier_stays_high_until_it_swoops_and_comes_down_to_blade_height) {
    for (const uint8_t kind : {kHarpy, kGriffin}) {
        Rig r;
        const Vec2 at = r.beast().pos;
        CHECK(r.sim.teleport_hero(r.hero, at + Vec2{7.0f, 0}));
        const uint32_t id = r.sim.add_maze_beast(at, kind);
        const int hp0 = r.sim.heroes().at(r.hero).hp;
        run(r.sim, 0.2);
        CHECK_EQ(int(r.sim.beasts().at(id).alt), 3);
        bool came_down = false;
        for (int i = 0, n = r.sim.config().tick_hz; i < n; ++i) {
            run(r.sim, 0.1);
            came_down |= r.sim.beasts().at(id).alt == 1;
        }
        CHECK(came_down);
        CHECK(r.sim.heroes().at(r.hero).hp < hp0);
    }
}

TEST(objectives_a_high_flier_is_out_of_a_blades_reach_and_is_met_only_at_its_own_height) {
    Beast b;
    b.kind = kGriffin, b.alt = 3;
    CHECK(beast_aloft(b));
    CHECK(!beast_at_height(b, 1.5f));
    CHECK(beast_at_height(b, kFlightHeight[3] + 1.0f));
    b.alt = 1;
    CHECK(!beast_aloft(b));
    CHECK(beast_at_height(b, 1.5f));
    b.kind = kCyclops, b.alt = 0;
    CHECK(beast_at_height(b, 4.0f));
    b.kind = 0;
    CHECK(!beast_at_height(b, 4.0f));
}

TEST(objectives_a_flier_draws_off_to_swoop_at_a_spartan_standing_under_it) {
    for (const uint8_t kind : {kHarpy, kGriffin}) {
        Rig r;
        const Vec2 at = r.beast().pos;
        CHECK(r.sim.teleport_hero(r.hero, at + Vec2{0.6f, 0}));
        const uint32_t id = r.sim.add_maze_beast(at, kind);
        bool came_down = false;
        for (int i = 0; i < 60 && !came_down; ++i) {
            run(r.sim, 0.1);
            came_down = r.sim.beasts().at(id).alt == 1;
        }
        CHECK(came_down);
    }
}

static uint16_t yaw_of(Vec2 d) { return uint16_t(int(std::lround(std::atan2(d.y, d.x) / 6.2831853f * 65536.0f)) & 0xFFFF); }

TEST(objectives_a_manticore_gives_ground_and_its_quills_ring_off_a_raised_shield) {
    SimConfig c;
    c.objectives.beast_count = 0;
    Rig r(c);
    const Vec2 at{128.0f, 128.0f};
    CHECK(r.sim.teleport_hero(r.hero, at + Vec2{10.0f, 0}));
    const uint32_t id = r.sim.add_maze_beast(at, kManticore);
    Hero& h = const_cast<Hero&>(r.sim.heroes().at(r.hero));
    h.shield = 0;
    const int hp0 = h.hp;
    HeroInput in;
    in.yaw = 32768;  // facing it
    in.buttons = kBtnBash;
    const auto hold = [&](float seconds) {  // a client sends its input every tick
        for (int i = 0, n = int(seconds * r.sim.config().tick_hz); i < n; ++i) r.sim.set_hero_input(r.sp, in), r.sim.tick();
    };
    hold(0.9f);  // the tail is back and the quills are away
    CHECK(r.sim.beasts().at(id).quills != 0);
    hold(0.5f);
    CHECK_EQ(h.hp, hp0);
    run(r.sim, 1.0);
    CHECK(distance(r.sim.beasts().at(id).pos, h.pos) > 7.0f);
}

TEST(objectives_a_harpy_makes_off_with_drachma_and_gives_them_up_when_it_dies) {
    SimConfig c;
    c.objectives.beast_count = 0;
    Rig r(c);
    const Vec2 at{128.0f, 128.0f};
    CHECK(r.sim.teleport_hero(r.hero, at + Vec2{7.0f, 0}));
    const_cast<Player*>(r.sim.player(r.sp))->drachma = 100;
    const uint32_t id = r.sim.add_maze_beast(at, kHarpy);
    for (int i = 0; i < 40 && r.sim.beasts().at(id).loot_drachma == 0; ++i) run(r.sim, 0.1);
    CHECK_EQ(r.sim.beasts().at(id).loot_drachma, 30);
    CHECK_EQ(r.sim.player(r.sp)->drachma, 70);
    const float near = distance(r.sim.beasts().at(id).pos, r.sim.heroes().at(r.hero).pos);
    run(r.sim, 3.0);
    CHECK(distance(r.sim.beasts().at(id).pos, r.sim.heroes().at(r.hero).pos) > near + 5.0f);
    r.sim.hit_beast_for_tests(id, 100000, r.sp);
    CHECK(r.sim.player(r.sp)->drachma >= 100);
}

TEST(objectives_a_wolf_waits_for_the_spartans_back) {
    for (const bool watching : {true, false}) {
        SimConfig c;
        c.objectives.beast_count = 1;
        c.objectives.beast_spots = {{128.0f, 128.0f}};
        c.objectives.beast_roam_radius = 0.0f;
        c.objectives.beast_pace_radius = 0.0f;
        Rig r(c);
        Beast& b = const_cast<Beast&>(r.beast());
        b.kind = 1;
        r.sim.teleport_hero(r.hero, b.pos + Vec2{6.0f, 0});
        Hero& h = const_cast<Hero&>(r.sim.heroes().at(r.hero));
        h.shield = 0;
        bool wound = false;
        for (int i = 0; i < int(2.0f * r.sim.config().tick_hz); ++i) {
            const Vec2 to = r.beast().pos - h.pos;
            HeroInput in;
            in.yaw = yaw_of(watching ? to : to * -1.0f);
            r.sim.set_hero_input(r.sp, in);
            r.sim.tick();
            wound = wound || r.beast().windup > 0;
        }
        CHECK_EQ(wound, !watching);
    }
}

TEST(objectives_a_beast_pulls_up_where_it_can_be_seen) {
    for (const uint8_t kind : {uint8_t(0), uint8_t(2), kCyclops, kChimera}) {
        SimConfig c;
        c.objectives.beast_count = 0;
        Rig r(c);
        const Vec2 at{128.0f, 128.0f};
        CHECK(r.sim.teleport_hero(r.hero, at + Vec2{9.0f, 0}));
        const uint32_t id = r.sim.add_maze_beast(at, kind);
        Hero& h = const_cast<Hero&>(r.sim.heroes().at(r.hero));
        h.shield = 0;
        for (int i = 0; i < int(12.0f * r.sim.config().tick_hz); ++i) r.sim.tick(), h.hp = 100;
        CHECK(distance(r.sim.beasts().at(id).pos, h.pos) > beast_stand(kind) - 1.0f);  // not on top of him
        CHECK(distance(r.sim.beasts().at(id).pos, h.pos) < beast_stand(kind) + 1.0f);  // and not holding back
    }
}

// A still, lone boar (or `kind`) in open ground, the Spartan far away, for what a city's soldiers make of it.
static SimConfig one_quiet_beast() {
    SimConfig c;
    c.objectives.beast_count = 1;
    c.objectives.beast_spots = {{128.0f, 128.0f}};
    c.objectives.beast_roam_radius = 0.0f;
    c.objectives.beast_pace_radius = 0.0f;
    return c;
}

TEST(objectives_soldiers_go_for_a_monster_that_comes_near_and_villagers_do_not) {
    Rig r(one_quiet_beast());
    const Vec2 at = r.beast().pos;
    const uint32_t far = r.sim.spawn_unit(1, UnitKind::Brute, at + Vec2{25.0f, 0});
    const uint32_t worker = r.sim.spawn_unit(1, UnitKind::Worker, at + Vec2{0, 10.0f});
    run(r.sim, 1.0);
    CHECK(r.sim.units().at(far).order == Unit::Order::Idle);  // too far to bother
    CHECK(r.sim.units().at(worker).order == Unit::Order::Idle);
    const uint32_t near = r.sim.spawn_unit(1, UnitKind::Brute, at + Vec2{10.0f, 0});
    const int hp = r.beast().hp;
    run(r.sim, 5.0);
    CHECK(r.beast().hp < hp);
    CHECK(r.sim.units().count(near) == 0 || r.sim.units().at(near).target == r.beast().id || r.beast().hp == 0);
    CHECK(r.sim.units().at(worker).order == Unit::Order::Idle);
}

TEST(objectives_a_right_click_on_a_monster_sends_soldiers_to_kill_it) {
    Rig r(one_quiet_beast());
    const Vec2 at = r.beast().pos;
    const uint32_t id = r.sim.spawn_unit(1, UnitKind::Brute, at + Vec2{25.0f, 0});
    Command c;
    c.type = Command::Type::Move;
    c.units = {id};
    c.target = at + Vec2{1.0f, 0};
    CHECK(r.sim.command(1, c) == CommandResult::Ok);
    CHECK(r.sim.units().at(id).order == Unit::Order::Attack);
    const int hp = r.beast().hp;
    run(r.sim, 8.0);
    CHECK(r.beast().hp < hp);
    c.target = at + Vec2{40.0f, 0};  // ordered away, it goes, bitten or not
    CHECK(r.sim.command(1, c) == CommandResult::Ok);
    CHECK(r.sim.units().at(id).order == Unit::Order::Move);
}

TEST(objectives_soldiers_come_to_help_a_trader_a_monster_has_bitten) {
    Rig r(one_quiet_beast());
    const Vec2 at = r.beast().pos;
    const uint32_t guard = r.sim.spawn_unit(1, UnitKind::Brute, at + Vec2{22.0f, 0});
    r.sim.spawn_unit(1, UnitKind::Trader, at + Vec2{2.0f, 0});
    run(r.sim, 3.0);
    CHECK(r.sim.units().at(guard).order == Unit::Order::Attack);
}

// Every kind of monster can be fought: by blades (fliers when they stoop) and by slings.
TEST(objectives_soldiers_can_hurt_every_kind_of_monster) {
    for (uint8_t kind = 0; kind < kBeastKindCount; ++kind) {
        for (const UnitKind unit : {UnitKind::Brute, UnitKind::Slinger}) {
            Rig r(one_quiet_beast());
            Beast& b = const_cast<Beast&>(r.beast());
            b.kind = kind;
            b.hp = 100000;
            if (kind == kHydra)  // its health is its heads'
                for (HydraHead& h : b.heads) h.hp = 100000 / kHydraHeads;
            std::vector<uint32_t> ids;
            for (int i = 0; i < 3; ++i) ids.push_back(r.sim.spawn_unit(1, unit, b.pos + Vec2{8.0f, float(i) * 2.0f}));
            Command c;
            c.type = Command::Type::Move;
            c.units = ids;
            c.target = b.pos;
            CHECK(r.sim.command(1, c) == CommandResult::Ok);
            run(r.sim, 20.0);
            CHECK(r.beast().hp < 100000);
        }
    }
}

// A monster that runs off is not followed over the whole map: a soldier who went for it on their own comes back.
TEST(objectives_soldiers_give_up_a_long_chase_and_go_back) {
    Rig r(one_quiet_beast());
    Beast& b = const_cast<Beast&>(r.beast());
    b.hp = 100000;
    const Vec2 post = b.pos + Vec2{10.0f, 0};
    const uint32_t id = r.sim.spawn_unit(1, UnitKind::Brute, post);
    run(r.sim, 1.0);
    CHECK(r.sim.units().at(id).order == Unit::Order::Attack);
    const Vec2 away = b.pos.x < 128.5f ? Vec2{-1.0f, 0} : Vec2{1.0f, 0};
    float farthest = 0;
    for (int i = 0; i < 60 * 30; ++i) {  // it flees just ahead of them, far past where they would ever have noticed it
        const Vec2 at = r.sim.units().at(id).pos;
        if (distance(at, b.pos) < 8.0f) b.pos = at + away * 8.0f, b.home = b.pos;
        r.sim.tick();
        farthest = std::max(farthest, distance(r.sim.units().at(id).pos, post));
    }
    CHECK(farthest < 45.0f);
    b.pos = post + away * 100.0f, b.home = b.pos;
    run(r.sim, 30.0);
    CHECK(distance(r.sim.units().at(id).pos, post) < 4.0f);
    CHECK(r.sim.units().at(id).order == Unit::Order::Idle);
}

// One javelin at a werewolf from `back` metres: how much it lost, how far it moved aside, and whether it rolled.
struct Throw {
    int lost;
    float aside;
    bool rolled;
};
static Throw at_werewolf(float back) {
    Rig r;
    const Vec2 at{60.0f, 60.0f};  // clear of the arena's own monsters
    const uint32_t id = r.sim.add_maze_beast(at, 3);
    CHECK(r.sim.teleport_hero(r.hero, at + Vec2{-back, 0}));
    const int hp = r.sim.beasts().at(id).hp;
    HeroInput in;
    in.buttons = kBtnFire;
    r.sim.set_hero_input(r.sp, in);
    Throw out{0, 0, false};
    for (int i = 0, n = r.sim.config().tick_hz / 2; i < n; ++i) {
        r.sim.tick();
        out.rolled |= r.sim.beasts().at(id).alt == 1;
    }
    out.lost = hp - r.sim.beasts().at(id).hp;
    out.aside = std::fabs(r.sim.beasts().at(id).pos.y - at.y);
    return out;
}

TEST(objectives_a_werewolf_rolls_out_of_a_long_throw_and_is_hit_by_a_short_one) {
    const Throw far = at_werewolf(20.0f), near = at_werewolf(6.0f);
    CHECK(far.rolled);
    CHECK(far.aside > 1.5f);
    CHECK_EQ(far.lost, 0);
    CHECK(!near.rolled);
    CHECK(near.lost > 0);
}

TEST(objectives_a_cyclops_grown_from_a_soldier_is_hit_as_wide_as_it_is_drawn) {
    for (const bool giant : {false, true}) {
        SimConfig c;
        c.objectives.beast_count = 0;  // only the javelin: no monster to come for whoever hits it
        Rig r(c);
        CHECK(r.sim.teleport_hero(r.hero, {40.0f, 40.0f}));
        const uint32_t id = r.sim.spawn_unit_for_tests(1, UnitKind::Brute, {45.0f, 41.35f});
        r.sim.place_unit_for_tests(id, {45.0f, 41.35f});  // beside the line of the throw, clear of an ordinary soldier
        if (giant) r.sim.make_giant_for_tests(id);
        const int hp = r.sim.units().at(id).hp;
        HeroInput in;
        in.buttons = kBtnFire;
        r.sim.set_hero_input(r.sp, in);
        for (int i = 0, n = r.sim.config().tick_hz; i < n; ++i) {
            r.sim.place_unit_for_tests(id, {45.0f, 41.35f});  // held where it is while the javelin goes by
            r.sim.tick();
        }
        CHECK_EQ(r.sim.units().at(id).hp < hp, giant);
    }
}

TEST(objectives_a_monster_turns_on_whoever_is_right_beside_it_even_in_town) {
    for (const float off : {5.0f, 11.0f}) {
        SimConfig c;
        c.objectives.beast_peace_s = 0;
        Rig r(c);
        CHECK(r.sim.teleport_hero(r.hero, {10.0f, 10.0f}));
        Building house;
        house.id = 9000;
        house.owner = 1;
        house.faction = Faction::Thebes;
        house.pos = {60.0f, 60.0f};
        house.hp = 100;
        r.sim.add_building_for_tests(house);
        const uint32_t unit = r.sim.spawn_unit_for_tests(1, UnitKind::Worker, {66.0f, 60.0f});
        const uint32_t beast = r.sim.add_maze_beast({66.0f + off, 60.0f}, 2);
        run(r.sim, 0.2);
        CHECK_EQ(r.sim.beasts().at(beast).chasing, off < 8.0f);
    }
}

TEST(objectives_a_beast_goes_for_whoever_hurts_it_from_beyond_its_range) {
    SimConfig c;
    c.objectives.beast_count = 1;
    c.objectives.beast_spots = {{128.0f, 128.0f}};
    Rig r(c);
    const Vec2 stand{128.0f, 90.0f};  // 38 m off: well outside what it notices
    CHECK(r.sim.teleport_hero(r.hero, stand));
    run(r.sim, 4.0);  // (past any shelter he starts with)
    CHECK(!r.beast().chasing);
    const float before = distance(r.beast().pos, stand);
    CHECK(r.sim.hit_beast_for_tests(r.beast().id, 1, r.sp));
    run(r.sim, 2.0);
    CHECK(r.beast().chasing);
    CHECK(distance(r.beast().pos, stand) < before - 6.0f);
}

TEST(objectives_a_beast_goes_for_a_unit_that_hurts_it_and_forgets_after_a_while) {
    SimConfig c;
    c.objectives.beast_count = 1;
    c.objectives.beast_spots = {{128.0f, 128.0f}};
    Rig r(c);
    CHECK(r.sim.teleport_hero(r.hero, {10.0f, 10.0f}));
    const uint32_t unit = r.sim.spawn_unit_for_tests(1, UnitKind::Brute, {128.0f, 96.0f});
    CHECK(r.sim.hit_beast_for_tests(r.beast().id, 1, 1, unit));
    run(r.sim, 0.2);
    CHECK(r.beast().chasing);
    CHECK_EQ(r.beast().foe, unit);
    CHECK(r.sim.teleport_hero(r.hero, {10.0f, 10.0f}));
    r.sim.damage_unit_for_tests(unit, 100000, 255);
    run(r.sim, 0.2);
    CHECK(!r.beast().chasing);
}
