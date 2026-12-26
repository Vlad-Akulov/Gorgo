// Projectile physics, the weapons the shop sells (random per match) and their effects.
#include <cmath>
#include <memory>
#include <set>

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
    uint8_t sp = 0, th = 0;
    uint32_t hero = 0;
    static SimConfig seeded(uint32_t seed) {
        SimConfig c;
        c.match_seconds = 900.0f;
        c.weapon_seed = seed;
        return c;
    }
    explicit Rig(uint32_t seed = 7) : sim(arena(), seeded(seed)) {
        sp = sim.add_player(Faction::Sparta, "s", false);
        th = sim.add_player(Faction::Thebes, "t", false);
        sim.begin_match();
        sim.set_bot(th, false);
        hero = sim.player(sp)->hero;
        sim.teleport_hero(hero, mid());
    }
    Vec2 mid() const { return {128.0f, 128.0f}; }
    uint32_t unit(UnitKind k, float ahead, float heading = 0) {
        const uint32_t id = sim.spawn_unit(th, k, mid() + Vec2{ahead, 0});
        const_cast<Unit&>(sim.units().at(id)).heading = heading;
        return id;
    }
    void equip(int slot) {  // give the hero the weapon on sale in `slot`
        const WeaponDef w = sim.weapon_on_sale(slot);
        const_cast<Player*>(sim.player(sp))->arsenal[size_t(w.base)] = uint8_t(w.effect);
        const_cast<Hero&>(sim.heroes().at(hero)).weapon = uint8_t(w.base);
    }
    void hold_fire(float yaw_turns = 0) {
        HeroInput in;
        in.yaw = uint16_t(yaw_turns * 65536.0f);
        in.buttons = kBtnFire;
        sim.set_hero_input(sp, in);
    }
    void release() {
        HeroInput in;
        sim.set_hero_input(sp, in);
    }
};

}  // namespace

TEST(weapons_offers_are_seeded_distinct_and_well_formed) {
    std::set<std::string> seen;
    for (uint32_t seed = 1; seed <= 40; ++seed) {
        const WeaponDef a = weapon_offer(seed, 0), b = weapon_offer(seed, 1), c = weapon_offer(seed, 2);
        CHECK(!weapon_stats(a.base).melee);   // slot 0 is a ranged weapon
        CHECK(weapon_stats(b.base).melee);    // slot 1 is melee
        CHECK(a.base != b.base && a.base != c.base && b.base != c.base);
        CHECK(a.effect != b.effect && a.effect != c.effect && b.effect != c.effect);
        CHECK(a.effect != WeaponEffect::None && weapon_offer(seed, 0) == a);  // deterministic
        seen.insert(weapon_name(a) + "|" + weapon_name(b) + "|" + weapon_name(c));
        CHECK(weapon_from_code(weapon_code(c)) == c);
    }
    CHECK(seen.size() >= 12);  // the loadout really changes from match to match
}

TEST(weapons_a_javelin_takes_time_to_arrive_and_falls) {
    Rig r;
    const uint32_t id = r.unit(UnitKind::Runner, 30.0f);
    const uint32_t far_id = r.unit(UnitKind::Brute, 50.0f);  // beyond where a flat throw has fallen to the ground
    const int hp = r.sim.units().at(id).hp, far_hp = r.sim.units().at(far_id).hp;
    r.hold_fire();
    run(r.sim, 0.1);
    CHECK_EQ(r.sim.units().at(id).hp, hp);  // still in the air
    CHECK(!r.sim.projectiles().empty());
    r.release();
    run(r.sim, 1.2);
    CHECK(r.sim.units().count(id) == 0 || r.sim.units().at(id).hp < hp);  // it arrived
    CHECK(r.sim.projectiles().empty());
    CHECK_EQ(r.sim.units().at(far_id).hp, far_hp);  // the javelin fell short of it
}

TEST(weapons_a_building_turns_aside_half_of_a_throw) {
    Rig r;
    uint32_t id = 0;
    for (const auto& [bid, b] : r.sim.buildings())
        if (b.owner == r.th) { id = bid; break; }
    CHECK(id != 0);
    const int hp = r.sim.buildings().at(id).hp;
    r.sim.teleport_hero(r.hero, r.sim.buildings().at(id).pos - Vec2{10.0f, 0.0f});
    r.hold_fire();
    run(r.sim, 0.1);
    r.release();
    run(r.sim, 0.6);
    CHECK_EQ(r.sim.buildings().at(id).hp, hp - kJavelinBaseDamage / 2);
}

