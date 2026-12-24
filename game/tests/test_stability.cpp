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
    Player& add(Faction f, uint64_t key = 0) {
        auto p = std::make_unique<Player>();
        ++next_port;
        p->mem = std::make_unique<MemoryTransport>(net, Address::ipv4(10, 0, 1, uint8_t(next_port - 9000), next_port));
        p->link = std::make_unique<LinkConditioner>(*p->mem, link, next_port);
        GameClientConfig cc;
        cc.faction = f;
        cc.name = "p";
        cc.key = key;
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

const Faction kAllSeats[] = {Faction::Sparta, Faction::Thebes, Faction::Merchants, Faction::Athens, Faction::Spectator};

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
    const auto& all = *s.players[4]->client;  // the spectator sees the whole map: once the match has stopped it must agree exactly
    CHECK_EQ(all.world().units.size(), sim.units().size());
    CHECK_EQ(all.world().buildings.size(), sim.buildings().size());
    for (const auto& u : all.world().units) {
        auto it = sim.units().find(u.id);
        CHECK(it != sim.units().end());
        CHECK_EQ(int(u.s.hp), std::max(0, it->second.hp));
    }
}

// A crash leaves the old connection open for ten seconds. The player who restarts must be back in their seat almost at
// once, with everything it owns.
TEST(stability_a_dropped_player_rejoins_and_gets_their_state_back) {
    LinkConditioner::Settings bad;
    bad.latency = 0.05, bad.jitter = 0.01, bad.loss = 0.05;
    Seats s(bad, full_game());
    for (Faction f : kAllSeats) s.add(f, 100 + uint64_t(f));
    s.run(5.0);
    for (size_t seat : {size_t(0), size_t(1), size_t(3)}) {  // the Spartan, Thebes, Athens
        const Faction f = s.players[seat]->client->welcome()->faction;
        const uint8_t me = s.players[seat]->client->welcome()->player;
        s.server->sim_for_tests().give_pelts_for_tests(me, 3);
        s.server->sim_for_tests().give_adamant_for_tests(me, 2);
        s.players.erase(s.players.begin() + std::ptrdiff_t(seat));
        s.add(f, 100 + uint64_t(f));
        std::rotate(s.players.begin() + std::ptrdiff_t(seat), s.players.end() - 1, s.players.end());
        s.run(3.0);
        const auto& c = *s.players[seat]->client;
        CHECK(c.welcome().has_value());
        CHECK_EQ(int(c.welcome()->player), int(me));
        CHECK(c.world().me.has_value() && c.world().match.has_value() && !c.world().buildings.empty());
        CHECK_EQ(int(c.world().me->adamant), s.server->sim().player(me)->adamant);
        CHECK_EQ(int(c.world().me->pelts) & (f == Faction::Sparta ? 255 : 15), s.server->sim().player(me)->pelts);
    }
}

TEST(stability_a_crashed_players_seat_is_theirs_alone) {
    LinkConditioner::Settings ok;
    ok.latency = 0.03;
    auto cfg = full_game();
    cfg.seat_hold_seconds = 30.0;
    Seats s(ok, cfg);
    s.add(Faction::Sparta, 7);
    s.run(2.0);
    s.players.clear();  // the only person crashes
    s.run(25.0);        // long after the connection timed out, and longer than an unwatched match lasts
    CHECK_EQ(s.server->matches_started(), uint64_t(1));
    auto& stranger = s.add(Faction::Sparta, 8);
    s.run(3.0);
    CHECK(!stranger.client->welcome().has_value());
    CHECK(stranger.client->denied() == gorgo::game::DenyReason::SeatHeld);
    auto& owner = s.add(Faction::Sparta, 7);
    s.run(1.0);
    CHECK(owner.client->welcome().has_value());
    // A second copy with the same key does not throw out the one still playing.
    auto& copy = s.add(Faction::Sparta, 7);
    s.run(4.0);
    CHECK(owner.client->welcome().has_value() && !copy.client->welcome().has_value());
    CHECK(copy.client->denied() == gorgo::game::DenyReason::SeatTaken);
    CHECK_EQ(s.server->humans(), size_t(1));
}

