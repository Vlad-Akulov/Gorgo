#include "gorgo/game/maze_host.h"
#include <algorithm>
#include <cmath>
#include "gorgo/game/schema.h"
#include <cmath>
#include "gorgo/game/sim.h"
#include "gorgo/game/mapgen.h"
#include "test.h"

#include <memory>

using namespace gorgo::game;

static std::shared_ptr<const GameMap> arena() {
    std::string err;
    auto m = GameMap::load_file(std::string(GORGO_TEST_DATA) + "/test_arena.json", &err);
    if (!m) gorgo::test::fail(__FILE__, __LINE__, "cannot load arena: " + err);
    return std::make_shared<const GameMap>(std::move(*m));
}

static void run(Sim& s, double seconds) {
    for (int i = 0, n = int(seconds * s.config().tick_hz); i < n; ++i) s.tick();
}

TEST(sim_players_get_their_starting_pieces) {
    Sim s(arena());
    uint8_t sp = s.add_player(Faction::Sparta, "a", false);
    uint8_t th = s.add_player(Faction::Thebes, "b", false);
    CHECK_EQ(s.heroes().size(), size_t(1));
    CHECK_EQ(s.buildings().size(), size_t(4));
    CHECK_EQ(s.nodes().size(), size_t(4));
    CHECK(s.player(sp)->faction == Faction::Sparta);
    CHECK(s.player(th)->bronze > 0);
    CHECK_EQ(s.add_player(Faction::None, "x", false), uint8_t(255));
}

TEST(sim_does_nothing_until_the_match_begins) {
    Sim s(arena());
    s.add_player(Faction::Sparta, "a", false);
    const Vec2 before = s.heroes().begin()->second.pos;
    HeroInput in;
    in.move_y = 127;
    s.set_hero_input(0, in);
    run(s, 1);
    CHECK(distance(before, s.heroes().begin()->second.pos) < 0.001f);
}

TEST(sim_sowing_costs_bronze_and_makes_units) {
    Sim s(arena());
    s.add_player(Faction::Sparta, "a", false);
    uint8_t th = s.add_player(Faction::Thebes, "b", false);
    s.begin_match();
    const uint32_t field = s.buildings().begin()->first;
    const double before = s.player(th)->bronze;
    Command c;
    c.type = Command::Type::Sow;
    c.building = field;
    c.kind = UnitKind::Runner;
    CHECK(s.command(th, c) == CommandResult::Ok);
    CHECK(s.player(th)->bronze < before);
    run(s, 2.5);
    CHECK_EQ(s.units().size(), size_t(1));
    // the other faction cannot give orders, and nobody can sow beyond their means
    CHECK(s.command(0, c) == CommandResult::NotAllowed);
    c.kind = UnitKind::Brute;
    int accepted = 0;
    for (int i = 0; i < 20; ++i) accepted += s.command(th, c) == CommandResult::Ok;
    CHECK(accepted <= 5);
}

TEST(sim_units_cannot_be_ordered_by_a_stranger) {
    Sim s(arena());
    s.add_player(Faction::Sparta, "a", false);
    uint8_t t1 = s.add_player(Faction::Thebes, "b", false);
    uint8_t t2 = s.add_player(Faction::Thebes, "c", false);
    s.begin_match();
    Command sow;
    sow.type = Command::Type::Sow;
    sow.building = s.buildings().begin()->first;
    sow.kind = UnitKind::Runner;
    CHECK(s.command(t1, sow) == CommandResult::Ok);
    run(s, 2.5);
    CHECK_EQ(s.units().size(), size_t(1));
    Command mv;
    mv.type = Command::Type::Move;
    mv.units = {s.units().begin()->first};
    mv.target = {10, 10};
    CHECK(s.command(t2, mv) != CommandResult::Ok);
    CHECK(s.command(t1, mv) == CommandResult::Ok);
}

TEST(sim_hero_javelin_kills_a_runner_and_scores_kleos) {
    Sim s(arena());
    uint8_t sp = s.add_player(Faction::Sparta, "a", false);
    uint8_t th = s.add_player(Faction::Thebes, "b", false);
    s.begin_match();
    Command sow;
    sow.type = Command::Type::Sow;
    sow.building = s.buildings().begin()->first;
    sow.kind = UnitKind::Runner;
    CHECK(s.command(th, sow) == CommandResult::Ok);
    run(s, 2.0);
    CHECK_EQ(s.units().size(), size_t(1));
    // Stand the runner in front of the hero and fire.
    Unit& u = const_cast<Unit&>(s.units().begin()->second);
    Hero& h = const_cast<Hero&>(s.heroes().begin()->second);
    u.pos = h.pos + Vec2{10, 0};
    u.order = Unit::Order::Idle;
    HeroInput in;
    in.yaw = 0;  // +x
    in.buttons = kBtnFire;
    s.set_hero_input(sp, in);
    const int kleos_before = s.kleos(Faction::Sparta);
    run(s, 0.4);  // the javelin takes about a sixth of a second to cross 10 m
    CHECK(s.units().empty() || s.units().begin()->second.hp < 30);
    run(s, 1.0);
    CHECK(s.units().empty());
    CHECK(s.kleos(Faction::Sparta) > kleos_before);
}

TEST(sim_hero_can_plant_but_not_too_many_or_too_close) {
    Sim s(arena());
    uint8_t sp = s.add_player(Faction::Sparta, "a", false);
    s.begin_match();
    auto standards = [&] {
        int n = 0;
        for (auto& [id, b] : s.buildings()) n += b.kind == BuildingKind::Standard;
        return n;
    };
    HeroInput in;
    in.buttons = kBtnPlant;
    s.set_hero_input(sp, in);
    run(s, 0.1);
    CHECK_EQ(standards(), 0);  // he has none with him: they are ordered and collected
    in.buttons = 0;
    s.set_hero_input(sp, in);
    run(s, 0.1);
    s.give_standard_for_tests(sp);
    in.buttons = kBtnPlant;
    s.set_hero_input(sp, in);
    run(s, 0.1);
    CHECK_EQ(standards(), 1);
    in.buttons = 0;
    s.set_hero_input(sp, in);
    run(s, 0.1);
    s.give_standard_for_tests(sp);
    in.buttons = kBtnPlant;  // pressed again in the same spot, cooling down
    s.set_hero_input(sp, in);
    run(s, 0.1);
    CHECK_EQ(standards(), 1);
}

TEST(sim_match_ends_with_a_winner_and_a_draw) {
    SimConfig cfg;
    cfg.match_seconds = 3;
    Sim s(arena(), cfg);
    s.add_player(Faction::Sparta, "a", false);
    s.add_player(Faction::Thebes, "b", false);
    s.begin_match();
    run(s, 4);
    CHECK_EQ(int(s.phase()), int(kPhaseOver));
    CHECK(s.winner() == Faction::None);  // nothing happened: a draw
}

