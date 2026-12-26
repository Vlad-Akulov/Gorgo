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
constexpr Move kVolley{14.0f, 0.0f, 0.8f, 4.0f, 20};  // the manticore: its tail arches back, then five quills fan out
constexpr float kQuillSpeed = 22.0f, kQuillRange = 16.0f, kQuillSpread = 0.2f, kQuillRadius = 0.45f, kQuillNose = 1.6f;  // (and these)
constexpr Move kThrow{17.0f, 0.0f, 1.0f, 5.0f, 24};    // the cyclops: a long heave, then a boulder along the ground
constexpr float kRockSpeed = 14.0f, kRockRoll = 1.3f, kRockRadius = 1.1f;  // (the client draws it by the same numbers)

struct Swoop {
    float near, far, windup, time, speed, cooldown, recover;
    int damage;
};
constexpr Swoop kSnatch{2.0f, 10.0f, 0.4f, 0.6f, 18.0f, 3.0f, 0.8f, 10};   // the harpy: often, and light
constexpr Swoop kStoop{3.0f, 13.0f, 0.75f, 0.8f, 17.0f, 5.5f, 1.5f, 28};   // the griffin: seldom, and heavy
constexpr int kSnatchPurse = 30;                  // drachma the harpy makes off with, or else a pelt
constexpr float kFleeTime = 8.0f, kFleeSpeed = 8.0f;  // slower than a Spartan

bool in_cone(Vec2 from, Vec2 aim, Vec2 p, const Move& m) {
    const float d = distance(from, p);
    if (d > m.reach) return false;
    if (d < 1.0f) return true;
    const Vec2 to = (p - from) * (1.0f / d);
    return to.x * aim.x + to.y * aim.y >= std::cos(m.half_angle);
}
}  // namespace

