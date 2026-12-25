// Thebes' counter doctrines (athens.h DoctrineConfig).
#include <memory>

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
struct Rig {
    Sim sim;
    uint8_t sp = 0, th = 0;
    Rig() : sim(arena(), [] { SimConfig c; c.match_seconds = 3000; c.kleos_goal = 100000; return c; }()) {
        sp = sim.add_player(Faction::Sparta, "s", false);
        th = sim.add_player(Faction::Thebes, "t", false);
        sim.begin_match();
    }
    CommandResult doctrine(int id) {
        Command c;
        c.type = Command::Type::Trade;
        c.building = uint32_t(id);
        return sim.command(th, c);
    }
};
}  // namespace

TEST(doctrine_costs_arms_lasts_and_then_rests) {
    Rig r;
    CHECK(r.doctrine(1) == CommandResult::CannotAfford);
    r.sim.give_arms_for_tests(r.th, 3);
    CHECK(r.doctrine(9) == CommandResult::Invalid);
    CHECK(r.doctrine(1) == CommandResult::Ok);
    CHECK(r.sim.player(r.th)->arms == 1);
    CHECK(r.sim.doctrine_of(r.th) == 1);
    for (int i = 0; i < int(61 * r.sim.config().tick_hz); ++i) r.sim.tick();
    CHECK(r.sim.doctrine_of(r.th) == 0);
    r.sim.give_arms_for_tests(r.th, 5);
    CHECK(r.doctrine(2) == CommandResult::QueueFull);  // resting
    for (int i = 0; i < int(26 * r.sim.config().tick_hz); ++i) r.sim.tick();
    CHECK(r.doctrine(2) == CommandResult::Ok);
}

TEST(phalanx_blunts_the_hero_and_the_intel_reads_ranged_harm) {
    Rig r;
    const uint32_t a = r.sim.spawn_unit(r.th, UnitKind::Shieldwall, Vec2{100, 100});
    const uint32_t b = r.sim.spawn_unit(r.th, UnitKind::Shieldwall, Vec2{110, 100});
    CHECK(r.sim.threat() == 0);
    r.sim.give_arms_for_tests(r.th, 2);
    r.sim.damage_unit_for_tests(a, 40, r.sp);
    const int plain = 200 - r.sim.units().at(a).hp;
    CHECK(r.doctrine(1) == CommandResult::Ok);
    r.sim.damage_unit_for_tests(b, 40, r.sp);
    CHECK(200 - r.sim.units().at(b).hp < plain);
    r.sim.damage_unit_for_tests(a, 40, r.sp);
    CHECK(r.sim.threat() == 1);
}

TEST(the_scouts_read_the_merchants_and_smugglers_answer_them) {
    Rig r;
    const uint8_t mc = r.sim.add_player(Faction::Merchants, "m", false);
    Command squeeze;
    squeeze.type = Command::Type::Trade;
    squeeze.building = uint32_t(MerchantAction::SetPrice);
    squeeze.target = {2, 150};
    CHECK(r.sim.command(mc, squeeze) == CommandResult::Ok);
    CHECK(r.sim.threat() == 5);
    r.sim.give_arms_for_tests(r.th, 2);
    CHECK(r.doctrine(5) == CommandResult::Ok);
    CHECK(r.sim.smuggling());
}

// Thebes are told what the doctrine they paid for actually did.
TEST(a_doctrine_reports_what_it_achieved_when_it_ends) {
    Rig r;
    const uint32_t a = r.sim.spawn_unit(r.th, UnitKind::Shieldwall, Vec2{100, 100});
    r.sim.give_arms_for_tests(r.th, 2);
    CHECK(r.doctrine(1) == CommandResult::Ok);
    r.sim.damage_unit_for_tests(a, 40, r.sp);
    const int taken = 60 - r.sim.units().at(a).hp;
    r.sim.take_events();
    int results = 0, value = -1;
    for (int i = 0; i < int(61 * r.sim.config().tick_hz); ++i) {
        r.sim.tick();
        for (const Event& e : r.sim.take_events())
            if (e.type == Event::Type::DoctrineResult && e.a == 1) ++results, value = e.value;
    }
    CHECK_EQ(results, 1);
    CHECK(value > 0 && taken + value <= 40);
}