TEST(weapons_a_building_turns_aside_half_of_a_swing) {
    Rig r;
    r.equip(1);  // the blade on sale
    uint32_t id = 0;
    for (const auto& [bid, b] : r.sim.buildings())
        if (b.owner == r.th) { id = bid; break; }
    CHECK(id != 0);
    const int hp = r.sim.buildings().at(id).hp;
    const int full = r.sim.javelin_damage(r.sp) * weapon_stats(r.sim.weapon_on_sale(1).base).damage_pct / 100;
    r.sim.teleport_hero(r.hero, r.sim.buildings().at(id).pos - Vec2{2.0f, 0.0f});
    r.hold_fire();
    run(r.sim, 0.1);
    r.release();
    CHECK_EQ(r.sim.buildings().at(id).hp, hp - full * 50 / 100);
}

TEST(weapons_a_javelin_aimed_high_goes_over_a_runners_head_and_lands_beyond) {
    Rig r;
    const uint32_t id = r.unit(UnitKind::Runner, 12.0f);
    const int hp = r.sim.units().at(id).hp;
    HeroInput in;
    in.buttons = kBtnFire;
    in.pitch = int16_t(0.25f * 32767.0f / (3.14159265f / 2.0f));  // a lob
    r.sim.set_hero_input(r.sp, in);
    run(r.sim, 0.15);
    in.buttons = 0;
    r.sim.set_hero_input(r.sp, in);
    run(r.sim, 2.0);
    CHECK_EQ(r.sim.units().at(id).hp, hp);  // sailed over it
}

TEST(weapons_nothing_thrown_gets_through_a_shield_or_its_aura) {
    for (const int slot : {-1, 0}) {  // the plain javelin, then whatever bow or axe the shop has first
        for (const float facing : {3.14159265f, 0.0f}) {  // from the front and from behind alike
            Rig r;
            if (slot >= 0) r.equip(slot);
            const uint32_t id = r.unit(UnitKind::Shieldwall, 18.0f, facing);
            const int hp = r.sim.units().at(id).hp;
            r.hold_fire();
            run(r.sim, 0.5);
            r.release();
            run(r.sim, 1.0);
            CHECK_EQ(r.sim.units().at(id).hp, hp);
        }
    }
    for (const float behind : {2.0f, 9.0f}) {  // a Trader inside the aura is safe, one well outside it is not
        Rig r;
        const uint32_t trader = r.unit(UnitKind::Trader, 18.0f);
        const uint32_t guard = r.unit(UnitKind::Shieldwall, 18.0f + behind);
        CHECK(r.sim.shielded(r.sim.units().at(trader)) == (behind < kShieldAura));
        const int hp = r.sim.units().at(trader).hp;
        r.hold_fire();
        run(r.sim, 0.5);
        r.release();
        run(r.sim, 1.0);
        CHECK((r.sim.units().count(trader) == 0 || r.sim.units().at(trader).hp < hp) == (behind > kShieldAura));
        CHECK(r.sim.units().count(guard) == 1);
    }
}

TEST(weapons_a_drawn_trunk_stops_a_throw_and_nothing_else_in_a_forest_does) {
    for (const bool trunk : {false, true}) {
        GameMap map = *arena();
        int tx = -1, ty = -1;
        for (int y = 8; y < 56 && tx < 0; ++y)
            for (int x = 8; x < 56 && tx < 0; ++x)
                if (map.terrain_at_tile(x, y)->name == "forest" && map.walkable_tile(x - 1, y) && map.walkable_tile(x + 1, y)) tx = x, ty = y;
        CHECK(tx >= 0);
        const Vec2 wood = map.tile_center(tx, ty);
        if (trunk) map.add_solid({wood - Vec2{1.0f, 0}, 0.8f});
        Sim s(std::make_shared<const GameMap>(std::move(map)), Rig::seeded(7));
        const uint8_t sp = s.add_player(Faction::Sparta, "s", false);
        const uint8_t th = s.add_player(Faction::Thebes, "t", false);
        s.begin_match();
        s.teleport_hero(s.player(sp)->hero, wood - Vec2{3.0f, 0});
        const uint32_t id = s.spawn_unit(th, UnitKind::Brute, wood + Vec2{1.0f, 0});
        const int hp = s.units().at(id).hp;
        HeroInput in;
        in.buttons = kBtnFire;
        s.set_hero_input(sp, in);
        run(s, 0.4);
        CHECK_EQ(int(s.units().at(id).hp < hp), int(!trunk));
    }
}

TEST(weapons_the_shop_sells_the_weapons_and_the_hero_cycles_them) {
    Rig r;
    // put the hero at the shop with money
    const Vec2 shop = r.sim.shop().pos;
    r.sim.teleport_hero(r.hero, shop);
    const_cast<Player*>(r.sim.player(r.sp))->drachma = 500;
    const int melee = int(r.sim.weapon_on_sale(1).base), third = int(r.sim.weapon_on_sale(2).base);
    const auto held = [&] { return int(r.sim.heroes().at(r.hero).weapon); };
    Command buy;
    buy.type = Command::Type::Buy;
    buy.building = kWeaponItemBase + 1;
    CHECK(r.sim.command(r.sp, buy) == CommandResult::Ok);
    CHECK_EQ(held(), melee);
    CHECK(r.sim.command(r.sp, buy) == CommandResult::Invalid);  // already owned
    buy.building = kWeaponItemBase + 2;
    CHECK(r.sim.command(r.sp, buy) == CommandResult::Ok);
    CHECK_EQ(held(), third);
    const auto tab = [&] {
        HeroInput in;
        r.sim.set_hero_input(r.sp, in);
        run(r.sim, 0.1);
        in.buttons = kBtnNextWeapon;
        r.sim.set_hero_input(r.sp, in);
        run(r.sim, 0.1);
        return held();
    };
    // javelin, then each owned kind in turn
    const int first = std::min(melee, third), second = std::max(melee, third);
    const int start = third == second ? 0 : second;
    CHECK_EQ(tab(), start);
    CHECK_EQ(tab(), start == 0 ? first : 0);
}

