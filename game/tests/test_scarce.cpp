// The scarce economy (docs/features/scarce-economy.md): a slow start that bots can still climb out of.
#include <cmath>
#include <cstdio>
#include <memory>
#include <vector>

#include "gorgo/game/bots.h"
#include "gorgo/game/sim.h"
#include "test.h"

using namespace gorgo::game;

namespace {
std::shared_ptr<const GameMap> arena() {
    std::string err;
    auto m = GameMap::load_file(std::string(GORGO_TEST_DATA) + "/test_arena.json", &err);
    if (!m) gorgo::test::fail(__FILE__, __LINE__, "cannot load arena: " + err);
    return std::make_shared<const GameMap>(std::move(*m));
}
SimConfig scarce() {
    SimConfig c;
    c.economy.scarce = true;
    c.match_seconds = 3000.0f;
    c.kleos_goal = 100000;
    return c;
}
int people(const Sim& s, uint8_t owner) {
    int n = 0;
    for (const auto& [id, u] : s.units()) n += u.owner == owner && u.hp > 0;
    return n;
}
}  // namespace

TEST(scarce_cities_start_with_three_people_and_small_change) {
    Sim sim(arena(), scarce());
    const uint8_t th = sim.add_player(Faction::Thebes, "t", false), at = sim.add_player(Faction::Athens, "a", false);
    CHECK(people(sim, th) == 3);
    CHECK(people(sim, at) == 3);
    CHECK(sim.player(th)->bronze <= 6);
    CHECK(sim.price_of(UnitKind::Slinger, false).silver == 3);
    CHECK(sim.price_of(UnitKind::Slinger, false).wood == 1);
    CHECK(sim.price_of(UnitKind::Shieldwall, false).silver == 1);
    CHECK(sim.price_of(UnitKind::Shieldwall, false).wood == 2);
}

TEST(bots_climb_from_a_scarce_start_to_an_army) {
    Sim sim(arena(), scarce());
    const uint8_t th = sim.add_player(Faction::Thebes, "t", true), at = sim.add_player(Faction::Athens, "a", true);
    sim.begin_match();
    // No Spartan here: with one, who is ahead after 20 minutes turns on float rounding (Apple Silicon fuses multiply-adds and
    // played a game where he kept Thebes under a dozen all match). This checks the cities' economy; doctrines have their own tests.
    Bot bt(2), ba(3);
    int th_peak = 0, spears = 0, arms_peak = 0;
    for (int i = 0, n = int(1200 * sim.config().tick_hz); i < n; ++i) {
        bt.think(sim, th);
        ba.think(sim, at);
        sim.tick();
        arms_peak = std::max(arms_peak, sim.player(th)->arms);
        if (i % 60 == 0) {
            th_peak = std::max(th_peak, people(sim, th));
            int s = 0;
            for (const auto& [id, u] : sim.units()) s += u.owner == th && u.hp > 0 && u.kind == UnitKind::Shieldwall;
            spears = std::max(spears, s);
        }
        if (i % (120 * 60) == 0) {
            int hop = 0;
            for (const auto& [id, u] : sim.units()) hop += u.owner == at && u.kind == UnitKind::Hoplite;
            std::printf("t=%d thebes %d people %.0f silver %.0f wood arms %d | athens %d people %.0f silver hoplites %d kleos %d\n", i / 60, people(sim, th), sim.player(th)->bronze,
                        sim.player(th)->wood, sim.player(th)->arms, people(sim, at), sim.player(at)->bronze, hop, sim.kleos(Faction::Athens));
        }
    }
    CHECK(th_peak >= 12);
    CHECK(spears > 0);
    CHECK(sim.kleos(Faction::Athens) > 0);
    CHECK(arms_peak >= sim.config().doctrine.arms_cost);  // as far as a doctrine's price in Athenian Arms
}

