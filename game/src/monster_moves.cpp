// What the monsters do that a plain beast does not (objectives.h). Each gathers itself where it stands, with its aim
// fixed from that moment, so a Spartan who steps aside is not there when it comes.
#include <algorithm>
#include <cmath>

#include "gorgo/game/sim.h"

namespace gorgo::game {

namespace {
struct Move {
    float reach, half_angle, windup, cooldown;
    int damage;
};
constexpr Move kFire{8.0f, 0.52f, 0.8f, 6.0f, 22};   // the chimera: a wide tongue of flame
constexpr Move kSting{6.5f, 0.26f, 0.45f, 3.5f, 20};  // the manticore: a narrow, quick lash, overhead
constexpr Move kThrow{17.0f, 0.0f, 1.0f, 5.0f, 24};    // the cyclops: a long heave, then a boulder along the ground
constexpr float kRockSpeed = 14.0f, kRockRoll = 1.3f, kRockRadius = 1.1f;  // (the client draws it by the same numbers)

struct Swoop {
    float near, far, windup, time, speed, cooldown, recover;
    int damage;
};
constexpr Swoop kSnatch{2.0f, 10.0f, 0.4f, 0.6f, 18.0f, 3.0f, 0.8f, 10};   // the harpy: often, and light
constexpr Swoop kStoop{3.0f, 13.0f, 0.75f, 0.8f, 17.0f, 5.5f, 1.5f, 28};   // the griffin: seldom, and heavy

bool in_cone(Vec2 from, Vec2 aim, Vec2 p, const Move& m) {
    const float d = distance(from, p);
    if (d > m.reach) return false;
    if (d < 1.0f) return true;
    const Vec2 to = (p - from) * (1.0f / d);
    return to.x * aim.x + to.y * aim.y >= std::cos(m.half_angle);
}
}  // namespace

bool Sim::tick_monster_move(Beast& b, const Hero* prey, const Unit* meat, float dt) {
    const Move& m = b.kind == kChimera ? kFire : b.kind == kCyclops ? kThrow : kSting;
    if (b.rock_left > 0) roll_rock(b, dt);
    b.rush_cd = std::max(0.0f, b.rush_cd - dt);
    if (b.windup > 0) {
        b.windup -= dt;
        if (b.windup > 0) return true;
        b.windup = 0;
        b.rush_cd = m.cooldown;
        b.bite_cd = config_.objectives.beast_bite_period;  // the client sees it strike
        if (b.kind == kCyclops) {
            b.rock = b.pos + b.rush_dir * beast_kind(b.kind).body, b.rock_left = kRockRoll, b.rock_hit = 0;
            return true;
        }
        for (auto& [id, h] : heroes_) {
            if (!h.alive || h.shield > 0 || in_maze(h.pos) != in_maze(b.pos) || !in_cone(b.pos, b.rush_dir, h.pos, m)) continue;
            if (h.z - map_->ground_height(h.pos) > 1.4f) continue;  // jumped over it
            hurt_hero(id, shield_faces(h, b.rush_dir) ? m.damage / 4 : m.damage, 0);  // bronze takes most of it
        }
        for (auto& [id, u] : units_)
            if (u.hp > 0 && in_maze(u.pos) == in_maze(b.pos) && in_cone(b.pos, b.rush_dir, u.pos, m)) bite_unit(b, u, m.damage);
        return true;
    }
    if (b.rush_cd > 0 || (!prey && !meat)) return false;
    const Vec2 at = prey ? prey->pos : meat->pos;
    const float d = distance(b.pos, at);
    if (d > m.reach - 0.5f || d < 0.1f) return false;
    const Vec2 dir = (at - b.pos) * (1.0f / d);
    if (map_->ray_distance(b.pos, dir, d) < d - 0.1f) return false;
    b.rush_dir = dir;
    b.windup = m.windup;
    return true;
}

void Sim::roll_rock(Beast& b, float dt) {
    b.rock_left -= dt;
    const Vec2 from = b.rock, to = from + b.rush_dir * (kRockSpeed * dt);
    if (!in_maze(from) && !map_->walkable(to)) {  // it shatters on a crag or runs into the water
        b.rock_left = 0;
        return;
    }
    b.rock = to;
    for (auto& [id, h] : heroes_) {
        const uint8_t bit = uint8_t(1u << (h.owner & 7));
        if (!h.alive || h.shield > 0 || (b.rock_hit & bit) || in_maze(h.pos) != in_maze(from) || distance(h.pos, to) > kRockRadius) continue;
        if (h.z - map_->ground_height(h.pos) > 1.2f) continue;  // jumped over it
        b.rock_hit |= bit;
        hurt_hero(id, shield_faces(h, b.rush_dir) ? kThrow.damage / 4 : kThrow.damage, 0);
    }
    for (auto& [id, u] : units_) {
        if (u.hp <= 0 || distance(u.pos, to) > kRockRadius) continue;
        bite_unit(b, u, kThrow.damage);
        b.rock_left = 0;  // the first body in the way stops it
        break;
    }
}

bool Sim::tick_flier(Beast& b, const Hero* prey, const Unit* meat, float dt) {
    const Swoop& s = b.kind == kHarpy ? kSnatch : kStoop;
    b.rush_cd = std::max(0.0f, b.rush_cd - dt);
    if (b.low_left > 0) {  // down where a blade can reach it
        b.low_left -= dt;
        b.alt = 1;
        return true;
    }
    if (b.windup > 0) {
        b.alt = 3;
        b.windup -= dt;
        if (b.windup > 0) return true;
        b.windup = 0;
        b.rush_cd = s.cooldown;
        b.rush_left = s.time;
        b.bite_cd = config_.objectives.beast_bite_period;
        return true;
    }
    if (b.rush_left > 0) {
        b.rush_left -= dt;
        b.alt = 1;
        const Vec2 from = b.pos;
        b.pos = map_->move_and_slide(b.pos, b.rush_dir * (s.speed * god_pace(255) * (b.chill > 0 ? 0.5f : 1.0f) * dt), 0.6f);
        for (auto& [id, h] : heroes_) {
            if (!h.alive || h.shield > 0 || in_maze(h.pos) != in_maze(b.pos) || distance(h.pos, b.pos) > 1.5f) continue;
            hurt_hero(id, shield_faces(h, b.rush_dir) ? s.damage / 4 : s.damage, 0);
            b.rush_left = 0;
        }
        for (auto& [id, u] : units_) {
            if (b.rush_left <= 0 || u.hp <= 0 || distance(u.pos, b.pos) > 1.5f) continue;
            bite_unit(b, u, s.damage);
            b.rush_left = 0;
        }
        if (distance(from, b.pos) < 0.01f) b.rush_left = 0;
        if (b.rush_left <= 0) b.rush_left = 0, b.low_left = s.recover;
        return true;
    }
    b.alt = 3;
    if (b.rush_cd > 0 || (!prey && !meat)) return false;
    const Vec2 at = prey ? prey->pos : meat->pos;
    const float d = distance(b.pos, at);
    if (d > s.far || d < s.near) return false;
    b.rush_dir = (at - b.pos) * (1.0f / d);
    if (map_->ray_distance(b.pos, b.rush_dir, d) < d - 0.1f) return false;
    b.windup = s.windup;
    return true;
}

}  // namespace gorgo::game
