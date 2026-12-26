// The Gods: Devotion, powers, and the timeout win (gods.h).
#include <cmath>
#include <memory>

#include "gorgo/game/bots.h"
#include "gorgo/game/maze_host.h"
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
        c.world_events.enabled = false;  // a pack or a deer would be counted with the beasts
        c.scenery.gate_cut_pct = 0;  // the arena's pass is mid-field, where these blows land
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
    const double trickle = r.sim.config().gods.prayers_min_per_s * 10.0;  // two units pray less than the least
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

TEST(gods_never_win_the_most_kleos_takes_a_match_that_runs_out_and_a_tie_is_nobodys) {
    {
        Rig r(20.0f);
        run(r.sim, 21);
        CHECK(r.sim.phase() == kPhaseOver);
        CHECK(r.sim.winner() == Faction::None);  // (nobody has any Kleos)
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
    CHECK(nearest <= beast_stand(sim.beasts().begin()->second.kind) + 0.5f);  // round it, and up to him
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

// ---- every power against every side -----------------------------------------------------------------------------------

namespace {

// The Gods against all four playing sides, with one fighter of each side and a beast on one spot.
struct AllSides : Rig {
    uint8_t at = 0, mc = 0;
    Vec2 spot{};
    static SimConfig quick(float ship_s) {
        SimConfig c;
        c.gods.giant_after_s = 0;
        c.gods.giant_lead = 0;
        c.merchants.ship_s = ship_s;
        return c;
    }
    explicit AllSides(float ship_s = 5.0f) : Rig(900.0f, quick(ship_s)) {
        at = sim.add_player(Faction::Athens, "a", false);
        mc = sim.add_player(Faction::Merchants, "m", false);
        CHECK(at != 255 && mc != 255);
        for (uint8_t p : {th, at, mc}) sim.set_bot(p, false);
        run(sim, 5);
    }
    struct Crowd { uint32_t theban, athenian, guard, caravan, beast; };
    Crowd gather(Vec2 where) {
        give(1000);
        CHECK(cast(Power::Summon, where) == CommandResult::Ok);
        run(sim, sim.config().gods.warn_s + 0.05);
        uint32_t beast = 0;
        for (const auto& [id, b] : sim.beasts())
            if (b.summoned) beast = id;
        CHECK(beast != 0);
        spot = sim.beasts().at(beast).pos;
        return Crowd{0, 0, 0, 0, beast};
    }
    int hp(uint32_t unit) const {
        const auto it = sim.units().find(unit);
        return it == sim.units().end() ? 0 : it->second.hp;
    }
    int beast_hp(uint32_t id) const {
        const auto it = sim.beasts().find(id);
        return it == sim.beasts().end() ? 0 : it->second.hp;
    }
    int hero_hp() const { return sim.heroes().at(hero).hp; }
};

}  // namespace

TEST(gods_every_harmful_blow_reaches_every_side_and_the_beasts) {
    for (const Power power : {Power::Smite, Power::Earthquake, Power::RaiseCrag, Power::River, Power::GiantCrush}) {
        // Somewhere the power may be cast (a river needs a shore in reach, so look about).
        std::unique_ptr<AllSides> rig;
        AllSides::Crowd c{};
        CommandResult res = CommandResult::Invalid;
        for (int i = 0; i < 64 && res != CommandResult::Ok; ++i) {
            rig = std::make_unique<AllSides>();
            const Vec2 size{rig->sim.map().world_width(), rig->sim.map().world_height()};
            c = rig->gather(i == 0 ? rig->sim.heroes().at(rig->hero).pos : Vec2{size.x * (float(i % 8) + 0.5f) / 8.0f, size.y * (float(i / 8) + 0.5f) / 8.0f});
            rig->give(1000);
            res = rig->cast(power, rig->spot);
        }
        CHECK(res == CommandResult::Ok);
        AllSides& r = *rig;
        // Everyone steps into the mark just before it lands (a caravan would not otherwise stand still for it).
        run(r.sim, (power == Power::GiantCrush ? r.sim.config().gods.giant_warn_s : r.sim.config().gods.warn_s) - 0.05);
        c.theban = r.sim.spawn_unit(r.th, UnitKind::Brute, r.spot), c.athenian = r.sim.spawn_unit(r.at, UnitKind::Brute, r.spot);
        c.guard = r.sim.spawn_unit(r.mc, UnitKind::Guard, r.spot), c.caravan = r.sim.spawn_unit(r.mc, UnitKind::Trader, r.spot);
        CHECK(r.sim.teleport_hero(r.hero, r.spot));
        const int t = r.hp(c.theban), a = r.hp(c.athenian), g = r.hp(c.guard), v = r.hp(c.caravan), b = r.beast_hp(c.beast), h = r.hero_hp();
        run(r.sim, power == Power::GiantCrush ? 0.1 + r.sim.config().gods.typhon_stomp_wind : 0.1);  // (his foot is raised first)
        const bool all = r.hp(c.theban) < t && r.hp(c.athenian) < a && r.hp(c.guard) < g && r.hp(c.caravan) < v && r.beast_hp(c.beast) < b && r.hero_hp() < h;
        if (!all) std::printf("      power %d: theban %d>%d athenian %d>%d guard %d>%d caravan %d>%d beast %d>%d hero %d>%d\n", int(power), t,
                              r.hp(c.theban), a, r.hp(c.athenian), g, r.hp(c.guard), v, r.hp(c.caravan), b, r.beast_hp(c.beast), h, r.hero_hp());
        CHECK(all);
    }
}

TEST(gods_the_giant_comes_only_for_a_clear_leader_late_on_and_not_twice_running) {
    Rig r;
    r.give(2000);
    r.sim.give_kleos_for_tests(Faction::Thebes, 120);
    const Vec2 at = r.sim.map().start("thebes");
    run(r.sim, 590.0);
    r.give(2000);
    CHECK(r.cast(Power::GiantCrush, at) == CommandResult::Invalid);  // not in the first ten minutes
    run(r.sim, 11.0);
    r.give(2000);
    r.sim.give_kleos_for_tests(Faction::Sparta, r.sim.kleos(Faction::Thebes) - r.sim.kleos(Faction::Sparta) - 49);
    CHECK(r.cast(Power::GiantCrush, at) == CommandResult::Invalid);  // 49 ahead is not enough
    r.sim.give_kleos_for_tests(Faction::Sparta, -1);
    CHECK(r.cast(Power::GiantCrush, at) == CommandResult::Ok);
    run(r.sim, 250.0);  // past the power's own cooldown
    r.give(2000);
    r.sim.give_kleos_for_tests(Faction::Thebes, 200);
    CHECK(r.cast(Power::GiantCrush, at) == CommandResult::Invalid);  // the same side, too soon
    r.sim.give_kleos_for_tests(Faction::Sparta, 500);
    CHECK(r.cast(Power::GiantCrush, at) == CommandResult::Ok);  // another side that runs away with it is fair game
}

TEST(gods_lame_foot_slows_every_side) {
    float gone[2][4] = {};
    for (int cursed = 0; cursed < 2; ++cursed) {
        AllSides r;
        const uint8_t owner[3] = {r.th, r.at, r.mc};
        const Vec2 from = r.sim.heroes().at(r.hero).pos;
        uint32_t ids[3];
        for (int i = 0; i < 3; ++i) ids[i] = r.sim.spawn_unit(owner[i], i == 2 ? UnitKind::Guard : UnitKind::Brute, from);
        r.give(1000);
        if (cursed) CHECK(r.cast(Power::LameFoot) == CommandResult::Ok);
        run(r.sim, r.sim.config().gods.warn_s + 0.05);
        Vec2 start[3];
        for (int i = 0; i < 3; ++i) {
            Command c;
            c.type = Command::Type::Move;
            c.units = {ids[i]};
            start[i] = r.sim.units().at(ids[i]).pos;
            c.target = start[i] + Vec2{40.0f, 0};
            CHECK(r.sim.command(owner[i], c) == CommandResult::Ok);
        }
        run(r.sim, 1.0);
        for (int i = 0; i < 3; ++i) gone[cursed][i] = distance(r.sim.units().at(ids[i]).pos, start[i]);
        gone[cursed][3] = float(r.sim.effective_speed_pct(r.hero));
    }
    for (int i = 0; i < 4; ++i) CHECK(gone[1][i] < gone[0][i] * 0.8f);
}

TEST(gods_bad_harvest_and_stillness_fall_on_the_spartan_and_the_merchants_too) {
    for (const bool cursed : {false, true}) {
        AllSides r;
        Command ship;
        ship.type = Command::Type::Trade;
        ship.building = uint32_t(MerchantAction::Ship);
        CHECK(r.sim.command(r.mc, ship) == CommandResult::Ok);
        r.give(1000);
        if (cursed) CHECK(r.cast(Power::BadHarvest) == CommandResult::Ok);
        run(r.sim, r.sim.config().gods.warn_s + 0.05);
        const double silver = r.sim.player(r.mc)->bronze, drachma = r.sim.player(r.sp)->drachma;
        r.sim.pay_maze_loot(0, r.sp, 100, 0, 0, false);
        CHECK_EQ(int(r.sim.player(r.sp)->drachma - drachma), cursed ? 50 : 100);
        run(r.sim, 6.0);
        CHECK_EQ(int(r.sim.player(r.mc)->bronze - silver), r.sim.config().merchants.ship_pay / (cursed ? 2 : 1));
    }
    AllSides r;
    Command ship;
    ship.type = Command::Type::Trade;
    ship.building = uint32_t(MerchantAction::Ship);
    r.give(1000);
    CHECK(r.cast(Power::Stillness) == CommandResult::Ok);
    run(r.sim, r.sim.config().gods.warn_s + 0.05);
    CHECK(r.sim.command(r.mc, ship) == CommandResult::Ok);
    HeroInput cry;
    cry.buttons = kBtnCry;
    r.sim.set_hero_input(r.sp, cry);
    run(r.sim, 0.1);
    const float cd = r.sim.heroes().at(r.hero).cry_cd;
    CHECK(cd > 0);
    run(r.sim, 8.0);
    CHECK_EQ(r.sim.heroes().at(r.hero).cry_cd, cd);  // the war cry does not come back
    CHECK_EQ(r.sim.merchant().trips, 0);             // and the ship lies becalmed
}

TEST(gods_aimed_blows_sink_merchant_ships_and_the_hunt_takes_any_side) {
    {
        AllSides r(60.0f);  // the real voyage: slow enough to lead with a bolt
        Command ship;
        ship.type = Command::Type::Trade;
        ship.building = uint32_t(MerchantAction::Ship);
        CHECK(r.sim.command(r.mc, ship) == CommandResult::Ok);
        run(r.sim, 1.0);
        Vec2 at;
        CHECK(r.sim.ship_at(0, at));  // it is out on the water where the Gods can see it
        CHECK(!r.sim.map().walkable(at));
        r.give(1000);
        CHECK(r.cast(Power::Smite, at) == CommandResult::Ok);
        run(r.sim, r.sim.config().gods.warn_s - 0.05);
        CHECK(r.sim.ship_at(0, at));
        const double silver = r.sim.player(r.mc)->bronze;
        run(r.sim, 60.0);
        CHECK(r.sim.merchant().ships.empty());
        CHECK_EQ(r.sim.merchant().trips, 0);
        CHECK_EQ(r.sim.player(r.mc)->bronze, silver);  // the cargo went down with it
    }
    for (int side = 0; side < 3; ++side) {
        AllSides r;
        const uint8_t owner[3] = {r.th, r.at, r.mc};
        const Vec2 where = r.sim.heroes().at(r.hero).pos + Vec2{50.0f, 0};
        const uint32_t id = r.sim.spawn_unit(owner[side], side == 2 ? UnitKind::Guard : UnitKind::Brute, where);
        r.give(1000);
        CHECK(r.cast(Power::GiantHunt, r.sim.units().at(id).pos) == CommandResult::Ok);
        run(r.sim, r.sim.config().gods.giant_warn_s + 8.0);
        CHECK(r.hp(id) < (side == 2 ? 600 : 400));
    }
}

TEST(gods_a_giant_only_stomps_where_something_stands) {
    AllSides r;
    r.give(1000);
    const Vec2 where = r.sim.heroes().at(r.hero).pos + Vec2{40.0f, 0};
    const uint32_t id = r.sim.spawn_unit(r.th, UnitKind::Brute, where);
    CHECK(r.cast(Power::GiantHunt, r.sim.units().at(id).pos) == CommandResult::Ok);
    r.sim.take_events();
    int stomps = 0, bare = 0;
    for (int i = 0; i < int((r.sim.config().gods.giant_warn_s + 20.0f) * r.sim.config().tick_hz); ++i) {
        r.sim.tick();
        for (const Event& e : r.sim.take_events()) {
            if (e.type != Event::Type::GodPower || e.a != uint32_t(Power::GiantHunt) || e.value != 2) continue;
            ++stomps;
            bool someone = false;  // (whoever it killed is gone by now: the dead count)
            for (const auto& [uid, u] : r.sim.units()) someone |= distance(u.pos, e.pos) <= r.sim.config().gods.giant_radius + 1.0f;
            for (const auto& [bid, b] : r.sim.buildings()) someone |= distance(b.pos, e.pos) <= r.sim.config().gods.giant_radius;
            for (const auto& [bid, b] : r.sim.beasts()) someone |= distance(b.pos, e.pos) <= r.sim.config().gods.giant_radius + 1.0f;
            someone |= distance(r.sim.heroes().at(r.hero).pos, e.pos) <= r.sim.config().gods.giant_radius + 1.0f;
            bare += !someone;
        }
    }
    CHECK(stomps > 0);
    CHECK(bare <= 1);  // (the blow that kills the last one there leaves nobody to count)
}

TEST(gods_a_giant_comes_down_where_its_mark_was) {
    for (const Power power : {Power::GiantCrush, Power::GiantHunt}) {
        AllSides r;
        r.give(1000);
        const Vec2 size{r.sim.map().world_width(), r.sim.map().world_height()};
        // Well away from the middle, once on open ground and once on rock or water.
        Vec2 blocked{-1, -1};
        for (float y = 2.0f; y < size.y * 0.25f && blocked.x < 0; y += 1.0f)
            for (float x = 2.0f; x < size.x * 0.25f && blocked.x < 0; x += 1.0f)
                if (!r.sim.map().walkable({x, y})) blocked = {x, y};
        for (const Vec2 aim : {r.sim.map().start("thebes"), blocked}) {
            if (aim.x < 0) continue;
            AllSides t;
            t.give(1000);
            CHECK(t.cast(power, aim) == CommandResult::Ok);
            CHECK_EQ(t.sim.omens().size(), 1u);
            const Vec2 mark = t.sim.omens()[0].pos;
            CHECK(distance(mark, t.sim.map().nearest_walkable(aim)) < 0.01f);
            for (int i = 0; i < 1000 && t.sim.giants().empty(); ++i) t.sim.tick();
            CHECK_EQ(t.sim.giants().size(), 1u);
            CHECK(distance(t.sim.giants()[0].pos, mark) < 0.01f);
        }
    }
}

TEST(gods_offer_athens_a_deal_and_only_athens_pays_for_breaking_it) {
    AllSides r;
    r.give(1000);
    Command c;
    c.type = Command::Type::Power;
    c.building = kDealOffer + 2;  // (kPactSeats: Athens)
    CHECK(r.sim.command(r.gd, c) == CommandResult::Ok);
    Command yes;
    yes.type = Command::Type::Power;
    yes.building = kDealAccept;
    CHECK(r.sim.command(r.at, yes) == CommandResult::Ok);
    run(r.sim, r.sim.config().gods.deal_vow_s + 0.1);
    for (const auto& d : r.sim.deals()) CHECK(!d.from_gods);  // (the oracle goes on offering its own)
    CHECK_EQ(r.sim.harvest_left(), 0.0f);  // Thebes is not punished for it
    const double broke = r.sim.player(r.at)->bronze;
    run(r.sim, 10.0);
    const double halved = r.sim.config().athens.base_bronze * 10.0 * r.sim.config().gods.harvest_income_pct / 100.0;
    CHECK(std::fabs(r.sim.player(r.at)->bronze - broke - halved) < 0.5);
}

// ---- Cast below ---------------------------------------------------------------------------------------------------

namespace {

struct Below : AllSides {
    MazeHost host{1, 0};
    std::vector<MazePortal> gates;
    Below() {
        const std::vector<Vec2> inside = host.entrance_positions();
        for (size_t i = 0; i < inside.size(); ++i) gates.push_back({{40.0f + 8.0f * float(i), 40.0f}, inside[i]});
        sim.set_maze(host.map(), gates);
        std::vector<Vec2> pits;
        for (const auto& v : host.vaults()) pits.push_back(v.pos);
        sim.set_maze_pits(pits);
        give(1000);
        sim.set_boss_pos({kMazeWorldX - 500.0f, 0.0f});  // out of the way
    }
    void throw_at(Vec2 at) {
        CHECK(cast(Power::CastBelow, at) == CommandResult::Ok);
        run(sim, sim.config().gods.cast_warn_s + 0.05);
    }
    Vec2 pos(uint32_t u) const { return sim.units().at(u).pos; }
    CommandResult order(uint8_t player, uint32_t unit, Vec2 to) {
        Command c;
        c.type = Command::Type::Move;
        c.units = {unit};
        c.target = to;
        return sim.command(player, c);
    }
};

}  // namespace

TEST(gods_cast_below_takes_every_side_in_the_ring_and_nobody_else) {
    Below r;
    const Vec2 at{120.0f, 120.0f};
    const uint32_t theban = r.sim.spawn_unit(r.th, UnitKind::Runner, at);
    const uint32_t athenian = r.sim.spawn_unit(r.at, UnitKind::Trader, at + Vec2{2, 0});
    const uint32_t far = r.sim.spawn_unit(r.th, UnitKind::Trader, at - Vec2{30, 0});  // (a fighter would come running)
    r.sim.teleport_hero(r.hero, at + Vec2{0, 2});
    CHECK(r.cast(Power::CastBelow, at) == CommandResult::Ok);
    run(r.sim, r.sim.config().gods.cast_warn_s - 0.3);
    CHECK(!in_maze(r.pos(theban)));  // the warning is time to run
    run(r.sim, 0.4);
    CHECK(in_maze(r.pos(theban)));
    CHECK(in_maze(r.pos(athenian)));
    CHECK(!in_maze(r.pos(far)));
    CHECK(in_maze(r.sim.heroes().at(r.hero).pos));
}

TEST(gods_a_unit_below_drops_a_cart_it_was_told_to_guard_on_the_surface) {
    Below r;
    const Vec2 at{120.0f, 120.0f};
    const uint32_t u = r.sim.spawn_unit(r.th, UnitKind::Runner, at);
    r.throw_at(at);
    const uint32_t cart = r.sim.spawn_unit(r.th, UnitKind::Trader, at - Vec2{30, 0});
    const_cast<Unit&>(r.sim.units().at(u)).escort = cart;
    run(r.sim, r.sim.config().gods.cast_stun_s + 0.5);
    CHECK_EQ(r.sim.units().at(u).escort, 0u);
    CHECK(r.sim.units().at(u).order != Unit::Order::AttackMove);
}

TEST(gods_a_unit_below_answers_its_owner_there_and_left_alone_finds_the_way_out) {
    Below r;
    const Vec2 at{120.0f, 120.0f};
    const uint32_t u = r.sim.spawn_unit(r.th, UnitKind::Runner, at);
    r.throw_at(at);
    CHECK(in_maze(r.pos(u)));
    CHECK(r.order(r.th, u, at) == CommandResult::Invalid);  // nobody walks up through the rock
    const Vec2 pit = r.pos(u);
    CHECK(r.order(r.th, u, r.gates[0].inside) == CommandResult::Ok);
    run(r.sim, 3);
    CHECK(distance(r.pos(u), pit) > 1.0f);
    Command stop;
    stop.type = Command::Type::Stop;
    stop.units = {u};
    CHECK(r.sim.command(r.th, stop) == CommandResult::Ok);
    for (int i = 0; i < 300 && in_maze(r.pos(u)); ++i) run(r.sim, 1);
    CHECK(!in_maze(r.pos(u)));
}

TEST(gods_the_minotaur_kills_what_it_reaches_below) {
    Below r;
    const Vec2 at{120.0f, 120.0f};
    const uint32_t u = r.sim.spawn_unit(r.th, UnitKind::Runner, at);
    r.throw_at(at);
    r.sim.set_boss_pos(r.pos(u));
    run(r.sim, 2);
    CHECK(r.sim.units().count(u) == 0 || r.sim.units().at(u).hp <= 0);
}

TEST(gods_a_bot_spartan_cast_below_finds_his_way_back_up) {
    Below r;
    const Vec2 at{120.0f, 120.0f};
    r.sim.teleport_hero(r.hero, at);
    r.throw_at(at);
    CHECK(in_maze(r.sim.heroes().at(r.hero).pos));
    r.sim.set_bot(r.sp, true);
    Bot bot(3);
    for (int i = 0; i < 180 * 60 && in_maze(r.sim.heroes().at(r.hero).pos); ++i) {
        bot.think(r.sim, r.sp);
        r.sim.tick();
    }
    CHECK(!in_maze(r.sim.heroes().at(r.hero).pos));
}

TEST(gods_a_ship_that_goes_down_takes_its_papers_with_it) {
    AllSides r(60.0f);
    Command ship;
    ship.type = Command::Type::Trade;
    ship.building = uint32_t(MerchantAction::Ship);
    r.sim.give_silver_for_tests(r.mc, -r.sim.player(r.mc)->bronze);
    CHECK(r.sim.command(r.mc, ship) == CommandResult::Ok);  // on credit
    run(r.sim, 1.0);
    Vec2 at;
    CHECK(r.sim.ship_at(0, at));
    r.give(1000);
    CHECK(r.cast(Power::Smite, at) == CommandResult::Ok);
    run(r.sim, r.sim.config().gods.warn_s + 0.5);
    CHECK(r.sim.merchant().ships.empty());
    const MerchantConfig m = r.sim.config().merchants;
    r.sim.give_silver_for_tests(r.mc, m.ship_cost - r.sim.player(r.mc)->bronze);
    CHECK(r.sim.command(r.mc, ship) == CommandResult::Ok);  // paid for this time
    run(r.sim, m.ship_s - 0.5);
    const double before = r.sim.player(r.mc)->bronze;  // whatever else came in meanwhile does not count
    run(r.sim, 1.0);
    CHECK(r.sim.merchant().ships.empty());
    CHECK(r.sim.player(r.mc)->bronze - before >= double(m.ship_pay));  // nothing taken back for the one that sank
}

TEST(gods_spare_last_place_and_the_badly_behind_on_the_score_that_was_reported) {
    Rig r;
    Sim& sim = r.sim;
    sim.add_player(Faction::Athens, "a", false);
    sim.add_player(Faction::Merchants, "m", false);
    const auto score = [&](Faction f, int to) { sim.give_kleos_for_tests(f, to - sim.kleos(f)); };
    score(Faction::Sparta, 102), score(Faction::Thebes, 5), score(Faction::Athens, 21), score(Faction::Merchants, 76);
    CHECK(sim.far_behind(Faction::Thebes));
    CHECK(sim.far_behind(Faction::Athens));
    CHECK(!sim.far_behind(Faction::Merchants));
    CHECK(!sim.far_behind(Faction::Sparta));
}

TEST(typhon_throws_runners_that_die_to_one_hit_and_mountains_that_stay) {
    AllSides r;
    r.give(1000);
    const Vec2 where = r.sim.heroes().at(r.hero).pos + Vec2{40.0f, 0};
    const uint32_t id = r.sim.spawn_unit(r.th, UnitKind::Brute, where);
    CHECK(r.cast(Power::GiantHunt, r.sim.units().at(id).pos) == CommandResult::Ok);
    int brood = 0;
    float wound = 0;
    bool raised = false;
    for (int i = 0; i < int((r.sim.config().gods.giant_warn_s + 25.0f) * r.sim.config().tick_hz); ++i) {
        r.sim.tick();
        for (const auto& [bid, b] : r.sim.beasts()) {
            if (!b.brood) continue;
            ++brood;
            CHECK(b.hp <= 10);
        }
        for (const Sim::Giant& gt : r.sim.giants())
            if (gt.act == kTyphonRock) wound += 1.0f / float(r.sim.config().tick_hz);
        for (const Sim::TileEdit& e : r.sim.tile_edits()) raised |= e.code == r.sim.map().terrain_code("mountain");
        for (const auto& [uid, u] : r.sim.units()) CHECK(r.sim.map().walkable(u.pos));  // nobody is buried
    }
    CHECK(brood > 0);
    CHECK(wound >= 1.5f);  // the mountain was seen being gathered
    CHECK(raised);
}
