// The relic (docs/features/relic.md): who gets it, what it does for them, and how it changes hands.
#include <memory>

#include "gorgo/game/bots.h"
#include "gorgo/game/kleos_log.h"
#include "gorgo/game/sim.h"
#include "gorgo/game/weapons.h"
#include "test.h"

using namespace gorgo::game;

namespace {
std::shared_ptr<const GameMap> island() {
    std::string err;
    auto m = GameMap::load_file(std::string(GORGO_MAPS_DIR) + "/proto0.json", &err);
    if (!m) gorgo::test::fail(__FILE__, __LINE__, "cannot load map: " + err);
    return std::make_shared<const GameMap>(std::move(*m));
}
struct Rig {
    Sim sim;
    uint8_t sp, th, at, co;
    static SimConfig cfg() {
        SimConfig c;
        c.match_seconds = 3000.0f;
        c.kleos_goal = 100000;
        c.objectives.beast_count = 0;
        c.objectives.hydra_at = 0;
        c.objectives.relic_wake_s = 0;
        return c;
    }
    explicit Rig(bool log = false) : sim(island(), logged(cfg(), log)) {
        sp = sim.add_player(Faction::Sparta, "s", false);
        th = sim.add_player(Faction::Thebes, "t", false);
        at = sim.add_player(Faction::Athens, "a", false);
        co = sim.add_player(Faction::Merchants, "c", false);
        sim.begin_match();
    }
    static SimConfig logged(SimConfig c, bool log) {
        c.kleos_log = log;
        return c;
    }
    void run(double s) {
        for (int i = 0, n = int(s * sim.config().tick_hz); i < n; ++i) sim.tick();
    }
    Hero& hero() { return const_cast<Hero&>(sim.heroes().begin()->second); }
    void spartan_takes_it() {
        hero().pos = sim.relic().pos;
        run(0.2);
        CHECK(sim.relic().carrier == hero().id);
    }
    CommandResult give(Faction to) {
        Command c;
        c.type = Command::Type::Buy;
        c.building = kRelicGiftBase + uint32_t(to);
        return sim.command(sp, c);
    }
};
}  // namespace

TEST(relic_the_debug_log_notes_each_change_of_holder) {
    Rig r(true);
    r.run(0.2);
    r.spartan_takes_it();
    r.hero().pos = r.sim.shop().pos;
    CHECK(r.give(Faction::Merchants) == CommandResult::Ok);
    r.run(2.0);
    std::vector<Faction> holders;
    for (const KleosRow& row : r.sim.kleos_log())
        if (row.relic) holders.push_back(row.side);
    CHECK(holders == (std::vector<Faction>{Faction::Sparta, Faction::Merchants}));
    CHECK(kleos_summary(r.sim).find("Corinth: it stands at home") != std::string::npos);
}

TEST(relic_the_spartan_bot_goes_for_a_leaders_before_his_other_errands) {
    Rig r;
    r.sim.spawn_unit_for_tests(r.co, UnitKind::Guard, r.sim.relic().pos);
    for (int i = 0; i < 60 && r.sim.relic().shrine != int(r.co); ++i) r.run(1.0);
    CHECK(r.sim.relic().shrine == int(r.co));
    for (const auto& [id, u] : r.sim.units())
        if (u.owner == r.co) r.sim.damage_unit_for_tests(id, 100000, 255);
    r.sim.add_kleos_for_tests(Faction::Merchants, 100);
    r.sim.spawn_unit_for_tests(r.co, UnitKind::Trader, r.sim.map().start("sparta") + Vec2{-30.0f, 0.0f});  // something else to hunt
    Bot bot;
    bool took = false;
    for (int i = 0; i < 60 * 90 && !took; ++i) {
        bot.think(r.sim, r.sp), r.sim.tick();
        took = r.sim.relic().carrier == r.hero().id;
    }
    CHECK(took);
}

