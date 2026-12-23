// The Gods: Devotion, powers, and the timeout win (gods.h).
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

struct Rig {
    Sim sim;
    uint8_t sp = 0, th = 0, gd = 0;
    uint32_t hero = 0;
    static SimConfig cfg(SimConfig c, float match_s) {
        c.match_seconds = match_s;
        return c;
    }
    explicit Rig(float match_s = 900.0f, SimConfig c = SimConfig{}) : sim(arena(), cfg(c, match_s)) {
        sp = sim.add_player(Faction::Sparta, "s", false);
        th = sim.add_player(Faction::Thebes, "t", false);
        gd = sim.add_player(Faction::Gods, "g", false);
        sim.begin_match();
        hero = sim.player(sp)->hero;
    }
    CommandResult cast(Power p, Vec2 at = {}) {
        Command c;
        c.type = Command::Type::Power;
        c.building = uint32_t(p);
        c.target = at;
        return sim.command(gd, c);
    }
    double devotion() const { return sim.player(gd)->devotion; }
    void give(double d) { const_cast<Player*>(sim.player(gd))->devotion = d; }
};

}  // namespace

TEST(gods_there_is_one_set_of_gods_and_they_start_with_a_little_devotion) {
    Rig r;
    CHECK(r.sim.has_gods());
    CHECK_EQ(r.sim.add_player(Faction::Gods, "again", false), uint8_t(255));
    CHECK_EQ(r.devotion(), double(r.sim.config().gods.start_devotion));
}

TEST(gods_followers_pay_a_trickle_and_new_followers_a_lump_and_dying_ones_cost) {
    Rig r;
    r.sim.set_bot(r.th, false);
    r.give(0);
    run(r.sim, 2);
    CHECK_EQ(r.devotion(), 0.0);  // no followers, no trickle
    const uint32_t a = r.sim.spawn_unit(r.th, UnitKind::Runner, {100.0f, 100.0f});
    r.sim.spawn_unit(r.th, UnitKind::Runner, {100.0f, 110.0f});
    run(r.sim, 10);
    const double trickle = 2 * r.sim.config().gods.per_follower_per_s * 10.0;
    CHECK(std::fabs(r.devotion() - trickle) < 0.05);
    const double before = r.devotion();
    r.sim.hurt_unit(a, 10000, 255);
    CHECK(r.devotion() < before - r.sim.config().gods.per_follower_lost + 0.01 || r.devotion() == 0.0);
}

TEST(gods_a_share_of_spartan_deeds_becomes_devotion) {
    Rig r;
    r.give(0);
    const Vec2 shrine = r.sim.shrines().begin()->second.pos;
    CHECK(r.sim.teleport_hero(r.hero, shrine));
    run(r.sim, 8);
    CHECK(r.sim.player(r.sp)->drachma > 0);
    CHECK(r.devotion() >= r.sim.config().trade.shrine_drachma * r.sim.config().gods.deed_share_pct / 100.0 - 0.01);
}

TEST(gods_powers_cost_devotion_and_rest) {
    Rig r;
    r.give(500);
    CHECK(r.cast(Power::LameFoot) == CommandResult::Ok);
    CHECK_EQ(r.devotion(), 500.0 - power_info(uint32_t(Power::LameFoot))->cost);
    CHECK(r.cast(Power::LameFoot) == CommandResult::OnCooldown);
    r.give(1);
    CHECK(r.cast(Power::BadHarvest) == CommandResult::CannotAfford);
    CHECK(r.cast(Power::Earthquake, {-5.0f, 0}) == CommandResult::Invalid);
    Command bogus;
    bogus.type = Command::Type::Power;
    bogus.building = 99;
    CHECK(r.sim.command(r.gd, bogus) == CommandResult::Invalid);
    // Only the gods may cast.
    bogus.building = uint32_t(Power::LameFoot);
    CHECK(r.sim.command(r.sp, bogus) == CommandResult::NotAllowed);
    CHECK(r.sim.command(r.th, bogus) == CommandResult::NotAllowed);
}