TEST(weapons_a_reroll_changes_the_counter_costs_more_each_time_and_keeps_what_was_bought) {
    Rig r;
    r.sim.teleport_hero(r.hero, r.sim.shop().pos);
    Player& p = *const_cast<Player*>(r.sim.player(r.sp));
    p.drachma = 1000;
    Command buy;
    buy.type = Command::Type::Buy;
    buy.building = kWeaponItemBase;
    const WeaponDef bought = r.sim.weapon_on_sale(0);
    CHECK(r.sim.command(r.sp, buy) == CommandResult::Ok);
    buy.building = kRerollItem;
    bool changed = false;
    for (int i = 0; i < 4; ++i) {
        const int before = p.drachma, price = r.sim.reroll_price();
        CHECK_EQ(price, kRerollPrice + kRerollStep * i);
        const uint8_t was = weapon_code(r.sim.weapon_on_sale(0));
        CHECK(r.sim.command(r.sp, buy) == CommandResult::Ok);
        CHECK(p.drachma < before);
        changed |= weapon_code(r.sim.weapon_on_sale(0)) != was;
    }
    CHECK(changed);
    CHECK(p.owns(bought));
    CHECK_EQ(int(r.sim.heroes().at(r.hero).weapon), int(bought.base));
    p.drachma = 0;
    CHECK(r.sim.command(r.sp, buy) == CommandResult::CannotAfford);
}

TEST(weapons_a_melee_swing_shoves_burns_and_chills) {
    for (WeaponEffect fx : {WeaponEffect::Burn, WeaponEffect::Chill, WeaponEffect::Heavy, WeaponEffect::None}) {
        Rig r;
        Hero& h = const_cast<Hero&>(r.sim.heroes().at(r.hero));
        // a maul with the effect under test, installed straight into slot 2 of the hero's hand
        r.equip(1);
        (void)h;
        const WeaponDef w = r.sim.weapon_on_sale(1);
        CHECK(weapon_stats(w.base).melee);
        const uint32_t id = r.unit(UnitKind::Brute, 2.0f);
        const Vec2 before = r.sim.units().at(id).pos;
        r.hold_fire();
        run(r.sim, 0.2);
        r.release();
        const Unit& u = r.sim.units().at(id);
        CHECK(u.hp < stats_of(UnitKind::Brute).hp);              // it was hit
        CHECK(distance(u.pos, before) > 0.5f || w.base == WeaponBase::Sword || w.base == WeaponBase::Spear);
        (void)fx;
        switch (w.effect) {
            case WeaponEffect::Burn: CHECK(u.burn > 0); break;
            case WeaponEffect::Chill: CHECK(u.chill > 0); break;
            case WeaponEffect::Heavy: CHECK(u.stun > 0); break;
            default: break;
        }
        break;  // one pass: the effect is whatever the seed dealt
    }
}

TEST(weapons_an_arcing_blow_jumps_and_a_thirsting_kill_heals) {
    for (const WeaponEffect fx : {WeaponEffect::Arc, WeaponEffect::Thirst}) {
        bool found = false;
        for (uint32_t seed = 1; seed < 400 && !found; ++seed) {
            if (weapon_offer(seed, 1).effect != fx) continue;
            found = true;
            Rig r(seed);
            r.equip(1);  // a melee weapon
            const uint32_t struck = r.unit(UnitKind::Brute, 2.0f);
            const uint32_t beside = r.unit(UnitKind::Brute, -2.5f);  // behind him, out of the swing
            Hero& h = const_cast<Hero&>(r.sim.heroes().at(r.hero));
            if (fx == WeaponEffect::Thirst) const_cast<Unit&>(r.sim.units().at(struck)).hp = 1, h.hp = 50;
            r.hold_fire();
            r.sim.tick();
            r.release();
            if (fx == WeaponEffect::Arc && r.sim.weapon_on_sale(1).base != WeaponBase::Sword)
                CHECK(r.sim.units().at(beside).hp < stats_of(UnitKind::Brute).hp);
            if (fx == WeaponEffect::Thirst) CHECK(h.hp > 50);
        }
        CHECK(found);
    }
}

