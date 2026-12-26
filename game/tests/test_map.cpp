#include "gorgo/game/map.h"
#include "test.h"

using namespace gorgo::game;

static GameMap arena() {
    std::string err;
    auto m = GameMap::load_file(std::string(GORGO_TEST_DATA) + "/test_arena.json", &err);
    if (!m) gorgo::test::fail(__FILE__, __LINE__, "cannot load arena: " + err);
    return std::move(*m);
}

TEST(map_arena_meets_prototype_rules) {
    GameMap m = arena();
    for (const auto& p : m.prototype_problems()) gorgo::test::fail(__FILE__, __LINE__, p);
    CHECK_EQ(m.width(), 64);
    CHECK(m.walkable(m.start("sparta")));
    CHECK(m.walkable(m.start("thebes")));
}

TEST(map_paths_go_through_the_pass_not_the_wall) {
    GameMap m = arena();
    const Vec2 a = m.start("sparta"), b = m.start("thebes");
    auto path = m.find_path(a, b);
    CHECK(!path.empty());
    // every leg of the route must be walkable
    Vec2 cur = a;
    for (Vec2 w : path) {
        for (int i = 1; i <= 20; ++i) CHECK(m.walkable(cur + (w - cur) * (float(i) / 20.0f)));
        cur = w;
    }
    CHECK(m.path_length(a, b) >= distance(a, b) - 0.1f);
}

TEST(map_move_and_slide_never_enters_walls) {
    GameMap m = arena();
    Vec2 p = m.start("sparta");
    for (int i = 0; i < 2000; ++i) {
        p = m.move_and_slide(p, Vec2{0.3f, 0.07f * float((i / 50) % 2 ? 1 : -1)}, 0.5f);
        CHECK(m.walkable(p));
    }
    // an enormous step cannot tunnel through the mountain either
    Vec2 q = m.move_and_slide(m.start("sparta"), Vec2{500, 0}, 0.5f);
    CHECK(m.walkable(q));
}

// Units cast into the Labyrinth froze for good: adding and taking away its 4096 m offset left them a hair inside a wall,
// and every step was refused from there.
TEST(map_a_walker_a_hair_inside_a_wall_gets_out) {
    const auto parsed = GameMap::parse_text(
        R"({"format":1,"name":"hall","tile_size_m":1,"width":5,"height":5,)"
        R"("legend":{".":{"name":"floor","walkable":true},"#":{"name":"wall","walkable":false}},)"
        R"("terrain":["#####","#...#","#...#","#...#","#####"],"regions":["aaaaa","aaaaa","aaaaa","aaaaa","aaaaa"],)"
        R"("region_info":{"a":{"name":"hall","kind":"maze"}},"starts":{"sparta":[2,2],"thebes":[2,2]},"features":[]})");
    CHECK(parsed.has_value());
    if (!parsed) return;
    for (const Vec2 from : {Vec2{1.5498f, 3.0f}, Vec2{1.5f, 3.0f}, Vec2{3.3f, 3.3f}}) {  // radius 0.55, walls at 1 and 4
        const Vec2 to = parsed->move_and_slide(from, {0, -0.5f}, 0.55f);
        CHECK(to.y < from.y - 0.4f);
        CHECK(to.x >= 1.55f - 1e-4f && to.x <= 3.45f + 1e-4f);
    }
}

// The Labyrinth's tiles are 1 m and a Shieldwall is wider than half of one: a route along a wall stopped it at the first
// post that stuck out.
TEST(map_a_wide_walker_passes_a_post_beside_its_route) {
    const auto parsed = GameMap::parse_text(
        R"({"format":1,"name":"hall","tile_size_m":1,"width":6,"height":9,)"
        R"("legend":{".":{"name":"floor","walkable":true},"#":{"name":"wall","walkable":false}},)"
        R"("terrain":["######","#...##","#...##","#...##","#...##","#...##","#....#","#....#","######"],)"
        R"("regions":["aaaaaa","aaaaaa","aaaaaa","aaaaaa","aaaaaa","aaaaaa","aaaaaa","aaaaaa","aaaaaa"],)"
        R"("region_info":{"a":{"name":"hall","kind":"maze"}},"starts":{"sparta":[2,2],"thebes":[2,2]},"features":[]})");
    CHECK(parsed.has_value());
    if (!parsed) return;
    Vec2 p{3.5f, 7.5f};  // the lane beside the wall that juts in above
    const auto path = parsed->find_path(p, {3.5f, 1.5f}, 0.55f);
    CHECK(!path.empty());
    for (const Vec2 wp : path)
        for (int i = 0; i < 600 && distance(p, wp) > 0.06f; ++i) p = parsed->move_and_slide(p, normalized(wp - p) * 0.05f, 0.55f);
    CHECK(p.y < 1.8f);
}