TEST(gods_lame_foot_slows_the_hero_and_wears_off) {
    Rig r;
    r.give(500);
    CHECK_EQ(r.sim.effective_speed_pct(r.hero), 100);
    CHECK(r.cast(Power::LameFoot) == CommandResult::Ok);
    run(r.sim, r.sim.config().gods.warn_s + 0.05);  // the omen
    CHECK_EQ(r.sim.effective_speed_pct(r.hero), r.sim.config().gods.lame_speed_pct);
    run(r.sim, r.sim.config().gods.lame_s + 0.5);
    CHECK_EQ(r.sim.effective_speed_pct(r.hero), 100);
}

TEST(gods_bad_harvest_halves_income_and_market_fever_raises_prices) {
    Rig r;
    r.give(500);
    const float income = r.sim.bronze_income();
    CHECK(r.cast(Power::BadHarvest) == CommandResult::Ok);
    run(r.sim, r.sim.config().gods.warn_s + 0.05);  // the omen
    CHECK(std::fabs(r.sim.bronze_income() - income * r.sim.config().gods.harvest_income_pct / 100.0f) < 0.01f);
    const ItemInfo* info = item_info(uint32_t(Item::HeroHp));
    const int plain = r.sim.item_price(r.sp, *info, 0);
    CHECK(r.cast(Power::MarketFever) == CommandResult::Ok);
    run(r.sim, r.sim.config().gods.warn_s + 0.05);  // the omen
    CHECK(r.sim.item_price(r.sp, *info, 0) > plain);
    run(r.sim, r.sim.config().gods.market_s + 1);
    CHECK_EQ(r.sim.item_price(r.sp, *info, 0), plain);
}

TEST(gods_earthquake_hurts_and_stuns_units_the_hero_and_nothing_far_away) {
    Rig r;
    r.sim.set_bot(r.th, false);
    r.give(500);
    const Vec2 at = {128.0f, 128.0f};
    const uint32_t near = r.sim.spawn_unit(r.th, UnitKind::Brute, at + Vec2{3.0f, 0});
    const uint32_t far = r.sim.spawn_unit(r.th, UnitKind::Brute, at + Vec2{60.0f, 0});
    CHECK(r.sim.teleport_hero(r.hero, at));
    const int hp0 = r.sim.heroes().at(r.hero).hp;
    CHECK(r.cast(Power::Earthquake, at) == CommandResult::Ok);
    run(r.sim, r.sim.config().gods.warn_s + 0.05);  // the omen
    CHECK_EQ(r.sim.units().at(near).hp, stats_of(UnitKind::Brute).hp - r.sim.config().gods.quake_unit_damage);
    CHECK(r.sim.units().at(near).stun > 0);
    CHECK_EQ(r.sim.units().at(far).hp, stats_of(UnitKind::Brute).hp);
    CHECK(r.sim.heroes().at(r.hero).hp < hp0);
}

TEST(gods_summoned_beasts_are_capped_and_vanish_when_killed) {
    Rig r;
    r.give(10000);
    const size_t base = r.sim.beasts().size();
    for (int i = 0; i < r.sim.config().gods.summon_max; ++i) {
        CHECK(r.cast(Power::Summon, {100.0f + 5.0f * float(i), 100.0f}) == CommandResult::Ok);
        run(r.sim, power_info(uint32_t(Power::Summon))->cooldown_s + 0.1);
    }
    CHECK_EQ(r.sim.beasts().size(), base + size_t(r.sim.config().gods.summon_max));
    CHECK(r.cast(Power::Summon, {150.0f, 100.0f}) == CommandResult::Invalid);
}

TEST(gods_stillness_holds_the_tooth_fields) {
    Rig r;
    r.sim.set_bot(r.th, false);
    r.give(500);
    Command sow;
    sow.type = Command::Type::Sow;
    for (const auto& [id, b] : r.sim.buildings())
        if (b.kind == BuildingKind::ToothField) sow.building = id;
    sow.kind = UnitKind::Runner;
    run(r.sim, 5);  // fields finish being raised
    CHECK(r.cast(Power::Stillness) == CommandResult::Ok);
    run(r.sim, r.sim.config().gods.warn_s + 0.05);  // the omen
    CHECK(r.sim.command(r.th, sow) == CommandResult::Ok);
    const size_t units = r.sim.units().size();
    run(r.sim, 5);
    CHECK_EQ(r.sim.units().size(), units);  // nothing was raised while still
    run(r.sim, r.sim.config().gods.stillness_s);
    CHECK(r.sim.units().size() > units);
}

