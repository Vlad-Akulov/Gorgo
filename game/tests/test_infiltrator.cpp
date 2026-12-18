// The infiltrator seat: a frail Sparta-faction hero with a Veil, a decoy and sabotage (docs/prototype.md).
#include <cstdio>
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
    uint8_t sp = 0, th = 0, od = 0;
    explicit Rig(SimConfig c = SimConfig{}) : sim(arena(), c) {
        sp = sim.add_player(Faction::Sparta, "s", false);
        th = sim.add_player(Faction::Thebes, "t", false);
        od = sim.add_player(Faction::Odysseus, "o", true);
        sim.begin_match();
    }
    void run(int ticks) { for (int i = 0; i < ticks; ++i) sim.tick(); }
    void hold(uint8_t buttons, int ticks) {
        for (int i = 0; i < ticks; ++i) {
            HeroInput in;
            in.seq = ++seq;
            in.buttons = buttons;
            sim.set_hero_input(od, in);
            sim.tick();
        }
    }
    uint32_t seq = 0;
    const Hero* hero() {
        const auto it = sim.heroes().find(sim.player(od)->hero);
        return it == sim.heroes().end() ? nullptr : &it->second;
    }
};

}  // namespace

TEST(infiltrator_has_no_hero_until_a_human_sits_and_is_frail) {
    Rig r;
    CHECK(r.sim.is_infiltrator(r.od));
    CHECK(r.sim.player(r.od)->faction == Faction::Sparta);
    CHECK(r.hero() == nullptr);
    r.sim.set_bot(r.od, false);
    CHECK(r.hero() != nullptr);
    CHECK(r.hero()->hp == r.sim.hero_max_hp(r.od));
    CHECK(r.sim.hero_max_hp(r.od) < r.sim.hero_max_hp(r.sp));  // frailer than the Spartan, though he can survive a runner
    r.sim.set_bot(r.od, true);
    CHECK(r.hero() != nullptr);  // a bot plays him now (bots.cpp think_odysseus)
}

TEST(bot_odysseus_goes_out_and_earns_his_own_kleos) {
    Rig r;
    r.sim.set_bot(r.od, true);
    CHECK(r.hero() != nullptr);
    Bot bot(7);
    const int sparta0 = r.sim.kleos(Faction::Sparta);
    for (int i = 0; i < int(240.0 * r.sim.config().tick_hz) && r.sim.kleos(Faction::Odysseus) == 0; ++i) {
        bot.think(r.sim, r.od);
        r.sim.tick();
    }
    CHECK(r.sim.kleos(Faction::Odysseus) > 0);
    CHECK(r.sim.kleos(Faction::Sparta) == sparta0);
}

TEST(infiltrator_veil_hides_him_leaves_a_ghost_and_rests) {
    Rig r;
    r.sim.set_bot(r.od, false);
    const Vec2 far = r.hero()->pos + Vec2{20, 0};
    r.hold(kBtnCry, 2);
    CHECK(r.hero()->veil_left > 0);
    CHECK(r.sim.decoys().size() == 1);
    CHECK(r.sim.hidden_from(*r.hero(), far));
    CHECK(!r.sim.hidden_from(*r.hero(), r.hero()->pos + Vec2{2, 0}));
    CHECK(r.sim.effective_speed_pct(r.hero()->id) == 50);
    const uint32_t ghost = r.sim.decoys()[0].id;
    r.hold(kBtnCry, 30);  // the Veil is resting: no second ghost
    CHECK(r.sim.decoys().size() == 1 && r.sim.decoys()[0].id == ghost);
    r.hold(0, int(6 * r.sim.config().tick_hz));  // the Veil and the ghost fade
    CHECK(r.hero()->veil_left <= 0);
    CHECK(r.sim.decoys().empty());
}

TEST(infiltrator_is_pinned_by_several_units) {
    Rig r;
    r.sim.set_bot(r.od, false);
    const uint32_t id = r.hero()->id;
    CHECK(r.sim.effective_speed_pct(id) == 100);
    const Vec2 at = r.hero()->pos;
    r.sim.spawn_unit_for_tests(r.th, UnitKind::Runner, at + Vec2{1.5f, 0});
    CHECK(r.sim.effective_speed_pct(id) == 92);
    r.sim.spawn_unit_for_tests(r.th, UnitKind::Runner, at + Vec2{-1.5f, 0});
    r.sim.spawn_unit_for_tests(r.th, UnitKind::Runner, at + Vec2{0, 1.5f});
    CHECK(r.sim.effective_speed_pct(id) == 76);
}

