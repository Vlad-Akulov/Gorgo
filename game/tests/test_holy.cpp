// Holy places (docs/features/holy-places.md): offerings and blessings at the shrines, what a doused watch-fire leaves,
// and the riddle stones anyone can solve.
#include <memory>

#include "gorgo/game/messages.h"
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
    uint8_t th, at, me, sp;
    uint32_t hero;
    static SimConfig cfg() {
        SimConfig c;
        c.match_seconds = 3000.0f;
        c.kleos_goal = 100000;
        c.objectives.beast_count = 0;
        c.objectives.hydra_at = 0;
        return c;
    }
    Rig() : sim(arena(), cfg()) {
        th = sim.add_player(Faction::Thebes, "t", false);
        at = sim.add_player(Faction::Athens, "a", false);
        me = sim.add_player(Faction::Merchants, "m", false);
        sp = sim.add_player(Faction::Sparta, "s", false);
        hero = sim.player(sp)->hero;
        sim.begin_match();
    }
    void run(double s) {
        for (int i = 0, n = int(s * sim.config().tick_hz); i < n; ++i) sim.tick();
    }
    const Shrine& shrine(size_t i) const {
        auto it = sim.shrines().begin();
        std::advance(it, long(i));
        return it->second;
    }
};
}  // namespace

TEST(holy_the_new_events_cross_the_wire) {
    for (const Event::Type t : {Event::Type::Offering, Event::Type::Loan, Event::Type::ShrineBlessing, Event::Type::RiddleAnswered}) {
        Event e;
        e.type = t;
        const auto back = decode_events(encode_events(std::vector<Event>{e}));
        CHECK(back.has_value());
        CHECK(back->size() == 1 && (*back)[0].type == t);
    }
}

TEST(holy_the_spartan_claiming_a_shrine_is_blessed_by_its_god) {
    Rig r;
    const Shrine& s = r.shrine(1);
    CHECK(s.god == Favour::Athena);
    CHECK(r.sim.teleport_hero(r.hero, s.pos));
    r.run(r.sim.config().trade.shrine_capture_s + 0.5);
    CHECK(r.sim.favoured(r.sp, Favour::Athena));
    CHECK_EQ(r.sim.armor_pct(r.sp), r.sim.config().trade.athena_pct);
    CHECK(r.sim.teleport_hero(r.hero, s.pos + Vec2{0, -30.0f}));
    r.run(r.sim.config().trade.favour_s);
    CHECK(!r.sim.favoured(r.sp, Favour::Athena));
}

TEST(holy_each_city_and_corinth_carry_an_offering_to_a_shrine) {
    for (int k = 0; k < 3; ++k) {
        Rig r;
        const uint8_t who = k == 0 ? r.th : k == 1 ? r.at : r.me;
        const Shrine& s = r.shrine(0);
        const uint32_t cart = r.sim.spawn_unit_for_tests(who, UnitKind::Trader, s.pos + Vec2{2.0f, 0});
        if (k == 0) r.sim.give_wood_for_tests(who, 20);
        if (k == 1) r.sim.set_grain_for_tests(cart, r.sim.offering_cost(who));
        if (k == 2) r.sim.give_silver_for_tests(who, 50);
        if (k == 0) {  // wood comes from a Sawmill of their own
            Building mill;
            mill.id = r.sim.reserve_ids(1), mill.kind = BuildingKind::Sawmill, mill.owner = who, mill.faction = Faction::Thebes, mill.hp = 100;
            mill.pos = s.pos + Vec2{6.0f, 0};
            r.sim.add_building_for_tests(mill);
        }
        Command c;
        c.type = Command::Type::Move, c.units = {cart}, c.target = s.pos;
        CHECK(r.sim.command(who, c) == CommandResult::Ok);
        r.run(14);
        CHECK(r.sim.favoured(who, s.god));
        CHECK(r.sim.kleos(k == 0 ? Faction::Thebes : k == 1 ? Faction::Athens : Faction::Merchants) >= r.sim.config().trade.offer_kleos);
    }
}

