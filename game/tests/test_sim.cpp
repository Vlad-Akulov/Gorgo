#include "gorgo/game/schema.h"
#include "gorgo/game/sim.h"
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
    CHECK_EQ(s.buildings().size(), size_t(2));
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
    run(s, 0.1);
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
    CHECK_EQ(standards(), 1);
    in.buttons = 0;
    s.set_hero_input(sp, in);
    run(s, 0.1);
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
    for (auto& [id, b] : s.buildings()) own = b.pos;
    Command c;
    c.type = Command::Type::Build;
    c.target = s.map().start("sparta");  // far from anything of theirs
    CHECK(s.command(th, c) == CommandResult::Invalid);
    c.target = s.map().nearest_walkable(own + Vec2{9, 8});
    CHECK(s.command(th, c) == CommandResult::Ok);
    CHECK_EQ(s.buildings().size(), size_t(3));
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
    CHECK(s.command(th, sow) != CommandResult::Invalid);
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
    CHECK(s.bronze_income() > base);
    // the hero alone at a Theban mine strips it, and Sparta scores
    Node* mine = nullptr;
    for (auto& [id, m] : const_cast<std::map<uint32_t, Node>&>(s.nodes())) if (m.owner == Faction::Thebes && distance(m.pos, far_mine->pos) > 1) mine = &m;
    CHECK(mine != nullptr);
    const_cast<Unit&>(s.units().begin()->second).pos = {1, 1};  // out of the way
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

// A crowd ordered through the chokepoint must all arrive and finish its order. Before the fix units
// that could not get within 1.5 m of a crowded goal (or whose goal was a wall) kept their order forever.
TEST(sim_a_crowd_ordered_through_the_chokepoint_arrives_and_nobody_is_stuck) {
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
        const Vec2 p = start + Vec2{float(i % 10) * 1.6f - 8.0f, float(i / 10) * 1.6f + 6.0f};
        c.units.push_back(s.spawn_unit_for_tests(th, kinds[i % 3], p));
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
    CHECK(all_idle_at > 0 && all_idle_at < 90);  // every order finished, and not slowly
    CHECK(worst_still < 3 * 60);            // nobody stood with an open order for 3 s or more
    for (uint32_t id : c.units) {
        const Unit& u = s.units().at(id);
        CHECK(distance(u.pos, c.target) <= 12.0f);  // all of them got there
    }
    std::printf("      crowd of 60 finished in %.0f s, longest idle wait with an open order %.1f s\n", all_idle_at, double(worst_still) / 60.0);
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
    const uint32_t id = s.spawn_unit_for_tests(th, UnitKind::Runner, map->start("thebes") + Vec2{0, 8.0f});
    Command c;
    c.type = Command::Type::AttackMove;
    c.units = {id};
    c.target = wall;
    CHECK(s.command(th, c) == CommandResult::Ok);
    for (int t = 0; t < 60 * 60 && s.units().at(id).order != Unit::Order::Idle; ++t) s.tick();
    CHECK(s.units().at(id).order == Unit::Order::Idle);
    CHECK(distance(s.units().at(id).pos, wall) < 12.0f);
}
