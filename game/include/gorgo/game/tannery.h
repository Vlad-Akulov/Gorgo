// Pelts and tanneries (docs/features/pelts.md). The Spartan skins the beasts he slays and sells the pelts, at the
// Exchange, to Thebes or to Athens. That city's Tannery works them into gear for its spearmen, so who he sells to is
// a choice that makes one of his rivals visibly stronger.
#pragma once

#include <cstdint>

namespace gorgo::game {

struct TanneryConfig {
    int pelts_per_beast = 2, pelts_minotaur = 5;
    int pelt_price = 20;            // the buying city pays this much a pelt
    int pelt_drachma = 15;          // and the Spartan is paid this much
    float tan_s = 12.0f;            // seconds to work one pelt
    int max_gear = 4;               // pelts 1 and 3 become armour, 2 and 4 marching sandals
    int spare_pelts = 3;            // a city buys this many beyond its gear: each becomes an Arm (a hide shield)
    int armour_pct_per_level = 15;  // damage taken by spearmen, cut per level
    int march_pct_per_level = 12;   // spearmen's speed, added per level
    int tannery_bronze = 60, tannery_wood = 30, athens_tannery_bronze = 100;
};

// Adamantium comes only out of the earth: the Labyrinth's vaults and the Minotaur's hoard. It too is sold at the
// Exchange, to one city, and that city alone can then raise its heaviest troops (one bar each).
struct AdamantConfig {
    int per_vault = 1, per_minotaur = 3;
    int price = 30;                  // the buying city pays this much a bar
    int drachma = 40;                // and the Spartan is paid this much
    // A bot Spartan cannot walk the maze or plan a hunt, so while one holds the seat it is supplied on a timer.
    float bot_delve_s = 20.0f;       // a bot stands this long at a mouth of the Labyrinth for a bar
    float bot_bar_s = 150.0f;        // and leaves the mouths alone this long after one
    // Raw ore (docs/features/adamantium.md): the other way to a bar, which two seats have to make between them.
    float ore_dig_s = 1500.0f;       // Theban Worker-seconds underground for one raw ore, on average (1000 to 2000)
    int ore_max = 2;                 // lying at the mines at once; nothing more turns up until one is carried off
    float refine_s = 30.0f;          // Athenian Worker-seconds to refine one
    int craftsman_silver = 6;
    int craftsman_workers = 3;
    int ore_price = 4;               // the Merchants' Silver for one shipped in
    float ore_ship_s = 30.0f;
    int ore_dock_max = 2;            // at the dock or on the way
    int bar_sale = 10;               // a city's Silver for one of the Merchants' bars
    // The sacred fire (docs/features/sacred-fire.md): Corinth ships it in, a caravan takes it to the Theban forge, and
    // Theban Workers smelt the raw ore stored there, one ore after another, while it burns.
    int fire_price = 4;
    float fire_ship_s = 30.0f;
    float fire_s = 180.0f;           // it burns this long from the moment it reaches the forge
    float smelt_s = 30.0f;           // Theban Worker-seconds at the forge for each ore
    int forge_workers = 3;
    int bar_sale_room = 2;           // a city holding this many is sold no more: nobody is charged for bars they never use
};

// Command::Type::Sell with one of these as `building`: the pelts (or the adamantium) go to that city.
inline constexpr int kConductPayPct = 50;                // extra Drachma for a delivery made under it (the city pays double)
inline constexpr float kConductBrokenS = 30.0f;
inline constexpr uint32_t kPeltsToThebes = 0xFFFFFFF2u;
inline constexpr uint32_t kPeltsToAthens = 0xFFFFFFF8u;
inline constexpr uint32_t kAdamantToThebes = 0xFFFFFFE2u;
inline constexpr uint32_t kAdamantToAthens = 0xFFFFFFE8u;

}  // namespace gorgo::game