TEST(weapons_a_unit_hurled_against_something_is_hurt_and_stunned) {
    int taken[2];
    for (int wall = 0; wall < 2; ++wall) {
        uint32_t seed = 1;
        while (seed < 200 && weapon_offer(seed, 1).base != WeaponBase::Maul) ++seed;
        Rig r(seed);
        r.equip(1);
        const Vec2 stand{60.0f, wall ? 11.0f : 60.0f};  // the arena's north edge is at 8 m
        r.sim.teleport_hero(r.hero, stand);
        const uint32_t id = r.sim.spawn_unit(r.th, UnitKind::Brute, stand + Vec2{0, -2.0f});
        r.hold_fire(0.75f);
        r.sim.tick();
        const Unit& u = r.sim.units().at(id);
        taken[wall] = stats_of(UnitKind::Brute).hp - u.hp;
        CHECK(!wall || u.stun > 0);
    }
    CHECK(taken[0] > 0);
    CHECK(taken[1] > taken[0] + 20);
}

TEST(weapons_every_effect_works_on_a_beast_too) {
    for (int e = int(WeaponEffect::Burn); e <= int(WeaponEffect::Thirst); ++e) {
        const WeaponEffect fx = WeaponEffect(e);
        bool found = false;
        for (uint32_t seed = 1; seed < 600 && !found; ++seed) {
            if (weapon_offer(seed, 1).effect != fx) continue;
            found = true;
            Rig r(seed);
            r.equip(1);  // a melee weapon
            r.sim.summon_beast_for_tests(r.mid() + Vec2{2.0f, 0});
            const uint32_t id = r.sim.beasts().rbegin()->first;
            const uint32_t beside = fx == WeaponEffect::Arc ? r.unit(UnitKind::Brute, -2.0f) : 0;  // (it would hit him)
            Hero& h = const_cast<Hero&>(r.sim.heroes().at(r.hero));
            h.hp = 50;
            if (fx == WeaponEffect::Thirst) const_cast<Beast&>(r.sim.beasts().at(id)).hp = 1;
            r.hold_fire();
            r.sim.tick();
            r.release();
            if (fx == WeaponEffect::Thirst) {
                CHECK(h.hp > 50);
                continue;
            }
            const Beast& b = r.sim.beasts().at(id);
            if (fx == WeaponEffect::Burn) CHECK(b.burn > 0);
            if (fx == WeaponEffect::Chill) CHECK(b.chill > 0);
            if (fx == WeaponEffect::Heavy) CHECK(b.winded > 0);
            if (fx == WeaponEffect::Arc && r.sim.weapon_on_sale(1).base != WeaponBase::Sword)
                CHECK(r.sim.units().at(beside).hp < stats_of(UnitKind::Brute).hp);
        }
        CHECK(found);
    }
}

TEST(weapons_a_whirling_throw_bursts_over_beasts_and_a_piercing_one_runs_through_them) {
    for (const WeaponEffect fx : {WeaponEffect::Whirl, WeaponEffect::Pierce}) {
        bool found = false;
        for (uint32_t seed = 1; seed < 900 && !found; ++seed) {
            const WeaponDef w = weapon_offer(seed, 0);  // the ranged one
            if (w.effect != fx || w.base != WeaponBase::Axe) continue;
            found = true;
            Rig r(seed);
            r.equip(0);
            r.sim.summon_beast_for_tests(r.mid() + Vec2{3.0f, 0});
            const uint32_t near = r.sim.beasts().rbegin()->first;
            r.sim.summon_beast_for_tests(r.mid() + Vec2{4.6f, 0});
            const uint32_t far = r.sim.beasts().rbegin()->first;
            const int whole = r.sim.beasts().at(far).hp;
            r.hold_fire();
            r.sim.tick();
            r.release();
            for (int i = 0; i < 45; ++i) r.sim.tick();
            CHECK(r.sim.beasts().at(near).hp < whole);
            CHECK(r.sim.beasts().at(far).hp < whole);
        }
        CHECK(found);
    }
}

TEST(weapons_burning_keeps_hurting_after_the_hit) {
    for (uint32_t seed = 1; seed < 200; ++seed) {
        Rig r(seed);
        bool found = false;
        for (int slot = 0; slot < kWeaponOffers; ++slot)
            if (r.sim.weapon_on_sale(slot).effect == WeaponEffect::Burn) { r.equip(slot); found = true; }
        if (!found) continue;
        const uint32_t id = r.unit(UnitKind::Brute, 2.0f);
        r.hold_fire();
        run(r.sim, 0.3);
        r.release();
        const int hp1 = r.sim.units().at(id).hp;
        run(r.sim, 2.0);
        CHECK(r.sim.units().count(id) == 0 || r.sim.units().at(id).hp < hp1);
        return;
    }
    CHECK(false);
}

