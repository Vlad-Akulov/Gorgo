// The three watch-fires (docs/features/thebes-scoring.md): all lit, only Thebes earn Kleos, and anyone can put one out.
#include <memory>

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
struct Rig {
    Sim sim;
    uint8_t th, at, me;
    static SimConfig cfg() {
        SimConfig c;
        c.match_seconds = 3000.0f;
        c.kleos_goal = 100000;
        return c;
    }
    Rig() : sim(arena(), cfg()) {
        th = sim.add_player(Faction::Thebes, "t", false);
        at = sim.add_player(Faction::Athens, "a", false);
        me = sim.add_player(Faction::Merchants, "m", false);
        sim.begin_match();
    }
    void run(double s) {
        for (int i = 0, n = int(s * sim.config().tick_hz); i < n; ++i) sim.tick();
    }
    void light_all() {
        for (size_t i = 0; i < sim.beacons().size(); ++i) sim.light_beacon_for_tests(i);
    }
    void stand(uint8_t who, UnitKind kind, size_t fire, int n = 1) {
        for (int i = 0; i < n; ++i) sim.spawn_unit_for_tests(who, kind, sim.beacons()[fire].pos + Vec2{float(i), 0});
    }
};
}  // namespace

TEST(all_three_fires_stop_everyone_but_thebes_earning) {
    Rig r;
    r.light_all();
    CHECK(r.sim.all_fires_lit());
    const int athens = r.sim.kleos(Faction::Athens), thebes = r.sim.kleos(Faction::Thebes);
    r.sim.add_kleos_for_tests(Faction::Athens, 5);
    r.sim.add_kleos_for_tests(Faction::Merchants, 5);
    r.sim.add_kleos_for_tests(Faction::Sparta, 5);
    r.sim.add_kleos_for_tests(Faction::Thebes, 5);
    CHECK_EQ(r.sim.kleos(Faction::Athens), athens);
    CHECK_EQ(r.sim.kleos(Faction::Merchants), 0);
    CHECK_EQ(r.sim.kleos(Faction::Sparta), 0);
    CHECK_EQ(r.sim.kleos(Faction::Thebes), thebes + 5);
}

TEST(athenian_and_corinthian_fighters_put_a_fire_out_and_everyone_earns_again) {
    for (int k = 0; k < 2; ++k) {
        Rig r;
        r.light_all();
        r.stand(k ? r.me : r.at, k ? UnitKind::Brute : UnitKind::Hoplite, 0);
        r.run(8);
        CHECK(!r.sim.all_fires_lit());
        CHECK(!r.sim.beacons()[0].lit);
        CHECK_EQ(r.sim.kleos(k ? Faction::Merchants : Faction::Athens), r.sim.config().trade.beacons.douse_kleos + (k ? 0 : r.sim.config().trade.douse_athens_kleos));  // (Athens sing of it)
    }
}

TEST(a_theban_guard_keeps_a_fire_lit_and_others_cannot_light_one_for_them) {
    Rig r;
    r.light_all();
    r.stand(r.th, UnitKind::Shieldwall, 0);
    r.stand(r.at, UnitKind::Hoplite, 0);
    r.run(8);
    CHECK(r.sim.beacons()[0].lit);
    Rig s;
    s.stand(s.at, UnitKind::Hoplite, 0, 5);
    s.run(12);
    CHECK(!s.sim.beacons()[0].lit);
}

namespace {
void play(Sim& sim, Bot& bot, uint8_t seat, double seconds) {
    for (int i = 0, n = int(seconds * sim.config().tick_hz); i < n && sim.all_fires_lit(); ++i) bot.think(sim, seat), sim.tick();
}
}  // namespace

TEST(bot_city_and_corinth_go_to_war_to_put_out_a_guarded_fire) {
    for (int k = 0; k < 2; ++k) {
        Rig r;
        const uint8_t seat = k ? r.me : r.at;
        r.light_all();
        for (size_t i = 0; i < r.sim.beacons().size(); ++i) r.stand(r.th, UnitKind::Shieldwall, i, 2);
        const Vec2 home = k ? r.sim.shop().pos : r.sim.map().start("athens");
        for (int i = 0; i < 9; ++i) r.sim.spawn_unit_for_tests(seat, k ? UnitKind::Guard : UnitKind::Hoplite, home + Vec2{float(i % 3) * 2.0f, 6.0f + float(i / 3) * 2.0f});
        Bot bot(1);
        play(r.sim, bot, seat, 120.0);
        CHECK(!r.sim.all_fires_lit());
    }
}