TEST(gods_win_when_the_clock_runs_out_but_not_when_a_side_reaches_the_goal) {
    {
        Rig r(20.0f);
        run(r.sim, 21);
        CHECK(r.sim.phase() == kPhaseOver);
        CHECK(r.sim.winner() == Faction::Gods);
    }
    {
        SimConfig c;
        c.kleos_goal = 5;
        Rig r(900.0f, c);
        r.sim.award_kleos(Faction::Sparta, 6);
        run(r.sim, 1);
        CHECK(r.sim.phase() == kPhaseOver);
        CHECK(r.sim.winner() == Faction::Sparta);
    }
    {
        // Without gods the old rule stands.
        Sim s(arena(), [] { SimConfig c; c.match_seconds = 5.0f; return c; }());
        s.add_player(Faction::Sparta, "s", false);
        s.add_player(Faction::Thebes, "t", false);
        s.begin_match();
        s.award_kleos(Faction::Sparta, 3);
        run(s, 6);
        CHECK(s.winner() == Faction::Sparta);
    }
}

TEST(gods_rouse_the_beasts_brings_dead_ones_back_and_widens_their_notice) {
    Rig r;
    r.give(500);
    const uint32_t id = r.sim.beasts().begin()->first;
    CHECK(r.sim.hit_beast_for_tests(id, 100000, r.sp));
    CHECK(r.sim.beasts().at(id).hp <= 0);
    CHECK(r.cast(Power::RouseBeasts) == CommandResult::Ok);
    run(r.sim, r.sim.config().gods.warn_s + 0.05);  // the omen
    CHECK(r.sim.beasts().at(id).hp > 0);
    CHECK(r.sim.rouse_left() > 0);
}

TEST(gods_seal_the_shrines_makes_every_shrine_rest) {
    Rig r;
    r.give(500);
    CHECK(r.cast(Power::SealShrines) == CommandResult::Ok);
    run(r.sim, r.sim.config().gods.warn_s + 0.05);  // the omen
    for (const auto& [id, s] : r.sim.shrines()) CHECK(s.cooldown >= r.sim.config().gods.seal_s - 0.1f);
}

TEST(gods_plague_takes_a_quarter_of_every_units_health) {
    Rig r;
    r.give(500);
    const uint32_t u = r.sim.spawn_unit(r.th, UnitKind::Brute, {100.0f, 100.0f});
    const int hp0 = r.sim.units().at(u).hp;
    CHECK(r.cast(Power::Plague) == CommandResult::Ok);
    run(r.sim, r.sim.config().gods.warn_s + 0.05);  // the omen
    CHECK_EQ(r.sim.units().at(u).hp, hp0 - hp0 * r.sim.config().gods.plague_pct / 100);
}

TEST(gods_smite_lands_after_a_warning_and_only_where_aimed) {
    Rig r;
    r.give(500);
    const Vec2 at = {100.0f, 100.0f};
    const uint32_t near = r.sim.spawn_unit(r.th, UnitKind::Runner, at);
    const uint32_t far = r.sim.spawn_unit(r.th, UnitKind::Runner, at + Vec2{30.0f, 0});
    CHECK(r.cast(Power::Smite, at) == CommandResult::Ok);
    const int hp_far = r.sim.units().at(far).hp;
    run(r.sim, 0.5);
    CHECK_EQ(r.sim.omens().size(), size_t(1));  // marked on the ground while it gathers
    CHECK(r.sim.units().at(near).hp > 0);  // the warning: nothing yet
    run(r.sim, 2.2);
    CHECK(r.sim.units().find(near) == r.sim.units().end() || r.sim.units().at(near).hp <= 0);
    CHECK_EQ(r.sim.units().at(far).hp, hp_far);
    CHECK(r.cast(Power::Smite, at) == CommandResult::OnCooldown);
}

TEST(gods_smite_kills_a_hero_who_stays_under_it) {
    Rig r;
    r.give(500);
    const Vec2 at = {128.0f, 128.0f};
    CHECK(r.sim.teleport_hero(r.hero, at + Vec2{6.0f, 0}));
    CHECK(r.cast(Power::Smite, at) == CommandResult::Ok);
    run(r.sim, r.sim.config().gods.warn_s - 0.2);
    CHECK(r.sim.heroes().at(r.hero).alive);
    run(r.sim, 0.3);
    CHECK(!r.sim.heroes().at(r.hero).alive);
}

