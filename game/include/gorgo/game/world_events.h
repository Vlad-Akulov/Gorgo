// World events: neutral happenings the map throws at everybody. Each match draws its own deck of 3 to 10 of them, in its
// own order, and spreads them over the match. Each is announced to every seat (a banner with a countdown, a marker where
// it is) so every player can react. Every number is a guess for the playtest to move.
#pragma once

#include <cstdint>

#include "gorgo/game/map.h"

namespace gorgo::game {

enum class WorldEventKind : uint8_t {
    None = 0,
    WolfPack = 1,    // a pack of wolves descends on a spot: bounty for the hero, danger for traders and troops
    FallenStar = 2,  // a star falls: first side to stand at the crater takes the loot (hero alone, or three Theban units)
    Festival = 3,    // a festival: shrines pay double
    RichVein = 4,    // a rich vein: Theban Bronze income doubles
    SeaStorm = 5,    // a storm: the port is shut, nothing sells there
    Downpour = 6,    // heavy rain: everyone on the surface walks slower, the hero too
    Springs = 7,     // healing springs: heroes and city troops mend
    MarketDay = 8,   // goods sell for more, whoever sells them
    Harvest = 9,     // a bumper harvest: both cities' own production doubles
    BloodMoon = 10,  // beasts bite harder and pay a bigger bounty
    AresGames = 11,  // every kill scores double Kleos
    OlympusFavor = 12,  // god powers cost half (only drawn when somebody plays the Gods)
    Tremors = 13,    // the earth shakes at contested places, each quake marked on the ground before it hits
};
inline constexpr int kWorldEventKinds = 13;

struct WorldEventConfig {
    bool enabled = true;
    float first_s = 50.0f;        // the earliest start of the first one
    int count_min = 3;            // how many a match draws (each a different kind)
    int count_max = 10;
    float tail_s = 10.0f;         // nothing starts or runs in the match's last seconds
    float gap_s = 8.0f;           // the least quiet between two of them
    float wolves_s = 80.0f;
    int wolves = 3;
    float star_s = 60.0f;
    float star_radius = 7.0f;
    int star_drachma = 70;        // to a hero who gets there first
    int star_kleos = 2;
    int star_bronze = 90;         // to Thebes when three or more of its units hold the crater and no hero does
    int star_units = 3;
    float festival_s = 50.0f;
    int festival_pct = 200;       // shrine pay
    float vein_s = 45.0f;
    int vein_pct = 200;           // Theban Bronze income
    float storm_s = 40.0f;
    float downpour_s = 40.0f;
    int downpour_pct = 75;        // walking speed
    float springs_s = 40.0f;
    int springs_hp_per_s = 3;
    float market_s = 45.0f;
    int market_pct = 150;         // what a sale pays
    float harvest_s = 45.0f;
    int harvest_pct = 200;        // the cities' wood, Athens' silver and Grain
    float moon_s = 50.0f;
    int moon_bite_pct = 150;
    int moon_bounty_pct = 200;
    float ares_s = 50.0f;
    int ares_pct = 200;           // Kleos for a kill
    float favor_s = 40.0f;
    int favor_pct = 50;           // a god power's price
    float tremors_s = 36.0f;
    int tremors = 3;
    float tremor_warn_s = 6.0f;   // the ground is marked this long before each quake
};

struct WorldEvent {
    uint32_t id = 0;
    WorldEventKind kind = WorldEventKind::None;
    Vec2 pos;            // where it happens (the centre of the map for the global ones)
    float left = 0, total = 1;
    bool claimed = false;  // a fallen star already taken
    int quakes = 0;        // Tremors: how many have been marked so far
    float tick = 0;        // Springs: time towards the next mending
};

}  // namespace gorgo::game
