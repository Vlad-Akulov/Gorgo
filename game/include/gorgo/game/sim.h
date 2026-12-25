// The authoritative game simulation: the shared world, with no networking in it.
//
// Every seat acts on these same objects: the Spartan's javelins damage the
// units the cities command, and the cities' fighters take his Standard by
// holding the ground round it. Everything here is deterministic given the same inputs and
// map, which makes it testable without any network.
//
// Units: metres and seconds, positions from the map's top-left corner. Angles
// are radians; yaw 0 faces +x, and a positive yaw turns toward +y (clockwise
// on a map drawn with y down).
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
    enum class Type : uint8_t { Move = 1, AttackMove = 2, Stop = 3, Sow = 4, Build = 5, Buy = 6, Loot = 7, Sell = 8, Power = 9, Trade = 10, Disband = 11, Escort = 12, Stance = 13, Rally = 14 };  // Rally: a producing building in `building` and where its new units walk (on the building itself: none);  Buy: the item id in `building`; Stance: faction | stance << 8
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
        StandardLost,     // a = building id, pos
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
        Festival,         // at the port: a = 1 opened (value = seconds), 2 over (value = Grain brought)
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

// A hold on a spot (a shrine, a mine, a fire, a Standard, the relic) slips back at half speed once nobody is holding it.
inline float drained(float held, float dt) { return std::max(0.0f, held - 0.5f * dt); }

struct Unit {
    uint32_t id = 0;
    UnitKind kind = UnitKind::Runner;
    uint8_t owner = 0;
    Vec2 pos;
    float heading = 0;
    int hp = 0;
    enum class Order : uint8_t { Idle = 0, Move = 1, AttackMove = 2, Attack = 3 } order = Order::Idle;
    Vec2 goal;                 // where a Move or AttackMove is going
    std::vector<Vec2> path;
    size_t path_index = 0;
    float repath_in = 0;
    float stall = 0;           // seconds spent unable to make progress toward a Move/AttackMove goal
    float stall_clock = 0;     // progress is checked in windows: time since this window began
    Vec2 stall_ref;            // where the unit was when this window began
    uint32_t target = 0;       // while attacking
    uint32_t ordered = 0;      // the enemy the player pointed at: followed past the leash while it can be seen (post: where it was)
    bool resume_attack_move = false;  // go back to the AttackMove in `goal` when the target is gone
    bool hunting = false;      // went for a monster unasked: only so far from `post`, the spot it left
    Vec2 post;
    float spurn = 0;           // seconds left ignoring monsters, after giving up on one
    float cooldown = 0;
    float hurt = 0;
    float stun = 0;            // seconds left stunned by a war cry: no moving, no attacking
    float stone = 0;           // seconds left as stone (Gorgon's gaze)
    bool sick = false;         // Apollo's plague
    bool giant = false;        // one of Corinth's Cyclopes
    bool sown = false;         // came up from Dragon's Teeth: paid nothing for
    float swing = 0;           // drunk: seconds to its next blow at a neighbour
    bool braced = false;       // told to stop while her eye stirred: holds still, then carries on with its order
    float burn = 0, burn_acc = 0;  // seconds of burning left, and damage not yet dealt
    uint8_t burn_owner = 0;
    float chill = 0;           // seconds left slowed to half speed
    float shield_broken = 0;   // shieldwall: seconds left with the shield knocked aside by a bash
    // The rush at the Spartan (rush.cpp): a Runner leaps, a Brute charges.
    float rush_cd = 0;         // until it may try again
    float windup = 0;          // gathering itself: the moment to step aside, raise the shield or shoot
    float rush_left = 0;       // seconds of the rush still to run
    Vec2 rush_dir;             // fixed when it sets off
    Vec2 seen;                 // where it was a moment ago: where a player still sees it, so a shot there counts
    bool moving = false;
    int cargo = 0;             // goods a Trader carries
    int timber = 0;            // Theban wood an Athenian Trader carries
    bool grain = false;        // a Theban Trader's cargo is Athenian Grain (it can be eaten)
    float toll_rest = 0;       // Trader: seconds before a Standard can take another toll of it
    uint32_t escort = 0;       // the Trader this unit walks with
    bool ore = false;          // a Trader carrying a raw adamantium ore (lost if it dies)
    bool turned_away = false;  // Corinth's caravan waiting out the Megarian Decree (counted once)
    int bar = 0;         // Corinth's finished bars it carries home: heavy, and whoever cuts it down takes them
    float fire = 0;      // the sacred fire it carries: seconds it will burn once in a forge (0: none); it does not burn on the road
    uint32_t job = 0;          // the mine or building a Worker was ordered to work at or to raise
    std::vector<uint32_t> next_jobs;  // queued with Shift while raising a building, taken up one by one as each is done
    uint32_t route[2] = {0, 0};  // a city Trader's ordered route: place ids (Sim::place_kind); 0 = none
    uint8_t kinds[2] = {0, 0};   // ... and what each was, so another can be found if it goes
    uint8_t leg = 0;             // the end it is bound for
    uint8_t blocked = 0;         // walks toward it that got no nearer
    float tried = 0;             // how far off it was at the last one
    uint32_t road_from = 0;      // the end of a paying road it was last at
    uint32_t from = 0;           // where the cargo was bought
    float lost = 0;            // in the Labyrinth: seconds without orders (then it looks for the way out)
    float maul = 0;            // the Minotaur's harm not yet dealt
    bool empty_handed() const { return cargo == 0 && timber == 0 && !ore && !bar && fire <= 0; }  // a cart free for a new job
};

// A thrown weapon in flight: it has a position in the air, falls, and hits what it meets.
struct Projectile {
    uint32_t id = 0;
    uint8_t owner = 0;
    WeaponDef weapon;
    Vec2 pos, vel;        // metres, m/s along the ground
    float z = 0, vz = 0;  // height and vertical speed
    int damage = 0;
    int hero_damage = 0;    // ... what it does to the Spartan instead, when that is less (a tower's bolt)
    float from_ground = 0;  // height of the ground it was thrown from: a throw down from a hill hits harder
    bool at_hero = false;   // an enemy's stone or bolt: hits only the Spartan
    uint8_t shot = 0;       // ... and which (kStoneCode, kBoltCode)
    int kleos_pct = 100;    // of the hero-kill reward, for an at_hero shot
    bool armored = true;    // the hero's armour counts against it
    Vec2 from;              // where an enemy threw it: a well-timed shield sends it back there
    float age = 0;
    int pierced = 0;      // targets already passed through (Piercing)
    std::vector<uint32_t> passed;
};

struct Hero {
    bool freezing = false;     // out in Boreas' cold
    float stone = 0;           // seconds left as stone (Gorgon's gaze)
    bool sick = false;         // Apollo's plague
    uint32_t id = 0;
    uint8_t owner = 0;
    Vec2 pos, vel;
    float z = 0, vz = 0;
    float yaw = 0, pitch = 0;
    int hp = 0;
    int rage = 0;
    bool alive = true;
    int speed_pct = 100;  // movement axes are scaled by this (the Argo pocket's turn slows heroes inside it)
    float respawn_in = 0;
    uint8_t spawn_choice = 0;  // while fallen: the SpawnPlace picked, 0 = none
    float shield = 0;  // seconds of respawn protection left: cannot be hurt, units ignore the hero
    float guard_for = 0;  // seconds since the bash button went down, while it stays down
    int deaths = 0;    // this match, for the diminishing reward
    float relic_acc = 0;  // the relic's healing not yet given
    float javelin_cd = 0, bash_cd = 0, dash_left = 0, plant_cd = 0, hurt = 0;
    float cry_cd = 0;  // the war cry's cooldown, seconds
    uint8_t weapon = 0;               // in hand: 0 = javelin, else the WeaponBase of a bought weapon (Player::arsenal)
    bool next_weapon_was_down = false;
    bool bash_held = false;  // see HeroBody
    bool guarding = false;   // shield up: stops shots from the front and halves blows
    float draw = 0;          // seconds the bow has been drawn (the arrow goes when fire is let go)
    int combo = 0;           // sword cuts landed in quick succession
    float combo_left = 0;    // seconds the next cut has to keep the run going
    float since_hurt = 99.0f, regen_acc = 0;  // seconds since the last damage taken; health regained but not yet whole
    HeroInput input;           // the last input applied (held for buttons when none is waiting)
    std::deque<HeroInput> inputs;  // received, not yet applied: one is applied per tick
    uint32_t applied_seq = 0;  // seq of the last input applied to movement
    bool plant_was_down = false;
    bool use_was_down = false;
    bool was_below = false;
    float below_cd = 0;  // seconds until a gate lets him down again
};

