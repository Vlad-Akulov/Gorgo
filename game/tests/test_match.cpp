// A whole match over the (simulated) network: server, bots, and clients.
#include "gorgo/game/bots.h"
#include "gorgo/game/game_client.h"
#include "gorgo/game/game_server.h"
#include "test.h"

#include <memory>

using namespace gorgo::game;
using namespace gorgo::net;

namespace {

std::shared_ptr<const GameMap> arena() {
    std::string err;
    auto m = GameMap::load_file(std::string(GORGO_TEST_DATA) + "/test_arena.json", &err);
    if (!m) gorgo::test::fail(__FILE__, __LINE__, "cannot load arena: " + err);
    return std::make_shared<const GameMap>(std::move(*m));
}

struct Rig {
    MemoryNetwork net;
    Address server_addr = Address::ipv4(10, 0, 0, 1, 7000);
    MemoryTransport server_mem{net, server_addr};
    LinkConditioner server_link;
    std::unique_ptr<GameServer> server;
    struct Player {
        std::unique_ptr<MemoryTransport> mem;
        std::unique_ptr<LinkConditioner> link;
        std::unique_ptr<GameClient> client;
    };
    std::vector<std::unique_ptr<Player>> players;
    double now = 0;

    explicit Rig(LinkConditioner::Settings link_settings = {}, GameServerConfig cfg = {})
        : server_link(server_mem, link_settings, 99), link_settings_(link_settings) {
        server = std::make_unique<GameServer>(server_link, arena(), cfg);
    }

    GameClient& add(Faction f, const std::string& name) {
        auto p = std::make_unique<Player>();
        p->mem = std::make_unique<MemoryTransport>(net, Address::ipv4(10, 0, 1, uint8_t(players.size() + 1), 9000));
        p->link = std::make_unique<LinkConditioner>(*p->mem, link_settings_, 1000 + players.size());
        GameClientConfig cc;
        cc.faction = f;
        cc.name = name;
        p->client = std::make_unique<GameClient>(*p->link, cc);
        p->client->connect(server_addr, now);
        players.push_back(std::move(p));
        return *players.back()->client;
    }

    void step(double dt = 1.0 / 120.0) {
        now += dt;
        server_link.update(now);
        server->update(now);
        for (auto& p : players) {
            p->link->update(now);
            p->client->update(now);
        }
    }
    void run(double seconds) {
        for (int i = 0, n = int(seconds * 120); i < n; ++i) step();
    }

private:
    LinkConditioner::Settings link_settings_;
};

}  // namespace

TEST(match_spartan_joins_and_moves_over_a_bad_link) {
    LinkConditioner::Settings bad;
    bad.latency = 0.04, bad.jitter = 0.01, bad.loss = 0.05, bad.duplicate = 0.01;
    Rig rig(bad);
    GameClient& c = rig.add(Faction::Sparta, "Leo");
    rig.run(2.0);
    CHECK(c.welcome().has_value());
    CHECK(c.welcome()->faction == Faction::Sparta);
    CHECK_EQ(c.world().heroes.size(), size_t(1));
    CHECK(c.world().match.has_value());
    CHECK(c.world().me.has_value());
    const int32_t y0 = c.world().heroes[0].s.y_cm;
    // walk "forward" (yaw 0 faces +x, so the hero moves along x)
    for (int i = 0; i < 360; ++i) {
        HeroInput in;
        in.move_y = 127;
        c.set_input(in);
        rig.run(1.0 / 60.0);
    }
    CHECK(c.world().heroes[0].s.x_cm - 0 != 0);
    const auto& h = c.world().heroes[0].s;
    CHECK(std::abs(h.x_cm) + std::abs(h.y_cm - y0) > 1500);  // moved at least 15 m in 6 s
    // the bot Theban is raising units, and they exist in the world the hero can see or not;
    // the match state, at least, reports a running clock
    CHECK_EQ(int(c.world().match->phase), int(kPhaseRunning));
    CHECK(c.world().match->seconds_left < 600);
}

TEST(match_theban_is_fogged_and_commands_work) {
    Rig rig;
    GameClient& c = rig.add(Faction::Thebes, "Cadmus");
    rig.run(1.5);
    CHECK(c.welcome().has_value());
    CHECK(c.world().me.has_value());
    CHECK(c.world().me->bronze > 0);
    CHECK_EQ(c.world().buildings.size(), size_t(2));  // own tooth fields; the Spartan's Standards are far away
    CHECK(c.world().heroes.empty());                  // the enemy hero is out of sight

    uint32_t field = c.world().buildings[0].id;
    Command sow;
    sow.type = Command::Type::Sow;
    sow.building = field;
    sow.kind = UnitKind::Runner;
    c.send_command(sow);
    rig.run(3.5);
    auto results = c.take_command_results();
    CHECK(!results.empty() && results[0] == CommandResult::Ok);
    CHECK(!c.world().units.empty());

    // order the unit to march at the enemy; it must end up far from where it started
    Command mv;
    mv.type = Command::Type::Move;
    mv.units = {c.world().units[0].id};
    mv.target = rig.server->sim().map().start("sparta");
    const int32_t x0 = c.world().units[0].s.x_cm;
    c.send_command(mv);
    // (the Spartan bot may shoot it down on the way, so look for it moving at any moment)
    bool moved = false;
    for (int i = 0; i < 16 && !moved; ++i) {
        rig.run(0.5);
        for (auto& u : c.world().units)
            if (u.id == mv.units[0]) moved = std::abs(u.s.x_cm - x0) > 1000;
    }
    CHECK(moved);
}

