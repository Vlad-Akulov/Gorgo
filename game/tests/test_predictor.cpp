// Client-side prediction: it must agree with the server's movement exactly, and
// stay close, without visible jumps, over a bad network.
#include <algorithm>
#include "gorgo/game/game_client.h"
#include "gorgo/game/game_server.h"
#include "gorgo/game/predictor.h"
#include "test.h"

#include <cmath>
#include <memory>
#include <random>

using namespace gorgo::game;
using namespace gorgo::net;

namespace {

std::shared_ptr<const GameMap> arena() {
    std::string err;
    auto m = GameMap::load_file(std::string(GORGO_TEST_DATA) + "/test_arena.json", &err);
    if (!m) gorgo::test::fail(__FILE__, __LINE__, "cannot load arena: " + err);
    return std::make_shared<const GameMap>(std::move(*m));
}

// A repeatable stand-in for a player: walks, strafes, turns, jumps and rams.
HeroInput script(double t) {
    HeroInput in;
    const int phase = int(t / 0.4) % 8;
    static const int8_t my[8] = {127, 127, 100, 127, -100, 127, 127, 0};
    static const int8_t mx[8] = {0, 90, 0, -90, 0, 127, 0, 127};
    in.move_y = my[phase];
    in.move_x = mx[phase];
    in.yaw = uint16_t(int(t * 9000.0) & 0xFFFF);
    in.buttons = (phase == 2 || phase == 3 ? kBtnJump : 0) | (phase == 5 ? kBtnBash : 0);
    return in;
}

}  // namespace

TEST(hero_state_round_trips_with_prediction_fields) {
    HeroState s;
    s.x_cm = -123456, s.y_cm = 99, s.z_cm = 150, s.yaw = 65535, s.pitch = -300, s.hp = 77;
    s.input_seq = 54321, s.vz_cms = -450, s.dash_ms = 180, s.bash_cd_cs = 173;
    uint8_t buf[kHeroStateSize];
    s.pack(buf);
    auto u = HeroState::unpack(buf);
    CHECK(u.has_value());
    CHECK_EQ(int(u->input_seq), 54321);
    CHECK_EQ(int(u->vz_cms), -450);
    CHECK_EQ(int(u->dash_ms), 180);
    CHECK_EQ(int(u->bash_cd_cs), 173);
    CHECK_EQ(int(u->x_cm), -123456);
    CHECK(!HeroState::unpack({buf, kHeroStateSize - 1}).has_value());
}

TEST(a_hero_turned_to_stone_is_not_predicted_to_jump_or_bash) {
    const auto map = arena();
    HeroPredictor p(map, 60.0);
    HeroState s;
    const Vec2 at = map->start("sparta");
    s.x_cm = to_cm(at.x), s.y_cm = to_cm(at.y), s.z_cm = to_cm(map->ground_height(at));
    s.slow_pct = 100, s.flags = kFlagWindup;  // as the server sends a stone hero
    p.reconcile(s);
    HeroInput in;
    in.move_y = 127, in.buttons = kBtnJump | kBtnBash;
    for (int i = 0; i < 20; ++i) p.step(in);
    CHECK(distance(p.view().pos, at) < 0.05f);
    CHECK(std::fabs(p.view().z - map->ground_height(at)) < 0.05f);
    CHECK(!p.view().dashing);
}

TEST(hero_step_matches_the_server_exactly) {
    // The server applies queued inputs one per tick with hero_step; a body driven with the
    // same inputs by hand must end up in exactly the same place, walls, jumps and dashes included.
    auto map = arena();
    Sim sim(map);
    sim.add_player(Faction::Sparta, "a", false);
    sim.add_player(Faction::Thebes, "b", true);
    sim.begin_match();
    const Hero& h = sim.heroes().begin()->second;
    HeroBody body;
    body.pos = h.pos;
    const float dt = float(1.0 / 60.0);
    float worst = 0;
    int dashes = 0, jumps = 0;
    for (int i = 0; i < 60 * 40; ++i) {
        HeroInput in = script(double(i) / 60.0);
        in.seq = uint32_t(i + 1);
        sim.set_hero_input(0, in);
        sim.tick();
        hero_step(sim.map(), body, in, dt);
        worst = std::max({worst, distance(body.pos, h.pos), std::fabs(body.z - h.z)});
        dashes += h.dash_left > 0;
        jumps += h.z > 0;
        CHECK_EQ(h.applied_seq, in.seq);
    }
    std::printf("      hero_step vs server over 40 s: worst difference %.6f m (%d dash ticks, %d airborne ticks)\n", worst, dashes, jumps);
    CHECK(worst == 0.0f);
    CHECK(dashes > 0 && jumps > 0);
}

