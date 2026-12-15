// Monster behaviour data loader and spawn planner.
//
// Reads assets/behavior/monsters_*.json (schema: docs/monster-behavior.md) and
// a map's `monsters` list, and produces everything the server needs to spawn
// roaming monsters: a validated Route + AggroConfig + seeded start per roamer,
// zones for anchored hazards, and the labyrinth guardian as a separate entry.
//
// Floating point exists only in the JSON number -> integer conversion
// (metres_to_cm / seconds_to_cs). Everything in the structs below is integer,
// so the simulation never sees a double.
#pragma once

#include <cstdint>
#include <map>
#include <optional>
#include <string>
#include <vector>

#include "lair.h"
#include "wander.h"

namespace gorgo::wander {

// Metres (or seconds) -> hundredths, rounding half away from zero.
// Matches `to_cm` in tools/assets/check_behavior.py for every input that is
// not an exact .5 tie after the multiply (Python rounds ties to even; no data
// value is a tie). Returns nullopt for NaN/inf or |x| > 1e7.
std::optional<int64_t> to_hundredths(double x);

enum class Tier : uint8_t { kLegend, kHeroic, kMinor, kCommon };
enum class Gait : uint8_t { kBiped, kQuadruped, kSerpent, kWinged, kHover, kStationary, kMultiHeaded, kSwimmer };
enum class AttackKind : uint8_t { kMelee, kRanged, kCharge, kStomp, kBreath, kNone };
enum class Water : uint8_t { kNone, kShore, kSea };

const char* tier_name(Tier t);
const char* gait_name(Gait g);
const char* attack_name(AttackKind k);

struct Attack {
    AttackKind kind = AttackKind::kNone;
    uint32_t range_cm = 0;
    uint32_t windup_cs = 0;    // hundredths of a second
    uint32_t cooldown_cs = 0;
    uint32_t damage = 0;
};

struct MonsterBehavior {
    std::string name;  // entity key in the data file
    Tier tier = Tier::kCommon;
    Gait gait = Gait::kBiped;
    uint32_t patrol_cmps = 0, chase_cmps = 0, return_cmps = 0;  // speeds, cm/s
    AggroConfig aggro;       // snap_radius_cm fixed at 100; chase/return copied from the speeds
    bool anchored = false;   // patrol speed 0: no Route, aggro radius is a zone radius
    uint32_t pause_min_cs = 0, pause_max_cs = 0;  // hundredths of a second (equal when scalar)
    Attack attack;
    uint32_t health = 0;
    std::vector<std::string> terrain;  // names from map terrain_types
    std::vector<std::string> regions;  // region-id prefixes
    Water water = Water::kNone;
    bool nocturnal = false;
    uint32_t group_min = 1, group_max = 1;
    bool flock = false;
};

// Loads every `monsters_*.json` in `dir` (sorted by filename). Keys must be
// unique across files. Non-anchored entries must satisfy valid(AggroConfig,
// Route). On failure returns false and sets *err ("file: entity: problem").
bool load_behavior_dir(const std::string& dir, std::map<std::string, MonsterBehavior>& out,
                       std::string* err);

inline constexpr uint32_t kSpawnTickHz = 20;
inline constexpr uint32_t kSnapRadiusCm = 100;

struct SpawnSpec {
    uint16_t agent_id = 0;     // 1 + index in the map's monsters array
    std::string map_id;        // e.g. "talos"
    std::string species;
    std::string behavior_name; // key in the behaviour map actually used
    MonsterBehavior behavior;
    RouteConfig route_cfg;
    std::optional<Route> route;  // built from route_cfg, always engaged in a returned plan
    AggroConfig aggro;
    uint64_t seed = 0;         // per-monster seed for Route::sample / Agent
    uint16_t start_index = 0;  // waypoint the monster starts on
};

struct ZoneSpec {
    uint16_t agent_id = 0;
    std::string map_id, species, behavior_name, layer;
    Point pos;                 // cm
    uint32_t radius_cm = 0;    // = aggro radius
    MonsterBehavior behavior;
};

struct LabyrinthSpec {
    uint16_t agent_id = 0;
    std::string map_id, species, behavior_name;
    Point pos;                 // cm
    MonsterBehavior behavior;
    bool labyrinth = true;
};

// Mobile (non-anchored) monster with only a `position` and no route: it lives at
// the lair and wanders within `wander_radius_cm` (= the behaviour's tether radius)
// of it. The server picks wander targets from `seed`.
struct LairSpec {
    uint16_t agent_id = 0;
    std::string map_id, species, behavior_name, layer;
    Point pos;                     // cm, lair centre
    uint32_t wander_radius_cm = 0; // = behavior.aggro.tether_radius_cm
    uint64_t seed = 0;             // same derivation as SpawnSpec::seed
    MonsterBehavior behavior;
};

struct SpawnPlan {
    std::vector<SpawnSpec> spawns;
    std::vector<ZoneSpec> zones;
    std::vector<LabyrinthSpec> labyrinth;
    std::vector<LairSpec> lairs;
};

// Plans spawns for every monster of the map. `seed` is the match seed. A routed monster whose map entry has a
// `seed` string gets effective_route_seed(that, seed) (what map clients compute); otherwise a seed derived from
// `seed` and the agent id. Each monster must carry a string
// `behavior` field naming an entry of `behaviors` (looked up directly, no
// guessing); a missing field or unknown name is an error naming the monster id
// and the behaviour. Then: labyrinth-layer -> `labyrinth`; route -> `spawns`
// (error if the behaviour is anchored); position only -> `zones` if anchored,
// else `lairs`. Deterministic for (map, behaviors, seed).
bool plan_spawns(const std::string& map_json_path, const std::map<std::string, MonsterBehavior>& behaviors,
                 uint64_t seed, SpawnPlan& out, std::string* err);

enum class GroundKind : uint8_t { kLand, kSea };

// Builds the lair ground mask of a layered map (maps/<name>/map.json + terrain.bin): kSea = tiles of a
// `sailable` terrain type, kLand = walkable tiles that are not sailable. The terrain file's length
// must match size_tiles. Grid-format maps (proto0) have no layers and are refused.
bool load_ground_mask(const std::string& map_json_path, GroundKind kind, GroundMask& out, std::string* err);

// Lair wander for a planned lair: radius = tether, speed = patrol speed, pause = the behaviour's
// minimum pause, seed = spec.seed. `ground` is optional (nullptr: anywhere) and must outlive the result.
std::optional<LairWander> make_lair(const LairSpec& spec, const GroundMask* ground, std::string* err = nullptr);

}  // namespace gorgo::wander