TEST(relic_corinths_stands_by_the_counter_and_only_a_unit_sent_onto_it_lifts_it) {
    Rig r;
    r.spartan_takes_it();
    r.hero().pos = r.sim.shop().pos;
    CHECK(r.give(Faction::Merchants) == CommandResult::Ok);
    CHECK(distance(r.sim.relic().pos, r.sim.shop().pos) < 8.0f);
    r.hero().pos = r.sim.map().start("sparta");
    const uint32_t u = r.sim.spawn_unit_for_tests(r.th, UnitKind::Runner, r.sim.shop().pos + Vec2{0.0f, 6.0f});
    auto send = [&](Vec2 to) {
        Command c;
        c.type = Command::Type::Move;
        c.units = {u};
        c.target = to;
        r.sim.command(r.th, c);
    };
    send(r.sim.shop().pos);
    r.run(12.0);
    CHECK(r.sim.relic().shrine == int(r.co));  // shopping beside it takes nothing
    send(r.sim.relic().pos);
    r.run(12.0);
    CHECK(r.sim.relic().bearer == u);
    CHECK(r.sim.relic().robbed == int(r.co));
}

TEST(relic_the_spartan_keeps_it_and_heals_slowly_once_left_alone) {
    Rig r;
    r.spartan_takes_it();
    CHECK(r.sim.relic_blesses(r.sp));
    r.hero().hp = 10;
    r.hero().since_hurt = 0;
    r.run(3.0);
    CHECK_EQ(r.hero().hp, 10);  // not in a fight
    r.run(6.0);
    CHECK(r.hero().hp > 10);
    CHECK(r.hero().hp <= 20);
}

TEST(relic_cannot_be_taken_at_the_start) {
    SimConfig c = Rig::cfg();
    c.objectives.relic_wake_s = 20;
    Sim sim(island(), c);
    const uint8_t sp = sim.add_player(Faction::Sparta, "s", false);
    sim.begin_match();
    Hero& h = const_cast<Hero&>(sim.heroes().begin()->second);
    h.pos = sim.relic().pos;
    for (int i = 0; i < int(10 * c.tick_hz); ++i) sim.tick();
    CHECK(sim.relic().carrier == 0);
    CHECK(sim.relic_wait() > 0);
    for (int i = 0; i < int(11 * c.tick_hz); ++i) sim.tick();
    CHECK(sim.relic_blesses(sp));
}

TEST(relic_he_hands_it_to_a_city_at_the_counter) {
    Rig r;
    r.spartan_takes_it();
    CHECK(r.give(Faction::Athens) == CommandResult::OutOfReach);
    r.hero().pos = r.sim.shop().pos;
    const double d0 = r.sim.player(r.sp)->drachma;
    CHECK(r.give(Faction::Athens) == CommandResult::Ok);
    CHECK_EQ(r.sim.player(r.sp)->drachma, d0 + r.sim.config().objectives.relic_drachma);
    CHECK(r.sim.relic().shrine == int(r.at));
    CHECK(r.sim.relic_blesses(r.at));
    CHECK(!r.sim.relic_blesses(r.sp));
    r.run(1.0);
    CHECK(r.sim.relic().shrine == int(r.at));  // and it stays there
}

TEST(relic_a_soldier_carries_it_home_and_a_foe_takes_it_from_an_unguarded_shrine) {
    Rig r;
    const Vec2 at = r.sim.relic().pos;
    const uint32_t u = r.sim.spawn_unit_for_tests(r.th, UnitKind::Runner, at);
    r.run(0.2);
    CHECK(r.sim.relic().bearer == u);
    CHECK(!r.sim.relic_blesses(r.th));  // not until it is home
    for (int i = 0; i < 120 && r.sim.relic().shrine != int(r.th); ++i) r.run(1.0);
    CHECK(r.sim.relic().shrine == int(r.th));
    CHECK(r.sim.teleport_unit(u, r.sim.map().start("sparta")));  // the keeper gone
    r.hero().pos = r.sim.relic().pos;
    r.hero().shield = 100;
    r.run(2.0);
    CHECK(r.sim.relic().taking > 1.0f);
    CHECK(r.sim.relic().shrine == int(r.th));
    r.run(r.sim.config().objectives.relic_take_s);
    CHECK(r.sim.relic().carrier == r.hero().id);
}

TEST(relic_it_falls_with_its_bearer) {
    Rig r;
    const uint32_t u = r.sim.spawn_unit_for_tests(r.co, UnitKind::Guard, r.sim.relic().pos);
    r.run(0.2);
    CHECK(r.sim.relic().bearer == u);
    CHECK(r.sim.hurt_unit(u, 10000, r.sp));
    r.run(0.2);
    CHECK(r.sim.relic().bearer == 0);
    CHECK(r.sim.relic().shrine < 0);
}

