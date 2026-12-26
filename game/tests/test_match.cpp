// A whole match over the (simulated) network: server, bots, and clients.
#include "gorgo/game/bots.h"
#include "gorgo/game/game_client.h"
#include "gorgo/game/game_server.h"
#include "test.h"

#include <algorithm>
#include <map>
#include <memory>
#include <set>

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
    size_t own = 0;  // own tooth fields and towers (Athens' town is in view too: the two RTS seats share sight); the Spartan's Standards are far away
    for (const auto& b : c.world().buildings) own += b.s.owner == c.welcome()->player;
    CHECK_EQ(own, size_t(4));
    CHECK(c.world().heroes.empty());                  // the enemy hero is out of sight

    const uint8_t me = c.welcome()->player;
    uint32_t field = 0;
    for (const auto& b : c.world().buildings)
        if (b.s.owner == me && b.s.kind == uint8_t(BuildingKind::ToothField) && !field) field = b.id;
    Command sow;
    sow.type = Command::Type::Sow;
    sow.building = field;
    sow.kind = UnitKind::Runner;
    c.send_command(sow);
    rig.run(3.5);
    auto results = c.take_command_results();
    CHECK(!results.empty() && results[0] == CommandResult::Ok);
    const auto mine = [&]() -> const WorldView::U* {
        for (const auto& u : c.world().units)
            if (u.s.owner == me) return &u;
        return nullptr;
    };
    CHECK(mine() != nullptr);

    // order the unit to march at the enemy; it must end up far from where it started
    Command mv;
    mv.type = Command::Type::Move;
    mv.units = {mine()->id};
    mv.target = rig.server->sim().map().start("sparta");
    const int32_t x0 = mine()->s.x_cm;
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

