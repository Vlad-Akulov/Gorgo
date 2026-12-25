// The Argo pocket inside the game: wire messages, hosting in GameServer, and the bridge JSON.
#include "bridge_pocket.h"
#include "gorgo/game/game_client.h"
#include "gorgo/game/game_server.h"
#include "gorgo/game/pocket_host.h"
#include "gorgo/game/pocket_wire.h"
#include "test.h"

#include <algorithm>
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
    CHECK(!parse(R"({"unit":5,"orders":[]})").has_value());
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

namespace {

// A server hosting a pocket, an Argo client and a Sparta client, all on the memory network.
struct PocketRig {
    MemoryNetwork net;
    Address saddr = Address::ipv4(10, 0, 0, 1, 7000);
    MemoryTransport smem{net, saddr}, amem{net, Address::ipv4(10, 0, 1, 1, 9000)}, pmem{net, Address::ipv4(10, 0, 1, 2, 9000)};
    std::unique_ptr<GameServer> server;
    MemoryTransport tmem{net, Address::ipv4(10, 0, 1, 3, 9000)};
    std::unique_ptr<GameClient> argo, sparta, thebes;
    double now = 0;

    PocketRig() {
        std::string err;
        auto map = GameMap::load_file(std::string(GORGO_TEST_DATA) + "/test_arena.json", &err);
        if (!map) gorgo::test::fail(__FILE__, __LINE__, "cannot load arena: " + err);
        GameServerConfig cfg;
        cfg.pocket_demo = true;
        server = std::make_unique<GameServer>(smem, std::make_shared<const GameMap>(std::move(*map)), cfg);
        GameClientConfig ac, pc;
        ac.faction = Faction::Argo;
        pc.faction = Faction::Sparta;
        argo = std::make_unique<GameClient>(amem, ac);
        sparta = std::make_unique<GameClient>(pmem, pc);
        argo->connect(saddr, 0);
        sparta->connect(saddr, 0);
    }
    // A Thebes player, who sows a runner and stands it at `pos`. Returns the unit's id.
    uint32_t add_thebes_runner(gorgo::game::Vec2 pos) {
        GameClientConfig tc;
        tc.faction = Faction::Thebes;
        thebes = std::make_unique<GameClient>(tmem, tc);
        thebes->connect(saddr, now);
        run(1.0);
        Command sow;
        sow.type = Command::Type::Sow;
        sow.building = server->sim_for_tests().buildings().begin()->first;
        sow.kind = UnitKind::Runner;
        thebes->send_command(sow);
        run(4.0);
        Sim& sim = server->sim_for_tests();
        uint32_t id = 0;  // the bot may have raised workers first; take the runner
        for (const auto& [uid, u] : sim.units())
            if (u.kind == UnitKind::Runner) id = uid;
        CHECK(id != 0);
        CHECK(sim.teleport_unit(id, pos));
        return id;
    }
    void run(double seconds, const HeroInput* input = nullptr) {
        for (int i = 0, n = int(seconds * 120); i < n; ++i) {
            now += 1.0 / 120.0;
            server->update(now);
            if (input) sparta->set_input(*input);
            if (argo) argo->update(now);
            sparta->update(now);
            if (thebes) thebes->update(now);
        }
    }
    // World position (metres) of a cell centre.
    gorgo::game::Vec2 cell_m(const PocketArenaMsg& a, int cx, int cy) const {
        return {float(a.centre_x_cm + (cx - 32) * 200 + 100) / 100.0f, float(a.centre_y_cm + (cy - 32) * 200 + 100) / 100.0f};
    }
};

}  // namespace

TEST(pocket_a_computer_captain_plays_the_empty_argo_seat_and_hands_it_over) {
    PocketRig rig;
    rig.run(2.0);
    const auto crew = [&] {  // where the four stand, as the Spartan hears it
        const auto states = rig.sparta->take_pocket_states();
        CHECK(!states.empty());
        std::vector<std::pair<int, int>> at;
        for (const auto& u : states.back().units) at.push_back({u.cx, u.cy});
        return at;
    };
    const auto landed = crew();
    rig.argo->disconnect();
    rig.run(0.5);
    rig.argo.reset();  // (left running it would sit straight back down)
    rig.run(26.0);  // two rounds with the seat empty
    const auto sailed = crew();
    CHECK(sailed != landed);
    // A person takes the seat: whatever was already planned runs out, then nothing moves unbidden.
    MemoryTransport mem(rig.net, Address::ipv4(10, 0, 1, 4, 9000));
    GameClientConfig ac;
    ac.faction = Faction::Argo;
    GameClient again(mem, ac);
    again.connect(rig.saddr, rig.now);
    const auto run_both = [&](double seconds) {
        for (int i = 0, n = int(seconds * 120); i < n; ++i) rig.run(1.0 / 120.0), again.update(rig.now);
    };
    run_both(14.0);
    CHECK(again.welcome().has_value() && again.welcome()->faction == Faction::Argo);
    const auto taken = crew();
    run_both(26.0);
    CHECK(crew() == taken);
}