TEST(server_applies_inputs_by_sequence_not_by_arrival) {
    // The same inputs delivered in different bursts must give the same hero.
    auto map = arena();
    auto run = [&](int burst) {
        Sim sim(map);
        sim.add_player(Faction::Sparta, "a", false);
        sim.add_player(Faction::Thebes, "b", true);
        sim.begin_match();
        int next = 0;
        for (int i = 0; i < 60 * 20 + 600; ++i) {
            if (i % burst == 0)
                for (int k = 0; k < burst && next < 60 * 20; ++k, ++next) {
                    HeroInput in = script(double(next) / 60.0);
                    in.seq = uint32_t(next + 1);
                    sim.set_hero_input(0, in);
                }
            sim.tick();
        }
        return sim.heroes().begin()->second.pos;
    };
    // burst 1 is exactly one input per tick. Bursts of 3 queue up a little and are
    // drained, so everything is applied in the same order: the final position agrees.
    const Vec2 a = run(1), b = run(3);
    CHECK(distance(a, b) < 0.001f);
}

TEST(predictor_stays_with_the_server_over_a_bad_link) {
    LinkConditioner::Settings bad;
    bad.latency = 0.04, bad.jitter = 0.012, bad.loss = 0.03, bad.duplicate = 0.01;  // about 80 ms round trip
    MemoryNetwork net;
    const Address server_addr = Address::ipv4(10, 0, 0, 1, 7000);
    MemoryTransport server_mem(net, server_addr);
    LinkConditioner server_link(server_mem, bad, 11);
    GameServerConfig cfg;
    cfg.gods_bot = false;  // a power such as Lame foot would change the hero's speed mid-test
    GameServer server(server_link, arena(), cfg);
    MemoryTransport client_mem(net, Address::ipv4(10, 0, 1, 1, 9000));
    LinkConditioner client_link(client_mem, bad, 12);
    GameClientConfig cc;
    cc.faction = Faction::Sparta;
    GameClient client(client_link, cc);
    client.set_map(arena());
    client.connect(server_addr, 0.0);

    double now = 0;
    const double step = 1.0 / 120.0;
    auto tick_all = [&] {
        now += step;
        server_link.update(now);
        server.update(now);
        client_link.update(now);
        client.update(now);
    };
    for (int i = 0; i < 240; ++i) tick_all();  // connect and settle
    CHECK(client.welcome().has_value());
    CHECK(client.predicted_hero().has_value());

    const double t0 = now;
    float worst_frame_jump = 0, worst_gap_to_server_when_still = 0;
    Vec2 prev = client.predicted_hero()->pos;
    double total_dist = 0;
    int frames = 0;
    const double kDuration = 18.0;
    while (now - t0 < kDuration) {
        client.set_input(script(now - t0));
        tick_all();
        if (++frames % 2 == 0) {  // sample at 60 Hz like a renderer
            const Vec2 p = client.predicted_hero()->pos;
            const float jump = distance(p, prev);
            total_dist += jump;
            worst_frame_jump = std::max(worst_frame_jump, jump);
            prev = p;
        }
    }
    // Stand still and let everything arrive: the prediction must settle on the server's hero.
    HeroInput still;
    still.yaw = 0;
    for (int i = 0; i < 120 * 3; ++i) {
        client.set_input(still);
        tick_all();
    }
    const Hero& h = server.sim().heroes().begin()->second;
    const Vec2 pred = client.predicted_hero()->pos;
    worst_gap_to_server_when_still = distance(pred, h.pos);
    const float maxcorr = client.predictor()->max_correction();
    std::printf("      80 ms link, 3%% loss: moved %.0f m, worst correction %.1f cm, worst per-frame jump %.1f cm (a dash is 36.7 cm/frame), final gap %.1f cm\n", total_dist,
                maxcorr * 100.0f, worst_frame_jump * 100.0f, worst_gap_to_server_when_still * 100.0f);
    CHECK(h.alive);
    CHECK(total_dist > 100.0);
    CHECK(worst_gap_to_server_when_still < 0.05f);
    CHECK(worst_frame_jump < 0.40f);  // never more than a dash's worth in one frame: no rubber-band teleports
    CHECK(maxcorr < 1.0f);
}