TEST(sim_is_deterministic) {
    auto make = [] {
        auto s = std::make_unique<Sim>(arena());
        s->add_player(Faction::Sparta, "a", false);
        uint8_t th = s->add_player(Faction::Thebes, "b", false);
        s->begin_match();
        Command sow;
        sow.type = Command::Type::Sow;
        sow.building = s->buildings().begin()->first;
        sow.kind = UnitKind::Runner;
        s->command(th, sow);
        return s;
    };
    auto a = make(), b = make();
    HeroInput in;
    in.move_y = 100;
    in.buttons = kBtnFire;
    for (int i = 0; i < 1200; ++i) {
        in.yaw = uint16_t(i * 37);
        a->set_hero_input(0, in);
        b->set_hero_input(0, in);
        a->tick();
        b->tick();
    }
    CHECK(distance(a->heroes().begin()->second.pos, b->heroes().begin()->second.pos) == 0.0f);
    CHECK_EQ(a->kleos(Faction::Sparta), b->kleos(Faction::Sparta));
    CHECK_EQ(a->units().size(), b->units().size());
}

TEST(sim_pocket_hooks_hurt_and_slow_a_hero) {
    Sim s(arena());
    s.add_player(Faction::Sparta, "a", false);
    s.begin_match();
    const uint32_t id = s.heroes().begin()->first;
    const int hp0 = s.heroes().begin()->second.hp;
    CHECK(s.hurt_hero(id, 25));
    CHECK_EQ(s.heroes().begin()->second.hp, hp0 - 25);
    CHECK(!s.hurt_hero(9999, 25));
    CHECK(!s.set_hero_speed_pct(9999, 50));
    // Walking forward for a second, at full speed and at 50%.
    auto walked = [&](int pct) {
        Sim t(arena());
        t.add_player(Faction::Sparta, "a", false);
        t.begin_match();
        const uint32_t hid = t.heroes().begin()->first;
        t.set_hero_speed_pct(hid, pct);
        const Vec2 from = t.heroes().begin()->second.pos;
        for (int i = 0; i < 90; ++i) {
            HeroInput in;
            in.move_y = 127;
            in.seq = uint32_t(i + 1);
            t.set_hero_input(0, in);
            t.tick();
        }
        return distance(from, t.heroes().begin()->second.pos);
    };
    const float full = walked(100), half = walked(50);
    CHECK(full > 1.0f);
    CHECK(half < full * 0.7f && half > full * 0.3f);
}

TEST(sim_theban_can_raise_a_third_field_but_only_near_their_own_and_within_means) {
    Sim s(arena());
    s.add_player(Faction::Sparta, "a", false);
    uint8_t th = s.add_player(Faction::Thebes, "b", false);
    s.begin_match();
    Vec2 own;
    for (auto& [id, b] : s.buildings()) if (b.kind == BuildingKind::ToothField) own = b.pos;
    Command c;
    c.type = Command::Type::Build;
    c.target = s.map().start("sparta");  // far from anything of theirs
    CHECK(s.command(th, c) == CommandResult::Invalid);
    c.target = s.map().nearest_walkable(own + Vec2{9, 8});
    CHECK(s.command(th, c) == CommandResult::Ok);
    CHECK_EQ(s.buildings().size(), size_t(5));
    CHECK(s.player(th)->bronze < 20.0);  // 100 start, 90 spent, plus a tick of income
    // it cannot sow until it is raised
    uint32_t fresh = 0;
    for (auto& [id, b] : s.buildings()) if (b.build_left > 0) fresh = id;
    Command sow;
    sow.type = Command::Type::Sow;
    sow.building = fresh;
    sow.kind = UnitKind::Runner;
    CHECK(s.command(th, sow) == CommandResult::Invalid);
    run(s, 11);
    CHECK(s.command(th, sow) == CommandResult::Invalid);  // nobody is building it
    Command send;
    send.type = Command::Type::Move;
    send.units = {s.spawn_unit(th, UnitKind::Worker, own)};
    send.target = s.buildings().at(fresh).pos;
    CHECK(s.command(th, send) == CommandResult::Ok);
    run(s, 16);
    CHECK(s.command(th, sow) != CommandResult::Invalid);
    for (const auto& [id, u] : s.units()) CHECK(u.job == 0);  // the builder waits for its next order
    // two more fields reach the cap of four; a fifth is refused
    const_cast<Player*>(s.player(th))->bronze = 1000;
    Command more;
    more.type = Command::Type::Build;
    int ok = 0;
    for (float dx : {-9.0f, 9.0f, 18.0f, -18.0f}) {
        more.target = s.map().nearest_walkable(own + Vec2{dx, -8});
        ok += s.command(th, more) == CommandResult::Ok;
    }
    CHECK_EQ(ok, 1);
}

TEST(sim_mines_are_claimed_by_units_and_raided_by_the_hero) {
    Sim s(arena());
    uint8_t sp = s.add_player(Faction::Sparta, "a", false);
    uint8_t th = s.add_player(Faction::Thebes, "b", false);
    s.begin_match();
    const float base = s.bronze_income();
    auto owned_by_thebes = [&] { int n = 0; for (auto& [id, m] : s.nodes()) n += m.owner == Faction::Thebes; return n; };
    CHECK_EQ(owned_by_thebes(), 2);  // only the mines on their own half start theirs
    // a Theban unit standing alone at a far mine claims it after a few seconds
    Command sow;
    sow.type = Command::Type::Sow;
    sow.building = s.buildings().begin()->first;
    sow.kind = UnitKind::Runner;
    CHECK(s.command(th, sow) == CommandResult::Ok);
    run(s, 2.0);
    CHECK_EQ(s.units().size(), size_t(1));
    const Node* far_mine = nullptr;
    for (auto& [id, m] : s.nodes()) if (m.owner != Faction::Thebes) far_mine = &m;
    CHECK(far_mine != nullptr);
    Unit& u = const_cast<Unit&>(s.units().begin()->second);
    u.pos = far_mine->pos;
    u.order = Unit::Order::Idle;
    run(s, 7.0);
    CHECK_EQ(owned_by_thebes(), 3);
    CHECK(s.bronze_income() == base);  // owning a mine pays nothing by itself: it needs workers
    // the hero alone at a Theban mine strips it, and Sparta scores
    Node* mine = nullptr;
    for (auto& [id, m] : const_cast<std::map<uint32_t, Node>&>(s.nodes())) if (m.owner == Faction::Thebes && distance(m.pos, far_mine->pos) > 1) mine = &m;
    CHECK(mine != nullptr);
    const_cast<Unit&>(s.units().begin()->second).pos = {1, 1};  // out of the way
    for (auto& [id, b] : const_cast<std::map<uint32_t, Building>&>(s.buildings())) if (b.kind == BuildingKind::Tower) b.hp = 0;  // the village towers would shoot the hero first
    const_cast<Hero&>(s.heroes().begin()->second).pos = mine->pos;
    const int kleos = s.kleos(Faction::Sparta);
    (void)sp;
    run(s, 5.0);
    CHECK_EQ(mine->owner == Faction::Thebes, false);
    CHECK(s.kleos(Faction::Sparta) > kleos);
}

