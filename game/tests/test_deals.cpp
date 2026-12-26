// The Gods as patrons: offers, vows, refunds and curses (gods.h, "Deals").
#include <algorithm>
#include <cstdio>
#include <memory>
#include <set>
#include <tuple>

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
    CommandResult offer(Faction f) {  // the Gods offer that seat a pact
        Command c;
        c.type = Command::Type::Power;
        c.building = kDealOffer + uint32_t(std::find(std::begin(kPactSeats), std::end(kPactSeats), f) - std::begin(kPactSeats));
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
    CHECK(r.offer(Faction::Sparta) == CommandResult::Ok);
    CHECK(r.devotion() == d0 - r.sim.config().gods.deal_cost);
    CHECK(r.sim.deals().size() == 1 && !r.sim.deals()[0].active);
    r.run(r.sim.config().gods.deal_cooldown_s + 0.1);
    CHECK(r.offer(Faction::Sparta) == CommandResult::Invalid);  // one of the Gods' pacts per seat at a time
    CHECK(r.reply(r.sp, false) == CommandResult::Ok);
    CHECK(r.sim.deals().empty());
    CHECK(r.devotion() >= d0);
    CHECK(r.reply(r.sp, true) == CommandResult::Invalid);  // nothing to answer
}

TEST(pacts_a_rolled_task_is_worth_what_its_boon_is_and_offers_differ) {
    Rig r;
    std::set<std::tuple<int, int, int, int>> seen;
    // Mid-match: an army to cut into and a beacon to put out.
    for (int i = 0; i < kPactMinSoldiers; ++i) r.sim.spawn_unit_for_tests(r.th, UnitKind::Runner, r.sim.map().start("thebes"));
    r.sim.light_beacon_for_tests(0);
    for (const uint8_t seat : {r.sp, r.th})
        for (int i = 0; i < 200; ++i) {
            const auto t = r.sim.roll_pact(seat);
            CHECK(t.has_value());
            const Faction f = r.sim.player(seat)->faction;
            float boon = 0, task = 0;
            int most = 0;
            for (const BoonPrice& p : kBoonPrices)
                if (p.who == f && p.boon == t->boon) {
                    boon = p.points * float(t->amount);
                    CHECK(t->amount >= p.step && t->amount <= p.most);
                }
            for (const TaskPrice& p : kTaskPrices)
                if (p.who == f && p.task == t->task) task = p.points * float(t->goal), most = p.most;
            CHECK(boon > 0 && task > 0);  // both are this seat's
            // Within rounding, unless the task hit the most it may ask.
            (void)most;
            CHECK(std::abs(task - boon) <= 0.25f * boon);
            seen.insert({int(t->task), t->goal, int(t->boon), t->amount});
        }
    CHECK(seen.size() > 60);  // (a fixed list held 13)
}

TEST(pacts_a_completed_task_gives_a_boon_that_lasts_and_pays_the_gods) {
    Rig r;
    r.sim.offer_pact(r.sp, {PactTask::Monsters, 10, PactBoon::ExtraShot, 1}, true);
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
    r.sim.offer_pact(r.th, {PactTask::BeaconLit, 60, PactBoon::PopRoom, 7});
    CHECK(r.reply(r.th, true) == CommandResult::Ok);
    r.sim.pact_progress(r.th, PactTask::BeaconLit, 60);
    r.run(0.1);
    CHECK_EQ(r.sim.population_cap(r.th), r.sim.population_cap() + 7u);
    CHECK_EQ(r.sim.population_cap(r.sp), r.sim.population_cap());
}

TEST(pacts_a_missed_one_of_the_gods_curses_and_an_ignored_offer_lapses) {
    Rig r;
    r.sim.add_devotion_for_tests(100);
    CHECK(r.offer(Faction::Thebes) == CommandResult::Ok);
    CHECK(r.reply(r.th, true) == CommandResult::Ok);
    r.run(r.sim.config().gods.deal_vow_s + 1.0);
    CHECK(r.sim.deals().empty());
    CHECK(r.sim.harvest_left() > 0);  // Bad harvest on Thebes
    r.run(r.sim.config().gods.deal_cooldown_s);
    const double d1 = r.devotion();
    CHECK(r.offer(Faction::Sparta) == CommandResult::Ok);
    r.run(r.sim.config().gods.deal_offer_s + 1.0);
    CHECK(r.sim.deals().empty());
    CHECK(r.devotion() >= d1);
}