TEST(gods_waking_the_minotaur_needs_a_labyrinth) {
    Rig r;
    r.give(500);
    CHECK(r.cast(Power::WakeMinotaur) == CommandResult::Invalid);
    CHECK_EQ(r.devotion(), 500.0);  // nothing was spent
}

TEST(gods_a_dead_spartan_and_shop_sales_feed_devotion) {
    Rig r;
    r.give(0);
    r.sim.damage_hero_for_tests(r.hero, 100000);
    CHECK_EQ(r.devotion(), double(r.sim.config().gods.hero_death_devotion));
    Rig q;
    q.give(0);
    const_cast<Player*>(q.sim.player(q.sp))->drachma = 500;
    CHECK(q.sim.teleport_hero(q.hero, q.sim.shop().pos));
    Command b;
    b.type = Command::Type::Buy;
    b.building = 1;  // hero HP
    CHECK(q.sim.command(q.sp, b) == CommandResult::Ok);
    CHECK(q.devotion() > 0.0);
}

TEST(gods_a_daimon_heals_the_wounded_then_walks_to_a_shrine_to_restore_its_aura) {
    SimConfig c;
    c.gods.start_devotion = 500.0f;
    Rig r(900.0f, c);
    const Vec2 at = r.sim.heroes().at(r.hero).pos;
    r.sim.damage_hero_for_tests(r.hero, 60);
    const int before = r.sim.heroes().at(r.hero).hp;
    CHECK(r.cast(Power::Daimon, at) == CommandResult::Ok);
    CHECK_EQ(r.sim.divines().size(), size_t(1));
    run(r.sim, 1.0);
    CHECK(r.sim.heroes().at(r.hero).hp > before);
    CHECK(r.sim.divines().begin()->second.aura < r.sim.config().gods.aura_max);
    // Sending more than the cap moves the oldest instead of adding.
    for (int i = 0; i < 6; ++i) {
        run(r.sim, 11.0);
        r.cast(Power::Daimon, at);
    }
    CHECK(r.sim.divines().size() <= size_t(r.sim.config().gods.daimon_max));
    // A javelin kills one and costs Devotion.
    const uint32_t id = r.sim.divines().begin()->first;
    const double dev = r.devotion();
    CHECK(r.sim.hit_divine_for_tests(id, 100000));
    CHECK(r.sim.divines().count(id) == 0);
    CHECK(r.devotion() < dev);
}

TEST(beasts_come_in_four_kinds_with_different_strength) {
    Rig r;
    bool seen[4] = {};
    for (const auto& [id, b] : r.sim.beasts()) seen[b.kind & 3] = true;
    int kinds = 0;
    for (bool s : seen) kinds += s;
    CHECK(kinds >= 3);
    CHECK(beast_kind(1).hp < beast_kind(2).hp);
}

TEST(beasts_hunt_traders) {
    SimConfig c;
    c.objectives.beast_peace_s = 0.0f;
    Rig r(900.0f, c);
    const Beast& b = r.sim.beasts().begin()->second;
    const uint32_t tid = r.sim.spawn_unit(r.th, UnitKind::Trader, b.pos + Vec2{3.0f, 0});
    const int before = r.sim.units().at(tid).hp;
    run(r.sim, 4.0);
    CHECK(r.sim.units().count(tid) == 0 || r.sim.units().at(tid).hp < before);
}