TEST(match_a_taken_seat_is_refused_and_a_leaver_is_replaced_by_a_bot) {
    Rig rig;
    GameClient& a = rig.add(Faction::Sparta, "A");
    rig.run(1.0);
    GameClient& b = rig.add(Faction::Sparta, "B");
    rig.run(1.0);
    CHECK(a.welcome().has_value());
    CHECK(!b.welcome().has_value());
    CHECK(b.denied().has_value() && *b.denied() == gorgo::game::DenyReason::SeatTaken);
    CHECK_EQ(rig.server->humans(), size_t(1));
    CHECK(!rig.server->sim().player(0)->bot);

    // both vanish: the server times the connections out (10 s) and a bot takes the seat back
    rig.players.clear();
    rig.run(14.0);
    CHECK(rig.server->sim().player(0)->bot);
    CHECK_EQ(rig.server->humans(), size_t(0));
}

TEST(match_bots_play_a_whole_match_and_it_ends) {
    SimConfig cfg;
    cfg.match_seconds = 240;
    Sim sim(arena(), cfg);
    sim.add_player(Faction::Sparta, "s", true);
    sim.add_player(Faction::Thebes, "t", true);
    Bot sb, tb;
    sim.begin_match();
    int kills = 0, hero_deaths = 0, planted = 0;
    for (int i = 0; i < int(cfg.match_seconds * 60) + 120 && sim.phase() == kPhaseRunning; ++i) {
        sb.think(sim, 0);
        tb.think(sim, 1);
        sim.tick();
        for (const Event& e : sim.take_events()) {
            kills += e.type == Event::Type::Kill;
            hero_deaths += e.type == Event::Type::HeroDied;
            planted += e.type == Event::Type::StandardPlanted;
        }
    }
    std::printf("      bots: kills=%d hero_deaths=%d standards=%d kleos S=%d T=%d left=%.0f s\n", kills, hero_deaths, planted, sim.kleos(Faction::Sparta),
                sim.kleos(Faction::Thebes), sim.seconds_left());
    CHECK_EQ(int(sim.phase()), int(kPhaseOver));
    CHECK(kills > 0);           // they actually fought
    CHECK(planted > 0);         // the Spartan bot planted a Standard
    CHECK(sim.kleos(Faction::Sparta) + sim.kleos(Faction::Thebes) > 0);
}

TEST(match_restarts_after_the_result_screen) {
    GameServerConfig cfg;
    cfg.sim.match_seconds = 3;
    cfg.result_screen_seconds = 1;
    Rig rig({}, cfg);
    GameClient& c = rig.add(Faction::Sparta, "A");
    rig.run(2.0);
    CHECK(c.welcome().has_value());
    rig.run(4.0);
    // (the new match is also 3 s long, so check right away)
    CHECK(rig.server->matches_started() >= 2);
    CHECK(c.welcome().has_value());
    CHECK(c.world().match.has_value());
}

TEST(match_garbage_from_a_stranger_does_not_hurt_the_server) {
    Rig rig;
    GameClient& c = rig.add(Faction::Sparta, "A");
    MemoryTransport evil(rig.net, Address::ipv4(6, 6, 6, 6, 666));
    Rng rng(5);
    for (int i = 0; i < 2000; ++i) {
        std::vector<uint8_t> junk(1 + rng.next() % 1100);
        for (auto& b : junk) b = uint8_t(rng.next());
        evil.send(rig.server_addr, junk);
        if (i % 20 == 0) rig.step();
    }
    rig.run(2.0);
    CHECK(c.welcome().has_value());
    CHECK_EQ(c.world().heroes.size(), size_t(1));
}

TEST(bots_are_deterministic_for_a_seed_and_styles_differ_between_seeds) {
    auto play = [](uint64_t seed) {
        SimConfig cfg;
        cfg.match_seconds = 120;
        Sim sim(arena(), cfg);
        sim.add_player(Faction::Sparta, "s", true);
        sim.add_player(Faction::Thebes, "t", true);
        Bot sb(seed), tb(seed + 1);
        sim.begin_match();
        for (int i = 0; i < 120 * 60 && sim.phase() == kPhaseRunning; ++i) {
            sb.think(sim, 0);
            tb.think(sim, 1);
            sim.tick();
            sim.take_events();
        }
        return std::pair{sim.kleos(Faction::Sparta), sim.kleos(Faction::Thebes)};
    };
    CHECK(play(5) == play(5));
    CHECK(BotStyle::from_seed(5).wave_size != BotStyle::from_seed(6).wave_size || BotStyle::from_seed(5).skill != BotStyle::from_seed(6).skill);
    CHECK(BotStyle::from_seed(0).skill == 1.0f);  // seed 0 is the reference style
}
