// How a player's fighters stand: with no order, holding a spot, guarding an area (docs/features/troop-orders.md).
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
    uint32_t hero = 0;
    const Vec2 mid{128.0f, 128.0f};
    static std::shared_ptr<const GameMap> arena() {
        std::string err;
        auto m = GameMap::load_file(std::string(GORGO_TEST_DATA) + "/test_arena.json", &err);
        if (!m) gorgo::test::fail(__FILE__, __LINE__, "cannot load arena: " + err);
        return std::make_shared<const GameMap>(std::move(*m));
    }
    Rig() : sim(arena(), SimConfig{}) {
        sp = sim.add_player(Faction::Sparta, "s", false);
        th = sim.add_player(Faction::Thebes, "t", false);
        sim.begin_match();
        hero = sim.player(sp)->hero;
    }
    uint32_t shield(Vec2 at) { return sim.spawn_unit(th, UnitKind::Shieldwall, at); }
    float off(uint32_t id, Vec2 spot) { return distance(sim.units().at(id).pos, spot); }
    CommandResult order(Command::Type t, uint32_t id, Vec2 to = {}) {
        Command c;
        c.type = t, c.units = {id}, c.target = to;
        return sim.command(th, c);
    }
    void stand_hero(Vec2 at) { CHECK(sim.teleport_hero(hero, at)); }
    int hero_hp() { return sim.heroes().at(hero).hp; }
};

}  // namespace

TEST(troop_orders_an_unordered_soldier_is_not_led_away_and_walks_back) {
    Rig r;
    const Vec2 spot = r.mid;
    const uint32_t id = r.shield(spot);
    r.stand_hero(spot + Vec2{25.0f, 0});  // inside the old 30 m notice
    run(r.sim, 4);
    CHECK(r.off(id, spot) < 1.0f);
    r.stand_hero(spot + Vec2{8.0f, 0});  // near: it goes for him
    run(r.sim, 1);
    CHECK(r.off(id, spot) > 1.0f);
    r.stand_hero(spot + Vec2{40.0f, 0});  // and he draws off
    run(r.sim, 8);
    CHECK(r.off(id, spot) < 2.5f);
}

TEST(troop_orders_one_holding_never_steps_off_but_still_strikes) {
    Rig r;
    const Vec2 spot = r.mid;
    const uint32_t id = r.shield(spot);
    CHECK(r.order(Command::Type::Hold, id) == CommandResult::Ok);
    r.stand_hero(spot + Vec2{6.0f, 0});
    run(r.sim, 3);
    CHECK(r.off(id, spot) < 0.5f);
    const int hp = r.hero_hp();
    r.stand_hero(spot + Vec2{1.6f, 0});
    run(r.sim, 3);
    CHECK(r.hero_hp() < hp);
    CHECK(r.off(id, spot) < 2.5f);  // (the two bodies make room for each other)
}

TEST(troop_orders_one_guarding_an_area_fights_inside_it_and_no_farther) {
    Rig r;
    const Vec2 spot = r.mid;
    const uint32_t id = r.shield(spot + Vec2{-20.0f, 0});
    CHECK(r.order(Command::Type::Defend, id, spot) == CommandResult::Ok);
    run(r.sim, 8);
    CHECK(r.off(id, spot) < 2.5f);
    r.stand_hero(spot + Vec2{14.0f, 0});
    run(r.sim, 2);
    CHECK(r.off(id, spot) > 3.0f);
    r.stand_hero(spot + Vec2{45.0f, 0});
    run(r.sim, 8);
    CHECK(r.off(id, spot) <= 17.0f);
    CHECK(r.order(Command::Type::Move, id, spot + Vec2{-30.0f, 0}) == CommandResult::Ok);
    CHECK(r.sim.units().at(id).posture == Unit::Posture::Guard);
}

TEST(troop_orders_soldiers_sent_together_march_as_one_and_break_near_the_enemy) {
    Rig r;
    const Vec2 from = r.mid + Vec2{-60.0f, 0}, to = r.mid + Vec2{40.0f, 0};
    const uint32_t fast = r.sim.spawn_unit(r.th, UnitKind::Runner, from), slow = r.shield(from + Vec2{0, 2.0f});
    CHECK(stats_of(UnitKind::Runner).speed > stats_of(UnitKind::Shieldwall).speed);
    Command c;
    c.type = Command::Type::AttackMove, c.units = {fast, slow}, c.target = to;
    CHECK(r.sim.command(r.th, c) == CommandResult::Ok);
    run(r.sim, 6);
    CHECK(distance(r.sim.units().at(fast).pos, r.sim.units().at(slow).pos) < 7.0f);  // still together
    CHECK(r.off(slow, from) > 10.0f);                                              // and on their way
    c.units = {fast};  // sent on its own, it goes at its own pace
    CHECK(r.sim.command(r.th, c) == CommandResult::Ok);
    const Vec2 was = r.sim.units().at(fast).pos;
    run(r.sim, 2);
    CHECK(distance(r.sim.units().at(fast).pos, was) > 1.8f * stats_of(UnitKind::Shieldwall).speed);
}