TEST(pocket_argo_hits_hurt_the_hero_in_the_disc) {
    PocketRig rig;
    rig.run(2.0);
    CHECK(rig.argo->pocket_arena().has_value());
    const PocketArenaMsg arena = *rig.argo->pocket_arena();
    auto states = rig.argo->take_pocket_states();
    CHECK(!states.empty());
    const PocketUnitMsg u0 = states.back().units[0];
    Sim& sim = rig.server->sim_for_tests();
    const uint32_t hero = sim.heroes().begin()->first;
    const int hp0 = sim.heroes().begin()->second.hp;
    // The hero stands three cells inward of unit 0, in the cleared landing zone.
    CHECK(sim.teleport_hero(hero, rig.cell_m(arena, u0.cx < 32 ? u0.cx + 3 : u0.cx - 3, u0.cy)));
    bool saw_hit = false;  // the state messages tell the Argo player about the hits; drained every round so none is trimmed away
    for (int round = 0; round < 4 && sim.heroes().begin()->second.hp == hp0; ++round) {
        PocketOrdersMsg o;
        o.unit = 0;
        o.orders = {{gorgo::pocket::OrderKind::kAttack, 0, 0, uint16_t(hero)}, {gorgo::pocket::OrderKind::kAttack, 0, 0, uint16_t(hero)}};
        rig.argo->send_pocket_orders(o);
        for (int i = 0; i < 12; ++i) {
            rig.run(1.0);
            for (const auto& s : rig.argo->take_pocket_states()) saw_hit |= !s.hits.empty();
        }
    }
    CHECK(sim.heroes().begin()->second.hp < hp0);
    CHECK(saw_hit);
}

TEST(pocket_a_javelin_from_the_disc_hurts_an_argo_unit) {
    PocketRig rig;
    rig.run(2.0);
    const PocketArenaMsg arena = *rig.argo->pocket_arena();
    auto states = rig.argo->take_pocket_states();
    const PocketUnitMsg u0 = states.back().units[0];
    const int16_t start_hp = u0.hp;
    Sim& sim = rig.server->sim_for_tests();
    const uint32_t hero = sim.heroes().begin()->first;
    // Three cells inward of unit 0, facing it (yaw 0 faces +x, half a turn faces -x).
    const bool west_edge = u0.cx < 32;
    CHECK(sim.teleport_hero(hero, rig.cell_m(arena, west_edge ? u0.cx + 3 : u0.cx - 3, u0.cy)));
    HeroInput in;
    in.yaw = west_edge ? 32768 : 0;
    in.buttons = kBtnFire;
    rig.run(0.5, &in);
    states = rig.argo->take_pocket_states();
    CHECK(!states.empty());
    // The javelin hits the first unit on its line only (units start side by side), once.
    int hurt = 0;
    for (const auto& u : states.back().units) hurt += u.hp < start_hp ? 1 : 0;
    CHECK_EQ(hurt, 1);
}

TEST(pocket_predictor_knows_the_turn_slow) {
    std::string err;
    auto map = GameMap::load_file(std::string(GORGO_TEST_DATA) + "/test_arena.json", &err);
    CHECK(map.has_value());
    auto shared = std::make_shared<const GameMap>(std::move(*map));
    Sim sim(shared);
    sim.add_player(Faction::Sparta, "a", false);
    sim.begin_match();
    const uint32_t hero = sim.heroes().begin()->first;
    HeroPredictor pred(shared, sim.config().tick_hz);
    auto state_of = [&](int slow) {
        const Hero& h = sim.heroes().begin()->second;
        HeroState s;
        s.x_cm = to_cm(h.pos.x), s.y_cm = to_cm(h.pos.y), s.z_cm = to_cm(h.z);
        s.input_seq = uint16_t(h.applied_seq & 0xFFFF);
        s.slow_pct = uint8_t(slow);
        return s;
    };
    pred.reconcile(state_of(50));
    sim.set_hero_speed_pct(hero, 50);
    const Vec2 from = sim.heroes().begin()->second.pos;
    for (int i = 0; i < 180; ++i) {
        HeroInput in;
        in.move_y = 127;
        sim.set_hero_input(0, pred.step(in));
        sim.tick();
        if (i % 6 == 5) pred.reconcile(state_of(50));
    }
    CHECK(distance(from, sim.heroes().begin()->second.pos) > 2.0f);
    CHECK(pred.max_correction() < 0.03f);
}

