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
    RichVein = 4,    // an adamant vein: whoever holds it alone digs out bars
    SeaStorm = 5,    // a storm: the port is shut, nothing sells there
    Downpour = 6,    // heavy rain: troops and beasts wade, the Spartan does not
    Springs = 7,     // a healing spring: the side that holds it alone mends fast
    MarketDay = 8,   // a fair at the port: sales there pay double
    Harvest = 9,     // a golden field: the side that holds it alone reaps it
    BloodMoon = 10,  // beasts bite harder and pay a bigger bounty
    AresGames = 11,  // an arena: the side that holds it alone earns Kleos
    OlympusFavor = 12,  // god powers cost half (only drawn when somebody plays the Gods)
    Tremors = 13,    // the earth shakes at contested places, each quake marked on the ground before it hits
    // Disasters (docs/features/disasters.md): they change the match, and at least every other event is one.
    PoseidonWrath = 14,  // rivers break out across the whole map and stay
    CirceDraught = 15,   // everyone above ground is a pig for a while, and monsters come to feed
    GorgonGaze = 16,     // her eye opens every few seconds: whatever moves then turns to stone
    RestlessDead = 17,   // everyone who has died in the match stands up where they fell and hunts the living
    DionysusRevel = 18,  // drunk: everyone staggers and swings at whoever is beside them, friend or foe
    Wildfire = 19,       // the forests burn: the fire spreads, and what burns is bare ground for the rest of the match
    BoreasWinter = 20,   // a killing cold: whoever is away from buildings, shrines and hearths freezes
};
inline constexpr int kWorldEventKinds = 20;

inline bool world_event_is_disaster(WorldEventKind k) { return int(k) >= int(WorldEventKind::PoseidonWrath); }

inline bool world_event_is_site(WorldEventKind k) {
    return k == WorldEventKind::RichVein || k == WorldEventKind::Springs || k == WorldEventKind::Harvest || k == WorldEventKind::AresGames;
}