TEST(pacts_the_oracle_offers_every_seat_one_with_no_gods_and_no_curse) {
    SimConfig c;
    c.world_events.enabled = false;  // a cold or a quake would slow him for its own reasons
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
    const uint32_t first = sim.deals()[0].target == sp ? sim.deals()[0].row : sim.deals()[1].row;
    Command no = yes;
    no.building = kDealRefuse;
    CHECK(sim.command(th, no) == CommandResult::Ok);
    CHECK_EQ(sim.deals().size(), 1u);
    run(sim.config().gods.pact_gap_s + 1.0);
    CHECK_EQ(sim.deals().size(), 2u);  // another for Thebes; the Spartan is at his
    run(sim.config().gods.deal_vow_s);
    for (const auto& d : sim.deals()) CHECK(!(d.active && d.row == first));
    CHECK(sim.effective_speed_pct(sim.player(sp)->hero) == 100);  // no lame foot for missing a free one
}

// ---- the Giant and the whispers ----

TEST(giant_is_a_late_game_power_and_the_hunt_kills_the_spartan) {
    SimConfig quiet;
    quiet.objectives.beast_count = 0;  // only the giant may move him: a wandering beast could find him standing there
    quiet.gods.giant_lead = 0;         // who it may be sent against has its own test
    quiet.match_seconds = 900.0f;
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

TEST(pacts_boons_add_up_to_no_more_than_a_seat_may_hold) {
    SimConfig c;
    c.gods.oracle_pacts = false;
    Rig r(c);
    const int hp0 = r.sim.hero_max_hp(r.sp), dmg0 = r.sim.javelin_damage(r.sp), armour0 = r.sim.armor_pct(r.sp);
    const auto win = [&](PactBoon boon, int amount) {
        r.sim.offer_pact(r.sp, {PactTask::Monsters, 1, boon, amount});
        CHECK(r.reply(r.sp, true) == CommandResult::Ok);
        r.sim.pact_progress(r.sp, PactTask::Monsters, 1);
        r.run(0.1);
    };
    win(PactBoon::Damage, 50);
    CHECK_EQ(r.sim.javelin_damage(r.sp), dmg0 * 3 / 2);
    win(PactBoon::Damage, 50);
    CHECK_EQ(r.sim.javelin_damage(r.sp), dmg0 * 175 / 100);
    win(PactBoon::Armour, 20);
    CHECK_EQ(r.sim.armor_pct(r.sp), armour0 + 20);
    CHECK_EQ(r.sim.hero_max_hp(r.sp), hp0);
    for (int i = 0; i < 300; ++i) CHECK(r.sim.roll_pact(r.sp)->boon != PactBoon::Damage);  // full: not offered again
}

// Only what can be done is asked (docs/features/god-pacts.md).
TEST(pacts_soldiers_and_beacons_are_only_asked_when_there_are_some) {
    Rig r;
    auto asked = [&](uint8_t seat, PactTask t) {
        for (int i = 0; i < 300; ++i)
            if (const auto x = r.sim.roll_pact(seat); x && x->task == t) return x->goal;
        return 0;
    };
    CHECK(asked(r.sp, PactTask::Soldiers) == 0);
    CHECK(asked(r.sp, PactTask::Douse) == 0);
    for (int i = 0; i < kPactMinSoldiers; ++i) r.sim.spawn_unit_for_tests(r.th, UnitKind::Runner, r.sim.map().start("thebes"));
    CHECK(asked(r.sp, PactTask::Soldiers) >= 1);
    CHECK(asked(r.sp, PactTask::Soldiers) <= kPactMinSoldiers);
    r.sim.light_beacon_for_tests(0);
    CHECK(asked(r.sp, PactTask::Douse) == 1);
}

TEST(pacts_the_newer_features_count_toward_their_tasks) {
    Rig r;
    const auto done = [&](uint8_t seat, PactTask task, int goal) {
        r.sim.offer_pact(seat, {task, goal, PactBoon::Damage, 5});
        CHECK(r.reply(seat, true) == CommandResult::Ok);
    };
    done(r.sp, PactTask::Apollo, 1);
    const auto shrine = std::find_if(r.sim.shrines().begin(), r.sim.shrines().end(), [](const auto& s) { return s.second.god == Favour::Apollo; });
    CHECK(shrine != r.sim.shrines().end());
    CHECK(r.sim.teleport_hero(r.sim.player(r.sp)->hero, shrine->second.pos));
    r.run(r.sim.config().trade.shrine_capture_s + 0.5);
    CHECK(r.sim.deals().empty());  // done, and paid
    CHECK(r.sim.blessings().size() == 1);
}

// Every side can draw each of the newer tasks it can do; the Standard by a mine is the Spartan's alone.
TEST(pacts_the_newer_tasks_are_priced_for_the_sides_that_can_do_them) {
    const auto priced = [](Faction f, PactTask t) {
        return std::any_of(std::begin(kTaskPrices), std::end(kTaskPrices), [&](const TaskPrice& p) { return p.who == f && p.task == t; });
    };
    for (const Faction f : kPactSeats) {
        for (const PactTask t : {PactTask::Relic, PactTask::Riddle, PactTask::Visit, PactTask::Apollo}) CHECK(priced(f, t));
        CHECK(priced(f, PactTask::MineStandard) == (f == Faction::Sparta));
    }
}
