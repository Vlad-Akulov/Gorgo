// Typhon, the Gods' Giant (docs/features/typhon.md). gods.cpp walks him; here are his attacks, each gathered in plain
// sight before it lands: he stamps, throws a brood of runners, or tears up a mountain that stays where it falls.
#include <algorithm>

#include "gorgo/game/sim.h"
#include "gorgo/game/schema.h"

namespace gorgo::game {

namespace {
constexpr float kBroodAir = 0.7f;   // a thrown runner's fall
constexpr float kBroodThrow = 9.0f;  // metres ahead of him that they come down
constexpr float kBiteM = 1.6f;
constexpr float kBehind = 14.0f;    // a mountain comes down this far past the quarry, across the way out
}  // namespace

bool Sim::typhon_acts(Giant& gt, Vec2 quarry, bool have, float dt) {
    const GodConfig& g = config_.gods;
    if (gt.rock_left > 0 && (gt.rock_left -= dt) <= 0) {  // the mountain lands
        std::vector<Vec2> walking;
        for (const auto& [id, h] : heroes_)
            if (h.alive && !in_maze(h.pos)) walking.push_back(h.pos);
        for (const auto& [id, u] : units_)
            if (u.hp > 0 && !in_maze(u.pos)) walking.push_back(u.pos);
        terraform(Power::RaiseCrag, gt.aim, walking);
    }
    gt.brood_in -= dt;
    gt.rock_in -= dt;
    if (gt.act == 0) {
        const float d = have ? distance(gt.pos, quarry) : 1e30f;
        if (d > g.typhon_reach) return false;
        if (gt.rock_in <= 0 && gt.rock_left <= 0) {
            const Vec2 away = d > 0.1f ? normalized(quarry - gt.pos) : Vec2{1, 0};
            const Vec2 across{-away.y, away.x};
            for (const Vec2 at : {quarry + away * kBehind, quarry + across * kBehind, quarry - across * kBehind}) {
                if (plan_terraform(Power::RaiseCrag, at).empty()) continue;
                gt.act = kTyphonRock, gt.act_left = g.typhon_rock_wind, gt.aim = at, gt.rock_row = new_id();
                break;
            }
            gt.rock_in = gt.act ? g.typhon_rock_every : 1.0f;
        }
        if (gt.act == 0 && gt.brood_in <= 0) gt.act = kTyphonBrood, gt.act_left = g.typhon_brood_wind, gt.brood_in = g.typhon_brood_every;
        return gt.act != 0;
    }
    gt.act_left -= dt;
    if (gt.act_left > 0) return true;
    if (gt.act == kTyphonStomp) {
        god_blow(gt.pos, g.giant_radius, g.giant_unit_damage, g.giant_hero_damage, g.giant_unit_damage, g.giant_building_damage, 0);
        emit({Event::Type::GodPower, uint32_t(gt.hunt ? Power::GiantHunt : Power::GiantCrush), 0, gt.pos, {}, 2});  // 2 = a stomp
        gt.stomp = std::max(0.0f, g.giant_stomp_s - g.typhon_stomp_wind);  // as often as the Giant trod
    } else if (gt.act == kTyphonRock) {
        gt.rock_left = g.typhon_rock_flight;
    } else if (have) {
        int alive = 0;
        for (const auto& [id, b] : beasts_) alive += b.brood && b.hp > 0;
        const Vec2 ahead = distance(gt.pos, quarry) > 0.1f ? normalized(quarry - gt.pos) : Vec2{1, 0};
        for (int i = 0; i < g.brood_count && alive < g.brood_max; ++i, ++alive) {
            Beast b;
            b.id = new_id();
            const float side = (float(i) - float(g.brood_count - 1) * 0.5f) * 2.5f;
            b.pos = b.home = map_->nearest_walkable(gt.pos + ahead * kBroodThrow + Vec2{-ahead.y, ahead.x} * side);
            b.kind = kBrood;
            b.hp = std::max(1, beast_max_hp(kBrood));
            b.summoned = b.brood = b.chasing = true;
            b.air = kBroodAir, b.life = g.brood_life_s;
            b.prey = gt.hunt ? gt.prey : 0;
            beasts_[b.id] = b;
        }
    }
    gt.act = 0;
    return true;
}

void Sim::tick_brood(float dt) {
    const GodConfig& g = config_.gods;
    for (auto& [id, b] : beasts_) {
        if (!b.brood || b.hp <= 0) continue;
        if (b.air > 0) {
            b.air -= dt;
            continue;
        }
        if ((b.life -= dt) <= 0) {
            b.hp = 0;
            continue;
        }
        Vec2 to;
        bool have = false;
        if (const auto h = heroes_.find(b.prey); h != heroes_.end() && h->second.alive && !in_maze(h->second.pos)) to = h->second.pos, have = true;
        else if (const auto u = units_.find(b.prey); u != units_.end() && u->second.hp > 0) to = u->second.pos, have = true;
        if (!have) {
            Faction whose = Faction::None;
            have = find_prey(b.pos, nullptr, b.prey, whose, to);
        }
        if (!have) continue;
        const float d = distance(b.pos, to);
        if (d > kBiteM) {
            b.pos = slide(b.pos, normalized(to - b.pos) * std::min(d, g.brood_speed * dt), 0.4f);
            continue;
        }
        // One bite, and it is spent.
        if (const auto h = heroes_.find(b.prey); h != heroes_.end()) damage_hero(h->second, g.brood_hero_damage, 100, true, 255);
        else if (const auto u = units_.find(b.prey); u != units_.end()) damage_unit(u->second, g.brood_unit_damage, 255);
        else continue;  // (a beast: they only crowd it)
        b.hp = 0;
    }
}

}  // namespace gorgo::game
