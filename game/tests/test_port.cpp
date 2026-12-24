#include <memory>
#include <string>
#include "gorgo/game/sim.h"
#include "test.h"
using namespace gorgo::game;
// The port's warehouse, shacks and cargo are solid: walkers sent to the dock from all round must still find their way.
TEST(port_every_walker_sent_to_the_dock_gets_there) {
    std::string err;
    auto m = GameMap::load_file(std::string(GORGO_MAPS_DIR) + "/proto0.json", &err);
    CHECK(m.has_value());
    auto map = std::make_shared<const GameMap>(std::move(*m));
    int lost = 0;
    for (int k = 0; k < 40; ++k) {
        SimConfig c;
        Sim sim(map, c);
        const uint8_t th = sim.add_player(Faction::Thebes, "t", false);
        sim.begin_match();
        const Vec2 port = sim.port().pos;
        const Vec2 from = {port.x - 34.0f + 68.0f * float(k % 10) / 9.0f, port.y + float(k / 10) * 10.0f};
        const uint32_t id = sim.spawn_unit(th, UnitKind::Runner, map->nearest_walkable(from));
        Command cmd;
        cmd.type = Command::Type::Move;
        cmd.units = {id};
        cmd.target = port;
        sim.command(th, cmd);
        for (int i = 0; i < 60 * 40; ++i) sim.tick();
        const auto it = sim.units().find(id);
        const float d = it == sim.units().end() ? -1.0f : distance(it->second.pos, port);
        lost += d < 0 || d > 3.0f;
    }
    CHECK(lost == 0);
}

TEST(port_the_whole_dock_is_the_port) {
    std::string err;
    auto m = GameMap::load_file(std::string(GORGO_MAPS_DIR) + "/proto0.json", &err);
    CHECK(m.has_value());
    const auto marks = m->features_of("port");
    CHECK(!marks.empty());
    const Vec2 port = m->tile_center(marks[0]->tx, marks[0]->ty);
    CHECK(m->on_dock(port + Vec2{9.0f, -19.5f}));    // its head, far out
    CHECK(!m->on_dock(port + Vec2{-12.0f, -19.5f}));  // open water on the other side
}