struct Building {
    uint32_t id = 0;
    BuildingKind kind = BuildingKind::Standard;
    float held = 0;  // Standard: seconds a foe has held its ground (hp shows what is left)
    uint32_t row = 0;  // Standard: its objective row's id, which every seat is sent
    int paid = 0;      // Standard: payouts made
    Faction faction = Faction::None;
    uint8_t owner = 0;
    Vec2 pos;
    int hp = 0;
    float hurt = 0;
    std::deque<UnitKind> queue;  // tooth field
    float sow_left = 0;
    float kleos_in = 5.0f;       // standard: time until it next earns Kleos
    int heat = 0;                // tower: how fast it has worked itself up to shoot at a hero it keeps seeing
    float build_left = 0;        // tooth field: seconds until it can sow (a new one is raised, not bought finished)
    int stock = 0;               // Athens: Grain on a Farm, Arms in a Workshop
    int input = 0;               // Athens: Grain a Workshop is waiting to work
    int timber = 0;              // Athens: Theban wood a Workshop holds; each batch it uses gives two Arms
    float prod = 0;              // Athens: seconds of work toward the next Grain / Arm
    int ore_thebes = 0, ore_merchants = 0;  // Craftsman: raw ore waiting, by who shares the bar it makes; Forge: ore stored (ore_thebes)
    float fire = 0;                         // Forge: seconds the sacred fire still burns in it
    int bars_merchants = 0;                 // Forge: Corinth's share of what was smelted, waiting for a caravan
    bool rallies = false;         // its new units are ordered to `rally` as they come out
    Vec2 rally;
};

struct Node {
    uint32_t id = 0;
    Vec2 pos;
    Faction side = Faction::None;  // whose half it is in; Theban-side mines start owned by Thebes
    Faction owner = Faction::None; // who is harvesting it now: Thebes, or nobody
    float capture = 0;             // seconds of uncontested presence toward the next change of owner
    bool ore = false;              // a raw adamantium ore dug up here, waiting for a Theban Trader
};

// Where the Spartan's next Standard is: ordered at the counter, landed at the dock, carried, or dropped where he fell.
enum class Banner : uint8_t { None = 0, Coming = 1, Waiting = 2, Carried = 3, Fallen = 4 };

// What a planted Standard holds, by where it stands (docs/features/standards.md).
enum class Claim : uint8_t { None = 0, Mine = 1, Post = 2, Town = 3 };

struct Player {
    Banner banner = Banner::None;
    Vec2 banner_at;          // where it waits or lies
    float banner_left = 0;   // Coming: seconds to the dock; Fallen: seconds before it is lost
    float banner_held = 0;   // Fallen: how long a foe has stood over it
    uint32_t banner_id = 0;  // its row id on the wire
    uint8_t index = 0;
    Faction faction = Faction::None;
    std::string name;
    bool bot = false;
    double bronze = 0;
    double wood = 0;                    // tiered economy: Sawmill workers cut it, buildings cost it
    double devotion = 0;                // the Gods' purse (gods.h)
    double spent = 0;                   // paid across the merchants' counter: earns the standing discount
    int goods = 0;                      // monster materials the Spartan carries
    int arms = 0;                       // Thebes: Arms bought from Athens (they stand in for wood)
    uint8_t doctrine = 0;               // Thebes: the active counter doctrine (1 Phalanx, 2 Sappers, 3 Hounds), 0 none
    float doctrine_left = 0, doctrine_cd = 0;
    ArmsPolicy arms_policy = ArmsPolicy::Fair;  // Athens: what it asks of Thebes for an Arm
    float arms_policy_cd = 0;
    float offering_cd = 0;              // a city: seconds until Delphi will take another offering
    float delve_cd = 0;                 // seconds until a Labyrinth mouth gives this side anything again
    bool market_first = false;          // Athens: Grain goes to the port, not the Workshop
    bool wants_rations = false;         // Thebes: Traders bring Athenian Grain home instead of selling it
    float fed_left = 0;                 // Thebes: seconds the army stays fed
    float ration_acc = 0;
    float porter_acc = 0;               // Athens: toward the next load of the Public Porters
    float doctrine_tally = 0;           // what the doctrine in force has achieved (Event::Type::DoctrineResult)
    float favour[kFavours] = {};        // seconds left of each god's blessing (holy.cpp)
    float mend_acc = 0;                 // Apollo's mending, in part points of health
    float brand = 0;                    // the Spartan: seconds his javelins still set alight
    int pelts = 0;                      // the Spartan: skins he carries. A city: skins waiting for its Tannery
    int gear = 0;                       // a city: pelts its Tannery has worked into gear for its spearmen (tannery.h)
    float tan = 0;                      // seconds worked on the next one
    int adamant = 0;                    // bars: carried by the Spartan, or held by a city for its heaviest troops
    std::array<Stance, kStanceSlots> toward{};  // toward each faction (relations.cpp)
    float wronged = 0;                  // seconds left of a grievance against a friend who hit it
    float struck = 0;  // Merchants: seconds the guards go on defending the counter after a Spartan struck something of theirs
    float delve = 0;                    // a bot Spartan's time spent delving at a mouth of the Labyrinth (tannery.h)
    double drachma = 0;                 // Spartan money (shrines, kills), spent at the shop
    uint8_t upgrades[kItemSlots] = {};  // levels bought, indexed by Item
    std::array<uint8_t, kWeaponBases> arsenal{};  // bought weapons, one of each kind: its WeaponEffect, 0 = not owned
    uint8_t rerolls = 0;                // how often the Spartan has had the shop's offers replaced
    bool owns(const WeaponDef& w) const { return arsenal[size_t(w.base)] == uint8_t(w.effect) && w.effect != WeaponEffect::None; }
    uint32_t hero = 0;  // Spartan players
    uint32_t entity = 0;  // id of the player's private state entity
    int standards = 0;
};


class Sim {
public:
    Sim(std::shared_ptr<const GameMap> map, const SimConfig& config = {});

    const GameMap& map() const { return *map_; }
    const SimConfig& config() const { return config_; }

    // Adds a player. Spartans get a hero; Thebans get two tooth fields and
    // Bronze. Returns the player index, or 255 if the match is full or the
    // map has no start for that faction.
    uint8_t add_player(Faction faction, const std::string& name, bool bot);
    // Turns a human's seat into a bot's (they left), or back.
    void set_bot(uint8_t player, bool bot);
    const Player* player(uint8_t index) const;
    size_t player_count() const { return players_.size(); }

    // Starts the clock. Until then the world is built but nothing moves.
    void begin_match();