bool Sim::tick_monster_move(Beast& b, const Hero* prey, const Unit* meat, float dt) {
    const Move& m = b.kind == kChimera ? kFire : b.kind == kCyclops ? kThrow : kVolley;
    if (b.rock_left > 0) {
        if (b.kind == kManticore) fly_quills(b, dt);
        else roll_rock(b, dt);
    }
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
        if (b.kind == kManticore) {
            b.rock = b.pos + b.rush_dir * kQuillNose, b.rock_left = kQuillRange / kQuillSpeed, b.rock_hit = 0, b.quills = 31;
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

// Five quills, fanned: stand between two, jump them, or take them on the shield, which stops them dead.
void Sim::fly_quills(Beast& b, float dt) {
    const float life = kQuillRange / kQuillSpeed;
    const float was = (life - b.rock_left) * kQuillSpeed;
    b.rock_left = std::max(0.0f, b.rock_left - dt);
    const float now = (life - b.rock_left) * kQuillSpeed;
    for (int i = 0; i < 5; ++i) {
        const uint8_t bit = uint8_t(1u << i);
        if (!(b.quills & bit)) continue;
        const float a = float(i - 2) * kQuillSpread, c = std::cos(a), s = std::sin(a);
        const Vec2 dir{b.rush_dir.x * c - b.rush_dir.y * s, b.rush_dir.x * s + b.rush_dir.y * c};
        const Vec2 from = b.rock + dir * was, to = b.rock + dir * now;
        const auto struck = [&](Vec2 p) {  // within reach of the stretch it has just flown
            const float along = std::clamp((p.x - from.x) * dir.x + (p.y - from.y) * dir.y, 0.0f, now - was);
            return distance(p, from + dir * along) <= kQuillRadius;
        };
        for (auto& [id, h] : heroes_) {
            if (!(b.quills & bit) || !h.alive || h.shield > 0 || in_maze(h.pos) != in_maze(b.pos) || !struck(h.pos)) continue;
            if (h.z - map_->ground_height(h.pos) > 1.2f) continue;  // jumped over it
            b.quills &= uint8_t(~bit);
            const uint8_t mine = uint8_t(1u << (h.owner & 7));
            if (shield_faces(h, dir) || (b.rock_hit & mine)) continue;  // rang off, or one of them is in him already
            b.rock_hit |= mine;
            hurt_hero(id, kVolley.damage, 0);
        }
        for (auto& [id, u] : units_) {
            if (!(b.quills & bit) || u.hp <= 0 || in_maze(u.pos) != in_maze(b.pos) || !struck(u.pos)) continue;
            bite_unit(b, u, kVolley.damage);
            b.quills &= uint8_t(~bit);
        }
        if (in_maze(b.pos) ? sight(from, dir, now - was) < now - was - 0.01f : !map_->walkable(to)) b.quills &= uint8_t(~bit);  // into a crag or a wall
    }
}

// What the harpy takes from a Spartan it catches with his shield down.
void Sim::snatch(Beast& b, const Hero& h) {
    if (h.owner >= players_.size() || b.loot_drachma > 0 || b.loot_pelts > 0) return;
    Player& p = players_[h.owner];
    const int purse = std::min(kSnatchPurse, int(p.drachma));
    if (purse > 0) {
        p.drachma -= purse, b.loot_drachma = purse;
    } else if (p.pelts > 0) {
        --p.pelts, b.loot_pelts = 1;
    } else {
        return;
    }
    b.flee_left = kFleeTime;
}

bool Sim::tick_flier(Beast& b, const Hero* prey, const Unit* meat, float dt) {
    const Swoop& s = b.kind == kHarpy ? kSnatch : kStoop;
    b.rush_cd = std::max(0.0f, b.rush_cd - dt);
    if (b.low_left > 0) {  // down where a blade can reach it
        b.low_left -= dt;
        b.alt = 1;
        return true;
    }
    if (b.flee_left > 0) {  // making off with it, low enough for a throw
        b.flee_left -= dt;
        b.alt = 2;
        const Hero* from = nullptr;
        for (const auto& [id, h] : heroes_)
            if (h.alive && (!from || distance(h.pos, b.pos) < distance(from->pos, b.pos))) from = &h;
        if (from) {
            const Vec2 away = distance(b.pos, from->pos) > 0.1f ? normalized(b.pos - from->pos) : Vec2{1, 0};
            const float step = kFleeSpeed * god_pace(255) * chill_pace(b.chill) * field_pace(b.pos, 255) * dt;
            const Vec2 was = b.pos;
            b.pos = map_->move_and_slide(b.pos, away * step, kBeastGirth);
            if (distance(was, b.pos) < step * 0.5f) b.pos = map_->move_and_slide(was, Vec2{-away.y, away.x} * step, kBeastGirth);
        }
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
        b.pos = map_->move_and_slide(b.pos, b.rush_dir * (s.speed * god_pace(255) * chill_pace(b.chill) * field_pace(b.pos, 255) * dt), kBeastGirth);
        for (auto& [id, h] : heroes_) {
            if (!h.alive || h.shield > 0 || in_maze(h.pos) != in_maze(b.pos) || !beast_arrives(b.pos, b.rush_dir, h.pos, b.kind, 1.5f)) continue;
            if (b.kind == kHarpy && !shield_faces(h, b.rush_dir)) snatch(b, h);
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

// It gathers itself with its aim fixed on where its prey stands, leaps there and brings the sword down; then again,
// quicker, at wherever the prey has got to; then it draws back and flings its own bones. Step aside of each leap, and
// stand between the splinters, jump them or take them on the shield. A run that bites nothing leaves it spent.
bool Sim::tick_spartos(Beast& b, const Hero* prey, const Unit* meat, float dt) {
    if (b.rock_left > 0) fly_quills(b, dt);
    b.rush_cd = std::max(0.0f, b.rush_cd - dt);
    b.alt = 0;
    if (b.winded > 0) {
        b.winded = std::max(0.0f, b.winded - dt);
        return true;
    }
    // Takes aim at its prey, if it has one in reach and in sight, and gathers itself for `windup` seconds.
    const auto aim = [&](float nearest, float windup) {
        if (!prey && !meat) return false;
        const Vec2 at = prey ? prey->pos : meat->pos;
        const float d = distance(b.pos, at);
        if (d < nearest || d > kChopFar || d < 0.05f) return false;
        const Vec2 dir = (at - b.pos) * (1.0f / d);
        if (sight(b.pos, dir, d) < d - 0.1f) return false;
        b.rush_dir = dir, b.rock = at;
        b.windup = windup;
        return true;
    };
    const auto done = [&] {
        if (!b.combo_bit) b.winded = kChopSpent;
        b.combo = 0, b.combo_bit = false;
        b.rush_cd = kChopCooldown;
    };
    if (b.windup > 0) {
        const bool bones = b.combo >= kChopRun;
        b.windup -= dt;
        b.alt = bones ? 3 : 0;
        if (b.windup > 0) return true;
        b.windup = 0;
        if (!bones) {
            b.rush_left = kChopLeap;
            return true;
        }
        b.alt = 0;
        b.rock = b.pos + b.rush_dir * beast_radius(b), b.rock_left = kQuillRange / kQuillSpeed, b.rock_hit = 0, b.quills = 31;
        done();
        return true;
    }
    if (b.rush_left > 0) {
        b.alt = 1;
        const float to_go = (b.rock.x - b.pos.x) * b.rush_dir.x + (b.rock.y - b.pos.y) * b.rush_dir.y - 1.3f;  // pulls up a sword's length short
        const float step = std::max(0.0f, to_go) * std::min(1.0f, dt / b.rush_left);
        b.pos = slide(b.pos, b.rush_dir * step, kBeastGirth);
        b.rush_left -= dt;
        if (b.rush_left > 0.0001f) return true;
        b.rush_left = 0, b.alt = 0;
        b.bite_cd = config_.objectives.beast_bite_period;  // the client sees it strike
        for (auto& [id, h] : heroes_) {
            if (!h.alive || h.shield > 0 || in_maze(h.pos) != in_maze(b.pos) || distance(h.pos, b.rock) > kChopRadius) continue;
            hurt_hero(id, shield_faces(h, b.rush_dir) ? kChopDamage / 4 : kChopDamage, 0);
            b.combo_bit = true;
        }
        for (auto& [id, u] : units_)
            if (u.hp > 0 && in_maze(u.pos) == in_maze(b.pos) && distance(u.pos, b.rock) <= kChopRadius) bite_unit(b, u, kChopDamage), b.combo_bit = true;
        ++b.combo;
        // the next of the run, at once: another leap, or (from wherever it stands) the bones
        if (!aim(0.0f, b.combo >= kChopRun ? kBoneWindup : kChainWindup)) done();
        return true;
    }
    if (b.rush_cd > 0 || !aim(kChopNear, kChopWindup)) return false;
    b.combo = 0, b.combo_bit = false;
    return true;
}

void Sim::tick_pile(Beast& b, float dt) {
    for (const auto& [id, h] : heroes_)  // a bash that carries him into it counts as well as one struck beside it
        if (h.alive && h.dash_left > 0 && in_maze(h.pos) == in_maze(b.pos) && distance(h.pos, b.pos) <= beast_radius(b) + 1.0f) {
            scatter_bones(b, h.owner);
            return;
        }
    b.pile -= dt;
    if (b.pile > 0) return;
    b.pile = 0, b.alt = 0;
    b.hp = beast_max_hp(b.kind) * kRisenPercent / 100;
    b.rush_cd = 1.0f;
}

void Sim::scatter_bones(Beast& b, uint8_t by) {
    b.pile = 0, b.alt = 0;
    hit_beast(b.id, b.hp, by);
}

}  // namespace gorgo::game