TEST(sim_theban_population_is_capped_and_visible) {
    Sim s(arena());
    s.add_player(Faction::Sparta, "a", false);
    uint8_t th = s.add_player(Faction::Thebes, "b", false);
    s.begin_match();
    CHECK(s.population_cap() > 0);
    // Fill with queued runners across fields (Bronze is topped up so only the cap can refuse).
    size_t accepted = 0;
    CommandResult last = CommandResult::Ok;
    for (int round = 0; round < 400 && last != CommandResult::PopulationCap; ++round) {
        const_cast<Player*>(s.player(th))->bronze = 10000;
        for (const auto& [id, b] : s.buildings()) {
            if (b.kind != BuildingKind::ToothField) continue;
            Command c;
            c.type = Command::Type::Sow;
            c.building = id;
            c.kind = UnitKind::Runner;
            last = s.command(th, c);
            accepted += last == CommandResult::Ok;
            if (last == CommandResult::PopulationCap) break;
        }
        run(s, 1.5);
    }
    CHECK(last == CommandResult::PopulationCap);
    CHECK_EQ(accepted, s.population_cap());
    CHECK_EQ(s.population(th), s.population_cap());
    // Losing units frees room again.
    uint32_t victim = s.units().begin()->first;
    const_cast<Unit&>(s.units().at(victim)).hp = 0;
    s.tick();
    CHECK(s.population(th) < s.population_cap());
}

TEST(sim_hero_kill_reward_shrinks_and_respawn_is_protected) {
    Sim s(arena());
    s.add_player(Faction::Sparta, "a", false);
    s.add_player(Faction::Thebes, "b", false);
    s.begin_match();
    Hero& h = const_cast<Hero&>(s.heroes().begin()->second);
    int previous = 1000, first = 0, last = 0;
    for (int death = 0; death < 8; ++death) {
        const int before = s.kleos(Faction::Thebes);
        s.damage_hero_for_tests(h.id, 1000);
        const int reward = s.kleos(Faction::Thebes) - before;
        CHECK(reward <= previous);
        CHECK(reward >= 1);
        if (death == 0) first = reward;
        last = reward;
        previous = reward;
        CHECK(!h.alive);
        for (int i = 0; i < 60 * 13 && !h.alive; ++i) s.tick();
        CHECK(h.alive);
        CHECK(h.shield > 0);  // protected right after respawning
        const int hp = h.hp;
        s.damage_hero_for_tests(h.id, 50);
        CHECK_EQ(h.hp, hp);  // and the protection really absorbs damage
        run(s, 3.5);          // it wears off
        CHECK(h.shield <= 0);
    }
    CHECK(first > last);  // later deaths are worth less
}

TEST(sim_a_fallen_spartan_stands_up_where_he_chose_and_never_in_a_camp) {
    std::string err;
    auto m = GameMap::load_file(std::string(GORGO_MAPS_DIR) + "/proto0.json", &err);
    if (!m) gorgo::test::fail(__FILE__, __LINE__, "cannot load proto0: " + err);
    auto map = std::make_shared<const GameMap>(std::move(*m));
    Sim s(map);
    const uint8_t sp = s.add_player(Faction::Sparta, "a", false);
    const uint8_t th = s.add_player(Faction::Thebes, "b", false);
    s.begin_match();
    Hero& h = const_cast<Hero&>(s.heroes().begin()->second);
    const auto die = [&](int place) {
        h.shield = 0;
        s.damage_hero_for_tests(h.id, 1000);
        CHECK(!h.alive);
        if (place) {
            Command c;
            c.type = Command::Type::Buy;
            c.building = kSpawnItemBase + uint32_t(place - 1);
            CHECK(s.command(sp, c) == CommandResult::Ok);
        }
        for (int i = 0; i < 60 * 13 && !h.alive; ++i) s.tick();
        CHECK(h.alive);
        CHECK(map->walkable(h.pos) && !map->in_solid(h.pos));
    };
    die(2);
    CHECK(distance(h.pos, s.port().pos) < 40.0f);
    die(3);
    CHECK(distance(h.pos, s.shop().pos) < 40.0f);
    die(4);
    const float edge = std::min({h.pos.x, h.pos.y, map->world_width() - h.pos.x, map->world_height() - h.pos.y});
    CHECK(edge < 60.0f);
    die(0);  // nothing chosen and nobody about: home
    const Vec2 home = map->start("sparta");
    CHECK(distance(h.pos, home) < 20.0f);
    // an army camps his home: it is marked, and left alone he stands up somewhere clear of it
    for (int i = 0; i < 5; ++i) s.spawn_unit(th, UnitKind::Runner, home + Vec2{float(i) * 3.0f - 6.0f, 0});
    CHECK(s.spawn_danger(sp) & 1);
    die(0);
    for (const auto& [id, u] : s.units()) CHECK(u.hp <= 0 || distance(u.pos, h.pos) >= 30.0f);
    die(1);  // and even home, if he insists, is on clear ground near it
    for (const auto& [id, u] : s.units()) CHECK(u.hp <= 0 || distance(u.pos, h.pos) >= 20.0f);
    // choosing is only for the fallen
    Command c;
    c.type = Command::Type::Buy;
    c.building = kSpawnItemBase;
    CHECK(s.command(sp, c) == CommandResult::Invalid);
}

TEST(sim_every_place_to_stand_up_is_open_ground_on_fresh_maps_too) {
    for (uint32_t seed = 1; seed <= 8; ++seed) {
        auto m = generate_map(seed);
        if (!m) continue;
        auto map = std::make_shared<const GameMap>(std::move(*m));
        Sim s(map);
        const uint8_t sp = s.add_player(Faction::Sparta, "a", false);
        s.add_player(Faction::Thebes, "b", false);
        s.begin_match();
        Hero& h = const_cast<Hero&>(s.heroes().begin()->second);
        for (int place = 0; place <= kSpawnPlaces; ++place) {
            h.shield = 0;
            s.damage_hero_for_tests(h.id, 1000);
            if (place) {
                Command c;
                c.type = Command::Type::Buy;
                c.building = kSpawnItemBase + uint32_t(place - 1);
                CHECK(s.command(sp, c) == CommandResult::Ok);
            }
            for (int i = 0; i < 60 * 13 && !h.alive; ++i) s.tick();
            CHECK(h.alive);
            CHECK(map->walkable(h.pos) && !map->in_solid(h.pos));
            CHECK(!map->find_path(h.pos, map->nearest_walkable(map->start("sparta"))).empty() || distance(h.pos, map->start("sparta")) < 20.0f);
        }
    }
}

