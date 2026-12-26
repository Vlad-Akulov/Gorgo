// Friend, neutral, enemy (docs/features/relations.md). Here the match starts as the server starts it: all neutral.
#include <memory>

#include "gorgo/game/sim.h"
#include "test.h"

using namespace gorgo::game;

namespace {

struct Field {
    Sim sim;
    uint8_t sp = 0, th = 0, at = 0;
    Vec2 open;  // ground far from either city's yards
    static std::shared_ptr<const GameMap> arena() {
        std::string err;
        auto m = GameMap::load_file(std::string(GORGO_TEST_DATA) + "/test_arena.json", &err);
        if (!m) gorgo::test::fail(__FILE__, __LINE__, "cannot load arena: " + err);
        return std::make_shared<const GameMap>(std::move(*m));
    }
    static SimConfig cfg() {
        SimConfig c;
        c.match_seconds = 3000.0f;
        c.kleos_goal = 100000;
        c.neutral_start = true;
        return c;
    }
    Field() : sim(arena(), cfg()) {
        sp = sim.add_player(Faction::Sparta, "s", false);
        th = sim.add_player(Faction::Thebes, "t", false);
        at = sim.add_player(Faction::Athens, "a", false);
        sim.begin_match();
        open = sim.map().start("sparta");
    }
    void run(double seconds) {
        for (int i = 0, n = int(seconds * sim.config().tick_hz); i < n; ++i) sim.tick();
    }
    int hp(uint32_t unit) const {
        const auto it = sim.units().find(unit);
        return it == sim.units().end() ? 0 : it->second.hp;
    }
};

}  // namespace

TEST(relations_neutrals_hold_fire_and_an_enemy_is_attacked_on_sight) {
    Field f;
    const uint32_t a = f.sim.spawn_unit(f.th, UnitKind::Runner, f.open), b = f.sim.spawn_unit(f.at, UnitKind::Hoplite, f.open + Vec2{2.0f, 0.0f});
    const int ha = f.hp(a), hb = f.hp(b);
    f.run(3);
    CHECK(f.hp(a) == ha && f.hp(b) == hb);
    CHECK(f.sim.set_stance(f.th, Faction::Athens, Stance::Enemy) == CommandResult::Ok);
    CHECK(f.sim.stance(f.at, Faction::Thebes) == Stance::Neutral);  // each side's view is its own
    f.run(3);
    CHECK(f.hp(b) < hb);
    CHECK(f.sim.stance(f.at, Faction::Thebes) == Stance::Enemy);  // neutral until hit
    CHECK(f.hp(a) < ha);                                          // and it hits back
}

TEST(relations_a_friend_is_never_hurt_and_the_setting_survives_nothing_but_the_menu) {
    Field f;
    const uint32_t a = f.sim.spawn_unit(f.th, UnitKind::Runner, f.open);
    CHECK(f.sim.set_stance(f.sp, Faction::Thebes, Stance::Friendly) == CommandResult::Ok);
    const int ha = f.hp(a);
    f.sim.damage_unit_for_tests(a, 5, f.sp);
    CHECK(f.hp(a) == ha);
    CHECK(f.sim.stance(f.th, Faction::Sparta) == Stance::Neutral);
    CHECK(f.sim.set_stance(f.sp, Faction::Thebes, Stance::Neutral) == CommandResult::Ok);
    f.sim.damage_unit_for_tests(a, 5, f.sp);
    CHECK(f.hp(a) < ha);
    CHECK(f.sim.stance(f.th, Faction::Sparta) == Stance::Enemy);
    CHECK(f.sim.set_stance(f.th, Faction::Thebes, Stance::Enemy) == CommandResult::Invalid);   // not itself
    CHECK(f.sim.set_stance(f.th, Faction::Gods, Stance::Enemy) == CommandResult::Invalid);     // nobody there
}

TEST(relations_a_stance_is_a_command_and_closes_trade_either_way) {
    Field f;
    CHECK(f.sim.trade_open(Faction::Thebes, Faction::Athens));
    Command c;
    c.type = Command::Type::Stance;
    c.building = uint32_t(Faction::Thebes) | (uint32_t(Stance::Enemy) << 8);
    CHECK(f.sim.command(f.at, c) == CommandResult::Ok);
    CHECK(f.sim.stance(f.at, Faction::Thebes) == Stance::Enemy);
    CHECK(!f.sim.trade_open(Faction::Thebes, Faction::Athens));
    CHECK(!f.sim.trade_open(Faction::Athens, Faction::Thebes));
}

TEST(relations_the_war_cry_passes_a_friend_by) {
    Field f;
    const Vec2 hero = f.sim.heroes().begin()->second.pos;
    const uint32_t a = f.sim.spawn_unit(f.th, UnitKind::Runner, hero + Vec2{3.0f, 0.0f}), b = f.sim.spawn_unit(f.at, UnitKind::Hoplite, hero + Vec2{0.0f, 3.0f});
    CHECK(f.sim.set_stance(f.sp, Faction::Thebes, Stance::Friendly) == CommandResult::Ok);
    HeroInput in;
    in.buttons = kBtnCry;
    in.seq = 1;
    f.sim.set_hero_input(f.sp, in);
    f.run(0.1);
    CHECK(f.sim.units().at(a).stun <= 0);
    CHECK(f.sim.units().at(b).stun > 0);
}

