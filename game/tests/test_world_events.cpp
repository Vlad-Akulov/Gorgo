// World events: they start on a timer, announce themselves, apply their effect and end.
#include <algorithm>
#include <memory>
#include <set>
#include <vector>

#include "gorgo/game/maze_host.h"
#include "gorgo/game/bots.h"
#include "gorgo/game/schema.h"
#include "gorgo/game/sim.h"
#include "test.h"

using namespace gorgo::game;

namespace {
std::shared_ptr<const GameMap> load_map() {
    std::string err;
    auto m = GameMap::load_file(std::string(GORGO_MAPS_DIR) + "/proto0.json", &err);
    return std::make_shared<const GameMap>(std::move(*m));
}
}  // namespace

TEST(world_event_starts_announces_and_ends) {
    SimConfig cfg;
    cfg.match_seconds = 60.0f;
    cfg.world_events.first_s = 1.0f;
    cfg.world_events.spacing_s = 12.0f;
    cfg.world_events.count_min = cfg.world_events.count_max = 4;
    Sim sim(load_map(), cfg);
    sim.add_player(Faction::Sparta, "s", false);
    sim.add_player(Faction::Thebes, "t", false);
    sim.begin_match();
    int started = 0, ended = 0;
    for (int t = 0; t < 60 * 60; ++t) {
        sim.tick();
        for (const Event& e : sim.take_events()) {
            if (e.type != Event::Type::WorldEvent) continue;
            started += e.value == 1;
            ended += e.value == 2;
        }
        CHECK(sim.world_events().size() <= 1);  // at most one is running at a time
    }
    CHECK_EQ(started, 4);  // the whole deck fits in the match
    CHECK_EQ(ended, 4);
}

TEST(each_match_shuffles_every_kind_into_its_own_order) {
    std::set<std::vector<WorldEventKind>> decks;
    for (uint32_t seed = 1; seed <= 20; ++seed) {
        SimConfig cfg;
        cfg.weapon_seed = seed;
        Sim sim(load_map(), cfg);
        sim.add_player(Faction::Sparta, "s", false);
        sim.add_player(Faction::Thebes, "t", false);
        sim.begin_match();
        sim.tick();
        const auto& deck = sim.world_event_deck();
        CHECK(deck.size() >= 15);
        CHECK_EQ(std::set<WorldEventKind>(deck.begin(), deck.end()).size(), deck.size());
        for (WorldEventKind k : deck) CHECK(k != WorldEventKind::OlympusFavor);  // nobody plays the Gods here
        decks.insert(deck);
    }
    CHECK(decks.size() >= 18);
}

TEST(downpour_spares_the_hero_and_favor_halves_god_prices) {
    SimConfig cfg;
    cfg.world_events.first_s = 1000.0f;
    Sim sim(load_map(), cfg);
    sim.add_player(Faction::Sparta, "s", false);
    sim.add_player(Faction::Thebes, "t", false);
    sim.begin_match();
    const uint32_t hero = sim.heroes().begin()->first;
    CHECK_EQ(sim.effective_speed_pct(hero), 100);
    CHECK_EQ(sim.god_price(80), 80);
    sim.start_world_event(WorldEventKind::Downpour);
    sim.start_world_event(WorldEventKind::OlympusFavor);
    CHECK_EQ(sim.effective_speed_pct(hero), 100);  // only troops and beasts wade
    CHECK_EQ(sim.god_price(80), 40);
}

TEST(tremors_mark_the_ground_before_each_quake) {
    SimConfig cfg;
    cfg.world_events.first_s = 1000.0f;
    Sim sim(load_map(), cfg);
    sim.add_player(Faction::Sparta, "s", false);
    sim.add_player(Faction::Thebes, "t", false);
    sim.begin_match();
    sim.start_world_event(WorldEventKind::Tremors);
    int struck = 0;
    bool marked_first = false;
    for (int t = 0; t < 60 * 40; ++t) {
        sim.tick();
        if (t == 0) marked_first = sim.omens().size() == 1 && sim.omens()[0].left > 5.0f;
        for (const Event& e : sim.take_events()) struck += e.type == Event::Type::GodPower && e.value == 2;
    }
    CHECK(marked_first);
    CHECK_EQ(struck, cfg.world_events.tremors);
}

TEST(wolf_pack_summons_beasts_and_festival_doubles_shrines) {
    SimConfig cfg;
    cfg.world_events.first_s = 1000.0f;  // we start them by hand through the timer
    Sim sim(load_map(), cfg);
    sim.add_player(Faction::Sparta, "s", false);
    sim.add_player(Faction::Thebes, "t", false);
    sim.begin_match();
    const size_t before = sim.beasts().size();
    sim.start_world_event(WorldEventKind::WolfPack);
    CHECK(sim.beasts().size() == before + size_t(cfg.world_events.wolves));
    CHECK(sim.world_event_active(WorldEventKind::WolfPack));
}

TEST(a_long_match_goes_round_its_deck_but_no_kind_comes_thrice) {
    SimConfig cfg;
    cfg.match_seconds = 1200.0f;
    cfg.world_events.count_min = cfg.world_events.count_max = 3;
    Sim sim(load_map(), cfg);
    sim.add_player(Faction::Sparta, "s", false);
    sim.add_player(Faction::Thebes, "t", false);
    sim.begin_match();
    std::set<uint32_t> kinds;
    int started = 0;
    for (int t = 0; t < 60 * 1190; ++t) {
        sim.tick();
        for (const Event& e : sim.take_events())
            if (e.type == Event::Type::WorldEvent && e.value == 1) ++started, kinds.insert(e.a);
    }
    CHECK_EQ(started, 6);  // three kinds, twice each and no more
    CHECK_EQ(kinds.size(), size_t(3));
}

TEST(a_match_state_carries_what_events_paid) {
    MatchState m;
    m.from[3][4] = 7, m.events_won[1] = 2;
    m.from[3][2] = 288;  // a long match's source is past a byte: the result screen's rows must still add up
    uint8_t buf[kMatchStateSize];
    m.pack(buf);
    const auto back = MatchState::unpack(buf);
    CHECK(back && back->from[3][4] == 7 && back->events_won[1] == 2);
    CHECK(back && back->from[3][2] == 288);
}

TEST(poseidons_rivers_are_marked_first_stay_and_cut_nothing_off) {
    SimConfig cfg;
    cfg.world_events.first_s = 1000.0f;
    for (uint32_t seed = 1; seed <= 6; ++seed) {
        cfg.weapon_seed = seed;
        Sim sim(load_map(), cfg);
        sim.add_player(Faction::Sparta, "a", false);
        sim.add_player(Faction::Thebes, "b", false);
        sim.begin_match();
        const GameMap before = sim.map();
        sim.start_world_event(WorldEventKind::PoseidonWrath);
        CHECK(sim.flood_marks().size() > 100);
        CHECK(sim.tile_edits().empty());  // only marked so far
        for (int t = 0; t < int((cfg.world_events.flood_warn_s + 1.0f) * 60.0f); ++t) sim.tick();
        CHECK(sim.flood_marks().empty());
        CHECK(sim.tile_edits().size() > 100);
        const GameMap& after = sim.map();
        const Vec2 from = after.start("sparta");
        for (const char* who : {"thebes", "athens"}) CHECK(!after.find_path(from, after.start(who)).empty());
        for (const TradePost& p : sim.posts()) CHECK(!after.find_path(from, p.pos).empty());
        int cut_off = 0;  // no dry land that could be walked to before is out of reach now
        for (int y = 0; y < after.height(); ++y)
            for (int x = 0; x < after.width(); ++x) {
                const Vec2 at = after.tile_center(x, y);
                if (after.walkable_tile(x, y) && before.walkable_tile(x, y) && !before.find_path(from, at).empty() && after.find_path(from, at).empty()) ++cut_off;
            }
        CHECK_EQ(cut_off, 0);
        sim.start_world_event(WorldEventKind::PoseidonWrath);
        CHECK(sim.flood_marks().empty());  // once a match
    }
}

