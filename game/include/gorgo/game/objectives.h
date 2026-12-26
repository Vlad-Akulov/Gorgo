// Neutral objectives beyond the shrines (docs/prototype.md, "More neutral objectives"): bounty beasts, the relic
// (the Palladium) and a stepping-stone riddle. They pay Drachma and Kleos to the Spartan hero in the build-up and
// after. Every number is a guess for the playtest to move; `*_spots` override where things stand (tests, maps).
#pragma once

#include <cstdint>
#include <vector>

#include "gorgo/game/map.h"

namespace gorgo::game {

struct ObjectiveConfig {
    // Beasts: neutral animals that roam the country round their home and go for any hero or unit that comes close.
    int beast_count = 4;
    float beast_peace_s = 90.0f;       // at the start of a match, wandering beasts leave units alone
    int beast_hp = 90;                 // three javelins with the base 33
    float beast_pace_radius = 5.0f;    // metres around home
    float beast_pace_speed = 2.5f;
    float beast_aggro = 12.0f;
    float beast_roam_radius = 30.0f;   // 0 = paces round its spot; above 0 it wanders (this far from a named spot, else the whole map)
    float beast_leash = 45.0f;         // gives up and walks home beyond this from home
    float beast_chase_speed = 6.0f;    // a hero (12 m/s) always outruns one
    float beast_reach = 2.0f;
    int beast_bite = 8;                // hp per bite
    float beast_bite_period = 1.2f;
    int beast_drachma = 15;
    int beast_kleos = 1;
    float beast_respawn_s = 60.0f;
    // The Hydra (hydra.cpp): one, wandering the country from late in the match. 0 = none.
    float hydra_at = 0.2f;             // share of the match that has passed when it wakes (4 minutes in a standard one)
    // The Labyrinth's Minotaur can be killed with javelins (guesses). It comes back, stronger, after a while.
    int minotaur_hp = 400;
    int minotaur_drachma = 350;
    int minotaur_kleos = 45;
    int minotaur_goods = 12;
    float minotaur_respawn_s = 90.0f;
    // The relic, the Palladium (relic.cpp, docs/features/relic.md): whoever has it gets their side's boon. The Spartan
    // carries it, keeping it or handing it to a city at the Exchange; a city's soldier carries it home; a foe who
    // stands at an unguarded one takes it. All guesses.
    bool relic_enabled = true;
    float relic_wake_s = 300.0f;         // nobody can take it before this far into the match (or a fifth of a short one)
    float relic_pickup = 2.5f;
    float relic_drop_return_s = 30.0f;   // left on the ground this long, it goes back where the match found it
    float relic_shrine_reach = 4.0f;     // a bearer this near his city's shrine sets it down there
    float relic_take_s = 6.0f;           // a foe stands by an enshrined one this long ...
    float relic_guard_reach = 10.0f;     // ... with none of its keepers this near
    int relic_drachma = 60;              // what the Exchange pays the Spartan for handing it on
    int relic_kleos = 5;
    // The boons.
    float relic_sparta_heal = 2.0f;      // health a second while he carries it ...
    float relic_sparta_calm_s = 5.0f;    // ... once nothing has hurt him for this long
    int relic_corinth_pct = 200;         // what every one of Corinth's trading gains is paid at
    // Riddle: three stones, lit in order 1 2 3 (numbers on the markers). A wrong stone, or running out the window,
    // starts over.
    bool riddle_enabled = true;
    float riddle_stone_radius = 2.5f;
    float riddle_window_s = 45.0f;
    int riddle_drachma = 80;
    int riddle_kleos = 5;
    float riddle_cooldown_s = 150.0f;
    int riddle_men = 4;              // the hoard, for Thebes: Runners sown at the last stone
    int riddle_athens_silver = 15;
    int riddle_corinth_silver = 20;
    std::vector<Vec2> beast_spots;     // empty = fixed fractions of the map
    bool has_relic_spot = false;
    Vec2 relic_spot;
    std::vector<Vec2> riddle_spots;    // three, in order; empty = derived
};

// The Hydra's heads (hydra.cpp). Each has its own health and is killed on its own; three swing and two breathe fire.
inline constexpr int kHydraHeads = 5;
// Where each neck holds its head at rest: degrees from dead ahead (to its right), height and metres out from its
// middle. The model's necks are built on the same numbers (skinned_monster.gd NECKS, hydra.py).
struct HydraNeck { float bearing, height, reach; bool fire; };
inline constexpr HydraNeck kHydraNecks[kHydraHeads] = {
    {0.0f, 3.1f, 1.25f, false}, {-48.0f, 2.45f, 1.55f, false}, {48.0f, 2.6f, 1.5f, false},
    {-105.0f, 1.95f, 1.6f, true}, {105.0f, 2.1f, 1.55f, true},
};
struct HydraHead {
    int hp = 0;             // 0 = cut off
    bool seared = false;    // cut and burnt shut: it stays off
    float windup = 0;       // seconds until it swings down or spits
    float cd = 0;           // ... and until it may again
    float struck = 0;       // seconds left of showing the blow it has just dealt
    Vec2 aim;               // where its blow or its fire is going
    uint32_t id = 0;        // its entity on the wire
};

inline constexpr uint8_t kPrizeHind = 1, kPrizeJar = 2, kPrizeBull = 3, kPrizeSwarm = 4;

struct Beast {
    uint32_t id = 0;
    Vec2 pos, home;
    int hp = 0;
    float respawn = 0;      // seconds until it is back (0 = alive)
    float bite_cd = 0;
    float angle = 0;        // pacing phase
    Vec2 seen;              // as Unit::seen
    float rush_cd = 0, windup = 0, rush_left = 0;  // its rush at the Spartan (rush.cpp)
    Vec2 rush_dir;
    float winded = 0;       // standing spent after a rush that failed: hits count double
    float burn = 0, burn_acc = 0, chill = 0;  // weapon effects, as on a unit
    uint8_t burn_owner = 0;
    float dodge_cd = 0;     // the werewolf's roll out of a throw's way
    uint8_t alt = 0;        // a flier's height level (kFlightHeight); a werewolf: 1 while it rolls
    float low_left = 0;     // seconds it is still down after a swoop
    Vec2 rock;              // the cyclops's boulder, while it rolls (along rush_dir)
    float rock_left = 0;    // seconds of roll left in it
    uint8_t rock_hit = 0;   // heroes it has already struck, one bit each
    uint8_t quills = 0;     // the manticore's: which of its five are still in the air, one bit each (they use rock too)
    float stare = 0;        // the wolf: how long its prey has been watching it
    float flee_left = 0;    // the harpy: seconds it is still making off with what it took
    int loot_drachma = 0, loot_pelts = 0;  // the harpy: what it carries, for whoever brings it down
    std::vector<Vec2> path; // the way to where it is wandering
    size_t path_index = 0;
    float rest = 0;         // seconds it stands before wandering on
    uint8_t prize = 0;     // a world event's creature or thing (world_events.h): kPrize*
    uint8_t mad_at = 255;  // the bronze bull: the player who struck it last
    bool feast = false;  // one of Circe's: hunts pigs and nothing else, and goes when the draught wears off
    bool restless = false;  // one of the restless dead (a feast beast too): hunts anyone, pays nothing, crumbles with the event
    float repath_in = 0;
    float snagged = 0;      // seconds since `anchor` was taken: its headway is checked against it
    Vec2 anchor;
    uint32_t roams = 0;     // how many places it has picked: seeds the next
    bool chasing = false;
    uint32_t foe = 0;       // whoever hurt it last and it has turned on: a hero or a unit ...
    float grudge = 0;       // ... for this much longer, however far off (kBeastGrudge)
    float raiding = 0;      // seconds since it bit a Worker or a Trader, counted down: soldiers come from farther off
    float might = 1.0f, size = 1.0f;  // a quest's quarry: times its kind's health, and how much bigger it stands
    bool quarry = false;    // ... and it is one (quests.cpp)
    bool summoned = false;  // called by the Gods: gone for good when killed
    bool brood = false;     // one of Typhon's runners (typhon.cpp moves it): pays nothing
    uint32_t prey = 0;      // ... whom it runs at
    float air = 0, life = 0;  // ... seconds until it has landed, and until it withers
    uint8_t kind = 0;       // 0 boar, 1 wolf, 2 lion, 3 werewolf, 4 Hydra, 5 chimera, 6 manticore, 7 cyclops, 8 harpy, 9 griffin (kBeastKinds)
    float regrow = 0;       // Hydra: seconds until the open stumps grow their heads again
    HydraHead heads[kHydraHeads] = {};
    float facing = 0;       // Hydra: which way its body is turned, radians as a sim heading
    float next_swing = 0;   // Hydra: seconds before another of its heads may start
    float pile = 0;         // Spartos: seconds it still lies as a heap of bones before it stands again
    bool risen = false;     // Spartos: it has stood up once, so the next fall is its last
    bool sown = false;      // of the Labyrinth's sown field: once down it stays down until the field is woken again
    uint8_t combo = 0;      // Spartos: leaps made in the run it is on (the bones are thrown after the last)
    bool combo_bit = false; // Spartos: one of those leaps found something
};

// Seconds a hurt beast stays after whoever did it, counted from the last blow.
inline constexpr float kBeastGrudge = 10.0f;

// Per-kind multipliers on the ObjectiveConfig beast numbers. All guesses.
struct BeastKind {
    const char* name;
    float hp, bite, speed, aggro, reward;
    float body;  // metres from its middle to its nose as drawn: nothing stands closer to it than this
};
inline constexpr uint8_t kHydra = 4, kChimera = 5, kManticore = 6, kCyclops = 7, kHarpy = 8, kGriffin = 9, kSpartos = 10, kShade = 11, kBrood = 12, kBeastKindCount = 13;
// The Spartos, the Labyrinth's own (never above ground): it stalks, leaps with an overhead chop, and falls into bones that stand up again
// unless a shield bash scatters them. All guesses.
inline constexpr float kChopNear = 3.0f, kChopFar = 9.0f, kChopWindup = 0.75f, kChopLeap = 0.4f, kChopRadius = 2.2f, kChopCooldown = 4.0f;
inline constexpr float kChopSpent = 1.2f;   // seconds it stands open to double damage after a run of chops that hit nobody
// A run: this many leaps, each after the first gathered quickly and aimed afresh, then it draws back and flings five
// splinters of bone in a fan (they fly and strike as the manticore's quills do).
inline constexpr int kChopRun = 2;
inline constexpr float kChainWindup = 0.45f, kBoneWindup = 0.7f;
inline constexpr int kChopDamage = 28;
inline constexpr float kPileTime = 3.5f;
inline constexpr int kRisenPercent = 40;    // of its health, when it stands up again
inline constexpr float kDodgeEvery = 2.5f, kRollTime = 0.4f;  // the werewolf: seconds between rolls, and one roll
inline bool beast_flies(uint8_t k) { return k == kHarpy || k == kGriffin; }
// A flier's height off the ground by its level (two bits on the wire): down in a swoop, or high, out of a blade's reach.
inline constexpr float kFlightHeight[4] = {0.0f, 1.2f, 2.5f, 4.0f};
// The kinds a roaming beast may turn up as (the Hydra comes once, on its own).
inline constexpr uint8_t kWildKinds[] = {0, 1, 2, 3, kChimera, kManticore, kCyclops, kHarpy, kGriffin};
inline constexpr int kHydraBarsHero = 2, kHydraBarsCity = 1;  // bars of adamantium for the kill
inline constexpr float kBeastYield = 14.0f;    // m/s a beast gives ground when the Spartan walks into it: faster than he walks
inline constexpr float kHydraGirth = 1.5f;     // metres it keeps from mountains and crags, so it is not drawn inside them
inline constexpr int kHydraHide = 75;        // percent of a unit's blow that gets through its scales
inline constexpr float kFireBurst = 1.6f;      // metres round a fireball's landing that burn
inline constexpr int kFireHero = 16, kFireUnit = 35;
inline constexpr float kHydraRegrow = 10.0f;  // seconds after the last head came off
inline constexpr BeastKind kBeastKinds[kBeastKindCount] = {
    {"boar", 1.0f, 1.0f, 1.0f, 1.0f, 1.0f, 2.7f},      // the baseline
    {"wolf", 0.6f, 0.7f, 1.3f, 1.3f, 0.8f, 1.7f},      // frail but fast, notices you from afar
    {"lion", 1.7f, 1.5f, 0.95f, 0.9f, 1.6f, 2.5f},     // a tough, rewarding fight
    {"werewolf", 1.3f, 1.2f, 1.2f, 1.1f, 2.0f, 1.7f},  // fast and hard to kill; the best pay
    {"hydra", 7.5f, 1.0f, 0.7f, 1.4f, 5.0f, 3.4f},     // slow and huge; its heads grow back and it strikes all round
    {"chimera", 1.4f, 1.0f, 0.9f, 1.0f, 1.7f, 2.2f},     // breathes fire ahead of itself
    {"manticore", 1.2f, 1.0f, 1.15f, 1.1f, 1.7f, 2.2f},  // lashes with its tail from beyond the reach of jaws
    {"cyclops", 1.6f, 1.0f, 0.75f, 1.2f, 1.9f, 2.1f},    // slow; bowls a boulder from far off
    {"harpy", 0.6f, 0.7f, 1.35f, 1.3f, 1.2f, 1.2f},      // frail, quick, snatching swoops
    {"griffin", 1.5f, 1.2f, 1.2f, 1.2f, 1.9f, 1.7f},     // a long heavy stoop, then a moment on the ground
    {"spartos", 2.2f, 1.5f, 0.75f, 1.2f, 2.0f, 1.1f},    // tough and slow; leaps, and stands up again
    {"shade", 2.2f, 1.5f, 0.75f, 1.2f, 2.0f, 1.1f},      // one of the restless dead: its health, pace and bite are the event's own
    {"brood", 0.05f, 0.5f, 1.3f, 1.0f, 0.0f, 0.8f},      // Typhon's runners: anything kills one (their pace and bite are his)
};
inline const BeastKind& beast_kind(uint8_t k) { return kBeastKinds[k < kBeastKindCount ? k : 0]; }
// How far from a Spartan (middle to middle) it pulls up to strike him, so that he sees all of it: about its nose plus
// the room its height takes to fit in his view. He can still walk in to `body`, and a blade or a bash reaches as ever.
inline constexpr float kBeastStand[kBeastKindCount] = {4.2f, 3.2f, 4.5f, 3.5f, 4.3f, 4.5f, 4.3f, 5.3f, 3.2f, 5.0f, 2.6f, 2.6f, 1.6f};
inline float beast_stand(uint8_t k) { return kBeastStand[k < kBeastKindCount ? k : 0]; }
// Whether a charge or a swoop going `dir` has arrived: within `girth` of him, or about to be at its standing distance.
inline bool beast_arrives(Vec2 from, Vec2 dir, Vec2 him, uint8_t kind, float girth) {
    const Vec2 to = him - from;
    const float ahead = to.x * dir.x + to.y * dir.y, aside = to.x * dir.y - to.y * dir.x;
    return length(to) <= girth || (ahead > 0 && ahead <= beast_stand(kind) - 0.3f && aside <= girth && aside >= -girth);
}
// Metres a monster keeps from walls as it moves: less than it is drawn, save for the Hydra.
inline constexpr float kBeastGirth = 0.6f;
inline float beast_girth(const Beast& b) { return b.kind == kHydra ? kHydraGirth : kBeastGirth; }
inline float beast_radius(const Beast& b) { return b.size * (b.kind == kHydra ? 1.9f : b.kind == kCyclops ? 1.2f : b.kind == kSpartos || b.kind == kShade || b.kind == kBrood ? 0.6f : 0.9f); }  // as drawn
inline float beast_height(const Beast& b) { return b.pile > 0 ? 0.7f : b.size * (b.kind == kCyclops ? 4.4f : b.kind == kHydra ? 3.2f : 2.5f); }  // (a heap of bones is low)  // a throw above this flies over
// High on the wing: no blade reaches it, and neither does anything that bursts on the ground.
inline bool beast_aloft(const Beast& b) { return beast_flies(b.kind) && b.alt >= 2; }  // (the Spartos uses alt for its stance)
// Whether a throw passing `rise` metres above the ground under it meets the beast.
inline bool beast_at_height(const Beast& b, float rise) {
    if (!beast_flies(b.kind)) return rise <= beast_height(b);
    const float up = rise - kFlightHeight[b.alt];
    return up >= -0.4f && up <= 2.2f;
}

// Where the relic is, as it goes on the wire.
enum class RelicState : uint8_t { Loose = 0, Hero = 1, Unit = 2, Enshrined = 3 };

struct Relic {
    uint32_t id = 0;
    Vec2 pos, home;
    uint32_t carrier = 0;   // the hero who has it, 0 = none
    uint32_t bearer = 0;    // the unit carrying it, 0 = none
    int shrine = -1;        // the seat it stands enshrined for, -1 = none
    int robbed = -1;        // the seat it was taken from, until it stands somewhere again: they see the thief
    float dropped = 0;      // seconds since it was dropped away from home
    float taking = 0;       // seconds a foe has stood over an enshrined one
    RelicState state() const { return carrier ? RelicState::Hero : bearer ? RelicState::Unit : shrine >= 0 ? RelicState::Enshrined : RelicState::Loose; }
};

struct Stone {
    uint32_t id = 0;
    Vec2 pos;
    int order = 0;          // 1..3
    bool lit = false;
    std::vector<uint32_t> on;  // units standing on it last tick: only stepping on counts
};

// What the stones answer with; it moves on to the next each time they are solved.
enum class RiddleAnswer : uint8_t { Hoard = 0, Gorgon = 1, AllGods = 2 };
inline constexpr int kRiddleAnswers = 3;

}  // namespace gorgo::game
