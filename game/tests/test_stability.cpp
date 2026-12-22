// The network with every seat taken: what must still arrive when the world is full, the link is bad, or someone drops.
#include "gorgo/game/game_client.h"
#include "gorgo/game/game_server.h"
#include "gorgo/game/messages.h"
#include "test.h"

#include <algorithm>
#include <cmath>
#include <map>
#include <string>
#include <vector>
#include <memory>
#include <set>

using namespace gorgo::game;
using namespace gorgo::net;

namespace {

std::shared_ptr<const GameMap> proto0() {
    std::string err;
    auto m = GameMap::load_file(std::string(GORGO_MAPS_DIR) + "/proto0.json", &err);
    if (!m) gorgo::test::fail(__FILE__, __LINE__, "cannot load proto0: " + err);
    return std::make_shared<const GameMap>(std::move(*m));
}

GameServerConfig full_game() {  // what gorgo_server runs by default
    GameServerConfig cfg;
    cfg.sim.kleos_goal = 100000, cfg.sim.match_seconds = 1200.0f;
    cfg.sim.economy.tiered = cfg.sim.economy.scarce = true;
    cfg.maze = true;
    cfg.result_screen_seconds = 1000.0;
    return cfg;
}

struct Seats {
    MemoryNetwork net;
    Address server_addr = Address::ipv4(10, 0, 0, 1, 7000);
    MemoryTransport server_mem{net, server_addr};
    LinkConditioner server_link;
    std::unique_ptr<GameServer> server;
    struct Player {
        std::unique_ptr<MemoryTransport> mem;
        std::unique_ptr<LinkConditioner> link;
        std::unique_ptr<GameClient> client;
        std::map<uint8_t, int> events;  // by type, everything received
    };
    std::vector<std::unique_ptr<Player>> players;
    LinkConditioner::Settings link;
    double now = 0;
    uint16_t next_port = 9000;

    Seats(LinkConditioner::Settings l, const GameServerConfig& cfg) : server_link(server_mem, l, 99), link(l) {
        server = std::make_unique<GameServer>(server_link, proto0(), cfg);
    }
    Player& add(Faction f) {
        auto p = std::make_unique<Player>();
        ++next_port;
        p->mem = std::make_unique<MemoryTransport>(net, Address::ipv4(10, 0, 1, uint8_t(next_port - 9000), next_port));
        p->link = std::make_unique<LinkConditioner>(*p->mem, link, next_port);
        GameClientConfig cc;
        cc.faction = f;
        cc.name = "p";
        p->client = std::make_unique<GameClient>(*p->link, cc);
        p->client->connect(server_addr, now);
        players.push_back(std::move(p));
        return *players.back();
    }
    void step() {
        now += 1.0 / 60.0;
        server_link.update(now);
        server->update(now);
        for (auto& p : players) {
            p->link->update(now);
            p->client->update(now);
            for (const Event& e : p->client->take_events()) ++p->events[uint8_t(e.type)];
        }
    }
    void run(double seconds) {
        for (int i = 0, n = int(seconds * 60); i < n; ++i) step();
    }
};

const Faction kAllSeats[] = {Faction::Sparta, Faction::Thebes, Faction::Gods, Faction::Merchants, Faction::Athens, Faction::Spectator};

}  // namespace

TEST(stability_end_of_match_reaches_every_seat_on_a_bad_link) {
    LinkConditioner::Settings bad;
    bad.latency = 0.08, bad.jitter = 0.02, bad.loss = 0.10, bad.duplicate = 0.02;
    auto cfg = full_game();
    cfg.sim.match_seconds = 90.0f;
    Seats s(bad, cfg);
    for (Faction f : kAllSeats) s.add(f);
    s.run(100.0);
    const Sim& sim = s.server->sim();
    CHECK_EQ(int(sim.phase()), int(kPhaseOver));
    for (auto& p : s.players) {
        const auto& w = p->client->world();
        CHECK(p->client->welcome().has_value() && w.match.has_value());
        CHECK_EQ(int(w.match->phase), int(kPhaseOver));
        CHECK_EQ(int(w.match->winner), int(sim.winner()));
        CHECK_EQ(p->events[uint8_t(Event::Type::MatchOver)], 1);
        CHECK_EQ(w.buildings.size() <= sim.buildings().size(), true);
    }
    const auto& gods = *s.players[2]->client;  // sees the whole map: once the match has stopped it must agree exactly
    CHECK_EQ(gods.world().units.size(), sim.units().size());
    CHECK_EQ(gods.world().buildings.size(), sim.buildings().size());
    for (const auto& u : gods.world().units) {
        auto it = sim.units().find(u.id);
        CHECK(it != sim.units().end());
        CHECK_EQ(int(u.s.hp), std::max(0, it->second.hp));
    }
}

