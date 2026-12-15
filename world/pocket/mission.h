// Mission spawning for the Argo pocket: a pure function of (seed, site) builds
// the arena (walls, cover, the Argo's landing zone, the objective) and a
// Mission tracks the objective. See docs/pocket.md, "Missions".
#pragma once

#include <cstdint>
#include <optional>
#include <span>
#include <utility>
#include <vector>

#include "pocket.h"

namespace gorgo::pocket {

struct Arena {
    std::vector<uint8_t> blocked, cover;               // kGrid*kGrid each
    std::vector<std::pair<uint8_t, uint8_t>> starts;   // one per Argo unit
    uint8_t objective_x = kGrid / 2, objective_y = kGrid / 2;
    uint8_t landing_dir = 0;                           // 0..7 compass, clockwise from north
};

// Pure and deterministic. Guarantees: every walkable cell is connected to the
// objective; starts and objective are walkable; 5x5 around the objective and
// around the landing zone are clear; units 1..kMaxUnits.
Arena generate_arena(uint64_t seed, const Config& cfg, unsigned units);

struct MissionSpec {
    uint64_t seed = 0;
    int32_t site_x_cm = 0, site_y_cm = 0;   // world position of the site
    uint64_t open_tick = 0;
    unsigned units = 4;
    uint32_t objective_turns = 2;           // Argo turns in a row holding the objective
};

class Mission {
public:
    static std::optional<Mission> spawn(const MissionSpec& spec, Config cfg = {});

    StepEvents step(std::span<const Intruder> intruders);
    Pocket& pocket() { return pocket_; }
    const Pocket& pocket() const { return pocket_; }
    const Arena& arena() const { return arena_; }
    uint32_t turns_held() const { return held_; }
    // The objective is contested while any real-time player stands within this many cells of it.
    static constexpr int kContestCells = 3;

private:
    Mission(Pocket p, Arena a, uint32_t need) : pocket_(std::move(p)), arena_(std::move(a)), need_(need) {}
    Pocket pocket_;
    Arena arena_;
    uint32_t need_ = 2, held_ = 0;
};

}  // namespace gorgo::pocket