// A crowd ordered through the chokepoint must all arrive and finish its order. Before the fix units
// that could not get within 1.5 m of a crowded goal (or whose goal was a wall) kept their order forever.
// `shift` nudges where the crowd starts: at 0.104 two Brutes once met on a corner of the route and gave up there.
static void crowd_through_the_chokepoint(float shift) {
    std::string err;
    auto m = GameMap::load_file(std::string(GORGO_MAPS_DIR) + "/proto0.json", &err);
    if (!m) gorgo::test::fail(__FILE__, __LINE__, "cannot load proto0: " + err);
    auto map = std::make_shared<const GameMap>(std::move(*m));
    Sim s(map);
    uint8_t th = s.add_player(Faction::Thebes, "t", false);
    s.begin_match();
    const Vec2 start = map->start("thebes");
    const UnitKind kinds[] = {UnitKind::Runner, UnitKind::Shieldwall, UnitKind::Brute};
    Command c;
    c.type = Command::Type::Move;
    for (int i = 0; i < 60; ++i) {
        const Vec2 p = start + Vec2{float(i % 10) * 1.6f - 8.0f, float(i / 10) * 1.6f + 6.0f + shift};
        c.units.push_back(s.spawn_unit(th, kinds[i % 3], p));
    }
    // across the chokepoint, on the Spartan side of the ridge
    const Vec2 choke = map->tile_center(map->features_of("chokepoint")[0]->tx, map->features_of("chokepoint")[0]->ty);
    c.target = choke;
    CHECK(s.command(th, c) == CommandResult::Ok);

    std::map<uint32_t, int> still;  // consecutive ticks without moving while the order is open
    int worst_still = 0;
    double all_idle_at = -1;
    for (int t = 0; t < 150 * 60; ++t) {
        s.tick();
        bool open = false;
        for (const auto& [id, u] : s.units()) {
            const bool want = u.order == Unit::Order::Move;
            open |= want;
            int& n = still[id];
            n = (want && !u.moving) ? n + 1 : 0;
            worst_still = std::max(worst_still, n);
        }
        if (!open && all_idle_at < 0) {
            all_idle_at = double(t) / 60.0;
            break;
        }
    }
    CHECK(all_idle_at > 0 && all_idle_at < 130);  // every order finished, and not slowly (the group goes at its slowest one's pace)
    CHECK(worst_still < 3 * 60);            // nobody stood with an open order for 3 s or more
    for (uint32_t id : c.units) {
        const Unit& u = s.units().at(id);
        CHECK(distance(u.pos, c.target) <= 12.0f);  // all of them got there
    }
    std::printf("      crowd of 60 finished in %.0f s, longest idle wait with an open order %.1f s\n", all_idle_at, double(worst_still) / 60.0);
}

TEST(sim_a_crowd_ordered_through_the_chokepoint_arrives_and_nobody_is_stuck) {
    crowd_through_the_chokepoint(0.0f);
    crowd_through_the_chokepoint(0.104f);
}

TEST(sim_a_move_order_into_a_wall_ends_at_the_nearest_ground) {
    std::string err;
    auto m = GameMap::load_file(std::string(GORGO_MAPS_DIR) + "/proto0.json", &err);
    if (!m) gorgo::test::fail(__FILE__, __LINE__, "cannot load proto0: " + err);
    auto map = std::make_shared<const GameMap>(std::move(*m));
    Sim s(map);
    uint8_t th = s.add_player(Faction::Thebes, "t", false);
    s.begin_match();
    // find a blocked tile near the middle of the map to aim at
    Vec2 wall{};
    bool found = false;
    for (int ty = 20; ty < 44 && !found; ++ty)
        for (int tx = 4; tx < 60 && !found; ++tx)
            if (!map->walkable_tile(tx, ty)) wall = map->tile_center(tx, ty), found = true;
    CHECK(found);
    const uint32_t id = s.spawn_unit(th, UnitKind::Runner, map->start("thebes") + Vec2{0, 8.0f});
    Command c;
    c.type = Command::Type::AttackMove;
    c.units = {id};
    c.target = wall;
    CHECK(s.command(th, c) == CommandResult::Ok);
    for (int t = 0; t < 60 * 60 && s.units().at(id).order != Unit::Order::Idle; ++t) s.tick();
    CHECK(s.units().at(id).order == Unit::Order::Idle);
    CHECK(distance(s.units().at(id).pos, wall) < 12.0f);
}

// ---- balance round 5: the hero outruns everything, shields have counterplay ----------------------------

namespace {
// A wide open field: 200 x 16 tiles of 4 m (800 m x 64 m), Spartan start at the west end.
std::shared_ptr<const GameMap> open_field() {
    std::string terrain, regions;
    for (int y = 0; y < 16; ++y) {
        terrain += std::string(200, 'G') + (y < 15 ? "\n" : "");
        regions += std::string(200, 'w') + (y < 15 ? "\n" : "");
    }
    auto rows = [](const std::string& s) {
        std::string out = "[";
        size_t from = 0;
        bool first = true;
        while (from <= s.size()) {
            size_t to = s.find('\n', from);
            if (to == std::string::npos) to = s.size();
            out += (first ? "\"" : ",\"") + s.substr(from, to - from) + "\"";
            first = false;
            from = to + 1;
        }
        return out + "]";
    };
    const std::string json = R"({"format":1,"name":"open_field","seed":1,"tile_size_m":4,"width":200,"height":16,"terrain":)" + rows(terrain) +
                             R"(,"legend":{"G":{"name":"grass","walkable":true,"cover":0}},"regions":)" + rows(regions) +
                             R"(,"region_info":{"w":{"name":"Field","kind":"wilds"}},"starts":{"sparta":[4,8],"thebes":[195,8]},"features":[]})";
    std::string err;
    auto m = GameMap::parse_text(json, &err);
    if (!m) gorgo::test::fail(__FILE__, __LINE__, "cannot build the open field: " + err);
    return std::make_shared<const GameMap>(std::move(*m));
}
}  // namespace

TEST(sim_the_hero_is_faster_than_every_unit_kind) {
    HeroBody body;
    body.pos = {10, 32};
    HeroInput in;
    in.move_y = 127;
    const auto map = open_field();
    float travelled = 0;
    for (int i = 0; i < 60; ++i) {
        const Vec2 before = body.pos;
        hero_step(*map, body, in, 1.0f / 60.0f);
        travelled += distance(before, body.pos);
    }
    for (UnitKind k : {UnitKind::Runner, UnitKind::Shieldwall, UnitKind::Brute}) CHECK(travelled > stats_of(k).speed * 1.1f);
}

TEST(sim_a_hero_walking_away_cannot_be_caught_by_any_single_unit) {
    for (UnitKind kind : {UnitKind::Runner, UnitKind::Shieldwall, UnitKind::Brute}) {
        SimConfig cfg;
        cfg.objectives.beast_count = 0;  // only the unit may touch him
        Sim s(open_field(), cfg);
        const uint8_t sp = s.add_player(Faction::Sparta, "s", false);
        const uint8_t th = s.add_player(Faction::Thebes, "t", false);
        s.begin_match();
        const Hero& hero = s.heroes().begin()->second;
        // a unit right behind the hero, which starts running along +x (yaw 0) at the same moment
        const uint32_t id = s.spawn_unit(th, kind, hero.pos - Vec2{2.5f, 0});
        HeroInput in;
        in.move_y = 127;
        float start_gap = -1, end_gap = 0;
        for (int t = 0; t < 10 * 60; ++t) {
            in.seq = uint32_t(t + 1);
            s.set_hero_input(sp, in);
            s.tick();
            auto u = s.units().find(id);
            CHECK(u != s.units().end());
            const float gap = distance(u->second.pos, s.heroes().begin()->second.pos);
            if (start_gap < 0) start_gap = gap;
            end_gap = gap;
            CHECK_EQ(s.heroes().begin()->second.hp, 100);  // never even touched
        }
        CHECK(end_gap > start_gap + 1.0f);  // the gap only grew
        CHECK_EQ(int(s.heroes().begin()->second.alive), 1);
    }
}