// Both of these left the client without prediction for good: a state naming an input it had thrown away made it throw
// away the rest, so the next one was unknown too.
TEST(predictor_finds_its_place_taking_over_from_a_bot_and_after_a_death) {
    LinkConditioner::Settings far;
    far.latency = 0.07;  // a round trip of several ticks
    MemoryNetwork net;
    const Address server_addr = Address::ipv4(10, 0, 0, 1, 7000);
    MemoryTransport server_mem(net, server_addr), watcher_mem(net, Address::ipv4(10, 0, 1, 2, 9000)), client_mem(net, Address::ipv4(10, 0, 1, 1, 9000));
    LinkConditioner server_link(server_mem, far, 11), client_link(client_mem, far, 12);
    GameServerConfig cfg;
    cfg.gods_bot = false;
    GameServer server(server_link, arena(), cfg);
    GameClientConfig watch;
    watch.faction = Faction::Spectator;
    GameClient watcher(watcher_mem, watch);
    GameClientConfig cc;
    cc.faction = Faction::Sparta;
    GameClient client(client_link, cc);
    client.set_map(arena());

    double now = 0;
    bool joined = false;
    const auto tick_all = [&] {
        now += 1.0 / 60.0;
        server_link.update(now), server.update(now), watcher.update(now);
        if (joined) client_link.update(now), client.update(now);
    };
    watcher.connect(server_addr, now);
    for (int i = 0; i < 300; ++i) tick_all();  // the bot plays the Spartan, numbering its own inputs
    client.connect(server_addr, now);
    joined = true;
    HeroInput in;
    in.move_y = 127;
    // Walks back and forth, and reports how far the server's states moved the prediction, on average, once settled.
    const auto walk = [&] {
        float moved = 0;
        for (int i = 0; i < 300; ++i) {
            in.yaw = uint16_t((i / 60) % 2 ? 32768 : 0);
            client.set_input(in);
            tick_all();
            if (i >= 120) moved += client.predicted_hero()->correction_m;
        }
        return moved / 180.0f;
    };
    CHECK(walk() < 0.02f);
    Sim& sim = server.sim_for_tests();
    sim.damage_hero_for_tests(sim.heroes().begin()->first, 100000);
    for (int i = 0; i < 60; ++i) tick_all();
    CHECK(!sim.heroes().begin()->second.alive);
    for (int i = 0; i < 900 && !sim.heroes().begin()->second.alive; ++i) client.set_input(in), tick_all();
    CHECK(sim.heroes().begin()->second.alive);
    CHECK(walk() < 0.02f);
}

TEST(predictor_snaps_when_the_server_disagrees_a_lot) {
    auto map = arena();
    HeroPredictor p(map, 60.0);
    HeroState s;
    s.x_cm = to_cm(map->start("sparta").x), s.y_cm = to_cm(map->start("sparta").y);
    p.reconcile(s);  // first state is adopted
    CHECK(p.ready());
    HeroInput in;
    in.move_y = 127;
    for (int i = 0; i < 30; ++i) p.step(in);
    const Vec2 before = p.view().pos;
    // the server says input 30 put us 15 m away (blocked, teleported, whatever)
    s.input_seq = 30;
    s.x_cm += 1500;
    p.reconcile(s);
    CHECK(distance(p.view().pos, before) > 5.0f);  // snapped, not slid
    CHECK(p.max_correction() > 5.0f);

    // a small disagreement slides instead: shown position stays put, then converges
    HeroPredictor q(map, 60.0);
    HeroState t;
    t.x_cm = to_cm(map->start("sparta").x), t.y_cm = to_cm(map->start("sparta").y);
    q.reconcile(t);
    for (int i = 0; i < 10; ++i) q.step(in);
    const Vec2 shown = q.view().pos;
    HeroBody expected{map->start("sparta")};
    for (int i = 0; i < 10; ++i) hero_step(*map, expected, in, float(1.0 / 60.0));
    t.input_seq = 10;
    t.x_cm = to_cm(expected.pos.x) + 20;  // 20 cm off
    t.y_cm = to_cm(expected.pos.y);
    q.reconcile(t);
    CHECK(distance(q.view().pos, shown) < 0.01f);  // no visible jump
    for (int i = 0; i < 30; ++i) q.advance_view(1.0 / 60.0);
    CHECK(distance(q.view().pos, Vec2{from_cm(t.x_cm), from_cm(t.y_cm)}) < 0.02f);
}