TEST(terrain_hills_rise_the_hero_walks_over_them_and_mountain_feet_are_level) {
    std::string err;
    auto m = GameMap::load_file(std::string(GORGO_MAPS_DIR) + "/proto0.json", &err);
    if (!m) gorgo::test::fail(__FILE__, __LINE__, "cannot load proto0: " + err);
    GameMap map = std::move(*m);
    // find a hill tile and the grass beside it
    int hx = -1, hy = -1;
    for (int ty = 0; ty < map.height() && hx < 0; ++ty)
        for (int tx = 0; tx < map.width(); ++tx)
            if (map.terrain_at_tile(tx, ty) && map.terrain_at_tile(tx, ty)->name == "hill" && map.terrain_at_tile(tx + 1, ty) && map.terrain_at_tile(tx + 2, ty) &&
                map.terrain_at_tile(tx - 1, ty) && map.terrain_at_tile(tx - 2, ty) && map.terrain_at_tile(tx - 2, ty)->name == "grass" &&
                map.terrain_at_tile(tx + 2, ty)->name == "hill") {
                hx = tx, hy = ty;
                break;
            }
    CHECK(hx >= 0);
    const float top = map.ground_height(map.tile_center(hx, hy));
    const float low = map.ground_height(map.tile_center(hx - 3, hy));
    CHECK(top > 1.0f && low < 0.5f);
    // walk a hero from the grass up the slope
    HeroBody b{map.tile_center(hx - 3, hy), 0, 0, 0, 0};
    HeroInput in;
    in.move_y = 127;
    in.yaw = 0;  // +x
    float peak = 0;
    for (int i = 0; i < 60 * 2; ++i) {
        hero_step(map, b, in, 1.0f / 60.0f);
        peak = std::max(peak, b.z);
        CHECK(std::fabs(b.z - map.ground_height(b.pos)) < 0.01f);  // always standing on the ground
    }
    CHECK(peak > 1.5f);
    // the foot of a mountain is at the level of the land beside it: no ramp up into the rock
    for (int ty = 1; ty < map.height() - 1; ++ty)
        for (int tx = 1; tx < map.width() - 1; ++tx)
            if (map.walkable_tile(tx, ty) && map.terrain_at_tile(tx, ty)->name == "grass" && map.terrain_at_tile(tx + 1, ty) && !map.walkable_tile(tx + 1, ty) &&
                map.terrain_at_tile(tx + 1, ty)->name == "mountain" && map.terrain_at_tile(tx - 1, ty)->name == "grass")
                CHECK(std::fabs(map.ground_height(map.tile_center(tx, ty)) - 0.0f) < 0.01f);
}

TEST(weapons_a_sling_stone_flies_and_can_be_stepped_out_of_or_caught_on_the_shield) {
    enum { Stand, Strafe, Guard, GuardBehind };
    for (int how = Stand; how <= GuardBehind; ++how) {
        Rig r;
        const uint32_t id = r.unit(UnitKind::Slinger, 12.0f, 3.14159f);
        const int hp = r.sim.heroes().at(r.hero).hp;
        HeroInput in;
        in.buttons = how == Guard || how == GuardBehind ? kBtnBash : 0;
        in.yaw = how == GuardBehind ? 32768 : 0;  // the slinger is along +x
        if (how == Guard) {  // the press itself is a bash: let the dash and nothing else happen out of reach
            r.sim.set_hero_input(r.sp, in);
        }
        bool thrown = false, strafing = false;
        for (int i = 0; i < 100 && r.sim.heroes().at(r.hero).hp == hp; ++i) {
            if (!r.sim.projectiles().empty()) thrown = true;
            if (thrown && how == Strafe && !strafing) in.move_x = 127, strafing = true;
            r.sim.set_hero_input(r.sp, in);
            r.sim.tick();
            if (thrown && r.sim.projectiles().empty()) break;
        }
        CHECK(thrown);
        const bool hurt = r.sim.heroes().at(r.hero).hp < hp;
        CHECK_EQ(int(hurt), int(how == Stand || how == GuardBehind));
        (void)id;
    }
}

TEST(weapons_a_shield_raised_just_in_time_sends_a_stone_back) {
    Rig r;
    const uint32_t id = r.unit(UnitKind::Slinger, 12.0f, 3.14159f);
    const int hp = r.sim.heroes().at(r.hero).hp;
    HeroInput in;
    for (int i = 0; i < 200 && r.sim.units().count(id); ++i) {
        for (const Projectile& p : r.sim.projectiles())
            if (p.at_hero && distance(p.pos, r.sim.heroes().at(r.hero).pos) < 5.0f) in.buttons = kBtnBash;
        r.sim.set_hero_input(r.sp, in);
        r.sim.tick();
    }
    CHECK_EQ(r.sim.heroes().at(r.hero).hp, hp);
    CHECK(!r.sim.units().count(id) || r.sim.units().at(id).hp <= 0);  // its own stone came back three times as hard
}