struct WorldEventConfig {
    bool enabled = true;
    float first_s = 50.0f;        // the earliest start of the first one
    int count_min = 3;            // how many a match draws (each a different kind)
    int count_max = 10;
    float spacing_s = 110.0f;     // about how often one starts: a long match goes round its deck again
    float site_radius = 8.0f;     // the ring of a place to hold (the client draws the same: site_props.gd RADIUS)
    bool take_turns = false;      // world events and the nations' pacts alternate, one nation a turn (the server sets it);
                                  // off, the oracle offers each seat pacts on its own clock
    float gorgon_warn_s = 12.0f;  // Gorgon's gaze: warned, then `gaze_s` of the eye shutting, stirring and opening
    float gaze_s = 64.0f;
    float eye_shut_s = 7.0f;
    float eye_stirs_s = 2.0f;     // the warning of each opening
    float eye_open_s = 2.5f;
    float stone_s = 20.0f;        // a unit or beast caught moving stands as stone this long, and breaks twice as easily
    float stone_hero_s = 4.0f;
    float dead_warn_s = 12.0f;   // the restless dead: their bones show where they fell, then they stand
    float dead_s = 60.0f;        // ...and hunt for this long before they crumble
    int dead_min = 16, dead_max = 40;  // how many rise, however few or many have died
    int dead_hp = 45;
    float dead_speed = 3.4f;     // slower than anyone alive: they can be outrun
    int dead_bite = 9, dead_hero_bite = 7;
    float dead_bite_s = 1.4f;
    float revel_warn_s = 10.0f;  // Dionysus' revel
    float revel_s = 45.0f;
    float revel_reach = 2.6f;    // a unit swings at whoever is this near ...
    float revel_swing_s = 1.6f;  // ... this often
    int revel_punch = 6;
    float revel_stagger = 1.2f;  // m/s of drifting about
    float fire_warn_s = 10.0f;   // the wildfire
    float fire_s = 60.0f;
    float fire_tile_s = 7.0f;    // how long a tile burns
    float fire_spread_s = 2.0f;  // every so often each flame may take each forest beside it ...
    float fire_spread_chance = 0.3f;
    float fire_spark_s = 6.0f;   // ... and a spark lands near somebody of every side
    int fire_max = 90;           // tiles alight at once
    int fire_dps = 6;
    float winter_warn_s = 12.0f;  // Boreas' winter
    float winter_s = 60.0f;
    float warm_building_m = 20.0f, warm_shrine_m = 14.0f;
    int cold_dps = 2;
    int cold_hero_dps = 1;       // he has 100: the whole winter in the open leaves him standing
    int cold_hero_pct = 70;      // the Spartan's pace in the cold
    int walls_arms = 6;          // Athens: Arms carried to the far shrine, and the walls rise
    float walls_arms_per_s = 0.5f;
    int walls_radius = 5;        // tiles from the middle of the city to the wall
    int toll_silver = 100;       // Corinth: silver handed over, and their hired blades cheat death
    float toll_silver_per_s = 6.0f;
    float sisyphus_s = 20.0f;
    int hide_pelts = 6;          // Sparta: pelts laid at the far shrine, and thrown things barely hurt him
    float hide_pelts_per_s = 0.6f;
    int hide_pct = 33;
    float tail_s = 10.0f;         // nothing starts or runs in the match's last seconds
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
    float vein_s = 50.0f;
    float vein_dig_s = 12.0f;     // held this long, a bar of adamantium comes up
    float storm_s = 40.0f;
    float downpour_s = 40.0f;
    int downpour_pct = 60;        // walking speed of troops and beasts
    float springs_s = 40.0f;
    int springs_hp_per_s = 8;
    float market_s = 45.0f;
    int market_pct = 200;         // what a sale at the port pays
    float harvest_s = 50.0f;
    float harvest_reap_s = 3.0f;  // held this long, one reaping
    int harvest_hands = 4;        // a city's units that count towards a reaping
    int harvest_drachma = 12;     // what a reaping is worth to the Spartan
    float moon_s = 50.0f;
    int moon_bite_pct = 150;
    int moon_bounty_pct = 200;
    float ares_s = 50.0f;
    float ares_hold_s = 6.0f;     // held this long, one Kleos
    float ring_fight_devotion = 1.0f;  // Devotion a second to the Gods while two sides fight over a ring
    float favor_s = 40.0f;
    int favor_pct = 50;           // a god power's price
    float tremors_s = 36.0f;
    int tremors = 3;
    float tremor_warn_s = 6.0f;   // the ground is marked this long before each quake
    float flood_warn_s = 20.0f;   // the rivers' course is marked this long before they break out
    int river_width = 2;          // tiles: too wide to jump
    int ford_every = 13;          // tiles of river between one ford and the next
    int ford_width = 2;
    float circe_warn_s = 10.0f;    // time to gather or scatter before the change
    float pigs_s = 50.0f;          // how long it lasts (the client shares this: circe.gd PIGS_S)
    float pig_speed = 5.5f;        // every unit's pace as a pig, m/s
    int pig_hero_pct = 60;         // the Spartan's pace as a pig
    float feast_speed = 4.6f;      // a feeding monster after a pig ...
    float feast_hero_speed = 6.4f; // ... and after the Spartan
    float feast_eat_s = 2.0f;      // it stops this long over each bite
    int feast_bite_pct = 55;       // of a unit's full health: two bites finish it
    int feast_hero_bite = 20;
    int shrine_wood = 50;          // great works: the wood the far shrine wants,
    float shrine_wood_per_s = 2.0f;  // handed over by each Worker or Trader standing there
    float sacrifice_vow_s = 3600.0f;  // the rest of the match: each of the three Brutes costs a bar, and bars are rare
    int sacrifice_brutes = 3;
    int muster_pikes = 4;          // Athens: this many Pikemen at the far shrine at once
    int muster_speed_pct = 135;    // ...and then everyone of theirs walks this fast
    int tithe_guards = 3;          // Corinth: hired blades given up for two Cyclopes
    int cyclops_hp_times = 5, cyclops_hit_times = 3;
    // Zeus' Javelins, Dragon's Teeth, Demeter's Bounty, Hermes' Monopoly: their tasks are ordinary pact tasks.
    int thunder_kills = 6;         // Sparta: beasts or monsters slain
    float thunder_radius = 6.0f;   // ...and then every javelin and arrow of his bursts this wide where it lands
    int teeth_people = 14;         // Thebes: people raised
    int teeth_room = 12;           // ...and then their fallen foes rise for them, this far past their population cap
    int bounty_cargo = 24;         // Athens: cargo delivered; then Farms and Workshops work by themselves
    int monopoly_cargo = 30;       // Corinth: cargo delivered
    int monopoly_pct = 50;         // ...and then every sale a city makes pays Corinth this much of it too
    int blood_s = 10;              // Sparta: seconds he stands at the far shrine; half his health for twice the javelin
    float work_reach = 8.0f;       // how near the site counts
    int feast_share = 3;           // they finish off at most one in this many of a seat's people, so nobody is wiped out
    float feast_from_m = 45.0f;    // how far off they appear
};

struct WorldEvent {
    uint32_t id = 0;
    WorldEventKind kind = WorldEventKind::None;
    Vec2 pos;            // where it happens (the centre of the map for the global ones)
    float left = 0, total = 1;
    bool claimed = false;  // a fallen star already taken
    int quakes = 0;        // Tremors: how many have been marked so far
    float tick = 0;        // Springs: time towards the next mending
    Faction holder = Faction::Spectator;  // a place to hold: who has it alone
    float held = 0;        // ... and for how long towards the next payout
    uint16_t won = 0;      // the sides it has paid (a bit per Faction)
};

}  // namespace gorgo::game
