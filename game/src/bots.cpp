#include "gorgo/game/bots.h"

#include <cmath>
#include <iterator>

namespace gorgo::game {

uint16_t yaw_for(Vec2 d) {
    float a = std::atan2(d.y, d.x);
    if (a < 0) a += 2.0f * 3.14159265f;
    return uint16_t(int(std::lround(a * (65536.0f / (2.0f * 3.14159265f)))) & 0xFFFF);
}

void Bot::think(Sim& sim, uint8_t player) {
    clock_ += sim.dt();
    const Player* p = sim.player(player);
    if (!p || sim.phase() != kPhaseRunning) return;
    if (p->faction == Faction::Sparta) think_sparta(sim, player);
    else if (p->faction == Faction::Thebes) think_thebes(sim, player);
}

// ---- Thebes: raise units, gather them, send them at the Spartan ----------------------

void Bot::think_thebes(Sim& sim, uint8_t player) {
    if (clock_ < next_decision_) return;
    next_decision_ = clock_ + 0.5;
    const Player& p = *sim.player(player);

    static const UnitKind kPlan[] = {UnitKind::Runner, UnitKind::Runner, UnitKind::Shieldwall, UnitKind::Runner, UnitKind::Brute, UnitKind::Shieldwall};
    for (const auto& [id, b] : sim.buildings()) {
        if (b.kind != BuildingKind::ToothField || b.owner != player || b.queue.size() >= 2) continue;
        Command c;
        c.type = Command::Type::Sow;
        c.building = id;
        c.kind = kPlan[size_t(sow_counter_) % std::size(kPlan)];
        if (sim.command(player, c) == CommandResult::Ok) ++sow_counter_;
    }

    if (clock_ < next_orders_) return;
    next_orders_ = clock_ + 3.0;
    Command c;
    c.type = Command::Type::AttackMove;
    for (const auto& [id, u] : sim.units())
        if (u.owner == player && c.units.size() < 64) c.units.push_back(id);
    if (c.units.size() < 5) return;  // wait for a group
    // Go for the nearest Spartan Standard; otherwise toward the Spartan start.
    Vec2 goal = sim.map().start("sparta");
    float best = 1e30f;
    const Vec2 here = sim.map().start("thebes");
    for (const auto& [id, b] : sim.buildings()) {
        if (b.kind != BuildingKind::Standard) continue;
        const float d = distance(b.pos, here);
        if (d < best) best = d, goal = b.pos;
    }
    c.target = goal;
    (void)p;
    sim.command(player, c);
}

// ---- Sparta: take ground, plant, fight what comes ----------------------------------

void Bot::think_sparta(Sim& sim, uint8_t player) {
    const Player& p = *sim.player(player);
    auto hit = sim.heroes().find(p.hero);
    if (hit == sim.heroes().end() || !hit->second.alive) return;
    const Hero& h = hit->second;
    const GameMap& map = sim.map();

    HeroInput in;
    in.seq = uint32_t(sim.tick_count());

    // Nearest enemy we can see.
    const Unit* target = nullptr;
    float best = 1e30f;
    for (const auto& [id, u] : sim.units()) {
        const float d = distance(u.pos, h.pos);
        if (d >= best || d > 40.0f) continue;
        if (map.ray_distance(h.pos, normalized(u.pos - h.pos), d) < d - 0.5f) continue;
        best = d, target = &u;
    }

    if (clock_ > strafe_flip_) strafe_flip_ = clock_ + 1.2, strafe_ = -strafe_;

    if (target) {
        const Vec2 to = target->pos - h.pos;
        in.yaw = yaw_for(to);
        in.buttons = kBtnFire;
        if (best < 3.5f) in.buttons |= kBtnBash;
        // keep range: back off when close, hold when far, always strafe
        in.move_y = best < 14.0f ? int8_t(-127) : (best > 28.0f ? int8_t(60) : int8_t(0));
        in.move_x = int8_t(100 * strafe_);
        sim.set_hero_input(player, in);
        return;
    }

    // No enemy: head for the chokepoint on our side, plant a Standard there, hold.
    Vec2 goal = map.start("sparta");
    const auto chokes = map.features_of("chokepoint");
    if (!chokes.empty()) {
        const Vec2 choke = map.tile_center(chokes[0]->tx, chokes[0]->ty);
        goal = choke + normalized(map.start("sparta") - choke) * 12.0f;
    }
    goal = map.nearest_walkable(goal);

    if (distance(h.pos, goal) < 4.0f) {
        // Hold the ground, planting while we can (the sim refuses if it cannot be done).
        in.yaw = h.input.yaw;
        in.buttons = (uint32_t(clock_ * 2.0) % 2) ? kBtnPlant : 0;
        // look toward the enemy side
        in.yaw = yaw_for(map.start("thebes") - h.pos);
        sim.set_hero_input(player, in);
        return;
    }

    route_age_ += sim.dt();
    if (route_.empty() || route_index_ >= route_.size() || distance(route_goal_, goal) > 1.0f || route_age_ > 2.0) {
        route_ = map.find_path(h.pos, goal);
        route_index_ = 0;
        route_goal_ = goal;
        route_age_ = 0;
    }
    while (route_index_ < route_.size() && distance(h.pos, route_[route_index_]) < 1.2f) ++route_index_;
    if (route_index_ < route_.size()) {
        in.yaw = yaw_for(route_[route_index_] - h.pos);
        in.move_y = 127;
    }
    sim.set_hero_input(player, in);
}

}  // namespace gorgo::game