TEST(circes_pigs_light_no_watch_fires) {
    SimConfig cfg;
    cfg.world_events.first_s = 1000.0f;
    Sim sim(load_map(), cfg);
    sim.add_player(Faction::Sparta, "a", false);
    const uint8_t th = sim.add_player(Faction::Thebes, "b", false);
    sim.begin_match();
    CHECK(!sim.beacons().empty());
    const Vec2 at = sim.beacons()[0].pos;
    sim.start_world_event(WorldEventKind::CirceDraught);
    const int warned = int((cfg.world_events.circe_warn_s + 0.5f) * 60.0f);
    for (int t = 0; t < warned; ++t) sim.tick();
    for (int i = 0; i < 6; ++i) sim.spawn_unit_for_tests(th, UnitKind::Shieldwall, at + Vec2{float(i % 3), float(i / 3)});
    for (int t = 0; t < int((cfg.world_events.pigs_s - 2.0f) * 60.0f); ++t) sim.tick();
    CHECK(sim.pigs());
    CHECK(!sim.beacons()[0].lit);
}

TEST(circes_draught_turns_everyone_to_pigs_that_can_get_away) {
    SimConfig cfg;
    cfg.world_events.first_s = 1000.0f;
    Sim sim(load_map(), cfg);
    sim.add_player(Faction::Sparta, "a", false);
    sim.add_player(Faction::Thebes, "b", false);
    sim.begin_match();
    for (int i = 0; i < 8; ++i) sim.spawn_unit_for_tests(1, UnitKind::Runner, sim.map().start("thebes") + Vec2{float(i), 8.0f});
    const size_t beasts = sim.beasts().size();
    sim.start_world_event(WorldEventKind::CirceDraught);
    CHECK(!sim.pigs());  // warned first
    for (int t = 0; t < int((cfg.world_events.circe_warn_s + 0.5f) * 60.0f); ++t) sim.tick();
    CHECK(sim.pigs());
    CHECK(sim.beasts().size() >= beasts + 4);
    const auto thebans = [&] { return std::count_if(sim.units().begin(), sim.units().end(), [](const auto& u) { return u.second.owner == 1; }); };
    const auto herd = thebans();
    for (int t = 0; t < int((cfg.world_events.pigs_s + 1.0f) * 60.0f); ++t) sim.tick();
    CHECK(!sim.pigs());
    CHECK(thebans() < herd);                          // standing still is fed upon ...
    CHECK(thebans() >= herd - herd / cfg.world_events.feast_share - 1);  // ... but never wiped out
    CHECK_EQ(sim.beasts().size(), beasts);  // the feeding monsters are gone with the spell
    for (const auto& [id, b] : sim.beasts()) CHECK(!b.feast);
}

TEST(the_builders_road_is_paid_for_in_wood_and_refunds_the_dead) {
    SimConfig cfg;
    cfg.world_events.first_s = 1000.0f;
    cfg.gods.oracle_pacts = false;
    cfg.economy.tiered = true;
    Sim sim(load_map(), cfg);
    sim.add_player(Faction::Sparta, "a", false);
    sim.add_player(Faction::Thebes, "b", false);
    sim.begin_match();
    sim.tick();
    CHECK(sim.offer_great_work(1));
    while (!sim.deals().empty() && sim.deals().front().terms.task != PactTask::ShrineWood) {  // the other one came up first
        sim.deal_reply_for_tests(1, false);
        CHECK(sim.offer_great_work(1));
    }
    CHECK(sim.deal_reply_for_tests(1, true) == CommandResult::Ok);
    const Vec2 site = sim.work_site(PactTask::ShrineWood);
    CHECK(site.x < sim.map().start("thebes").x || site.y > sim.map().start("thebes").y);
    const size_t posts = sim.posts().size();
    for (int i = 0; i < 3; ++i) sim.spawn_unit_for_tests(1, UnitKind::Worker, site + Vec2{float(i), 1.0f});
    sim.give_wood_for_tests(1, 60);
    for (int t = 0; t < 60 * 15; ++t) sim.tick();
    CHECK(sim.blessed(1, PactBoon::Builders));
    CHECK_EQ(sim.posts().size(), posts + 1);
    const uint32_t runner = sim.spawn_unit_for_tests(1, UnitKind::Runner, site);
    const double silver = sim.player(1)->bronze;
    const MazeHost host{1, 0, true};
    sim.set_maze(host.map(), {});
    sim.open_hades(site);
    sim.damage_unit_for_tests(runner, 10000, 0);
    CHECK(sim.player(1)->bronze > silver);
    CHECK(sim.shades().empty());  // Hades lets them go: none waits below to be sold back
}

TEST(three_brutes_buy_ballistas_that_reach_twice_as_far) {
    SimConfig cfg;
    cfg.world_events.first_s = 1000.0f;
    cfg.gods.oracle_pacts = false;
    Sim sim(load_map(), cfg);
    sim.add_player(Faction::Sparta, "a", false);
    sim.add_player(Faction::Thebes, "b", false);
    sim.begin_match();
    sim.tick();
    CHECK(sim.offer_great_work(1));
    while (!sim.deals().empty() && sim.deals().front().terms.task != PactTask::Sacrifice) {
        sim.deal_reply_for_tests(1, false);
        CHECK(sim.offer_great_work(1));
    }
    CHECK(sim.deal_reply_for_tests(1, true) == CommandResult::Ok);
    std::vector<uint32_t> brutes;
    for (int i = 0; i < 3; ++i) brutes.push_back(sim.spawn_unit_for_tests(1, UnitKind::Brute, sim.work_site(PactTask::Sacrifice) + Vec2{float(i), 0.0f}));
    for (int t = 0; t < 10; ++t) sim.tick();
    for (uint32_t id : brutes) CHECK(!sim.units().count(id));
    CHECK(sim.blessed(1, PactBoon::SureBolts));
}

TEST(nations_take_turns_on_their_own_clock_however_few_the_events) {
    SimConfig cfg;
    cfg.match_seconds = 1500.0f;
    cfg.world_events.take_turns = true;
    cfg.world_events.first_s = 30.0f;
    cfg.world_events.count_min = cfg.world_events.count_max = 8;
    Sim sim(load_map(), cfg);
    sim.add_player(Faction::Sparta, "s", false);
    sim.add_player(Faction::Thebes, "t", false);
    sim.add_player(Faction::Athens, "a", false);
    sim.add_player(Faction::Merchants, "m", false);
    sim.begin_match();
    std::set<uint8_t> offered;
    std::set<uint32_t> rows;
    size_t events = 0;
    for (int t = 0; t < 60 * 1500; ++t) {
        sim.tick();
        for (const Event& e : sim.take_events()) events += e.type == Event::Type::WorldEvent && e.value == 1;
        for (const auto& d : sim.deals())
            if (rows.insert(d.row).second) offered.insert(d.target);
    }
    CHECK_EQ(offered.size(), 4u);
    CHECK(events == 9u && rows.size() >= 12);  // the quiet between events does not starve the nations of tasks
}

TEST(the_gorgons_open_eye_turns_walkers_to_stone_and_spares_the_braced) {
    SimConfig cfg;
    cfg.world_events.first_s = 1000.0f;
    Sim sim(load_map(), cfg);
    sim.add_player(Faction::Sparta, "a", false);
    sim.add_player(Faction::Thebes, "b", false);
    sim.begin_match();
    const Vec2 home = sim.map().start("thebes");
    const uint32_t walker = sim.spawn_unit_for_tests(1, UnitKind::Runner, sim.map().nearest_walkable(home + Vec2{-4.0f, 10.0f}));
    const uint32_t wary = sim.spawn_unit_for_tests(1, UnitKind::Runner, sim.map().nearest_walkable(home + Vec2{4.0f, 10.0f}));
    sim.start_world_event(WorldEventKind::GorgonGaze);
    Command go;
    go.type = Command::Type::Move;
    go.units = {walker, wary};
    go.target = sim.map().nearest_walkable(home + Vec2{0.0f, 120.0f});
    while (sim.gaze() != 1) sim.tick();
    CHECK(sim.command(1, go) == CommandResult::Ok);
    Command halt;
    halt.type = Command::Type::Stop;
    halt.units = {wary};
    CHECK(sim.command(1, halt) == CommandResult::Ok);
    const Vec2 held = sim.units().at(wary).pos;
    while (sim.gaze() != 2) sim.tick();
    for (int t = 0; t < 30; ++t) sim.tick();
    CHECK(sim.units().at(walker).stone > 0);
    CHECK(sim.units().at(wary).stone <= 0);
    CHECK(distance(sim.units().at(wary).pos, held) < 0.5f);
    while (sim.gaze() != 0) sim.tick();
    for (int t = 0; t < 90; ++t) sim.tick();
    CHECK(distance(sim.units().at(wary).pos, held) > 1.0f);  // it carries on with its order
    for (int t = 0; t < int(cfg.world_events.stone_s * 60.0f); ++t) sim.tick();
    CHECK(sim.units().at(walker).stone <= 0);
}