TEST(sim_a_lone_shieldwall_falls_only_once_it_is_bashed) {
    auto kill_time = [](const char* style) {
        Sim s(open_field());
        const uint8_t sp = s.add_player(Faction::Sparta, "s", false);
        const uint8_t th = s.add_player(Faction::Thebes, "t", false);
        s.begin_match();
        const Hero& hero = s.heroes().begin()->second;
        const uint32_t id = s.spawn_unit(th, UnitKind::Shieldwall, hero.pos + Vec2{14, 0});
        // the shieldwall faces the hero (shield toward the javelin) and stays put
        Unit& u = const_cast<Unit&>(s.units().at(id));
        u.heading = 3.14159265f;
        u.order = Unit::Order::Idle;
        double t = 0;
        const std::string mode = style;
        HeroInput in;
        in.yaw = 0;
        for (int i = 0; i < 40 * 60 && s.units().count(id); ++i, t += 1.0 / 60.0) {
            Unit* up = const_cast<Unit*>(&s.units().at(id));
            up->order = Unit::Order::Idle;  // a lone, unmoving target
            if (up->stun <= 0) up->heading = 3.14159265f;
            in.buttons = kBtnFire;
            in.move_y = mode == "bash" && distance(up->pos, s.heroes().begin()->second.pos) > 2.5f ? int8_t(127) : int8_t(0);
            if (mode == "bash" && up->shield_broken <= 0 && s.heroes().begin()->second.bash_cd <= 0 && distance(up->pos, s.heroes().begin()->second.pos) < 3.5f)
                in.buttons |= kBtnBash;
            s.set_hero_input(sp, in);
            s.tick();
        }
        return s.units().count(id) ? 99.0 : t;
    };
    CHECK(kill_time("throw") >= 40.0);  // javelins alone never get there
    CHECK(kill_time("bash") < 20.0);
}

TEST(sim_a_bash_stuns_an_athenian_pikeman_like_a_spearman) {
    Sim s(open_field());
    const uint8_t sp = s.add_player(Faction::Sparta, "s", false);
    const uint8_t th = s.add_player(Faction::Thebes, "t", false);
    s.begin_match();
    const Hero& hero = s.heroes().begin()->second;
    const uint32_t near = s.spawn_unit(th, UnitKind::Hoplite, hero.pos + Vec2{2.5f, 0});
    HeroInput in;
    in.buttons = kBtnBash;
    s.set_hero_input(sp, in);
    run(s, 0.6);
    CHECK(s.units().at(near).stun > 0);
}

TEST(sim_a_bash_breaks_the_shield_for_a_few_seconds) {
    Sim s(open_field());
    const uint8_t sp = s.add_player(Faction::Sparta, "s", false);
    const uint8_t th = s.add_player(Faction::Thebes, "t", false);
    s.begin_match();
    const Hero& hero = s.heroes().begin()->second;
    const uint32_t id = s.spawn_unit(th, UnitKind::Shieldwall, hero.pos + Vec2{2.5f, 0});
    Unit& u = const_cast<Unit&>(s.units().at(id));
    u.heading = 3.14159265f;
    u.order = Unit::Order::Idle;
    HeroInput in;
    in.buttons = kBtnBash;
    s.set_hero_input(sp, in);
    run(s, 0.6);
    CHECK(s.units().at(id).shield_broken > 0);
    CHECK(s.units().at(id).stun > 1.0f);                  // stunned ...
    CHECK(std::fabs(s.units().at(id).heading) < 0.1f);    // ... and turned round: its back is to the hero
    // while the shield is down a javelin does full damage
    Unit& u2 = const_cast<Unit&>(s.units().at(id));
    u2.order = Unit::Order::Idle;
    u2.pos = hero.pos + Vec2{10, 0};
    u2.heading = 3.14159265f;
    CHECK(!s.shielded(u2));
    u2.hp = 200;  // room for a full-strength throw
    in.buttons = kBtnFire;
    s.set_hero_input(sp, in);
    run(s, 0.4);
    CHECK(200 - s.units().at(id).hp >= 33);
    // ... and the shield comes back
    in.buttons = 0;
    s.set_hero_input(sp, in);
    run(s, 4.0);
    CHECK(s.units().at(id).shield_broken <= 0);
}

TEST(sim_a_ballista_outranges_the_spartan_and_shoots_him_from_beyond_his_throw) {
    Sim s(open_field());
    s.add_player(Faction::Sparta, "s", false);
    const uint8_t th = s.add_player(Faction::Thebes, "t", false);
    s.begin_match();  // (the line of fire runs clear of the camp round his start, which stops shots)
    const Hero& hero = s.heroes().begin()->second;
    s.teleport_hero(hero.id, {10.0f, 12.0f});
    const uint32_t id = s.spawn_unit(th, UnitKind::Ballista, Vec2{62.0f, 12.0f});  // 52 m off
    CHECK(distance(s.units().at(id).pos, hero.pos) > 45.0f);
    run(s, 4.0);  // past any protection after spawning
    const int hp = hero.hp;
    run(s, 6.0);
    CHECK(hero.hp < hp || !hero.alive);
    CHECK(distance(s.units().at(id).pos, Vec2{62.0f, 12.0f}) < 1.0f);  // it shot from where it stood
}

TEST(sim_a_group_sent_to_a_mine_sends_only_as_many_as_it_uses) {
    Sim s(arena());
    s.add_player(Faction::Sparta, "a", false);
    const uint8_t th = s.add_player(Faction::Thebes, "b", false);
    s.begin_match();
    const Node *mine = nullptr, *other = nullptr;
    for (auto& [id, m] : s.nodes())
        if (m.owner == Faction::Thebes) (mine ? other : mine) = &m;
    CHECK(other != nullptr);
    Command send;
    send.type = Command::Type::Move;
    for (int i = 0; i < 6; ++i) send.units.push_back(s.spawn_unit(th, UnitKind::Worker, mine->pos + Vec2{12.0f + float(i), 0.0f}));
    send.target = mine->pos;
    CHECK(s.command(th, send) == CommandResult::QueueFull);  // three go; the answer says the others found no room
    CHECK_EQ(s.hands_on(mine->id), 3);                        // counted while they are still walking there
    run(s, 20.0);
    CHECK_EQ(s.workers_at(*mine), 3);
    int idle = 0;
    for (uint32_t id : send.units) idle += s.units().at(id).job == 0;
    CHECK_EQ(idle, 3);
    Command rest = send;  // the mine is full: ordering only the others onto it moves nobody
    rest.units.clear();
    for (uint32_t id : send.units)
        if (s.units().at(id).job == 0) rest.units.push_back(id);
    CHECK(s.command(th, rest) == CommandResult::QueueFull);
    send.target = other->pos;  // the same six again: the three with nothing to do go, the miners stay
    CHECK(s.command(th, send) == CommandResult::QueueFull);
    run(s, 40.0);
    CHECK_EQ(s.workers_at(*mine), 3);
    CHECK_EQ(s.workers_at(*other), 3);
    // One at a time is no way round it: a Worker sent to a full mine stays at the job it had.
    Command one;
    one.type = Command::Type::Move;
    one.units = {send.units[0]};
    one.target = other->pos;
    const uint32_t before = s.units().at(send.units[0]).job;
    const Vec2 goal = s.units().at(send.units[0]).goal;
    CHECK(s.command(th, one) == CommandResult::QueueFull);
    CHECK_EQ(s.units().at(send.units[0]).job, before);
    CHECK(distance(s.units().at(send.units[0]).goal, goal) < 0.01f);
    // Nor is queuing it on Shift.
    one.building = 1;
    CHECK(s.command(th, one) == CommandResult::QueueFull);
    CHECK_EQ(s.hands_on(other->id), 3);
    // A dead Worker gives up the place, and the next one takes it.
    uint32_t dead = 0;
    for (uint32_t id : send.units)
        if (s.units().at(id).job == other->id) dead = id;
    s.damage_unit_for_tests(dead, 100000, 0);
    CHECK_EQ(s.hands_on(other->id), 2);
    one.building = 0;
    CHECK(s.command(th, one) == CommandResult::Ok);
    CHECK_EQ(s.units().at(send.units[0]).job, other->id);
    CHECK_EQ(s.hands_on(other->id), 3);
}