// With beasts, posts and a shop there is always an errand, and a hurt bot could back away from a far enemy for the
// rest of the match: in some matches no Standard was ever planted. These match seeds were such.
TEST(match_spartan_bot_plants_whatever_the_match_holds) {
    for (const uint32_t seed : {5u, 7u, 13u, 25u, 34u, 38u}) {
        SimConfig cfg;
        cfg.match_seconds = 240;
        cfg.weapon_seed = seed;
        Sim sim(arena(), cfg);
        sim.add_player(Faction::Sparta, "s", true);
        sim.add_player(Faction::Thebes, "t", true);
        Bot sb, tb;
        sim.begin_match();
        int planted = 0;
        for (int i = 0; i < 240 * 60 && sim.phase() == kPhaseRunning && planted == 0; ++i) {
            sb.think(sim, 0);
            tb.think(sim, 1);
            sim.tick();
            for (const Event& e : sim.take_events()) planted += e.type == Event::Type::StandardPlanted;
        }
        CHECK(planted > 0);
    }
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

TEST(match_cities_at_war_stop_sharing_sight) {
    Rig rig;
    GameClient& th = rig.add(Faction::Thebes, "Cadmus");
    GameClient& at = rig.add(Faction::Athens, "Theseus");
    rig.run(1.5);
    const uint8_t t = th.welcome()->player, a = at.welcome()->player;
    const auto units_of = [](const GameClient& c, uint8_t owner) {
        size_t n = 0;
        for (const auto& u : c.world().units) n += u.s.owner == owner;
        return n;
    };
    Sim& sim = rig.server->sim_for_tests();
    // each city's people out in a corner of their own, out of reach of every eye of the other's
    const auto corner = [&](uint8_t self, Vec2 taken) {
        float best = 0;
        Vec2 at{};
        for (const Vec2 c : {Vec2{4, 4}, Vec2{sim.map().world_width() - 4, 4}, Vec2{4, sim.map().world_height() - 4}, Vec2{sim.map().world_width() - 4, sim.map().world_height() - 4}}) {
            float nearest = distance(c, taken);
            for (const auto& [id, u] : sim.units())
                if (u.owner != a && u.owner != t) nearest = std::min(nearest, distance(u.pos, c));
            for (const auto& [id, bld] : sim.buildings())
                if (bld.owner != self) nearest = std::min(nearest, distance(bld.pos, c));
            if (nearest > best) best = nearest, at = c;
        }
        CHECK(best > 50.0f);
        return at;
    };
    const Vec2 far = corner(a, {-1000, -1000}), home = corner(t, far);
    std::vector<uint32_t> theirs{sim.spawn_unit_for_tests(a, UnitKind::Worker, far)};
    std::vector<uint32_t> ours{sim.spawn_unit_for_tests(t, UnitKind::Worker, home)};
    for (const auto& [id, u] : sim.units()) {
        if (u.owner == a && id != theirs[0]) theirs.push_back(id);
        if (u.owner == t && id != ours[0]) ours.push_back(id);
    }
    for (const uint32_t id : theirs) CHECK(sim.teleport_unit(id, far));
    for (const uint32_t id : ours) CHECK(sim.teleport_unit(id, home));
    rig.run(0.5);
    CHECK_EQ(units_of(th, a), theirs.size());  // at peace the two share sight
    CHECK_EQ(units_of(at, t), ours.size());

    CHECK(sim.set_stance(t, Faction::Athens, Stance::Enemy) == CommandResult::Ok);  // one side is enough
    rig.run(0.5);
    CHECK_EQ(units_of(th, a), size_t(0));
    CHECK_EQ(units_of(at, t), size_t(0));
    CHECK_EQ(units_of(th, t), ours.size());
    CHECK_EQ(units_of(at, a), theirs.size());

    CHECK(sim.teleport_unit(ours[0], far));  // seen by one of our own, they show again
    rig.run(0.5);
    CHECK_EQ(units_of(th, a), theirs.size());

    th.disconnect();  // back in mid-war, the seat starts from nothing and is told no more than before
    rig.run(0.5);
    GameClient& again = rig.add(Faction::Thebes, "Cadmus");
    CHECK(sim.teleport_unit(ours[0], home));
    rig.run(1.5);
    CHECK(again.welcome().has_value() && again.welcome()->player == t);
    CHECK_EQ(units_of(again, a), size_t(0));
    CHECK(units_of(again, t) > 0);

    CHECK(sim.set_stance(t, Faction::Athens, Stance::Neutral) == CommandResult::Ok);
    CHECK(sim.set_stance(a, Faction::Thebes, Stance::Neutral) == CommandResult::Ok);
    rig.run(0.5);
    CHECK(units_of(at, t) >= ours.size());  // (the bot that held the seat meanwhile may have raised more)
    CHECK(units_of(again, a) >= theirs.size());
}

// A finished match stops the sim's tick, so the strategy seats' snapshot throttle must not apply to it: with the
// tick frozen, a seat whose turn it was not would never hear the result. Two seats, so at least one is off turn.
TEST(match_the_strategy_seats_are_told_the_result) {
    GameServerConfig cfg;
    cfg.sim.match_seconds = 3;
    cfg.result_screen_seconds = 5;
    Rig rig({}, cfg);
    GameClient& th = rig.add(Faction::Thebes, "Cadmus");
    GameClient& at = rig.add(Faction::Athens, "Theseus");
    rig.run(5.0);
    CHECK(th.world().match.has_value() && th.world().match->phase == kPhaseOver);
    CHECK(at.world().match.has_value() && at.world().match->phase == kPhaseOver);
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

// ---- roaming monsters ------------------------------------------------------------------

namespace {
std::shared_ptr<MonsterHost> arena_monsters(const char* file = "arena_monsters.json") {
    std::string err;
    auto h = MonsterHost::load(std::string(GORGO_TEST_DATA) + "/" + file, GORGO_BEHAVIOR_DIR, &err);
    if (!h) gorgo::test::fail(__FILE__, __LINE__, "cannot load monsters: " + err);
    return h;
}
}  // namespace

TEST(match_monsters_replicate_with_interest_and_the_same_path_as_the_server) {
    GameServerConfig cfg;
    cfg.monsters = arena_monsters();
    Rig rig({}, cfg);
    GameClient& sp = rig.add(Faction::Sparta, "Leo");
    GameClient& th = rig.add(Faction::Thebes, "Cadmus");
    rig.run(2.0);
    CHECK(sp.welcome().has_value() && th.welcome().has_value());
    // Agent ids are 1 + the index in the map's monsters[]: wolves 1, near chimaera 2, harpies 3, far chimaera 4.
    std::set<uint16_t> seen;
    for (const auto& m : sp.world().monsters) seen.insert(m.s.id);
    CHECK(seen == (std::set<uint16_t>{1, 2, 3}));  // the far one is outside the Spartan's 120 m
    CHECK(th.world().monsters.empty());            // and everything is outside the Theban's fog
    // Same path: the client plans with the welcome's match seed and must land on what the server sent.
    auto mine = arena_monsters();
    CHECK(mine->reset(sp.welcome()->seed));
    auto matches_plan = [&](const GameClient& c) {
        size_t checked = 0;
        for (const auto& m : c.world().monsters) {
            if (m.s.mode != 0) continue;  // hunting or returning: that is the server's call, not a plan
            size_t idx = 0;
            while (idx < mine->size() && mine->agent_id(idx) != m.s.id) ++idx;
            if (idx == mine->size()) return false;
            bool ok = false;  // the snapshot may carry a state a few sim ticks older than its tick
            for (uint64_t back = 0; back < 9 && !ok; ++back) {
                const uint64_t t20 = (uint64_t(c.world().tick) - back) * 20 / 60;
                const MonsterState e = mine->state(idx, t20);
                ok = e.x_cm == m.s.x_cm && e.y_cm == m.s.y_cm && e.heading == m.s.heading && e.flags == m.s.flags && e.kind == m.s.kind;
            }
            if (!ok) return false;
            ++checked;
        }
        return checked > 0;
    };
    CHECK(matches_plan(sp));
    // ... and they keep moving: after another 20 s the wolves and the chimaera are somewhere else, still on plan.
    std::map<uint16_t, std::pair<int32_t, int32_t>> before;
    for (const auto& m : sp.world().monsters) before[m.s.id] = {m.s.x_cm, m.s.y_cm};
    rig.run(20.0);
    CHECK(matches_plan(sp));
    size_t moved = 0;
    for (const auto& m : sp.world().monsters)
        if (before.count(m.s.id) && before[m.s.id] != std::make_pair(m.s.x_cm, m.s.y_cm)) ++moved;
    CHECK(moved >= 2);
    for (const auto& m : sp.world().monsters) CHECK(m.s.kind == (m.s.id == 1 ? 0 : m.s.id == 2 ? 1 : 2));
}

// arena_monsters_hostile.json puts the near chimaera inside aggro range of the Spartan start: it hunts the hero at once.
struct HuntLog {
    int first_drop = 0;           // the first hit the hero took
    bool chase = false, ret = false, home_again = false, died = false, respawned = false;
};
static HuntLog watch_hunt(int damage_pct) {
    GameServerConfig cfg;
    cfg.monsters = arena_monsters("arena_monsters_hostile.json");
    cfg.monsters->set_damage_pct(damage_pct);
    Rig rig({}, cfg);
    GameClient& sp = rig.add(Faction::Sparta, "Leo");
    rig.run(1.0);
    HuntLog log;
    int last_hp = 100;
    uint8_t last_mode = 0;
    for (int i = 0; i < 40 * 4; ++i) {
        rig.run(0.25);
        int hp = 0;
        for (const auto& [id, h] : rig.server->sim().heroes()) hp = h.hp;
        if (hp < last_hp && !log.first_drop) log.first_drop = last_hp - hp;
        if (hp == 0) log.died = true;
        if (log.died && hp > 0) log.respawned = true;
        last_hp = hp;
        for (const auto& m : sp.world().monsters) {
            if (m.s.id != 2) continue;
            if (m.s.mode == 1) log.chase = true;
            if (m.s.mode == 2 && log.chase) log.ret = true;
            if (m.s.mode == 0 && log.ret) log.home_again = true;
            last_mode = m.s.mode;
        }
    }
    (void)last_mode;
    return log;
}

TEST(match_monsters_hunt_hurt_kill_and_go_home) {
    const HuntLog full = watch_hunt(100), half = watch_hunt(50);
    CHECK(full.chase);
    CHECK(full.first_drop > 0);
    CHECK(full.died);        // it keeps swinging until the hero is down
    CHECK(full.ret);         // then it gives up the hunt ...
    CHECK(full.home_again);  // ... and walks home to its schedule
    CHECK(full.respawned);
    CHECK(half.first_drop > 0);
    CHECK(std::abs(half.first_drop * 2 - full.first_drop) <= 1);  // the knob scales the data's damage
}

// Without a sim: step() with hand-made targets, one monster of each kind.
TEST(monsters_host_aggro_for_routed_lair_and_anchored) {
    auto host = arena_monsters();
    CHECK(host->reset(7));
    using T = MonsterHost::Target;
    auto run = [&](std::vector<T> targets, int ticks) {
        std::set<uint16_t> hit_by;
        std::vector<int> modes_seen(host->size(), 0);
        for (int t = 1; t <= ticks; ++t)
            for (const auto& h : host->step(uint64_t(t), targets)) hit_by.insert(h.agent_id);
        return hit_by;
    };
    auto pos_at = [&](size_t i, uint64_t t) { const MonsterState s = host->state(i, t); return gorgo::wander::Point{s.x_cm, s.y_cm}; };
    // Nobody around: nobody hunts, and the state is still the pure patrol path.
    CHECK(run({}, 400).empty());
    for (size_t i = 0; i < host->size(); ++i) CHECK_EQ(int(host->state(i, 400).mode), 0);
    // A target standing at the harpies' roost (anchored, agent 3): it strikes without moving.
    CHECK(host->reset(7));
    const gorgo::wander::Point roost = pos_at(2, 0);
    auto hit = run({{9, true, roost}}, 200);
    CHECK(hit.count(3) == 1);
    CHECK_EQ(int(host->state(2, 200).mode), 0);
    // A target beside the wolf (routed, agent 1) draws it into chase and gets bitten; the wolf leaves its path.
    CHECK(host->reset(7));
    gorgo::wander::Point near_wolf = pos_at(0, 0);
    near_wolf.x += 400;
    bool chased = false;
    std::set<uint16_t> bitten;
    for (int t = 1; t <= 400; ++t) {
        for (const auto& h : host->step(uint64_t(t), {{9, true, near_wolf}})) bitten.insert(h.agent_id);
        chased |= host->state(0, uint64_t(t)).mode == 1;
    }
    CHECK(chased);
    CHECK(bitten.count(1) == 1);
    // Target gone: it comes back to its schedule and patrols again (mode 0, on the pure path).
    uint64_t t = 400;
    while (t < 400 + 20 * 120 && host->state(0, t).mode != 0) host->step(++t, {});
    CHECK_EQ(int(host->state(0, t).mode), 0);
    CHECK(t < 400 + 20 * 120);
    // Hits only come from monsters that are engaged: a lone far target does nothing to the lair monster.
    CHECK(host->reset(7));
    CHECK(run({{9, true, {23500, 24500}}}, 200).count(2) == 0);
}

// ---- special attacks -------------------------------------------------------------------------------------------

namespace {
struct KindRun {
    int hits = 0;
    std::set<int> shapes;
    int swings = 0;
    bool dashed_far = false;
};
// One monster of fixture arena_attackers (agent id = 1 + index) against a target that stands `ahead_pct` percent of the
// monster's attack range in front of it; with `sidestep`, the target jumps 15 m aside while the monster winds up.
KindRun run_kind(int idx, int ahead_pct, bool sidestep, int ticks = 800) {
    std::string err;
    auto host = MonsterHost::load(std::string(GORGO_TEST_DATA) + "/arena_attackers.json", GORGO_BEHAVIOR_DIR, &err);
    if (!host) gorgo::test::fail(__FILE__, __LINE__, "cannot load attackers: " + err);
    host->reset(3);
    const auto p0 = host->state(size_t(idx), 0);
    const std::map<int, int> range_cm = {{0, 1200}, {1, 400}, {2, 350}, {3, 1000}, {4, 3000}, {5, 300}};
    gorgo::wander::Point tp{p0.x_cm + range_cm.at(idx) * ahead_pct / 100, p0.y_cm};
    const gorgo::wander::Point home = tp;
    KindRun run;
    bool was_swinging = false;
    for (int t = 1; t <= ticks; ++t) {
        const bool swinging = (host->state(size_t(idx), uint64_t(t - 1)).flags & kMonsterSwing) != 0;
        if (swinging && !was_swinging) ++run.swings;
        was_swinging = swinging;
        bool fx_alive = false;
        for (const auto& f : host->effects()) fx_alive |= f.owner == idx + 1;
        tp = sidestep && (swinging || fx_alive) ? gorgo::wander::Point{home.x, home.y + 1500} : home;
        for (const auto& h : host->step(uint64_t(t), {{9, true, tp}}))
            if (h.agent_id == idx + 1) ++run.hits;
        for (const auto& f : host->effects())
            if (f.owner == idx + 1) run.shapes.insert(int(f.shape));
        const auto st = host->state(size_t(idx), uint64_t(t));
        if (std::abs(st.x_cm - p0.x_cm) > 1500 && idx == 1) run.dashed_far = true;
    }
    return run;
}
}  // namespace

TEST(monsters_special_attacks_projectile_cone_ring_streak_and_melee) {
    const KindRun bird = run_kind(0, 60, false), bull = run_kind(1, 150, false), giant = run_kind(2, 60, false);
    const KindRun chim = run_kind(3, 60, false), sirens = run_kind(4, 60, false), lion = run_kind(5, 60, false);
    CHECK(bird.hits > 0 && bird.shapes.count(int(FxShape::Projectile)) == 1);   // ranged: a projectile that lands
    CHECK(bull.hits > 0 && bull.shapes.count(int(FxShape::Streak)) == 1);       // charge: a streak, and the run hits
    CHECK(giant.hits > 0 && giant.shapes.count(int(FxShape::Ring)) == 1);       // stomp: a ring
    CHECK(chim.hits > 0 && chim.shapes.count(int(FxShape::Cone)) == 1);         // breath: a cone
    CHECK(sirens.hits > 0 && sirens.shapes.count(int(FxShape::Projectile)) == 1);  // anchored ranged from 30 m reach
    CHECK(lion.hits > 0 && lion.shapes.empty());                                // melee draws nothing
    CHECK(bird.swings >= 2);
}

TEST(monsters_special_attacks_can_be_dodged_by_moving_during_the_windup) {
    // The aim, the ring and the cone are fixed when the wind-up starts: a target that steps away is missed.
    CHECK_EQ(run_kind(0, 60, true).hits, 0);  // projectile flies along the locked line
    CHECK_EQ(run_kind(2, 60, true).hits, 0);  // stomp ring
    CHECK_EQ(run_kind(3, 60, true).hits, 0);  // breath cone
    CHECK_EQ(run_kind(5, 60, true).hits, 0);  // melee swing
    CHECK(run_kind(0, 60, true).swings >= 2);  // ... though it keeps trying
}

TEST(monsters_projectiles_stop_at_walls) {
    // siren_wall (agent 7) is an anchored 30 m shooter at x = 112 m; the arena's mountain wall spans x = 120..136 m, and the
    // target stands behind it at x = 140 m, 28 m away: in range, but not in the line of fire.
    auto run = [](bool with_map) {
        std::string err;
        auto host = MonsterHost::load(std::string(GORGO_TEST_DATA) + "/arena_attackers.json", GORGO_BEHAVIOR_DIR, &err);
        if (!host) gorgo::test::fail(__FILE__, __LINE__, "cannot load attackers: " + err);
        host->reset(3);
        if (with_map) host->set_map(arena());
        int hits = 0, shots = 0;
        std::set<uint32_t> ids;
        for (int t = 1; t <= 400; ++t) {
            for (const auto& h : host->step(uint64_t(t), {{9, true, {14000, 6000}}}))
                if (h.agent_id == 7) ++hits;
            for (const auto& f : host->effects())
                if (f.owner == 7 && f.shape == uint8_t(FxShape::Projectile) && ids.insert(f.age * 1000 + uint32_t(ids.size())).second && f.age == 1) ++shots;
        }
        return std::make_pair(hits, shots);
    };
    const auto walled = run(true), open = run(false);
    CHECK(open.first > 0);    // without terrain it lands
    CHECK(walled.second >= 2);  // it keeps firing ...
    CHECK_EQ(walled.first, 0);  // ... and the wall eats every shot
}

TEST(match_special_attack_effects_are_replicated_to_clients) {
    GameServerConfig cfg;
    cfg.monsters = arena_monsters("arena_monsters_hostile.json");  // the near chimaera breathes at the hero on its start
    Rig rig({}, cfg);
    GameClient& sp = rig.add(Faction::Sparta, "Leo");
    std::set<int> shapes;
    rig.run(1.0);
    for (int i = 0; i < 400; ++i) {
        rig.run(0.05);
        for (const auto& f : sp.world().fx) {
            CHECK_EQ(int(f.s.owner), 2);
            shapes.insert(int(f.s.shape));
        }
    }
    CHECK(shapes.count(int(FxShape::Cone)) == 1);
}

TEST(monsters_give_up_a_chase_that_lasts_too_long_and_ignore_the_target_for_a_while) {
    auto host = arena_monsters();
    CHECK(host->reset(7));
    const auto w0 = host->state(0, 0);
    const gorgo::wander::Point tp{w0.x_cm + 400, w0.y_cm};  // stands next to the wolf, which can never shake it off by leash
    int run = 0, longest = 0, chases = 0;
    bool was = false;
    for (int t = 1; t <= 20 * 90; ++t) {
        host->step(uint64_t(t), {{9, true, tp}});
        const bool chasing = host->state(0, uint64_t(t)).mode == 1;
        run = chasing ? run + 1 : 0;
        longest = std::max(longest, run);
        if (chasing && !was) ++chases;
        was = chasing;
    }
    CHECK(longest <= MonsterHost::kMaxChaseTicks + 2);  // never longer than the cap
    CHECK(longest > 20 * 5);                            // but it does hunt for a good while
    CHECK(chases >= 2);                                 // and hunts again after the evade window
}

TEST(match_a_new_match_gets_a_new_monster_seed) {
    GameServerConfig cfg;
    cfg.monsters = arena_monsters();
    Rig rig({}, cfg);
    GameClient& c = rig.add(Faction::Sparta, "Leo");
    rig.run(1.0);
    CHECK(c.welcome().has_value());
    const uint32_t seed1 = c.welcome()->seed;
    auto a = arena_monsters(), b = arena_monsters();
    CHECK(a->reset(seed1) && b->reset(seed1));
    for (size_t i = 0; i < a->size(); ++i) CHECK(a->state(i, 1234).x_cm == b->state(i, 1234).x_cm);  // deterministic
    CHECK(b->reset(seed1 + 1));
    size_t differ = 0;
    for (size_t i = 0; i < a->size(); ++i)
        if (a->state(i, 5000).x_cm != b->state(i, 5000).x_cm || a->state(i, 5000).y_cm != b->state(i, 5000).y_cm) ++differ;
    CHECK(differ >= 2);  // another match seed sends the wolves and the chimaera elsewhere
}

TEST(match_a_spectator_sees_everything_holds_no_seat_and_keeps_the_bots_playing) {
    Rig rig;
    GameClient& spec = rig.add(Faction::Spectator, "watcher");
    rig.run(3.0);
    CHECK(spec.welcome().has_value());
    CHECK(spec.welcome()->faction == Faction::Spectator);
    CHECK_EQ(rig.server->humans(), size_t(0));  // no seat taken
    const auto& w = spec.world();
    CHECK(!w.heroes.empty());      // the Spartan bot's hero is in view, wherever it is
    CHECK(!w.buildings.empty());   // and the Theban fields
    CHECK(!w.me.has_value());      // there is no private purse to send
    // Nobody holds a seat for far longer than the usual 15 s: the match is not reset while someone watches.
    const uint32_t tick0 = w.tick;
    rig.run(25.0);
    CHECK(spec.world().tick > tick0);
    CHECK(rig.server->sim().tick_count() > 25 * 60);
    // A spectator's commands do nothing and the server survives them.
    Command c;
    c.type = Command::Type::Move;
    spec.send_command(c);
    rig.run(1.0);
}

TEST(match_athens_joins_sows_and_builds_over_the_wire) {
    Rig rig;
    GameClient& c = rig.add(Faction::Athens, "Pericles");
    rig.run(1.5);
    CHECK(c.welcome().has_value());
    CHECK(c.world().me.has_value());
    const uint8_t me = c.welcome()->player;
    uint32_t agora = 0;
    Vec2 at;
    for (const auto& b : c.world().buildings)
        if (b.s.owner == me && b.s.kind == uint8_t(BuildingKind::ToothField)) agora = b.id, at = Vec2{from_cm(b.s.x_cm), from_cm(b.s.y_cm)};
    CHECK(agora != 0);
    Command sow;
    sow.type = Command::Type::Sow;
    sow.building = agora;
    sow.kind = UnitKind::Worker;
    c.send_command(sow);
    rig.run(3.0);
    auto results = c.take_command_results();
    CHECK(!results.empty() && results[0] == CommandResult::Ok);
    bool worker = false;
    for (const auto& u : c.world().units) worker |= u.s.owner == me && u.s.kind == uint8_t(UnitKind::Worker);
    CHECK(worker);
    Command farm;
    farm.type = Command::Type::Build;
    farm.building = uint32_t(BuildingKind::Farm);
    farm.target = rig.server->sim().map().nearest_walkable(at + Vec2{14.0f, 8.0f});
    c.send_command(farm);
    rig.run(1.0);
    results = c.take_command_results();
    CHECK(!results.empty() && results[0] == CommandResult::Ok);
}

// The Gods, the Merchants and spectators were sent 60 pictures of the world a second and 30 packets a second: once a
// picture filled a packet, the rest queued up, and in a busy match their view fell 17 seconds behind.
TEST(match_a_watchers_view_keeps_up_with_a_busy_world) {
    Rig rig;
    GameClient& c = rig.add(Faction::Spectator, "w");
    rig.run(1.0);
    Sim& sim = rig.server->sim_for_tests();
    const Vec2 from = sim.map().start("thebes"), to = sim.map().start("sparta");
    std::vector<uint32_t> units;
    for (int i = 0; i < 80; ++i) units.push_back(sim.spawn_unit(1, UnitKind::Runner, sim.map().nearest_walkable(from + Vec2{float(i % 10), float(i / 10)})));
    Command march;
    march.type = Command::Type::Move;
    march.units = std::vector<uint32_t>(units.begin(), units.begin() + 64);
    march.target = to;
    sim.command(1, march);
    rig.run(8.0);
    CHECK(c.world().units.size() > 40);  // busy enough that a picture fills a packet
    CHECK(rig.server->sim().tick_count() - c.world().tick < 30);
}

// Every seat must be shown how a match ended. The bridge passes a world on only when its tick is new, so the ticks
// go on counting after the sim has stopped, and the snapshots keep the pace they had: when each tick of a finished match
// sent one, every other one was lost, and the one carrying the result could be lost every time.
TEST(match_end_reaches_every_seat_as_a_new_tick) {
    for (const Faction seat : {Faction::Sparta, Faction::Thebes, Faction::Athens, Faction::Merchants, Faction::Spectator}) {
        GameServerConfig cfg;
        cfg.sim.match_seconds = 20;
        cfg.sim.kleos_goal = 60000;
        Rig rig({}, cfg);
        GameClient& c = rig.add(seat, "p");
        uint32_t tick = ~0u, ticks_after = 0;
        int shown = -1;  // the phase in the last world a bridge would have passed on
        double over_for = 0;
        for (int i = 0; i < 60 * 30 && over_for < 2.0; ++i) {
            rig.step(1.0 / 60.0);
            if (rig.server->sim().phase() == kPhaseOver) over_for += 1.0 / 60.0;
            if (!c.world().match || c.world().tick == tick) continue;
            tick = c.world().tick;
            shown = c.world().match->phase;
            if (shown == kPhaseOver) ++ticks_after;
        }
        CHECK_EQ(shown, int(kPhaseOver));
        CHECK(ticks_after > 10);
    }
}