TEST(pocket_a_bash_rams_an_argo_unit) {
    PocketRig rig;
    rig.run(2.0);
    const PocketArenaMsg arena = *rig.argo->pocket_arena();
    auto states = rig.argo->take_pocket_states();
    const PocketUnitMsg u0 = states.back().units[0];
    const int16_t start_hp = u0.hp;
    Sim& sim = rig.server->sim_for_tests();
    const bool west_edge = u0.cx < 32;
    // One cell (2 m) inward of unit 0, facing it, bashing.
    CHECK(sim.teleport_hero(sim.heroes().begin()->first, rig.cell_m(arena, west_edge ? u0.cx + 1 : u0.cx - 1, u0.cy)));
    HeroInput in;
    in.yaw = west_edge ? 32768 : 0;
    in.buttons = kBtnBash;
    rig.run(0.3, &in);
    states = rig.argo->take_pocket_states();
    CHECK(!states.empty());
    CHECK_EQ(int(states.back().units[0].hp), int(start_hp) - 40);   // the bash damage, no cover on the landing zone
}

TEST(pocket_thebes_units_strike_argo_units_in_contact) {
    PocketRig rig;
    rig.run(2.0);
    const PocketArenaMsg arena = *rig.argo->pocket_arena();
    auto states = rig.argo->take_pocket_states();
    const PocketUnitMsg u0 = states.back().units[0];
    const int16_t start_hp = u0.hp;
    const bool west_edge = u0.cx < 32;
    rig.add_thebes_runner(rig.cell_m(arena, west_edge ? u0.cx + 1 : u0.cx - 1, u0.cy));
    rig.argo->take_pocket_states();
    rig.run(1.5);
    states = rig.argo->take_pocket_states();
    CHECK(!states.empty());
    // The nearest Argo unit takes the blow (units start side by side), not necessarily unit 0.
    bool any_hurt = false;
    for (const auto& s : states) for (const auto& u : s.units) any_hurt |= u.hp < start_hp;
    CHECK(any_hurt);
}

TEST(pocket_argo_can_shoot_a_thebes_unit) {
    PocketRig rig;
    rig.run(2.0);
    const PocketArenaMsg arena = *rig.argo->pocket_arena();
    auto states = rig.argo->take_pocket_states();
    const PocketUnitMsg u0 = states.back().units[0];
    const bool west_edge = u0.cx < 32;
    const uint32_t id = rig.add_thebes_runner(rig.cell_m(arena, west_edge ? u0.cx + 4 : u0.cx - 4, u0.cy));
    Sim& sim = rig.server->sim_for_tests();
    const int hp0 = sim.units().at(id).hp;
    for (int round = 0; round < 4; ++round) {
        auto it = sim.units().find(id);
        if (it == sim.units().end() || it->second.hp < hp0) break;
        PocketOrdersMsg o;
        o.unit = 0;
        o.orders = {{gorgo::pocket::OrderKind::kAttack, 0, 0, uint16_t(id)}, {gorgo::pocket::OrderKind::kAttack, 0, 0, uint16_t(id)}};
        rig.argo->send_pocket_orders(o);
        for (int step = 0; step < 12; ++step) {  // the runner would chase the hero out of the disc: keep putting it back
            sim.teleport_unit(id, rig.cell_m(arena, west_edge ? u0.cx + 4 : u0.cx - 4, u0.cy));
            rig.run(1.0);
        }
    }
    auto it = sim.units().find(id);
    CHECK(it == sim.units().end() || it->second.hp < hp0);
}