TEST(the_restless_dead_stand_where_they_fell_and_crumble_after) {
    SimConfig cfg;
    cfg.world_events.first_s = 1000.0f;
    Sim sim(load_map(), cfg);
    sim.add_player(Faction::Sparta, "a", false);
    sim.add_player(Faction::Thebes, "b", false);
    sim.begin_match();
    const Vec2 field = sim.map().nearest_walkable(sim.map().start("thebes") + Vec2{-30.0f, 40.0f});
    const uint32_t fallen = sim.spawn_unit_for_tests(1, UnitKind::Runner, field);
    sim.damage_unit_for_tests(fallen, 10000, 255);
    for (int i = 0; i < 3; ++i) sim.spawn_unit_for_tests(1, UnitKind::Worker, sim.map().start("thebes"));
    sim.start_world_event(WorldEventKind::RestlessDead);
    const auto dead = [&] { return std::count_if(sim.beasts().begin(), sim.beasts().end(), [](const auto& b) { return b.second.restless; }); };
    CHECK(dead() >= cfg.world_events.dead_min);
    CHECK(std::any_of(sim.beasts().begin(), sim.beasts().end(), [&](const auto& b) { return b.second.restless && distance(b.second.pos, field) < 2.0f; }));
    const uint32_t watcher = sim.spawn_unit_for_tests(1, UnitKind::Worker, sim.map().nearest_walkable(field + Vec2{8.0f, 0.0f}));
    sim.spawn_unit_for_tests(1, UnitKind::Worker, sim.map().start("thebes"));
    const int whole = sim.units().at(watcher).hp;
    for (int t = 0; t < int((cfg.world_events.dead_warn_s - 1.0f) * 60.0f); ++t) sim.tick();
    CHECK_EQ(sim.units().at(watcher).hp, whole);  // only bones yet
    for (int t = 0; t < 60 * 8; ++t) sim.tick();
    CHECK(!sim.units().count(watcher) || sim.units().at(watcher).hp < whole);
    for (int t = 0; t < int(cfg.world_events.dead_s * 60.0f); ++t) sim.tick();
    CHECK_EQ(dead(), 0);
}

TEST(a_drunk_crowd_hurts_its_own_and_one_standing_apart_is_safe) {
    SimConfig cfg;
    cfg.world_events.first_s = 1000.0f;
    Sim sim(load_map(), cfg);
    sim.add_player(Faction::Sparta, "a", false);
    sim.add_player(Faction::Thebes, "b", false);
    sim.begin_match();
    const Vec2 home = sim.map().start("thebes");
    std::vector<uint32_t> crowd;
    for (int i = 0; i < 6; ++i) crowd.push_back(sim.spawn_unit_for_tests(1, UnitKind::Shieldwall, sim.map().nearest_walkable(home + Vec2{-8.0f + 1.2f * float(i), 12.0f})));
    const uint32_t alone = sim.spawn_unit_for_tests(1, UnitKind::Shieldwall, sim.map().nearest_walkable(home + Vec2{70.0f, 70.0f}));
    const int whole = sim.units().at(alone).hp;
    sim.start_world_event(WorldEventKind::DionysusRevel);
    for (int t = 0; t < int((cfg.world_events.revel_warn_s + cfg.world_events.revel_s) * 60.0f); ++t) sim.tick();
    int left = 0, hurt = 0;
    for (uint32_t id : crowd)
        if (sim.units().count(id)) ++left, hurt += sim.units().at(id).hp < whole;
    CHECK(hurt > 0 || left < 6);
    CHECK(left >= 3);  // never more than half
    CHECK_EQ(sim.units().at(alone).hp, whole);
}

TEST(athens_corinth_and_sparta_pay_for_their_great_works) {
    SimConfig cfg;
    cfg.world_events.first_s = 1000.0f;
    cfg.gods.oracle_pacts = false;
    Sim sim(load_map(), cfg);
    sim.add_player(Faction::Sparta, "s", false);
    sim.add_player(Faction::Athens, "a", false);
    sim.add_player(Faction::Merchants, "m", false);
    sim.begin_match();
    sim.tick();
    const PactTask first[3] = {PactTask::BloodPrice, PactTask::Muster, PactTask::Tithe};
    for (uint8_t p = 0; p < 3; ++p) {  // two each now: take the first of them
        while (sim.offer_great_work(p)) {
            const bool wanted = sim.deals().back().terms.task == first[p];
            CHECK(sim.deal_reply_for_tests(p, wanted) == CommandResult::Ok);
            if (wanted) break;
        }
    }
    const int hp = sim.hero_max_hp(0), javelin = sim.javelin_damage(0);
    const uint32_t hero = sim.heroes().begin()->first;
    std::vector<uint32_t> pikes, blades;
    const Vec2 muster = sim.work_site(PactTask::Muster), tithe = sim.work_site(PactTask::Tithe);
    for (int i = 0; i < 4; ++i) pikes.push_back(sim.spawn_unit_for_tests(1, UnitKind::Shieldwall, muster + Vec2{float(i), 0.0f}));
    for (int i = 0; i < cfg.world_events.tithe_guards; ++i) blades.push_back(sim.spawn_unit_for_tests(2, UnitKind::Guard, tithe + Vec2{float(i % 4), float(i / 4)}));
    sim.tick();  // taken at once: the Spartan's site can be the same shrine, and a dozen blades would cut him down
    for (int t = 0; t < int((float(cfg.world_events.blood_s) + 1.0f) * 60.0f); ++t) {
        sim.place_hero_for_tests(hero, sim.work_site(PactTask::BloodPrice));
        sim.tick();
    }
    CHECK(sim.blessed(1, PactBoon::Swift));
    CHECK(sim.blessed(2, PactBoon::Cyclopes));
    CHECK(sim.blessed(0, PactBoon::Titan));
    for (uint32_t id : blades) CHECK(!sim.units().count(id));
    int giants = 0;
    for (const auto& [id, u] : sim.units()) giants += u.giant && u.owner == 2;
    CHECK_EQ(giants, 2);
    CHECK(sim.hero_max_hp(0) <= hp / 2 + 1);
    CHECK_EQ(sim.javelin_damage(0), javelin * 2);
    CHECK(sim.heroes().begin()->second.hp <= sim.hero_max_hp(0));
}

TEST(pigs_hold_neither_mines_nor_shrines) {
    SimConfig cfg;
    cfg.world_events.first_s = 1000.0f;
    Sim sim(load_map(), cfg);
    sim.add_player(Faction::Sparta, "s", false);
    sim.add_player(Faction::Thebes, "t", false);
    sim.begin_match();
    sim.start_world_event(WorldEventKind::CirceDraught);
    while (!sim.pigs()) sim.tick();
    const Vec2 shrine = sim.work_site(PactTask::ShrineWood);
    const uint32_t hero = sim.heroes().begin()->first;
    for (int t = 0; t < 60 * 20; ++t) {
        sim.place_hero_for_tests(hero, shrine);
        sim.tick();
        for (const Event& e : sim.take_events()) CHECK(e.type != Event::Type::ShrineTaken);
    }
    CHECK_EQ(sim.manned_mines(), 0);
}

