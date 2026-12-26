// City and Corinth bots turn on whoever runs away with the match (docs/features/relations.md).
#include <memory>

#include "gorgo/game/bots.h"
#include "gorgo/game/sim.h"
#include "test.h"

using namespace gorgo::game;

namespace {
struct Rig {
    std::shared_ptr<const GameMap> map;
    std::unique_ptr<Sim> sim;
    uint8_t sp, th, at, me;
    Bot theban{1}, athenian{2}, corinthian{3};
    Rig() {
        std::string err;
        auto m = GameMap::load_file(std::string(GORGO_MAPS_DIR) + "/proto0.json", &err);
        if (!m) gorgo::test::fail(__FILE__, __LINE__, "cannot load proto0: " + err);
        map = std::make_shared<const GameMap>(std::move(*m));
        SimConfig c;
        c.kleos_goal = 360;
        c.match_seconds = 3000.0f;
        c.neutral_start = true;
        c.economy.tiered = c.economy.scarce = true;
        sim = std::make_unique<Sim>(map, c);
        sp = sim->add_player(Faction::Sparta, "s", true);
        th = sim->add_player(Faction::Thebes, "t", true);
        at = sim->add_player(Faction::Athens, "a", true);
        me = sim->add_player(Faction::Merchants, "m", true);
        sim->begin_match();
    }
    void run(float seconds) {
        for (int i = 0, n = int(seconds * sim->config().tick_hz); i < n; ++i) {
            theban.think(*sim, th);
            athenian.think(*sim, at);
            corinthian.think(*sim, me);
            sim->tick();
        }
    }
};
}  // namespace

TEST(bots_turn_on_the_front_runner_and_make_peace_when_the_lead_closes) {
    Rig r;
    r.sim->give_kleos_for_tests(Faction::Merchants, 150);
    r.sim->give_kleos_for_tests(Faction::Athens, 80);
    r.run(6);
    CHECK(r.sim->stance(r.at, Faction::Merchants) == Stance::Enemy);
    CHECK(r.sim->stance(r.th, Faction::Merchants) == Stance::Enemy);
    CHECK(r.sim->stance(r.th, Faction::Athens) != Stance::Enemy);  // only the front runner is picked
    r.sim->give_kleos_for_tests(Faction::Athens, 65);              // 145: Athens have caught up, Thebes have not
    r.run(12);
    CHECK(r.sim->stance(r.at, Faction::Merchants) == Stance::Neutral);
    CHECK(r.sim->stance(r.th, Faction::Merchants) == Stance::Enemy);
}

TEST(bots_leave_a_small_lead_and_the_early_match_alone) {
    Rig r;
    r.sim->give_kleos_for_tests(Faction::Merchants, 60);  // well ahead, but of nothing much yet
    r.run(6);
    CHECK(r.sim->stance(r.at, Faction::Merchants) == Stance::Neutral);
    r.sim->give_kleos_for_tests(Faction::Merchants, 60);
    r.sim->give_kleos_for_tests(Faction::Athens, 90);  // 30 behind
    r.run(6);
    CHECK(r.sim->stance(r.at, Faction::Merchants) == Stance::Neutral);
}

TEST(bots_at_war_hunt_the_leaders_trader) {
    Rig r;
    r.sim->give_kleos_for_tests(Faction::Athens, 200);
    const Vec2 near = r.map->nearest_walkable(r.map->start("thebes") + Vec2{40.0f, 0.0f});
    const uint32_t cart = r.sim->spawn_unit_for_tests(r.at, UnitKind::Trader, near);
    r.sim->give_cargo_for_tests(cart, 5);
    for (int i = 0; i < 6; ++i) r.sim->spawn_unit_for_tests(r.th, UnitKind::Shieldwall, r.map->nearest_walkable(r.map->start("thebes") + Vec2{float(i), 6.0f}));
    Bot only{1};
    bool went = false, gone = false;
    for (int i = 0; i < 60 * 60 && !gone; ++i) {
        only.think(*r.sim, r.th);
        r.sim->tick();
        const auto it = r.sim->units().find(cart);
        gone = it == r.sim->units().end() || it->second.hp <= 0;
        if (!gone)
            for (const auto& [id, u] : r.sim->units()) went |= u.owner == r.th && (u.order == Unit::Order::AttackMove || u.order == Unit::Order::Attack) && distance(u.goal, it->second.pos) < 8.0f;
    }
    CHECK(went);
    CHECK(gone);
}
