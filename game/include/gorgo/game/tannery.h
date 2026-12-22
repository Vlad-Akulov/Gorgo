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
    int armour_pct_per_level = 15;  // damage taken by spearmen, cut per level
    int march_pct_per_level = 12;   // spearmen's speed, added per level
    int tannery_bronze = 60, tannery_wood = 30, athens_tannery_bronze = 100;
};

// Command::Type::Sell with one of these as `building`: the pelts go to that city.
inline constexpr uint32_t kPeltsToThebes = 0xFFFFFFF2u;
inline constexpr uint32_t kPeltsToAthens = 0xFFFFFFF8u;

}  // namespace gorgo::game