TEST(stability_a_held_seat_is_released_in_time_and_at_once_on_leaving) {
    auto cfg = full_game();
    cfg.seat_hold_seconds = 5.0;
    Seats s({}, cfg);
    s.add(Faction::Spectator);
    s.add(Faction::Athens, 7);
    s.run(1.0);
    s.players.pop_back();  // crash
    s.run(17.0);           // the connection times out (10 s), then the hold (5 s) runs out
    auto& next = s.add(Faction::Athens, 8);
    s.run(1.0);
    CHECK(next.client->welcome().has_value());
    next.client->disconnect();  // leaves on purpose
    s.players.back()->link->update(s.now + 0.1);  // let the goodbye out before the client goes away
    s.players.pop_back();
    s.run(0.5);
    auto& third = s.add(Faction::Athens, 9);
    s.run(1.0);
    CHECK(third.client->welcome().has_value());
}

// The menu asks who holds what without taking a seat, for as long as it likes.
TEST(stability_the_menu_sees_who_holds_each_seat) {
    auto cfg = full_game();
    Seats s({}, cfg);
    auto& menu = s.add(Faction::None);
    s.run(8.0);  // longer than a silent stranger is kept
    CHECK(menu.client->connected() && menu.client->seats().has_value() && !menu.client->welcome().has_value());
    auto state = [&](Faction f) {
        for (const SeatInfo& r : *menu.client->seats())
            if (r.faction == f) return r.state;
        return SeatState::Held;
    };
    CHECK_EQ(menu.client->seats()->size(), size_t(5));
    CHECK(state(Faction::Athens) == SeatState::Bot);
    s.add(Faction::Athens, 7);
    s.run(1.0);
    CHECK(state(Faction::Athens) == SeatState::Player);
    CHECK_EQ(s.server->humans(), size_t(1));
    s.players.pop_back();  // crash
    s.run(3.0);
    CHECK(state(Faction::Athens) == SeatState::Held);
}

// The bridge tells the player why they are not in the game.
TEST(stability_the_client_says_why_it_is_not_connected) {
    Seats s({}, full_game());
    auto& p = s.add(Faction::Sparta, 7);
    s.run(1.0);
    CHECK(p.client->link_problem() == LinkProblem::None);
    for (int i = 0; i < 12 * 60; ++i) p.client->update(s.now += 1.0 / 60.0);  // the server stops answering
    CHECK(p.client->link_problem() == LinkProblem::Lost);
    auto mem = std::make_unique<MemoryTransport>(s.net, Address::ipv4(10, 0, 2, 2, 9999));
    GameClient lonely(*mem, GameClientConfig{});
    lonely.connect(Address::ipv4(10, 9, 9, 9, 1), 0.0);
    for (int i = 0; i < 7 * 60; ++i) lonely.update(i / 60.0);
    CHECK(lonely.link_problem() == LinkProblem::NoAnswer);
}

