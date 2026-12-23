// The Gods as patrons: offers, vows, refunds and curses (gods.h, "Deals").
#include <cstdio>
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
    uint8_t sp = 0, th = 0, gd = 0;
    explicit Rig(SimConfig c = SimConfig{}) : sim(arena(), quiet(c)) {
        sp = sim.add_player(Faction::Sparta, "s", false);
        th = sim.add_player(Faction::Thebes, "t", false);
        gd = sim.add_player(Faction::Gods, "g", false);
        sim.begin_match();
    }
    void run(double s) { for (int i = 0, n = int(s * sim.config().tick_hz); i < n; ++i) sim.tick(); }
    CommandResult offer(DealId d) {
        Command c;
        c.type = Command::Type::Power;
        c.building = uint32_t(d);
        return sim.command(gd, c);
    }
    CommandResult reply(uint8_t player, bool accept) {
        Command c;
        c.type = Command::Type::Power;
        c.building = accept ? kDealAccept : kDealRefuse;
        return sim.command(player, c);
    }
    double devotion() { return sim.player(gd)->devotion; }
    static SimConfig quiet(SimConfig c) { c.gods.oracle_pacts = false; return c; }  // only the Gods speak in these
};

}  // namespace

TEST(pacts_an_offer_from_the_gods_costs_devotion_and_a_refusal_refunds_it) {
    Rig r;
    const double d0 = r.devotion();
    CHECK(r.offer(DealId::ArtemisHunt) == CommandResult::Ok);
    CHECK(r.devotion() == d0 - r.sim.config().gods.deal_cost);
    CHECK(r.sim.deals().size() == 1 && !r.sim.deals()[0].active);
    r.run(r.sim.config().gods.deal_cooldown_s + 0.1);
    CHECK(r.offer(DealId::AresWrath) == CommandResult::Invalid);  // one of the Gods' pacts per seat at a time
    CHECK(r.reply(r.sp, false) == CommandResult::Ok);
    CHECK(r.sim.deals().empty());
    CHECK(r.devotion() >= d0);
    CHECK(r.reply(r.sp, true) == CommandResult::Invalid);  // nothing to answer
}

TEST(pacts_a_completed_task_gives_a_boon_that_lasts_and_pays_the_gods) {
    Rig r;
    r.sim.add_devotion_for_tests(100);
    CHECK(r.offer(DealId::ArtemisHunt) == CommandResult::Ok);
    CHECK(r.reply(r.sp, true) == CommandResult::Ok);
    const double d0 = r.devotion();
    r.sim.pact_progress(r.sp, PactTask::Monsters, 9);
    r.sim.pact_progress(r.sp, PactTask::Soldiers, 50);  // not what was asked
    r.run(0.1);
    CHECK(!r.sim.blessed(r.sp, PactBoon::ExtraShot));
    CHECK_EQ(r.sim.deal_progress(r.sim.deals()[0]), 9);
    r.sim.pact_progress(r.sp, PactTask::Monsters);
    r.run(0.1);
    CHECK(r.sim.blessed(r.sp, PactBoon::ExtraShot));
    CHECK(r.devotion() >= d0 + r.sim.config().gods.deal_kept_devotion);
    CHECK(r.offer(DealId::ArtemisHunt) == CommandResult::Invalid);  // already theirs

    // Artemis' Hunt: a throw is now two javelins.
    HeroInput fire;
    fire.buttons = kBtnFire;
    r.sim.set_hero_input(r.sp, fire);
    r.run(0.05);
    CHECK_EQ(r.sim.projectiles().size(), 2u);
    CHECK(std::abs(r.sim.projectiles()[0].vel.x * r.sim.projectiles()[1].vel.y - r.sim.projectiles()[0].vel.y * r.sim.projectiles()[1].vel.x) > 0.01f);  // side by side
}

TEST(pacts_room_for_more_people_goes_only_to_the_city_that_did_the_task) {
    Rig r;
    r.sim.add_devotion_for_tests(100);
    CHECK(r.offer(DealId::HestiasFlame) == CommandResult::Ok);
    CHECK(r.reply(r.th, true) == CommandResult::Ok);
    r.sim.pact_progress(r.th, PactTask::BeaconLit, 60);
    r.run(0.1);
    CHECK_EQ(r.sim.population_cap(r.th), r.sim.population_cap() + size_t(r.sim.config().gods.pact_pop));
    CHECK_EQ(r.sim.population_cap(r.sp), r.sim.population_cap());
}

TEST(pacts_a_missed_one_of_the_gods_curses_and_an_ignored_offer_lapses) {
    Rig r;
    r.sim.add_devotion_for_tests(100);
    CHECK(r.offer(DealId::ThebanRoad) == CommandResult::Ok);
    CHECK(r.reply(r.th, true) == CommandResult::Ok);
    r.run(r.sim.config().gods.deal_vow_s + 1.0);
    CHECK(r.sim.deals().empty());
    CHECK(r.sim.harvest_left() > 0);  // Bad harvest on Thebes
    r.run(r.sim.config().gods.deal_cooldown_s);
    const double d1 = r.devotion();
    CHECK(r.offer(DealId::AresWrath) == CommandResult::Ok);
    r.run(r.sim.config().gods.deal_offer_s + 1.0);
    CHECK(r.sim.deals().empty());
    CHECK(r.devotion() >= d1);
}