TEST(relic_in_thebes_a_soldier_comes_as_two) {
    Rig r;
    uint32_t field = 0;
    for (const auto& [id, b] : r.sim.buildings())
        if (b.kind == BuildingKind::ToothField && b.owner == r.th) field = id;
    CHECK(field != 0);
    r.spartan_takes_it();
    r.hero().pos = r.sim.shop().pos;
    CHECK(r.give(Faction::Thebes) == CommandResult::Ok);
    const size_t before = r.sim.population(r.th);
    Command sow;
    sow.type = Command::Type::Sow;
    sow.building = field;
    sow.kind = UnitKind::Runner;
    CHECK(r.sim.command(r.th, sow) == CommandResult::Ok);
    r.run(6.0);
    CHECK_EQ(r.sim.population(r.th), before + 2);
}

TEST(relic_in_corinth_trade_pays_double) {
    Rig plain, blessed;
    blessed.spartan_takes_it();
    blessed.hero().pos = blessed.sim.shop().pos;
    CHECK(blessed.give(Faction::Merchants) == CommandResult::Ok);
    double gained[2] = {0, 0};
    int i = 0;
    for (Rig* r : {&plain, &blessed}) {
        r->hero().pos = r->sim.shop().pos;
        r->sim.give_drachma_for_tests(r->sp, 100);
        const double before = r->sim.player(r->co)->bronze;
        Command buy;
        buy.type = Command::Type::Buy;
        buy.building = kStandardItem;
        CHECK(r->sim.command(r->sp, buy) == CommandResult::Ok);
        gained[i++] = r->sim.player(r->co)->bronze - before;
    }
    CHECK(gained[0] > 0);
    CHECK(gained[1] == 2 * gained[0]);
}

TEST(relic_is_not_lifted_from_a_shrine_under_the_olympic_truce) {
    Rig r;
    r.spartan_takes_it();
    r.hero().pos = r.sim.shop().pos;
    CHECK(r.give(Faction::Athens) == CommandResult::Ok);
    r.sim.start_world_event(WorldEventKind::OlympicTruce);
    r.run(11.0);
    CHECK(r.sim.truce_on());
    const uint32_t thief = r.sim.spawn_unit_for_tests(r.th, UnitKind::Runner, r.sim.relic().pos);
    r.run(9.0);
    CHECK(r.sim.relic().shrine == int(r.at));
    CHECK(r.sim.relic().bearer != thief);
    CHECK(r.sim.truce_holds(r.th, r.at));
}

TEST(relic_in_athens_nobody_picks_their_carts_or_walls) {
    Rig r;
    r.spartan_takes_it();
    r.hero().pos = r.sim.shop().pos;
    CHECK(r.give(Faction::Athens) == CommandResult::Ok);
    r.hero().pos = r.sim.map().start("sparta");
    CHECK(r.sim.set_stance(r.th, Faction::Athens, Stance::Enemy) == CommandResult::Ok);
    // Open ground far from everyone: a Theban Runner with an Athenian cart beside it.
    const Vec2 at = r.sim.relic().home;
    const uint32_t cart = r.sim.spawn_unit_for_tests(r.at, UnitKind::Trader, at);
    const uint32_t raider = r.sim.spawn_unit_for_tests(r.th, UnitKind::Runner, at + Vec2{1.5f, 0});
    r.run(2.0);
    CHECK_EQ(r.sim.units().at(cart).hp, stats_of(UnitKind::Trader).hp);
    CHECK(r.sim.units().at(raider).order != Unit::Order::Attack);
    Command c;  // sent at it by its player, it goes and stands, and the order is still its own
    c.type = Command::Type::AttackMove;
    c.units = {raider};
    c.target = r.sim.units().at(cart).pos;
    CHECK(r.sim.command(r.th, c) == CommandResult::Ok);
    r.run(2.0);
    CHECK_EQ(r.sim.units().at(cart).hp, stats_of(UnitKind::Trader).hp);
    CHECK(r.sim.units().at(raider).target == cart);

    const Building* yard = nullptr;  // and beside their walls, with nobody else about, it stands
    for (const auto& [id, b] : r.sim.buildings())
        if (b.owner == r.at && b.kind != BuildingKind::Tower) yard = &b;
    CHECK(yard != nullptr);
    const uint32_t idler = r.sim.spawn_unit_for_tests(r.th, UnitKind::Shieldwall, yard->pos + Vec2{3.5f, 0});
    for (int i = 0; i < 60; ++i) {
        r.sim.tick();
        const auto it = r.sim.units().find(idler);
        if (it == r.sim.units().end()) break;
        CHECK(it->second.target != yard->id);
    }
}