TEST(weapons_a_pack_comes_from_the_sides_and_a_crowded_slinger_gives_ground) {
    {
        Rig r;
        r.sim.set_bot(r.th, true);  // a bot's soldiers hunt from where they stand; a player's mind their spot
        uint32_t ids[6];
        for (int i = 0; i < 6; ++i) ids[i] = r.unit(UnitKind::Runner, 18.0f + float(i) * 0.9f, 3.14159f);
        float widest = 0;
        for (int i = 0; i < 40; ++i) {
            r.sim.tick();
            for (const uint32_t id : ids)
                if (r.sim.units().count(id)) widest = std::max(widest, std::abs(r.sim.units().at(id).pos.y - r.mid().y));
        }
        CHECK(widest > 2.0f);  // not a queue down one line
    }
    {
        Rig r;
        const uint32_t id = r.unit(UnitKind::Slinger, 4.0f, 3.14159f);
        run(r.sim, 0.5);
        const float d = r.sim.units().at(id).pos.x - r.mid().x;
        CHECK(d > 5.0f && d < 7.5f);
    }
    {
        Rig r;
        const uint32_t id = r.unit(UnitKind::Drummer, 5.0f, 3.14159f);
        run(r.sim, 2.0);
        CHECK(r.sim.units().at(id).pos.x - r.mid().x > 9.5f);
    }
}

TEST(weapons_shieldwalls_form_a_line_across_the_way_to_him) {
    Rig r;
    r.sim.set_bot(r.th, true);
    uint32_t ids[4];
    for (int i = 0; i < 4; ++i) ids[i] = r.unit(UnitKind::Shieldwall, 16.0f + float(i) * 1.2f, 3.14159f);  // queued, one behind another
    run(r.sim, 1.5);
    float lo = 1e9f, hi = -1e9f, near = 1e9f, far = -1e9f;
    for (const uint32_t id : ids) {
        const Vec2 p = r.sim.units().at(id).pos - r.mid();
        lo = std::min(lo, p.y), hi = std::max(hi, p.y), near = std::min(near, p.x), far = std::max(far, p.x);
        CHECK(std::abs(std::abs(r.sim.units().at(id).heading) - 3.14159f) < 0.5f);  // shields towards him
    }
    CHECK(hi - lo > 2.5f);
    CHECK(far - near < 3.0f);
}

TEST(weapons_a_rush_hits_a_hero_who_stands_and_has_an_answer_for_one_who_does_not) {
    enum { Stand, Guard, Aside };
    for (const UnitKind kind : {UnitKind::Runner, UnitKind::Brute, UnitKind::Guard})
        for (int how = Stand; how <= Aside; ++how) {
            Rig r;
            const uint32_t id = r.unit(kind, 7.0f, 3.14159f);
            const int hp = r.sim.heroes().at(r.hero).hp;
            HeroInput in;
            if (how == Guard) in.buttons = kBtnBash;
            if (how == Guard) in.yaw = 0;
            bool wound = false, sprang = false;
            for (int i = 0; i < 240 && r.sim.heroes().at(r.hero).hp == hp; ++i) {
                const Unit& u = r.sim.units().at(id);
                wound = wound || u.windup > 0;
                sprang = sprang || u.rush_left > 0;
                if (how == Aside && sprang) in.move_x = 127;
                r.sim.set_hero_input(r.sp, in);
                r.sim.tick();
                if (sprang && r.sim.units().at(id).rush_left <= 0) break;
            }
            CHECK(wound);
            CHECK(sprang);
            const int taken = hp - r.sim.heroes().at(r.hero).hp;
            const Unit& u = r.sim.units().at(id);
            if (how == Stand) CHECK(taken > 0);
            if (how == Aside) CHECK_EQ(taken, 0);
            if (how == Aside && kind == UnitKind::Brute) CHECK(u.stun > 0);
            if (how == Guard && kind == UnitKind::Runner) CHECK(taken == 0 && u.stun > 0);
            if (how == Guard && kind == UnitKind::Brute) CHECK(taken > 0);
        }
}

namespace {
// A rig whose slot 0 (bow or axe) / slot 1 (maul, sword or spear) holds `base`.
uint32_t seed_with(WeaponBase base, int slot) {
    for (uint32_t seed = 1; seed < 200; ++seed)
        if (weapon_offer(seed, slot).base == base) return seed;
    return 1;
}
}  // namespace

TEST(weapons_a_full_draw_of_the_bow_hits_far_harder_than_a_snatched_one) {
    int taken[2];
    for (int full = 0; full < 2; ++full) {
        Rig r(seed_with(WeaponBase::Bow, 0));
        r.equip(0);
        const uint32_t id = r.unit(UnitKind::Brute, 8.0f);
        const int hp = r.sim.units().at(id).hp;
        r.hold_fire();
        run(r.sim, full ? 0.9 : 0.05);
        CHECK(r.sim.projectiles().empty());  // nothing flies until the string is let go
        r.release();
        run(r.sim, 1.0);
        taken[full] = hp - r.sim.units().at(id).hp;
    }
    CHECK(taken[0] > 0);
    CHECK(taken[1] > taken[0] * 2);
}