TEST(sim_a_builder_works_the_sawmill_it_built_or_moves_on_to_the_site_beside_it) {
    for (const BuildingKind kind : {BuildingKind::Sawmill, BuildingKind::ToothField}) {
        SimConfig cfg;
        cfg.economy.tiered = true;
        Sim s(arena(), cfg);
        s.add_player(Faction::Sparta, "a", false);
        const uint8_t th = s.add_player(Faction::Thebes, "b", false);
        s.begin_match();
        const_cast<Player*>(s.player(th))->bronze = 1000;
        const_cast<Player*>(s.player(th))->wood = 1000;
        const Vec2 near = s.map().nearest_walkable(s.buildings().begin()->second.pos + Vec2{0.0f, 8.0f});
        const uint32_t hand = s.spawn_unit_for_tests(th, UnitKind::Worker, near);
        const auto place = [&](BuildingKind k, Vec2 from) {
            Command c;
            c.type = Command::Type::Build;
            c.building = uint32_t(k);
            for (float r = 6.0f; r <= 14.0f; r += 2.0f)
                for (int a = 0; a < 12; ++a) {
                    c.target = from + Vec2{r * std::cos(float(a)), r * std::sin(float(a))};
                    if (s.command(th, c) != CommandResult::Ok) continue;
                    for (const auto& [id, b] : s.buildings())
                        if (b.owner == th && b.kind == k && distance(b.pos, c.target) < 1.0f) return id;
                }
            return uint32_t(0);
        };
        const uint32_t first = place(kind, near);
        CHECK(first != 0);
        const uint32_t second = place(kind == BuildingKind::Sawmill ? BuildingKind::ToothField : BuildingKind::Sawmill, s.buildings().at(first).pos);
        CHECK(second != 0);
        Command send;
        send.type = Command::Type::Move;
        send.units = {hand};
        send.target = s.buildings().at(first).pos;
        CHECK(s.command(th, send) == CommandResult::Ok);
        for (int i = 0; i < 120 && s.buildings().at(first).build_left > 0; ++i) run(s, 1);
        CHECK(s.buildings().at(first).build_left <= 0);
        CHECK_EQ(s.units().at(hand).job, kind == BuildingKind::Sawmill ? first : second);
    }
}

TEST(sim_a_worker_sent_anywhere_around_a_job_works_it_from_that_side) {
    Sim s(arena());
    s.add_player(Faction::Sparta, "a", false);
    const uint8_t th = s.add_player(Faction::Thebes, "b", false);
    s.begin_match();
    const Node& mine = s.nodes().begin()->second;
    const uint32_t hand = s.spawn_unit_for_tests(th, UnitKind::Worker, s.map().nearest_walkable(mine.pos + Vec2{0.0f, 12.0f}));
    Command send;
    send.type = Command::Type::Move;
    send.units = {hand};
    int tried = 0;
    for (const Vec2 side : {Vec2{1, 0}, Vec2{-1, 0}, Vec2{0, 1}, Vec2{0, -1}}) {
        send.target = mine.pos + side * 7.5f;  // well out from the mine, but close enough to work it
        if (!s.map().walkable(send.target)) continue;
        ++tried;
        CHECK(s.command(th, send) == CommandResult::Ok);
        CHECK_EQ(s.units().at(hand).job, mine.id);
        run(s, 30);
        CHECK_EQ(s.workers_at(mine), 1);
        CHECK(distance(s.units().at(hand).pos, mine.pos + side * 6.5f) < 3.0f);  // where it was sent, not a set spot
    }
    CHECK(tried >= 2);
    send.target = mine.pos + Vec2{9.0f, 0.0f};  // beyond reach: it only walks there
    CHECK(s.command(th, send) == CommandResult::Ok);
    CHECK_EQ(s.units().at(hand).job, 0u);
}

TEST(sim_workers_mine_bronze_only_where_they_are_sent_three_per_mine) {
    SimConfig quiet;
    quiet.world_events.enabled = false;
    Sim s(arena(), quiet);
    s.add_player(Faction::Sparta, "a", false);
    const uint8_t th = s.add_player(Faction::Thebes, "b", false);
    s.begin_match();
    const float base = s.bronze_income();
    CHECK(base < 2.5f);  // a trickle, not an economy
    const Node* mine = nullptr;
    for (auto& [id, m] : s.nodes()) if (m.owner == Faction::Thebes) mine = &m;
    CHECK(mine != nullptr);
    const_cast<Player*>(s.player(th))->bronze = 1000;
    Command sow;
    sow.type = Command::Type::Sow;
    sow.building = s.buildings().begin()->first;
    sow.kind = UnitKind::Worker;
    for (int i = 0; i < 5; ++i) {
        CHECK(s.command(th, sow) == CommandResult::Ok);
        run(s, 2.0);
    }
    CHECK_EQ(s.population(th), 5);
    // new workers wait for an order
    run(s, 40.0);
    CHECK(std::abs(s.bronze_income() - base) < 0.01f);
    std::vector<uint32_t> hands;
    for (const auto& [id, u] : s.units()) hands.push_back(id);
    const Node* other = nullptr;
    for (auto& [id, m] : s.nodes()) if (m.owner == Faction::Thebes && &m != mine) other = &m;
    CHECK(other != nullptr);
    Command send;
    send.type = Command::Type::Move;
    send.units = {hands.begin(), hands.begin() + 3};
    send.target = mine->pos;
    CHECK(s.command(th, send) == CommandResult::Ok);
    send.units = {hands.begin() + 3, hands.end()};
    send.target = other->pos;
    CHECK(s.command(th, send) == CommandResult::Ok);
    run(s, 40.0);
    CHECK(s.workers_at(*mine) == 3);
    Command halt;
    halt.type = Command::Type::Stop;
    halt.units = {hands[0]};
    CHECK(s.command(th, halt) == CommandResult::Ok);
    CHECK(s.workers_at(*mine) == 2);  // told to stop, it is off the job though it stands there
    send.units = {hands[0]};
    send.target = mine->pos;
    CHECK(s.command(th, send) == CommandResult::Ok);
    run(s, 8.0);
    // each mine pays for its first three workers only
    int at_mines = 0;
    for (auto& [id, m] : s.nodes()) if (m.owner == Faction::Thebes) at_mines += std::min(s.workers_at(m), 3);
    CHECK_EQ(at_mines, 5);
    CHECK(std::abs(s.bronze_income() - (base + 7.5f)) < 0.01f);
    // workers cannot fight and a hero kills them
    for (const auto& [id, u] : s.units()) CHECK_EQ(stats_of(u.kind).damage, 0);
    // a fourth worker at a full mine adds nothing
    Unit& extra = const_cast<Unit&>(s.units().begin()->second);
    extra.pos = mine->pos;
    CHECK(s.bronze_income() <= base + 7.5f + 0.01f);
}

