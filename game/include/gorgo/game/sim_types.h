// What goes into the simulation and comes out of it: the hero's movement, commands, events and settings. Part of sim.h.
#pragma once

#include <cstdint>
#include <deque>
#include <map>
#include <optional>
#include <memory>
#include <string>
#include <vector>

#include "gorgo/game/hades.h"
#include "gorgo/game/map.h"
#include "gorgo/game/weapons.h"
#include "gorgo/game/schema.h"
#include "gorgo/game/gods.h"
#include "gorgo/game/merchants.h"
#include "gorgo/game/athens.h"
#include "gorgo/game/tannery.h"
#include "gorgo/game/objectives.h"
#include "gorgo/game/world_events.h"
#include "gorgo/game/trade.h"

namespace gorgo::game {

// ---- what players send ------------------------------------------------------

// Hero tuning that clients also need (cooldown display).
inline constexpr float kJavelinPeriod = 0.75f;
inline constexpr int kHeroBaseHp = 100;
inline constexpr float kJavelinBaseRange = 45.0f;  // metres
inline constexpr int kBashBaseDamage = 40;
inline constexpr int kJavelinBaseDamage = 33;

inline constexpr float kShieldAura = 5.0f;  // metres: nothing the Spartan throws or shoots gets through this close to a Shieldwall
inline constexpr float kBashPeriod = 2.5f;  // seconds between bashes
inline constexpr uint8_t kBtnFire = 1, kBtnJump = 2, kBtnBash = 4, kBtnPlant = 8;
// Use: on the press, enter or leave the Labyrinth at a portal within kPortalReachM (docs/labyrinth.md, "Entering").
inline constexpr uint8_t kBtnUse = 16;
inline constexpr uint8_t kBtnCry = 32;      // war cry (Q)
inline constexpr uint8_t kBtnNextWeapon = 128;  // cycle to the next weapon you own (rising edge)

// The Labyrinth is a second layer with its own tile map. A hero inside it keeps world positions shifted by
// kMazeWorldX in x, so nothing on the surface (distance checks, fog, javelin rays) ever meets it, and every system
// that moves a hero picks the right map from the position alone (hero_step_in). A power of two keeps floats exact.
inline constexpr float kMazeWorldX = 4096.0f;
inline constexpr uint32_t kMinotaurEventId = 0xFFF0;  // Event::a of the Minotaur (same as its monster id)
inline constexpr float kPortalReachM = 3.5f;
inline bool in_maze(Vec2 p) { return p.x >= kMazeWorldX * 0.5f; }  // under the ground at all
// A chilled unit or monster goes at half pace.
inline float chill_pace(float chill) { return chill > 0 ? 0.5f : 1.0f; }
inline bool in_hades(Vec2 p) { return p.x >= kMazeWorldX + float(hades::kWestEdge); }
inline bool in_labyrinth(Vec2 p) { return in_maze(p) && !in_hades(p); }
// A dead soldier of a city, waiting in Hades (hades.cpp).
struct Shade {
    uint32_t id = 0;
    uint8_t owner = 0;
    UnitKind kind = UnitKind::Runner;
    Vec2 pos, rest;       // world frame; `rest` is where it waits
    uint32_t follows = 0;  // hero id, 0 = waiting
};

// Where the way down to Hades stands on the surface.
Vec2 hades_mouth(const GameMap& map);

struct MazePortal {
    Vec2 surface;  // where the entrance stands on the surface map
    Vec2 inside;   // world position (already shifted) of the matching cell in the Labyrinth
};

struct HeroInput {
    int8_t move_x = 0;  // strafe: +127 is full right
    int8_t move_y = 0;  // forward: +127 is full forward
    uint16_t yaw = 0;   // 65536 steps to a turn
    int16_t pitch = 0;
    uint8_t buttons = 0;
    uint32_t seq = 0;
};

// The part of a Spartan hero that movement changes. Both the server and a
// client predicting its own hero advance it with hero_step(), so the two cannot
// disagree about the rules, only about the inputs they have seen.
struct HeroBody {
    Vec2 pos;
    float z = 0, vz = 0;
    float dash_left = 0;  // seconds left in a bash dash
    float bash_cd = 0;    // seconds until the next bash
    bool bash_held = false;  // the bash button was down last input: a bash starts on the press, holding keeps the shield up
};

struct HeroStep {
    Vec2 vel;
    bool bash_started = false;  // the caller applies the ram's damage
};

// Advances `body` by one input of `dt` seconds: walking, jumping, gravity, the
// bash dash and its cooldown. Pure: depends only on its arguments.
HeroStep hero_step(const GameMap& map, HeroBody& body, const HeroInput& input, float dt);
// hero_step on the map the body's position belongs to: `maze` (local coordinates, shifted by kMazeWorldX) when the
// body is in the Labyrinth and `maze` is set, the surface map otherwise.
HeroStep hero_step_in(const GameMap& surface, const GameMap* maze, HeroBody& body, const HeroInput& input, float dt);
// A position read back from a snapshot is rounded to the centimetre, which can put a hero who was sliding along a wall
// or the map's edge a hair inside it, where every further step is refused. Returns the legal spot within a centimetre
// (or `pos` itself when it is legal, or nothing near is).
Vec2 unstick_hero(const GameMap& surface, const GameMap* maze, Vec2 pos);
// The input as the hero sees it when slowed to `speed_pct` percent (the Argo pocket's turn): the move axes are
// scaled. Server and client predictor both call this, so they stay in step.
inline HeroInput with_speed(HeroInput in, int speed_pct) {
    if (speed_pct >= 100) return in;
    in.move_x = int8_t(in.move_x * speed_pct / 100);
    in.move_y = int8_t(in.move_y * speed_pct / 100);
    return in;
}

struct Command {
    enum class Type : uint8_t { Move = 1, AttackMove = 2, Stop = 3, Sow = 4, Build = 5, Buy = 6, Loot = 7, Sell = 8, Power = 9, Trade = 10, Disband = 11, Escort = 12, Stance = 13, Rally = 14, Hold = 15, Defend = 16 };  // Rally: a producing building in `building` and where its new units walk (on the building itself: none);  Buy: the item id in `building`; Stance: faction | stance << 8
    Type type = Type::Stop;
    std::vector<uint32_t> units;  // for Move, AttackMove, Stop
    Vec2 target;                  // metres, for Move and AttackMove; for Build, where the new tooth field goes
    uint32_t building = 0;        // for Trade: the action (merchants.h); for Sow: the tooth field
    UnitKind kind = UnitKind::Runner;  // for Sow
};

// What a seat holds toward another faction (docs/features/relations.md). Enemy: its fighters and towers attack on
// sight, and trade between them is shut. Neutral: they hold fire, and turn Enemy when hit. Friendly: never attacked.
enum class Stance : uint8_t { Neutral = 0, Friendly = 1, Enemy = 2 };
inline constexpr size_t kStanceSlots = 9;  // indexed by Faction
inline constexpr int kStanceByBlow = 4;    // Event::Type::Stance value bit: a hit did it (or, from a friend, warned)
inline constexpr int kHitWarded = -1;      // Event::Type::Hit value: the Palladium turned it aside (no harm done)
inline constexpr int kHitGuarded = -2;     // ... a tower guards it: thrown from too far off (no harm done)

enum class CommandResult : uint8_t {
    Ok,
    NotAllowed,    // the player is not the right faction, or does not own what it named
    Invalid,       // malformed, or names nothing that exists
    CannotAfford,
    QueueFull,
    MatchNotRunning,
    PopulationCap,  // Sow refused: live plus queued units are at the cap (Sim::population_cap())
    Locked,         // not available yet: a unit still locked in the build-up, or a loot before the loot season
    OutOfReach,     // Buy or Loot: nobody of yours is at the shop
    ShopClosed,     // the shop is shut after a loot, or has nothing to take
    OnCooldown,     // a god power that is still resting
};

// ---- what the sim reports ------------------------------------------------------

struct Event {
    enum class Type : uint8_t {
        Fire,             // a hero threw a javelin: pos, dir, value = distance travelled
        Hit,              // something was hit: a = victim id, value = damage
        Kill,             // a = victim id, b = killer player (255 if none), value = victim kind
        StandardPlanted,  // a = building id, pos
        StandardLost,     // a = building id, pos, b = whose it was, value = the Faction that took it
        HeroDied,         // a = hero id, b = player
        HeroRespawned,    // a = hero id, b = player
        UnitSown,         // a = unit id, pos
        MatchOver,        // value = winning Faction (0 for a draw)
        MineChanged,      // a = node id, b = new owner Faction (0 = nobody), pos
        ShrineTaken,      // a = shrine id, b = player, value = Drachma paid
        Bought,           // a = item id (trade.h Item), b = player, value = new level
        PortSale,         // a = trader unit id, value = Bronze paid (pos = the port)
        GoodsSold,        // a = buyer (0 shop, else Trader id), b = player, value = Drachma paid
        ShopLooted,       // b = player, value = Drachma taken
        WarCry,           // a hero shouted: pos, value = units stunned
        GodPower,         // a = Power id, b = the Gods' player, pos = where (targeted powers), value = units hit or beasts summoned
        ObjectiveDone,    // a beast was slain, the relic handed on at the Exchange or the riddle solved: a = its id, b = player, value = Drachma paid
        ProjLaunch,       // a projectile left a hero: a = projectile id, b = weapon code, pos, dir = flat direction, value = pitch (0.1 deg + 900) << 16 | speed (dm/s)
        ProjLand,         // it stopped: a = projectile id, b = what (0 ground, 1 terrain, 2 unit, 3 blocked by a shield, 4 building, 5 beast), pos, value = height in cm
        Swing,            // a melee weapon swung: a = hero id, b = weapon code, pos, dir, value = reach in cm
        WorldEvent,       // a = WorldEventKind, pos, value = 1 began (b = seconds it lasts), 2 ended, 3 claimed (b = Faction that took it)
        Doctrine,         // a = doctrine id (1..5), b = the Theban player, value = 1 taken up, 0 ran out, 2 broken by a war cry
        GrainDelivered,   // a = trader unit id, b = the Athenian player, value = Grain put into the Workshop
        GrainSold,        // a = farm id, b = the Athenian player, value = Bronze a caravan paid for Grain
        ArmsBought,       // a = workshop id, b = the buying player, value = Bronze paid
        Raided,           // a = trader unit id, b = its owner, value = cargo lost, dir.x = the killer's Faction (0: nobody's)
        PeltsSold,        // a = how many, b = the buying Faction, value = Drachma the Spartan was paid
        Tanned,           // a = tannery id, b = its owner, value = gear now worked (1..max)
        AdamantSold,      // a = bars, b = the buying Faction, value = Drachma the Spartan was paid
        DoctrineResult,   // a doctrine ran out: a = its id, b = the Theban player, value = what it did (Phalanx: damage turned
                          // aside; Sappers: extra damage to Standards; Hounds: mines still raided; Hecatomb: seconds of
                          // curse lifted; Smugglers: 0)
        ArmsPolicy,       // Athens changed its mind: a = the ArmsPolicy, b = the Athenian player, value = the price (0: refused)
        KleosGoal,        // Thebes scored for growing: a = a UnitKind, or 100 + a BuildingKind, b = the Theban player, value = halves of a Kleos
        TimberSold,       // a = sawmill id, b = the Theban player, value = Bronze Athens paid
        RationsIn,        // a = tooth field id, b = the Theban player, value = seconds the army is now fed for
        Pact,             // a = PactKind, b = what happened (kPactOffered.. in athens.h), value = how much is owed
        Festival,         // at the port: a = 1 opened (value = seconds), 2 over (value = loads brought)
        Stance,           // a seat's view of a faction changed: a = that seat's Faction, b = the other, value = the Stance (| kStanceByBlow)
        CartSeized,       // Thebes took an Athenian cart\'s load: a = trader unit id, b = the Theban player, value = how much it carried
        HarbourFee,       // Corinth changed its cut of the cities\' port sales: value = percent
        GuardHired,       // a city hired a Merchant guard: a = the guard's unit id, b = the city's player, value = what it paid
        ImportLanded,     // a Merchant ship brought goods: a = the Import, b = the city's player, value = how much
        Adamant,          // raw ore: a = an OreStep, b = a player, value = who shares the bar (a Faction) or the price
        Offering,         // a city made an offering at Delphi: b = the city's player, value = the Kleos it earned
        Voyage,           // the Argo's star: a = 1 it rose, 2 the Argo took it, 3 it was lost; b = the Faction it sails for, pos, value = Kleos
        Loan,             // Corinth's loans (docs/features/loans.md): a = a LoanStep, b = the city's player, value = Silver
        ShrineBlessing,   // a shrine's god blesses a side: a = shrine id, b = player, value = the Favour
        FireSpoils,       // a = watch-fire id, b = who put it out, value = what it got (seconds of brand, Kleos or Silver)
        RiddleAnswered,   // the stones: a = the last stone, b = who solved them, value = the RiddleAnswer
        SceneryFound,     // an old building gave something: a = site id, b = player, value = scenery_value(kind, what)
    };
    Type type = Type::Fire;
    uint32_t a = 0, b = 0;
    Vec2 pos, dir;
    int value = 0;
};

// Event::Type::Adamant, field a: b is Thebes for Dug, the bringer's owner for Delivered and Lost, the sharer for Refined,
// the Merchants for Ordered, Landed and Sold.
enum OreStep : uint32_t { kOreDug = 1, kOreDelivered = 2, kOreRefined = 3, kOreLost = 4, kOreOrdered = 5, kOreLanded = 6, kOreSold = 7,
    // The sacred fire (value: seconds it has left, or the Faction concerned).
    kFireOrdered = 8, kFireLanded = 9, kFireTaken = 10, kFireOut = 11, kFireLost = 12, kFireSmelted = 13, kBarHome = 14, kBarRobbed = 15, kFireLit = 16, kFireAsked = 17 };

// ---- the world ------------------------------------------------------------------

// The Spartan's own actions beyond the javelin and the bash. Guesses for the playtest to move.
struct AbilityConfig {
    float cry_cooldown_s = 25.0f;
    float cry_radius = 14.0f;       // metres: Theban units this close are stunned
    float cry_stun_s = 2.5f;
    // Theban troops (UnitStats holds hp, speed and the rest): the drummer's aura.
    float drum_radius = 12.0f;
    int drum_speed_pct = 20;
    int drum_damage_pct = 25;
};

// The tiered Theban economy (docs/prototype.md, "Wood and blueprints"). Off by default so the old rules keep their tests;
// the server turns it on (--classic-economy turns it off again). Every number is a guess.
struct EconomyConfig {
    int scarce_pop_cap = 40;        // scarce: a city stays small, so each person (and each bar of adamantium) counts
    int scarce_elite_room = 6;      // scarce: troops that cost adamantium may stand this far above the cap
    float scarce_hero_regen = 2.0f; // scarce: a Spartan who gets clear heals this much a second
    bool tiered = false;
    int start_wood = 60;
    float base_bronze = 0.5f;          // the flat trickle (2/s in the classic economy): gold now comes from workers at mines
    float wood_per_worker = 1.5f;      // per worker at a Sawmill, per second
    int workers_per_sawmill = 3;
    float sawmill_radius = 7.0f;
    int max_sawmills = 2, max_barracks = 2, max_pits = 2;
    int field_wood = 30;               // a tooth field (Runners, Workers, Traders) costs Bronze and wood
    int sawmill_bronze = 80;           // no wood: it is how you get wood
    int barracks_bronze = 70, barracks_wood = 60;   // Shieldwalls and Slingers; needs the Barracks blueprint from the shop
    int pit_bronze = 90, pit_wood = 80;             // Brutes and Drummers; needs the Pit blueprint
    int forge_bronze = 90, forge_wood = 70;         // the cracked forge: sacred fire and raw ore (scarce economy only)
    // A house: room for `house_room` more people, for a bar of adamantium and this. `max_houses` keeps a match of big
    // armies light enough to run and draw.
    int house_bronze = 80, house_wood = 60, house_room = 5, max_houses = 12;
    int library_bronze = 80, library_wood = 60;     // Thebes' Library, where doctrines are taken (needed in the scarce economy)
    int tower_bronze = 120, tower_wood = 60;        // a tower Thebes raise themselves: these and a bar of adamantium (guesses)
    float bronze_per_worker = 1.5f;    // per worker at an owned mine, per second
    // The scarce economy (the server's default, docs/features/scarce-economy.md): tiny prices, slow gathering,
    // two or three starting units, no blueprints. Sim applies it over this whole config (apply_scarce).
    bool scarce = false;
};

// The village towers, which shoot at the Spartan.
struct TowerConfig {
    int hp = 600;                  // a hero has to bring it down with javelins
    float range = 42.0f;           // metres; needs a clear line to the hero
    float guard_m = 30.0f;         // a hero's throw harms what a tower guards only from this near it (towers_guard)
    float period = 0.9f;           // seconds between shots
    float quicken = 0.85f;         // each bolt at a hero makes the next one come sooner by this much,
    float period_min = 0.35f;      // down to this
    float jitter = 0.2f;           // and no two waits at a hero are the same: this share more or less
    int heat_max = 8;              // out of its sight it cools by one of these every fifth of a second
    int damage = 40;               // a hero has 100 hp: three shots, about 2 seconds, and he is dead
    int damage_early = 100;        // in the build-up window a single bolt kills a unit
    int damage_early_hero = 60;    // ... but not the Spartan: it takes two, and no bolt ever takes him from full health
    float early_seconds = 240.0f;
};

struct SimConfig {
    bool neutral_start = false;  // false (tests): cities and Merchants begin as the Spartan's enemies; the server starts everyone neutral
    double tick_hz = 60.0;
    float maze_rest_s = 90.0f;  // after leaving the Labyrinth, a hero's gates stay barred this long (the Gods still cast down)
    float match_seconds = 600.0f;
    int kleos_goal = 180;
    bool kleos_log = false;  // keep a row for every Kleos point (kleos_log.h)
    int start_bronze = 100;
    TradeConfig trade;
    SceneryConfig scenery;
    uint32_t weapon_seed = 0;  // the match seed: picks the three weapons the shop sells
    ObjectiveConfig objectives;
    WorldEventConfig world_events;
    AbilityConfig abilities;
    GodConfig gods;
    MerchantConfig merchants;
    AthensConfig athens;
    PactConfig pact;
    LoanConfig loan;
    DoctrineConfig doctrine;
    StratagemConfig stratagem;
    TanneryConfig tannery;
    AdamantConfig adamant;
    EconomyConfig economy;
    TowerConfig tower;
};

// The next number from a seeded stream (splitmix64).
uint64_t splitmix64(uint64_t& state);

// Rewrites every price and income that touches the two cities' purses when economy.scarce is set.
void apply_scarce(SimConfig& c);

struct UnitPrice {
    int silver = 0, wood = 0, adamant = 0;  // (silver is the `bronze` purse)
};

struct UnitStats {
    int hp;
    float speed;    // metres per second
    float radius;
    int damage;
    float period;   // seconds between attacks
    float reach;    // how close the edges must be to attack
    int cost;       // Bronze
    float sow_time; // seconds to raise
    int kleos;      // what the Spartan earns for killing one
};
const UnitStats& stats_of(UnitKind kind);
inline constexpr float kGiantRadius = 1.2f, kGiantHeight = 4.4f;  // one grown into a Cyclops, as drawn (beast_radius)

}  // namespace gorgo::game
