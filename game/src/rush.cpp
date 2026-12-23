// The rushes: what a Runner and a Brute do to close on the Spartan, and how each is answered (docs/features/rushes.md).
#include <algorithm>
#include <cmath>

#include "gorgo/game/sim.h"

namespace gorgo::game {

namespace {
struct Rush {
    float near, far;   // starts when the hero is this far off (metres)
    float windup, speed, time, cooldown;
    int damage;
};
constexpr Rush kLeap{3.5f, 8.0f, 0.4f, 19.0f, 0.45f, 4.0f, 16};
constexpr Rush kCharge{5.0f, 16.0f, 0.8f, 15.0f, 1.2f, 7.0f, 45};
constexpr float kParried = 1.5f;   // a leap caught on the shield leaves the Runner sprawled this long
constexpr float kOverrun = 2.0f;   // a charge that finds nothing leaves the Brute winded, its soft back to him
const Rush* rush_of(UnitKind k) { return k == UnitKind::Runner ? &kLeap : (k == UnitKind::Brute ? &kCharge : nullptr); }
}  // namespace

void Sim::maybe_rush(Unit& u, const Hero& h) {
    const Rush* r = rush_of(u.kind);
    if (!r || u.rush_cd > 0 || !h.alive || in_maze(h.pos)) return;
    const float d = distance(u.pos, h.pos);
    if (d < r->near || d > r->far) return;
    const Vec2 dir = (h.pos - u.pos) * (1.0f / d);
    if (map_->ray_distance(u.pos, dir, d) < d - 0.1f) return;  // nothing to run into on the way
    u.windup = r->windup;
    u.heading = std::atan2(dir.y, dir.x);
    u.path.clear();
}

bool Sim::tick_rush(Unit& u, float dt) {
    const Rush* r = rush_of(u.kind);
    if (!r) return false;
    if (u.windup > 0) {
        u.windup -= dt;
        if (u.windup > 0) return true;
        // it goes for where he stands now; from here on it cannot turn
        u.windup = 0;
        u.rush_cd = r->cooldown;
        u.rush_left = r->time;
        u.rush_dir = {std::cos(u.heading), std::sin(u.heading)};
        for (const auto& [id, h] : heroes_)
            if (h.alive && distance(h.pos, u.pos) < r->far + 2.0f && distance(h.pos, u.pos) > 0.1f) {
                u.rush_dir = normalized(h.pos - u.pos);
                u.heading = std::atan2(u.rush_dir.y, u.rush_dir.x);
                break;
            }
        return true;
    }
    if (u.rush_left <= 0) return false;
    u.rush_left -= dt;
    const float step = r->speed * (u.chill > 0 ? 0.5f : 1.0f) * dt;
    const Vec2 from = u.pos;
    u.pos = map_->move_and_slide(u.pos, u.rush_dir * step, stats_of(u.kind).radius);
    u.moving = true;
    for (auto& [id, h] : heroes_) {
        if (!h.alive || spares(u.owner, h) || distance(h.pos, u.pos) > stats_of(u.kind).radius + 0.8f) continue;
        if (h.z - map_->ground_height(h.pos) > 1.4f) continue;  // jumped clean over it
        u.rush_left = 0;
        if (shield_faces(h, u.rush_dir)) {
            if (u.kind == UnitKind::Runner) u.stun = kParried;
            else damage_hero(h, r->damage / 2);  // no shield stops a Brute
        } else {
            damage_hero(h, r->damage);
        }
        return true;
    }
    const bool stopped = distance(from, u.pos) < step * 0.4f;
    if (stopped) u.rush_left = 0;
    if (u.rush_left <= 0 && u.kind == UnitKind::Brute) u.stun = kOverrun;
    return true;
}

}  // namespace gorgo::game
