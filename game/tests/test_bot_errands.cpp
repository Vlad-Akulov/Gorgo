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
    cfg.world_events.enabled = false;  // nothing random to draw it away
    cfg.gods.oracle_pacts = false;     // ... nor a pact that sends it to the old buildings instead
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

namespace {
std::shared_ptr<const GameMap> proto() {
    std::string err;
    auto m = GameMap::load_file(std::string(GORGO_MAPS_DIR) + "/proto0.json", &err);
    if (!m) gorgo::test::fail(__FILE__, __LINE__, "cannot load proto0: " + err);
    return std::make_shared<const GameMap>(std::move(*m));
}
SimConfig quiet() {
    SimConfig cfg;
    cfg.match_seconds = 600.0f;
    cfg.kleos_goal = 100000;
    cfg.objectives.beast_count = 0;
    cfg.objectives.hydra_at = 0;
    return cfg;
}
void run(Sim& sim, Bot& bot, uint8_t seat, double seconds) {
    for (int i = 0, n = int(seconds * sim.config().tick_hz); i < n; ++i) bot.think(sim, seat), sim.tick();
}
}  // namespace

TEST(bot_corinth_sends_two_guards_to_claim_the_moonstone) {
    Sim sim(proto(), quiet());
    const uint8_t mc = sim.add_player(Faction::Merchants, "m", true);
    sim.begin_match();
    for (int i = 0; i < 2; ++i) sim.spawn_unit_for_tests(mc, UnitKind::Guard, sim.shop().pos + Vec2{float(i) * 2.0f, 8.0f});
    const int had = sim.player(mc)->adamant;
    sim.start_world_event(WorldEventKind::FallenStar);
    Bot bot(1);
    run(sim, bot, mc, 90.0);
    CHECK(sim.player(mc)->adamant > had);
}

TEST(bot_city_tramples_a_standard_that_fell_with_the_spartan) {
    Sim sim(proto(), quiet());
    const uint8_t sp = sim.add_player(Faction::Sparta, "s", false);
    const uint8_t at = sim.add_player(Faction::Athens, "a", true);
    sim.begin_match();
    const uint32_t hero = sim.heroes().begin()->first;
    sim.give_standard_for_tests(sp);
    const Vec2 field = sim.map().nearest_walkable(sim.map().start("athens") + Vec2{40.0f, 20.0f});
    sim.place_hero_for_tests(hero, field);
    sim.hurt_hero(hero, 100000, 0);
    for (int i = 0; i < 2; ++i) sim.spawn_unit_for_tests(at, UnitKind::Hoplite, sim.map().start("athens") + Vec2{float(i) * 2.0f, 8.0f});
    Bot bot(1);
    run(sim, bot, at, 60.0);
    CHECK(sim.player(sp)->banner == gorgo::game::Banner::None);
    CHECK(sim.kleos(Faction::Athens) > 0);
}

TEST(bot_corinth_takes_the_silver_off_a_citys_tripod) {
    Sim sim(proto(), quiet());
    const uint8_t mc = sim.add_player(Faction::Merchants, "m", true);
    sim.begin_match();
    Site tripod;
    tripod.id = 900000, tripod.kind = SiteKind::Tripod, tripod.view_left = 120.0f;
    tripod.pos = sim.map().nearest_walkable(sim.shop().pos + Vec2{40.0f, 10.0f});
    sim.add_site_for_tests(tripod);
    for (int i = 0; i < 4; ++i) sim.spawn_unit_for_tests(mc, UnitKind::Guard, sim.shop().pos + Vec2{float(i) * 2.0f, 8.0f});  // (some go for the Palladium)
    int taken = 0;
    Bot bot(1);
    for (int i = 0, n = int(150 * sim.config().tick_hz); i < n; ++i) {
        bot.think(sim, mc);
        sim.tick();
        for (const Event& e : sim.take_events()) taken += e.type == Event::Type::SceneryFound && (e.value & 0xF) == int(SiteKind::Tripod);
    }
    CHECK_EQ(taken, 1);
}
