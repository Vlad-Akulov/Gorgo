// The server's roaming neutral monsters (world/wander) as replicated entities.
//
// A MonsterHost reads a layered map's `monsters` array and assets/behavior, plans them for a match seed
// (wander::plan_spawns) and answers "where is monster i at tick t". Routed monsters follow their Route,
// lairs a LairWander, anchored ones stand. Everything is a pure function of (map, match seed, tick), so a
// client that knows the match seed (the Welcome carries it) computes the same path and a server packet only
// has to correct it. Positions are centimetres in the map's frame, which must be the sim's frame.
//
// Not simulated here (yet): aggro, chase and return. Monsters patrol; there is no target to feed an Agent.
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

private:
    struct Entry {
        uint16_t agent_id = 0;
        uint8_t kind = 0;  // 0 routed, 1 lair, 2 zone
        std::string map_id, behavior;
        wander::Point pos;
        std::optional<wander::Route> route;
        std::optional<wander::LairWander> lair;
        uint64_t seed = 0;
    };
    std::string map_json_;
    std::map<std::string, wander::MonsterBehavior> behaviors_;
    wander::GroundMask land_, sea_;
    bool have_ground_ = false;
    std::vector<Entry> entries_;
};

}  // namespace gorgo::game