// A whole army falling on one tick is more events than one message holds: none may be lost, least of all the last.
TEST(stability_a_burst_of_events_arrives_complete) {
    auto cfg = full_game();
    Seats s({}, cfg);
    s.add(Faction::Spectator);
    s.run(360.0);  // bots raise their towns
    Sim& sim = s.server->sim_for_tests();
    // however the bots' match went, make sure there is more of an army than one message can report
    for (size_t i = 0; i < kMaxEventsPerMessage; ++i) sim.spawn_unit(1, UnitKind::Runner, {100.0f + float(i), 100.0f});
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

// The orders between the two cities: they arrive once on a bad link, a rejoin still sees them and the next match starts clean.
TEST(stability_arms_policy_and_doctrines_survive_a_bad_link_a_rejoin_and_a_rematch) {
    LinkConditioner::Settings bad;
    bad.latency = 0.08, bad.jitter = 0.02, bad.loss = 0.15, bad.duplicate = 0.02;
    auto cfg = full_game();
    cfg.sim.match_seconds = 30.0f;
    cfg.result_screen_seconds = 2.0;
    Seats s(bad, cfg);
    for (Faction f : kAllSeats) s.add(f, 100 + uint64_t(f));
    s.run(4.0);
    const uint8_t thebes = s.players[1]->client->welcome()->player;
    s.server->sim_for_tests().give_arms_for_tests(thebes, 2);
    for (size_t who : {size_t(1), size_t(3)}) {  // both cities give these orders at their Library
        Sim& sim = s.server->sim_for_tests();
        Building b;
        b.id = sim.reserve_ids(1);
        b.kind = BuildingKind::Library;
        b.faction = Faction::Thebes;
        b.owner = s.players[who]->client->welcome()->player;
        b.pos = s.server->sim().map().start("thebes") + Vec2{float(who) * 8.0f, 20.0f};
        b.hp = 500;
        sim.add_building_for_tests(b);
    }
    Command order;
    order.type = Command::Type::Trade;
    order.building = kArmsPolicyAct + uint32_t(ArmsPolicy::Dear);
    s.players[3]->client->send_command(order);
    order.building = 1;  // Phalanx
    s.players[1]->client->send_command(order);
    s.run(4.0);
    for (auto& p : s.players) {
        CHECK(p->client->world().match.has_value());
        CHECK_EQ(int(p->client->world().match->reserved[0]), int(ArmsPolicy::Dear));
        CHECK_EQ(int(p->client->world().match->reserved[1]), 1);
        CHECK_EQ(p->events[uint8_t(Event::Type::ArmsPolicy)], 1);
        CHECK_EQ(p->events[uint8_t(Event::Type::Doctrine)], 1);
    }
    s.players.erase(s.players.begin() + 1);  // Thebes crashes and comes back
    s.add(Faction::Thebes, 100 + uint64_t(Faction::Thebes));
    s.run(4.0);
    const auto& back = *s.players.back()->client;
    CHECK(back.welcome().has_value() && back.world().match.has_value());
    CHECK_EQ(int(back.welcome()->player), int(thebes));
    CHECK_EQ(int(back.world().match->reserved[0]), int(ArmsPolicy::Dear));
    CHECK_EQ(int(back.world().match->reserved[1]), 1);
    s.run(35.0);
    CHECK(s.server->matches_started() >= 2);
    for (auto& p : s.players) {
        CHECK(p->client->world().match.has_value());
        CHECK_EQ(int(p->client->world().match->reserved[0]), int(ArmsPolicy::Fair));
        CHECK_EQ(int(p->client->world().match->reserved[1]), 0);
    }
}

// Ground changed during a match is state, not news: someone who was not there gets all of it.
TEST(stability_a_late_watcher_gets_the_ground_as_it_stands) {
    GameServerConfig cfg = full_game();
    cfg.sim.world_events.first_s = 100000.0f;
    LinkConditioner::Settings bad;
    bad.latency = 0.07, bad.jitter = 0.03, bad.loss = 0.04;
    Seats s(bad, cfg);
    s.add(Faction::Sparta);
    s.run(2.0);
    Sim& sim = s.server->sim_for_tests();
    sim.start_world_event(WorldEventKind::PoseidonWrath);
    s.run(cfg.sim.world_events.flood_warn_s + 2.0);
    CHECK(!sim.tile_edits().empty());
    Seats::Player& late = s.add(Faction::Spectator);
    late.client->set_map(proto0());
    s.run(4.0);
    CHECK(late.client->ground() != nullptr);
    int wrong = 0;
    for (const Sim::TileEdit& e : sim.tile_edits())
        wrong += late.client->ground()->terrain_at_tile(e.tx, e.ty)->name != sim.map().terrain_at_tile(e.tx, e.ty)->name;
    CHECK_EQ(wrong, 0);
}
