// Seasons, shrines and the shop (trade.h). Rules and numbers: docs/prototype.md, "Seasons, objectives and the shop".
#include <cmath>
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

void run(Sim& s, double seconds) {
    for (int i = 0, n = int(seconds * s.config().tick_hz); i < n; ++i) s.tick();
}

SimConfig quick() {
    SimConfig c;
    c.trade.season_seconds = 20.0f;
    c.trade.shrine_capture_s = 2.0f;
    c.trade.shrine_cooldown_s = 10.0f;
    c.match_seconds = 600.0f;
    return c;
}

struct Rig {
    Sim sim;
    uint8_t sp = 0, th = 0;
    uint32_t hero = 0;
    explicit Rig(const SimConfig& c = quick()) : sim(arena(), c) {
        sp = sim.add_player(Faction::Sparta, "s", false);
        th = sim.add_player(Faction::Thebes, "t", false);
        sim.begin_match();
        hero = sim.player(sp)->hero;
    }
    Vec2 shop() const { return sim.shop().pos; }
    Vec2 shrine(size_t i = 0) const { auto it = sim.shrines().begin(); std::advance(it, long(i)); return it->second.pos; }
    // A Theban unit standing at `pos` (it never moves: nothing orders it).
    uint32_t unit_at(UnitKind k, Vec2 pos) { return sim.spawn_unit_for_tests(th, k, pos); }
    CommandResult buy(uint8_t player, Item item) {
        Command c;
        c.type = Command::Type::Buy;
        c.building = uint32_t(item);
        return sim.command(player, c);
    }
    CommandResult loot() {
        Command c;
        c.type = Command::Type::Loot;
        return sim.command(sp, c);
    }
    Command sow(UnitKind k) const {
        Command c;
        c.type = Command::Type::Sow;
        for (const auto& [id, b] : sim.buildings())
            if (b.kind == BuildingKind::ToothField) c.building = id;
        c.kind = k;
        return c;
    }
};

}  // namespace

TEST(trade_seasons_follow_the_match_clock) {
    Rig r;
    CHECK_EQ(r.sim.season(), 1);
    CHECK(r.sim.in_buildup());
    run(r.sim, 21);
    CHECK_EQ(r.sim.season(), 2);
    CHECK(r.sim.in_buildup());
    run(r.sim, 20);
    CHECK_EQ(r.sim.season(), 3);
    CHECK(!r.sim.in_buildup());
}

TEST(trade_shieldwalls_and_brutes_are_locked_in_the_buildup_until_the_drill_is_bought) {
    Rig r;
    r.sim.set_bot(r.th, false);
    CHECK(r.sim.command(r.th, r.sow(UnitKind::Shieldwall)) == CommandResult::Locked);
    CHECK(r.sim.command(r.th, r.sow(UnitKind::Brute)) == CommandResult::Locked);
    CHECK(r.sim.command(r.th, r.sow(UnitKind::Runner)) == CommandResult::Ok);
    CHECK(r.sim.command(r.th, r.sow(UnitKind::Worker)) == CommandResult::Ok);
    // The drill needs a Theban unit at the shop and enough Bronze.
    CHECK(r.buy(r.th, Item::ShieldwallDrill) == CommandResult::OutOfReach);
    r.unit_at(UnitKind::Runner, r.shop());
    const_cast<Player*>(r.sim.player(r.th))->bronze = 1000;
    CHECK(r.buy(r.th, Item::ShieldwallDrill) == CommandResult::Ok);
    CHECK(r.sim.command(r.th, r.sow(UnitKind::Shieldwall)) == CommandResult::Ok);
    CHECK(r.sim.command(r.th, r.sow(UnitKind::Brute)) == CommandResult::Locked);  // that drill was not bought
    CHECK(r.buy(r.th, Item::ShieldwallDrill) == CommandResult::Invalid);          // one level only
    // Once the build-up is over everything is unlocked and drills are refused (no waste).
    run(r.sim, 41);
    CHECK(r.sim.command(r.th, r.sow(UnitKind::Brute)) == CommandResult::Ok);
    CHECK(r.buy(r.th, Item::BruteDrill) == CommandResult::Invalid);
}

TEST(trade_a_shrine_pays_after_uncontested_presence_then_rests) {
    Rig r;
    const Vec2 at = r.shrine(0);
    CHECK(r.sim.teleport_hero(r.hero, at));
    const double d0 = r.sim.player(r.sp)->drachma;
    const int k0 = r.sim.kleos(Faction::Sparta);
    run(r.sim, 1.0);
    CHECK_EQ(r.sim.player(r.sp)->drachma, d0);  // not yet
    run(r.sim, 1.5);
    CHECK_EQ(r.sim.player(r.sp)->drachma, d0 + r.sim.config().trade.shrine_drachma);
    CHECK_EQ(r.sim.kleos(Faction::Sparta), k0 + r.sim.config().trade.shrine_kleos);
    CHECK(r.sim.shrines().begin()->second.cooldown > 0);
    run(r.sim, 5);  // still resting: standing there again pays nothing
    CHECK_EQ(r.sim.player(r.sp)->drachma, d0 + r.sim.config().trade.shrine_drachma);
    run(r.sim, 10);  // ready again, and the hero is still there
    run(r.sim, 2.5);
    CHECK_EQ(r.sim.player(r.sp)->drachma, d0 + 2 * r.sim.config().trade.shrine_drachma);
}