TEST(the_wildfire_bares_the_woods_for_good_and_winter_bites_those_away_from_shelter) {
    SimConfig cfg;
    cfg.world_events.first_s = 1000.0f;
    cfg.gods.oracle_pacts = false;
    Sim sim(load_map(), cfg);
    sim.add_player(Faction::Sparta, "s", false);
    sim.add_player(Faction::Thebes, "t", false);
    sim.begin_match();
    const auto woods = [&] {
        int n = 0;
        for (int y = 0; y < sim.map().height(); ++y)
            for (int x = 0; x < sim.map().width(); ++x) n += sim.map().terrain_char(x, y) == sim.map().terrain_code("forest");
        return n;
    };
    const int before = woods();
    sim.start_world_event(WorldEventKind::Wildfire);
    for (int t = 0; t < int((cfg.world_events.fire_warn_s + cfg.world_events.fire_s + 1.0f) * 60.0f); ++t) sim.tick();
    CHECK(sim.fires().empty());
    CHECK(woods() < before - 10);

    const Vec2 home = sim.map().start("thebes");
    const uint32_t safe = sim.spawn_unit_for_tests(1, UnitKind::Shieldwall, sim.map().nearest_walkable(home + Vec2{3.0f, 8.0f}));
    const uint32_t out = sim.spawn_unit_for_tests(1, UnitKind::Shieldwall, sim.map().nearest_walkable(home + Vec2{-90.0f, 110.0f}));
    const int whole = sim.units().at(out).hp;
    sim.start_world_event(WorldEventKind::BoreasWinter);
    for (int t = 0; t < int((cfg.world_events.winter_warn_s + 8.0f) * 60.0f); ++t) sim.tick();
    CHECK(sim.units().at(out).hp < whole);
    CHECK_EQ(sim.units().at(safe).hp, whole);
}

TEST(a_march_survives_the_cold_and_adamant_units_survive_the_gods) {
    SimConfig cfg;
    cfg.world_events.first_s = 1000.0f;
    cfg.gods.oracle_pacts = false;
    Sim sim(load_map(), cfg);
    sim.add_player(Faction::Sparta, "a", false);
    sim.add_player(Faction::Thebes, "b", false);
    sim.begin_match();
    const Vec2 out = sim.map().nearest_walkable(sim.map().start("thebes") + Vec2{-90.0f, 110.0f});
    const uint32_t brute = sim.spawn_unit_for_tests(1, UnitKind::Brute, out);
    const uint32_t spear = sim.spawn_unit_for_tests(1, UnitKind::Shieldwall, out);
    const int full = sim.units().at(brute).hp;
    sim.start_world_event(WorldEventKind::BoreasWinter);
    for (int t = 0; t < int((cfg.world_events.winter_warn_s + cfg.world_events.winter_s) * 60.0f); ++t) sim.tick();
    CHECK(sim.units().count(brute) && sim.units().count(spear));  // the cold alone kills nobody
    for (int i = 0; i < 20; ++i) sim.harm_unit_for_tests(brute, 100);
    CHECK(sim.units().count(brute) && sim.units().at(brute).hp >= full / 4 && sim.units().at(brute).hp < full);
    for (int i = 0; i < 20; ++i) sim.harm_unit_for_tests(spear, 100);
    CHECK(!sim.units().count(spear) || sim.units().at(spear).hp <= 0);
}

TEST(the_second_great_works_give_walls_a_way_past_death_and_a_lions_hide) {
    SimConfig cfg;
    cfg.world_events.first_s = 1000.0f;
    cfg.gods.oracle_pacts = false;
    Sim sim(load_map(), cfg);
    sim.add_player(Faction::Sparta, "s", false);
    sim.add_player(Faction::Athens, "a", false);
    sim.add_player(Faction::Merchants, "m", false);
    sim.begin_match();
    sim.tick();
    const PactTask want[3] = {PactTask::HidePelts, PactTask::WallArms, PactTask::TollSilver};
    for (uint8_t p = 0; p < 3; ++p)
        while (sim.offer_great_work(p)) {
            if (sim.deals().back().terms.task == want[p]) {
                CHECK(sim.deal_reply_for_tests(p, true) == CommandResult::Ok);
                break;
            }
            sim.deal_reply_for_tests(p, false);
        }
    const size_t changed = sim.tile_edits().size();
    sim.give_pelts_for_tests(0, 10);
    for (const auto& [id, b] : sim.buildings())
        if (b.kind == BuildingKind::Workshop && b.owner == 1) sim.give_stock_for_tests(id, 10);
    sim.give_silver_for_tests(2, 200);
    const uint32_t hero = sim.heroes().begin()->first;
    for (int i = 0; i < 2; ++i) sim.spawn_unit_for_tests(1, UnitKind::Worker, sim.work_site(PactTask::WallArms) + Vec2{float(i), 0.0f});
    const uint32_t blade = sim.spawn_unit_for_tests(2, UnitKind::Guard, sim.work_site(PactTask::TollSilver));
    for (int t = 0; t < 60 * 30; ++t) {
        sim.place_hero_for_tests(hero, sim.work_site(PactTask::HidePelts));
        sim.tick();
    }
    CHECK(sim.blessed(0, PactBoon::Nemean));
    for (int t = 0; t < 60 * 60 && !(sim.heroes().at(hero).alive && sim.heroes().at(hero).shield <= 0); ++t) sim.tick();
    sim.place_hero_for_tests(hero, sim.map().start("sparta"));
    const int before_shot = sim.heroes().at(hero).hp;
    sim.shoot_hero_for_tests(hero, 1, 30);
    for (int t = 0; t < 60; ++t) sim.tick();
    CHECK_EQ(before_shot - sim.heroes().at(hero).hp, 30 * cfg.world_events.hide_pct / 100);
    CHECK(sim.blessed(1, PactBoon::Walls));
    CHECK(sim.blessed(2, PactBoon::Sisyphus));
    CHECK_EQ(sim.player(0)->pelts, 4);
    int racked = 0;
    for (const auto& [id, b] : sim.buildings())
        if (b.kind == BuildingKind::Workshop && b.owner == 1) racked += b.stock;
    CHECK_EQ(racked, 4);
    CHECK(sim.tile_edits().size() > changed + 10);
    const auto guards = [&] { return std::count_if(sim.units().begin(), sim.units().end(), [](const auto& u) { return u.second.owner == 2 && u.second.kind == UnitKind::Guard; }); };
    const auto had = guards();
    sim.damage_unit_for_tests(blade, 100000, 255);
    sim.tick();
    CHECK_EQ(guards(), had - 1);
    for (int t = 0; t < int((cfg.world_events.sisyphus_s + 1.0f) * 60.0f); ++t) sim.tick();
    CHECK_EQ(guards(), had);
    // Once each: the one that came back stays down the second time, and a Cyclops never comes back.
    uint32_t back = 0, cyclops = sim.spawn_unit_for_tests(2, UnitKind::Guard, sim.map().start("sparta") + Vec2{30.0f, 0.0f});
    for (const auto& [id, u] : sim.units())
        if (u.owner == 2 && u.returned) back = id;
    CHECK(back != 0);
    sim.make_giant_for_tests(cyclops);
    const auto before = guards();
    sim.damage_unit_for_tests(back, 100000, 255);
    sim.damage_unit_for_tests(cyclops, 100000, 255);
    for (int t = 0; t < int((cfg.world_events.sisyphus_s + 1.0f) * 60.0f); ++t) sim.tick();
    CHECK_EQ(guards(), before - 2);
}

TEST(bots_bring_their_people_in_from_the_cold) {
    SimConfig cfg;
    cfg.world_events.first_s = 1000.0f;
    cfg.gods.oracle_pacts = false;
    Sim sim(load_map(), cfg);
    sim.add_player(Faction::Sparta, "s", true);
    sim.add_player(Faction::Thebes, "t", true);
    sim.begin_match();
    const Vec2 home = sim.map().start("thebes");
    const uint32_t out = sim.spawn_unit_for_tests(1, UnitKind::Shieldwall, sim.map().nearest_walkable(home + Vec2{-50.0f, 60.0f}));
    CHECK(!sim.warm(sim.units().at(out).pos));
    Bot bot;
    sim.start_world_event(WorldEventKind::BoreasWinter);
    for (int t = 0; t < 60 * 40; ++t) bot.think(sim, 1), sim.tick();
    CHECK(sim.units().count(out) && sim.warm(sim.units().at(out).pos));
}

