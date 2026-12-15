// GameServer's Labyrinth hooks (kept out of game_server.cpp, like the pocket's). The layer is a second tile map the
// Sim knows (Sim::set_maze); this file builds it for the match, runs the Minotaur at 20 Hz against the heroes inside,
// and replicates the Minotaur as a monster entity (MonsterState::kind 3) in the shifted world frame.
//
//  - A hero enters and leaves on its own: Use at a portal (Sim::use_portal). Nothing pulls a hero in.
//  - The Minotaur kills a hero it catches (Sim::hurt_hero, no Kleos for Thebes: a monster kill; guess) and grows
//    stronger with every catch (nav.h levels).
//  - The first time each hero steps into the 5x5 chamber it earns the Spartans `maze_chamber_kleos` (guess).
#include <algorithm>

#include "gorgo/game/game_server.h"
#include "gorgo/game/maze_host.h"

namespace gorgo::game {

void GameServer::maze_reset() {
    maze_.reset();
    maze_entity_ = 0;
    if (!config_.maze) return;
    maze_ = std::make_shared<MazeHost>(match_seed_, config_.maze_season);
    if (!maze_->map()) {
        maze_.reset();
        return;
    }
    maze_entity_ = sim_->reserve_ids(1);
    const std::vector<Vec2> inside = maze_->entrance_positions();
    std::vector<Vec2> surface = config_.maze_gates;
    if (surface.empty()) {  // around the chokepoint, one per entrance (guess: placement is the map's job later)
        Vec2 c = {map_->world_width() * 0.5f, map_->world_height() * 0.5f};
        if (auto f = map_->features_of("chokepoint"); !f.empty()) c = map_->tile_center(f[0]->tx, f[0]->ty);
        const Vec2 offs[6] = {{0, -16}, {0, 16}, {-16, -16}, {16, -16}, {16, 16}, {-16, 16}};
        for (const Vec2& o : offs) surface.push_back(map_->nearest_walkable(c + o));
    }
    std::vector<MazePortal> portals;
    for (size_t i = 0; i < inside.size() && i < surface.size(); ++i) portals.push_back({surface[i], inside[i]});
    sim_->set_maze(maze_->map(), std::move(portals));
}

void GameServer::maze_tick() {
    if (!maze_ || sim_->phase() != kPhaseRunning) return;
    const uint64_t every = std::max<uint64_t>(1, uint64_t(config_.sim.tick_hz / 20.0));
    if (sim_->tick_count() % every != 0) return;
    std::vector<MazeHost::Body> bodies;
    for (const auto& [id, h] : sim_->heroes())
        if (h.alive && h.shield <= 0 && in_maze(h.pos)) bodies.push_back({id, h.pos, h.javelin_cd > kJavelinPeriod * 0.5f || h.dash_left > 0});
    const MazeHost::Outcome out = maze_->step(bodies);
    for (uint32_t id : out.caught) sim_->hurt_hero(id, 100000, 0);
    for ([[maybe_unused]] uint32_t id : out.reached) sim_->award_kleos(Faction::Sparta, config_.maze_chamber_kleos);
}

void GameServer::maze_publish() {
    if (!maze_) return;
    uint8_t buf[net::kMaxEntityStateSize];
    const MonsterState s = maze_->monster_state();
    s.pack(std::span<uint8_t>(buf, net::kMaxEntityStateSize));
    upsert(maze_entity_, kTypeMonster, buf, kMonsterStateSize, {from_cm(s.x_cm), from_cm(s.y_cm)}, 0, Faction::None);
}

}  // namespace gorgo::game