    // Queues an input for the hero. Each tick applies one queued input to
    // movement (a few more when the queue has built up, so it drains), and with
    // an empty queue the hero stands still while its buttons stay held. So a
    // hero's movement depends on the sequence of inputs, never on when they
    // arrived, which is what lets the owner's client predict it exactly.
    void set_hero_input(uint8_t player, const HeroInput& input);
    CommandResult command(uint8_t player, const Command& command);
    // Hooks for the Argo pocket (game/src/pocket_server.cpp): damage from outside the sim's own rules,
    // and a movement slow for one hero. Both ignore unknown ids and return whether the hero exists.
    // `kleos_pct` scales the Kleos Thebes earns if this kills the hero (100 = a normal hero kill; monsters pass their setting).
    bool hurt_hero(uint32_t hero_id, int amount, int kleos_pct = 100);
    bool set_hero_speed_pct(uint32_t hero_id, int pct);
    // Installs the Labyrinth layer (map in local coordinates) and the portals into it. Heroes use a portal with kBtnUse.
    // The hallways moved: the same Labyrinth with other walls (portals and the Minotaur stay).
    void set_maze_map(std::shared_ptr<const GameMap> maze);
    // A beast that lives in a Labyrinth room (`at` in the shifted frame). Javelins, pay and respawn are as outside.
    uint32_t add_maze_beast(Vec2 at, uint8_t kind);
    void reset_maze_beast(uint32_t id, Vec2 at);  // whole again, in a new den
    void wake_sown(uint32_t id, Vec2 at);         // a sown Spartos rises at `at`; it takes a moment before it can leap
    void sleep_sown(uint32_t id);                 // ... and lies unseen until then
    void revive_boss();         // whole again, dead or alive (a new visit to the Labyrinth), a level up per death
    void heal_hero(uint32_t hero_id);  // back to full health
    bool heal_unit(uint32_t unit_id);  // back to full health; false if it had no wound
    // A unit below came on a treasure room: its owner is paid in silver.
    void unit_finds(uint32_t unit_id, int silver);
    uint32_t casts() const { return casts_; }  // how many groups the Gods have dropped below
    void mend_hero(uint32_t hero_id, int hp);  // a little back, up to full
    void set_maze(std::shared_ptr<const GameMap> maze, std::vector<MazePortal> portals);
    const GameMap* maze() const { return maze_.get(); }
    // Hades, the trial layer: opened after set_maze with the surface place of its mouth.
    void open_hades(Vec2 mouth);
    bool hades_open() const { return hades_ids_ != 0; }
    Vec2 hades_mouth_pos() const { return hades_mouth_; }
    uint32_t hades_ids() const { return hades_ids_; }  // the throne's row; +1 the mouth above, +2 the way up
    const std::vector<Shade>& shades() const { return shades_; }
    const std::vector<MazePortal>& maze_portals() const { return portals_; }
    // Bots cannot walk the Labyrinth: a bot Spartan standing at one of its mouths for long enough comes away with a bar
    // of adamantium (true the moment it does). Anyone may catch them there.
    bool delve_at_mouth(uint8_t player, float dt);
    // ---- relations (docs/features/relations.md); `from` and `to` are player indices
    Stance stance(uint8_t from, Faction to) const;
    bool hostile(uint8_t from, uint8_t to) const;   // `from` holds `to` an enemy: attacked on sight
    bool friendly(uint8_t from, uint8_t to) const;  // ...a friend: never attacked, never hurt
    // The Olympic truce (world_events.h): while it holds between two sides, nobody's weapons go to them on their own.
    bool truce_on() const;
    bool truce_holds(uint8_t a, uint8_t b) const;
    bool at_arms(uint8_t from, uint8_t to) const { return hostile(from, to) && !truce_holds(from, to); }  // may be attacked unbidden
    // Apollo's plague: the nearest place where `guest` would be cured (a friendly stranger's hearth), if there is one.
    bool hearth(uint8_t guest, Vec2 from, Vec2& at, uint8_t& host) const;
    bool trade_open(Faction a, Faction b) const;    // neither side holds the other an enemy
    // A city friendly to the Spartan pays him the safe-passage price for what he brings.
    bool offers_conduct(uint8_t city) const;
    CommandResult set_stance(uint8_t player, Faction to, Stance want);
    const std::vector<MazePortal>& portals() const { return portals_; }
    // Kleos from outside the sim's own rules (a reward the server grants, e.g. the Labyrinth's chamber).
    void award_kleos(Faction f, int amount) { add_kleos(f, amount); }
    // The Argo pocket is the server's, not the sim's: it reports what happens to its star here.
    void voyage(uint32_t what, Faction patron, Vec2 at, int kleos) {
        if (kleos > 0) add_kleos(patron, kleos);
        emit({Event::Type::Voyage, what, uint32_t(patron), at, {}, kleos});
    }
    // A Labyrinth vault opened by the Spartan player's hero: Drachma (Gods get their share), Kleos and monster goods.
    void pay_maze_loot(uint32_t row_id, uint8_t player, int drachma, int kleos, int goods, bool adamantium = true, bool deed = true);
    // A treasure room emptied into the hero's arms: it counts as a deed now, and is paid when it gets out.
    void maze_find(uint32_t row_id, uint8_t player);
    // Puts a hero somewhere (tests, and later mission drop-ins); clears its velocity.
    bool teleport_hero(uint32_t hero_id, Vec2 pos);
    bool teleport_unit(uint32_t unit_id, Vec2 pos);
    // A Thebes unit hurt from outside (the Argo's shots); false for an unknown id.
    bool hurt_unit(uint32_t unit_id, int amount, uint8_t attacker_player = 255);
    // Bashes since the last call: the sim applies them to its own units, and this lets the Argo pocket (which the
    // sim knows nothing about) apply the same ram to Argo units. Not replicated.
    struct BashRam {
        uint32_t hero = 0;
        Vec2 pos, dir;   // dir is a unit vector
        float reach = 0; // metres from the hero (the target's own radius is extra)
        int damage = 0;
    };
    std::vector<BashRam> take_bashes();
    // Is this unit under a friendly shield: a Shieldwall close by (or itself) whose shield a bash has not knocked aside.
    bool shielded(const Unit& u) const;

    // Advances the world by one tick (1 / tick_hz seconds).
    void tick();

    // Events since the last call.
    std::vector<Event> take_events();

    // ---- read access -------------------------------------------------------------
    const std::map<uint32_t, Unit>& units() const { return units_; }
    const std::map<uint32_t, Hero>& heroes() const { return heroes_; }
    const std::map<uint32_t, Building>& buildings() const { return buildings_; }
    const std::map<uint32_t, Node>& nodes() const { return nodes_; }
    int kleos(Faction f) const { return kleos_[size_t(f)]; }
    CommandResult deal_reply_for_tests(uint8_t player, bool accept) { return deal_reply(player, accept); }
    void give_standard_for_tests(uint8_t player) { players_[player].banner = Banner::Carried, players_[player].banner_id = new_id(); }
    void give_drachma_for_tests(uint8_t player, double n) { players_[player].drachma = n; }
    void add_kleos_for_tests(Faction f, int n) { add_kleos(f, n); }
    int kleos_from(Faction f, KleosFrom from) const { return kleos_from_[size_t(f)][size_t(from)]; }
    int events_won(Faction f) const { return events_won_[size_t(f)]; }
    uint8_t phase() const { return phase_; }
    Faction winner() const { return winner_; }
    float seconds_left() const { return seconds_left_; }
    uint64_t tick_count() const { return tick_count_; }
    uint32_t match_entity() const { return match_entity_; }
    // Hands out `n` consecutive entity ids for objects the server replicates itself (monsters); returns the first.
    uint32_t reserve_ids(uint32_t n) { uint32_t first = next_id_; next_id_ += n; return first; }
    // Bronze per second the Theban side earns right now.
    float bronze_income() const;
    float wood_income(uint8_t player) const;
    // Which buildings raise which units (tiered economy: field = Runner, Worker, Trader; Barracks = Shieldwall, Slinger;
    // Pit = Brute, Drummer; classic: every unit comes from a tooth field).
    UnitPrice price_of(UnitKind kind, bool athenian) const;
    int armour_level(uint8_t player) const;  // tannery gear on this city's spearmen
    int march_level(uint8_t player) const;
    bool can_make(const Building& b, UnitKind kind) const;
    static float build_time(BuildingKind kind);  // seconds of a Worker's work to raise one
    static bool is_spearman(UnitKind k) { return k == UnitKind::Shieldwall || k == UnitKind::Hoplite; }
    static bool takes_workers(BuildingKind k) { return k == BuildingKind::Sawmill || k == BuildingKind::Farm || k == BuildingKind::Craftsman || k == BuildingKind::Forge; }
    static bool raises_units(BuildingKind k) { return k == BuildingKind::ToothField || k == BuildingKind::Barracks || k == BuildingKind::Pit || k == BuildingKind::Workshop; }
    void tick_tannery(float dt);
    CommandResult sell_pelts(uint8_t player, Faction to);
    CommandResult sell_adamant(uint8_t player, Faction to);
    int workers_on(uint32_t job, Vec2 at, float radius) const;  // Workers tasked to it and there
    int workers_at(const Node& mine) const;
    int job_room(uint32_t job) const;  // Workers a mine, Sawmill or Farm can use; 0 for anything else
    int hands_on(uint32_t job) const;  // living Workers given this job, there or walking
    // Test hook: hurts a hero as an enemy would (respawn protection and the diminishing reward apply).
    void damage_hero_for_tests(uint32_t hero_id, int amount);
    void shoot_hero_for_tests(uint32_t hero_id, uint8_t owner, int damage) {
        const Hero& h = heroes_.at(hero_id);
        launch_at_hero(h, h.pos - Vec2{6.0f, 0.0f}, 1.5f, owner, 0, damage, 0.0f, 0, false);
    }
    void place_hero_for_tests(uint32_t hero_id, Vec2 at) { heroes_.at(hero_id).pos = at; }
    // Puts a unit on the map without going through a tooth field (tests only).
    void give_goods_for_tests(uint8_t player, int n) { if (player < players_.size()) players_[player].goods = n; }
    void place_unit_for_tests(uint32_t id, Vec2 at) { units_.at(id).pos = units_.at(id).seen = at; }
    void summon_beast_for_tests(Vec2 at) { summon_beast(at); }
    uint32_t spawn_unit_for_tests(uint8_t owner, UnitKind kind, Vec2 at) { return spawn_unit(owner, kind, at); }
    bool hit_beast_for_tests(uint32_t id, int damage, uint8_t attacker) { return hit_beast(id, damage, attacker); }
    void set_cargo_for_tests(uint32_t unit_id, int cargo) { if (auto it = units_.find(unit_id); it != units_.end()) it->second.cargo = cargo; }
    void set_grain_for_tests(uint32_t id, int n) { units_.at(id).cargo = n, units_.at(id).grain = true; }
    void give_stock_for_tests(uint32_t id, int n) { buildings_.at(id).stock = n; }
    void give_cargo_for_tests(uint32_t unit, int n) { units_.at(unit).cargo = n; }
    void add_building_for_tests(const Building& b) { buildings_[b.id] = b; }
    void give_wood_for_tests(uint8_t player, double n) { players_[player].wood = n; }
    void give_grain_to_workshop_for_tests(uint32_t id, int n) { buildings_.at(id).input = n; }
    void give_grain_to_farm_for_tests(uint32_t id, int n) { buildings_.at(id).stock = n; }
    void give_arms_for_tests(uint8_t player, int n) { if (player < players_.size()) players_[player].arms = n; }
    void give_pelts_for_tests(uint8_t player, int n) { players_[player].pelts = n; }
    void give_adamant_for_tests(uint8_t player, int n) { players_[player].adamant = n; }
    void give_kleos_for_tests(Faction f, int n) { kleos_[size_t(f)] += n; }
    void give_silver_for_tests(uint8_t player, double n) { players_[player].bronze = n; }
    void burn_unit_for_tests(uint32_t id, float seconds, uint8_t by) { if (Unit* u = find_unit(id)) u->burn = seconds, u->burn_owner = by; }
    void damage_unit_for_tests(uint32_t id, int amount, uint8_t attacker) { if (Unit* u = find_unit(id)) damage_unit(*u, amount, attacker); }
    void damage_building_for_tests(uint32_t id, int amount, uint8_t attacker) { if (auto it = buildings_.find(id); it != buildings_.end()) damage_building(it->second, amount, attacker); }
    uint32_t spawn_unit(uint8_t owner, UnitKind kind, Vec2 pos);  // puts one on the map (starting people, tests)
    // Live plus queued units of a Theban player, and the cap Sow enforces.
    size_t population(uint8_t player) const;
    size_t population_cap() const;
    // A city's way out of a dead end: a first Sawmill, or a tooth field when it has neither one nor a Worker, costs nothing.
    bool free_build(uint8_t player, BuildingKind kind) const;
    // No Worker alive and no finished tooth field to train one: a tooth field then raises itself.
    bool stranded(uint8_t player) const;
    size_t population_cap(uint8_t player) const;  // with any pact's extra room
    double dt() const { return 1.0 / config_.tick_hz; }