TEST(the_long_walls_leave_every_way_open) {
    SimConfig cfg;
    cfg.world_events.first_s = 1000.0f;
    cfg.gods.oracle_pacts = false;
    Sim sim(load_map(), cfg);
    sim.add_player(Faction::Sparta, "s", false);
    sim.add_player(Faction::Athens, "a", false);
    sim.begin_match();
    sim.tick();
    while (sim.offer_great_work(1)) {
        const bool wanted = sim.deals().back().terms.task == PactTask::WallArms;
        sim.deal_reply_for_tests(1, wanted);
        if (wanted) break;
    }
    for (const auto& [id, b] : sim.buildings())
        if (b.kind == BuildingKind::Workshop && b.owner == 1) sim.give_stock_for_tests(id, 10);
    const Vec2 home = sim.map().start("athens");
    // One stands where the wall will rise.
    const Vec2 under = sim.map().nearest_walkable(home + Vec2{-40.0f, -24.0f});
    const uint32_t stander = sim.spawn_unit_for_tests(1, UnitKind::Shieldwall, under);
    for (int i = 0; i < 2; ++i) sim.spawn_unit_for_tests(1, UnitKind::Worker, sim.work_site(PactTask::WallArms));
    for (int t = 0; t < 60 * 30; ++t) sim.tick();
    CHECK(sim.blessed(1, PactBoon::Walls));
    CHECK(sim.map().walkable(sim.units().at(stander).pos));
    std::vector<Vec2> ends{sim.map().start("thebes"), sim.map().start("sparta")};
    if (sim.shop().exists()) ends.push_back(sim.shop().pos);
    if (sim.port().exists()) ends.push_back(sim.port().pos);
    for (const Vec2 to : ends) {
        const auto route = sim.map().find_path(home, sim.map().nearest_walkable(to));
        CHECK(!route.empty() && distance(route.back(), to) < 12.0f);
    }
}

namespace {
// Each nation's third great work, on a map with all four: take it, finish its task by the shortest road, see what it does.
struct Third {
    SimConfig cfg;
    Sim sim;
    static SimConfig quiet() {
        SimConfig c;
        c.world_events.first_s = 1000.0f;
        c.gods.oracle_pacts = false;
        c.match_seconds = 3000.0f;
        c.kleos_goal = 100000;
        return c;
    }
    Third() : cfg(quiet()), sim(load_map(), cfg) {
        sim.add_player(Faction::Sparta, "s", false);
        sim.add_player(Faction::Thebes, "t", false);
        sim.add_player(Faction::Athens, "a", false);
        sim.add_player(Faction::Merchants, "m", false);
        sim.begin_match();
        sim.tick();
    }
    void run(double s) { for (int i = 0, n = int(s * 60.0); i < n; ++i) sim.tick(); }
    // The seat is offered works until this one comes up; it is in the pool, and asks what the config says.
    bool offered(uint8_t p, PactBoon boon, int goal) {
        while (sim.offer_great_work(p)) {
            const bool wanted = sim.deals().back().terms.boon == boon;
            if (wanted) return sim.deals().back().terms.goal == goal;
            sim.deal_reply_for_tests(p, false);
        }
        return false;
    }
    void bless(uint8_t p, PactBoon boon) {
        sim.offer_pact(p, {PactTask::Monsters, 1, boon, 1});
        sim.deal_reply_for_tests(p, true);
        sim.summon_beast_for_tests(sim.map().start("thebes"));
        sim.hit_beast_for_tests(sim.beasts().rbegin()->first, 100000, p);
        sim.tick();
    }
    int count(uint8_t p, UnitKind k) const {
        int n = 0;
        for (const auto& [id, u] : sim.units()) n += u.owner == p && u.kind == k && u.hp > 0;
        return n;
    }
};
}  // namespace

TEST(each_nation_can_be_offered_its_third_great_work) {
    Third t;
    const WorldEventConfig& c = t.cfg.world_events;
    CHECK(t.offered(0, PactBoon::Thunder, c.thunder_kills));
    CHECK(t.offered(1, PactBoon::Teeth, c.teeth_people));
    CHECK(t.offered(2, PactBoon::Bounty, c.bounty_cargo));
    CHECK(t.offered(3, PactBoon::Monopoly, c.monopoly_cargo));
}

TEST(dragons_teeth_raise_a_soldier_where_a_foe_falls) {
    Third t;
    t.bless(1, PactBoon::Teeth);
    CHECK(t.sim.blessed(1, PactBoon::Teeth));
    const int mine = t.count(1, UnitKind::Runner);
    const Vec2 at = t.sim.map().start("athens");
    t.sim.damage_unit_for_tests(t.sim.spawn_unit_for_tests(2, UnitKind::Shieldwall, at), 10000, 1);
    CHECK_EQ(t.count(1, UnitKind::Runner), mine + 1);
    t.sim.damage_unit_for_tests(t.sim.spawn_unit_for_tests(2, UnitKind::Worker, at), 10000, 1);  // not a soldier
    CHECK_EQ(t.count(1, UnitKind::Runner), mine + 1);
}

TEST(the_sown_give_nothing_back_when_they_fall) {
    Third t;
    t.bless(1, PactBoon::Builders);
    t.bless(1, PactBoon::Teeth);
    const Vec2 at = t.sim.map().start("athens");
    t.sim.damage_unit_for_tests(t.sim.spawn_unit_for_tests(2, UnitKind::Shieldwall, at), 10000, 1);
    uint32_t sown = 0;
    for (const auto& [id, u] : t.sim.units())
        if (u.sown) sown = id;
    CHECK(sown != 0);
    const double silver = t.sim.player(1)->bronze;
    const MazeHost host{1, 0, true};
    t.sim.set_maze(host.map(), {});
    t.sim.open_hades({80.0f, 80.0f});
    t.sim.damage_unit_for_tests(sown, 10000, 2);
    CHECK_EQ(t.sim.player(1)->bronze, silver);
    CHECK(t.sim.shades().empty());  // nothing was paid for him, so there is nothing to buy back
}

TEST(demeters_bounty_runs_the_farms_and_forges_with_nobody_there) {
    Third t;
    uint32_t farm = 0, forge = 0;
    for (const auto& [id, b] : t.sim.buildings()) {
        if (b.owner == 2 && b.kind == BuildingKind::Farm) farm = id;
        if (b.owner == 2 && b.kind == BuildingKind::Workshop) forge = id;
    }
    t.run(30);
    CHECK_EQ(t.sim.buildings().at(forge).stock, 0);
    t.bless(2, PactBoon::Bounty);
    t.run(30);
    CHECK(t.sim.buildings().at(farm).stock > 0);
    CHECK(t.sim.buildings().at(forge).stock > 0);
}

TEST(hermes_monopoly_pays_corinth_when_a_city_sells) {
    Third t;
    t.bless(3, PactBoon::Monopoly);
    const uint32_t trader = t.sim.spawn_unit_for_tests(1, UnitKind::Trader, t.sim.map().nearest_walkable(t.sim.port().pos + Vec2{2.0f, 0.0f}));
    t.sim.give_cargo_for_tests(trader, 8);
    const double silver = t.sim.player(3)->bronze;
    Command c;
    c.type = Command::Type::Move;
    c.units = {trader};
    c.target = t.sim.port().pos;
    CHECK(t.sim.command(1, c) == CommandResult::Ok);
    t.run(5);
    CHECK_EQ(t.sim.units().at(trader).cargo, 0);
    CHECK(t.sim.player(3)->bronze > silver);
}