TEST(trade_a_theban_unit_near_the_shrine_contests_it) {
    Rig r;
    const Vec2 at = r.shrine(1);
    CHECK(r.sim.teleport_hero(r.hero, at));
    const uint32_t u = r.unit_at(UnitKind::Runner, at + Vec2{4.0f, 0});
    CHECK(r.sim.teleport_unit(u, r.sim.map().nearest_walkable(at + Vec2{4.0f, 0})));
    run(r.sim, 5);
    CHECK_EQ(r.sim.player(r.sp)->drachma, 0.0);
}

TEST(trade_the_spartan_buys_upgrades_with_drachma_at_the_shop) {
    Rig r;
    Player& p = *const_cast<Player*>(r.sim.player(r.sp));
    CHECK(r.buy(r.sp, Item::HeroHp) == CommandResult::OutOfReach);
    CHECK(r.sim.teleport_hero(r.hero, r.shop()));
    CHECK(r.buy(r.sp, Item::HeroHp) == CommandResult::CannotAfford);
    CHECK(r.buy(r.sp, Item::ShieldwallDrill) == CommandResult::Invalid);  // not a Spartan item
    p.drachma = 500;
    const int hp0 = r.sim.heroes().at(r.hero).hp;
    CHECK(r.buy(r.sp, Item::HeroHp) == CommandResult::Ok);
    CHECK_EQ(r.sim.heroes().at(r.hero).hp, hp0 + r.sim.config().trade.hero_hp_per_level);
    CHECK_EQ(r.sim.hero_max_hp(r.sp), kHeroBaseHp + r.sim.config().trade.hero_hp_per_level);
    CHECK(r.buy(r.sp, Item::JavelinDamage) == CommandResult::Ok);
    CHECK(r.buy(r.sp, Item::JavelinSpeed) == CommandResult::Ok);
    CHECK_EQ(r.sim.javelin_damage(r.sp), kJavelinBaseDamage + r.sim.config().trade.javelin_damage_per_level);
    CHECK(r.sim.javelin_period(r.sp) < kJavelinPeriod);
    CHECK(r.buy(r.sp, Item::HeroHp) == CommandResult::Ok);
    CHECK(r.buy(r.sp, Item::HeroHp) == CommandResult::Ok);
    CHECK(r.buy(r.sp, Item::HeroHp) == CommandResult::Invalid);  // three levels
    CHECK(r.sim.shop().till > 0);                                 // what they paid is in the till
    CHECK(r.sim.player(r.sp)->drachma < 500);
}

TEST(trade_theban_upgrades_change_the_units_sown_afterwards) {
    Rig r;
    r.sim.set_bot(r.th, false);
    r.unit_at(UnitKind::Worker, r.shop());
    const_cast<Player*>(r.sim.player(r.th))->bronze = 2000;
    const int base_hp = stats_of(UnitKind::Runner).hp;
    CHECK(r.buy(r.th, Item::BronzePlates) == CommandResult::Ok);
    CHECK(r.buy(r.th, Item::ForcedMarch) == CommandResult::Ok);
    CHECK_EQ(r.sim.unit_hp_bonus(r.th, UnitKind::Runner), base_hp * r.sim.config().trade.unit_hp_pct_per_level / 100);
    CHECK(r.sim.unit_speed_mult(r.th) > 1.0f);
    CHECK(r.sim.command(r.th, r.sow(UnitKind::Runner)) == CommandResult::Ok);
    run(r.sim, 3);
    int best = 0;
    for (const auto& [id, u] : r.sim.units()) best = std::max(best, u.kind == UnitKind::Runner ? u.hp : 0);
    CHECK(best > base_hp);
}

TEST(trade_the_shop_can_be_looted_late_and_then_closes) {
    Rig r;
    Player& p = *const_cast<Player*>(r.sim.player(r.sp));
    CHECK(r.sim.teleport_hero(r.hero, r.shop()));
    p.drachma = 1000;
    CHECK(r.buy(r.sp, Item::HeroHp) == CommandResult::Ok);
    CHECK(r.buy(r.sp, Item::JavelinDamage) == CommandResult::Ok);
    const int till = r.sim.shop().till;
    CHECK(till > 0);
    CHECK(r.loot() == CommandResult::Locked);  // before the loot season
    run(r.sim, 3 * 20 + 1);                     // season 4
    CHECK_EQ(r.sim.season(), 4);
    CHECK(r.sim.teleport_hero(r.hero, r.shop()));
    const double before = p.drachma;
    const int k0 = r.sim.kleos(Faction::Sparta);
    CHECK(r.loot() == CommandResult::Ok);
    CHECK_EQ(int(p.drachma - before), till * r.sim.config().trade.loot_percent / 100);
    CHECK_EQ(r.sim.kleos(Faction::Sparta), k0 + r.sim.config().trade.loot_kleos);
    CHECK(!r.sim.shop_open());
    CHECK(r.buy(r.sp, Item::JavelinSpeed) == CommandResult::ShopClosed);
    CHECK(r.loot() == CommandResult::ShopClosed);
    run(r.sim, r.sim.config().trade.shop_closed_s + 1);
    CHECK(r.sim.shop_open());
}

TEST(trade_killing_a_theban_unit_pays_drachma) {
    Rig r;
    const uint32_t u = r.unit_at(UnitKind::Runner, r.shrine(2) + Vec2{20.0f, 0});
    CHECK(r.sim.hurt_unit(u, 10000, r.sp));
    CHECK_EQ(r.sim.player(r.sp)->drachma, double(r.sim.config().trade.kill_drachma));
}