    // ---- seasons, shrines and the shop (trade.h, game/src/trade.cpp) ----------------
    int season() const;        // 1-based
    bool in_buildup() const;
    bool unit_unlocked(uint8_t player, UnitKind kind) const;
    int upgrade_level(uint8_t player, Item item) const;
    int hero_max_hp(uint8_t player) const;
    int javelin_damage(uint8_t player) const;
    float javelin_period(uint8_t player) const;
    float javelin_range(uint8_t player) const;
    int armor_pct(uint8_t player) const;
    float regen_per_s(uint8_t player) const;
    int bash_damage(uint8_t player) const;
    float respawn_mult(uint8_t player) const;
    uint8_t spawn_danger(uint8_t owner) const;  // bit n-1: enemies are close to SpawnPlace n
    double spartan_income(uint8_t player, int base) const;  // Drachma a Spartan earns from `base`, Merchant's eye applied
    int standing_pct(uint8_t player) const;                 // discount at the merchants for what the player has spent
    int item_price(uint8_t player, const ItemInfo& item, int level) const;
    float unit_speed_mult(uint8_t player) const;
    int unit_hp_bonus(uint8_t player, UnitKind kind) const;
    bool drummed(uint32_t unit_id) const;  // inside a living drummer's aura (own side)
    float drum_strength_for_tests(uint32_t unit_id) const { return drum_strength(units_.at(unit_id)); }
    const std::map<uint32_t, Shrine>& shrines() const { return shrines_; }
    // ---- holy places (holy.cpp)
    bool favoured(uint8_t player, Favour f) const;
    void bless(uint8_t player, Favour f, float seconds);  // shrines and the riddle call this; tests may too
    int offering_cost(uint8_t player) const;               // wood, Grain or Silver by faction; 0 for the Spartan
    RiddleAnswer riddle_answer() const { return riddle_answer_; }
    const std::vector<Site>& sites() const { return sites_; }  // scenery.cpp
    bool in_gate(Vec2 p) const;                                // at the broken gate, where harm is cut
    void set_riddle_answer_for_tests(RiddleAnswer a) { riddle_answer_ = a; }
    bool hit_unit_for_tests(uint32_t id, int amount, uint8_t attacker) { return hurt_unit(id, amount, attacker); }
    const Shop& shop() const { return shop_; }
    // What a sale by this Spartan would move now: goods to the buyer beside him, pelts and bars to each city (Thebes,
    // Athens). The last pair is the bars each could still pay for after buying the pelts, as "Sell everything" does.
    struct SaleRoom {
        int goods = 0, pelts[2] = {}, bars[2] = {}, bars_after[2] = {};
        bool lean = false;  // the Gods' bad harvest has his earnings cut just now (not the same clock as the Thebans')
    };
    SaleRoom sale_room(uint8_t player) const;
    const Port& port() const { return port_; }
    const std::vector<TradePost>& posts() const { return posts_; }
    // ---- trade routes (game/src/routes.cpp)
    enum class PlaceKind : uint8_t { None, Post, Port, Exchange, Farm, Workshop, Sawmill, Home, Craftsman, Mine, Forge, Shrine };
    static constexpr uint32_t kForgeOrPort = 0xFFFFFFFFu;  // the far end of an Athenian Farm run
    static constexpr uint32_t kOreRun = 0xFFFFFFFEu;      // the far end of a run to a Craftsman: wherever raw ore waits
    static constexpr uint32_t kFireRun = 0xFFFFFFFDu;     // the far end of a run to a Theban forge: the sacred fire at the dock
    PlaceKind place_kind(uint8_t player, uint32_t id) const;  // what this place is to that player's Traders
    Vec2 place_pos(uint32_t id) const;
    bool place_closed(uint8_t player, uint32_t id) const;
    uint32_t place_at(uint8_t player, Vec2 at) const;  // the place an order onto this spot means; 0 for none
    uint32_t nearest_place(uint8_t player, PlaceKind kind, Vec2 from, uint32_t not_a = 0, uint32_t not_b = 0) const;
    const std::vector<Beacon>& beacons() const { return beacons_; }
    const std::vector<WorldEvent>& world_events() const { return world_events_; }
    bool world_event_active(WorldEventKind k) const;
    void start_world_event(WorldEventKind k, float at_most = 1e9f);  // the timer calls this; tests and tools may too
    const std::vector<WorldEventKind>& world_event_deck() const { return world_deck_; }  // this match's, once it runs
    int god_price(int cost) const { return cost * event_pct(WorldEventKind::OlympusFavor) / 100; }
    // The Labyrinth's Minotaur as a javelin target: the server tells the sim where it stands (world frame) at 20 Hz.
    struct Boss {
        Vec2 pos;
        int hp = 0;
        bool alive = true;
        float respawn = 0;
        int deaths = 0;
        int wakes = 0;  // times the Gods woke it (each makes the next Minotaur one level stronger)
    };
    const Boss& boss() const { return boss_; }
    void set_boss_pos(Vec2 p) { boss_.pos = p; }
    bool hit_boss_for_tests(int damage, uint8_t attacker) { return hit_boss(damage, attacker); }
    int goods(uint8_t player) const { return player < players_.size() ? players_[player].goods : 0; }
    bool shop_open() const;
    // ---- raw adamantium (game/src/adamant.cpp)
    uint32_t craftsman() const;  // Athens' finished Craftsman, or 0
    uint32_t forge_of_thebes() const;  // a finished Theban forge, or 0
    uint32_t library_of(uint8_t player) const;  // their finished Library, or 0
    // Whether a city may give the orders its Library holds: Thebes' doctrines and Athens' price of Arms.
    bool may_order_city(uint8_t player) const { return !config_.economy.scarce || library_of(player) != 0; }
    bool ore_stop(const Unit& u, Vec2& at) const;  // where a Trader on an ore or fire run is bound just now; false: it waits
    int ore_at_mines() const;
    void dig_ore_for_tests(uint32_t node) { nodes_.at(node).ore = true; }
    void give_ore_for_tests(uint32_t unit) { units_.at(unit).ore = true; }
    // ---- the Merchants (merchants.h)
    bool has_merchants() const;
    bool has_athens() const { return athens_present(); }
    int theban_growth_halves() const { return growth_halves_; }  // Kleos from building and raising, in halves
    int manned_mines() const;                                // Theban mines with a Theban unit at them
    ArmsPolicy arms_policy() const;  // Athens' (Fair without one)
    int athens_timber(uint8_t player) const;  // wood waiting in that player's Workshops
    bool rations_wanted() const;              // by the Thebes
    float fed_left() const;                   // seconds the Theban army stays fed
    const Pact& pact() const { return pact_; }
    // Corinth's loan to a city (0 Thebes, 1 Athens).
    const Loan& loan(Faction city) const { return loans_[city == Faction::Athens ? 1 : 0]; }
    int loaded_carts(Faction city) const;     // that city's Traders on the road with something aboard
    int workshop_arm_price() const { return arms_policy() == ArmsPolicy::Dear ? config_.athens.dear_arm_price : config_.athens.arm_price; }
    // The Argo's provisions: with `consume` false, only whether the Farms hold enough; with true, take it and pay Athens.
    bool argo_provisions(bool consume);
    // What the Thebes' scouts report the hero is doing: 1 picking units off at range, 2 planting Standards, 3 raiding mines, 0 quiet.
    int threat() const;  // ... 4 the Gods cursed the harvest, 5 the Merchants are squeezing Thebes
    struct ShopPrices {
        int sparta_pct = 100, thebes_pct = 100, weapon_pct = 100;  // markup, with Market fever on the upgrades
        uint8_t withheld = 0;                                      // bits 0..2 the weapons, 3 Spartan upgrades, 4 Theban upgrades
    };
    ShopPrices shop_prices() const;
    bool decreed() const;    // the Megarian Decree stands: Corinth cannot use the port
    bool smuggling() const;  // the Smugglers doctrine: Thebes pay no markup and feel no boycott
    int doctrine_of(uint8_t player) const { return player < players_.size() && players_[player].doctrine_left > 0 ? players_[player].doctrine : 0; }
    const MerchantState& merchant() const { return merchant_; }
    bool ship_at(size_t i, Vec2& out) const;  // where the i-th sailing is on the water
    int festival_price() const { return config_.merchants.festival_cost + config_.merchants.festival_step * std::min(merchant_.festivals, 4); }
    // ---- the Gods
    bool has_gods() const;
    double devotion() const;
    bool maze_lured() const { return lure_left_ > 0; }  // a misleading whisper has the Minotaur's ear
    int maze_turns() const { return maze_turns_; }  // how often the Gods have turned the Labyrinth
    float god_cooldown(Power p) const { return god_cd_[size_t(p)]; }
    struct Giant {
        uint32_t id = 0;
        Vec2 pos, goal;
        float left = 0, stomp = 0;
        bool hunt = false;
        uint32_t prey = 0;                  // hunting: the hero, unit or beast it walks after
        Faction side = Faction::None;       // ... and whose it was, so it takes another of theirs when that one falls (None: beasts)
    };
    struct Whisper {
        uint32_t id = 0;
        Vec2 pos;  // where the cue is heard (a few metres from the hero, toward its subject)
        float left = 0;
    };
    // A power on its way: marked on the ground until `left` runs out, then it strikes.
    struct Omen {
        uint32_t id = 0;  // replication id
        Power power = Power::Smite;
        uint8_t caster = 0;
        Vec2 aim;         // where the caster pointed
        Vec2 pos;         // where the warning is shown (Lame foot's follows the hero)
        float left = 0, total = 0, radius = 0;  // radius 0: nowhere in particular, the sky alone
    };
    const std::vector<Omen>& omens() const { return omens_; }
    bool can_terraform(Power power, Vec2 at) const { return !plan_terraform(power, at).empty(); }  // would it change anything there?
    // Tiles the Gods have reshaped this match (game/src/terraform.cpp).
    struct TileEdit {
        int tx = 0, ty = 0;
        char code = 0;    // the terrain it is now
        uint32_t id = 0;  // replication id
    };
    const std::vector<TileEdit>& tile_edits() const { return edits_; }
    const std::vector<TileEdit>& flood_marks() const { return flood_; }  // ground the rivers are about to take
    struct Fire {
        int tx = 0, ty = 0;
        float left = 0;
        uint32_t id = 0;  // replication id
    };
    const std::vector<Fire>& fires() const { return fires_; }
    bool burning(Vec2 at) const;               // in the flames, or a step from them
    bool wintering() const;                    // Boreas is warned of or blowing
    bool warm(Vec2 at) const;                  // out of his reach
    Vec2 shelter(uint8_t owner, Vec2 from) const;  // the nearest warm spot worth walking to
    int gaze() const;   // Gorgon's eye: 0 shut (or no gaze on), 1 stirring, 2 open
    bool pigs() const;  // Circe's draught has taken hold: everyone above ground is a pig
    Vec2 work_site(PactTask task) const;          // where a great work is done
    float vow_s(PactTask task) const { return task == PactTask::Sacrifice ? config_.world_events.sacrifice_vow_s : config_.gods.deal_vow_s; }
    bool offer_great_work(uint8_t player);        // the next one the seat has not been offered; false: it has none left
    // Ore laid bare where the Gods cleaved a pass: the first hero or soldier to reach it takes it.
    struct Lode {
        uint32_t id = 0;
        Vec2 pos;
        float left = 0;  // seconds before the rubble buries it again
    };
    const std::vector<Lode>& lodes() const { return lodes_; }
    const std::vector<Giant>& giants() const { return giants_; }
    const std::vector<Whisper>& whispers() const { return whispers_; }
    // Where the Labyrinth's unopened goals are (the server tells the sim each tick; world frame): what Guide points at.
    void set_maze_goals(std::vector<Vec2> goals) { maze_goals_ = std::move(goals); }
    // Where the Gods' Cast below drops people (deep rooms), and the Labyrinth's green exit (another way out).
    void set_maze_pits(std::vector<Vec2> pits) { maze_pits_ = std::move(pits); }
    void set_maze_exit(Vec2 at, bool open) { maze_exit_ = at, maze_exit_open_ = open; }
    struct Deal {
        uint32_t row = 0;       // replication id
        PactTerms terms;
        uint8_t target = 0;     // player index
        bool active = false;    // accepted: the task is under way
        bool from_gods = false; // the Gods offered it (else the oracle): missing it brings a curse
        float left = 0;         // offer or task time left
        float done = 0;         // of the task's goal
    };
    struct Blessing {           // a completed pact: its boon lasts the match
        uint32_t row = 0;
        PactTerms terms;
        uint8_t target = 0;
    };
    const std::vector<Deal>& deals() const { return deals_; }
    const std::vector<Blessing>& blessings() const { return blessings_; }
    int deal_progress(const Deal& d) const;
    int boon(uint8_t player, PactBoon boon) const;  // how much of it the seat has won (PactTerms::amount, added up)
    bool blessed(uint8_t player, PactBoon b) const { return boon(player, b) > 0; }
    // A pact as it would be offered to this seat now, or nothing when it has all it can hold.
    std::optional<PactTerms> roll_pact(uint8_t player);
    // For tests and tools: put these terms to a seat, as the oracle would.
    void offer_pact(uint8_t player, const PactTerms& terms, bool from_gods = false) { push_offer(player, terms, from_gods); }
    // Something a pact may be counting was done by `player`.
    void pact_progress(uint8_t player, PactTask task, float n = 1);
    float lame_left() const { return lame_left_; }
    float harvest_left() const { return harvest_left_; }
    void add_devotion_for_tests(double amount) { add_devotion(amount); }
    float market_left() const { return market_left_; }
    float stillness_left() const { return stillness_left_; }
    float rouse_left() const { return rouse_left_; }
    int effective_speed_pct(uint32_t hero_id) const { auto it = heroes_.find(hero_id); return it == heroes_.end() ? 100 : hero_speed_pct(it->second); }
    // ---- bounty beasts, the relic and the riddle (objectives.h, game/src/objectives.cpp)
    const std::map<uint32_t, Beast>& beasts() const { return beasts_; }
    static Vec2 hydra_head_pos(const Beast& b, int head);  // where that head hangs (hydra.cpp)
    int hydra_head_hp() const { return std::max(1, beast_max_hp(kHydra) / kHydraHeads); }
    const std::vector<Projectile>& projectiles() const { return projectiles_; }
    WeaponDef weapon_on_sale(int slot) const;  // the counter's offers: new ones after each reroll
    int reroll_price() const;
    const Relic& relic() const { return relic_; }
    Faction relic_side() const;  // whose it is, carried or enshrined (None: lying free)
    int relic_master() const;                     // the seat whose boon it is now (-1: nobody's)
    bool relic_blesses(uint8_t player) const { return relic_master() == int(player); }
    // Athens with the relic: its buildings and carts cannot be harmed, so nobody who picks a target picks them.
    bool sheltered(uint8_t owner) const { return owner < players_.size() && players_[owner].faction == Faction::Athens && relic_blesses(owner); }
    bool untouchable(const Unit& u) const { return u.kind == UnitKind::Trader && sheltered(u.owner); }
    bool untouchable(const Building& b) const { return sheltered(b.owner); }
    Vec2 relic_shrine_of(uint8_t player) const;   // where that city sets it down
    CommandResult give_relic(uint8_t player, Faction to, bool present);  // the Spartan hands it on at the counter
    const std::vector<Stone>& stones() const { return stones_; }
    int riddle_next() const { return riddle_next_; }  // the stone to step on next (1..3)
    float riddle_cooldown() const { return riddle_cooldown_; }

