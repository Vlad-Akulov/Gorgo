// The Hydra (docs/features/hydra.md): a beast that wanders the country late in a match. It does not rush or bite one
// victim: it rears up and strikes everything around it. Its heads grow back unless the stumps are seared.
#include <algorithm>
#include <cmath>

#include "gorgo/game/sim.h"

namespace gorgo::game {

namespace {
constexpr float kStrikeReach = 4.2f;   // metres from its middle
constexpr float kStrikeAtHim = 4.8f;   // its necks stretch this far for a Spartan, who it strikes from further off
constexpr float kStrikeWindup = 0.8f;  // it rears up: time to step out, or get the shield round
constexpr float kStrikePeriod = 1.2f;  // after a strike, before the next rears up
constexpr int kStrikeHero = 30, kStrikeUnit = 60;  // kills a Runner or a Slinger outright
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
    b.hp = beast_max_hp(kHydra);
    beasts_[b.id] = b;
    hydra_come_ = true;
}

void Sim::tick_hydra_heads(Beast& b, float dt) {
    const int max = beast_max_hp(kHydra), head = std::max(1, max / kHydraHeads);
    const int open = (max - b.hp) / head - b.seared;
    if (open <= 0) {
        b.regrow = 0;
    } else if (b.burn > 0) {
        sear_hydra(b);
    } else if ((b.regrow -= dt) <= 0) {
        b.hp = max - b.seared * head;  // every head not burnt shut is back
        b.regrow = 0;
    }
}

void Sim::sear_hydra(Beast& b) {
    const int max = beast_max_hp(kHydra), head = std::max(1, max / kHydraHeads);
    b.seared = std::max(b.seared, (max - b.hp) / head);
    b.regrow = 0;
}

bool Sim::tick_hydra_strike(Beast& b, const Hero* prey, const Unit* meat, float dt) {
    if (b.windup > 0) {
        b.windup -= dt;
        if (b.windup > 0) return true;
        b.windup = 0;
        b.bite_cd = kStrikePeriod;
        for (auto& [id, h] : heroes_) {
            if (!h.alive || h.shield > 0 || in_maze(h.pos) || distance(h.pos, b.pos) > kStrikeAtHim) continue;
            if (h.z - map_->ground_height(h.pos) > 1.4f) continue;  // jumped over the sweep
            const Vec2 from = distance(h.pos, b.pos) > 0.1f ? normalized(h.pos - b.pos) : Vec2{1, 0};
            hurt_hero(id, shield_faces(h, from) ? kStrikeHero / 3 : kStrikeHero, 0);
        }
        for (auto& [id, u] : units_)
            if (u.hp > 0 && !in_maze(u.pos) && distance(u.pos, b.pos) <= kStrikeReach) bite_unit(b, u, kStrikeUnit);
        return true;
    }
    const Vec2 at = prey ? prey->pos : meat ? meat->pos : b.pos;
    if ((!prey && !meat) || b.bite_cd > 0 || distance(at, b.pos) > (prey ? kStrikeAtHim : kStrikeReach) - 0.3f) return false;
    b.windup = kStrikeWindup;
    return true;
}

}  // namespace gorgo::game