// Snapshots carry centimetres. Sliding along a wall or the map's edge can round the hero a hair inside it, and a replay
// from there was refused every step: the camera dragged back while the server walked on.
TEST(predictor_does_not_stick_on_a_position_rounded_into_the_edge) {
    auto map = arena();
    float x = 0, edge = 0;  // two open tiles with a wall (or the map's edge) to their south
    const float tile = map->tile_size();
    for (int ty = 0; ty < map->height() && x == 0; ++ty)
        for (int tx = 1; tx + 1 < map->width() && x == 0; ++tx)
            if (map->walkable_tile(tx, ty) && map->walkable_tile(tx + 1, ty) && !map->walkable_tile(tx, ty + 1) && !map->walkable_tile(tx + 1, ty + 1))
                x = (float(tx) + 0.5f) * tile, edge = float(ty + 1) * tile - 0.5f;  // as far south as a 0.5 m hero can stand
    CHECK(x > 0);
    const Vec2 rounded{x, edge};  // exactly on the limit, where nothing fits
    const Vec2 back = unstick_hero(*map, nullptr, rounded);
    CHECK(distance(back, rounded) < 0.01f);
    HeroBody b;
    b.pos = back, b.z = map->ground_height(back);
    HeroInput in;
    in.move_y = 127;  // yaw 0: due east, along the edge
    hero_step(*map, b, in, 1.0f / 60.0f);
    CHECK(b.pos.x > x + 0.1f);
}

// On a perfect link the replay has nothing to correct. The bash starts on the press of the button, so the replay needs
// to know whether the server had already seen it held; it once read that bit from the ability cooldowns, and pulled
// the hero back up to 0.7 m after using an ability and then bashing.
TEST(predictor_replays_a_held_bash_after_the_war_cry_without_corrections) {
    auto map = arena();
    MemoryNetwork net;
    const Address server_addr = Address::ipv4(10, 0, 0, 1, 7000);
    MemoryTransport smem(net, server_addr);
    GameServerConfig cfg;
    cfg.gods_bot = false;
    GameServer server(smem, map, cfg);
    MemoryTransport cmem(net, Address::ipv4(10, 0, 1, 1, 9000));
    GameClientConfig cc;
    cc.faction = Faction::Sparta;
    GameClient client(cmem, cc);
    client.set_map(map);
    client.connect(server_addr, 0);
    double now = 0;
    float worst = 0;
    for (int i = 0; i < 60 * 20; ++i) {
        now += 1.0 / 60.0;
        HeroInput in;
        in.move_y = 127;
        in.yaw = uint16_t((i / 90) * 16384);  // a square, so no wall holds the hero for long
        const int beat = i % 200;
        in.buttons = beat == 30 ? kBtnCry : (beat >= 40 && beat < 120 ? kBtnBash : 0);
        client.set_input(in);
        client.update(now);
        server.update(now);
        if (auto p = client.predicted_hero(); p && i > 120) worst = std::max(worst, p->correction_m);
    }
    std::printf("      worst correction %.3f m\n", worst);
    CHECK(worst < 0.05f);
}

// The state carries the bash cooldown in centiseconds. A jump on the last tick of the grace window must still be read
// the same way from a rounded cooldown, or the prediction and the server disagree about the dash.
TEST(predictor_agrees_on_a_late_jump_from_any_rounded_state) {
    auto map = arena();
    const float dt = 1.0f / 60.0f;
    for (int late = 1; late < 16; ++late) {
        std::vector<HeroBody> truth{HeroBody{}};
        truth[0].pos = map->start("sparta");
        truth[0].z = map->ground_height(truth[0].pos);
        std::vector<HeroInput> inputs;
        for (int t = 0; t < 40; ++t) {
            HeroInput in;
            in.buttons = uint16_t((t == 0 ? kBtnBash : 0) | (t == late ? kBtnJump : 0));
            inputs.push_back(in);
            HeroBody b = truth.back();
            hero_step(*map, b, in, dt);
            truth.push_back(b);
        }
        for (int from = 1; from <= late; ++from) {
            const HeroBody& t = truth[size_t(from)];
            HeroState s;
            s.x_cm = to_cm(t.pos.x), s.y_cm = to_cm(t.pos.y), s.z_cm = to_cm(t.z);
            s.dash_ms = uint8_t(std::lround(std::max(0.0f, t.dash_left) * 1000.0f));
            s.bash_cd_cs = uint8_t(std::lround(t.bash_cd * 100.0f));
            s.flags = t.bash_held ? kFlagBashHeld : 0;
            HeroBody replay = body_from_state(s);
            for (size_t i = size_t(from); i < inputs.size(); ++i) hero_step(*map, replay, inputs[i], dt);
            CHECK(distance(replay.pos, truth.back().pos) < 0.05f);
        }
    }
}

