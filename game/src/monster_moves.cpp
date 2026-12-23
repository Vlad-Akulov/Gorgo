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

bool in_cone(Vec2 from, Vec2 aim, Vec2 p, const Move& m) {
    const float d = distance(from, p);
    if (d > m.reach) return false;
    if (d < 1.0f) return true;
    const Vec2 to = (p - from) * (1.0f / d);
    return to.x * aim.x + to.y * aim.y >= std::cos(m.half_angle);
}
}  // namespace

bool Sim::tick_monster_move(Beast& b, const Hero* prey, const Unit* meat, float dt) {
    const Move& m = b.kind == kChimera ? kFire : kSting;
    b.rush_cd = std::max(0.0f, b.rush_cd - dt);
    if (b.windup > 0) {
        b.windup -= dt;
        if (b.windup > 0) return true;
        b.windup = 0;
        b.rush_cd = m.cooldown;
        b.bite_cd = config_.objectives.beast_bite_period;  // the client sees it strike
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

}  // namespace gorgo::game