// Playing the Argo with nobody else at the table: the mission still has to run, and stay running.
TEST(pocket_an_argo_alone_gets_a_running_mission) {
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
    double now = 0;
    for (int i = 0; i < 20 * 60; ++i) {  // longer than the 15 s after which an unwatched match is reset
        now += 1.0 / 60.0;
        server.update(now);
        client.update(now);
    }
    CHECK_EQ(server.matches_started(), uint64_t(1));
    CHECK(server.sim().phase() == kPhaseRunning);
    CHECK(!client.take_pocket_states().empty());
}

TEST(pocket_a_settled_star_is_followed_by_another_for_whoever_was_chosen) {
    std::string err;
    auto map = GameMap::load_file(std::string(GORGO_TEST_DATA) + "/test_arena.json", &err);
    CHECK(map.has_value());
    MemoryNetwork net;
    const Address saddr = Address::ipv4(10, 0, 0, 1, 7000);
    MemoryTransport smem(net, saddr);
    GameServerConfig cfg;
    cfg.pocket_demo = true;
    cfg.pocket_guards = 2;
    cfg.pocket_rest_s = 3.0f;
    GameServer server(smem, std::make_shared<const GameMap>(std::move(*map)), cfg);
    MemoryTransport cmem(net, Address::ipv4(10, 0, 1, 1, 9000));
    GameClientConfig cc;
    cc.faction = Faction::Argo;
    GameClient argo(cmem, cc);
    argo.connect(saddr, 0);
    double now = 0;
    auto run = [&](double s) {
        for (int i = 0, n = int(s * 60); i < n; ++i) now += 1.0 / 60.0, server.update(now), argo.update(now);
    };
    run(2.0);
    const PocketArenaMsg first = *argo.pocket_arena();
    CHECK_EQ(first.patron, uint8_t(Faction::Athens));
    auto states = argo.take_pocket_states();
    CHECK_EQ(std::count_if(states.back().intruders.begin(), states.back().intruders.end(), [](const auto& i) { return i.id >= 0xF000; }), 2);  // guardians

    PocketOrdersMsg patron;  // unit kMaxUnits names the seat to sail for, from the next star on
    patron.unit = gorgo::pocket::kMaxUnits;
    patron.orders = {{gorgo::pocket::OrderKind::kAttack, 0, 0, uint16_t(Faction::Thebes)}};
    argo.send_pocket_orders(patron);
    run(1.0);
    CHECK_EQ(argo.pocket_arena()->patron, uint8_t(Faction::Athens));  // this one is already promised

    run(190.0);  // nobody moves: the star closes after three minutes and another rises
    const PocketArenaMsg next = *argo.pocket_arena();
    CHECK_EQ(next.patron, uint8_t(Faction::Thebes));
    CHECK(next.blocked != first.blocked);
    states = argo.take_pocket_states();
    CHECK(states.back().status == 0);
    for (const auto& u : states.back().units) CHECK(u.hp == 400);
}

TEST(pocket_the_argos_turn_does_not_slow_the_spartan_it_sails_for) {
    std::string err;
    auto map = GameMap::load_file(std::string(GORGO_TEST_DATA) + "/test_arena.json", &err);
    CHECK(map.has_value());
    MemoryNetwork net;
    const Address saddr = Address::ipv4(10, 0, 0, 1, 7000);
    MemoryTransport smem(net, saddr);
    GameServerConfig cfg;
    cfg.pocket_demo = true;
    cfg.pocket_rest_s = 1.0f;
    GameServer server(smem, std::make_shared<const GameMap>(std::move(*map)), cfg);
    MemoryTransport cmem(net, Address::ipv4(10, 0, 1, 1, 9000));
    GameClientConfig cc;
    cc.faction = Faction::Argo;
    GameClient argo(cmem, cc);
    argo.connect(saddr, 0);
    double now = 0;
    int slowest = 100;
    auto run = [&](double s, bool in_disc) {
        for (int i = 0, n = int(s * 60); i < n; ++i) {
            now += 1.0 / 60.0;
            Sim& sim = server.sim_for_tests();
            if (in_disc && argo.pocket_arena()) {
                const auto& a = *argo.pocket_arena();
                const uint32_t hero = sim.heroes().begin()->first;
                sim.teleport_hero(hero, {float(a.centre_x_cm) / 100.0f + 4.0f, float(a.centre_y_cm) / 100.0f});
                slowest = std::min(slowest, sim.heroes().at(hero).speed_pct);  // the turn's slow alone, not the Gods' curses
            }
            server.update(now), argo.update(now);
        }
    };
    run(2.0, false);
    run(30.0, true);
    CHECK(slowest < 100);  // Athens' voyage: the Spartan is a stranger there
    PocketOrdersMsg patron;
    patron.unit = gorgo::pocket::kMaxUnits;
    patron.orders = {{gorgo::pocket::OrderKind::kAttack, 0, 0, uint16_t(Faction::Sparta)}};
    argo.send_pocket_orders(patron);
    run(190.0, false);
    CHECK_EQ(argo.pocket_arena()->patron, uint8_t(Faction::Sparta));
    slowest = 100;
    run(30.0, true);
    CHECK_EQ(slowest, 100);
}

