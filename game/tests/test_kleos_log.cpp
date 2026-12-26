// The debug Kleos record (docs/features/kleos-log.md).
#include <filesystem>
#include <memory>

#include "gorgo/game/kleos_log.h"
#include "gorgo/game/sim.h"
#include "test.h"

using namespace gorgo::game;

namespace {
struct Rig {
    Sim sim;
    uint8_t sp, th, at, me;
    static std::shared_ptr<const GameMap> arena() {
        std::string err;
        auto m = GameMap::load_file(std::string(GORGO_TEST_DATA) + "/test_arena.json", &err);
        if (!m) gorgo::test::fail(__FILE__, __LINE__, "cannot load arena: " + err);
        return std::make_shared<const GameMap>(std::move(*m));
    }
    static SimConfig cfg(bool log) {
        SimConfig c;
        c.match_seconds = 3000.0f;
        c.kleos_goal = 100000;
        c.economy.scarce = true;
        c.kleos_log = log;
        return c;
    }
    explicit Rig(bool log = true) : sim(arena(), cfg(log)) {
        sp = sim.add_player(Faction::Sparta, "s", false);
        th = sim.add_player(Faction::Thebes, "t", false);
        at = sim.add_player(Faction::Athens, "a", false);
        me = sim.add_player(Faction::Merchants, "m", false);
        sim.begin_match();
    }
    void hire(uint8_t city) {
        Command c;
        c.type = Command::Type::Trade;
        c.building = kHireGuardAct;
        sim.give_silver_for_tests(city, 500);
        CHECK(sim.command(city, c) == CommandResult::Ok);
    }
    double logged(Faction side, const std::string& what = "") const {
        double sum = 0;
        for (const KleosRow& r : sim.kleos_log())
            if (r.side == side && (what.empty() || what == r.what)) sum += r.kleos;
        return sum;
    }
};
}  // namespace

TEST(kleos_log_is_empty_unless_asked_for) {
    Rig r(false);
    r.sim.add_kleos_for_tests(Faction::Thebes, 5);
    r.hire(r.th);
    r.sim.tick();
    CHECK(r.sim.kleos_log().empty());
}

TEST(kleos_log_rows_add_up_to_the_score_and_name_corinths_silver) {
    Rig r;
    r.sim.add_kleos_for_tests(Faction::Thebes, 5);
    r.hire(r.th);
    r.hire(r.at);
    for (int i = 0; i < 60; ++i) r.sim.tick();
    CHECK_EQ(r.logged(Faction::Thebes, "test"), 5.0);
    const double silver = r.sim.config().merchants.hire_cost / 2;
    const double per = r.sim.config().merchants.silver_per_kleos;
    CHECK(std::abs(r.logged(Faction::Merchants, "guard hired by a city") - 2 * silver / per) < 1e-9);
    // Whole points are on the board; the rows may hold less than one more (silver not yet worth a point).
    const double left = r.logged(Faction::Merchants) - r.sim.kleos(Faction::Merchants);
    CHECK(left >= -1e-9 && left < 1.0);
    CHECK_EQ(int(r.logged(Faction::Thebes)), r.sim.kleos(Faction::Thebes));
    bool told_who = false;
    for (const KleosRow& row : r.sim.kleos_log()) told_who |= row.side == Faction::Merchants && row.other == Faction::Athens && row.silver == silver;
    CHECK(told_who);
}

TEST(kleos_log_shows_what_the_watch_fires_shut_out) {
    Rig r;
    for (size_t i = 0; i < r.sim.beacons().size(); ++i) r.sim.light_beacon_for_tests(i);
    r.sim.add_kleos_for_tests(Faction::Athens, 7);
    CHECK_EQ(r.sim.kleos_log().back().refused, 7);
    CHECK_EQ(r.sim.kleos_log().back().kleos, 0.0);
    r.hire(r.th);
    for (int i = 0; i < 60; ++i) r.sim.tick();
    CHECK_EQ(r.sim.kleos(Faction::Merchants), 0);
    CHECK(r.logged(Faction::Merchants) < 1.0);  // the silver was entered, then taken back
}

TEST(kleos_log_files_are_csv_and_summary_and_never_overwrite) {
    Rig r;
    r.sim.add_kleos_for_tests(Faction::Sparta, 3);
    for (int i = 0; i < int(61 * r.sim.config().tick_hz); ++i) r.sim.tick();
    r.sim.add_kleos_for_tests(Faction::Sparta, 4);
    const std::string csv = kleos_csv(r.sim.kleos_log());
    CHECK(csv.rfind("seconds,match_time,side,kleos,", 0) == 0);
    CHECK(csv.find(",1:0") != std::string::npos);
    CHECK(csv.find(",Sparta,4,deeds,\"test\",") != std::string::npos);
    const std::string summary = kleos_summary(r.sim);
    CHECK(summary.find("Sparta: 7 Kleos") != std::string::npos);
    CHECK(summary.find("match NOT finished") != std::string::npos);
    CHECK(summary.find("By minute") != std::string::npos);
    const std::string dir = (std::filesystem::temp_directory_path() / "gorgo_kleos_test").string();
    std::filesystem::remove_all(dir);
    const std::string a = save_kleos_log(dir, r.sim), b = save_kleos_log(dir, r.sim);
    CHECK(!a.empty() && !b.empty() && a != b);
    CHECK_EQ(std::distance(std::filesystem::directory_iterator(dir), std::filesystem::directory_iterator{}), 4);
    std::filesystem::remove_all(dir);
}

TEST(the_spartans_death_pays_the_side_that_struck_him_down) {
    Rig r;
    uint32_t hero = 0;
    for (const auto& [id, h] : r.sim.heroes()) hero = id;
    const Vec2 at = r.sim.heroes().at(hero).pos;
    for (int i = 0; i < 12; ++i) r.sim.spawn_unit_for_tests(r.at, UnitKind::Hoplite, at + Vec2{1.0f + 0.2f * float(i), 1.0f});
    for (int i = 0, n = int(60 * r.sim.config().tick_hz); i < n && r.sim.heroes().at(hero).alive; ++i) r.sim.tick();
    CHECK(!r.sim.heroes().at(hero).alive);
    CHECK(r.sim.kleos(Faction::Athens) > 0);
    CHECK_EQ(r.sim.kleos(Faction::Thebes), 0);
    CHECK(r.logged(Faction::Athens, "the Spartan died") > 0);
}
