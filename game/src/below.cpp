// The Gods cast what stands on the ground into the Labyrinth, and what becomes of units down there
// (docs/features/cast-below.md). The Labyrinth's map lies at kMazeWorldX in the world frame, so everything a unit
// does on the ground goes through these helpers, which pick the map its position belongs to.
#include <algorithm>
#include <cmath>

#include "gorgo/game/sim.h"

namespace gorgo::game {

namespace {
const Vec2 kShift{kMazeWorldX, 0};
constexpr float kOutReach = 3.5f;  // this near a gate or the green exit, a unit climbs out
}  // namespace

bool Sim::open_at(Vec2 p) const { return maze_ && in_maze(p) ? maze_->walkable(p - kShift) : map_->walkable(p); }

Vec2 Sim::nearest_open(Vec2 p) const { return maze_ && in_maze(p) ? maze_->nearest_walkable(p - kShift) + kShift : map_->nearest_walkable(p); }

Vec2 Sim::slide(Vec2 pos, Vec2 delta, float radius) const {
    if (maze_ && in_maze(pos)) return maze_->move_and_slide(pos - kShift, delta, radius) + kShift;
    return map_->move_and_slide(pos, delta, radius);
}

Vec2 Sim::push_clear(Vec2 p, float radius) const { return maze_ && in_maze(p) ? maze_->push_out(p - kShift, radius) + kShift : map_->push_out(p, radius); }

float Sim::sight(Vec2 from, Vec2 dir, float range) const {
    return maze_ && in_maze(from) ? maze_->ray_distance(from - kShift, dir, range) : map_->ray_distance(from, dir, range);
}

std::vector<Vec2> Sim::path_between(Vec2 from, Vec2 to, float radius) const {
    if (!maze_ || !in_maze(from)) return map_->find_path(from, to, radius);
    std::vector<Vec2> path = maze_->find_path(from - kShift, to - kShift, radius);
    for (Vec2& p : path) p = p + kShift;
    return path;
}

// Everyone inside the ring falls, whatever their side: units (the nearest `cast_max` of them) and the Spartan.
int Sim::cast_below(Vec2 at) {
    const GodConfig& g = config_.gods;
    if (!maze_ || maze_pits_.empty()) return 0;
    const Vec2 pit = maze_pits_[size_t(casts_++) % maze_pits_.size()];
    std::vector<std::pair<float, uint32_t>> caught;
    for (const auto& [id, u] : units_)
        if (u.hp > 0 && !gods_spare(u.owner) && !in_maze(u.pos) && distance(u.pos, at) <= g.cast_radius) caught.push_back({distance(u.pos, at), id});
    std::sort(caught.begin(), caught.end());
    if (caught.size() > size_t(g.cast_max)) caught.resize(size_t(g.cast_max));
    int fell = 0;
    for (const auto& [d, id] : caught) {
        Unit& u = units_[id];
        const float a = float(fell) * 2.4f, r = 0.45f * std::sqrt(float(fell));  // a huddle, not a stack
        u.pos = u.seen = nearest_open(pit + Vec2{std::cos(a), std::sin(a)} * r);
        u.order = Unit::Order::Idle;
        u.path.clear(), u.path_index = 0, u.target = 0, u.escort = 0, u.resume_attack_move = false;
        u.windup = u.rush_left = u.stall = u.lost = 0;
        u.stun = g.cast_stun_s;
        ++fell;
    }
    for (auto& [id, u] : units_)  // nobody walks with a Trader into the dark
        if (const Unit* cart = u.escort ? find_unit(u.escort) : nullptr; cart && in_maze(cart->pos) != in_maze(u.pos)) u.escort = 0;
    for (auto& [id, h] : heroes_) {
        if (!h.alive || h.shield > 0 || gods_spare(h.owner) || in_maze(h.pos) || distance(h.pos, at) > g.cast_radius) continue;
        h.pos = pit, h.vel = {}, h.dash_left = 0;
        h.z = h.vz = 0;
        ++fell;
    }
    return fell;
}

bool Sim::heal_unit(uint32_t unit_id) {
    const auto it = units_.find(unit_id);
    if (it == units_.end() || it->second.hp <= 0) return false;
    Unit& u = it->second;
    const int full = stats_of(u.kind).hp + unit_hp_bonus(u.owner, u.kind);
    if (u.hp >= full) return false;
    u.hp = full;
    return true;
}

void Sim::unit_finds(uint32_t unit_id, int silver) {
    const auto it = units_.find(unit_id);
    if (it == units_.end() || it->second.owner >= players_.size()) return;
    players_[it->second.owner].bronze += silver;
    emit({Event::Type::ObjectiveDone, unit_id, it->second.owner, it->second.pos, {}, silver});
}

// A unit under the ground: it climbs out at a gate or the green exit, is mauled if the Minotaur reaches it, and one left
// without orders sets off for the nearest way out by itself. False when the unit is no longer below (or is dead).
bool Sim::tick_below(Unit& u, float dt) {
    const GodConfig& g = config_.gods;
    std::vector<Vec2> ways;
    for (const MazePortal& p : portals_) ways.push_back(p.inside);
    if (maze_exit_open_) ways.push_back(maze_exit_);
    Vec2 nearest = u.pos;
    float best = 1e30f;
    for (size_t i = 0; i < ways.size(); ++i) {
        const float d = distance(u.pos, ways[i]);
        if (d < best) best = d, nearest = ways[i];
        if (d > kOutReach) continue;
        // Out: by the gate it found, or by any of them from the green exit.
        const Vec2 door = portals_[i < portals_.size() ? i : size_t(u.id) % portals_.size()].surface;
        u.pos = u.seen = map_->nearest_walkable(door);
        u.order = Unit::Order::Idle;
        u.path.clear(), u.path_index = 0, u.target = 0, u.lost = 0;
        return false;
    }
    if (boss_.alive && distance(u.pos, boss_.pos) <= g.cast_minotaur_reach) {
        u.maul += dt * g.cast_minotaur_dps;
        if (const int bite = int(u.maul); bite > 0) {
            u.maul -= float(bite);
            damage_unit(u, bite, 255);
            if (u.hp <= 0) return false;
        }
    }
    // An order that leads out of the Labyrinth (a city's own errands) cannot be walked from here.
    if ((u.order == Unit::Order::Move || u.order == Unit::Order::AttackMove) && !in_maze(u.goal)) u.order = Unit::Order::Idle, u.path.clear();
    u.lost = u.order == Unit::Order::Idle ? u.lost + dt : 0;
    if (u.lost >= g.cast_lost_s && !ways.empty()) {
        u.order = Unit::Order::Move;
        u.goal = nearest;
        u.path.clear(), u.path_index = 0, u.repath_in = 0, u.stall = u.stall_clock = 0, u.stall_ref = u.pos;
        u.lost = 0;
    }
    return true;
}

}  // namespace gorgo::game
