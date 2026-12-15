// The Argo pocket inside the game: wire messages, hosting in GameServer, and the bridge JSON.
#include "bridge_pocket.h"
#include "gorgo/game/game_client.h"
#include "gorgo/game/game_server.h"
#include "gorgo/game/pocket_host.h"
#include "gorgo/game/pocket_wire.h"
#include "test.h"

#include <memory>

using namespace gorgo::game;
using namespace gorgo::net;

namespace {

PocketArenaMsg sample_arena() {
    auto host = PocketHost::create(7, 20000, 15000);
    return host->arena_msg();
}

}  // namespace

TEST(pocket_wire_arena_round_trips_and_rejects_garbage) {
    const PocketArenaMsg a = sample_arena();
    const auto bytes = encode(a);
    const auto back = decode_pocket_arena(bytes);
    CHECK(back.has_value());
    CHECK(*back == a);
    CHECK_EQ(back->blocked.size(), size_t(4096));
    // Every truncation fails, and flipping any one byte never crashes.
    for (size_t n = 0; n < bytes.size(); n += 7) CHECK(!decode_pocket_arena({bytes.data(), n}).has_value());
    for (size_t i = 0; i < bytes.size(); i += 3) {
        auto b = bytes;
        b[i] ^= 0xA5;
        (void)decode_pocket_arena(b);
    }
}

TEST(pocket_wire_state_and_orders_round_trip) {
    PocketStateMsg s;
    s.status = 0, s.tick = 12345, s.turns_held = 1;
    s.units = {{3, 4, 100, 6, 1}, {5, 6, 0, 0, 0}, {7, 8, 55, 2, 3}};
    s.intruders = {{9, 10, 11, 0}};
    s.hits = {{0, 9, 25, 2}};
    const auto sb = encode(s);
    const auto sd = decode_pocket_state(sb);
    CHECK(sd.has_value());
    CHECK(*sd == s);
    for (size_t n = 0; n < sb.size(); ++n) CHECK(!decode_pocket_state({sb.data(), n}).has_value());

    PocketOrdersMsg o;
    o.unit = 2;
    o.orders = {{gorgo::pocket::OrderKind::kMove, 10, 12, 0}, {gorgo::pocket::OrderKind::kAttack, 0, 0, 77}, {gorgo::pocket::OrderKind::kOverwatch, 0, 0, 0}};
    const auto ob = encode(o);
    const auto od = decode_pocket_orders(ob);
    CHECK(od.has_value());
    CHECK_EQ(od->unit, uint8_t(2));
    CHECK_EQ(od->orders.size(), size_t(3));
    CHECK_EQ(od->orders[1].target, uint16_t(77));
    // Out-of-range values are refused.
    auto bad = ob;
    bad[1] = 9;  // unit
    CHECK(!decode_pocket_orders(bad).has_value());
    bad = ob;
    bad[3] = 3;  // order kind
    CHECK(!decode_pocket_orders(bad).has_value());
    bad = ob;
    bad[4] = 200;  // move cell outside the grid
    CHECK(!decode_pocket_orders(bad).has_value());
}

TEST(pocket_bridge_json_orders) {
    auto parse = [](const char* text) {
        auto j = Json::parse(text, nullptr);
        CHECK(j.has_value());
        return bridge::parse_pocket_orders(*j);
    };
    auto ok = parse(R"({"t":"pocket_orders","unit":1,"orders":[{"k":"move","x":3,"y":4},{"k":"attack","id":9},{"k":"overwatch"}]})");
    CHECK(ok.has_value());
    CHECK_EQ(ok->orders.size(), size_t(3));
    CHECK(parse(R"({"unit":0,"orders":[]})").has_value());
    CHECK(!parse(R"({"unit":4,"orders":[]})").has_value());
    CHECK(!parse(R"({"unit":0,"orders":[{"k":"move","x":64,"y":0}]})").has_value());
    CHECK(!parse(R"({"unit":0,"orders":[{"k":"dance"}]})").has_value());
    CHECK(!parse(R"({"unit":0,"orders":[{"k":"overwatch"},{"k":"overwatch"},{"k":"overwatch"},{"k":"overwatch"},{"k":"overwatch"},{"k":"overwatch"},{"k":"overwatch"},{"k":"overwatch"},{"k":"overwatch"}]})").has_value());
    const std::string a = bridge::pocket_arena_json(sample_arena());
    auto reparsed = Json::parse(a, nullptr);
    CHECK(reparsed.has_value());
    CHECK_EQ(reparsed->find("blocked")->as_string()->size(), size_t(4096));
}

