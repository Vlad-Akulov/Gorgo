// The Gods: a third seat that wants the match to drag on (docs/prototype.md, "The Gods").
//
// Devotion is their currency. It flows in from Theban followers (every living Theban unit pays a trickle, every new unit a
// lump, every follower that dies takes a lump away) and from the Spartan's deeds (a share of every Drachma a hunt, a
// shrine, the relic or the riddle pays). They spend it on powers that hinder both sides. If the clock runs out before either
// side reaches the Kleos goal, the Gods win. Every number is a guess for the playtest to move.
#pragma once

#include <cstdint>

#include "gorgo/game/map.h"

namespace gorgo::game {

struct GodConfig {
    float start_devotion = 40.0f;
    float devotion_cap = 400.0f;
    float per_follower_per_s = 0.03f;   // each living Theban unit
    float per_new_follower = 2.0f;
    float per_follower_lost = 4.0f;     // taken away when a Theban unit dies (never below 0)
    int deed_share_pct = 50;            // of the Drachma a Spartan deed pays
    // Lame foot: the Spartan hero is slowed.
    int lame_speed_pct = 55;
    float lame_s = 8.0f;
    // Bad harvest: the Theban Bronze income is cut.
    int harvest_income_pct = 50;
    float harvest_s = 30.0f;
    // Market fever: shop prices rise for both sides.
    int market_price_pct = 50;
    float market_s = 45.0f;
    // Earthquake at a point: units, the hero and buildings in the radius are hurt, units are stunned.
    float quake_radius = 14.0f;
    int quake_unit_damage = 45;
    int quake_hero_damage = 25;
    int quake_building_damage = 80;
    float quake_stun_s = 2.0f;
    // Summon beast at a point (a hostile extra beast with the same bounty; at most `summon_max` alive).
    int summon_max = 4;
    // Stillness: every tooth field stops raising units.
    float stillness_s = 10.0f;
    float reach = 1.0e9f;               // the Gods can aim anywhere
};

enum class Power : uint8_t { LameFoot = 1, BadHarvest = 2, MarketFever = 3, Earthquake = 4, Summon = 5, Stillness = 6 };
inline constexpr int kPowerCount = 6;

struct PowerInfo {
    Power id;
    int cost;           // Devotion
    float cooldown_s;
    bool targeted;      // needs a point on the map
    const char* name;
    const char* what;
};

// nullptr for an unknown id.
const PowerInfo* power_info(uint32_t id);

}  // namespace gorgo::game
