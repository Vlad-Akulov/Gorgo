// The Hydra (docs/features/hydra.md): a beast that wanders the country late in a match. Each of its five heads has its
// own health and its own attack: three swing down up close, two spit fire. Cut ones grow back unless seared.
#include <algorithm>
#include <cmath>

#include "gorgo/game/sim.h"

namespace gorgo::game {

namespace {
constexpr float kPi = 3.14159265358979f;
float dot(Vec2 a, Vec2 c) { return a.x * c.x + a.y * c.y; }
// A swinging head strikes the spot its prey stood on when it drew back: step off it, get the shield round or jump.
constexpr float kSwingReach = 4.2f;    // metres from its middle
constexpr float kSwingAtHim = 4.9f;    // the necks stretch this far for a Spartan, who it is struck from further off
constexpr float kSwingRadius = 1.6f;   // round the spot the head comes down on
constexpr float kSwingWindup = 0.75f, kSwingPeriod = 2.2f;
constexpr int kSwingHero = 12, kSwingUnit = 60;  // kills a Runner or a Slinger outright
constexpr float kSpitNear = 2.5f, kSpitFar = 18.0f, kSpitWindup = 1.0f, kSpitPeriod = 4.5f;
constexpr float kHeadGap = 0.55f;      // no two heads start together, so each can be read
constexpr float kStruckShown = 0.35f;
constexpr float kTurn = 1.8f;          // radians a second its body comes round
constexpr float kWakeNear = 80.0f;     // it wakes about this far from the Spartan: out of sight, close enough to meet
}  // namespace

int Sim::beast_max_hp(uint8_t kind) const { return int(float(config_.objectives.beast_hp) * beast_kind(kind).hp); }

void Sim::wake_hydra() {
    constexpr Vec2 nowhere{-1.0f, -1.0f};
    Vec2 at = nowhere;
    float best = 1e9f;
    for (uint32_t i = 0; i < 24; ++i) {  // of several places out of sight, the one a short walk from the Spartan
        const Vec2 p = wild_spot(0x48594452u + uint32_t(tick_count_) + i * 7919u, nowhere);
        if (p.x < 0) continue;
        float off = 1e8f;
        for (const auto& [id, h] : heroes_)
            if (!in_maze(h.pos)) off = std::min(off, std::fabs(distance(p, h.pos) - kWakeNear));
        if (off < best) best = off, at = p;
    }
    if (at.x < 0) return;  // no place out of everyone's sight just now: try again next tick
    Beast b;
    b.id = new_id();
    b.home = b.pos = at;
    b.kind = kHydra;
    grow_hydra(b);
    beasts_[b.id] = b;
    hydra_come_ = true;
}

void Sim::grow_hydra(Beast& b) {
    const int head = hydra_head_hp();
    b.hp = head * kHydraHeads;
    for (HydraHead& h : b.heads) {
        h = {};
        h.hp = head;
        h.id = new_id();
    }
}

Vec2 Sim::hydra_head_pos(const Beast& b, int head) {
    const float a = b.facing + kHydraNecks[head].bearing * kPi / 180.0f;
    return b.pos + Vec2{std::cos(a), std::sin(a)} * kHydraNecks[head].reach;
}

int Sim::hydra_head_near(const Beast& b, Vec2 to) {
    int best = 0;
    float near = 1e9f;
    for (int i = 0; i < kHydraHeads; ++i) {
        const float d = distance(hydra_head_pos(b, i), to);
        if (b.heads[i].hp > 0 && d < near) near = d, best = i;
    }
    return best;
}

int Sim::hydra_head_toward(const Beast& b, Vec2 from, Vec2 dir) {
    int best = 0;
    float most = -2.0f;
    for (int i = 0; i < kHydraHeads; ++i) {
        const Vec2 v = hydra_head_pos(b, i) - from;
        const float d = length(v);
        const float ahead = d > 0.01f ? dot(v * (1.0f / d), dir) : 1.0f;
        if (b.heads[i].hp > 0 && ahead > most) most = ahead, best = i;
    }
    return best;
}

// Carry the throw on to each head: the one it would pass closest to, sideways and in height, is the one struck.
int Sim::hydra_head_on_line(const Beast& b, const Projectile& p, float ground) {
    const float speed = std::max(0.1f, length(p.vel));
    const Vec2 dir = p.vel * (1.0f / speed);
    int best = 0;
    float near = 1e9f;
    for (int i = 0; i < kHydraHeads; ++i) {
        if (b.heads[i].hp <= 0) continue;
        const Vec2 v = hydra_head_pos(b, i) - p.pos;
        const float along = dot(v, dir);
        const float side = length(v - dir * along);
        const float up = p.z + p.vz * (along / speed) - (ground + kHydraNecks[i].height);
        const float miss = side * side + up * up;
        if (miss < near) near = miss, best = i;
    }
    return best;
}

void Sim::tick_hydra_heads(Beast& b, float dt) {
    bool open = false;
    for (const HydraHead& h : b.heads) open |= h.hp <= 0 && !h.seared;
    if (!open) {
        b.regrow = 0;
    } else if (b.burn > 0) {
        sear_hydra(b);
    } else if ((b.regrow -= dt) <= 0) {
        const int head = hydra_head_hp();
        for (HydraHead& h : b.heads)
            if (h.hp <= 0 && !h.seared) h.hp = head, h.cd = kSwingPeriod, b.hp += head;  // every head not burnt shut is back
        b.regrow = 0;
    }
}

void Sim::sear_hydra(Beast& b) {
    for (HydraHead& h : b.heads)
        if (h.hp <= 0) h.seared = true;
    b.regrow = 0;
}

void Sim::tick_hydra_attacks(Beast& b, const Hero* prey, const Unit* meat, float dt) {
    const Vec2 at = prey ? prey->pos : meat ? meat->pos : b.pos;
    const bool hunting = (prey || meat) && distance(at, b.pos) > 0.1f;
    const Vec2 ahead = hunting ? at - b.pos : b.pos - b.seen;  // faces its prey, else the way it walks
    if (length(ahead) > 0.02f) {
        const float off = std::remainder(std::atan2(ahead.y, ahead.x) - b.facing, 2.0f * kPi);
        b.facing = std::remainder(b.facing + std::clamp(off, -kTurn * dt, kTurn * dt), 2.0f * kPi);
    }
    b.next_swing = std::max(0.0f, b.next_swing - dt);
    for (int i = 0; i < kHydraHeads; ++i) {
        HydraHead& head = b.heads[i];
        head.cd = std::max(0.0f, head.cd - dt);
        head.struck = std::max(0.0f, head.struck - dt);
        if (head.hp <= 0) continue;
        const bool fire = kHydraNecks[i].fire;
        if (head.windup > 0) {
            head.windup -= dt;
            if (head.windup > 0) continue;
            head.windup = 0;
            head.cd = fire ? kSpitPeriod : kSwingPeriod;
            head.struck = kStruckShown;
            if (fire) {
                spit_fire(hydra_head_pos(b, i), kHydraNecks[i].height, head.aim, map_->ground_height(head.aim) + 1.1f);
                continue;
            }
            for (auto& [id, h] : heroes_) {
                if (!h.alive || h.shield > 0 || in_maze(h.pos) || distance(h.pos, head.aim) > kSwingRadius) continue;
                if (h.z - map_->ground_height(h.pos) > 1.4f) continue;  // jumped over it
                const Vec2 from = distance(h.pos, b.pos) > 0.1f ? normalized(h.pos - b.pos) : Vec2{1, 0};
                hurt_hero(id, shield_faces(h, from) ? kSwingHero / 3 : kSwingHero, 0);
            }
            for (auto& [id, u] : units_)
                if (u.hp > 0 && !in_maze(u.pos) && distance(u.pos, head.aim) <= kSwingRadius) bite_unit(b, u, kSwingUnit);
            continue;
        }
        if (!hunting || head.cd > 0 || b.next_swing > 0) continue;
        const float d = distance(at, b.pos);
        if (fire ? (d < kSpitNear || d > kSpitFar) : d > (prey ? kSwingAtHim : kSwingReach)) continue;
        head.aim = at;
        head.windup = fire ? kSpitWindup : kSwingWindup;
        b.next_swing = kHeadGap;
    }
}

}  // namespace gorgo::game