// The server stops the hero at mines and buildings. The prediction once knew nothing of them: it walked on into the
// wall while each snapshot hauled the camera back.
TEST(predictor_stops_at_mines_and_buildings_like_the_server) {
    auto loaded = GameMap::load_file(std::string(GORGO_MAPS_DIR) + "/proto0.json");
    CHECK(loaded.has_value());
    auto map = std::make_shared<const GameMap>(std::move(*loaded));
    MemoryNetwork net;
    const Address server_addr = Address::ipv4(10, 0, 0, 1, 7000);
    MemoryTransport smem(net, server_addr);
    GameServerConfig cfg;
    cfg.gods_bot = false;
    cfg.bots_fill_seats = false;
    GameServer server(smem, map, cfg);
    MemoryTransport cmem(net, Address::ipv4(10, 0, 1, 1, 9000));
    GameClientConfig cc;
    cc.faction = Faction::Sparta;
    GameClient client(cmem, cc);
    client.set_map(map);
    client.connect(server_addr, 0);
    double now = 0;
    float worst = 0, nearest = 1e9f;
    HeroInput in;
    for (int i = 0; i < 60 * 90; ++i) {
        now += 1.0 / 60.0;
        const auto p = client.predicted_hero();
        if (p && !client.world().nodes.empty()) {  // head straight for the closest mine and keep pushing
            Vec2 goal;
            float best = 1e9f;
            for (const auto& n : client.world().nodes) {
                const Vec2 at{from_cm(n.s.x_cm), from_cm(n.s.y_cm)};
                if (distance(at, p->pos) < best) best = distance(at, p->pos), goal = at;
            }
            nearest = std::min(nearest, best);
            const float yaw = std::atan2(goal.y - p->pos.y, goal.x - p->pos.x);
            in.yaw = uint16_t(int(std::lround(yaw / 6.2831853f * 65536.0f)) & 0xFFFF);
            in.move_y = 127;
        }
        client.set_input(in);
        client.update(now);
        server.update(now);
        const auto& heroes = server.sim().heroes();  // a Theban runner can reach him: a respawn is no misprediction
        if (!heroes.empty() && !heroes.begin()->second.alive) break;
        if (auto q = client.predicted_hero(); q && i > 120) worst = std::max(worst, q->correction_m);
    }
    std::printf("      nearest mine %.1f m, worst correction %.3f m\n", nearest, worst);
    CHECK(nearest < 4.0f);
    CHECK(worst < 0.05f);
}

// Athenian buildings are tagged with the Theban side, so the Agora's box (which tooth fields lack) goes by its owner.
TEST(predictor_blocks_the_athenian_agora) {
    auto map = arena();
    MemoryNetwork net;
    const Address server_addr = Address::ipv4(10, 0, 0, 1, 7000);
    MemoryTransport smem(net, server_addr);
    GameServer server(smem, map, GameServerConfig{});
    MemoryTransport cmem(net, Address::ipv4(10, 0, 1, 1, 9000));
    GameClientConfig cc;
    cc.faction = Faction::Spectator;
    GameClient client(cmem, cc);
    client.connect(server_addr, 0);
    double now = 0;
    for (int i = 0; i < 120; ++i) {
        now += 1.0 / 60.0;
        client.update(now);
        server.update(now);
    }
    Vec2 agora{-1, -1};
    for (const auto& [id, b] : server.sim().buildings())
        if (b.kind == BuildingKind::ToothField && server.sim().player(b.owner)->faction == Faction::Athens) agora = b.pos;
    CHECK(agora.x >= 0);
    bool blocked = false;
    for (const auto& block : solid_blocks(client.world())) blocked |= distance(block.pos, agora) < 3.0f;  // its stalls stand round the middle
    CHECK(blocked);
}