TEST(pelts_sold_to_a_city_become_gear_for_its_spearmen) {
    Sim sim(arena(), scarce());
    const uint8_t sp = sim.add_player(Faction::Sparta, "s", false), th = sim.add_player(Faction::Thebes, "t", false), at = sim.add_player(Faction::Athens, "a", false);
    sim.begin_match();
    sim.give_pelts_for_tests(sp, 3);
    Command sell;
    sell.type = Command::Type::Sell;
    sell.building = kPeltsToAthens;
    CHECK(sim.command(sp, sell) == CommandResult::OutOfReach);  // only over the Exchange's counter
    CHECK(sim.command(th, sell) != CommandResult::Ok);          // and only the Spartan's
    sim.teleport_hero(sim.player(sp)->hero, sim.shop().pos);
    const double athens_before = sim.player(at)->bronze;
    CHECK(sim.command(sp, sell) == CommandResult::Ok);
    CHECK(sim.player(sp)->pelts < 3);
    CHECK(sim.player(at)->bronze < athens_before);
    const int waiting = sim.player(at)->pelts;
    CHECK(waiting >= 1);
    // Without a Tannery they only pile up.
    for (int i = 0; i < 60 * 30; ++i) sim.tick();
    CHECK(sim.player(at)->gear == 0);
    CHECK(sim.armour_level(at) == 0);
    sim.give_silver_for_tests(at, 20);
    Command build;
    build.type = Command::Type::Build;
    build.building = uint32_t(BuildingKind::Tannery);
    bool built = false;
    for (const auto& [id, b] : sim.buildings()) {
        if (b.owner != at || built) continue;
        for (int k = 0; k < 8 && !built; ++k) {
            build.target = b.pos + Vec2{9.0f * std::cos(float(k)), 9.0f * std::sin(float(k))};
            built = sim.command(at, build) == CommandResult::Ok;
        }
    }
    CHECK(built);
    Command send;
    send.type = Command::Type::Move;
    for (const auto& [id, u] : sim.units())
        if (u.owner == at && u.kind == UnitKind::Worker) send.units = {id};
    send.target = build.target;
    CHECK(sim.command(at, send) == CommandResult::Ok);
    for (int i = 0; i < 60 * 40; ++i) sim.tick();
    CHECK(sim.player(at)->gear >= 1);
    CHECK(sim.armour_level(at) == 1);
    CHECK(sim.armour_level(th) == 0);
}

TEST(adamantium_is_sold_to_one_city_and_only_it_can_raise_heavy_troops) {
    Sim sim(arena(), scarce());
    const uint8_t sp = sim.add_player(Faction::Sparta, "s", false), at = sim.add_player(Faction::Athens, "a", false);
    sim.begin_match();
    const Building* workshop = nullptr;
    for (const auto& [id, b] : sim.buildings())
        if (b.owner == at && b.kind == BuildingKind::Workshop) workshop = &b;
    CHECK(workshop != nullptr);
    Command champion;
    champion.type = Command::Type::Sow;
    champion.building = workshop->id;
    champion.kind = UnitKind::Brute;
    sim.give_silver_for_tests(at, 20);
    CHECK(sim.command(at, champion) == CommandResult::CannotAfford);  // no bar, no champion
    sim.give_adamant_for_tests(sp, 1);
    sim.teleport_hero(sim.player(sp)->hero, sim.shop().pos);
    Command sell;
    sell.type = Command::Type::Sell;
    sell.building = kAdamantToAthens;
    CHECK(sim.command(sp, sell) == CommandResult::Ok);
    CHECK(sim.player(sp)->adamant == 0);
    CHECK(sim.player(at)->adamant == 1);
    CHECK(sim.command(at, champion) == CommandResult::Ok);
    CHECK(sim.player(at)->adamant == 0);
}

TEST(a_fallen_spartan_loses_most_of_what_he_carries_and_some_kleos) {
    Sim sim(arena(), scarce());
    const uint8_t sp = sim.add_player(Faction::Sparta, "s", false);
    sim.begin_match();
    sim.give_pelts_for_tests(sp, 5);
    sim.give_adamant_for_tests(sp, 1);
    for (int i = 0; i < 60 * 10; ++i) sim.tick();  // (past the spawn shield)
    sim.give_kleos_for_tests(Faction::Sparta, 30);
    const double drachma = sim.player(sp)->drachma;
    CHECK(sim.hurt_hero(sim.player(sp)->hero, 10000));
    CHECK(sim.player(sp)->pelts == 2);
    CHECK(sim.player(sp)->adamant == 0);
    CHECK(sim.player(sp)->drachma <= drachma * 0.41);
    CHECK(sim.kleos(Faction::Sparta) == 10);
}

