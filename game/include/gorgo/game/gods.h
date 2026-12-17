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
    // More ways to earn: the Spartan dying pleases them, and a tithe of every shop sale.
    int hero_death_devotion = 15;
    int tithe_pct = 25;                 // of what either side spends at the shop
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
    // Rouse the beasts: dead beasts return at once, and for a while every beast notices and chases from twice as far.
    float rouse_s = 30.0f;
    float rouse_aggro_mult = 2.0f;
    // Plague: every Theban unit loses this share of its maximum health.
    int plague_pct = 25;
    // Seal the shrines: every shrine rests for this long (and loses anyone's progress).
    float seal_s = 60.0f;
    // Smite at a point: the bolt lands after a short warning, hurting a small area hard.
    float smite_delay_s = 1.2f;
    float smite_radius = 4.0f;
    int smite_hero_damage = 45;
    int smite_unit_damage = 150;
    int smite_building_damage = 60;
    // Daimons: divine units. Sent to a point, one stands there and blesses (heals) the most wounded unit or hero in reach, Theban
    // or Spartan, whichever the Gods placed it beside. Each blessing spends aura; a spent Daimon walks to the nearest shrine to
    // restore it, then returns to its post. A blessing pays a little Devotion; a Daimon slain costs some. Sending again when
    // `daimon_max` stand moves the one that has been there longest.
    int daimon_max = 3;
    int daimon_hp = 300;                // tougher than a Theban runner many times over: it takes a pack to bring one down
    float daimon_speed = 9.5f;          // and nearly as quick as the hero (12), so a hunted one can run
    float daimon_flee_s = 3.0f;         // after a hit it runs from whoever is near for this long
    float bless_radius = 10.0f;
    float bless_period_s = 3.0f;
    int bless_heal_pct = 25;            // of the target's maximum health
    float aura_max = 100.0f;
    float bless_aura_cost = 25.0f;
    float aura_seek_below = 25.0f;      // go to a shrine when the aura falls under this
    float aura_full_at = 90.0f;         // and head back at this
    float shrine_aura_per_s = 14.0f;    // restored within `shrine_reach` of a shrine
    float shrine_reach = 4.0f;
    int bless_devotion = 2;
    int daimon_lost_devotion = 10;
    float reach = 1.0e9f;               // the Gods can aim anywhere
};

enum class Power : uint8_t { LameFoot = 1, BadHarvest = 2, MarketFever = 3, Earthquake = 4, Summon = 5, Stillness = 6, RouseBeasts = 7, WakeMinotaur = 8, Plague = 9, SealShrines = 10, Smite = 11, Daimon = 12 };
inline constexpr int kPowerCount = 12;

// A divine unit (see GodConfig, Daimons). Replicated as an objective row of kind 5.
struct Divine {
    uint32_t id = 0;
    Vec2 pos, post;
    int hp = 0;
    float aura = 100.0f;
    float bless_cd = 0;
    float flash = 0;      // seconds left of the blessing glow
    float age = 0;
    bool restoring = false;  // walking to or standing at a shrine
    uint8_t mask = 7;        // whom it blesses: bit0 Theban units, bit1 the Spartan hero, bit2 the Merchants' caravans (Daimon orders, power ids 13 and 14)
    float hurt = 0;          // seconds left of running away
    Vec2 away;              // the direction it flees
};
inline constexpr uint32_t kDaimonMove = 13, kDaimonHeal = 14;  // orders to one Daimon: Command::units = {its id}; move: target = the new post; heal: target.x = the mask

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