// The Spartan's answer: a war cry among those holding a doctrine of the field breaks it.
TEST(a_war_cry_breaks_a_field_doctrine_but_not_a_bought_one) {
    for (int doctrine : {1, 4}) {
        Rig r;
        const Vec2 at = r.sim.heroes().begin()->second.pos;
        for (int i = 0; i < 3; ++i) r.sim.spawn_unit(r.th, UnitKind::Shieldwall, at + Vec2{4.0f + float(i), 0.0f});
        r.sim.give_arms_for_tests(r.th, 2);
        CHECK(r.doctrine(doctrine) == CommandResult::Ok);
        r.sim.take_events();
        HeroInput cry;
        cry.seq = 1;
        cry.buttons = kBtnCry;
        r.sim.set_hero_input(r.sp, cry);
        r.sim.tick();
        int broken = 0;
        for (const Event& e : r.sim.take_events()) broken += e.type == Event::Type::Doctrine && e.value == 2;
        CHECK_EQ(broken, doctrine == 1 ? 1 : 0);
        CHECK_EQ(r.sim.doctrine_of(r.th), doctrine == 1 ? 0 : 4);
    }
}

// Athens can raise its price or shut Thebes out; shut out, Thebes can still buy, dearer, at the Exchange.
TEST(athens_prices_arms_and_a_refused_thebes_can_still_get_them) {
    Rig r;
    const uint8_t at = r.sim.add_player(Faction::Athens, "a", false);
    auto policy = [&](uint32_t act) {
        Command c;
        c.type = Command::Type::Trade;
        c.building = kArmsPolicyAct - 1 + act;
        return r.sim.command(at, c);
    };
    CHECK(policy(3) == CommandResult::Invalid);
    CHECK(policy(2) == CommandResult::Ok);
    CHECK_EQ(r.sim.workshop_arm_price(), r.sim.config().athens.dear_arm_price);
    CHECK(policy(1) == CommandResult::QueueFull);  // not twice in a breath
    for (int i = 0; i < int(21 * r.sim.config().tick_hz); ++i) r.sim.tick();
    CHECK(policy(1) == CommandResult::Ok);
    CHECK(r.sim.set_stance(at, Faction::Thebes, Stance::Enemy) == CommandResult::Ok);  // Athens shut them out
    r.sim.spawn_unit(r.th, UnitKind::Shieldwall, r.sim.shop().pos);
    r.sim.give_silver_for_tests(r.th, r.sim.config().athens.smuggled_arm_price);
    r.sim.tick();
    CHECK_EQ(r.sim.player(r.th)->arms, 1);
    CHECK(r.sim.player(r.th)->bronze < 1.0);
    // A unit left at the counter buys one doctrine's worth and no more.
    r.sim.give_silver_for_tests(r.th, 500);
    for (int i = 0; i < 30; ++i) r.sim.tick();
    CHECK_EQ(r.sim.player(r.th)->arms, r.sim.config().doctrine.arms_cost);
}