TEST(map_rays_stop_at_mountains) {
    GameMap m = arena();
    Vec2 from = m.tile_center(20, 10);
    CHECK(m.ray_distance(from, Vec2{1, 0}, 200.0f) < 200.0f);
    CHECK(m.ray_distance(from, Vec2{1, 0}, 3.0f) >= 2.99f);
}

TEST(map_rejects_bad_files) {
    std::string err;
    CHECK(!GameMap::parse_text("{}", &err).has_value());
    CHECK(!GameMap::parse_text("not json", &err).has_value());
    CHECK(!GameMap::parse_text(R"({"format":2})", &err).has_value());
}

// Found in a bot match: a loaded Athenian trader pressed against a Workshop, its first waypoint on the far side of
// it, rocked back and forth on the spot for the rest of the game.
TEST(map_a_walker_against_a_building_gets_round_it) {
    std::string err;
    auto loaded = GameMap::load_file("maps/proto0.json", &err);
    if (!loaded) loaded = GameMap::load_file(std::string(GORGO_TEST_DATA) + "/../../../maps/proto0.json", &err);
    CHECK(loaded.has_value());
    if (!loaded) return;
    GameMap m = std::move(*loaded);
    std::vector<GameMap::Block> blocks;
    for (const auto& [kind, x, y] : {std::tuple{2, 120.0f, 46.0f}, std::tuple{2, 120.0f, 58.0f}, std::tuple{8, 128.0f, 52.0f}, std::tuple{3, 127.79f, 63.38f},
                                     std::tuple{9, 125.0f, 38.51f}, std::tuple{8, 111.34f, 43.55f}})
        GameMap::add_building_blocks(blocks, kind, true, {x, y});
    m.set_blocks(std::move(blocks));
    const Vec2 goal = m.push_out({128, 52}, 0.45f);
    Vec2 p{109.9f, 45.246f};
    std::vector<Vec2> path = m.find_path(p, goal);
    size_t at = 0;
    for (int i = 0; i < 60 * 20 && distance(p, {128, 52}) > 3.0f; ++i) {  // as Sim::follow_path walks it, to the Workshop at (128,52)
        if (at >= path.size()) path = m.find_path(p, goal), at = 0;
        if (at >= path.size()) break;
        const Vec2 to = path[at] - p;
        const float d = length(to), step = std::min(5.5f / 60.0f, d);
        if (d <= 0.05f) { ++at; continue; }
        const Vec2 next = m.move_and_slide(p, to * (step / d), 0.45f);
        if (distance(next, p) >= step * 0.25f && step >= d - 1e-4f) ++at;
        p = next;
    }
    CHECK(distance(p, {128, 52}) <= 3.0f);
}

// A Theban base as a bot laid it out: the gap between the Tannery and the Barracks is too narrow for a shieldwall,
// and a mine's tile centre is inside the mine.
TEST(map_buildings_leave_no_spot_to_stick_on) {
    std::string err;
    auto loaded = GameMap::load_file("maps/proto0.json", &err);
    if (!loaded) loaded = GameMap::load_file(std::string(GORGO_TEST_DATA) + "/../../../maps/proto0.json", &err);
    CHECK(loaded.has_value());
    if (!loaded) return;
    GameMap m = std::move(*loaded);
    std::vector<GameMap::Block> base;
    GameMap::add_building_blocks(base, 9, false, {394.4f, 74.2f});
    GameMap::add_building_blocks(base, 5, false, {400, 81.3f});
    GameMap::add_building_blocks(base, 0, false, {252, 420});
    m.set_blocks(std::move(base));
    struct Walk {
        Vec2 from, to;
        float radius;
    };
    for (const Walk& w : {Walk{{396.6f, 77.72f}, {428, 292}, 0.55f}, Walk{{250.86f, 417.4f}, {308, 444}, 0.4f}, Walk{{396.6f, 77.72f}, {116, 292}, 0.8f}}) {
        Vec2 p = m.push_out(w.from, w.radius);
        std::vector<Vec2> path;
        size_t at = 0;
        for (int i = 0; i < 60 * 8 && distance(p, w.from) < 20.0f; ++i) {
            if (at >= path.size()) path = m.find_path(p, w.to, w.radius), at = 0;
            if (at >= path.size()) break;
            const Vec2 to = path[at] - p;
            const float d = length(to), step = std::min(5.0f / 60.0f, d);
            if (d <= 0.05f) { ++at; continue; }
            const Vec2 next = m.move_and_slide(p, to * (step / d), w.radius);
            if (distance(next, p) >= step * 0.25f && step >= d - 1e-4f) ++at;
            p = next;
        }
        CHECK(distance(p, w.from) >= 20.0f);
    }
}