TEST(a_bot_delves_only_while_standing_at_a_mouth) {
    Sim sim(arena(), scarce());
    const uint8_t sp = sim.add_player(Faction::Sparta, "s", true);
    sim.begin_match();
    const uint32_t hero = sim.player(sp)->hero;
    const Vec2 mouth = sim.heroes().at(hero).pos;
    sim.set_maze(arena(), {{mouth, {kMazeWorldX + 4.0f, 4.0f}}});
    CHECK(!sim.delve_at_mouth(sp, sim.config().adamant.bot_delve_s * 0.5f));
    CHECK(sim.delve_at_mouth(sp, sim.config().adamant.bot_delve_s * 0.6f));
    CHECK(sim.player(sp)->adamant == 1);
    sim.teleport_hero(hero, mouth + Vec2{20.0f, 0.0f});
    CHECK(!sim.delve_at_mouth(sp, 100.0f));
}

TEST(a_city_with_nothing_left_always_has_a_way_back) {
    Sim sim(arena(), scarce());
    const uint8_t th = sim.add_player(Faction::Thebes, "t", false);
    sim.begin_match();
    auto count = [&](BuildingKind k, bool finished) {
        int n = 0;
        for (const auto& [id, b] : sim.buildings()) n += b.owner == th && b.kind == k && b.hp > 0 && (!finished || b.build_left <= 0);
        return n;
    };
    CHECK(sim.population_cap() == 40);
    CHECK(count(BuildingKind::Sawmill, true) == 1);  // and it starts with one
    CHECK(!sim.free_build(th, BuildingKind::Sawmill));
    CHECK(!sim.free_build(th, BuildingKind::ToothField));  // it has fields
    // Everything falls, and everyone.
    std::vector<uint32_t> ids;
    for (const auto& [id, b] : sim.buildings())
        if (b.owner == th) ids.push_back(id);
    for (uint32_t id : ids) sim.damage_building_for_tests(id, 100000, 255);
    ids.clear();
    for (const auto& [id, u] : sim.units())
        if (u.owner == th) ids.push_back(id);
    for (uint32_t id : ids) sim.damage_unit_for_tests(id, 100000, 255);
    for (int i = 0; i < 2; ++i) sim.tick();
    CHECK(sim.free_build(th, BuildingKind::Sawmill));
    CHECK(sim.free_build(th, BuildingKind::ToothField));
    const double silver = sim.player(th)->bronze, wood = sim.player(th)->wood;
    Command build;
    build.type = Command::Type::Build;
    build.building = uint32_t(BuildingKind::ToothField);
    build.target = sim.map().nearest_walkable(sim.map().start("thebes"));
    CHECK(sim.command(th, build) == CommandResult::Ok);  // at home, with nothing of theirs near
    CHECK(sim.player(th)->bronze >= silver && sim.player(th)->wood >= wood);
    for (int i = 0; i < int(30 * sim.config().tick_hz); ++i) sim.tick();
    CHECK(count(BuildingKind::ToothField, true) == 1);  // it goes up with no Worker to raise it
}