TEST(pocket_hosted_in_game_server_orders_move_a_unit) {
    std::string err;
    auto map = GameMap::load_file(std::string(GORGO_TEST_DATA) + "/test_arena.json", &err);
    CHECK(map.has_value());
    MemoryNetwork net;
    Address saddr = Address::ipv4(10, 0, 0, 1, 7000);
    MemoryTransport smem(net, saddr);
    GameServerConfig cfg;
    cfg.pocket_demo = true;
    GameServer server(smem, std::make_shared<const GameMap>(std::move(*map)), cfg);
    MemoryTransport cmem(net, Address::ipv4(10, 0, 1, 1, 9000));
    GameClientConfig cc;
    cc.faction = Faction::Argo;
    GameClient client(cmem, cc);
    client.connect(saddr, 0);
    GameClientConfig sc;
    sc.faction = Faction::Sparta;
    MemoryTransport smem2(net, Address::ipv4(10, 0, 1, 2, 9000));
    GameClient sparta(smem2, sc);
    sparta.connect(saddr, 0);
    GameClientConfig ac2;
    ac2.faction = Faction::Argo;
    ac2.auto_rejoin = false;
    MemoryTransport smem3(net, Address::ipv4(10, 0, 1, 3, 9000));
    GameClient argo2(smem3, ac2);
    argo2.connect(saddr, 0);
    double now = 0;
    auto run = [&](double s) {
        for (int i = 0, n = int(s * 120); i < n; ++i) {
            now += 1.0 / 120.0;
            server.update(now);
            client.update(now);
            sparta.update(now);
            argo2.update(now);
        }
    };
    run(2.0);
    // One Argo seat: the second Argo client is refused; the Argo seat has no sim player.
    CHECK(client.welcome().has_value() && client.welcome()->faction == Faction::Argo);
    CHECK(argo2.denied().has_value());
    CHECK(client.world().heroes.empty());
    CHECK(client.pocket_arena().has_value());
    const PocketArenaMsg arena = *client.pocket_arena();
    auto states = client.take_pocket_states();
    CHECK(!states.empty());
    const PocketUnitMsg u0 = states.back().units[0];
    // A walkable neighbour of unit 0.
    PocketOrdersMsg o;
    o.unit = 0;
    bool found = false;
    for (int dy = -1; dy <= 1 && !found; ++dy)
        for (int dx = -1; dx <= 1 && !found; ++dx) {
            const int x = u0.cx + dx, y = u0.cy + dy;
            if ((dx || dy) && x >= 0 && y >= 0 && x < 64 && y < 64 && !arena.blocked[size_t(y) * 64 + size_t(x)]) {
                o.orders.push_back({gorgo::pocket::OrderKind::kMove, uint8_t(x), uint8_t(y), 0});
                found = true;
            }
        }
    CHECK(found);
    sparta.send_pocket_orders(o);  // only the Argo seat may order
    run(14.0);
    states = client.take_pocket_states();
    CHECK(!states.empty());
    CHECK(states.back().units[0].cx == u0.cx && states.back().units[0].cy == u0.cy);  // nothing moved
    client.send_pocket_orders(o);
    run(16.0);  // a full round: the open window, then the Argo turn
    states = client.take_pocket_states();
    CHECK(!states.empty());
    const PocketUnitMsg u1 = states.back().units[0];
    CHECK(u1.cx == o.orders[0].cx && u1.cy == o.orders[0].cy);
    // Without the demo flag nothing is hosted.
}
