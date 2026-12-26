// Corinth's caravans are chariots: fast, stopped a moment at each end, slowed by a hit (docs/features/chariots.md).
#include <cmath>
#include <memory>

#include "gorgo/game/sim.h"
#include "test.h"

using namespace gorgo::game;

namespace {
struct Rig {
    std::unique_ptr<Sim> sim;
    uint8_t th = 0, mc = 0;
    Rig() {
        std::string err;
        auto m = GameMap::load_file(std::string(GORGO_TEST_DATA) + "/test_arena.json", &err);
        if (!m) gorgo::test::fail(__FILE__, __LINE__, "cannot load arena: " + err);
        SimConfig c;
        c.match_seconds = 900.0f;
        sim = std::make_unique<Sim>(std::make_shared<const GameMap>(std::move(*m)), c);
        sim->add_player(Faction::Sparta, "s", false);
        th = sim->add_player(Faction::Thebes, "t", false);
        mc = sim->add_player(Faction::Merchants, "m", false);
        sim->begin_match();
    }
    CommandResult act(MerchantAction a) {
        Command c;
        c.type = Command::Type::Trade;
        c.building = uint32_t(a);
        return sim->command(mc, c);
    }
    uint32_t caravan() {
        sim->give_silver_for_tests(mc, 100);
        act(MerchantAction::Caravan);
        for (const auto& [id, u] : sim->units())
            if (u.owner == mc && u.kind == UnitKind::Trader) return id;
        gorgo::test::fail(__FILE__, __LINE__, "no caravan");
        return 0;
    }
    float walked(uint32_t id, Vec2 to, float seconds) {
        const Vec2 from = sim->units().at(id).pos;
        Command c;
        c.type = Command::Type::Move;
        c.units = {id};
        c.target = to;
        sim->command(mc, c);
        for (int i = 0, n = int(seconds * sim->config().tick_hz); i < n; ++i) sim->tick();
        return distance(from, sim->units().at(id).pos);
    }
};
}  // namespace

TEST(a_chariot_runs_fast_and_a_hit_slows_it) {
    Rig r;
    const uint32_t id = r.caravan();
    const Vec2 start = r.sim->units().at(id).pos;
    const float fast = r.walked(id, start + Vec2{60.0f, 0}, 1.0f);
    CHECK(fast > 12.0f);  // (a city Trader makes 5.5)
    r.sim->place_unit_for_tests(id, start);
    r.sim->damage_unit_for_tests(id, 5, 0);
    const float slow = r.walked(id, start + Vec2{60.0f, 0}, 1.0f);
    CHECK(slow < fast * 0.65f);
}

TEST(a_hired_blade_rides_with_its_chariot_and_keeps_up) {
    Rig r;
    const uint32_t id = r.caravan();
    const Vec2 start = r.sim->units().at(id).pos;
    const uint32_t guard = r.sim->spawn_unit_for_tests(r.mc, UnitKind::Guard, start + Vec2{-2.0f, 0});
    Command e;
    e.type = Command::Type::Escort;
    e.units = {guard};
    e.building = id;
    CHECK(r.sim->command(r.mc, e) == CommandResult::Ok);
    r.walked(id, start + Vec2{60.0f, 0}, 4.0f);
    CHECK(distance(r.sim->units().at(guard).pos, r.sim->units().at(id).pos) < 8.0f);
}

TEST(a_standing_order_fills_the_berths_and_can_be_taken_back) {
    Rig r;
    r.sim->give_silver_for_tests(r.mc, 400);
    CHECK(r.act(MerchantAction::Standing) == CommandResult::Ok);
    r.sim->tick();
    r.sim->tick();
    CHECK_EQ(int(r.sim->merchant().ships.size()), r.sim->config().merchants.max_ships);
    CHECK(r.act(MerchantAction::Standing) == CommandResult::Ok);
    for (int i = 0, n = int((r.sim->config().merchants.ship_s + 2) * r.sim->config().tick_hz); i < n; ++i) r.sim->tick();
    CHECK_EQ(int(r.sim->merchant().ships.size()), 0);
}
