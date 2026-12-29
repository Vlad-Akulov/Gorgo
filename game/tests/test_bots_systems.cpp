#include <algorithm>
// The bots use every system of their seat: a full bot-only match on the prototype map, checked for what each one touched.
#include <cmath>
#include <memory>
#include <set>

#include "gorgo/game/bots.h"
#include "gorgo/game/sim.h"
#include "test.h"

using namespace gorgo::game;

TEST(bots_every_seat_touches_its_systems_in_a_full_match) {
    std::string err;
    auto m = GameMap::load_file(std::string(GORGO_MAPS_DIR) + "/proto0.json", &err);
    if (!m) gorgo::test::fail(__FILE__, __LINE__, "cannot load proto0: " + err);
    auto map = std::make_shared<const GameMap>(std::move(*m));
    SimConfig cfg;
    cfg.match_seconds = 420.0f;
    cfg.kleos_goal = 100000;  // let the clock decide: we want the whole match played
    // A single match is luck: one change to the event deck or another compiler's rounding sends it down a different course,
    // in which some seat never gets round to something. So a system counts as used if any of these matches saw it used.
    bool walked = false, spent = false, bought_any = false, traded = false, cast_widely = false, sailed = false;
    for (const uint32_t seed : {5u, 3u, 9u, 10u, 8u}) {
    if (walked && spent && bought_any && traded && cast_widely && sailed) break;
    cfg.weapon_seed = seed;
    Sim sim(map, cfg);
    const uint8_t sp = sim.add_player(Faction::Sparta, "s", true);
    const uint8_t th = sim.add_player(Faction::Thebes, "t", true);
    const uint8_t gd = sim.add_player(Faction::Gods, "g", true);
    const uint8_t mc = sim.add_player(Faction::Merchants, "m", true);
    sim.begin_match();
    Bot bs(1), bt(1), bg(1), bm(1);
    int shrine_takes = 0;
    int casts = 0, ship_or_caravan = 0;
    std::vector<Event> events;
    std::set<uint32_t> powers;
    for (int i = 0, n = int(cfg.match_seconds * cfg.tick_hz); i < n && sim.phase() == kPhaseRunning; ++i) {
        bs.think(sim, sp);
        bt.think(sim, th);
        bg.think(sim, gd);
        bm.think(sim, mc);
        sim.tick();
        for (const Event& e : sim.take_events()) {
            shrine_takes += e.type == Event::Type::ShrineTaken;
            casts += e.type == Event::Type::GodPower;
            if (e.type == Event::Type::GodPower && e.value != 2) powers.insert(e.a);  // (2 is a strike landing, not a cast)
            events.push_back(e);
        }
    }
    const Player& s = *sim.player(sp);
    const Player& t = *sim.player(th);
    int spartan_levels = 0, theban_levels = 0;
    for (int id = 1; id <= 9; ++id) spartan_levels += s.upgrades[size_t(id)];
    for (int id = 11; id <= 14; ++id) theban_levels += t.upgrades[size_t(id)];
    ship_or_caravan = sim.merchant().trips;
    int bought = 0, port_sales = 0, goods_sold = 0, objectives = 0;
    for (const Event& e : events) {
        bought += e.type == Event::Type::Bought;
        port_sales += e.type == Event::Type::PortSale;
        goods_sold += e.type == Event::Type::GoodsSold;
        objectives += e.type == Event::Type::ObjectiveDone;
    }
    std::fprintf(stderr, "bots: spartan levels %d, weapons %d, shrines %d, objectives %d, goods events %d; theban levels %d, port sales %d; god casts %d; merchant trips %d, earned %.0f\n",
                 spartan_levels, int(std::count_if(s.arsenal.begin(), s.arsenal.end(), [](uint8_t fx) { return fx != 0; })), shrine_takes, objectives, goods_sold, theban_levels, port_sales, casts, ship_or_caravan, sim.merchant().earned);
    walked |= shrine_takes > 0;
    spent |= spartan_levels + int(std::any_of(s.arsenal.begin(), s.arsenal.end(), [](uint8_t fx) { return fx != 0; })) > 0 || s.spent > 0;
    bought_any |= bought > 0;
    traded |= theban_levels > 0 || port_sales > 0;
    cast_widely |= powers.size() >= 8;
    sailed |= sim.merchant().trips > 0;
    }
    CHECK(walked);       // the Spartan walks to shrines
    CHECK(spent);        // and spends at the shop
    CHECK(bought_any);
    CHECK(traded);       // Thebes shops or trades
    CHECK(cast_widely);  // the gods cast, and not the same few cheap powers over and over
    CHECK(sailed);       // the merchants' ships come home
}