TEST(relations_the_gods_curses_pass_their_friends_by) {
    Field f;
    const uint8_t gods = f.sim.add_player(Faction::Gods, "g", false);
    CHECK(f.sim.set_stance(gods, Faction::Sparta, Stance::Friendly) == CommandResult::Ok);
    f.sim.add_devotion_for_tests(2000);
    const float before = f.sim.bronze_income();
    CHECK(before > 0);
    auto cast = [&](Power p) {
        Command c;
        c.type = Command::Type::Power;
        c.building = uint32_t(p);
        CHECK(f.sim.command(gods, c) == CommandResult::Ok);
    };
    cast(Power::LameFoot);
    cast(Power::BadHarvest);
    f.run(f.sim.config().gods.warn_s + 0.5);
    CHECK(f.sim.lame_left() <= 0);  // the Spartan is their friend
    CHECK(f.sim.harvest_left() > 0);  // Thebes is not
    CHECK(f.sim.bronze_income() < before);
}

TEST(relations_a_city_does_not_chase_what_it_can_no_longer_see) {
    Field f;
    f.sim.set_bot(f.th, true);  // (a player's idle soldier would only go back to its spot)
    CHECK(f.sim.set_stance(f.th, Faction::Athens, Stance::Enemy) == CommandResult::Ok);
    const Vec2 mid{f.sim.map().world_width() * 0.5f, f.sim.map().world_height() * 0.5f};
    const Vec2 toward = (mid - f.open) * (1.0f / distance(mid, f.open));
    const uint32_t a = f.sim.spawn_unit_for_tests(f.th, UnitKind::Brute, f.open), prey = f.sim.spawn_unit_for_tests(f.at, UnitKind::Worker, f.open + toward * 8.0f);
    f.sim.tick();
    CHECK(f.sim.units().at(a).order == Unit::Order::Attack);
    f.sim.place_unit_for_tests(prey, f.sim.units().at(a).pos + toward * 55.0f);  // inside the leash, out of sight
    f.sim.tick();
    CHECK(f.sim.units().at(a).order == Unit::Order::Move);
    f.run(20);
    CHECK(f.sim.units().at(a).order != Unit::Order::Move || distance(f.sim.units().at(a).pos, f.open) < 55.0f);
    CHECK(distance(f.sim.units().at(a).goal, f.open) < 48.0f);  // where it left their sight, not where it went
}

TEST(relations_an_order_onto_an_enemy_unit_is_an_order_to_kill_it) {
    Field f;
    CHECK(f.sim.set_stance(f.th, Faction::Athens, Stance::Enemy) == CommandResult::Ok);
    const Vec2 mid{f.sim.map().world_width() * 0.5f, f.sim.map().world_height() * 0.5f};
    const Vec2 toward = (mid - f.open) * (1.0f / distance(mid, f.open));
    const uint32_t a = f.sim.spawn_unit_for_tests(f.th, UnitKind::Brute, f.open), prey = f.sim.spawn_unit_for_tests(f.at, UnitKind::Worker, f.open + toward * 40.0f);
    Command go;
    go.type = Command::Type::Move;
    go.units = {a};
    go.target = f.open + toward * 40.5f;  // on the Worker, near enough
    CHECK(f.sim.command(f.th, go) == CommandResult::Ok);
    CHECK(f.sim.units().at(a).order == Unit::Order::Attack);
    CHECK_EQ(f.sim.units().at(a).target, prey);
    // Past the leash, but a second unit of ours still sees it: the chase goes on.
    f.sim.spawn_unit_for_tests(f.th, UnitKind::Worker, f.open + toward * 70.0f);
    f.sim.place_unit_for_tests(prey, f.open + toward * 75.0f);
    f.sim.tick();
    CHECK(f.sim.units().at(a).order == Unit::Order::Attack);
    // Gone from sight: to where it was last seen, and no farther.
    f.sim.place_unit_for_tests(prey, f.open + toward * 75.0f + Vec2{-toward.y, toward.x} * 70.0f);
    f.sim.tick();
    CHECK(f.sim.units().at(a).order == Unit::Order::Move);
    CHECK(distance(f.sim.units().at(a).goal, f.open + toward * 75.0f) < 3.0f);
}

TEST(relations_an_order_beside_a_neutral_unit_is_only_a_move) {
    Field f;
    const uint32_t a = f.sim.spawn_unit_for_tests(f.th, UnitKind::Brute, f.open);
    f.sim.spawn_unit_for_tests(f.at, UnitKind::Worker, f.open + Vec2{8.0f, 0.0f});
    Command go;
    go.type = Command::Type::Move;
    go.units = {a};
    go.target = f.open + Vec2{8.0f, 0.0f};
    CHECK(f.sim.command(f.th, go) == CommandResult::Ok);
    CHECK(f.sim.units().at(a).order == Unit::Order::Move);
}