TEST(sim_village_towers_shoot_a_hero_in_range_and_can_be_destroyed) {
    Sim s(arena());
    s.add_player(Faction::Sparta, "a", false);
    s.add_player(Faction::Thebes, "b", false);
    s.begin_match();
    std::vector<uint32_t> towers;
    for (auto& [id, b] : s.buildings()) if (b.kind == BuildingKind::Tower) towers.push_back(id);
    CHECK_EQ(towers.size(), size_t(2));
    const Building& t = s.buildings().at(towers[0]);
    Hero& h = const_cast<Hero&>(s.heroes().begin()->second);
    // far away: untouched
    h.pos = s.map().start("sparta");
    const int full = h.hp;
    run(s, 4.0);
    CHECK_EQ(h.hp, full);
    // beside the tower: hurt
    h.pos = s.map().nearest_walkable(t.pos + Vec2{6, 0});
    run(s, 3.0);
    CHECK(h.hp < full || !h.alive);
    CHECK_EQ(t.hp, 600);
}

TEST(sim_tower_bolts_find_a_hero_who_runs_in_a_straight_line) {
    Sim s(arena());
    const uint8_t sp = s.add_player(Faction::Sparta, "a", false);
    s.add_player(Faction::Thebes, "b", false);
    s.begin_match();
    Building* t = nullptr;
    for (auto& [id, b] : const_cast<std::map<uint32_t, Building>&>(s.buildings()))
        if (b.kind == BuildingKind::Tower) { if (t) t->hp = 0; t = &b; }  // one tower, so it is its aim that counts
    Hero& h = const_cast<Hero&>(s.heroes().begin()->second);
    h.pos = s.map().nearest_walkable(t->pos + Vec2{22, -18});
    const int full = h.hp;
    HeroInput in;
    in.yaw = 16384;  // past the tower, along +y
    in.move_y = 127;
    const Vec2 from = h.pos;
    for (int i = 0; i < 180 && h.alive; ++i) in.seq = uint32_t(i + 1), s.set_hero_input(sp, in), s.tick();
    CHECK(distance(h.pos, from) > 20.0f);
    CHECK(h.hp < full || !h.alive);
}

TEST(sim_a_tower_shoots_faster_the_longer_it_sees_a_hero_and_cools_off) {
    Sim s(arena());
    s.add_player(Faction::Sparta, "a", false);
    s.add_player(Faction::Thebes, "b", false);
    s.begin_match();
    const Building* t = nullptr;
    for (auto& [id, b] : s.buildings()) if (b.kind == BuildingKind::Tower) t = &b;
    Hero& h = const_cast<Hero&>(s.heroes().begin()->second);
    h.pos = s.map().nearest_walkable(t->pos + Vec2{10, 0});
    h.hp = 1000000;
    run(s, 8.0);
    const TowerConfig& c = s.config().tower;
    CHECK_EQ(t->heat, c.heat_max);
    CHECK(t->kleos_in <= c.period_min * (1.0f + c.jitter));
    h.pos = s.map().start("sparta");
    run(s, 4.0);
    CHECK_EQ(t->heat, 0);
}

TEST(sim_a_full_health_hero_survives_the_first_tower_bolt) {
    Sim s(arena());
    s.add_player(Faction::Sparta, "a", false);
    s.add_player(Faction::Thebes, "b", false);
    s.begin_match();
    Building* t = nullptr;
    for (auto& [id, b] : const_cast<std::map<uint32_t, Building>&>(s.buildings()))
        if (b.kind == BuildingKind::Tower) { if (t) t->hp = 0; t = &b; }
    Hero& h = const_cast<Hero&>(s.heroes().begin()->second);
    h.pos = s.map().nearest_walkable(t->pos + Vec2{10, 0});
    const int full = h.hp;
    for (int i = 0; i < 120 && h.hp == full; ++i) s.tick();  // the build-up: the worst bolt there is
    CHECK(h.alive);
    CHECK_EQ(h.hp, full - s.config().tower.damage_early_hero);
}

TEST(sim_two_towers_do_not_open_fire_on_a_hero_as_one) {
    Sim s(arena());
    s.add_player(Faction::Sparta, "a", false);
    s.add_player(Faction::Thebes, "b", false);
    s.begin_match();
    std::vector<const Building*> t;
    for (auto& [id, b] : s.buildings()) if (b.kind == BuildingKind::Tower) t.push_back(&b);
    CHECK_EQ(t.size(), size_t(2));
    Hero& h = const_cast<Hero&>(s.heroes().begin()->second);
    h.pos = s.map().nearest_walkable((t[0]->pos + t[1]->pos) * 0.5f);  // the same way from both
    const int full = h.hp;
    for (int i = 0; i < 180 && h.hp == full; ++i) s.tick();
    CHECK(h.alive);
    CHECK_EQ(h.hp, full - s.config().tower.damage_early_hero);
}

TEST(sim_towers_kill_a_hero_quickly_near_the_village) {
    Sim s(arena());
    s.add_player(Faction::Sparta, "a", false);
    s.add_player(Faction::Thebes, "b", false);
    s.begin_match();
    const Building* t = nullptr;
    for (auto& [id, b] : s.buildings()) if (b.kind == BuildingKind::Tower) t = &b;
    Hero& h = const_cast<Hero&>(s.heroes().begin()->second);
    h.pos = s.map().nearest_walkable(t->pos + Vec2{10, 0});
    const int deaths0 = h.deaths;
    run(s, 4.0);
    CHECK(h.deaths > deaths0 || !h.alive || h.hp < 100);
}