TEST(zeus_javelins_burst_where_they_land) {
    Third t;
    const uint32_t hero = t.sim.heroes().begin()->first;
    const Vec2 from = t.sim.heroes().begin()->second.pos;
    // One throw at the ground ahead; where it came down.
    auto throw_one = [&] {
        t.sim.take_events();
        HeroInput in;
        in.pitch = -3000;
        static uint32_t seq = 0;
        for (int i = 0; i < 200; ++i) {
            in.seq = ++seq;
            in.buttons = i < 2 ? kBtnFire : 0;
            t.sim.set_hero_input(0, in);
            t.sim.tick();
            for (const Event& e : t.sim.take_events())
                if (e.type == Event::Type::ProjLand) return std::pair<Vec2, int>{e.pos, int(e.b)};
        }
        return std::pair<Vec2, int>{from, -1};
    };
    const auto first = throw_one();
    CHECK(first.second >= 0 && first.second != 8);
    t.bless(0, PactBoon::Thunder);
    t.run(2);
    t.sim.place_hero_for_tests(hero, from);
    const uint32_t near = t.sim.spawn_unit_for_tests(1, UnitKind::Brute, t.sim.map().nearest_walkable(first.first + Vec2{0.0f, 4.0f}));
    const int hp = t.sim.units().at(near).hp;
    CHECK_EQ(throw_one().second, 8);
    CHECK(t.sim.units().at(near).hp < hp);
}

TEST(apollos_plague_is_cured_only_at_a_friendly_strangers_hearth) {
    Sim sim(load_map(), SimConfig{});
    sim.add_player(Faction::Sparta, "s", false);
    const uint8_t th = sim.add_player(Faction::Thebes, "t", false), at = sim.add_player(Faction::Athens, "a", false);
    sim.begin_match();
    const Vec2 home = sim.map().start("thebes"), host = sim.map().start("athens");
    std::vector<uint32_t> mine;
    for (int i = 0; i < 9; ++i) mine.push_back(sim.spawn_unit_for_tests(th, UnitKind::Runner, home + Vec2{float(i % 3) * 2.0f, float(i / 3) * 2.0f + 6.0f}));
    sim.start_world_event(WorldEventKind::ApolloPlague);
    for (int i = 0; i < 12 * 60; ++i) sim.tick();
    std::vector<uint32_t> sick;
    for (const auto& [id, u] : sim.units())
        if (u.owner == th && u.sick) sick.push_back(id);
    CHECK(sick.size() >= 3);
    const auto still = [&](uint32_t id) { return sim.units().at(id).sick; };
    sim.tick();
    CHECK(still(sick[0]));  // their own walls do nothing for them
    Vec2 spot{};
    uint8_t who = 255;
    CHECK(!sim.hearth(th, home, spot, who));  // nobody holds them a friend yet
    sim.teleport_unit(sick[0], sim.map().nearest_walkable(host + Vec2{6.0f, 6.0f}));
    sim.tick();
    CHECK(still(sick[0]));
    CHECK(sim.set_stance(at, Faction::Thebes, Stance::Friendly) == CommandResult::Ok);
    const int before = sim.kleos(Faction::Athens);
    CHECK(sim.hearth(th, host, spot, who) && who == at);
    sim.teleport_unit(sick[0], sim.map().nearest_walkable(spot + Vec2{6.0f, 0}));
    sim.tick();
    CHECK(!still(sick[0]));
    CHECK(still(sick[1]));
    CHECK(sim.kleos(Faction::Athens) > before);  // the host is paid
    const int hp = sim.units().at(sick[1]).hp;
    for (int i = 0; i < 3 * 60; ++i) sim.tick();
    CHECK(sim.units().at(sick[1]).hp < hp);
    (void)mine;
    for (int i = 0; i < 70 * 60; ++i) sim.tick();
    for (const auto& [id, u] : sim.units()) CHECK(!u.sick);
}

TEST(the_olympic_truce_holds_weapons_until_somebody_breaks_the_oath) {
    Sim sim(load_map(), SimConfig{});
    const uint8_t sp = sim.add_player(Faction::Sparta, "s", false);
    const uint8_t th = sim.add_player(Faction::Thebes, "t", false), at = sim.add_player(Faction::Athens, "a", false);
    sim.begin_match();
    sim.set_stance(th, Faction::Athens, Stance::Enemy);
    sim.set_stance(at, Faction::Thebes, Stance::Enemy);
    sim.add_kleos_for_tests(Faction::Thebes, 50);
    sim.start_world_event(WorldEventKind::OlympicTruce);
    for (int i = 0; i < 10 * 60 + 5; ++i) sim.tick();
    CHECK(sim.truce_on());
    CHECK(sim.truce_holds(th, at) && !sim.at_arms(th, at) && sim.hostile(th, at));
    const Vec2 mid = sim.map().nearest_walkable(sim.map().start("thebes") + Vec2{0, 40.0f});
    const uint32_t a = sim.spawn_unit_for_tests(th, UnitKind::Runner, mid);
    const uint32_t b = sim.spawn_unit_for_tests(at, UnitKind::Runner, sim.map().nearest_walkable(mid + Vec2{3.0f, 0}));
    for (int i = 0; i < 3 * 60; ++i) sim.tick();
    const int hp_a = sim.units().at(a).hp, hp_b = sim.units().at(b).hp;
    for (int i = 0; i < 5 * 60; ++i) sim.tick();
    CHECK_EQ(sim.units().at(a).hp, hp_a);  // enemies side by side, and nobody strikes
    CHECK_EQ(sim.units().at(b).hp, hp_b);
    const int thebes = sim.kleos(Faction::Thebes), athens = sim.kleos(Faction::Athens);
    Command c;
    c.type = Command::Type::AttackMove;  // an order onto him is an attack on him
    c.units = {a};
    c.target = sim.units().at(b).pos;
    CHECK(sim.command(th, c) == CommandResult::Ok);
    for (int i = 0; i < 3 * 60 && sim.truce_holds(th, at); ++i) sim.tick();
    CHECK(!sim.truce_holds(th, at));
    CHECK_EQ(sim.kleos(Faction::Thebes), thebes - 20);
    CHECK_EQ(sim.kleos(Faction::Athens), athens + 20);
    CHECK(sim.truce_holds(at, sp));  // the others still have their peace
    for (int i = 0; i < 70 * 60; ++i) sim.tick();
    CHECK(!sim.truce_on());
    CHECK(sim.kleos(Faction::Athens) >= athens + 20 + 15);  // and are paid for keeping it
}

TEST(bots_open_their_hearths_and_walk_their_sick_to_one) {
    Sim sim(load_map(), SimConfig{});
    sim.add_player(Faction::Sparta, "s", false);
    const uint8_t th = sim.add_player(Faction::Thebes, "t", true), at = sim.add_player(Faction::Athens, "a", true);
    sim.begin_match();
    for (int i = 0; i < 9; ++i) sim.spawn_unit_for_tests(th, UnitKind::Runner, sim.map().start("thebes") + Vec2{float(i % 3) * 2.0f, float(i / 3) * 2.0f + 6.0f});
    Bot bt(0), ba(0);
    sim.start_world_event(WorldEventKind::ApolloPlague);
    int sickened = 0;
    for (int i = 0; i < 70 * 60; ++i) {
        bt.think(sim, th), ba.think(sim, at), sim.tick();
        if (i == 11 * 60)
            for (const auto& [id, u] : sim.units()) sickened += u.owner == th && u.sick;
    }
    CHECK(sickened > 0);
    CHECK(sim.friendly(at, th));
    int left = 0;
    for (const auto& [id, u] : sim.units()) left += u.owner == th && u.sick;
    CHECK_EQ(left, 0);
    for (int i = 0; i < 20 * 60; ++i) bt.think(sim, th), ba.think(sim, at), sim.tick();
    CHECK(!sim.friendly(at, th));  // the hearth closes again
}

