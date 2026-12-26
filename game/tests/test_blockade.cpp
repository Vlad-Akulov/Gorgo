// The blockade of the port: who can take it, what it stops, what it seizes, and how Corinth breaks it.
#include <memory>

#include "gorgo/game/bots.h"
#include "gorgo/game/sim.h"
#include "test.h"

using namespace gorgo::game;

namespace {

struct Rig {
    Sim sim;
    uint8_t sp = 0, th = 0, mc = 0;
    static std::shared_ptr<const GameMap> arena() {
        std::string err;
        auto m = GameMap::load_file(std::string(GORGO_TEST_DATA) + "/test_arena.json", &err);
        if (!m) gorgo::test::fail(__FILE__, __LINE__, "cannot load arena: " + err);
        return std::make_shared<const GameMap>(std::move(*m));
    }
    static SimConfig cfg() {
        SimConfig c;
        c.match_seconds = 900.0f;
        return c;
    }
    Rig() : sim(arena(), cfg()) {
        sp = sim.add_player(Faction::Sparta, "s", false);
        th = sim.add_player(Faction::Thebes, "t", false);
        mc = sim.add_player(Faction::Merchants, "m", false);
        sim.begin_match();
    }
    void run(double seconds) {
        for (int i = 0, n = int(seconds * sim.config().tick_hz); i < n; ++i) sim.tick();
    }
    std::vector<uint32_t> at_port(uint8_t player, UnitKind kind, int n) {
        std::vector<uint32_t> out;
        for (int i = 0; i < n; ++i) out.push_back(sim.spawn_unit(player, kind, sim.port().pos + Vec2{float(i), 0}));
        return out;
    }
};

}  // namespace

TEST(blockade_takes_fighters_and_time_and_provokes_corinth) {
    Rig r;
    r.at_port(r.th, UnitKind::Runner, 3);
    r.run(15);
    CHECK(!r.sim.blockaded());
    r.at_port(r.th, UnitKind::Runner, 1);
    r.run(5);
    CHECK(!r.sim.blockaded());
    r.run(7);
    CHECK(r.sim.blockaded());
    CHECK(r.sim.stance(r.mc, Faction::Thebes) == Stance::Enemy);
}

TEST(blockade_is_broken_by_as_many_of_corinths_blades) {
    Rig r;
    r.at_port(r.th, UnitKind::Shieldwall, 4);
    r.run(12);
    CHECK(r.sim.blockaded());
    r.at_port(r.mc, UnitKind::Guard, 8);
    r.run(7);
    CHECK(!r.sim.blockaded());
}

TEST(blockade_seizes_kleos_only_from_a_corinth_far_ahead) {
    Rig r;
    r.sim.give_kleos_for_tests(Faction::Merchants, 40);
    r.at_port(r.th, UnitKind::Shieldwall, 6);
    r.run(30);
    CHECK(r.sim.blockaded());
    CHECK(r.sim.kleos(Faction::Thebes) < 10);
    r.sim.give_kleos_for_tests(Faction::Merchants, 60);
    const int corinth = r.sim.kleos(Faction::Merchants), thebes = r.sim.kleos(Faction::Thebes);
    r.run(13);
    CHECK(r.sim.kleos(Faction::Merchants) <= corinth - 8);
    CHECK(r.sim.kleos(Faction::Thebes) >= thebes + 8);
}

TEST(blockade_keeps_supply_ships_offshore) {
    Rig r;
    Command c;
    c.type = Command::Type::Trade;
    c.building = uint32_t(MerchantAction::Ship);
    CHECK(r.sim.command(r.mc, c) == CommandResult::Ok);
    const auto ids = r.at_port(r.th, UnitKind::Shieldwall, 6);
    r.run(90);
    CHECK_EQ(int(r.sim.merchant().ships.size()), 1);
    Command away;
    away.type = Command::Type::Move;
    away.units = ids;
    away.target = r.sim.map().start("thebes");
    CHECK(r.sim.command(r.th, away) == CommandResult::Ok);
    r.run(60);
    CHECK(!r.sim.blockaded());
    CHECK_EQ(int(r.sim.merchant().ships.size()), 0);
}

TEST(blockade_bots_take_the_port_and_corinth_answers_it) {
    Rig r;
    r.sim.give_kleos_for_tests(Faction::Merchants, 100);
    const Vec2 home = r.sim.map().start("thebes");
    for (int i = 0; i < 12; ++i) r.sim.spawn_unit(r.th, UnitKind::Shieldwall, home + Vec2{float(i % 4), float(i / 4)});
    r.sim.give_silver_for_tests(r.mc, 0);  // (no blades until the port is taken)
    Bot thebes(1), corinth(2);
    bool taken = false, answered = false;
    for (int i = 0; i < 240 * r.sim.config().tick_hz && r.sim.phase() == kPhaseRunning; ++i) {
        thebes.think(r.sim, r.th);
        corinth.think(r.sim, r.mc);
        r.sim.tick();
        if (!taken && r.sim.merchant().blockader == r.th) r.sim.give_silver_for_tests(r.mc, 1000), taken = true;
        for (const auto& [id, u] : r.sim.units())
            answered |= u.owner == r.mc && u.hp > 0 && is_fighter(u.kind) && distance(u.pos, r.sim.port().pos) <= r.sim.config().merchants.blockade_radius;
    }
    CHECK(taken);
    CHECK(answered);
}