TEST(bot_city_waits_for_numbers_before_a_fire_held_in_strength) {
    Rig r;
    r.light_all();
    for (size_t i = 0; i < r.sim.beacons().size(); ++i) r.stand(r.th, UnitKind::Shieldwall, i, 12);
    for (int i = 0; i < 5; ++i) r.sim.spawn_unit_for_tests(r.at, UnitKind::Hoplite, r.sim.map().start("athens") + Vec2{float(i) * 2.0f, 8.0f});
    Bot bot(1);
    play(r.sim, bot, r.at, 40.0);
    CHECK(r.sim.all_fires_lit());
    CHECK(r.sim.stance(r.at, Faction::Thebes) != Stance::Enemy);
}

TEST(bot_spartan_puts_a_fire_out_when_all_burn) {
    Sim sim(arena(), Rig::cfg());
    const uint8_t sp = sim.add_player(Faction::Sparta, "s", true);
    sim.add_player(Faction::Thebes, "t", false);
    sim.begin_match();
    for (size_t i = 0; i < sim.beacons().size(); ++i) sim.light_beacon_for_tests(i);
    Bot bot(1);
    play(sim, bot, sp, 120.0);
    CHECK(!sim.all_fires_lit());
}

TEST(bot_city_sends_a_lone_fighter_to_an_unguarded_fire) {
    Rig r;
    r.light_all();
    const Vec2 home = r.sim.map().start("athens");
    r.sim.spawn_unit_for_tests(r.at, UnitKind::Hoplite, home);
    Bot bot(3);
    play(r.sim, bot, r.at, 90);
    CHECK(!r.sim.all_fires_lit());
}

TEST(peace_from_the_one_who_started_it_ends_an_enmity_that_blows_made) {
    Rig r;
    CHECK(r.sim.set_stance(r.at, Faction::Thebes, Stance::Neutral) == CommandResult::Ok);
    r.sim.set_stance(r.th, Faction::Athens, Stance::Neutral);
    CHECK(r.sim.set_stance(r.at, Faction::Thebes, Stance::Enemy) == CommandResult::Ok);
    r.stand(r.at, UnitKind::Hoplite, 0);
    r.stand(r.th, UnitKind::Shieldwall, 0);
    r.run(6);
    CHECK(r.sim.stance(r.th, Faction::Athens) == Stance::Enemy);  // struck while neutral
    r.sim.set_stance(r.at, Faction::Thebes, Stance::Neutral);
    CHECK(r.sim.stance(r.th, Faction::Athens) == Stance::Neutral);
    CHECK(r.sim.trade_open(Faction::Athens, Faction::Thebes));
    r.sim.set_stance(r.th, Faction::Athens, Stance::Enemy);  // chosen: it stays
    r.sim.set_stance(r.at, Faction::Thebes, Stance::Enemy);
    r.sim.set_stance(r.at, Faction::Thebes, Stance::Neutral);
    CHECK(r.sim.stance(r.th, Faction::Athens) == Stance::Enemy);
}

TEST(a_crew_bigger_than_four_lights_and_douses_a_fire_faster) {
    const auto seconds = [](bool douse, int hands) {
        Rig r;
        if (douse) r.light_all();
        r.stand(douse ? r.at : r.th, UnitKind::Shieldwall, 0, hands);
        for (int i = 1; i <= int(20 * r.sim.config().tick_hz); ++i) {
            r.sim.tick();
            if (r.sim.beacons()[0].lit != douse) return float(i) / float(r.sim.config().tick_hz);
        }
        return 99.0f;
    };
    const BeaconConfig bc;
    CHECK(std::abs(seconds(false, 4) - bc.light_s) < 0.2f);
    CHECK(std::abs(seconds(false, 6) - bc.light_s / 1.5f) < 0.2f);
    CHECK(std::abs(seconds(false, 12) - bc.light_s / bc.crew_max) < 0.2f);
    CHECK(std::abs(seconds(true, 1) - bc.douse_s) < 0.2f);
    CHECK(std::abs(seconds(true, 4) - bc.douse_s) < 0.2f);
    CHECK(std::abs(seconds(true, 8) - bc.douse_s / bc.crew_max) < 0.2f);
}