TEST(bots_a_spartan_caught_under_a_tower_gets_out_of_its_reach) {
    std::string err;
    auto m = GameMap::load_file(std::string(GORGO_MAPS_DIR) + "/proto0.json", &err);
    if (!m) gorgo::test::fail(__FILE__, __LINE__, "cannot load proto0: " + err);
    auto map = std::make_shared<const GameMap>(std::move(*m));
    SimConfig cfg;
    cfg.match_seconds = 900.0f;
    cfg.economy.tiered = cfg.economy.scarce = true;
    int out = 0;
    for (int k = 0; k < 8; ++k) {  // from all round it
        Sim sim(map, cfg);
        const uint8_t sp = sim.add_player(Faction::Sparta, "s", true);
        sim.add_player(Faction::Thebes, "t", true);
        sim.begin_match();
        const Building* tower = nullptr;
        for (const auto& [id, b] : sim.buildings())
            if (b.kind == BuildingKind::Tower && !tower) tower = &b;
        CHECK(tower != nullptr);
        const Hero& h = sim.heroes().begin()->second;
        const float a = float(k) * 0.785f;
        sim.teleport_hero(h.id, map->nearest_walkable(tower->pos + Vec2{std::cos(a), std::sin(a)} * 28.0f));
        Bot bot(0);
        for (int i = 0; i < 12 * 60 && h.deaths == 0; ++i) bot.think(sim, sp), sim.tick();
        float nearest = 1e9f;
        for (const auto& [id, b] : sim.buildings())
            if (b.kind == BuildingKind::Tower) nearest = std::min(nearest, distance(b.pos, h.pos));
        out += h.deaths == 0 && nearest > cfg.tower.range;
    }
    CHECK(out >= 6);
}