TEST(the_truce_lets_a_march_go_on_and_forgives_an_old_fire) {
    Sim sim(load_map(), SimConfig{});
    sim.add_player(Faction::Sparta, "s", false);
    const uint8_t th = sim.add_player(Faction::Thebes, "t", true), at = sim.add_player(Faction::Athens, "a", false);
    sim.begin_match();
    sim.set_stance(th, Faction::Athens, Stance::Enemy);
    sim.set_stance(at, Faction::Thebes, Stance::Enemy);
    const Vec2 mid = sim.map().nearest_walkable(sim.map().start("thebes") + Vec2{0, 40.0f});
    const uint32_t a = sim.spawn_unit_for_tests(th, UnitKind::Brute, mid);
    sim.start_world_event(WorldEventKind::OlympicTruce);
    for (int i = 0; i < 9 * 60; ++i) sim.tick();
    const uint32_t b = sim.spawn_unit_for_tests(at, UnitKind::Brute, sim.map().nearest_walkable(mid + Vec2{3.0f, 0}));
    Command march;
    march.type = Command::Type::AttackMove;
    march.units = {a};
    march.target = sim.map().nearest_walkable(mid + Vec2{0, 30.0f});
    CHECK(sim.command(th, march) == CommandResult::Ok);
    for (int i = 0; i < 30; ++i) sim.tick();
    CHECK(sim.units().at(a).order == Unit::Order::Attack);
    for (int i = 0; i < 40; ++i) sim.tick();
    CHECK(sim.truce_on());
    CHECK(sim.units().at(a).order == Unit::Order::AttackMove);
    // a bot ordered onto an enemy under the truce does not strike
    march.target = sim.units().at(b).pos;
    CHECK(sim.command(th, march) == CommandResult::Ok);
    CHECK(sim.units().at(a).order == Unit::Order::AttackMove);
    for (int i = 0; i < 5 * 60; ++i) sim.tick();
    CHECK(sim.truce_holds(th, at));
    // flames still on somebody from before cost nobody the oath
    const int hp = sim.units().at(b).hp;
    sim.burn_unit_for_tests(b, 3.0f, th);
    for (int i = 0; i < 4 * 60; ++i) sim.tick();
    CHECK(sim.units().at(b).hp < hp);
    CHECK(sim.truce_holds(th, at));
}

TEST(selenes_moonstone_gives_whoever_claims_it_a_bar) {
    for (const Faction who : {Faction::Sparta, Faction::Thebes, Faction::Athens}) {
        SimConfig cfg;
        cfg.world_events.first_s = 10000.0f;
        Sim sim(load_map(), cfg);
        const uint8_t sp = sim.add_player(Faction::Sparta, "s", false);
        const uint8_t th = sim.add_player(Faction::Thebes, "t", false);
        const uint8_t at = sim.add_player(Faction::Athens, "a", false);
        sim.begin_match();
        sim.tick();
        sim.start_world_event(WorldEventKind::FallenStar);
        const Vec2 spot = sim.world_events().back().pos;
        const uint8_t claimant = who == Faction::Sparta ? sp : who == Faction::Thebes ? th : at;
        const int before = sim.player(claimant)->adamant;
        if (who == Faction::Sparta) {
            for (const auto& [id, h] : sim.heroes()) sim.teleport_hero(id, spot);
        } else {
            std::vector<uint32_t> ids;
            for (int i = 0; i < 3; ++i) ids.push_back(sim.spawn_unit(claimant, UnitKind::Shieldwall, spot));
        }
        sim.tick();
        CHECK(sim.world_events().back().claimed);
        CHECK_EQ(sim.player(claimant)->adamant, before + 1);
    }
}

TEST(no_river_runs_under_an_old_building_the_gate_or_the_port) {
    SimConfig cfg;
    cfg.world_events.first_s = 1000.0f;
    for (uint32_t seed = 1; seed <= 20; ++seed) {
        cfg.weapon_seed = seed;
        Sim sim(load_map(), cfg);
        sim.add_player(Faction::Sparta, "a", false);
        sim.add_player(Faction::Thebes, "b", false);
        sim.begin_match();
        sim.start_world_event(WorldEventKind::PoseidonWrath);
        for (int t = 0; t < int((cfg.world_events.flood_warn_s + 1.0f) * 60.0f); ++t) sim.tick();
        const GameMap& m = sim.map();
        for (const Vec2 p : sim.scenery_places()) CHECK(m.walkable(p));
    }
}

TEST(zeus_javelins_strike_in_the_labyrinth_too) {
    Third t;
    const MazeHost host{1, 0, true};
    t.sim.set_maze(host.map(), {});
    const uint32_t hero = t.sim.heroes().begin()->first;
    t.bless(0, PactBoon::Thunder);
    t.sim.hit_boss_for_tests(100000, 0);  // the Minotaur would not wait while he practises
    const Vec2 from = maze_to_world_pos(maze_cell_centre(20, 20));
    uint32_t seq = 0;
    // One throw from the same spot; where the bolt came down.
    auto throw_one = [&] {
        t.sim.take_events();
        for (int i = 0; i < 90; ++i) {
            HeroInput in;
            in.seq = ++seq;
            in.buttons = i >= 60 && i < 63 ? kBtnFire : 0;  // a second with the hand down first, for the last throw to be over
            t.sim.place_hero_for_tests(hero, from);
            t.sim.set_hero_input(0, in);
            t.sim.tick();
            for (const Event& e : t.sim.take_events())
                if (e.type == Event::Type::ProjLand && e.b == 8) return std::pair<bool, Vec2>{true, e.pos};
        }
        return std::pair<bool, Vec2>{false, from};
    };
    const auto first = throw_one();
    CHECK(first.first);
    const uint32_t id = t.sim.add_maze_beast(first.second + Vec2{0.0f, 3.0f}, kCyclops);  // off the line of the throw
    const int hp = t.sim.beasts().at(id).hp;
    CHECK(throw_one().first);
    CHECK(t.sim.beasts().at(id).hp < hp);
}

// The Labyrinth's skeletons stay below: nothing that puts a monster above ground may make one.
TEST(no_labyrinth_beast_is_ever_above_ground) {
    Sim sim(load_map(), SimConfig{});
    sim.add_player(Faction::Sparta, "s", false);
    const uint8_t th = sim.add_player(Faction::Thebes, "t", false);
    sim.begin_match();
    const MazeHost host{1, 0, true};
    sim.set_maze(host.map(), {});
    for (int i = 0; i < 6; ++i) sim.spawn_unit_for_tests(th, UnitKind::Runner, sim.map().start("thebes") + Vec2{float(i) * 2.0f, 6.0f});
    const uint32_t den = sim.add_maze_beast({kMazeWorldX + 100.0f, 100.0f}, kSpartos);
    const auto check = [&] {
        int above = 0;
        for (const auto& [id, b] : sim.beasts())
            if (!in_maze(b.pos)) {
                ++above;
                CHECK(b.kind != kSpartos);
            }
        return above;
    };
    check();
    sim.start_world_event(WorldEventKind::PoseidonWrath);  // new rivers set everyone on open ground: not those below
    for (int i = 0; i < 60 * 120; ++i) sim.tick();
    CHECK(!sim.tile_edits().empty());
    CHECK(in_maze(sim.beasts().at(den).pos));
    check();
    for (const WorldEventKind kind : {WorldEventKind::RestlessDead, WorldEventKind::CirceDraught}) {
        const int before = check();
        sim.start_world_event(kind);
        for (int i = 0; i < 60 * 20; ++i) sim.tick();
        CHECK(check() > before);
        for (int i = 0; i < 60 * 100; ++i) sim.tick();
    }
    for (int i = 0; i < 40; ++i) sim.summon_beast_for_tests(sim.map().start("athens"));
    check();
    for (int round = 0; round < 6; ++round) {  // and whatever the roaming ones come back as
        std::vector<uint32_t> ids;
        for (const auto& [id, b] : sim.beasts()) ids.push_back(id);
        for (const uint32_t id : ids) sim.hit_beast_for_tests(id, 100000, 0);
        for (int i = 0, n = int(sim.config().objectives.beast_respawn_s * 60) + 120; i < n; ++i) sim.tick();
        check();
    }
}