// Units ask for their route again twice a second. Sent back to its own tile's centre each time a building stood in the
// way of the next, one walked to and fro beside a Tannery for the rest of the match.
TEST(map_a_walker_that_asks_again_keeps_going) {
    std::string err;
    auto loaded = GameMap::load_file("maps/proto0.json", &err);
    if (!loaded) loaded = GameMap::load_file(std::string(GORGO_TEST_DATA) + "/../../../maps/proto0.json", &err);
    CHECK(loaded.has_value());
    if (!loaded) return;
    GameMap m = std::move(*loaded);
    std::vector<GameMap::Block> base;
    GameMap::add_building_blocks(base, 3, false, {404.45f, 75.55f});
    GameMap::add_building_blocks(base, 9, false, {394.42f, 74.23f});
    GameMap::add_building_blocks(base, 5, false, {400.02f, 81.28f});
    m.set_blocks(std::move(base));
    const Vec2 from{396.715f, 75.249f};
    Vec2 p = from;
    std::vector<Vec2> path;
    size_t at = 0;
    for (int i = 0; i < 60 * 10 && distance(p, from) < 20.0f; ++i) {
        if (i % 30 == 0 || at >= path.size()) path = m.find_path(p, {116, 292}, 0.55f), at = 0;
        if (at >= path.size()) break;
        const Vec2 to = path[at] - p;
        const float d = length(to), step = std::min(5.5f / 60.0f, d);
        if (d <= 0.05f) { ++at; continue; }
        const Vec2 next = m.move_and_slide(p, to * (step / d), 0.55f);
        if (distance(next, p) >= step * 0.25f && step >= d - 1e-4f) ++at;
        p = next;
    }
    CHECK(distance(p, from) >= 20.0f);
}

// Between two footprints that overlap, pushing out of one goes into the other and back: only in_block sees it.
TEST(map_a_spot_between_overlapping_buildings_is_known) {
    std::string err;
    auto m = GameMap::load_file(std::string(GORGO_TEST_DATA) + "/test_arena.json", &err);
    CHECK(m.has_value());
    if (!m) return;
    m->set_blocks({{{100, 100}, {3, 3}}, {{106, 100}, {2.6f, 2.2f}}});
    const Vec2 wedged = m->push_out({102, 100}, 0.55f);
    CHECK(m->in_block(wedged, 0.55f));
    CHECK(!m->in_block({100, 110}, 0.55f));
}

TEST(map_the_spartans_camp_blocks_round_his_start_and_leaves_it_open) {
    GameMap m = arena();
    const Vec2 home = m.start("sparta");
    const float turn = home.y < m.world_height() * 0.5f ? -1.0f : 1.0f;  // its back is to the near edge
    CHECK(!m.in_block(home, 0.6f));
    CHECK(m.in_block(home + Vec2{0.0f, 9.0f} * turn, 0.6f));   // his tent
    CHECK(m.in_block(home + Vec2{8.5f, 3.0f} * turn, 0.6f));   // another
    CHECK(!m.in_block(home + Vec2{0.0f, -9.0f} * turn, 0.6f));  // the way inland
}

TEST(map_shots_fly_over_what_is_drawn_low_and_walkers_still_go_round) {
    GameMap m = arena();
    const Vec2 bush{60, 60}, tree{80, 60};
    m.add_prop("shrub_myrtle_flowering", bush, 0.0f, 1.0f);  // ankle to knee
    m.add_prop("oak_small", tree, 0.0f, 0.8f);               // a trunk, however small the tree
    CHECK(m.in_solid(bush));
    CHECK(m.in_solid(bush, 0.5f));
    CHECK(!m.in_solid(bush, 1.5f));  // the height a spear leaves the hand
    CHECK(m.in_solid(tree, 2.4f));
    CHECK(!m.in_solid(tree, 2.6f));
    CHECK(distance(m.push_out(bush, 0.5f), bush) > 0.5f);
}
