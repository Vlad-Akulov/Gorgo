// The scarce economy (docs/features/scarce-economy.md): a slow start that bots can still climb out of.
#include <cstdio>
#include <memory>

#include "gorgo/game/bots.h"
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
SimConfig scarce() {
    SimConfig c;
    c.economy.scarce = true;
    c.match_seconds = 3000.0f;
    c.kleos_goal = 100000;
    return c;
}
int people(const Sim& s, uint8_t owner) {
    int n = 0;
    for (const auto& [id, u] : s.units()) n += u.owner == owner && u.hp > 0;
    return n;
}
}  // namespace

TEST(scarce_cities_start_with_three_people_and_small_change) {
    Sim sim(arena(), scarce());
    const uint8_t th = sim.add_player(Faction::Thebes, "t", false), at = sim.add_player(Faction::Athens, "a", false);
    CHECK(people(sim, th) == 3);
    CHECK(people(sim, at) == 3);
    CHECK(sim.player(th)->bronze <= 6);
    CHECK(sim.price_of(UnitKind::Slinger, false).silver == 3);
    CHECK(sim.price_of(UnitKind::Slinger, false).wood == 1);
    CHECK(sim.price_of(UnitKind::Shieldwall, false).silver == 1);
    CHECK(sim.price_of(UnitKind::Shieldwall, false).wood == 2);
}

TEST(bots_climb_from_a_scarce_start_to_an_army) {
    Sim sim(arena(), scarce());
    const uint8_t sp = sim.add_player(Faction::Sparta, "s", true), th = sim.add_player(Faction::Thebes, "t", true), at = sim.add_player(Faction::Athens, "a", true);
    sim.begin_match();
    Bot bs(1), bt(2), ba(3);
    int doctrine_ticks = 0, th_peak = 0, spears = 0;
    for (int i = 0, n = int(1200 * sim.config().tick_hz); i < n; ++i) {
        bs.think(sim, sp);
        bt.think(sim, th);
        ba.think(sim, at);
        sim.tick();
        doctrine_ticks += sim.doctrine_of(th) > 0;
        if (i % 60 == 0) {
            th_peak = std::max(th_peak, people(sim, th));
            int s = 0;
            for (const auto& [id, u] : sim.units()) s += u.owner == th && u.hp > 0 && u.kind == UnitKind::Shieldwall;
            spears = std::max(spears, s);
        }
        if (i % (120 * 60) == 0) {
            int hop = 0;
            for (const auto& [id, u] : sim.units()) hop += u.owner == at && u.kind == UnitKind::Hoplite;
            std::printf("t=%d thebes %d people %.0f silver %.0f wood arms %d | athens %d people %.0f silver hoplites %d kleos %d\n", i / 60, people(sim, th), sim.player(th)->bronze,
                        sim.player(th)->wood, sim.player(th)->arms, people(sim, at), sim.player(at)->bronze, hop, sim.kleos(Faction::Athens));
        }
    }
    CHECK(th_peak >= 12);
    CHECK(spears > 0);
    CHECK(sim.kleos(Faction::Athens) > 0);
    CHECK(doctrine_ticks > 0);
}