    // Whether any entity with this id exists, and where.
    bool locate(uint32_t id, Vec2& out) const;

private:
    uint32_t new_id() { return next_id_++; }
    uint32_t match_entity_ = 0;
    Hero* hero_of(uint8_t player);
    void spawn_hero(Player& p);
    void raise_start_sawmill(uint8_t player, Vec2 start, Vec2 toward);
    // Where a fallen Spartan stands up (docs/features/respawn.md): `place` is a SpawnPlace he chose, or 0 for the safest.
    Vec2 spartan_spawn(uint8_t owner, int place) const;
    Vec2 spawn_anchor(uint8_t owner, int place) const;
    Vec2 spawn_near(Vec2 anchor, Vec2 home, float& room) const;  // clear ground by `anchor`; room = metres to a foe
    float foe_distance(Vec2 p) const;
    void tick_hero(Hero& h, float dt);
    CommandResult deal_offer(Player& gods, uint32_t id);
    CommandResult deal_reply(uint8_t player, bool accept);
    void tick_deals(float dt);
    void tick_giants(float dt);
    CommandResult cast_whisper(bool guide);
    void complete_deal(size_t index);
    void tick_oracle(float dt);
    void push_offer(uint8_t player, const PactTerms& terms, bool from_gods);
    uint64_t pact_rng_ = 0;
    // What Corinth's trading gains are paid at: double while the relic is theirs.
    double corinth_mult() const { const int m = relic_master(); return m >= 0 && players_[size_t(m)].faction == Faction::Merchants ? config_.objectives.relic_corinth_pct / 100.0 : 1.0; }
    int sale_pay(uint8_t player, int pay) const;  // a sale of the seat's own, with any pact's bonus
    void monopoly_cut(uint8_t seller, int paid);           // Corinth's share of a city's sale, once theirs
    void sow_teeth(uint8_t player, Vec2 at);                // a foe's teeth come up a soldier of the city's
    int pact_most(uint8_t player, const TaskPrice& p) const;  // the most of a task the board allows now
    void apply_deal_wrath(const Deal& d);
    void end_deal(size_t index);
    void fire_javelin(Hero& h);
    // combat.cpp: projectiles, melee weapons and their effects
    std::vector<float> shot_fan(uint8_t player) const;
    void use_weapon(Hero& h);
    bool tick_bow(Hero& h, bool held, float dt);  // true when the weapon in hand is a bow (which it then handles)
    void launch_projectile(Hero& h, const WeaponDef& w, float yaw, int damage_pct, float speed_scale = 1.0f);
    void swing_weapon(Hero& h, const WeaponDef& w);
    void tick_projectiles(float dt);
    void tick_status(float dt);
    void apply_weapon_hit(Unit& u, const WeaponDef& w, int damage, Vec2 dir, uint8_t owner, bool flat_front_block);
    void return_shot(Projectile& p, const Hero& h);
    void arc_from(Vec2 at, uint32_t struck, int damage, uint8_t owner);
    void slake(uint8_t owner);  // a thirsting weapon's kill heals its wielder
    void strike_beast(uint32_t id, const WeaponDef& w, int damage, Vec2 dir, uint8_t owner, int head = -1);  // hit_beast plus the effect
    void splash(Vec2 at, float radius, int damage, const WeaponDef& w, uint8_t owner, uint32_t except, bool thrown = false);
    void cycle_weapon(Hero& h);
    WeaponDef hero_weapon(const Hero& h) const;
    void fire_javelin_dir(Hero& h, Vec2 dir, int damage_pct, const WeaponDef& w = {});
    void war_cry(Hero& h);
    float walk_speed(const Unit& u) const;
    int pelts_taken(const Player& seller, const Player& city) const;
    int bars_taken(const Player& seller, const Player& city, double already_spent) const;
    int goods_to_merchants(const Player& seller) const;
    int goods_to_trader(const Player& seller, const Unit& trader) const;
    const TradePost* post_in_reach(Vec2 at) const;  // the post that would buy there, if it is nearer than the dock
    float city_pace(const Unit& u) const;  // what its city adds to a unit's step: upgrades, and a spearman's sandals
    bool counter_peace(const Unit& guard, const Hero& h) const;  // a Merchant guard leaving a Spartan to trade
    float drum_strength(const Unit& u) const;  // how much of the drummers' bonus it has: 0 with none near
    void bash_hit(Hero& h);
    void plant_standard(Hero& h);
    void tick_standards(float dt);
    void tick_relic(float dt);
    void standard_pays(Building& b);
    bool foe_holds(uint8_t owner, Vec2 at, float radius, uint8_t& who) const;
    void use_portal(Hero& h);
    void init_trade();
    void tick_trader(Unit& u);
    bool on_road(const Unit& u) const;                // its route is post to post, or post to Exchange
    void pay_road(Unit& u, uint32_t here);
    void run_route(Unit& u);
    void run_ore(Unit& u);
    void tick_ore(float dt);
    CommandResult order_ore(uint8_t player_index);
    CommandResult order_fire(uint8_t player_index);
    void run_fire(Unit& u);
    void tick_fire(float dt);
    CommandResult ask_fire(uint8_t player_index);
    CommandResult sell_bar(uint8_t player_index, Faction to);
    void set_route(Unit& u, uint32_t place, bool second);
    uint32_t other_end(uint8_t player, uint32_t place) const;
    uint32_t substitute(const Unit& u, uint32_t lost, PlaceKind kind) const;
    bool trade_at(Unit& u, uint32_t place);
    int post_price(uint32_t from, Vec2 here) const;
    uint32_t hungry_forge(uint8_t player, Vec2 from) const;
    bool forge_wants(uint8_t player) const;
    void init_objectives();
    CommandResult arms_policy_command(uint8_t player, const Command& c);
    // ---- Thebes' doctrines (game/src/doctrine.cpp)
    void tick_doctrine(float dt);
    CommandResult doctrine_command(uint8_t player, const Command& c);
    CommandResult stratagem_command(uint8_t player, const Command& c);  // Athens'
    void tick_porters(Player& p, float dt);
    CommandResult hire_guard(uint8_t player_index, bool knife);
    CommandResult poach_guard(uint8_t player_index, uint32_t unit);
    int hired_alive(uint8_t player_index) const;
    CommandResult disband_command(uint8_t player, const Command& c);
    void end_doctrine(Player& p, bool broken);
    float intel_[3] = {0, 0, 0};   // recent: hero damage dealt to units, Standards held (instant), mine raids
    // ---- Athens (athens.h, game/src/athens.cpp)
    void tick_athens(float dt);
    void provoke(uint8_t victim, uint8_t attacker);
    bool gods_spare(uint8_t owner) const;
    CommandResult offering(uint8_t player_index);
    bool land_import(Import cargo);
    int stack_timber(uint8_t owner, int n);
    void festival_sale(Player& seller, int grain);
    CommandResult escort_command(uint8_t player, const Command& c);
    void follow_escort(Unit& u);
    bool bring_rations(Unit& u);
    void tick_rations(float dt);
    void tick_pact(float dt);
    void pact_delivery(PactKind kind, int n);
    CommandResult pact_command(uint8_t player);
    void pact_event(uint32_t what);
    Pact pact_;
    CommandResult build_athenian(uint8_t player, const Command& c);
    bool athens_present() const;
    int city_port_sale(uint8_t player, int load, bool grain);
    int harbour_fee(int pay, Faction seller);  // what is left of a port sale after the Merchants' fee
    void athens_sale(int grain, int arms);   // trade that counts toward the Athenian Deed
    double athens_grain_progress_ = 0;  // Grain toward the next Kleos, weighted

