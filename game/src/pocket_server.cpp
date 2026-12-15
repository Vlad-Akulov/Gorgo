// GameServer's pocket hooks, kept out of game_server.cpp so that file stays
// small. The demo hosts one mission near the middle of the map for the whole
// match. The Argo player joins as Faction::Argo (a seat with no sim player: it
// gets only pocket messages) and is the only one who may give orders.
//
// How the pocket meets the sim (all guesses are marked in docs/pocket.md):
//  - heroes standing in the disc are the pocket's intruders;
//  - an Argo hit on an intruder hurts that hero through Sim::hurt_hero;
//  - a javelin thrown by a hero inside the disc that passes an Argo unit hurts it;
//  - during the Argo turn heroes inside the disc move at intruder_speed_pct.
#include <algorithm>
#include <cmath>

#include "gorgo/game/game_server.h"
#include "gorgo/game/pocket_host.h"

namespace gorgo::game {

namespace {
constexpr int kJavelinDamageOnArgo = 30;  // same as the javelin's damage in sim.cpp (guess: no armour)
constexpr float kUnitHitRadiusM = 1.0f;   // a javelin passing within this of a unit's cell centre hits it
}  // namespace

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

void GameServer::pocket_join_argo(uint16_t client) {
    bool taken = false;
    for (uint16_t c = 0; c < peers_.size(); ++c) taken |= c != client && peers_[c].connected && peers_[c].argo;
    if (!pocket_ || taken) {
        server_.send(client, kChannelReliable, encode_denied(DenyReason::SeatTaken));
        return;
    }
    peers_[client].argo = true;
    Welcome w;
    w.player = 255;  // no sim player
    w.faction = Faction::Argo;
    w.tick_hz = uint16_t(config_.sim.tick_hz);
    w.kleos_goal = uint16_t(config_.sim.kleos_goal);
    w.match_seconds = uint16_t(config_.sim.match_seconds);
    w.map = config_.map_name;
    w.seed = match_seed_;
    server_.send(client, kChannelReliable, encode(w));
    pocket_welcome(client);
}

void GameServer::pocket_orders(uint16_t client, const std::vector<uint8_t>& m) {
    if (!pocket_) return;
    const auto orders = decode_pocket_orders(m);
    if (!orders) return;
    pocket_->submit(*orders);
    pocket_dirty_ = true;
    (void)client;
}

// Javelins thrown by heroes inside the disc can hit Argo units: the segment from the thrower along its
// direction for the distance it travelled, against each unit's cell centre.
void GameServer::pocket_events(const std::vector<Event>& events) {
    if (!pocket_ || pocket_->mission().pocket().status() != pocket::Status::kOpen) return;
    for (const Event& e : events) {
        if (e.type != Event::Type::Fire || !pocket_->inside(to_cm(e.pos.x), to_cm(e.pos.y))) continue;
        const float len = float(e.value) / 100.0f;
        const float dl = std::sqrt(e.dir.x * e.dir.x + e.dir.y * e.dir.y);
        if (len <= 0 || dl < 1e-3f) continue;
        const Vec2 d{e.dir.x / dl, e.dir.y / dl};
        int best = -1;
        float best_t = 1e30f;
        for (unsigned u = 0; u < pocket::kMaxUnits; ++u) {
            const auto p = pocket_->unit_pos_cm(u);
            if (!p) continue;
            const float rx = float(p->first) / 100.0f - e.pos.x, ry = float(p->second) / 100.0f - e.pos.y;
            const float t = rx * d.x + ry * d.y;  // along the throw
            if (t < 0 || t > len) continue;
            const float off = std::fabs(rx * d.y - ry * d.x);
            if (off <= kUnitHitRadiusM && t < best_t) best = int(u), best_t = t;
        }
        if (best >= 0) {
            pocket_->damage_unit(unsigned(best), kJavelinDamageOnArgo);
            pocket_dirty_ = true;
        }
    }
}

void GameServer::pocket_tick() {
    if (!pocket_) return;
    const uint32_t period = std::max<uint32_t>(1, uint32_t(config_.sim.tick_hz) / PocketHost::kPocketHz);
    if (sim_->phase() != kPhaseRunning || sim_->tick_count() % period != 0) return;
    std::vector<pocket::Intruder> in;
    for (const auto& [id, h] : sim_->heroes())
        if (h.alive) in.push_back({uint16_t(id), to_cm(h.pos.x), to_cm(h.pos.y)});
    if (pocket_->step(in)) pocket_dirty_ = true;
    for (const pocket::Hit& h : pocket_->fresh_hits())
        if (h.damage > 0) sim_->hurt_hero(h.target, h.damage);
    // The turn slows heroes inside the disc, never freezes them.
    const uint32_t speed = pocket_->intruder_speed_pct();
    for (const auto& [id, h] : sim_->heroes()) sim_->set_hero_speed_pct(id, pocket_->inside(to_cm(h.pos.x), to_cm(h.pos.y)) ? int(speed) : 100);
    // About 10 Hz, or at once when something happened.
    if (!pocket_dirty_ && ++pocket_ticks_ % 2 != 0) return;
    pocket_dirty_ = false;
    const auto bytes = encode(pocket_->take_state_msg());
    for (uint16_t c = 0; c < peers_.size(); ++c)
        if (peers_[c].connected && (peers_[c].player != kNone || peers_[c].argo)) server_.send(c, kChannelReliable, bytes);
}

}  // namespace gorgo::game