TEST(infiltrator_sabotage_hurts_a_theban_building_and_pays_sparta) {
    SimConfig c;
    c.infil.hp_pct = 100000;  // the village towers would kill a real infiltrator before the 3 s are up
    Rig r(c);
    r.sim.set_bot(r.od, false);
    uint32_t bid = 0;
    Vec2 at;
    int hp0 = 0;
    for (const auto& [id, b] : r.sim.buildings())
        if (b.faction == Faction::Thebes && b.kind == BuildingKind::ToothField) { bid = id, at = b.pos, hp0 = b.hp; break; }
    CHECK(bid != 0);
    auto hp_now = [&]() {
        const auto it = r.sim.buildings().find(bid);
        return it == r.sim.buildings().end() ? 0 : it->second.hp;  // destroyed buildings leave the map
    };
    const int kleos0 = r.sim.kleos(Faction::Odysseus);
    const int sparta0 = r.sim.kleos(Faction::Sparta);
    r.hold(0, 1);
    CHECK(r.sim.teleport_hero(r.hero()->id, at + Vec2{1.0f, 0}));
    r.hold(kBtnUse, int(2.0 * r.sim.config().tick_hz));  // not long enough yet
    CHECK(hp_now() == hp0);
    r.hold(kBtnUse, int(1.5 * r.sim.config().tick_hz));
    CHECK(hp_now() == std::max(0, hp0 - r.sim.config().infil.heist_damage));
    CHECK(r.sim.kleos(Faction::Odysseus) >= kleos0 + r.sim.config().infil.heist_kleos);  // his own track ...
    CHECK(r.sim.kleos(Faction::Sparta) == sparta0);                                        // ... not the Spartan's
}

TEST(infiltrator_under_the_veil_is_ignored_by_towers_and_units) {
    Rig r;
    r.sim.set_bot(r.od, false);
    uint32_t bid = 0;
    Vec2 at;
    for (const auto& [id, b] : r.sim.buildings())
        if (b.faction == Faction::Thebes && b.kind == BuildingKind::Tower) { bid = id, at = b.pos; break; }
    CHECK(bid != 0);
    r.hold(0, 1);
    CHECK(r.sim.teleport_hero(r.hero()->id, at + Vec2{15.0f, 0}));  // well inside tower range, beyond the 4 m reveal
    r.hold(kBtnCry, 1);
    const int hp = r.hero()->hp;
    r.hold(0, int(2.0 * r.sim.config().tick_hz));
    CHECK(r.hero()->alive && r.hero()->hp == hp);
}

TEST(towers_never_shoot_the_infiltrator_even_unveiled) {
    Rig r;
    r.sim.set_bot(r.od, false);
    Vec2 at;
    bool found = false;
    for (const auto& [id, b] : r.sim.buildings())
        if (b.faction == Faction::Thebes && b.kind == BuildingKind::Tower) { at = b.pos, found = true; break; }
    CHECK(found);
    r.hold(0, 1);
    CHECK(r.sim.teleport_hero(r.hero()->id, at + Vec2{15.0f, 0}));
    const int hp = r.hero()->hp;
    r.hold(0, int(3.0 * r.sim.config().tick_hz));  // no Veil: a tower would have fired by now
    CHECK(r.hero()->alive && r.hero()->hp == hp);
}

TEST(one_runner_cannot_run_the_infiltrator_down) {
    Rig r;
    r.sim.set_bot(r.od, false);
    r.hold(0, 1);
    const auto& c = r.sim.config().infil;
    CHECK(12.0f * float(100 - c.pin_slow_pct) / 100.0f > 10.5f);  // pinned by one runner he is still quicker than it
    CHECK(c.hp_pct >= 75);
}