TEST(gods_daimon_orders_choose_whom_it_heals_and_where_it_stands_and_a_hit_makes_it_run) {
    SimConfig c;
    c.gods.start_devotion = 500.0f;
    Rig r(900.0f, c);
    const Vec2 at = r.sim.heroes().at(r.hero).pos;
    r.sim.damage_hero_for_tests(r.hero, 60);
    const int before = r.sim.heroes().at(r.hero).hp;
    CHECK(r.cast(Power::Daimon, at) == CommandResult::Ok);
    const uint32_t id = r.sim.divines().begin()->first;
    Command heal;  // heal Thebans only: the Spartan is left alone
    heal.type = Command::Type::Power;
    heal.building = kDaimonHeal;
    heal.units = {id};
    heal.target = {1.0f, 0};
    CHECK(r.sim.command(r.gd, heal) == CommandResult::Ok);
    CHECK_EQ(int(r.sim.divines().at(id).mask), 1);
    run(r.sim, 4.0);
    CHECK_EQ(r.sim.heroes().at(r.hero).hp, before);
    heal.target = {2.0f, 0};  // now the Spartan
    CHECK(r.sim.command(r.gd, heal) == CommandResult::Ok);
    run(r.sim, 4.0);
    CHECK(r.sim.heroes().at(r.hero).hp > before);
    Command mv;
    mv.type = Command::Type::Power;
    mv.building = kDaimonMove;
    mv.units = {id};
    mv.target = at + Vec2{20, 0};
    CHECK(r.sim.command(r.gd, mv) == CommandResult::Ok);
    mv.units = {9999};
    CHECK(r.sim.command(r.gd, mv) == CommandResult::Invalid);
    // Hit: it runs (and survives what used to kill it).
    const Vec2 p0 = r.sim.divines().at(id).pos;
    CHECK(r.sim.hit_divine_for_tests(id, 100));
    run(r.sim, 1.0);
    CHECK(r.sim.divines().count(id) == 1);
    CHECK(distance(r.sim.divines().at(id).pos, p0) > 4.0f);
}

TEST(gods_reshape_the_ground_after_a_warning_and_never_cut_the_map_in_two) {
    std::string err;
    auto loaded = GameMap::load_file(std::string(GORGO_MAPS_DIR) + "/proto0.json", &err);
    CHECK(loaded.has_value());
    auto map = std::make_shared<const GameMap>(std::move(*loaded));
    SimConfig c;
    Sim sim(map, c);
    sim.add_player(Faction::Sparta, "s", false);
    sim.add_player(Faction::Thebes, "t", false);
    const uint8_t gd = sim.add_player(Faction::Gods, "g", false);
    sim.begin_match();
    const auto cast = [&](Power p, Vec2 at) {
        const_cast<Player*>(sim.player(gd))->devotion = 400;
        Command cmd;
        cmd.type = Command::Type::Power;
        cmd.building = uint32_t(p);
        cmd.target = at;
        return sim.command(gd, cmd);
    };
    // Raise a crag on the first open tile that will take one.
    Vec2 spot{};
    for (int ty = 20; ty < 44 && spot.x == 0; ++ty)
        for (int tx = 8; tx < 56; ++tx)
            if (sim.map().walkable_tile(tx, ty) && cast(Power::RaiseCrag, sim.map().tile_center(tx, ty)) == CommandResult::Ok) {
                spot = sim.map().tile_center(tx, ty);
                break;
            }
    CHECK(spot.x > 0);
    CHECK(sim.map().walkable(spot));  // only marked so far
    run(sim, c.gods.warn_s + 0.1);
    CHECK(!sim.map().walkable(spot));
    CHECK_EQ(sim.tile_edits().size(), size_t(1));
    CHECK(map->walkable(spot));  // the shared map is untouched: a new match starts clean
    // A pass: cut it through a mountain tile that allows one.
    int cut = 0;
    for (int ty = 1; ty < 63 && !cut; ++ty)
        for (int tx = 1; tx < 63 && !cut; ++tx) {
            const Vec2 at = sim.map().tile_center(tx, ty);
            if (sim.map().walkable(at) || cast(Power::Pass, at) != CommandResult::Ok) continue;
            run(sim, std::max<double>(c.gods.warn_s, power_info(uint32_t(Power::Pass))->cooldown_s) + 0.1);
            CHECK(sim.map().walkable(at));
            // The pass lays ore bare, and the hero who reaches it is paid.
            CHECK_EQ(sim.lodes().size(), size_t(1));
            const uint32_t hero = sim.heroes().begin()->first;
            const uint8_t owner = sim.heroes().begin()->second.owner;
            const int goods = sim.player(owner)->goods;
            CHECK(sim.teleport_hero(hero, sim.lodes()[0].pos));
            sim.tick();
            CHECK(sim.lodes().empty());
            CHECK_EQ(sim.player(owner)->goods, goods + c.gods.lode_goods);
            cut = 1;
        }
    CHECK(cut);
    // Nothing may be raised on a start.
    run(sim, 30);
    CHECK(cast(Power::RaiseCrag, sim.map().start("thebes")) == CommandResult::Invalid);
    CHECK(sim.map().path_length(sim.map().start("sparta"), sim.map().start("thebes")) > 0);
}

