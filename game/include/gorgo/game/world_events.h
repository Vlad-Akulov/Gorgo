// World events: neutral happenings the map throws at everybody. Each match shuffles all of them into its own order and
// spreads them over the match; a kind comes once, twice at the very most. Each is announced to every seat (a banner with a countdown, a marker where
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
    // (4, 7, 9 and 11 were places to hold for a reward. They are gone; the numbers stay unused.)
    SeaStorm = 5,    // a storm: the port is shut, nothing sells there
    Downpour = 6,    // heavy rain: troops and beasts wade, the Spartan does not
    MarketDay = 8,   // a fair at the port: sales there pay double
    BloodMoon = 10,  // beasts bite harder and pay a bigger bounty
    OlympusFavor = 12,  // god powers cost half (only drawn when somebody plays the Gods)
    Tremors = 13,    // the earth shakes at contested places, each quake marked on the ground before it hits
    // Disasters (docs/features/disasters.md): they change the match, and at least every other event is one.
    PoseidonWrath = 14,  // rivers break out across the whole map and stay
    CirceDraught = 15,   // everyone above ground is a pig for a while, and monsters come to feed
    GorgonGaze = 16,     // her eye opens every few seconds: whatever moves then turns to stone
    RestlessDead = 17,   // everyone who has died in the match stands up where they fell and hunts the living
    DionysusRevel = 18,  // drunk: everyone staggers and swings at whoever is beside them, friend or foe
    Wildfire = 19,       // the forests burn: the fire spreads, and what burns is bare ground for the rest of the match
    BoreasWinter = 20,   // a bitter cold: whoever stands still away from buildings, shrines and hearths freezes
    ApolloPlague = 21,   // a sickness that only another faction's hearth cures, and only if they hold you a friend
    OlympicTruce = 22,   // weapons hang and trade pays double: break the oath at a price
    // Boons and chases (docs/features/world-events.md): none of them hurts anyone.
    HypnosSleep = 23,    // the towers sleep: no bolt leaves one
    WingedSandals = 24,  // troops and beasts run
    Forge = 25,          // every unit is raised for half its silver and wood
    MidasGold = 26,      // heaps of gold fall near everyone's people: walk over one to take it
    GoldenHind = 27,     // Artemis' golden deer runs loose: whoever brings it down takes adamantium
    PandoraJar = 28,     // break it for silver, and a swarm falls on whoever leads among the others
    BronzeBull = 29,     // Ares' bull charges whoever struck it last, through anything on the way
    GoldenFleece = 30,   // carry it long enough and it is yours; whoever carries it drops it when they fall
    Thunderbolt = 31,    // whoever carries it looses it on the nearest foe
    ErisApple = 32,      // whoever takes it sets two other sides against each other
};
inline constexpr int kWorldEventKinds = 32;

inline bool world_event_is_disaster(WorldEventKind k) { return int(k) >= int(WorldEventKind::PoseidonWrath) && int(k) <= int(WorldEventKind::OlympicTruce); }

// A number in the enum that no event has.
inline bool world_event_retired(WorldEventKind k) { return int(k) == 4 || int(k) == 7 || int(k) == 9 || int(k) == 11; }