// A crash leaves the server holding the seat for ten seconds; the player who comes back meanwhile must still get in,
// and must get everything the seat owns.
TEST(stability_a_dropped_player_rejoins_and_gets_their_state_back) {
    LinkConditioner::Settings bad;
    bad.latency = 0.05, bad.jitter = 0.01, bad.loss = 0.05;
    Seats s(bad, full_game());
    for (Faction f : kAllSeats) s.add(f);
    s.run(5.0);
    for (size_t seat : {size_t(0), size_t(1), size_t(4)}) {  // the Spartan, Thebes, Athens
        const Faction f = s.players[seat]->client->welcome()->faction;
        const uint8_t me = s.players[seat]->client->welcome()->player;
        s.server->sim_for_tests().give_pelts_for_tests(me, 3);
        s.server->sim_for_tests().give_adamant_for_tests(me, 2);
        s.players.erase(s.players.begin() + std::ptrdiff_t(seat));
        s.add(f);
        std::rotate(s.players.begin() + std::ptrdiff_t(seat), s.players.end() - 1, s.players.end());
        s.run(20.0);
        const auto& c = *s.players[seat]->client;
        CHECK(c.welcome().has_value());
        CHECK_EQ(int(c.welcome()->player), int(me));
        CHECK(c.world().me.has_value() && c.world().match.has_value() && !c.world().buildings.empty());
        CHECK_EQ(int(c.world().me->adamant), s.server->sim().player(me)->adamant);
        CHECK_EQ(int(c.world().me->pelts) & (f == Faction::Sparta ? 255 : 15), s.server->sim().player(me)->pelts);
    }
}

// A whole army falling on one tick is more events than one message holds: none may be lost, least of all the last.
TEST(stability_a_burst_of_events_arrives_complete) {
    auto cfg = full_game();
    Seats s({}, cfg);
    s.add(Faction::Spectator);
    s.run(360.0);  // bots raise their towns
    Sim& sim = s.server->sim_for_tests();
    std::vector<uint32_t> ids;
    for (const auto& [id, u] : sim.units()) ids.push_back(id);
    CHECK(ids.size() > kMaxEventsPerMessage);
    auto& watcher = *s.players[0];
    const int before = watcher.events[uint8_t(Event::Type::Kill)];
    for (uint32_t id : ids) sim.damage_unit_for_tests(id, 1000000, 255);
    s.run(1.0);
    CHECK(watcher.events[uint8_t(Event::Type::Kill)] - before >= int(ids.size()));
}

// The result screen ends by disconnecting everyone; on a lossy link every seat must still find its way into the next match.
TEST(stability_every_seat_follows_into_the_next_match) {
    LinkConditioner::Settings bad;
    bad.latency = 0.05, bad.jitter = 0.01, bad.loss = 0.15;
    auto cfg = full_game();
    cfg.sim.match_seconds = 8.0f;
    cfg.result_screen_seconds = 2.0;
    Seats s(bad, cfg);
    for (Faction f : kAllSeats) s.add(f);
    s.run(9.0);
    const uint32_t first = s.players[0]->client->welcome()->seed;
    s.run(30.0);
    CHECK(s.server->matches_started() >= 2);
    for (auto& p : s.players) {
        CHECK(p->client->welcome().has_value());
        CHECK(p->client->welcome()->seed != first);
        CHECK(p->client->world().match.has_value());
    }
}