TEST(holy_blessings_change_the_blows) {
    Rig r;
    const Vec2 at = r.shrine(0).pos + Vec2{0, -20.0f};
    const uint32_t u = r.sim.spawn_unit_for_tests(r.th, UnitKind::Brute, at);
    const int full = r.sim.units().at(u).hp;
    r.sim.bless(r.sp, Favour::Ares, 10);
    CHECK(r.sim.hit_unit_for_tests(u, 20, r.sp));
    CHECK_EQ(r.sim.units().at(u).hp, full - 25);
    r.sim.bless(r.th, Favour::Athena, 10);
    CHECK(r.sim.hit_unit_for_tests(u, 20, r.sp));
    CHECK_EQ(r.sim.units().at(u).hp, full - 25 - 20);
    r.sim.bless(r.th, Favour::Apollo, 10);
    r.run(3);
    CHECK(r.sim.units().at(u).hp > full - 45);
}

TEST(holy_putting_a_fire_out_leaves_something_for_each_side) {
    for (int k = 0; k < 2; ++k) {
        Rig r;
        r.sim.light_beacon_for_tests(0);
        const uint8_t who = k == 0 ? r.at : r.me;
        CHECK(r.sim.teleport_hero(r.hero, r.sim.beacons()[0].pos + Vec2{0, -60.0f}));
        const int sung = r.sim.kleos(Faction::Athens);
        const double silver = r.sim.player(who)->bronze;
        r.sim.spawn_unit_for_tests(who, k == 0 ? UnitKind::Hoplite : UnitKind::Brute, r.sim.beacons()[0].pos);
        r.run(8);
        CHECK(!r.sim.beacons()[0].lit);
        if (k == 0) CHECK(r.sim.kleos(Faction::Athens) >= sung + r.sim.config().trade.beacons.douse_kleos + r.sim.config().trade.douse_athens_kleos);
        else CHECK(r.sim.player(who)->bronze >= silver + r.sim.config().trade.douse_silver - 1);
    }
    Rig r;
    r.sim.light_beacon_for_tests(0);
    CHECK(r.sim.teleport_hero(r.hero, r.sim.beacons()[0].pos));
    r.run(r.sim.config().trade.beacons.douse_s + 1);
    CHECK(r.sim.player(r.sp)->brand > 0);
}

TEST(holy_one_walker_of_any_side_solves_the_stones_and_a_picket_does_not) {
    Rig r;  // three pickets, set down last stone first: only stone 1 lights, and standing on the others does nothing
    for (int i = 2; i >= 0; --i) {
        r.sim.spawn_unit_for_tests(r.me, UnitKind::Trader, r.sim.stones()[size_t(i)].pos);
        r.run(0.2);
    }
    r.run(2);
    CHECK_EQ(r.sim.kleos(Faction::Merchants), 0);
    CHECK_EQ(r.sim.riddle_next(), 2);
    Rig s;
    const auto& stones = s.sim.stones();
    const double silver = s.sim.player(s.me)->bronze;
    const uint32_t w = s.sim.spawn_unit_for_tests(s.me, UnitKind::Trader, stones[0].pos);
    for (int i = 0; i < 3; ++i) {
        s.sim.place_unit_for_tests(w, stones[size_t(i)].pos);
        s.run(0.2);
    }
    CHECK_EQ(s.sim.kleos(Faction::Merchants), s.sim.config().objectives.riddle_kleos);
    CHECK(s.sim.player(s.me)->bronze >= silver + s.sim.config().objectives.riddle_corinth_silver);
    CHECK(s.sim.riddle_answer() == RiddleAnswer::Gorgon);
}

TEST(holy_the_gorgon_answer_turns_everyone_else_to_stone) {
    Rig r;
    r.sim.set_riddle_answer_for_tests(RiddleAnswer::Gorgon);
    const auto& st = r.sim.stones();
    const uint32_t theirs = r.sim.spawn_unit_for_tests(r.th, UnitKind::Runner, st[0].pos + Vec2{0, -30.0f});
    for (int i = 0; i < 3; ++i) {
        CHECK(r.sim.teleport_hero(r.hero, st[size_t(i)].pos));
        r.run(0.2);
    }
    CHECK(r.sim.units().at(theirs).stone > 0);
}