TEST(bots_a_city_sends_a_few_nearby_fighters_at_a_spartan_striking_a_building) {
    std::string err;
    auto m = GameMap::load_file(std::string(GORGO_MAPS_DIR) + "/proto0.json", &err);
    if (!m) gorgo::test::fail(__FILE__, __LINE__, "cannot load proto0: " + err);
    const auto map = std::make_shared<const GameMap>(std::move(*m));
    for (const Faction side : {Faction::Thebes, Faction::Athens}) {
        Sim sim(map, SimConfig{});
        const uint8_t sp = sim.add_player(Faction::Sparta, "s", false);
        const uint8_t me = sim.add_player(side, "c", true);
        sim.begin_match();
        Bot bot(0);
        const Building* struck = nullptr;
        for (const auto& [id, b] : sim.buildings())
            if (b.owner == me && b.kind != BuildingKind::Tower) struck = &b;
        CHECK(struck);
        const uint32_t bid = struck->id;
        const Vec2 at = struck->pos;
        const uint32_t hid = sim.heroes().begin()->first;
        const Vec2 from = map->nearest_walkable(at + normalized(Vec2{} - at) * 44.0f);
        std::vector<uint32_t> near, far;
        for (int i = 0; i < 10; ++i) near.push_back(sim.spawn_unit_for_tests(me, UnitKind::Slinger, map->nearest_walkable(at + Vec2{float(i % 5) * 2.0f, float(i / 5) * 2.0f + 8.0f})));
        for (int i = 0; i < 2; ++i) far.push_back(sim.spawn_unit_for_tests(me, UnitKind::Slinger, map->nearest_walkable(at * -1.0f + Vec2{float(i) * 2.0f, 0})));
        const uint32_t worker = sim.spawn_unit_for_tests(me, UnitKind::Worker, map->nearest_walkable(at + Vec2{-8.0f, 0}));
        auto after_him = [&](uint32_t id) {
            const auto u = sim.units().find(id);
            return u != sim.units().end() && (u->second.order == Unit::Order::AttackMove || u->second.order == Unit::Order::Attack) && distance(u->second.goal, sim.heroes().at(hid).pos) < 4.0f;
        };
        auto chasing = [&](const std::vector<uint32_t>& ids) { return int(std::count_if(ids.begin(), ids.end(), after_him)); };
        auto run = [&](float seconds) {
            for (int i = 0; i < int(seconds * 60.0f); ++i) bot.think(sim, me), sim.tick();
        };
        sim.teleport_hero(hid, from);
        run(1.0f);
        CHECK_EQ(chasing(near), 0);  // standing about is no reason to march out
        sim.damage_building_for_tests(bid, 10, sp);
        run(1.0f);
        CHECK_EQ(chasing(near), 6);  // a few of those at hand, and no more
        CHECK_EQ(chasing(far), 0);   // nobody crosses the map for it
        CHECK(!after_him(worker));
        sim.teleport_hero(hid, map->nearest_walkable(at * -0.5f));  // he is off
        run(1.0f);
        CHECK_EQ(chasing(near), 0);
    }
}

TEST(bots_a_spartan_raids_an_outlying_building_and_leaves_a_friend_alone) {
    std::string err;
    auto m = GameMap::load_file(std::string(GORGO_MAPS_DIR) + "/proto0.json", &err);
    if (!m) gorgo::test::fail(__FILE__, __LINE__, "cannot load proto0: " + err);
    auto map = std::make_shared<const GameMap>(std::move(*m));
    SimConfig cfg;
    cfg.match_seconds = 900.0f;
    cfg.economy.tiered = cfg.economy.scarce = true;
    for (const bool friends : {false, true}) {
        Sim sim(map, cfg);
        const uint8_t sp = sim.add_player(Faction::Sparta, "s", true), th = sim.add_player(Faction::Thebes, "t", true);
        sim.begin_match();
        if (friends) CHECK(sim.set_stance(th, Faction::Sparta, Stance::Friendly) == CommandResult::Ok);
        std::vector<uint32_t> towers;  // a town with towers holds him off (towers_guard); this one has lost its own
        for (const auto& [id, b] : sim.buildings())
            if (b.kind == BuildingKind::Tower) towers.push_back(id);
        for (const uint32_t id : towers) sim.damage_building_for_tests(id, 100000, sp);
        sim.take_events();
        Bot bot(0);
        const auto harm = [&] {  // to everything of theirs that is not a tower
            int lost = 0;
            for (const Event& e : sim.take_events())
                if (e.type == Event::Type::Hit)
                    if (const auto it = sim.buildings().find(e.a); it != sim.buildings().end() && it->second.owner == th && it->second.kind != BuildingKind::Tower) lost += e.value;
            return lost;
        };
        for (int i = 0; i < 290 * 60; ++i) sim.tick();  // a city that has raised no army
        const_cast<Player*>(sim.player(sp))->spent = 100;  // he has bought something
        int early = 0, late = 0;
        const int deaths = sim.heroes().begin()->second.deaths;
        for (int i = 0; i < 200 * 60; ++i) {
            bot.think(sim, sp), sim.tick();
            (sim.config().match_seconds - sim.seconds_left() < 300.0f ? early : late) += harm();
        }
        std::fprintf(stderr, "raid: friends %d, harm early %d, later %d, deaths %d\n", int(friends), early, late, sim.heroes().begin()->second.deaths - deaths);
        CHECK_EQ(early, 0);
        if (friends) CHECK_EQ(late, 0);
        else CHECK(late > 0);
    }
}

