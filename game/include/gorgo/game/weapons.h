// The Spartan's weapons (docs/prototype.md, "Weapons and projectiles").
//
// Everything the hero throws is a real projectile that flies on a gravity arc, takes time to arrive, can be lobbed over
// trees and shields, and stops at mountains. Everything he swings is a short sweep that physically shoves what it hits.
// A weapon is a base (how it moves) plus an effect (what it adds). The shop sells three weapons per match; WHICH three
// is drawn from the match seed, so every game's loadout differs and a client can show it without being told.
#pragma once

#include <cstdint>
#include <string>

namespace gorgo::game {

enum class WeaponBase : uint8_t { Javelin = 0, Bow = 1, Axe = 2, Maul = 3, Sword = 4, Spear = 5 };
enum class WeaponEffect : uint8_t { None = 0, Whirl = 1, Pierce = 2, Burn = 3, Chill = 4, Heavy = 5, Arc = 6, Thirst = 7 };
inline constexpr int kWeaponBases = 6, kWeaponEffects = 8;  // eight is all a weapon code has room for
inline constexpr int kWeaponOffers = 3;   // weapons for sale per match, bought with item ids kWeaponItemBase + slot
inline constexpr uint32_t kWeaponItemBase = 21;
inline constexpr uint32_t kRerollItem = 24;  // bought at the counter like a weapon: replaces all three offers
inline constexpr uint32_t kStandardItem = 25;  // ordered at the counter, collected at the dock
// Handing the relic to a city at the counter: item kRelicGiftBase + the city's Faction value (schema.h).
inline constexpr uint32_t kRelicGiftBase = 40;
// Not for sale: a fallen Spartan picks where to stand up (items kSpawnItemBase + 0..3: home, the port, the Exchange,
// the edge of the map).
inline constexpr uint32_t kSpawnItemBase = 31;
inline constexpr int kSpawnPlaces = 4;
inline constexpr float kSpawnClear = 35.0f;  // metres from any foe that count as clear
inline constexpr int kRerollPrice = 40, kRerollStep = 30;  // Drachma, dearer every time
inline constexpr float kWhirlRadius = 3.5f;
inline constexpr int kWhirlPct = 60;

struct WeaponDef {
    WeaponBase base = WeaponBase::Javelin;
    WeaponEffect effect = WeaponEffect::None;
    friend bool operator==(const WeaponDef&, const WeaponDef&) = default;
};

struct WeaponStats {
    const char* name;
    bool melee;
    float period;      // seconds between uses (before upgrades)
    int damage_pct;    // of the hero's base damage (33 plus upgrades)
    float speed;       // ranged: launch speed in m/s at the base range
    float gravity;     // ranged: m/s^2 pulling it down
    float reach;       // melee: metres from the hero
    float arc_deg;     // melee: full width of the sweep
    float knock;       // metres a hit unit is shoved
};
const WeaponStats& weapon_stats(WeaponBase base);
const char* effect_name(WeaponEffect effect);
std::string weapon_name(const WeaponDef& def);        // "Spinning Maul", "Burning Bow", "Javelin"
uint8_t weapon_code(const WeaponDef& def);            // base * 8 + effect, what the wire carries
WeaponDef weapon_from_code(uint8_t code);
// The weapon on sale in `slot` (0..kWeaponOffers-1) for this seed. Slot 0 is always ranged, slot 1 melee, slot 2 either;
// the three bases differ and the three effects differ.
WeaponDef weapon_offer(uint32_t seed, int slot);

// What enemies throw, as proj_launch codes (past every WeaponDef code).
inline constexpr float kBowFull = 0.8f;   // seconds to a full draw
inline constexpr float kBowTired = 1.5f;  // the arm gives out and looses by itself
inline constexpr uint8_t kStoneCode = 48;  // a slinger's stone
inline constexpr uint8_t kFireCode = 64;   // the Hydra's fireball
inline constexpr uint8_t kBoltCode = 56;   // a village tower's bronze bolt
inline constexpr uint8_t kSureBoltCode = 57;  // a ballista's bolt that follows the Spartan (Ares' Sure Bolts)
struct EnemyShot {
    float speed, gravity;
};
inline constexpr EnemyShot kStone{24.0f, 9.0f}, kBolt{36.0f, 5.0f}, kFireShot{13.0f, 2.0f};  // the fire is slow: seen coming
inline constexpr EnemyShot enemy_shot(uint8_t code) { return code == kBoltCode || code == kSureBoltCode ? kBolt : code == kFireCode ? kFireShot : kStone; }

}  // namespace gorgo::game
