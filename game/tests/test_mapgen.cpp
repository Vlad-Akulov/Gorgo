// Fresh maps (docs/features/fresh-maps.md): the same seed gives the same ground, and every map keeps what a match needs.
#include <fstream>
#include <memory>
#include <sstream>
#include <string>
#include <vector>

#include "gorgo/game/maze_host.h"
#include "gorgo/game/mapgen.h"
#include "gorgo/game/sim.h"
#include "test.h"

using namespace gorgo::game;

TEST(mapgen_a_fresh_map_follows_its_seed) {
    CHECK(generate_map_json(7) == generate_map_json(7));
    CHECK(generate_map_json(7) != generate_map_json(8));
}

TEST(mapgen_every_fresh_map_is_playable_and_evenly_matched) {
    for (uint32_t seed = 1; seed <= 60; ++seed) {
        const auto map = generate_map(seed);
        CHECK(map.has_value());
        for (const auto& p : map->prototype_problems()) gorgo::test::fail(__FILE__, __LINE__, "seed " + std::to_string(seed) + ": " + p);
        const Vec2 sparta = map->start("sparta");
        CHECK(map->has_start("athens"));
        for (const Feature& f : map->features()) CHECK(map->path_length(sparta, map->tile_center(f.tx, f.ty)) >= 0);
        const auto count = [&](const char* type) { return map->features_of(type).size(); };
        CHECK_EQ(count("bronze_mine"), size_t(8));
        CHECK_EQ(count("labyrinth_door"), size_t(2));
        CHECK_EQ(count("port"), size_t(1));
        CHECK_EQ(count("beacon"), size_t(4));
        CHECK_EQ(count("trade_post"), size_t(4));
        // The cities stand on opposite sides, the port between them.
        const float thebes = map->start("thebes").x, athens = map->start("athens").x;
        const float port = map->tile_center(map->features_of("port")[0]->tx, 0).x;
        CHECK((thebes < port) != (athens < port));
        // Both doors stand where the map cleared for them, in the open.
        const auto gates = default_maze_gates(*map, 2);
        for (size_t i = 0; i < 2; ++i) {
            const Feature& door = *map->features_of("labyrinth_door")[i];
            CHECK(gates[i] == map->tile_center(door.tx, door.ty));
            for (int y = door.ty - 1; y <= door.ty + 3; ++y)
                for (int x = door.tx - 1; x <= door.tx + 1; ++x) CHECK(map->walkable_tile(x, y));
        }
        CHECK(map->solid_count() > 50);
        // The port's bay opens on the northern sea: the ships have somewhere to sail.
        for (int x = 0; x < map->width(); ++x) CHECK(!map->walkable_tile(x, 0));
        // One pass over the ridge: with its ground shut, Sparta cannot walk to either city.
        GameMap shut = *map;
        const char rock = shut.terrain_code("mountain");
        for (int y = 0; y < shut.height(); ++y)
            for (int x = 0; x < shut.width(); ++x)
                if (shut.region_at_tile(x, y) == 'c') shut.set_terrain(x, y, rock);
        CHECK(shut.path_length(sparta, shut.start("thebes")) < 0);
        CHECK(shut.path_length(sparta, shut.start("athens")) < 0);
    }
}

TEST(mapgen_maps_differ_from_each_other_and_are_never_mirrored) {
    const auto a = generate_map(1), b = generate_map(2);
    int differ = 0, lopsided = 0;
    for (int y = 0; y < a->height(); ++y)
        for (int x = 0; x < a->width(); ++x) {
            differ += a->terrain_char(x, y) != b->terrain_char(x, y);
        lopsided += a->terrain_char(x, y) != a->terrain_char(a->width() - 1 - x, y);
        }
    CHECK(differ > 200);
    CHECK(lopsided > 200);
}

TEST(mapgen_a_match_runs_on_a_fresh_map) {
    auto map = generate_map(11);
    Sim sim(std::make_shared<const GameMap>(std::move(*map)), SimConfig{});
    CHECK_EQ(sim.beacons().size(), size_t(SimConfig{}.trade.beacons.count));
    CHECK(sim.add_player(Faction::Sparta, "s", true) != 255);
    CHECK(sim.add_player(Faction::Thebes, "t", true) != 255);
    CHECK(sim.add_player(Faction::Athens, "a", true) != 255);
    sim.begin_match();
    for (int i = 0; i < 600; ++i) sim.tick();
}

