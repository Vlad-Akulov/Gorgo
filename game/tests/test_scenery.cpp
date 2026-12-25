// The old buildings (docs/features/scenery.md): village houses, watch-towers, sanctuary ruins and the broken gate.
#include <memory>

#include "gorgo/game/messages.h"
#include "gorgo/game/sim.h"
#include "test.h"

using namespace gorgo::game;

namespace {
struct Rig {
    std::shared_ptr<const GameMap> map;
    std::unique_ptr<Sim> sim;
    uint8_t th, me, sp;
    Rig() {
        std::string err;
        auto m = GameMap::load_file(std::string(GORGO_MAPS_DIR) + "/proto0.json", &err);
        if (!m) gorgo::test::fail(__FILE__, __LINE__, "cannot load proto0: " + err);
        map = std::make_shared<const GameMap>(std::move(*m));
        SimConfig c;
        c.match_seconds = 3000.0f;
        c.kleos_goal = 100000;
        c.objectives.beast_count = 0;
        c.objectives.hydra_at = 0;
        sim = std::make_unique<Sim>(map, c);
        th = sim->add_player(Faction::Thebes, "t", false);
        me = sim->add_player(Faction::Merchants, "m", false);
        sp = sim->add_player(Faction::Sparta, "s", false);
        sim->begin_match();
    }
    void run(double s) {
        for (int i = 0, n = int(s * sim->config().tick_hz); i < n; ++i) sim->tick();
    }
    const Site& site(SiteKind k) const {
        for (const Site& s : sim->sites())
            if (s.kind == k) return s;
        gorgo::test::fail(__FILE__, __LINE__, "no such site");
        return sim->sites().front();
    }
    size_t count(SiteKind k) const {
        size_t n = 0;
        for (const Site& s : sim->sites()) n += s.kind == k;
        return n;
    }
    uint32_t unit(uint8_t p, Vec2 at) { return sim->spawn_unit_for_tests(p, UnitKind::Runner, at); }
};
}  // namespace

TEST(scenery_the_prototype_map_has_two_villages_two_towers_and_two_ruins) {
    Rig r;
    CHECK(r.count(SiteKind::Village) == 2);
    CHECK(r.count(SiteKind::Tower) == 2);
    CHECK(r.count(SiteKind::Ruin) == 2);
    CHECK(r.site(SiteKind::Village).doors.size() == 5);
}

TEST(scenery_a_villager_joins_a_city_once_until_the_houses_fill_again) {
    Rig r;
    const size_t before = r.sim->population(r.th);
    r.unit(r.th, r.site(SiteKind::Village).doors.front() + Vec2{3.0f, 0.0f});
    r.run(1.0);
    CHECK(r.sim->population(r.th) == before + 2);  // the caller and the villager
    CHECK(r.site(SiteKind::Village).rest > 0);
    r.unit(r.th, r.site(SiteKind::Village).doors.back() + Vec2{3.0f, 0.0f});
    r.run(1.0);
    CHECK(r.sim->population(r.th) == before + 3);
}

TEST(scenery_a_ruin_pays_the_first_to_reach_it) {
    Rig r;
    const double wood = r.sim->player(r.th)->wood;
    r.unit(r.th, r.site(SiteKind::Ruin).pos + Vec2{3.0f, 0.0f});
    r.run(0.5);
    CHECK(r.sim->player(r.th)->wood >= wood + r.sim->config().scenery.ruin_wood);
    CHECK(r.site(SiteKind::Ruin).rest > 0);
}

TEST(scenery_a_climbed_tower_gives_its_side_the_view_for_a_while) {
    Rig r;
    r.unit(r.th, r.site(SiteKind::Tower).pos + Vec2{3.0f, 0.0f});
    r.run(1.0);
    CHECK(r.site(SiteKind::Tower).watcher == kNoWatcher);  // still climbing
    r.run(3.0);
    CHECK(r.site(SiteKind::Tower).watcher == r.th);
    r.run(double(r.sim->config().scenery.view_s) + 1.0);
    CHECK(r.site(SiteKind::Tower).watcher == kNoWatcher);
}