TEST(sway_turns_some_theban_soldiers_who_then_fight_for_odysseus_and_turn_back) {
    SimConfig c;
    c.infil.hp_pct = 100000;
    Rig r(c);
    r.sim.set_bot(r.od, false);
    r.hold(0, 1);
    const Vec2 at = r.hero()->pos;
    CHECK(r.sim.teleport_hero(r.hero()->id, at));
    std::vector<uint32_t> ids;
    for (int i = 0; i < 6; ++i) ids.push_back(r.sim.spawn_unit_for_tests(r.th, UnitKind::Shieldwall, at + Vec2{3.0f, float(i) * 0.1f}));
    r.sim.set_bot(r.th, false);
    int mine = 0;
    for (int i = 0; i < int(4.0 * r.sim.config().tick_hz) && mine == 0; ++i) {
        r.hold(kBtnUse, 1);
        for (uint32_t id : ids) mine += r.sim.units().at(id).owner == r.od;
    }
    CHECK(mine >= 1 && mine <= c.infil.sway_max && mine < 6);  // a share, not all
    for (uint32_t id : ids)
        if (r.sim.units().at(id).owner == r.od) CHECK(r.sim.units().at(id).turncoat > 0);
    r.hold(0, int((c.infil.turncoat_s + 1.0f) * float(r.sim.config().tick_hz)));  // the spell fades
    int fought = 0;  // the turned ones cut down some of their old comrades meanwhile
    for (uint32_t id : ids) {
        const auto it = r.sim.units().find(id);
        if (it == r.sim.units().end()) ++fought;
        else CHECK(it->second.owner == r.th);
    }
    CHECK(fought >= 1);
}

TEST(shade_step_hops_him_ahead_then_rests) {
    Rig r;
    r.sim.set_bot(r.od, false);
    r.hold(0, 1);
    const Vec2 p0 = r.hero()->pos;
    r.hold(kBtnVolley, 1);
    const float hopped = distance(r.hero()->pos, p0);
    CHECK(hopped >= 4.0f && hopped <= r.sim.config().infil.step_m + 1.0f);
    const Vec2 p1 = r.hero()->pos;
    r.hold(kBtnVolley, 5);  // still resting
    CHECK(distance(r.hero()->pos, p1) < 3.0f);
}

TEST(slaying_a_beast_hands_the_hero_the_labyrinth_map) {
    SimConfig c;
    c.infil.hp_pct = 100000;
    Rig r(c);
    r.sim.set_bot(r.od, false);
    r.hold(0, 1);
    CHECK(!r.sim.player(r.od)->maze_map);
    for (int i = 0; i < 600 && !r.sim.player(r.od)->maze_map; ++i) {
        if (r.sim.beasts().empty()) break;
        r.sim.teleport_hero(r.hero()->id, r.sim.beasts().begin()->second.pos + Vec2{1.5f, 0});
        r.hold(kBtnFire, 5);
    }
    CHECK(r.sim.player(r.od)->maze_map);
}

TEST(bot_odysseus_hops_away_when_pinned_and_veils_when_soldiers_are_close) {
    Rig r;
    r.sim.set_bot(r.od, true);
    r.hold(0, 1);
    const Vec2 at = r.hero()->pos;
    r.sim.spawn_unit_for_tests(r.th, UnitKind::Runner, at + Vec2{1.5f, 0});
    r.sim.spawn_unit_for_tests(r.th, UnitKind::Runner, at + Vec2{-1.5f, 0});
    Bot bot(3);
    for (int i = 0; i < 3; ++i) {
        bot.think(r.sim, r.od);
        r.sim.tick();
    }
    CHECK(r.hero()->step_cd > 0);   // the Shade Step
    CHECK(r.hero()->veil_left > 0 || r.hero()->veil_cd > 0);  // and the Veil
}

