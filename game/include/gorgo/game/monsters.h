// The server's roaming neutral monsters (world/wander) as replicated entities.
//
// A MonsterHost reads a layered map's `monsters` array and assets/behavior, plans them for a match seed
// (wander::plan_spawns) and answers "where is monster i at tick t". Routed monsters follow their Route,
// lairs a LairWander, anchored ones stand. Everything is a pure function of (map, match seed, tick), so a
// client that knows the match seed (the Welcome carries it) computes the same path and a server packet only
// has to correct it. Positions are centimetres in the map's frame, which must be the sim's frame.
//
// Aggro: step() is called once per 20 Hz tick with the things a monster may hunt (living heroes, units). A routed
// monster runs a wander::Agent (patrol / chase / return by the behaviour's aggro radii, leash, tether and speeds),
// a lair monster the same machine around its lair schedule, an anchored one stands and strikes what comes in range.
// A monster in chase swings its attack (wind-up, then damage if the target is still within reach, then cooldown),
// all from assets/behavior `attack`. While nothing is engaged state() is still a pure function of (seed, tick), so
// clients predict patrol and only chase/return/swing need the server's packets.
#pragma once

#include <cstdint>
#include <map>
#include <memory>
#include <optional>
#include <string>
#include <vector>

#include "gorgo/game/schema.h"
#include "behavior.h"

namespace gorgo::game {

class MonsterHost {
public:
    MonsterHost() = default;
    MonsterHost(const MonsterHost&) = delete;  // agents point into their own entry
    MonsterHost& operator=(const MonsterHost&) = delete;
    // Loads the behaviour data and the map's monster list; plans for seed 0 until reset() is called.
    static std::shared_ptr<MonsterHost> load(const std::string& map_json, const std::string& behavior_dir, std::string* err);

    // Plans every monster for a match. Deterministic for (map, behaviours, match_seed).
    bool reset(uint64_t match_seed, std::string* err = nullptr);

    size_t size() const { return entries_.size(); }
    uint16_t agent_id(size_t i) const { return entries_[i].agent_id; }
    const std::string& map_id(size_t i) const { return entries_[i].map_id; }
    const std::string& behavior_name(size_t i) const { return entries_[i].behavior; }
    // State of monster i at a wander tick (20 Hz).
    MonsterState state(size_t i, uint64_t tick20) const;

    // Something a monster can hunt: a hero or a unit, in centimetres.
    struct Target {
        uint32_t id = 0;
        bool hero = false;
        wander::Point pos;
    };
    // A landed attack for the caller to apply to the sim.
    struct Hit {
        uint32_t target = 0;
        bool hero = false;
        int damage = 0;
        uint16_t agent_id = 0;
    };
    // Advances every monster to `tick20` (one tick at a time, so call it each tick; a jump is stepped through,
    // at most 400 ticks) and returns the hits that landed. Resetting restarts at tick 0.
    std::vector<Hit> step(uint64_t tick20, const std::vector<Target>& targets);
    // Percent of the data's attack damage that lands (the data is in HP, a hero has 100). Default 100.
    void set_damage_pct(int pct) { damage_pct_ = pct; }
    // Mode of monster i right now (wander::Mode as int) and whether it is winding up a strike.
    int mode(size_t i) const { return entries_[i].mode; }

private:
    struct Entry {
        uint16_t agent_id = 0;
        uint8_t kind = 0;  // 0 routed, 1 lair, 2 zone
        std::string map_id, behavior;
        wander::Point pos;
        std::optional<wander::Route> route;
        std::optional<wander::LairWander> lair;
        uint64_t seed = 0;
        wander::MonsterBehavior beh;
        const wander::GroundMask* ground = nullptr;
        std::optional<wander::Agent> agent;  // routed monsters
        // Lair chase state (Q8 cm), used while mode != 0; routed ones read it from the Agent instead.
        int64_t qx = 0, qy = 0;
        uint16_t heading = 0;
        bool moving = false;
        int mode = 0;                 // wander::Mode
        MonsterState cur;             // dynamic state while mode != 0
        int cooldown = 0, windup = 0; // ticks left
        uint32_t wtarget = 0;
        bool whero = false;
        wander::Point here;           // where it was after the last step
    };
    void step_lair(Entry& e, uint64_t tick, const Target* t);
    MonsterState pure_state(const Entry& e, uint64_t tick20) const;
    std::string map_json_;
    std::map<std::string, wander::MonsterBehavior> behaviors_;
    wander::GroundMask land_, sea_;
    bool have_ground_ = false;
    std::vector<Entry> entries_;
    uint64_t stepped_ = 0;
    int damage_pct_ = 100;
};

}  // namespace gorgo::game
