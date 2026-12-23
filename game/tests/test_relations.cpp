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