TEST(pacts_the_oracle_offers_every_seat_one_with_no_gods_and_no_curse) {
    SimConfig c;
    Sim sim(arena(), c);
    const uint8_t sp = sim.add_player(Faction::Sparta, "s", false);
    const uint8_t th = sim.add_player(Faction::Thebes, "t", false);
    sim.begin_match();
    const auto run = [&](double s) { for (int i = 0, n = int(s * sim.config().tick_hz); i < n; ++i) sim.tick(); };
    run(sim.config().gods.pact_first_s - 1.0);
    CHECK(sim.deals().empty());
    run(2.0);
    CHECK_EQ(sim.deals().size(), 2u);
    Command yes;
    yes.type = Command::Type::Power;
    yes.building = kDealAccept;
    CHECK(sim.command(sp, yes) == CommandResult::Ok);
    const DealId first = sim.deals()[0].target == sp ? sim.deals()[0].id : sim.deals()[1].id;
    Command no = yes;
    no.building = kDealRefuse;
    CHECK(sim.command(th, no) == CommandResult::Ok);
    CHECK_EQ(sim.deals().size(), 1u);
    run(sim.config().gods.pact_gap_s + 1.0);
    CHECK_EQ(sim.deals().size(), 2u);  // another for Thebes; the Spartan is at his
    run(sim.config().gods.deal_vow_s);
    for (const auto& d : sim.deals()) CHECK(!(d.active && d.id == first));
    CHECK(sim.effective_speed_pct(sim.player(sp)->hero) == 100);  // no lame foot for missing a free one
}

// ---- the Giant and the whispers ----

TEST(giant_is_a_late_game_power_and_the_hunt_kills_the_spartan) {
    SimConfig quiet;
    quiet.objectives.beast_count = 0;  // only the giant may move him: a wandering beast could find him standing there
    Rig r(quiet);
    r.sim.add_devotion_for_tests(400);
    Command c;
    c.type = Command::Type::Power;
    c.building = uint32_t(Power::GiantHunt);
    CHECK(r.sim.command(r.gd, c) == CommandResult::Invalid);  // too early
    r.run(r.sim.config().gods.giant_after_s + 1.0);
    r.sim.add_devotion_for_tests(400);
    const auto hero_id = r.sim.player(r.sp)->hero;
    c.target = r.sim.heroes().at(hero_id).pos;  // the Gods point at whoever they want hunted
    const CommandResult res = r.sim.command(r.gd, c);
    CHECK(res == CommandResult::Ok);
    CHECK(r.sim.command(r.gd, c) != CommandResult::Ok);  // one at a time, even while it is only coming
    r.run(r.sim.config().gods.giant_warn_s + 0.1);
    CHECK(r.sim.giants().size() == 1);
    CHECK(r.sim.command(r.gd, c) != CommandResult::Ok);  // one at a time
    r.run(r.sim.config().gods.giant_s + 1.0);
    CHECK(r.sim.heroes().at(hero_id).deaths >= 1);
    CHECK(r.sim.giants().empty());
}

TEST(whispers_need_a_runner_in_the_labyrinth_and_look_alike) {
    Rig r;
    r.sim.add_devotion_for_tests(100);
    Command c;
    c.type = Command::Type::Power;
    c.building = uint32_t(Power::Guide);
    const double d0 = r.devotion();
    CHECK(r.sim.command(r.gd, c) == CommandResult::Invalid);  // nobody inside: nothing spent
    CHECK(r.devotion() == d0);
}

TEST(pacts_boons_stack_without_running_away_and_each_is_won_once) {
    SimConfig c;
    c.gods.oracle_pacts = false;
    Rig r(c);
    const int hp0 = r.sim.hero_max_hp(r.sp), dmg0 = r.sim.javelin_damage(r.sp), armour0 = r.sim.armor_pct(r.sp);
    r.sim.add_devotion_for_tests(1000);
    const std::pair<DealId, PactTask> all[] = {{DealId::ArtemisHunt, PactTask::Monsters}, {DealId::AresWrath, PactTask::Soldiers}, {DealId::AthenasAegis, PactTask::Douse}};
    for (const auto& [id, task] : all) {
        r.run(r.sim.config().gods.deal_cooldown_s + 0.1);
        CHECK(r.offer(id) == CommandResult::Ok);
        CHECK(r.reply(r.sp, true) == CommandResult::Ok);
        r.sim.pact_progress(r.sp, task, 100);
        r.run(0.1);
        r.sim.add_devotion_for_tests(1000);
        r.run(r.sim.config().gods.deal_cooldown_s + 0.1);
        CHECK(r.offer(id) == CommandResult::Invalid);
    }
    CHECK_EQ(r.sim.blessings().size(), 3u);
    CHECK_EQ(r.sim.hero_max_hp(r.sp), hp0);
    CHECK_EQ(r.sim.javelin_damage(r.sp), dmg0 * 3 / 2);
    CHECK_EQ(r.sim.armor_pct(r.sp), armour0 + 20);
}