TEST(infiltrator_knife_slays_beasts_and_a_sneak_hit_hurts_more) {
    SimConfig c;
    c.infil.hp_pct = 100000;
    Rig r(c);
    r.sim.set_bot(r.od, false);
    CHECK(!r.sim.beasts().empty());
    const auto& [bid, b0] = *r.sim.beasts().begin();
    const int hp0 = b0.hp;
    r.hold(0, 1);
    const double drachma0 = r.sim.player(r.sp)->drachma + r.sim.player(r.od)->drachma;
    CHECK(r.sim.teleport_hero(r.hero()->id, b0.pos + Vec2{1.5f, 0}));
    r.hold(kBtnFire, 1);
    const int after_one = r.sim.beasts().at(bid).hp;
    CHECK(after_one < hp0);
    CHECK(r.sim.config().infil.knife_damage <= hp0 - after_one);
    for (int i = 0; i < 400 && r.sim.beasts().at(bid).hp > 0; ++i) {
        r.sim.teleport_hero(r.hero()->id, r.sim.beasts().at(bid).pos + Vec2{1.5f, 0});
        r.hold(kBtnFire, 5);
    }
    CHECK(r.sim.beasts().at(bid).hp <= 0);
    CHECK(r.sim.player(r.sp)->drachma + r.sim.player(r.od)->drachma > drachma0);
}

TEST(infiltrator_steals_a_traders_cargo_and_prays_at_a_shrine) {
    SimConfig c;
    c.infil.hp_pct = 100000;
    Rig r(c);
    r.sim.set_bot(r.od, false);
    r.hold(0, 1);
    const Vec2 far{20.0f, 20.0f};
    const uint32_t tid = r.sim.spawn_unit_for_tests(r.th, UnitKind::Trader, far);
    r.sim.set_cargo_for_tests(tid, 3);
    CHECK(r.sim.teleport_hero(r.hero()->id, far + Vec2{1.0f, 0}));
    const int goods0 = r.sim.player(r.od)->goods;
    for (int i = 0; i < int(2.5 * r.sim.config().tick_hz); ++i) {  // the Trader walks on: keep him beside the thief
        r.sim.teleport_unit(tid, r.hero()->pos + Vec2{1.0f, 0});
        r.hold(kBtnUse, 1);
    }
    CHECK(r.sim.player(r.od)->goods > goods0);
    CHECK(r.sim.units().at(tid).cargo == 0);

    CHECK(!r.sim.shrines().empty());
    const uint32_t sid = r.sim.shrines().begin()->first;
    const Vec2 spot = r.sim.shrines().begin()->second.pos;
    CHECK(r.sim.teleport_hero(r.hero()->id, spot));
    const double d0 = r.sim.player(r.od)->drachma;
    r.hold(kBtnUse, int(r.sim.config().infil.worship_s * r.sim.config().tick_hz) + 5);
    CHECK(r.sim.shrines().at(sid).cooldown > 0);
    CHECK(r.sim.player(r.od)->drachma >= d0 + r.sim.config().infil.worship_drachma);
}

TEST(infiltrator_robs_the_shops_till_by_holding_use_at_the_counter) {
    SimConfig c;
    c.infil.hp_pct = 100000;
    c.trade.season_seconds = 20.0f;
    c.match_seconds = 900.0f;
    Rig r(c);
    r.sim.set_bot(r.od, false);
    const_cast<Player*>(r.sim.player(r.sp))->drachma = 3000;  // the Spartan shops, which fills the till
    CHECK(r.sim.teleport_hero(r.sim.player(r.sp)->hero, r.sim.shop().pos));
    Command buy;
    buy.type = Command::Type::Buy;
    buy.building = uint32_t(Item::HeroHp);
    CHECK(r.sim.command(r.sp, buy) == CommandResult::Ok);
    buy.building = uint32_t(Item::JavelinDamage);
    CHECK(r.sim.command(r.sp, buy) == CommandResult::Ok);
    r.run(int(61 * r.sim.config().tick_hz));  // the loot season arrives
    CHECK(r.sim.shop().exists());
    const int till = r.sim.shop().till;
    CHECK(till > 0);
    r.hold(0, 1);
    CHECK(r.sim.teleport_hero(r.hero()->id, r.sim.shop().pos + Vec2{1.0f, 0}));
    const double d0 = r.sim.player(r.od)->drachma;
    for (int i = 0; i < int(3.0 * r.sim.config().tick_hz); ++i) {
        r.sim.teleport_hero(r.hero()->id, r.sim.shop().pos + Vec2{1.0f, 0});
        r.hold(kBtnUse, 1);
    }
    CHECK(r.sim.player(r.od)->drachma > d0);
    CHECK(r.sim.shop().till < till);
}