// A fighter on fire is left to run out of it, not ordered back after the raider through the flames.
TEST(bots_a_city_does_not_send_burning_fighters_after_a_raider) {
    std::string err;
    auto m = GameMap::load_file(std::string(GORGO_MAPS_DIR) + "/proto0.json", &err);
    if (!m) gorgo::test::fail(__FILE__, __LINE__, "cannot load proto0: " + err);
    const auto map = std::make_shared<const GameMap>(std::move(*m));
    Sim sim(map, SimConfig{});
    const uint8_t sp = sim.add_player(Faction::Sparta, "s", false);
    const uint8_t me = sim.add_player(Faction::Thebes, "t", true);
    sim.begin_match();
    sim.start_world_event(WorldEventKind::Wildfire);
    for (int i = 0; i < 90 * 60 && sim.fires().empty(); ++i) sim.tick();
    CHECK(!sim.fires().empty());
    const float tile = map->tile_size();
    const Vec2 flames{(float(sim.fires()[0].tx) + 0.5f) * tile, (float(sim.fires()[0].ty) + 0.5f) * tile};
    CHECK(sim.burning(flames));
    Building house;
    house.id = 9000, house.kind = BuildingKind::ToothField, house.owner = me, house.faction = Faction::Thebes;
    house.pos = map->nearest_walkable(flames + Vec2{30.0f, 0}), house.hp = 500;
    sim.add_building_for_tests(house);
    const uint32_t hid = sim.heroes().begin()->first;
    sim.teleport_hero(hid, map->nearest_walkable(house.pos + Vec2{48.0f, 0}));
    Bot bot(0);
    bot.think(sim, me), sim.tick();  // the building is seen whole
    const uint32_t man = sim.spawn_unit_for_tests(me, UnitKind::Runner, map->nearest_walkable(house.pos + Vec2{-6.0f, 0}));
    sim.damage_building_for_tests(house.id, 10, sp);
    for (int i = 0; i < 60; ++i) bot.think(sim, me), sim.tick();  // he is called out
    sim.place_unit_for_tests(man, flames);                        // and his way takes him into the fire
    int sent_back = 0;
    for (int i = 0; i < 90; ++i) {
        const bool before = sim.units().at(man).order == Unit::Order::AttackMove;
        bot.think(sim, me);
        const Unit& u = sim.units().at(man);
        sent_back += !before && u.order == Unit::Order::AttackMove && sim.burning(u.pos);  // a fresh order, in the flames
        sim.tick();
    }
    CHECK_EQ(sent_back, 0);
}

