// Client-side prediction of the player's own Spartan hero.
//
// Without it the hero would answer a key press only after a full round trip.
// With it the client moves the hero at once, using the very same hero_step()
// the server uses, and then checks against what the server says.
//
// How reconciliation works:
//   * Each local tick stamps an input with the next sequence number, applies it
//     to the predicted body, and remembers it.
//   * The server applies the inputs in sequence order, one per tick, and
//     reports in the hero's snapshot state the seq of the last one it applied
//     together with the movement state after it (HeroState::input_seq etc.).
//   * On a snapshot the client takes that server state, drops the inputs it
//     covers, and replays the remaining ones (those still in flight) on top.
//     The result is where the hero should be now, if the server is right.
//   * If that differs from where the client thinks the hero is by a small
//     amount, the client switches to the replayed state but keeps showing the
//     old position and slides to the new one over about 100 ms; a large
//     difference (blocked by something the client could not know, respawn,
//     a long stall) is a snap.
// Movement is a function of the input sequence only, never of arrival times,
// so when no input is lost the replayed state equals the predicted one exactly
// (to the centimetre the snapshot carries) and there is nothing to correct.
#pragma once

#include <cstdint>
#include <deque>
#include <memory>

#include "gorgo/game/sim.h"

namespace gorgo::game {

struct PredictedHero {
    Vec2 pos;       // metres, including the smoothing offset
    float z = 0;    // metres
    uint32_t seq = 0;       // newest input applied locally
    float correction_m = 0; // how far the last reconcile moved the hero (before smoothing)
    bool alive = true;
    float bash_cd = 0;      // seconds until the next bash
    bool dashing = false;
};

class HeroPredictor {
public:
    static constexpr size_t kHistory = 128;           // two seconds of inputs at 60 Hz
    static constexpr float kSnapMeters = 1.5f;        // larger disagreements are not smoothed
    static constexpr float kDeadbandMeters = 0.02f;   // smaller ones are ignored (snapshot rounding)
    static constexpr float kSmoothingSeconds = 0.04f; // time constant of the slide; about 100 ms to nearly vanish

    HeroPredictor(std::shared_ptr<const GameMap> map, double tick_hz);

    // The Labyrinth's map (local coordinates), so a hero inside it is predicted against the maze's walls.
    void set_maze(std::shared_ptr<const GameMap> maze) { maze_ = std::move(maze); }

    // Stamps `input` with the next sequence number and applies it to the
    // predicted hero. Returns the stamped input, to be sent to the server.
    HeroInput step(HeroInput input);

    // Reconciles with the server's state for this hero.
    void reconcile(const HeroState& server);

    // Lets the smoothing offset decay by `dt` seconds of real time.
    void advance_view(double dt);

    bool ready() const { return ready_; }
    PredictedHero view() const;
    // Largest correction applied since construction, for tests and debug displays.
    float max_correction() const { return max_correction_; }
    uint32_t last_seq() const { return next_seq_ - 1; }
    void reset();

private:
    struct Entry {
        uint32_t seq;
        HeroInput input;
    };

    std::shared_ptr<const GameMap> map_, maze_;
    float dt_;
    HeroBody body_;
    Vec2 offset_;
    float offset_z_ = 0;
    std::deque<Entry> history_;
    uint32_t next_seq_ = 1;
    bool ready_ = false, alive_ = true, stone_ = false;
    int speed_pct_ = 100;  // the server's latest slow for this hero (HeroState::slow_pct)
    float last_correction_ = 0, max_correction_ = 0;
};

HeroBody body_from_state(const HeroState& s);

}  // namespace gorgo::game
