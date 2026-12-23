// The Hydra (docs/features/hydra.md): a beast that wanders the country late in a match. It does not rush or bite one
// victim: it rears up and strikes everything around it. Its heads grow back unless the stumps are seared.
#include <algorithm>
#include <cmath>

#include "gorgo/game/sim.h"

namespace gorgo::game {

namespace {
constexpr float kHydraYield = 14.0f;   // m/s it gives ground at: faster than he walks
constexpr float kStrikeReach = 4.2f;   // metres from its middle
constexpr float kStrikeWindup = 0.8f;  // it rears up: time to step out, or get the shield round
constexpr float kStrikePeriod = 1.2f;  // after a strike, before the next rears up
constexpr int kStrikeHero = 30, kStrikeUnit = 60;  // kills a Runner or a Slinger outright
}  // namespace

int Sim::beast_max_hp(uint8_t kind) const { return int(float(config_.objectives.beast_hp) * beast_kind(kind).hp); }

void Sim::wake_hydra() {
    constexpr Vec2 nowhere{-1.0f, -1.0f};
    const Vec2 at = wild_spot(0x48594452u + uint32_t(tick_count_), nowhere);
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
    for (const auto& [id, h] : heroes_) {  // the Spartan walking into it shoulders it back, so he is never looking out from inside
        if (!h.alive || in_maze(h.pos)) continue;
        const float d = distance(h.pos, b.pos);
        if (d >= kHydraBody) continue;
        const Vec2 away = d > 0.01f ? normalized(b.pos - h.pos) : Vec2{1, 0};
        b.pos = map_->move_and_slide(b.pos, away * std::min(kHydraBody - d, kHydraYield * dt), kHydraGirth);
    }
    if (b.windup > 0) {
        b.windup -= dt;
        if (b.windup > 0) return true;
        b.windup = 0;
        b.bite_cd = kStrikePeriod;
        for (auto& [id, h] : heroes_) {
            if (!h.alive || h.shield > 0 || in_maze(h.pos) || distance(h.pos, b.pos) > kStrikeReach) continue;
            if (h.z - map_->ground_height(h.pos) > 1.4f) continue;  // jumped over the sweep
            const Vec2 from = distance(h.pos, b.pos) > 0.1f ? normalized(h.pos - b.pos) : Vec2{1, 0};
            hurt_hero(id, shield_faces(h, from) ? kStrikeHero / 3 : kStrikeHero, 0);
        }
        for (auto& [id, u] : units_)
            if (u.hp > 0 && !in_maze(u.pos) && distance(u.pos, b.pos) <= kStrikeReach) bite_unit(b, u, kStrikeUnit);
        return true;
    }
    const Vec2 at = prey ? prey->pos : meat ? meat->pos : b.pos;
    if ((!prey && !meat) || b.bite_cd > 0 || distance(at, b.pos) > kStrikeReach - 0.5f) return false;
    b.windup = kStrikeWindup;
    return true;
}

}  // namespace gorgo::game