TEST(rally_a_new_worker_walks_to_the_rally_point_and_takes_a_job_there) {
    Sim sim(arena(), scarce());
    const uint8_t th = sim.add_player(Faction::Thebes, "t", false), other = sim.add_player(Faction::Athens, "a", false);
    sim.begin_match();
    uint32_t field = 0, mill = 0;
    for (const auto& [id, b] : sim.buildings())
        if (b.owner == th) {
            if (b.kind == BuildingKind::ToothField) field = id;
            if (b.kind == BuildingKind::Sawmill) mill = id;
        }
    Command rally;
    rally.type = Command::Type::Rally;
    rally.building = field;
    rally.target = sim.buildings().at(mill).pos;
    CHECK(sim.command(other, rally) == CommandResult::Invalid);  // not theirs
    CHECK(sim.command(th, rally) == CommandResult::Ok);
    CHECK(sim.buildings().at(field).rallies);
    sim.give_silver_for_tests(th, 20);
    Command sow;
    sow.type = Command::Type::Sow;
    sow.building = field;
    sow.kind = UnitKind::Worker;
    CHECK(sim.command(th, sow) == CommandResult::Ok);
    for (int i = 0; i < int(30 * sim.config().tick_hz); ++i) sim.tick();
    int at_mill = 0;
    for (const auto& [id, u] : sim.units()) at_mill += u.owner == th && u.kind == UnitKind::Worker && u.job == mill;
    CHECK(at_mill == 1);
    rally.target = sim.buildings().at(field).pos;  // a click on the building itself takes it away
    CHECK(sim.command(th, rally) == CommandResult::Ok);
    CHECK(!sim.buildings().at(field).rallies);
}

TEST(a_scarce_city_stays_small_but_adamantium_troops_get_room) {
    SimConfig c = scarce();
    c.economy.scarce_pop_cap = 3;  // the three people it starts with
    Sim sim(arena(), c);
    const uint8_t at = sim.add_player(Faction::Athens, "a", false);
    sim.begin_match();
    uint32_t agora = 0, workshop = 0;
    for (const auto& [id, b] : sim.buildings())
        if (b.owner == at) {
            if (b.kind == BuildingKind::Workshop) workshop = id;
            if (b.kind == BuildingKind::ToothField) agora = id;
        }
    sim.give_silver_for_tests(at, 20);
    sim.give_adamant_for_tests(at, 1);
    Command sow;
    sow.type = Command::Type::Sow;
    sow.building = agora;
    sow.kind = UnitKind::Worker;
    CHECK(sim.command(at, sow) == CommandResult::PopulationCap);
    sow.building = workshop;
    sow.kind = UnitKind::Brute;
    CHECK(sim.command(at, sow) == CommandResult::Ok);
}

TEST(safe_passage_keeps_a_loaded_spartan_alive_and_pays_him_more) {
    Sim sim(arena(), scarce());
    const uint8_t sp = sim.add_player(Faction::Sparta, "s", false), at = sim.add_player(Faction::Athens, "a", false);
    sim.begin_match();
    for (int i = 0; i < 60 * 10; ++i) sim.tick();
    CHECK(!sim.offers_conduct(at));
    CHECK(sim.set_stance(at, Faction::Sparta, Stance::Friendly) == CommandResult::Ok);
    CHECK(sim.offers_conduct(at));
    const Hero& h = sim.heroes().at(sim.player(sp)->hero);
    sim.give_adamant_for_tests(sp, 1);
    sim.teleport_hero(h.id, sim.shop().pos);
    sim.give_silver_for_tests(at, 20);
    const double city = sim.player(at)->bronze, purse = sim.player(sp)->drachma;
    Command sell;
    sell.type = Command::Type::Sell;
    sell.building = kAdamantToAthens;
    CHECK(sim.command(sp, sell) == CommandResult::Ok);
    CHECK(city - sim.player(at)->bronze == 2 * sim.config().adamant.price);
    CHECK(sim.player(sp)->drachma - purse >= sim.config().adamant.drachma * 1.2);
    CHECK(sim.set_stance(at, Faction::Sparta, Stance::Enemy) == CommandResult::Ok);
    CHECK(!sim.offers_conduct(at));
}

TEST(corinth_takes_a_brokers_cut_on_pelts) {
    Sim sim(arena(), scarce());
    const uint8_t sp = sim.add_player(Faction::Sparta, "s", false), th = sim.add_player(Faction::Thebes, "t", false),
                  mc = sim.add_player(Faction::Merchants, "m", false);
    sim.begin_match();
    sim.give_pelts_for_tests(sp, 3);
    sim.give_silver_for_tests(th, 1000);
    sim.teleport_hero(sim.player(sp)->hero, sim.shop().pos);
    Command sell;
    sell.type = Command::Type::Sell;
    sell.building = kPeltsToThebes;
    const double before = sim.player(mc)->bronze;
    CHECK(sim.command(sp, sell) == CommandResult::Ok);
    CHECK(sim.player(mc)->bronze == before + 3 * sim.config().scenery.broker_silver);
}