TEST(pocket_a_captain_who_rejoins_sails_next_for_whom_their_view_says) {
    std::string err;
    auto map = GameMap::load_file(std::string(GORGO_TEST_DATA) + "/test_arena.json", &err);
    CHECK(map.has_value());
    MemoryNetwork net;
    const Address saddr = Address::ipv4(10, 0, 0, 1, 7000);
    MemoryTransport smem(net, saddr);
    GameServerConfig cfg;
    cfg.pocket_demo = true;
    cfg.pocket_rest_s = 1.0f;
    GameServer server(smem, std::make_shared<const GameMap>(std::move(*map)), cfg);
    MemoryTransport first_mem(net, Address::ipv4(10, 0, 1, 1, 9000)), again_mem(net, Address::ipv4(10, 0, 1, 2, 9000));
    MemoryTransport watch_mem(net, Address::ipv4(10, 0, 1, 3, 9000));
    GameClientConfig cc;
    cc.faction = Faction::Argo;
    GameClient first(first_mem, cc), again(again_mem, cc);
    cc.faction = Faction::Spectator;
    GameClient watcher(watch_mem, cc);  // keeps the match going while the Argo is away
    double now = 0;
    GameClient* argo = &first;
    auto run = [&](double s) {
        for (int i = 0, n = int(s * 60); i < n; ++i) now += 1.0 / 60.0, server.update(now), argo->update(now), watcher.update(now);
    };
    watcher.connect(saddr, 0);
    first.connect(saddr, 0);
    run(2.0);
    PocketOrdersMsg patron;
    patron.unit = gorgo::pocket::kMaxUnits;
    patron.orders = {{gorgo::pocket::OrderKind::kAttack, 0, 0, uint16_t(Faction::Thebes)}};
    first.send_pocket_orders(patron);
    run(1.0);
    first.disconnect();
    run(1.0);
    argo = &again;
    again.connect(saddr, now);
    run(190.0);
    CHECK_EQ(again.pocket_arena()->patron, uint8_t(Faction::Athens));
}

TEST(pocket_the_star_does_not_hide_what_is_raised_after_it_and_each_new_one_shows) {
    std::string err;
    auto map = GameMap::load_file(std::string(GORGO_TEST_DATA) + "/test_arena.json", &err);
    CHECK(map.has_value());
    MemoryNetwork net;
    const Address saddr = Address::ipv4(10, 0, 0, 1, 7000);
    MemoryTransport smem(net, saddr);
    GameServerConfig cfg;
    cfg.pocket_demo = true;
    cfg.pocket_rest_s = 1.0f;
    GameServer server(smem, std::make_shared<const GameMap>(std::move(*map)), cfg);
    MemoryTransport wmem(net, Address::ipv4(10, 0, 1, 1, 9000));
    GameClientConfig cc;
    cc.faction = Faction::Spectator;
    GameClient watcher(wmem, cc);
    watcher.connect(saddr, 0);
    double now = 0;
    auto run = [&](double s) {
        for (int i = 0, n = int(s * 60); i < n; ++i) now += 1.0 / 60.0, server.update(now), watcher.update(now);
    };
    auto stars = [&] {
        const auto objectives = watcher.world().objectives;
        return std::count_if(objectives.begin(), objectives.end(), [](const auto& o) { return o.s.owner == kObjStar; });
    };
    run(2.0);
    CHECK_EQ(stars(), 1);
    Sim& sim = server.sim_for_tests();
    const uint32_t late = sim.spawn_unit_for_tests(1, UnitKind::Worker, sim.units().begin()->second.pos);
    run(1.0);
    const auto units = watcher.world().units;
    CHECK(std::any_of(units.begin(), units.end(), [&](const auto& u) { return u.id == late; }));
    run(182.0);  // nobody holds it: it closes, and the next one rises a second later
    CHECK_EQ(stars(), 1);
}
