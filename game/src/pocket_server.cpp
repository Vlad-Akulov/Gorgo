// GameServer's pocket hooks, kept out of game_server.cpp so that file stays
// small. The demo hosts one mission near the middle of the map for the whole
// match; any seated human may give the Argo orders (a guess: there is no Argo
// seat yet). Real-time damage to Argo units and Argo hits on sim entities are
// not connected yet, see docs/pocket.md.
#include <algorithm>

#include "gorgo/game/game_server.h"
#include "gorgo/game/pocket_host.h"

namespace gorgo::game {

void GameServer::pocket_reset() {
    pocket_.reset();
    pocket_ticks_ = 0;
    pocket_dirty_ = false;
    if (!config_.pocket_demo) return;
    // A little off the centre so it is not on the chokepoint (guess).
    const int32_t x = to_cm(map_->world_width() * 0.5f + 24.0f);
    const int32_t y = to_cm(map_->world_height() * 0.5f);
    pocket_ = PocketHost::create(0x9E3779B97F4A7C15ull * (matches_started_ + 1), x, y);
}

void GameServer::pocket_welcome(uint16_t client) {
    if (pocket_) server_.send(client, kChannelReliable, encode(pocket_->arena_msg()));
}

void GameServer::pocket_orders(uint16_t client, const std::vector<uint8_t>& m) {
    if (!pocket_) return;
    const auto orders = decode_pocket_orders(m);
    if (!orders) return;
    pocket_->submit(*orders);
    pocket_dirty_ = true;  // everyone sees the new queue's effects at the next state message
    (void)client;
}

void GameServer::pocket_tick() {
    if (!pocket_) return;
    const uint32_t period = std::max<uint32_t>(1, uint32_t(config_.sim.tick_hz) / PocketHost::kPocketHz);
    if (sim_->phase() != kPhaseRunning || sim_->tick_count() % period != 0) return;
    std::vector<pocket::Intruder> in;
    for (const auto& [id, h] : sim_->heroes())
        if (h.alive) in.push_back({uint16_t(id), to_cm(h.pos.x), to_cm(h.pos.y)});
    if (pocket_->step(in)) pocket_dirty_ = true;
    // About 10 Hz, or at once when something happened.
    if (!pocket_dirty_ && ++pocket_ticks_ % 2 != 0) return;
    pocket_dirty_ = false;
    const auto bytes = encode(pocket_->take_state_msg());
    for (uint16_t c = 0; c < peers_.size(); ++c)
        if (peers_[c].connected && peers_[c].player != kNone) server_.send(c, kChannelReliable, bytes);
}

}  // namespace gorgo::game