    // ---- the Merchants (merchants.h, game/src/merchants.cpp)
    void tick_merchants(float dt);
    CommandResult merchant_command(uint8_t player_index, const Command& c);
    CommandResult offer_loan(uint8_t lender, Faction to);
    CommandResult loan_reply(uint8_t player_index);        // the city takes the offer, or pays off what it owes
    void repay_from_sale(uint8_t seller, int got);         // half of each sale goes to the loan
    void caravan_struck(uint8_t city, uint8_t corinth);    // a debtor that attacks a caravan has defaulted
    void loan_default(Loan& l, uint8_t city);
    void loan_paid(Loan& l, uint8_t city, int silver);
    void tick_loans(float dt);
    Loan loans_[2];
    void merchant_sale(int paid, bool deed = true);                    // the counter took `paid`: the merchants keep their cut
    int markup_pct(bool weapon, Faction buyer) const;  // the merchants' price setting for what that buyer wants (100 = list price)
    bool withheld(bool weapon, int slot, Faction buyer) const;
    MerchantState merchant_;
    // ---- the Gods (gods.h, game/src/gods.cpp)
    void tick_gods(float dt);
    CommandResult god_command(uint8_t player_index, const Command& c);
    void add_devotion(double amount);
    void gods_share(int drachma);
    void summon_beast(Vec2 at);
    int hero_speed_pct(const Hero& h) const;
    float god_cd_[24] = {};
    int maze_turns_ = 0;
    float lure_left_ = 0;
    // The parts of a curse that fall on every side (lame_left_ and harvest_left_ also serve a broken vow's lone oath-breaker).
    float slow_left_ = 0;  // Lame foot: every unit and beast
    float lean_left_ = 0;  // Bad harvest: the Spartan's and the Merchants' earnings
    // (What the Gods lay on everyone passes their friends by; a broken vow's curse does not.)
    bool gods_spare_side(Faction f) const;
    float god_pace(uint8_t owner) const { return (owner < players_.size() && blessed(owner, PactBoon::Swift) ? float(config_.world_events.muster_speed_pct) / 100.0f : 1.0f) * (slow_left_ > 0 && !gods_spare(owner) ? float(config_.gods.lame_speed_pct) / 100.0f : 1.0f) * float(event_pct(WorldEventKind::Downpour)) / 100.0f; }
    float forge_wrath_left_ = 0;  // Athens broke a vow: theirs alone is halved
    float athens_mult(uint8_t owner) const { return (lean_left_ > 0 && !gods_spare(owner)) || forge_wrath_left_ > 0 ? float(config_.gods.harvest_income_pct) / 100.0f : 1.0f; }
    std::vector<Vec2> sea_lane_;  // the water the Merchants' ships sail: from the port's berth out to sea (empty: no water there)
    void chart_sea_lane();
    float lean_mult(uint8_t owner) const { return lean_left_ > 0 && !gods_spare(owner) ? float(config_.gods.harvest_income_pct) / 100.0f : 1.0f; }
    // A blow from the sky at `at`: everyone of every side on the surface within `radius`, beasts and buildings included.
    bool find_prey(Vec2 from, const Faction* side, uint32_t& id, Faction& whose, Vec2& pos) const;
    bool stomp_lands(Vec2 at) const;  // is anything the Giant would hurt under its foot?
    void god_blow(Vec2 at, float radius, int unit_damage, int hero_damage, int beast_damage, int building_damage, float stun_s);
    std::vector<Giant> giants_;
    // The side a Giant may be sent against now: the leader by giant_lead or more, not sent one lately. None if nobody.
    Faction giant_target() const;
    float giant_again_[size_t(Faction::Athens) + 1] = {};  // seconds before each side may be sent another
    std::vector<Whisper> whispers_;
    std::vector<Vec2> maze_goals_;
    std::vector<Deal> deals_;
    std::vector<Blessing> blessings_;
    float oracle_wait_[8] = {};
    float deal_cd_ = 0;
    float lame_left_ = 0, harvest_left_ = 0, market_left_ = 0, stillness_left_ = 0, rouse_left_ = 0;
    std::vector<Omen> omens_;
    std::vector<TileEdit> edits_;
    std::vector<Lode> lodes_;
    void tick_lodes(float dt);
    // The ground does not change gently: whoever stands within `reach` of the tile is hurt and dazed.
    void heave(Vec2 at, float reach, int unit_damage, int hero_damage, float stun_s);
    std::vector<TileEdit> plan_terraform(Power power, Vec2 aim) const;
    void terraform(Power power, Vec2 aim);
    void settle_ground();
    // ---- disasters (game/src/disasters.cpp)
    std::vector<TileEdit> plan_flood();
    void trim_flood(std::vector<TileEdit>& plan) const;
    void flood();
    std::vector<Fire> fires_;
    std::vector<TileEdit> flood_;  // where the rivers are about to run
    size_t flooded_tiles_ = 0;
    bool flood_done_ = false;
    void tick_revel(WorldEvent& e, float dt);
    void share_out(int of);      // larder_: each side may lose one in `of` of its people
    struct Return {              // one of Corinth's who cheated death, on the way back
        uint8_t owner = 0;
        UnitKind kind = UnitKind::Guard;
        bool giant = false;
        float left = 0;
    };
    std::vector<Return> returns_;
    void cheat_death(const Unit& u);
    void tick_returns(float dt);
    void plan_walls();           // Athens' Long Walls go up at once
    void raise_ground(std::vector<TileEdit>& plan);
    void change_tile(const TileEdit& e);  // one tile, for good, and told to the clients
    void tick_fire(WorldEvent& e, float dt);
    bool kindle(int tx, int ty);
    void tick_winter(WorldEvent& e, float dt);
    float fire_spread_in_ = 0, fire_spark_in_ = 0, scorch_in_ = 0, cold_in_ = 0;
    void raise_dead();
    void bury(Vec2 at);          // remember where someone fell
    std::vector<Vec2> graves_;   // the latest `dead_max` of them
    void tick_circe(WorldEvent& e, float dt);
    void call_feast();
    void end_circe();
    void tick_feast(float dt);
    void tick_pig(Unit& u, float dt);
    // ---- the nations' turns and great works (game/src/great_works.cpp)
    void nation_turn();
    void tick_great_works(float dt);
    void finish_great_work(const Deal& d);
    void refund(const Unit& u);
    float reach_of(const Unit& u) const;
    std::vector<uint8_t> turn_order_;  // the seats, in the order their turns come round
    size_t turns_taken_ = 0;
    float nation_turn_at_ = 0;         // on the world events' clock; 0: none pending
    uint32_t works_offered_[8] = {};    // per seat: a bit for each great work it has been offered
    std::vector<int> larder_;  // per seat: how many more of its people the feeding monsters may finish off
    void tick_omens(float dt);
    void strike(const Omen& o);
    Omen make_omen(Power power, uint8_t caster, Vec2 aim);
    void tick_objectives(float dt);
    void riddle_reset();
    bool hit_beast(uint32_t id, int damage, uint8_t attacker, int head = -1);
    void pay_spartan(uint8_t player, int drachma, int kleos, KleosFrom from = KleosFrom::Deeds);
    void event_won(struct WorldEvent& e, Faction side);  // counts an event once for each side it paid
    void tick_plague(struct WorldEvent& e, float dt);
    void tick_truce(struct WorldEvent& e);
    void end_truce();
    void break_oath(uint8_t victim, uint8_t attacker);
    int sale_pct() const;          // what a sale at the port or a post pays just now, in percent
    float plague_in_ = 0;
    uint16_t oath_broken_ = 0;     // factions that broke the truce under way
    void tick_trade(float dt);
    void tick_beacons(float dt);

public:
    bool all_fires_lit() const;
    bool all_standards_up() const;
    Claim standard_claim(const Building& b) const;
    CommandResult order_standard(uint8_t player, bool present);
    void light_beacon_for_tests(size_t i) { beacons_.at(i).lit = true; }

private:
    void tick_theban_goals(float dt);
    CommandResult trade_command(uint8_t player, const Command& c);
    CommandResult loot_shop(uint8_t player);  // the shop's till, for whoever is standing there (the Spartan's Loot, the Spartan's Loot)
    void tick_units(float dt);
    // The ground under a position: the surface, or the Labyrinth for positions down there (below.cpp).
    bool open_at(Vec2 p) const;
    Vec2 nearest_open(Vec2 p) const;
    Vec2 slide(Vec2 pos, Vec2 delta, float radius) const;
    Vec2 push_clear(Vec2 p, float radius) const;
    float sight(Vec2 from, Vec2 dir, float range) const;
    std::vector<Vec2> path_between(Vec2 from, Vec2 to, float radius = 0.55f) const;
    int cast_below(Vec2 at);
    bool tick_below(Unit& u, float dt);
    std::vector<Vec2> maze_pits_;
    Vec2 maze_exit_{};
    bool maze_exit_open_ = false;
    uint32_t casts_ = 0;
    void tick_unit(Unit& u, float dt);
    void tick_buildings(float dt);
    void tick_economy(float dt);
    std::vector<uint32_t> surplus_workers(uint8_t player, const std::vector<uint32_t>& ordered, Vec2 at) const;
    uint32_t job_at(uint8_t player, Vec2 at) const;  // what an order onto this spot puts a Worker to; 0 for nothing
    bool job_spot(const Unit& u, Vec2& pos, float& reach) const;  // false once there is no such job any more
    void work(Unit& u);
    void next_job(Unit& u);  // the building it was raising is done
    void tick_mines(float dt);
    void tick_match(float dt);
    void damage_unit(Unit& u, int amount, uint8_t attacker_player);
    void damage_building(Building& b, int amount, uint8_t attacker_player);
    void damage_hero(Hero& h, int amount, int kleos_pct = 100, bool armored = true, uint8_t attacker = 255);
    // An enemy's shot in flight, aimed at where the hero is now (`lead` seconds of his movement ahead).
    bool tick_rush(Unit& u, float dt);             // true while winding up or rushing (nothing else happens to it)
    void maybe_rush(Unit& u, const Hero& h);
    bool tick_beast_rush(Beast& b, const Hero* prey, float dt);  // as tick_rush, for a beast hunting the Spartan
    int beast_max_hp(uint8_t kind) const;
    void wake_hydra();
    void tick_hydra_heads(Beast& b, float dt);
    void tick_hydra_attacks(Beast& b, const Hero* prey, const Unit* meat, float dt);  // each head on its own
    static int hydra_head_near(const Beast& b, Vec2 to);                        // the living head nearest a fighter
    static int hydra_head_toward(const Beast& b, Vec2 from, Vec2 dir);          // ... the one a blow is aimed at
    static int hydra_head_on_line(const Beast& b, const Projectile& p, float ground);  // ... the one a throw is flying at
    void grow_hydra(Beast& b);                                                        // all five heads, whole
    void spit_fire(Vec2 from, float from_height, Vec2 at, float at_z);
    void sear_hydra(Beast& b);
    bool hydra_come_ = false;
    bool beast_dodges(Beast& b, const Projectile& p);       // start one, if this kind can from here
    bool tick_monster_move(Beast& b, const Hero* prey, const Unit* meat, float dt);  // a chimera's fire, a manticore's tail; true: it stands to do it
    void roll_rock(Beast& b, float dt);
    void fly_quills(Beast& b, float dt);
    bool tick_spartos(Beast& b, const Hero* prey, const Unit* meat, float dt);  // the leaping chop
    void tick_pile(Beast& b, float dt);                                          // lying as bones, until bashed or risen
    void scatter_bones(Beast& b, uint8_t by);
    void snatch(Beast& b, const Hero& h);  // the cyclops's boulder on its way
    bool tick_flier(Beast& b, const Hero* prey, const Unit* meat, float dt);  // a harpy's or griffin's swoop
    void launch_at_hero(const Hero& h, Vec2 from, float from_height, uint8_t owner, uint8_t code, int damage, float lead, int kleos_pct, bool armored);
    static bool shield_faces(const Hero& h, Vec2 travel);  // is the raised shield between him and something moving along `travel`?
    void add_kleos(Faction f, int amount, KleosFrom from = KleosFrom::Deeds);
    void emit(Event e) { events_.push_back(e); }
    Vec2 flank_point(const Unit& u, Vec2 prey) const;
    void keep_clear(Unit& u, float dt);
    Vec2 wall_point(const Unit& u, Vec2 prey) const;
    void follow_path(Unit& u, float speed, float dt);
    bool city_sees(uint8_t owner, Vec2 at) const;
    bool find_target(const Unit& u, float range, uint32_t& out) const;
    void separate_units();
    Unit* find_unit(uint32_t id);