struct WorldEventConfig {
    bool enabled = true;
    float first_s = 50.0f;        // the earliest start of the first one
    int count_min = 99;           // how many kinds a match draws into its deck: all there are, unless a test wants fewer
    int count_max = 99;
    int max_each = 2;             // no kind comes more often than this in one match
    float spacing_s = 150.0f;     // about how often one starts, so that there is quiet between them
    bool take_turns = false;      // the nations are offered their pacts and great works one at a time (the server sets it),
    float turn_s = 80.0f;         // this far apart, on their own clock: fewer events do not mean fewer tasks
    float gorgon_warn_s = 12.0f;  // Gorgon's gaze: warned, then `gaze_s` of the eye shutting, stirring and opening
    float gaze_s = 64.0f;
    float eye_shut_s = 7.0f;
    float eye_stirs_s = 4.0f;     // the warning of each opening: half open, time enough to stop
    float eye_open_s = 2.5f;
    float stone_s = 20.0f;        // a unit or beast caught moving stands as stone this long, and breaks twice as easily
    float stone_hero_s = 10.0f;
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
    int fire_starts = 5;         // woods alight when it breaks out
    float fire_spark_s = 6.0f;   // ... and a spark lands near somebody of every side
    int fire_max = 90;           // tiles alight at once
    int fire_dps = 6;
    float winter_warn_s = 12.0f;  // Boreas' winter
    float winter_s = 60.0f;
    float warm_building_m = 20.0f, warm_shrine_m = 14.0f;
    int cold_dps = 2;
    float plague_warn_s = 10.0f;  // Apollo's plague
    float plague_s = 70.0f;
    int plague_one_in = 3;        // of each side's people, and every Spartan
    int plague_dps = 2, plague_hero_dps = 1;
    float cure_reach = 14.0f;     // metres from a friendly stranger's building
    int cure_kleos = 1, cure_hero_kleos = 5;  // the host's reward
    float truce_warn_s = 10.0f;   // the Olympic truce
    float truce_s = 60.0f;
    int truce_sale_pct = 200;     // sales at the port and the posts
    int oath_kleos = 20;          // the breaker pays this to the first it strikes
    int truce_kept_kleos = 15;    // at the end, to each side that kept it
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
    float sleep_s = 45.0f;       // Hypnos' sleep
    float sandals_s = 45.0f;     // Hermes' sandals
    int sandals_pct = 135;       // walking speed of troops and beasts
    float forge_s = 45.0f;       // Hephaestus' forge
    int forge_pct = 50;          // of a unit's silver and wood
    float gold_s = 75.0f;        // Midas' gold
    float gold_every_s = 3.0f;   // one heap for each side this often
    int gold_max = 36;           // heaps lying at once
    float gold_reach = 2.0f;
    int gold_drachma = 12, gold_silver = 8;  // what a heap is worth to the Spartan, and to a side with silver
    float hind_s = 100.0f;        // Artemis' golden deer
    int hind_hp = 160;
    float hind_speed = 7.0f;     // the Spartan outruns it (12), a troop does not
    float hind_run_s = 5.0f, hind_graze_s = 3.0f;
    int hind_kleos = 5;
    float jar_s = 100.0f;         // Pandora's jar
    int jar_hp = 250, jar_silver = 60, jar_kleos = 3, jar_swarm = 5;
    float swarm_s = 30.0f;
    float bull_s = 100.0f;        // Ares' bronze bull
    int bull_hp = 500, bull_kleos = 8;
    float bull_speed = 7.5f, bull_reach = 2.2f;
    int bull_damage = 30, bull_hero_damage = 15, bull_building_damage = 25;
    float fleece_s = 110.0f;      // the Golden Fleece: carried this long by one side, all told
    float fleece_hold_s = 30.0f;
    int fleece_kleos = 10, fleece_silver = 60;
    float treasure_reach = 2.0f;
    float bolt_s = 100.0f;        // Zeus' thunderbolt
    float bolt_charge_s = 5.0f, bolt_reach = 40.0f;
    float apple_s = 100.0f;       // Eris' apple
    float strife_s = 30.0f;
    float tail_s = 10.0f;         // nothing starts or runs in the match's last seconds
    float wolves_s = 80.0f;
    int wolves = 3;
    float star_s = 60.0f;
    float star_radius = 7.0f;
    int star_drachma = 30;        // to a hero who gets there first, with a bar of adamantium (worth 40 more over the counter)
    int star_kleos = 2;
    int star_bronze = 40;         // to a city, with a bar, when three or more of its units hold the crater and no hero does
    int star_units = 3;
    float festival_s = 50.0f;
    int festival_pct = 200;       // shrine pay
    float storm_s = 40.0f;
    float downpour_s = 40.0f;
    int downpour_pct = 80;        // walking speed of troops and beasts
    float market_s = 45.0f;
    int market_pct = 200;         // what a sale at the port pays
    float moon_s = 50.0f;
    int moon_bite_pct = 150;
    int moon_bounty_pct = 200;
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
    float pigs_s = 20.0f;          // how long it lasts (the client shares this: circe.gd PIGS_S)
    float pig_speed = 3.5f;        // every unit's pace as a pig, m/s
    int pig_hero_pct = 40;         // the Spartan's pace as a pig
    float feast_speed = 5.0f;      // a feeding monster after a pig ...
    float feast_hero_speed = 6.0f; // ... and after the Spartan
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
    // Quests (quests.cpp). All numbers are unplayed guesses.
    float quest_vow_s = 600.0f;                  // long roads: ten minutes
    int raid_stops = 3, necklace_legs = 2, torch_legs = 4, lap_legs = 3, league_places = 3, lyre_drums = 3, quarry = 1;
    float boar_might = 9.0f, chimera_might = 7.0f;  // times an ordinary one's health
    float quarry_size = 1.6f;
    int hunter_heal = 15;                        // health for each thing he kills
    float harmonia_s = 90.0f;                    // seconds between her bars of adamantium
    int amphion_pct = 50;                        // of a blow, what a Theban building takes
    float tribute_s = 10.0f;                     // Athens' League: this often
    int tribute_silver = 10;                     // ... this much
    int pegasus_pct = 150;                       // hired blades' pace
    int crown_pct = 33;                          // of a blow, what a Corinthian chariot takes
    float work_reach = 8.0f;       // how near the site counts
    int feast_share = 5;           // they finish off at most one in this many of a seat's people, so nobody is wiped out
    float feast_from_m = 20.0f;    // how far off they appear
};

struct WorldEvent {
    uint32_t id = 0;
    WorldEventKind kind = WorldEventKind::None;
    Vec2 pos;            // where it happens (the centre of the map for the global ones)
    float left = 0, total = 1;
    bool claimed = false;  // a fallen star already taken
    int quakes = 0;        // Tremors: how many have been marked so far
    uint16_t won = 0;      // the sides it has paid (a bit per Faction)
};

}  // namespace gorgo::game
