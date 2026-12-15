// Server-side players for empty seats. They use the same inputs and commands a
// person would (set_hero_input, command), so a bot can never do anything a
// human cannot; they only see the whole world instead of one screen of it.
#pragma once

#include <vector>

#include "gorgo/game/sim.h"

namespace gorgo::game {

class Bot {
public:
    // Call once per sim tick, before Sim::tick(), for a seat held by a bot.
    void think(Sim& sim, uint8_t player);

private:
    void think_sparta(Sim& sim, uint8_t player);
    void think_thebes(Sim& sim, uint8_t player);

    double clock_ = 0;
    double next_decision_ = 0;
    double next_orders_ = 0;
    int sow_counter_ = 0;
    double strafe_flip_ = 0;
    float strafe_ = 1;
    std::vector<Vec2> route_;
    size_t route_index_ = 0;
    Vec2 route_goal_;
    double route_age_ = 0;
};

uint16_t yaw_for(Vec2 direction);

}  // namespace gorgo::game