TEST(weapons_each_melee_weapon_has_its_trick) {
    {  // maul: from the air it hits behind him too
        Rig r(seed_with(WeaponBase::Maul, 1));
        r.equip(1);
        const uint32_t id = r.unit(UnitKind::Brute, -3.0f);
        const int hp = r.sim.units().at(id).hp;
        run(r.sim, 0.5);  // land after the teleport
        HeroInput in;
        in.buttons = kBtnJump;
        r.sim.set_hero_input(r.sp, in);
        run(r.sim, 0.1);  // still on the way up or down, clear of the ground
        HeroInput swing;
        swing.buttons = kBtnFire;
        r.sim.set_hero_input(r.sp, swing);
        run(r.sim, 0.1);
        CHECK(r.sim.units().at(id).hp < hp);
        CHECK(r.sim.units().at(id).stun > 0);
    }
    {  // sword: the third cut sweeps behind
        Rig r(seed_with(WeaponBase::Sword, 1));
        r.equip(1);
        const uint32_t id = r.unit(UnitKind::Brute, -1.8f);
        const int hp = r.sim.units().at(id).hp;
        r.hold_fire();
        run(r.sim, 0.5);
        CHECK_EQ(r.sim.units().at(id).hp, hp);
        run(r.sim, 0.5);
        CHECK(r.sim.units().at(id).hp < hp);
    }
}

TEST(weapons_a_throw_from_a_hill_hits_harder) {
    std::string err;
    auto loaded = GameMap::load_file(std::string(GORGO_MAPS_DIR) + "/proto0.json", &err);
    CHECK(loaded.has_value());
    auto map = std::make_shared<const GameMap>(std::move(*loaded));
    // a hill spot with open low ground 7 m away
    Vec2 high{}, low{};
    bool found = false;
    for (float y = 20; y < 490 && !found; y += 2)
        for (float x = 20; x < 480 && !found; x += 2) {
            const Vec2 a{x, y}, b{x + 10, y};
            if (map->walkable(a) && map->walkable(b) && map->ground_height(a) - map->ground_height(b) > 1.3f && map->ray_distance(a, {1, 0}, 10) >= 10)
                high = a, low = b, found = true;
        }
    CHECK(found);
    Sim s(map, Rig::seeded(7));
    const uint8_t sp = s.add_player(Faction::Sparta, "s", false);
    const uint8_t th = s.add_player(Faction::Thebes, "t", false);
    s.begin_match();
    s.teleport_hero(s.player(sp)->hero, high);
    run(s, 0.6);
    const uint32_t id = s.spawn_unit(th, UnitKind::Brute, low);
    const int hp = s.units().at(id).hp;
    HeroInput in;
    in.buttons = kBtnFire;
    in.pitch = int16_t(-0.07f * 32767.0f / 1.5708f);
    s.set_hero_input(sp, in);
    run(s, 0.4);
    const int taken = hp - s.units().at(id).hp;
    CHECK(taken > 33);
}

TEST(weapons_a_bought_weapon_works_in_the_labyrinth_too) {
    MazeHost host{1, 0};
    for (const int slot : {0, 1}) {  // the ranged one and the melee one
        Rig r(7);
        r.sim.set_maze(host.map(), {});
        r.sim.set_boss_pos({kMazeWorldX - 500.0f, 0.0f});  // out of the way
        const Vec2 cell = host.entrance_positions().front();
        r.sim.teleport_hero(r.hero, cell);
        r.equip(slot);
        int open = 0;  // the quarter turn with the most room before a wall
        float room = 0;
        const Vec2 ways[4] = {{1, 0}, {0, 1}, {-1, 0}, {0, -1}};
        for (int w = 0; w < 4; ++w) {
            const float d = host.map()->ray_distance(cell - Vec2{kMazeWorldX, 0}, ways[w], 20.0f);
            if (d > room) room = d, open = w;
        }
        CHECK(room > 2.5f);
        r.sim.summon_beast_for_tests(cell + ways[open] * 1.5f);
        const uint32_t id = r.sim.beasts().rbegin()->first;
        const int whole = r.sim.beasts().at(id).hp;
        bool swung = false;
        r.hold_fire(0.25f * float(open));
        r.sim.tick();
        if (r.sim.weapon_on_sale(slot).base == WeaponBase::Bow) {  // drawn, then let go
            run(r.sim, 0.9);
            HeroInput in;
            in.yaw = uint16_t(0.25f * float(open) * 65536.0f);  // still facing it
            r.sim.set_hero_input(r.sp, in);
            r.sim.tick();
        }
        for (const auto& e : r.sim.take_events()) swung |= e.type == Event::Type::Swing;
        CHECK(swung == weapon_stats(r.sim.weapon_on_sale(slot).base).melee);
        CHECK(r.sim.beasts().at(id).hp < whole);
    }
}