    std::shared_ptr<GameMap> map_;  // the sim's own copy: buildings block it, and the Gods can reshape it
    std::shared_ptr<const GameMap> maze_;
    bool use_hades(Hero& h);
    void add_shade(const Unit& u);
    void tick_hades(float dt);
    std::vector<Shade> shades_;
    Vec2 hades_mouth_{};
    uint32_t hades_ids_ = 0;
    int shades_taken_ = 0;  // for spacing where the next one stands
    void refresh_blocks();
    Vec2 roam_target(Beast& b, float dt);
    bool roams_free(const Beast& b) const;           // no home: starts, wanders and returns anywhere in the wilds
    // A walkable spot out of the towns and away from the starts. Appearing there must be unseen; else it is a next leg.
    Vec2 wild_spot(uint32_t salt, Vec2 otherwise, bool appearing = true) const;
    bool settled(Vec2 p) const;  // within a town's noise: beasts keep out and leave its units alone
    void bite_unit(const Beast& b, Unit& u, int damage);
    std::vector<MazePortal> portals_;
    SimConfig config_;
    std::vector<Player> players_;
    std::map<uint32_t, Unit> units_;
    std::map<uint32_t, Hero> heroes_;
    std::map<uint32_t, Building> buildings_;
    std::map<uint32_t, Node> nodes_;
    std::map<uint32_t, Shrine> shrines_;
    std::map<uint32_t, Beast> beasts_;
    Relic relic_;
    std::vector<Stone> stones_;
    RiddleAnswer riddle_answer_ = RiddleAnswer::Hoard;
    void tick_favours(float dt);
    bool make_offering(Unit& u, uint32_t shrine);
    void fire_spoils(uint8_t player, uint32_t beacon, Vec2 at);
    bool fire_wards(const Unit& u) const;
    std::vector<Site> sites_;
    std::vector<Vec2> gates_;
    void init_scenery();
    void found(const Site& s, uint8_t player, int got);
    void tick_scenery(float dt);
    bool at_site(const Site& s, Vec2 p) const;
    bool visit_village(Site& s, uint8_t player);
    bool delve_mouth(Site& s, uint8_t player);          // false when a Spartan is below
    bool take_tripod(Site& s, uint8_t player);
    void collect_debt(const Unit& u, uint8_t spartan);
    bool search_ruin(Site& s, uint8_t player);
    void look_out(Site& s, uint8_t player);
    void tick_riddle(float dt);
    void answer_riddle(uint8_t player, const Stone& last);
    void pay_spartan_riddle(uint8_t player, int drachma, int kleos);
    int riddle_next_ = 1;
    float riddle_time_ = 0, riddle_cooldown_ = 0;
    Shop shop_;
    Port port_;
    std::vector<TradePost> posts_;
    std::vector<Beacon> beacons_;
    int growth_halves_ = 0;
    int best_units_[8] = {}, best_buildings_[10] = {};  // the most of each kind Thebes have had at once
    bool growth_started_ = false;                       // what a city starts with pays nothing
    int start_units_[8] = {};                           // ...and so takes nothing back when disbanded
    float mine_kleos_ = 0;  // seconds banked toward the mines' next Kleos, summed over manned mines
    std::vector<WorldEvent> world_events_;
    float next_world_event_ = 0;
    uint64_t world_rng_ = 0;
    uint64_t tower_rng_ = 0;  // which bolts are aimed off
    uint64_t ore_rng_ = 0;
    float ore_work_ = 0, ore_next_ = 0;  // Theban Worker-seconds since the last ore, and how many the next one takes
    uint32_t world_event_count_ = 0;
    std::vector<WorldEventKind> world_deck_;
    size_t world_next_ = 0;
    bool world_drawn_ = false;
    float world_clock_ = 0;
    int event_pct(WorldEventKind k) const;
    float world_event_length(WorldEventKind k) const;
    int world_event_count() const;
    float world_event_slot() const;
    void draw_world_events();
    void schedule_world_event();
    void mark_tremor();
    float world_rand();
    void tick_world_events(float dt);
    Boss boss_;
    bool hit_boss(int damage, uint8_t attacker);
    void tick_boss(float dt);
    std::vector<Event> events_;
    std::vector<BashRam> bashes_;
    std::vector<Projectile> projectiles_;
    uint32_t next_projectile_ = 1;
    int kleos_[9] = {};
    int kleos_from_[9][kKleosSources] = {};  // where each side's Kleos came from, for the result screen
    int events_won_[9] = {};
    uint32_t next_id_ = 1;
    uint8_t phase_ = kPhaseWaiting;
    Faction winner_ = Faction::None;
    float seconds_left_ = 0;
    uint64_t tick_count_ = 0;
    uint32_t spawn_counter_ = 0;
};

}  // namespace gorgo::game