// Fleeing a crowd with water at his back: water does not block sight, so he used to "flee" into it and stand on the beach.
// (Nor may he walk straight back into what he fled from, a crowd or a tower's reach, and pace at its edge.)
TEST(bots_a_spartan_fleeing_a_crowd_does_not_stick_on_the_shore) {
    std::string err;
    auto m = GameMap::load_file(std::string(GORGO_MAPS_DIR) + "/proto0.json", &err);
    if (!m) gorgo::test::fail(__FILE__, __LINE__, "cannot load proto0: " + err);
    auto map = std::make_shared<const GameMap>(std::move(*m));
    SimConfig cfg;
    cfg.match_seconds = 900.0f;
    cfg.economy.tiered = cfg.economy.scarce = true;
    // Shores with land behind them: water on one side, the crowd inland on the other.
    int shores = 0, stuck = 0;
    const float t = map->tile_size();
    for (int ty = 2; ty < map->height() - 2 && shores < 12; ty += 3)
        for (int tx = 2; tx < map->width() - 2 && shores < 12; ++tx) {
            const Vec2 c = map->tile_center(tx, ty);
            Vec2 sea{0, 0};
            for (const Vec2 d : {Vec2{1, 0}, Vec2{-1, 0}, Vec2{0, 1}, Vec2{0, -1}}) {
                const TerrainType* w = map->terrain_at_tile(tx + int(d.x), ty + int(d.y));
                if (w && w->name == "water") sea = d;
            }
            const Vec2 at = c + sea * (t * 0.5f - 1.0f), inland = c - sea * 14.0f;
            if ((sea.x == 0 && sea.y == 0) || !map->walkable(c) || !map->walkable(at) || !map->walkable(inland)) continue;
            Sim sim(map, cfg);
            const uint8_t sp = sim.add_player(Faction::Sparta, "s", true), th = sim.add_player(Faction::Thebes, "t", true);
            sim.begin_match();
            const Hero& h = sim.heroes().begin()->second;
            sim.teleport_hero(h.id, at);
            for (int i = 0; i < 8; ++i)
                sim.spawn_unit_for_tests(th, UnitKind::Shieldwall, map->nearest_walkable(inland + Vec2{-sea.y, sea.x} * float(i - 4)));
            Bot bot(0);
            Vec2 was = h.pos;
            int still = 0, worst = 0;  // seconds on end without getting anywhere
            for (int i = 1; i <= 20 * 60; ++i) {
                const_cast<Hero&>(h).hp = sim.hero_max_hp(sp);
                bot.think(sim, sp), sim.tick();
                if (i % 60) continue;
                still = distance(h.pos, was) < 1.0f ? still + 1 : 0;
                worst = std::max(worst, still);
                was = h.pos;
            }
            ++shores;
            stuck += worst >= 4;
            if (worst >= 4) std::fprintf(stderr, "shore: stuck %d s at %.1f %.1f (tile %d %d)\n", worst, h.pos.x, h.pos.y, tx, ty);
            tx += 3;
        }
    std::fprintf(stderr, "shore: %d of %d stuck\n", stuck, shores);
    CHECK(shores >= 4);
    CHECK_EQ(stuck, 0);
}

TEST(bots_a_spartan_running_from_a_crowd_dashes_and_throws_back_at_it) {
    std::string err;
    auto m = GameMap::load_file(std::string(GORGO_MAPS_DIR) + "/proto0.json", &err);
    if (!m) gorgo::test::fail(__FILE__, __LINE__, "cannot load proto0: " + err);
    auto map = std::make_shared<const GameMap>(std::move(*m));
    SimConfig cfg;
    cfg.match_seconds = 900.0f;
    cfg.economy.tiered = cfg.economy.scarce = true;
    Sim sim(map, cfg);
    const uint8_t sp = sim.add_player(Faction::Sparta, "s", true), th = sim.add_player(Faction::Thebes, "t", true);
    sim.begin_match();
    const Hero& h = sim.heroes().begin()->second;
    const Vec2 start = h.pos, toward = normalized(map->start("thebes") - start);
    std::vector<uint32_t> runners;
    for (int i = 0; i < 8; ++i)
        runners.push_back(sim.spawn_unit_for_tests(th, UnitKind::Runner, map->nearest_walkable(start + toward * 11.0f + Vec2{-toward.y, toward.x} * float(i - 4))));
    Bot bot(0);
    int dashing = 0, lost = 0;
    for (int i = 0; i < 8 * 60; ++i) {
        const_cast<Hero&>(h).hp = sim.hero_max_hp(sp);
        Command c;
        c.type = Command::Type::AttackMove;
        c.units = runners;
        c.target = h.pos;
        if (i % 30 == 0) sim.command(th, c);
        bot.think(sim, sp), sim.tick();
        dashing += h.dash_left > 0;
    }
    int hurt = 0;
    for (uint32_t id : runners) {
        const auto u = sim.units().find(id);
        if (u == sim.units().end()) ++lost;
        else hurt += u->second.hp < stats_of(UnitKind::Runner).hp;
    }
    std::fprintf(stderr, "retreat: %d ticks dashing, %d runners lost, %d hurt\n", dashing, lost, hurt);
    CHECK(dashing > 20);       // more than one dash
    CHECK(lost + hurt >= 3);  // and he did not only run
}