TEST(map_solid_things_stop_walkers_but_never_trap_them) {
    std::string err;
    auto m = GameMap::load_file(std::string(GORGO_MAPS_DIR) + "/proto0.json", &err);
    if (!m) gorgo::test::fail(__FILE__, __LINE__, "cannot load proto0: " + err);
    CHECK(m->solid_count() > 500);
    // Every walk along a path arrives: 400 walks between tiles picked by a fixed sequence.
    uint32_t seed = 7;
    const auto pick = [&] {
        for (;;) {
            seed = seed * 1103515245u + 12345u;
            const int tx = int((seed >> 8) % uint32_t(m->width()));
            seed = seed * 1103515245u + 12345u;
            const int ty = int((seed >> 8) % uint32_t(m->height()));
            if (m->walkable_tile(tx, ty)) return m->tile_center(tx, ty);
        }
    };
    int stuck = 0, walks = 0;
    for (int i = 0; i < 400; ++i) {
        Vec2 p = pick();
        const Vec2 to = pick();
        const auto path = m->find_path(p, to);
        if (path.empty()) continue;
        ++walks;
        for (const Vec2 w : path) {
            for (int k = 0; k < 6000 && distance(p, w) > 1.2f; ++k) p = m->move_and_slide(p, normalized(w - p) * 0.2f, 0.6f);
            if (distance(p, w) > 1.2f) break;
        }
        stuck += distance(p, path.back()) > 1.5f;
    }
    CHECK(walks > 200);
    CHECK_EQ(stuck, 0);
}

TEST(map_buildings_block_walkers_and_paths_go_round) {
    std::string err;
    auto m = GameMap::load_file(std::string(GORGO_MAPS_DIR) + "/proto0.json", &err);
    if (!m) gorgo::test::fail(__FILE__, __LINE__, "cannot load proto0: " + err);
    // No tree stands on a Labyrinth door.
    for (const Vec2 gate : default_maze_gates(*m, 6)) CHECK(distance(m->push_out(gate, 5.0f), gate) < 0.01f);
    const Vec2 from = m->start("thebes");
    const Vec2 wall = from + Vec2{0, -16.0f}, to = from + Vec2{0, -32.0f};
    m->set_blocks({{wall, {3.0f, 3.0f}}});
    Vec2 p = from;
    for (const Vec2 w : m->find_path(from, to))
        for (int k = 0; k < 2000 && distance(p, w) > 1.2f; ++k) {
            p = m->move_and_slide(p, normalized(w - p) * 0.2f, 0.6f);
            CHECK(std::fabs(p.x - wall.x) >= 3.55f || std::fabs(p.y - wall.y) >= 3.55f);
        }
    CHECK(distance(p, to) < 1.5f);
}

TEST(sim_a_builder_takes_up_queued_sites_one_after_another) {
    Sim s(arena());
    s.add_player(Faction::Sparta, "a", false);
    const uint8_t th = s.add_player(Faction::Thebes, "b", false);
    s.begin_match();
    Vec2 own;
    for (auto& [id, b] : s.buildings()) if (b.kind == BuildingKind::ToothField) own = b.pos;
    const_cast<Player*>(s.player(th))->bronze = 1000;
    const uint32_t hand = s.spawn_unit(th, UnitKind::Worker, own);
    std::vector<uint32_t> sites;
    for (Vec2 off : {Vec2{9, 8}, Vec2{9, -8}}) {
        Command build;
        build.type = Command::Type::Build;
        build.target = s.map().nearest_walkable(own + off);
        CHECK(s.command(th, build) == CommandResult::Ok);
        uint32_t newest = 0;
        for (const auto& [id, b] : s.buildings()) if (b.build_left > 0) newest = std::max(newest, id);
        sites.push_back(newest);
    }
    Command send;
    send.type = Command::Type::Move;
    send.units = {hand};
    send.target = s.buildings().at(sites[0]).pos;
    CHECK(s.command(th, send) == CommandResult::Ok);
    send.target = s.buildings().at(sites[1]).pos;
    send.building = 1;  // Shift: after this one
    CHECK(s.command(th, send) == CommandResult::Ok);
    CHECK(s.units().at(hand).job == sites[0]);  // it has not left the first
    run(s, 60);
    CHECK(s.buildings().at(sites[0]).build_left <= 0);
    CHECK(s.buildings().at(sites[1]).build_left <= 0);
    CHECK(s.units().at(hand).job == 0);  // both done: it waits
    CHECK(s.units().at(hand).next_jobs.empty());
}

TEST(sim_a_bash_dashes_in_the_air_and_not_on_the_ground) {
    const auto map = open_field();
    const float dt = 1.0f / 60.0f;
    // how far a hero gets in half a second, pressing jump and bash on the given ticks (-1: never)
    auto travel = [&](int jump_at, int bash_at) {
        HeroBody b;
        b.pos = map->start("sparta");
        b.z = map->ground_height(b.pos);
        const Vec2 from = b.pos;
        for (int t = 0; t < 30; ++t) {
            HeroInput in;
            in.buttons = uint8_t((t == jump_at ? kBtnJump : 0) | (t == bash_at ? kBtnBash : 0));
            hero_step(*map, b, in, dt);
        }
        return distance(from, b.pos);
    };
    CHECK(travel(-1, 2) < 0.05f);          // on the ground: the ram only
    CHECK(travel(2, 12) > 3.0f);           // in mid-air
    CHECK(travel(5, 5) > 3.0f);            // both keys at once
    CHECK(travel(8, 5) > 3.0f);            // bash a moment before the jump
    CHECK(travel(25, 2) < 0.05f);          // long before it: that was a ground bash
}

TEST(sim_more_builders_on_a_site_raise_it_faster) {
    const auto seconds = [](int hands) {
        SimConfig cfg;
        cfg.world_events.enabled = false;
        Sim s(arena(), cfg);
        s.add_player(Faction::Sparta, "a", false);
        const uint8_t th = s.add_player(Faction::Thebes, "b", false);
        s.begin_match();
        const_cast<Player*>(s.player(th))->bronze = 1000;
        const_cast<Player*>(s.player(th))->wood = 1000;
        const Vec2 near = s.map().nearest_walkable(s.buildings().begin()->second.pos + Vec2{0.0f, 8.0f});
        Command build;
        build.type = Command::Type::Build;
        build.building = uint32_t(BuildingKind::ToothField);
        uint32_t site = 0;
        for (float r = 6.0f; r <= 14.0f && !site; r += 2.0f)
            for (int a = 0; a < 12 && !site; ++a) {
                build.target = near + Vec2{r * std::cos(float(a)), r * std::sin(float(a))};
                if (s.command(th, build) != CommandResult::Ok) continue;
                for (const auto& [id, b] : s.buildings())
                    if (b.owner == th && distance(b.pos, build.target) < 1.0f) site = id;
            }
        CHECK(site != 0);
        Command send;
        send.type = Command::Type::Move;
        send.target = s.buildings().at(site).pos;
        for (int i = 0; i < hands; ++i) send.units.push_back(s.spawn_unit_for_tests(th, UnitKind::Worker, s.map().nearest_walkable(send.target + Vec2{float(i % 3) - 1.0f, 3.0f})));
        CHECK(s.command(th, send) == CommandResult::Ok);
        const float before = s.buildings().at(site).build_left;
        run(s, 3);  // all of them there and at it
        const float mid = s.buildings().at(site).build_left;
        CHECK(mid < before);
        run(s, 1);
        return mid - s.buildings().at(site).build_left;  // seconds of work done in one second
    };
    CHECK(std::abs(seconds(1) - 1.0f) < 0.1f);
    CHECK(std::abs(seconds(4) - 2.0f) < 0.1f);
}