TEST(a_fully_geared_city_still_buys_a_few_pelts_and_makes_arms_of_them) {
    Sim sim(arena(), scarce());
    const uint8_t sp = sim.add_player(Faction::Sparta, "s", false), th = sim.add_player(Faction::Thebes, "t", false);
    sim.begin_match();
    Building tannery;
    tannery.id = 9000;
    tannery.kind = BuildingKind::Tannery;
    tannery.owner = th;
    tannery.hp = 300;
    tannery.pos = sim.shop().pos + Vec2{20, 0};
    sim.add_building_for_tests(tannery);
    sim.give_pelts_for_tests(sp, 20);
    sim.teleport_hero(sim.player(sp)->hero, sim.shop().pos);
    Command sell;
    sell.type = Command::Type::Sell;
    sell.building = kPeltsToThebes;
    const TanneryConfig& t = sim.config().tannery;
    sim.give_silver_for_tests(th, 100000);
    CHECK(sim.command(sp, sell) == CommandResult::Ok);
    CHECK_EQ(sim.player(th)->pelts, t.max_gear + t.spare_pelts);  // no more than it can use
    CHECK(sim.command(sp, sell) != CommandResult::Ok);
    for (int i = 0, n = int((t.tan_s * float(t.max_gear + t.spare_pelts) + 5) * sim.config().tick_hz); i < n; ++i) sim.tick();
    CHECK_EQ(sim.player(th)->gear, t.max_gear);
    CHECK_EQ(sim.player(th)->pelts, 0);
    CHECK_EQ(sim.player(th)->arms, t.spare_pelts);
}

TEST(scarce_thebes_raise_a_tower_slowly_for_a_bar_of_adamantium) {
    SimConfig c = scarce();
    c.economy.tiered = true;
    Sim sim(arena(), c);
    sim.add_player(Faction::Sparta, "s", false);
    const uint8_t th = sim.add_player(Faction::Thebes, "t", false);
    sim.begin_match();
    uint32_t worker = 0;
    for (const auto& [id, u] : sim.units())
        if (u.owner == th && u.kind == UnitKind::Worker) worker = id;
    const Vec2 near = sim.units().at(worker).pos;
    sim.give_silver_for_tests(th, 100);
    sim.give_wood_for_tests(th, 100);
    Command build;
    build.type = Command::Type::Build;
    build.building = uint32_t(BuildingKind::Tower);
    CommandResult got = CommandResult::Invalid;
    for (int i = 0; i < 24 && got == CommandResult::Invalid; ++i) {
        build.target = sim.map().nearest_walkable(near + Vec2{std::cos(float(i)), std::sin(float(i))} * (9.0f + float(i % 3) * 3.0f));
        got = sim.command(th, build);
    }
    CHECK(got == CommandResult::CannotAfford);  // no adamantium yet
    sim.give_adamant_for_tests(th, 1);
    CHECK(sim.command(th, build) == CommandResult::Ok);
    CHECK(sim.player(th)->adamant == 0);
    uint32_t tower = 0;
    for (const auto& [id, b] : sim.buildings())
        if (b.kind == BuildingKind::Tower && b.build_left > 0) tower = id;
    CHECK(tower != 0);
    CHECK(Sim::build_time(BuildingKind::Tower) >= 60.0f);
    Command go;
    go.type = Command::Type::Move;
    go.units = {worker};
    go.target = build.target;
    CHECK(sim.command(th, go) == CommandResult::Ok);
    for (int i = 0; i < 60 * 60; ++i) sim.tick();
    CHECK(sim.buildings().at(tower).build_left > 0);  // a minute in, still going up
    for (int i = 0; i < 80 * 60; ++i) sim.tick();
    CHECK(sim.buildings().at(tower).build_left <= 0);
}
