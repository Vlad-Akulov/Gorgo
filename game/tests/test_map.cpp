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
