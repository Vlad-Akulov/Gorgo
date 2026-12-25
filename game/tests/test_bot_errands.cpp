// Bots use the holy places and the old buildings (game/src/bot_errands.cpp).
#include <cstdio>
#include <memory>
#include <set>

#include "gorgo/game/bots.h"
#include "gorgo/game/sim.h"
#include "test.h"

using namespace gorgo::game;

TEST(bot_cities_and_corinth_call_on_the_shrines_stones_and_old_buildings) {
    std::string err;
    auto m = GameMap::load_file(std::string(GORGO_MAPS_DIR) + "/proto0.json", &err);
    if (!m) gorgo::test::fail(__FILE__, __LINE__, "cannot load proto0: " + err);
    SimConfig cfg;
    cfg.match_seconds = 600.0f;
    cfg.kleos_goal = 100000;
    cfg.objectives.beast_count = 0;
    cfg.objectives.hydra_at = 0;
    Sim sim(std::make_shared<const GameMap>(std::move(*m)), cfg);
    const uint8_t th = sim.add_player(Faction::Thebes, "t", true);
    const uint8_t at = sim.add_player(Faction::Athens, "a", true);
    const uint8_t mc = sim.add_player(Faction::Merchants, "m", true);
    sim.begin_match();
    Bot bt(1), ba(1), bm(1);
    std::set<uint32_t> offered, called;
    int riddles = 0;
    for (int i = 0, n = int(540 * cfg.tick_hz); i < n; ++i) {
        bt.think(sim, th);
        ba.think(sim, at);
        bm.think(sim, mc);
        sim.tick();
        for (const Event& e : sim.take_events()) {
            if (e.type == Event::Type::ShrineBlessing) offered.insert(e.b);
            if (e.type == Event::Type::SceneryFound) called.insert(e.b);
            riddles += e.type == Event::Type::RiddleAnswered;
        }
    }
    std::fprintf(stderr, "bot errands: offerings by %zu seats, buildings by %zu seats, riddles %d\n", offered.size(), called.size(), riddles);
    CHECK(!offered.empty());
    CHECK(!called.empty());
    CHECK(riddles > 0);
}

TEST(bot_waits_at_a_labyrinth_mouth_until_it_pays) {
    std::string err;
    auto m = GameMap::load_file(std::string(GORGO_MAPS_DIR) + "/proto0.json", &err);
    if (!m) gorgo::test::fail(__FILE__, __LINE__, "cannot load proto0: " + err);
    auto map = std::make_shared<const GameMap>(std::move(*m));
    SimConfig cfg;
    cfg.match_seconds = 600.0f;
    cfg.kleos_goal = 100000;
    cfg.objectives.beast_count = 0;
    cfg.objectives.hydra_at = 0;
    Sim sim(map, cfg);
    const uint8_t mc = sim.add_player(Faction::Merchants, "m", true);
    sim.begin_match();
    // One mouth, next to home, and no monsters or heroes.
    const Vec2 at = map->nearest_walkable(sim.shop().pos + Vec2{30.0f, 0.0f});
    sim.set_maze(map, {MazePortal{at, at}});
    Bot bot(1);
    int paid = 0;
    for (int i = 0, n = int(300 * cfg.tick_hz); i < n; ++i) {
        bot.think(sim, mc);
        sim.tick();
        for (const Event& e : sim.take_events()) paid += e.type == Event::Type::SceneryFound && (e.value & 0xF) == int(SiteKind::Mouth);
    }
    CHECK(paid >= 1);
}