// The server stops walkers with these radii; the client draws the models at the sizes in PropPlacer.SOLID.
TEST(mapgen_the_generators_solid_radii_match_the_clients) {
    std::ifstream in(std::string(GORGO_MAPS_DIR) + "/../client/godot_map/props/prop_placer.gd");
    std::stringstream text;
    text << in.rdbuf();
    const std::string all = text.str();
    const size_t table = all.find("const SOLID");
    CHECK(table != std::string::npos);
    for (const char* model : {"cypress_flame", "olive_mature", "oak_small", "oak_holm", "pine_stone", "column_ruin", "cover_low", "athenian_house", "watch_tower",
                              "shrub_lentisk", "shrub_broom", "shrub_myrtle_flowering"}) {
        const size_t at = all.find('"' + std::string(model) + "\": ", table);
        CHECK(at != std::string::npos);
        CHECK(std::stof(all.substr(at + std::string(model).size() + 4)) == solid_model_radius(model));
    }
}

// Nothing stands on anything else: mines, trade spots, doors and both villages keep their distance.
TEST(mapgen_nothing_on_a_fresh_map_is_built_on_top_of_something_else) {
    for (uint32_t seed = 1; seed <= 40; ++seed) {
        auto made = generate_map(seed * 2654435761u);
        const auto map = std::make_shared<const GameMap>(std::move(*made));
        Sim sim(map, SimConfig{});
        sim.add_player(Faction::Thebes, "t", true);
        sim.add_player(Faction::Athens, "a", true);
        std::vector<Vec2> mines, buildings;
        for (const auto& [id, n] : sim.nodes()) mines.push_back(n.pos);
        for (const auto& [id, b] : sim.buildings()) buildings.push_back(b.pos);
        for (const auto* list : {&mines, &buildings})
            for (size_t i = 0; i < list->size(); ++i)
                for (size_t j = i + 1; j < list->size(); ++j) CHECK(distance((*list)[i], (*list)[j]) >= 7.0f);
    }
}

// Every fresh map has its two villages and towers, one each side of the pass, about as far from each city.
TEST(mapgen_every_fresh_map_has_two_fairly_placed_villages) {
    int lopsided = 0;
    for (uint32_t seed = 1; seed <= 60; ++seed) {
        const auto map = std::make_shared<const GameMap>(std::move(*generate_map(seed)));
        const Sim sim(map, SimConfig{});
        std::vector<Vec2> villages;
        for (const Site& s : sim.sites())
            if (s.kind == SiteKind::Village) {
                CHECK_EQ(s.doors.size(), size_t(5));
                for (const Vec2 d : s.doors) CHECK(map->path_length(map->start("sparta"), map->nearest_walkable(d + Vec2{3.5f, 0.0f})) >= 0);
                villages.push_back(s.pos);
            }
        CHECK_EQ(villages.size(), size_t(2));
        // Over the ground alone, which is what the generator balances: the bends round a bush or a trunk are chance.
        const GameMap ground = *GameMap::parse_text(generate_map_json(seed));
        const float t = ground.path_length(ground.start("thebes"), villages[0]), a = ground.path_length(ground.start("athens"), villages[0]);
        CHECK(std::abs(t - a) <= 0.25f * std::max(t, a));
        const float s = ground.path_length(ground.start("sparta"), villages[1]);
        lopsided += std::abs(s - (t + a) / 2) > 0.25f * std::max(s, (t + a) / 2);
    }
    CHECK(lopsided <= 3);
}

// Every build must make the same map from the same seed: a player on Windows and a server on Linux, say. CI runs this
// under gcc, clang (Linux and macOS) and MSVC, so all four are held to one number. If the generator is changed on
// purpose, run the test and put the new number here.
TEST(mapgen_one_seed_gives_the_same_map_under_every_compiler) {
    uint64_t hash = 1469598103934665603ull;  // FNV-1a over the documents of 100 seeds, small and large
    for (uint32_t i = 1; i <= 100; ++i)
        for (const char c : generate_map_json(i % 2 ? i : i * 2654435761u)) hash = (hash ^ uint8_t(c)) * 1099511628211ull;
    CHECK_EQ(hash, 11462939722446687412ull);
}
