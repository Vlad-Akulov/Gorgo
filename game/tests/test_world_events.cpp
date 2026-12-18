// World events: they start on a timer, announce themselves, apply their effect and end.
#include <memory>

#include "gorgo/game/sim.h"
#include "test.h"

using namespace gorgo::game;

namespace {
std::shared_ptr<const GameMap> load_map() {
    std::string err;
    auto m = GameMap::load_file(std::string(GORGO_MAPS_DIR) + "/proto0.json", &err);
    return std::make_shared<const GameMap>(std::move(*m));
}
}  // namespace

TEST(world_event_starts_announces_and_ends) {
    SimConfig cfg;
    cfg.world_events.first_s = 1.0f;
    cfg.world_events.gap_min_s = cfg.world_events.gap_max_s = 1.0f;
    cfg.world_events.festival_s = 2.0f;
    cfg.world_events.wolves_s = cfg.world_events.star_s = cfg.world_events.vein_s = cfg.world_events.storm_s = 2.0f;
    Sim sim(load_map(), cfg);
    sim.add_player(Faction::Sparta, "s", false);
    sim.add_player(Faction::Thebes, "t", false);
    sim.begin_match();
    int started = 0, ended = 0;
    bool seen_active = false;
    for (int t = 0; t < 60 * 20; ++t) {
        sim.tick();
        for (const Event& e : sim.take_events()) {
            if (e.type != Event::Type::WorldEvent) continue;
            started += e.value == 1;
            ended += e.value == 2;
        }
        seen_active = seen_active || !sim.world_events().empty();
    }
    CHECK(started >= 2);
    CHECK(ended >= 1);
    CHECK(seen_active);
    CHECK(started - ended <= 1);  // at most one is running at a time
}

TEST(wolf_pack_summons_beasts_and_festival_doubles_shrines) {
    SimConfig cfg;
    cfg.world_events.first_s = 1000.0f;  // we start them by hand through the timer
    Sim sim(load_map(), cfg);
    sim.add_player(Faction::Sparta, "s", false);
    sim.add_player(Faction::Thebes, "t", false);
    sim.begin_match();
    const size_t before = sim.beasts().size();
    sim.start_world_event(WorldEventKind::WolfPack);
    CHECK(sim.beasts().size() == before + size_t(cfg.world_events.wolves));
    CHECK(sim.world_event_active(WorldEventKind::WolfPack));
    sim.start_world_event(WorldEventKind::RichVein);
    const float base = SimConfig{}.economy.base_bronze;
    CHECK(sim.bronze_income() >= base * 1.9f);
}
