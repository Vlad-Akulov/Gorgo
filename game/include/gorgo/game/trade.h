// The build-up opening and the neutral trading post (docs/prototype.md, "Seasons, objectives and the shop").
//
// Seasons: the match clock is cut into seasons of `season_seconds`. During the first `buildup_seasons` the Thebes
// player has only Runners and Workers (Shieldwall and Brute are locked until the shop sells their drill, or the build-up
// ends), and the Spartan hero collects Drachma and Kleos from neutral Shrines. Drachma buys hero upgrades at the shop; the
// Thebes player buys unit upgrades (and the drills) there with Bronze by standing a unit at the shop. Every price paid goes
// into the shop's till; from `loot_season` on a Spartan hero at the shop can take the till and close the shop for a while.
//
// Every number here is a guess for the playtest to move (the person said so: HP and prices are tunable later).
#pragma once

#include <cstdint>
#include <vector>

#include "gorgo/game/map.h"
#include "gorgo/game/schema.h"

namespace gorgo::game {

struct TradeConfig {
    float season_seconds = 180.0f;  // 3 minutes; two of them are the 6-minute build-up
    int buildup_seasons = 2;
    int loot_season = 4;            // the shop can be looted from this season on
    // Shrines: stand within `shrine_radius` for `shrine_capture_s` with no Theban unit nearby, get the reward, wait.
    int shrine_count = 5;
    float shrine_radius = 5.0f;
    float shrine_capture_s = 6.0f;
    float shrine_cooldown_s = 100.0f;
    int shrine_drachma = 30;
    int shrine_kleos = 3;
    int kill_drachma = 2;           // per Theban unit the hero kills
    // The shop.
    float shop_reach = 8.0f;        // metres: a hero, or a Theban unit, this close can trade
    int loot_percent = 60;          // of the till the Spartan takes
    int loot_kleos = 10;
    float shop_closed_s = 90.0f;    // after a loot
    // Upgrade effects per level.
    int hero_hp_per_level = 20;
    int javelin_damage_per_level = 6;
    int javelin_cooldown_cut_pct = 8;  // per level
    int unit_speed_pct_per_level = 5;
    int unit_hp_pct_per_level = 15;
    // Overrides for tests and maps: where the shrines and the shop stand. Empty = derived from the map.
    std::vector<Vec2> shrine_spots;
    bool has_shop_spot = false;
    Vec2 shop_spot;
};

// Item ids travel in Command::building.
enum class Item : uint8_t {
    HeroHp = 1,           // Spartan, Drachma, 3 levels
    JavelinDamage = 2,    // Spartan
    JavelinSpeed = 3,     // Spartan
    ShieldwallDrill = 11, // Thebes, Bronze, 1 level: Shieldwalls before the build-up ends
    BruteDrill = 12,      // Thebes
    ForcedMarch = 13,     // Thebes, 3 levels: unit speed
    BronzePlates = 14,    // Thebes, 3 levels: unit HP (for units sown afterwards)
};
inline constexpr size_t kItemSlots = 16;

struct ItemInfo {
    Item id;
    Faction buyer;
    int max_level;
    int cost[3];  // per level, Drachma for Sparta and Bronze for Thebes
    const char* name;
};
// nullptr for an unknown id.
const ItemInfo* item_info(uint32_t id);

struct Shrine {
    uint32_t id = 0;
    Vec2 pos;
    float progress = 0;    // seconds of uncontested presence toward the reward
    float cooldown = 0;    // seconds until it can be taken again (0 = ready)
};

struct Shop {
    uint32_t id = 0;
    Vec2 pos;
    int till = 0;          // everything paid in, minus what was looted
    float closed = 0;      // seconds left shut after a loot
    int loots = 0;
    bool exists() const { return id != 0; }
};

}  // namespace gorgo::game