TEST(gods_a_new_crag_sends_a_beast_round_it) {
    std::string err;
    auto loaded = GameMap::load_file(std::string(GORGO_MAPS_DIR) + "/proto0.json", &err);
    CHECK(loaded.has_value());
    auto map = std::make_shared<const GameMap>(std::move(*loaded));
    // An open 5 x 5 patch: a beast on its west side, the hero on its east, a crag raised between them.
    int cx = -1, cy = -1;
    for (int ty = 18; ty < 46 && cx < 0; ++ty)
        for (int tx = 10; tx < 54 && cx < 0; ++tx) {
            bool open = true;
            for (int y = -2; y <= 2; ++y)
                for (int x = -2; x <= 2; ++x) open = open && map->walkable_tile(tx + x, ty + y);
            if (open) cx = tx, cy = ty;
        }
    CHECK(cx > 0);
    SimConfig c;
    const Vec2 west = map->tile_center(cx - 1, cy), crag = map->tile_center(cx, cy), east = map->tile_center(cx + 1, cy);
    c.objectives.beast_spots = {west};
    c.objectives.beast_pace_radius = 0.0f;
    c.objectives.beast_roam_radius = 0.0f;
    c.objectives.beast_aggro = 30.0f;
    c.objectives.beast_leash = 60.0f;
    Sim sim(map, c);
    sim.add_player(Faction::Sparta, "s", false);
    const uint8_t gd = sim.add_player(Faction::Gods, "g", false);
    sim.begin_match();
    const_cast<Player*>(sim.player(gd))->devotion = 400;
    Command cmd;
    cmd.type = Command::Type::Power;
    cmd.building = uint32_t(Power::RaiseCrag);
    cmd.target = crag;
    CHECK(sim.command(gd, cmd) == CommandResult::Ok);
    run(sim, c.gods.warn_s + 0.1);
    CHECK(!sim.map().walkable(crag));
    const uint32_t hero = sim.heroes().begin()->first;
    CHECK(sim.teleport_hero(hero, east));
    const Hero& h = sim.heroes().begin()->second;
    float nearest = 1e9f;
    for (int i = 0; i < 60 * 8; ++i) {
        sim.tick();
        if (h.alive) nearest = std::min(nearest, distance(sim.beasts().begin()->second.pos, h.pos));
    }
    CHECK(nearest <= c.objectives.beast_reach + 0.5f);
}

TEST(gods_a_crag_bursting_up_hurts_whoever_is_beside_it) {
    std::string err;
    auto loaded = GameMap::load_file(std::string(GORGO_MAPS_DIR) + "/proto0.json", &err);
    CHECK(loaded.has_value());
    auto map = std::make_shared<const GameMap>(std::move(*loaded));
    SimConfig c;
    Sim sim(map, c);
    sim.add_player(Faction::Sparta, "s", false);
    const uint8_t gd = sim.add_player(Faction::Gods, "g", false);
    sim.begin_match();
    const uint32_t hero = sim.heroes().begin()->first;
    const Hero& h = sim.heroes().begin()->second;
    for (int ty = 20; ty < 44; ++ty)
        for (int tx = 10; tx < 54; ++tx) {
            const Vec2 crag = map->tile_center(tx, ty), beside = map->tile_center(tx - 1, ty);
            if (!map->walkable(crag) || !map->walkable(beside)) continue;
            const_cast<Player*>(sim.player(gd))->devotion = 400;
            Command cmd;
            cmd.type = Command::Type::Power;
            cmd.building = uint32_t(Power::RaiseCrag);
            cmd.target = crag;
            if (sim.command(gd, cmd) != CommandResult::Ok) continue;
            CHECK(sim.teleport_hero(hero, beside));
            const int before = h.hp;
            for (int i = 0; i < 60 * 3; ++i) sim.tick();
            CHECK(!sim.map().walkable(crag));
            CHECK(h.hp < before);
            return;
        }
    CHECK(false);
}
