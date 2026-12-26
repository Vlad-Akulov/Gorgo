// The rushes: what Runners, Brutes and hired Guards do to close on the Spartan, and how each is answered (docs/features/rushes.md).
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
constexpr Rush kRush{4.0f, 10.0f, 0.55f, 17.0f, 0.55f, 5.0f, 40};    // a Guard's blade: longer and harder
constexpr float kParried = 1.5f;   // a leap caught on the shield leaves the Runner sprawled this long
constexpr float kTurned = 1.0f;    // and a blade leaves a Guard open this long
constexpr float kOverrun = 2.0f;   // a charge that finds nothing leaves the Brute winded, its soft back to him
constexpr Rush kBoar{5.0f, 14.0f, 0.7f, 14.0f, 1.1f, 6.0f, 22};
constexpr Rush kPounce{3.0f, 9.0f, 0.45f, 18.0f, 0.5f, 4.5f, 26};
constexpr Rush kDart{3.5f, 8.0f, 0.55f, 15.0f, 0.55f, 2.6f, 8};  // the wolf: at the Spartan's back, nip, and round again
constexpr Rush kSpring{3.0f, 9.0f, 0.4f, 17.0f, 0.55f, 4.0f, 18};
const Rush& beast_rush(uint8_t kind) {
    constexpr const Rush* all[4] = {&kBoar, &kDart, &kPounce, &kSpring};
    return *all[kind & 3];
}
constexpr float kBoarWinded = 2.0f, kLionWinded = 1.5f, kWolfWinded = 1.2f;
constexpr float kWolfPatience = 4.5f;  // watched this long, it comes anyway
const Rush* rush_of(UnitKind k) {
    switch (k) {
        case UnitKind::Runner: return &kLeap;
        case UnitKind::Brute: return &kCharge;
        case UnitKind::Guard: return &kRush;
        case UnitKind::Cutthroat: return &kLeap;
        default: return nullptr;
    }
}
}  // namespace

void Sim::maybe_rush(Unit& u, const Hero& h) {
    const Rush* r = rush_of(u.kind);
    if (!r || u.rush_cd > 0 || !h.alive || in_maze(h.pos)) return;
    const float d = distance(u.pos, h.pos);
    if (d < r->near || d > r->far) return;
    const Vec2 dir = (h.pos - u.pos) * (1.0f / d);
    if (sight(u.pos, dir, d) < d - 0.1f) return;  // nothing to run into on the way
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
    const float step = r->speed * chill_pace(u.chill) * field_pace(u.pos, u.owner) * dt;
    const Vec2 from = u.pos;
    u.pos = slide(u.pos, u.rush_dir * step, stats_of(u.kind).radius);
    u.moving = true;
    for (auto& [id, h] : heroes_) {
        if (!h.alive || !hostile(u.owner, h.owner) || distance(h.pos, u.pos) > stats_of(u.kind).radius + 0.8f) continue;
        if (h.z - map_->ground_height(h.pos) > 1.4f) continue;  // jumped clean over it
        u.rush_left = 0;
        if (shield_faces(h, u.rush_dir)) {
            if (u.kind == UnitKind::Brute) damage_hero(h, r->damage / 2, 100, true, u.owner);  // no shield stops a Brute
            else u.stun = u.kind == UnitKind::Runner ? kParried : kTurned;
        } else {
            damage_hero(h, r->damage, 100, true, u.owner);
        }
        return true;
    }
    const bool stopped = distance(from, u.pos) < step * 0.4f;
    if (stopped) u.rush_left = 0;
    if (u.rush_left <= 0 && u.kind == UnitKind::Brute) u.stun = kOverrun;
    return true;
}

bool Sim::tick_beast_rush(Beast& b, const Hero* prey, float dt) {
    const Rush& r = beast_rush(b.kind);
    b.rush_cd = std::max(0.0f, b.rush_cd - dt);
    b.dodge_cd = std::max(0.0f, b.dodge_cd - dt);
    if (b.kind == 3 && b.dodge_cd <= kDodgeEvery - kRollTime) b.alt = 0;  // back on its feet
    if (b.winded > 0) {
        b.winded -= dt;
        return true;
    }
    if (b.windup > 0) {
        b.windup -= dt;
        if (b.windup > 0) return true;
        b.windup = 0;
        if (!prey) return false;
        b.rush_cd = r.cooldown;
        b.rush_left = r.time;
        const float d = distance(prey->pos, b.pos);
        b.rush_dir = d > 0.1f ? (prey->pos - b.pos) * (1.0f / d) : Vec2{1, 0};
        return true;
    }
    if (b.rush_left > 0) {
        b.rush_left -= dt;
        const float step = r.speed * god_pace(255) * chill_pace(b.chill) * field_pace(b.pos, 255) * dt;
        const Vec2 from = b.pos;
        b.pos = map_->move_and_slide(b.pos, b.rush_dir * step, kBeastGirth);
        for (auto& [id, h] : heroes_) {
            if (!h.alive || h.shield > 0 || !beast_arrives(b.pos, b.rush_dir, h.pos, b.kind, 1.4f)) continue;
            if (h.z - map_->ground_height(h.pos) > 1.4f) continue;
            b.rush_left = 0;
            b.bite_cd = config_.objectives.beast_bite_period;
            if (shield_faces(h, b.rush_dir)) {
                if (b.kind == 2) b.winded = kLionWinded;  // the lion lands on bronze and reels
                if (b.kind == 1) b.winded = kWolfWinded;  // and so does a wolf met face to face
                if (b.kind == 0) hurt_hero(id, r.damage / 2, 0);  // no shield stops a boar
            } else {
                hurt_hero(id, r.damage, 0);
            }
            return true;
        }
        if (distance(from, b.pos) < step * 0.4f) b.rush_left = 0;
        if (b.rush_left <= 0 && b.kind == 0) b.winded = kBoarWinded;
        return true;
    }
    if (!prey || b.rush_cd > 0) return false;
    const float d = distance(b.pos, prey->pos);
    if (d < r.near || d > r.far) return false;
    if (map_->ray_distance(b.pos, (prey->pos - b.pos) * (1.0f / d), d) < d - 0.1f) return false;
    if (b.kind == 1) {  // the wolf wants his back: while he watches it, it only circles
        const Vec2 look{std::cos(prey->yaw), std::sin(prey->yaw)}, to = (b.pos - prey->pos) * (1.0f / d);
        if (look.x * to.x + look.y * to.y > -0.25f && (b.stare += dt) < kWolfPatience) return false;
        b.stare = 0;
    }
    b.windup = r.windup;
    return true;
}

bool Sim::beast_dodges(Beast& b, const Projectile& p) {
    // the werewolf sees a throw from afar coming; up close, or while it is busy springing, it cannot get clear
    if (b.kind != 3 || b.dodge_cd > 0 || b.windup > 0 || b.rush_left > 0 || b.winded > 0 || p.age < 0.14f || in_maze(b.pos)) return false;
    const Vec2 along = normalized(p.vel);
    Vec2 side{-along.y, along.x};
    const Vec2 off = b.pos - p.pos;
    if (off.x * side.x + off.y * side.y < 0) side = side * -1.0f;
    const Vec2 to = map_->move_and_slide(b.pos, side * 2.6f, kBeastGirth);
    if (distance(b.pos, to) < 1.5f) return false;  // nowhere to go: it stays where it is and takes the hit
    b.pos = b.seen = to;
    b.dodge_cd = kDodgeEvery;
    b.alt = 1;  // rolling: the views tumble it (janky_roll.gd)
    return true;
}

}  // namespace gorgo::game
