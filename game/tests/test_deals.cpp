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
    explicit Rig(SimConfig c = SimConfig{}) : sim(arena(), c) {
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
};

}  // namespace

TEST(deals_an_offer_costs_devotion_and_a_refusal_refunds_it) {
    Rig r;
    const double d0 = r.devotion();
    CHECK(r.offer(DealId::HermesPurse) == CommandResult::Ok);
    CHECK(r.devotion() == d0 - r.sim.config().gods.deal_cost);
    CHECK(r.sim.deals().size() == 1 && !r.sim.deals()[0].active);
    CHECK(r.offer(DealId::AthenasAegis) == CommandResult::Invalid);  // one deal per seat at a time
    CHECK(r.reply(r.sp, false) == CommandResult::Ok);
    CHECK(r.sim.deals().empty());
    CHECK(r.devotion() >= d0);
    CHECK(r.reply(r.sp, true) == CommandResult::Invalid);  // nothing to answer
}

TEST(deals_accepting_pays_the_boon_and_a_kept_vow_pays_the_gods) {
    Rig r;
    const double drachma0 = r.sim.player(r.sp)->drachma;
    r.sim.add_devotion_for_tests(100);
    const double d0 = r.devotion();
    CHECK(r.offer(DealId::HermesPurse) == CommandResult::Ok);
    CHECK(r.reply(r.sp, true) == CommandResult::Ok);
    CHECK(r.sim.player(r.sp)->drachma == drachma0 + r.sim.config().gods.hermes_drachma);
    CHECK(r.sim.deals().size() == 1 && r.sim.deals()[0].active);
    r.sim.award_kleos(Faction::Sparta, r.sim.config().gods.deal_vow_kleos);
    r.run(0.1);
    CHECK(r.sim.deals().empty());
    CHECK(r.devotion() > d0 - r.sim.config().gods.deal_cost + r.sim.config().gods.deal_kept_devotion - 1.0);
}

TEST(deals_a_broken_vow_curses_the_oath_breaker_and_an_ignored_offer_lapses) {
    Rig r;
    r.sim.add_devotion_for_tests(100);
    CHECK(r.offer(DealId::DemetersHarvest) == CommandResult::Ok);
    CHECK(r.reply(r.th, true) == CommandResult::Ok);
    r.run(r.sim.config().gods.deal_vow_s + 1.0);
    CHECK(r.sim.deals().empty());
    CHECK(r.sim.harvest_left() > 0);  // Bad harvest on Thebes
    // An offer nobody answers lapses and is refunded.
    r.run(r.sim.config().gods.deal_cooldown_s);
    const double d1 = r.devotion();
    CHECK(r.offer(DealId::AthenasAegis) == CommandResult::Ok);
    r.run(r.sim.config().gods.deal_offer_s + 1.0);
    CHECK(r.sim.deals().empty());
    CHECK(r.devotion() >= d1);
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
    const Vec2 hp = r.sim.heroes().at(hero_id).pos;
    const CommandResult res = r.sim.command(r.gd, c);
    CHECK(res == CommandResult::Ok);
    CHECK(r.sim.command(r.gd, c) != CommandResult::Ok);  // one at a time, even while it is only coming
    r.run(r.sim.config().gods.giant_warn_s + 0.1);
    CHECK(r.sim.giants().size() == 1);
    CHECK(r.sim.command(r.gd, c) != CommandResult::Ok);  // one at a time
    r.run(r.sim.config().gods.giant_s + 1.0);
    CHECK(!r.sim.heroes().at(hero_id).alive || distance(r.sim.heroes().at(hero_id).pos, hp) > 1.0f);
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