TEST(scenery_the_broken_gate_cuts_harm) {
    Rig r;
    const auto* choke = r.map->features_of("chokepoint").front();
    const Vec2 at = r.map->tile_center(choke->tx, choke->ty);
    CHECK(r.sim->in_gate(at));
    CHECK(!r.sim->in_gate(at + Vec2{30.0f, 0.0f}));
}

TEST(scenery_the_new_event_crosses_the_wire) {
    Event e;
    e.type = Event::Type::SceneryFound;
    e.value = scenery_value(SiteKind::Ruin, 12);
    const auto back = decode_events(encode_events(std::vector<Event>{e}));
    CHECK(back.has_value() && back->size() == 1 && (*back)[0].value == e.value);
}

TEST(scenery_a_labyrinth_mouth_gives_a_waiting_unit_something_once_in_a_while) {
    Rig r;
    const Vec2 a = r.sim->map().walkable({40.0f, 40.0f}) ? Vec2{40.0f, 40.0f} : r.sim->map().nearest_walkable({40.0f, 40.0f});
    r.sim->set_maze(r.map, {MazePortal{a, a}, MazePortal{a + Vec2{30.0f, 0.0f}, a}});
    const SceneryConfig& c = r.sim->config().scenery;
    const double wood = r.sim->player(r.th)->wood;
    r.unit(r.th, a);
    r.run(double(c.mouth_wait_s) - 1.0);
    CHECK(r.sim->player(r.th)->wood < wood + c.mouth_wood);  // it has to wait
    r.run(1.5);
    CHECK(r.sim->player(r.th)->wood >= wood + c.mouth_wood);
    const double after = r.sim->player(r.th)->wood;
    r.unit(r.th, a + Vec2{30.0f, 0.0f});  // no second mouth straight after
    r.run(double(c.mouth_wait_s) + 1.0);
    CHECK(r.sim->player(r.th)->wood < after + c.mouth_wood);
}

TEST(scenery_a_monsters_hide_sells_for_whoever_kills_it) {
    Rig r;
    const Vec2 at = r.sim->map().nearest_walkable({60.0f, 60.0f});
    r.sim->summon_beast_for_tests(at);
    const uint32_t beast = r.sim->beasts().rbegin()->first;
    const double silver = r.sim->player(r.me)->bronze;
    r.sim->hit_beast_for_tests(beast, 100000, r.me);
    CHECK(r.sim->player(r.me)->bronze == silver + r.sim->config().scenery.hide_silver);
}

TEST(scenery_corinth_can_claim_the_moonstone_with_two) {
    Rig r;
    r.sim->start_world_event(WorldEventKind::FallenStar);
    const Vec2 at = r.sim->world_events().back().pos;
    const int bars = r.sim->player(r.me)->adamant;
    r.unit(r.me, at);
    r.run(0.2);
    CHECK(r.sim->player(r.me)->adamant == bars);
    r.unit(r.me, at);
    r.run(0.2);
    CHECK(r.sim->player(r.me)->adamant == bars + 1);
}

TEST(scenery_the_spartan_is_paid_for_the_raw_ore_off_a_carrier) {
    Rig r;
    auto kill = [&](bool ore) {
        const double before = r.sim->player(r.sp)->drachma;
        const uint32_t u = r.sim->spawn_unit_for_tests(r.th, UnitKind::Trader, r.site(SiteKind::Ruin).pos + Vec2{20.0f, 0.0f});
        if (ore) r.sim->give_ore_for_tests(u);
        r.sim->damage_unit_for_tests(u, 100000, r.sp);
        return r.sim->player(r.sp)->drachma - before;
    };
    const double plain = kill(false);
    CHECK_EQ(kill(true) - plain, double(r.sim->config().scenery.ore_fence_drachma));
}
