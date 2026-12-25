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