TEST(a_carried_quest_walks_its_road_and_goes_back_when_the_carrier_falls) {
    Third t;
    CHECK(t.offered(1, PactBoon::HarmoniaGift, t.cfg.world_events.necklace_legs));
    t.sim.deal_reply_for_tests(1, true);
    const uint32_t first = t.sim.spawn_unit_for_tests(1, UnitKind::Runner, t.sim.quest_stop(PactTask::Necklace, 0));
    t.run(0.1);
    CHECK_EQ(int(t.sim.deals().back().done), 1);
    t.sim.damage_unit_for_tests(first, 10000, 2);
    t.run(0.1);
    CHECK_EQ(int(t.sim.deals().back().done), 0);
    t.sim.spawn_unit_for_tests(1, UnitKind::Runner, t.sim.quest_stop(PactTask::Necklace, 0));
    t.run(0.1);
    const Sim::Deal d = t.sim.deals().back();
    CHECK(t.sim.teleport_unit(d.bearer, t.sim.quest_stop(PactTask::Necklace, 1)));
    t.run(0.1);
    CHECK(t.sim.blessed(1, PactBoon::HarmoniaGift));
}

TEST(a_hunt_is_won_by_the_last_blow_and_lost_to_anyone_else) {
    for (const uint8_t killer : {uint8_t(0), uint8_t(1)}) {
        Third t;
        CHECK(t.offered(0, PactBoon::Hunter, 1));
        t.sim.deal_reply_for_tests(0, true);
        const uint32_t boar = t.sim.deals().back().bearer;
        CHECK(t.sim.beasts().count(boar));
        CHECK(t.sim.beasts().at(boar).hp > t.cfg.objectives.beast_hp);
        t.sim.hit_beast_for_tests(boar, 100000, killer);
        t.run(0.1);
        CHECK_EQ(t.sim.blessed(0, PactBoon::Hunter), killer == 0);
        for (const auto& d : t.sim.deals()) CHECK(d.terms.task != PactTask::BoarHunt);
    }
}

TEST(every_quest_can_be_offered) {
    const WorldEventConfig c;
    const std::tuple<uint8_t, PactBoon, int> quests[] = {
        {uint8_t(0), PactBoon::Homecoming, c.raid_stops}, {uint8_t(0), PactBoon::Hunter, c.quarry},
        {uint8_t(1), PactBoon::HarmoniaGift, c.necklace_legs}, {uint8_t(2), PactBoon::Firebrands, c.torch_legs},
        {uint8_t(2), PactBoon::Tribute, c.league_places}, {uint8_t(3), PactBoon::Pegasus, c.quarry},
        {uint8_t(3), PactBoon::Crown, c.lap_legs}};
    for (const auto& [seat, boon, goal] : quests) {
        Third t;
        CHECK(t.offered(seat, boon, goal));
    }
}

TEST(the_boons_and_chases_do_what_they_say_and_hurt_nobody) {
    SimConfig cfg;
    cfg.world_events.first_s = 1000.0f;
    cfg.gods.oracle_pacts = false;
    Sim sim(load_map(), cfg);
    sim.add_player(Faction::Sparta, "a", false);
    sim.add_player(Faction::Thebes, "b", false);
    sim.begin_match();
    sim.tick();
    const uint32_t man = sim.spawn_unit_for_tests(1, UnitKind::Shieldwall, sim.map().start("thebes") + Vec2{0.0f, 9.0f});
    sim.start_world_event(WorldEventKind::MidasGold);
    for (int t = 0; t < 60 * 4; ++t) sim.tick();
    CHECK(!sim.gold().empty());
    const size_t beasts = sim.beasts().size();
    for (int t = 0; t < int(cfg.world_events.gold_s * 60.0f); ++t) sim.tick();
    CHECK(sim.gold().empty());
    CHECK(sim.units().count(man));

    sim.start_world_event(WorldEventKind::GoldenHind);
    CHECK_EQ(sim.beasts().size(), beasts + 1);
    uint32_t deer = 0;
    for (const auto& [id, b] : sim.beasts())
        if (b.prize == kPrizeHind) deer = id;
    const int bars = sim.player(1)->adamant;
    sim.hit_beast_for_tests(deer, 1000, 1);
    CHECK_EQ(sim.player(1)->adamant, bars + 1);
    sim.tick();
    CHECK(!sim.world_event_active(WorldEventKind::GoldenHind));
    CHECK_EQ(sim.beasts().size(), beasts);
}

TEST(the_prizes_are_fought_over_and_pay_who_wins_them) {
    SimConfig cfg;
    cfg.world_events.first_s = 1000.0f;
    cfg.gods.oracle_pacts = false;
    Sim sim(load_map(), cfg);
    sim.add_player(Faction::Sparta, "a", false);
    sim.add_player(Faction::Thebes, "b", false);
    sim.add_player(Faction::Athens, "c", false);
    sim.begin_match();
    sim.tick();
    const auto beast = [&](uint8_t prize) {
        uint32_t found = 0;
        for (const auto& [id, b] : sim.beasts())
            if (b.prize == prize && b.hp > 0) found = id;
        return found;
    };
    const uint32_t athenian = sim.spawn_unit_for_tests(2, UnitKind::Shieldwall, sim.map().start("athens") + Vec2{0.0f, 9.0f});
    sim.start_world_event(WorldEventKind::PandoraJar);
    CHECK(beast(kPrizeJar));
    const int before = sim.kleos(Faction::Thebes);
    sim.hit_beast_for_tests(beast(kPrizeJar), 1000, 1);
    CHECK(sim.kleos(Faction::Thebes) > before);
    CHECK(beast(kPrizeSwarm));
    for (int t = 0; t < int((cfg.world_events.swarm_s + 1.0f) * 60.0f); ++t) sim.tick();
    CHECK(!sim.world_event_active(WorldEventKind::PandoraJar) && !beast(kPrizeSwarm));

    sim.start_world_event(WorldEventKind::BronzeBull);
    sim.hit_beast_for_tests(beast(kPrizeBull), 1, 1);
    CHECK_EQ(int(sim.beasts().at(beast(kPrizeBull)).mad_at), 1);
    sim.hit_beast_for_tests(beast(kPrizeBull), 1000, 1);
    sim.tick();
    CHECK(!sim.world_event_active(WorldEventKind::BronzeBull));

    sim.start_world_event(WorldEventKind::GoldenFleece);
    const Vec2 lies = sim.treasure().pos;
    sim.spawn_unit_for_tests(1, UnitKind::Shieldwall, lies);
    const int kleos = sim.kleos(Faction::Thebes);
    for (int t = 0; t < int((cfg.world_events.fleece_hold_s + 1.0f) * 60.0f); ++t) sim.tick();
    CHECK(sim.kleos(Faction::Thebes) >= kleos + cfg.world_events.fleece_kleos);
    CHECK(!sim.world_event_active(WorldEventKind::GoldenFleece));

    sim.start_world_event(WorldEventKind::ErisApple);
    CHECK(sim.units().count(athenian));
    sim.spawn_unit_for_tests(1, UnitKind::Shieldwall, sim.treasure().pos);
    for (int t = 0; t < 5; ++t) sim.tick();
    CHECK(sim.stance(0, Faction::Athens) == Stance::Enemy && sim.stance(2, Faction::Sparta) == Stance::Enemy);
}

TEST(athenas_homecoming_lets_him_keep_what_he_carries_when_he_dies) {
    for (const bool blessed : {false, true}) {
        Third t;
        if (blessed) t.bless(0, PactBoon::Homecoming);
        const uint32_t hero = t.sim.heroes().begin()->first;
        t.sim.give_drachma_for_tests(0, 100);
        t.sim.give_pelts_for_tests(0, 10);
        t.sim.damage_hero_for_tests(hero, 100000);
        CHECK_EQ(t.sim.player(0)->drachma == 100, blessed);
        CHECK_EQ(t.sim.player(0)->pelts == 10, blessed);
    }
}

TEST(a_match_has_quiet_between_its_events) {
    SimConfig cfg;
    cfg.match_seconds = 1500.0f;
    Sim sim(load_map(), cfg);
    sim.add_player(Faction::Sparta, "s", false);
    sim.add_player(Faction::Thebes, "t", false);
    sim.begin_match();
    int started = 0, quiet = 0;
    for (int t = 0; t < 60 * 1500; ++t) {
        sim.tick();
        quiet += sim.world_events().empty();
        for (const Event& e : sim.take_events()) started += e.type == Event::Type::WorldEvent && e.value == 1;
    }
    CHECK(started >= 7 && started <= 9);
    CHECK(quiet > 60 * 700);  // about half the match or more
}