TEST(relic_athens_carts_say_they_are_warded_and_bleed_once_it_is_gone) {
    Rig r;
    r.spartan_takes_it();
    r.hero().pos = r.sim.shop().pos;
    CHECK(r.give(Faction::Athens) == CommandResult::Ok);
    const uint32_t cart = r.sim.spawn_unit_for_tests(r.at, UnitKind::Trader, r.sim.map().start("sparta"));
    r.sim.take_events();
    r.sim.damage_unit_for_tests(cart, 5, r.sp);
    CHECK_EQ(r.sim.units().at(cart).hp, stats_of(UnitKind::Trader).hp);
    bool warded = false;
    for (const Event& e : r.sim.take_events()) warded |= e.type == Event::Type::Hit && e.a == cart && e.b == r.sp && e.value == kHitWarded;
    CHECK(warded);
    // Lifted from their shrine by a Theban, the ward goes with it, before he has it home.
    r.sim.spawn_unit_for_tests(r.th, UnitKind::Brute, r.sim.relic().pos);
    r.run(r.sim.config().objectives.relic_take_s + 0.5);
    CHECK(r.sim.relic().bearer != 0);
    r.sim.damage_unit_for_tests(cart, 5, r.sp);
    CHECK(r.sim.units().at(cart).hp < stats_of(UnitKind::Trader).hp);
}

TEST(relic_without_it_the_spartans_javelin_hurts_an_athenian_cart) {
    Rig r;
    const Vec2 at = r.hero().pos;
    const uint32_t cart = r.sim.spawn_unit_for_tests(r.at, UnitKind::Trader, at + Vec2{8.0f, 0});
    HeroInput in;
    in.yaw = 0;  // +x
    in.buttons = kBtnFire;
    r.sim.set_hero_input(r.sp, in);
    r.run(0.6);
    CHECK(!r.sim.units().count(cart) || r.sim.units().at(cart).hp < stats_of(UnitKind::Trader).hp);
}

TEST(towers_guard_their_town_from_throws_made_far_off) {
    Rig r;
    const Building* tower = nullptr;
    for (const auto& [id, b] : r.sim.buildings())
        if (b.kind == BuildingKind::Tower && b.owner == r.th) tower = &b;
    CHECK(tower != nullptr);
    int towers[2] = {0, 0};
    for (const auto& [id, b] : r.sim.buildings())
        if (b.kind == BuildingKind::Tower) ++towers[b.owner == r.at];
    CHECK_EQ(towers[0], 2);
    const Vec2 far = tower->pos + normalized(r.sim.map().start("sparta") - tower->pos) * 40.0f;
    const Vec2 near = tower->pos + normalized(r.sim.map().start("sparta") - tower->pos) * 10.0f;
    CHECK(r.sim.towers_guard(*tower, far));
    CHECK(!r.sim.towers_guard(*tower, near));
}

TEST(relic_a_bearer_stopped_just_short_of_the_spot_sets_it_down) {
    Rig r;
    const Vec2 home = r.sim.relic_shrine_of(r.th);
    const uint32_t id = r.sim.spawn_unit_for_tests(r.th, UnitKind::Runner, r.sim.relic().pos);
    r.run(0.2);
    CHECK(r.sim.relic().bearer == id);  // and on his way home
    auto halt_short = [&] {
        Command stop;
        stop.type = Command::Type::Stop;
        stop.units = {id};
        CHECK(r.sim.command(r.th, stop) == CommandResult::Ok);
        r.sim.place_unit_for_tests(id, r.sim.map().nearest_walkable(home + Vec2{0.0f, -7.0f}));
        r.run(0.2);
    };
    Command away;
    away.type = Command::Type::Move;
    away.units = {id};
    away.target = r.sim.relic().pos;
    CHECK(r.sim.command(r.th, away) == CommandResult::Ok);
    halt_short();
    CHECK(r.sim.relic().bearer == id);  // he was walking somewhere else: passing near is not arriving
    away.target = home;
    CHECK(r.sim.command(r.th, away) == CommandResult::Ok);
    halt_short();
    CHECK(r.sim.relic().shrine == int(r.th));  // walking to the spot and stopped short of it: that is near enough
}
