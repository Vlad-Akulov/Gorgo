// World events: neutral happenings the map throws at everybody on a timer. Each is announced to every seat (a banner
// with a countdown, a marker where it is) so every player can react: hunt the wolves, race to the fallen star, ride the
// festival, mine the rich vein, wait out the storm. Every number is a guess for the playtest to move.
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
};
inline constexpr int kWorldEventKinds = 5;

struct WorldEventConfig {
    bool enabled = true;
    float first_s = 50.0f;        // the first one, from the start of the match
    float gap_min_s = 55.0f;      // pause between the end of one and the start of the next
    float gap_max_s = 95.0f;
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
};

struct WorldEvent {
    uint32_t id = 0;
    WorldEventKind kind = WorldEventKind::None;
    Vec2 pos;            // where it happens (the centre of the map for the global ones)
    float left = 0, total = 1;
    bool claimed = false;  // a fallen star already taken
};

}  // namespace gorgo::game