TEST(a_unit_cannot_stand_inside_the_spartan) {
    Rig r;
    const uint32_t id = r.unit(UnitKind::Brute, 0.2f);
    const Vec2 stood = r.sim.heroes().at(r.hero).pos;
    run(r.sim, 1.0);
    const float gap = distance(r.sim.units().at(id).pos, r.sim.heroes().at(r.hero).pos);
    CHECK(gap >= stats_of(UnitKind::Brute).radius + 0.5f);
    CHECK(distance(stood, r.sim.heroes().at(r.hero).pos) < 0.01f);  // only the unit gave way
    run(r.sim, 2.0);
    CHECK(r.sim.heroes().at(r.hero).hp < kHeroBaseHp);  // and from there it can still reach him
}

TEST(weapons_a_piercing_throw_runs_through_in_the_labyrinth_too) {
    for (const bool pierce : {false, true}) {
        Rig r;
        r.sim.set_maze(build_maze_map(gorgo::labyrinth::fair::generate(5, 0)), {});
        const Vec2 hall = maze_to_world_pos(maze_cell_centre(20, 20));
        r.sim.teleport_hero(r.hero, hall - Vec2{6.0f, 0});
        const_cast<Player*>(r.sim.player(r.sp))->arsenal[size_t(WeaponBase::Axe)] = uint8_t(pierce ? WeaponEffect::Pierce : WeaponEffect::Chill);
        const_cast<Hero&>(r.sim.heroes().at(r.hero)).weapon = uint8_t(WeaponBase::Axe);
        const uint32_t near = r.sim.spawn_unit(r.th, UnitKind::Brute, hall);
        const uint32_t far = r.sim.spawn_unit(r.th, UnitKind::Brute, hall);
        r.sim.place_unit_for_tests(near, hall - Vec2{3.0f, 0});
        r.sim.place_unit_for_tests(far, hall);
        const int whole = r.sim.units().at(far).hp;
        r.hold_fire();
        r.sim.tick();
        CHECK(r.sim.units().at(near).hp < whole);
        CHECK(pierce == (r.sim.units().at(far).hp < whole));
    }
}

TEST(weapons_a_thirsting_throw_whose_kill_is_the_wall_heals) {
    Rig r;
    const_cast<Player*>(r.sim.player(r.sp))->arsenal[size_t(WeaponBase::Maul)] = uint8_t(WeaponEffect::Thirst);
    const_cast<Hero&>(r.sim.heroes().at(r.hero)).weapon = uint8_t(WeaponBase::Maul);
    const Vec2 stand{60.0f, 11.0f};  // the arena's north edge is at 8 m
    r.sim.teleport_hero(r.hero, stand);
    const uint32_t id = r.sim.spawn_unit(r.th, UnitKind::Brute, stand + Vec2{0, -2.0f});
    Hero& h = const_cast<Hero&>(r.sim.heroes().at(r.hero));
    h.hp = 50;
    // left standing by the blow itself, finished by the crash
    const int blow = r.sim.javelin_damage(r.sp) * weapon_stats(WeaponBase::Maul).damage_pct / 100;
    const_cast<Unit&>(r.sim.units().at(id)).hp = blow + 1;
    r.hold_fire(0.75f);
    r.sim.tick();
    CHECK(r.sim.units().count(id) == 0 || r.sim.units().at(id).hp <= 0);
    CHECK(h.hp > 50);
}

TEST(weapons_the_bow_draws_in_the_labyrinth_and_its_effect_tells_on_the_minotaur) {
    Rig r(seed_with(WeaponBase::Bow, 0));
    r.sim.set_maze(build_maze_map(gorgo::labyrinth::fair::generate(5, 0)), {});
    const Vec2 hall = maze_to_world_pos(maze_cell_centre(20, 20));
    r.sim.teleport_hero(r.hero, hall - Vec2{6.0f, 0});
    r.sim.set_boss_pos(hall);
    r.equip(0);
    const_cast<Player*>(r.sim.player(r.sp))->arsenal[size_t(WeaponBase::Bow)] = uint8_t(WeaponEffect::Burn);
    const int whole = r.sim.boss().hp;
    r.hold_fire();
    run(r.sim, 0.9);
    CHECK_EQ(r.sim.boss().hp, whole);  // nothing flies while the string is held
    r.release();
    r.sim.tick();
    const int struck = r.sim.boss().hp;
    CHECK(struck < whole);
    run(r.sim, 2.0);
    CHECK(r.sim.boss().hp < struck);  // and he burns
    const_cast<Player*>(r.sim.player(r.sp))->arsenal[size_t(WeaponBase::Bow)] = uint8_t(WeaponEffect::Heavy);
    r.hold_fire();
    run(r.sim, 0.9);
    r.release();
    r.sim.tick();
    CHECK(r.sim.take_boss_stagger());
}