TEST(thebes_score_for_growing_in_halves_and_not_for_replacing_what_they_lost) {
    Rig r;
    const Vec2 home = r.sim.map().start("thebes");
    r.sim.tick();
    CHECK_EQ(r.sim.theban_growth_halves(), 0);  // the city they start with pays nothing
    CHECK_EQ(r.sim.kleos(Faction::Thebes), 0);
    const uint32_t shield = r.sim.spawn_unit(r.th, UnitKind::Shieldwall, home);
    r.sim.tick();
    CHECK_EQ(r.sim.theban_growth_halves(), 1);
    CHECK_EQ(r.sim.kleos(Faction::Thebes), 0);  // half a point is banked, not rounded up
    r.sim.spawn_unit(r.th, UnitKind::Brute, home);
    r.sim.tick();
    CHECK_EQ(r.sim.theban_growth_halves(), 7);
    CHECK_EQ(r.sim.kleos(Faction::Thebes), 3);
    r.sim.damage_unit_for_tests(shield, 100000, r.sp);
    r.sim.tick();
    r.sim.spawn_unit(r.th, UnitKind::Shieldwall, home);  // a replacement
    r.sim.tick();
    CHECK_EQ(r.sim.theban_growth_halves(), 7);
    r.sim.spawn_unit(r.th, UnitKind::Shieldwall, home);  // one more than ever
    r.sim.tick();
    CHECK_EQ(r.sim.theban_growth_halves(), 8);
    CHECK_EQ(r.sim.kleos(Faction::Thebes), 4);
}

TEST(a_mine_pays_kleos_only_while_a_theban_unit_holds_it_after_the_build_up) {
    SimConfig c;
    c.match_seconds = 3000, c.kleos_goal = 100000;
    c.trade.buildup_seasons = 0, c.trade.goals.mine_period_s = 2.0f;
    Sim sim(arena(), c);
    const uint8_t th = sim.add_player(Faction::Thebes, "t", false);
    sim.begin_match();
    CHECK_EQ(sim.manned_mines(), 0);
    const Node* mine = nullptr;
    for (const auto& [id, n] : sim.nodes())
        if (n.owner == Faction::Thebes) mine = &n;
    CHECK(mine != nullptr);
    sim.spawn_unit(th, UnitKind::Runner, mine->pos);
    for (int i = 0; i < int(5 * c.tick_hz); ++i) sim.tick();
    CHECK_EQ(sim.manned_mines(), 1);
    CHECK_EQ(sim.kleos(Faction::Thebes), 2);
}

TEST(a_city_can_disband_its_own_units_for_no_refund_and_no_score) {
    Rig r;
    const Vec2 home = r.sim.map().start("thebes");
    r.sim.tick();
    Command c;
    c.type = Command::Type::Disband;
    c.units = {r.sim.spawn_unit(r.th, UnitKind::Slinger, home), r.sim.spawn_unit(r.th, UnitKind::Brute, home)};
    r.sim.tick();
    CHECK_EQ(r.sim.kleos(Faction::Thebes), 4);  // 1 for the Slinger, 3 for the Brute
    const double silver = r.sim.player(r.th)->bronze;
    const size_t people = r.sim.population(r.th);
    CHECK(r.sim.command(r.sp, c) == CommandResult::NotAllowed);
    CHECK(r.sim.command(r.th, c) == CommandResult::Ok);
    CHECK_EQ(r.sim.population(r.th), people - 2);
    CHECK_EQ(r.sim.kleos(Faction::Thebes), 0);
    CHECK_EQ(r.sim.kleos(Faction::Sparta), 0);
    CHECK(r.sim.player(r.th)->bronze == silver);
    r.sim.spawn_unit(r.th, UnitKind::Slinger, home);
    r.sim.tick();
    CHECK_EQ(r.sim.kleos(Faction::Thebes), 1);  // earned once, not twice
}

TEST(thebes_score_for_the_later_buildings_and_the_ballista_too) {
    Rig r;
    const Vec2 home = r.sim.map().start("thebes");
    r.sim.tick();
    Building forge;
    forge.id = 9000, forge.kind = BuildingKind::Forge, forge.owner = r.th, forge.hp = 100, forge.pos = home;
    r.sim.add_building_for_tests(forge);
    r.sim.spawn_unit(r.th, UnitKind::Ballista, home);
    r.sim.tick();
    CHECK_EQ(r.sim.theban_growth_halves(), 10);  // 2 and 3 Kleos
    CHECK_EQ(r.sim.kleos(Faction::Thebes), 5);
}
