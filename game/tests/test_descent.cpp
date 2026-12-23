// The Gods' Descent deals: a solo hero is dropped into the Labyrinth for a lasting buff (gods.h, "Deals").
#include <memory>

#include "gorgo/game/game_server.h"
#include "gorgo/game/maze_host.h"
#include "test.h"

using namespace gorgo::game;
using namespace gorgo::net;

namespace {

std::shared_ptr<const GameMap> arena() {
    std::string err;
    auto m = GameMap::load_file(std::string(GORGO_TEST_DATA) + "/test_arena.json", &err);
    if (!m) gorgo::test::fail(__FILE__, __LINE__, "cannot load arena: " + err);
    return std::make_shared<const GameMap>(std::move(*m));
}

struct Rig {
    MemoryNetwork net;
    MemoryTransport smem{net, Address::ipv4(10, 0, 0, 1, 7000)};
    std::unique_ptr<GameServer> server;
    Rig() {
        GameServerConfig cfg;
        cfg.maze = true;
        cfg.bots_fill_seats = false;
        server = std::make_unique<GameServer>(smem, arena(), cfg);
        for (uint8_t i = 0; i < 8 && sim().player(i); ++i) sim().set_bot(i, false);
        sim().begin_match();
    }
    Sim& sim() { return server->sim_for_tests(); }
};

}  // namespace

TEST(gods_descent_deals_drop_a_solo_hero_into_the_labyrinth_and_pay_in_health) {
    Rig r;
    Sim& sim = r.sim();
    uint8_t gd = 255, sp = 255;
    for (uint8_t i = 0; i < 8 && sim.player(i); ++i) {
        if (sim.player(i)->faction == Faction::Gods) gd = i;
        if (sim.player(i)->faction == Faction::Sparta) sp = i;
    }
    CHECK(gd != 255 && sp != 255);
    sim.add_devotion_for_tests(500);
    const int hp0 = sim.hero_max_hp(sp);
    Command offer;
    offer.type = Command::Type::Power;
    offer.building = uint32_t(DealId::MinosDescent);
    CHECK(sim.command(gd, offer) == CommandResult::Ok);
    Command yes;
    yes.type = Command::Type::Power;
    yes.building = kDealAccept;
    CHECK(sim.command(sp, yes) == CommandResult::Ok);
    const auto it = sim.heroes().find(sim.player(sp)->hero);
    CHECK(it != sim.heroes().end());
    CHECK(in_maze(it->second.pos));
    CHECK_EQ(sim.hero_max_hp(sp), hp0);  // the health is for the task done below
    sim.pact_progress(sp, PactTask::Loot, 2);
    for (int i = 0; i < 2; ++i) sim.tick();
    CHECK(sim.hero_max_hp(sp) == hp0 * (100 + sim.config().gods.descent_hp_pct) / 100);
}
