// Daedalus, the maze keeper (docs/prototype.md, "Daedalus"): a seat without a hero. It sets hidden traps in the
// Labyrinth, can wake the Minotaur a level stronger, and earns Kleos from every second intruders spend inside.
#include <algorithm>
#include <cmath>

#include "gorgo/game/sim.h"

namespace gorgo::game {

bool Sim::has_daedalus() const {
    for (const Player& p : players_)
        if (p.faction == Faction::Daedalus) return true;
    return false;
}

// Commands ride the Trade command type (the merchants' seat uses it too; the seat decides): `building` = the action,
// `target` = the maze cell (x, y). Actions: 1 spike (damage), 2 snare (holds him), 3 alarm (loud to the Minotaur),
// 6 echo (a phantom noise in the cell: the Minotaur goes to look, and a catch anywhere pays him Kleos), 4 roar (the Minotaur a level stronger; the cell is ignored), 5 lure: a fake Thread Shard that looks like a real one to
// everyone; whoever takes it is speared, snared and made loud at once, and Kleos is his.
CommandResult Sim::daedalus_command(uint8_t player_index, const Command& c) {
    Player& p = players_[player_index];
    if (p.faction != Faction::Daedalus) return CommandResult::NotAllowed;
    const DaedalusConfig& d = config_.daedalus;
    if (!maze_) return CommandResult::Invalid;
    const int action = int(c.building);
    if (action == 4) {
        if (p.bronze < d.roar_cost) return CommandResult::CannotAfford;
        p.bronze -= d.roar_cost;
        ++boss_.wakes;
        if (!boss_.alive) boss_.respawn = 0;
        return CommandResult::Ok;
    }
    if (action < 1 || action > 6 || !std::isfinite(c.target.x) || !std::isfinite(c.target.y)) return CommandResult::Invalid;
    const int cx = int(std::lround(c.target.x)), cy = int(std::lround(c.target.y));
    if (cx < 0 || cy < 0 || cx > 40 || cy > 40) return CommandResult::Invalid;
    const Vec2 local{4.0f * float(cx) + 2.5f, 4.0f * float(cy) + 2.5f};
    if (!maze_->walkable(local)) return CommandResult::Invalid;
    const Vec2 at{local.x + kMazeWorldX, local.y};
    if (action == 6) {  // Echo: a noise the Minotaur goes to see (not a trap, so not counted among them)
        if (int(echoes_.size()) >= d.echo_max) return CommandResult::Invalid;
        if (p.bronze < d.echo_cost) return CommandResult::CannotAfford;
        p.bronze -= d.echo_cost;
        Echo e;
        e.id = new_id();
        e.pos = at;
        e.left = d.echo_s;
        echoes_.push_back(e);
        return CommandResult::Ok;
    }
    if (int(traps_.size()) >= d.trap_max) return CommandResult::Invalid;
    for (const Trap& t : traps_)
        if (distance(t.pos, at) < 1.0f) return CommandResult::Invalid;  // one to a cell
    const int cost = action == 1 ? d.spike_cost : (action == 2 ? d.snare_cost : (action == 3 ? d.alarm_cost : d.lure_cost));
    if (p.bronze < cost) return CommandResult::CannotAfford;
    p.bronze -= cost;
    Trap t;
    t.id = new_id();
    t.pos = at;
    t.kind = uint8_t(action == 5 ? 4 : action);  // action 5 = the lure, stored as kind 4
    traps_.push_back(t);
    return CommandResult::Ok;
}

void Sim::tick_daedalus(float dt) {
    if (!has_daedalus()) return;
    const DaedalusConfig& d = config_.daedalus;
    int inside = 0;
    for (Echo& e : echoes_) e.left -= dt;
    echoes_.erase(std::remove_if(echoes_.begin(), echoes_.end(), [](const Echo& e) { return e.left <= 0; }), echoes_.end());
    for (auto& [id, h] : heroes_) {
        if (!h.alive || !in_maze(h.pos)) continue;
        ++inside;
        for (size_t i = 0; i < traps_.size();) {  // a trap goes off once, when a hero comes within reach
            const Trap& t = traps_[i];
            if (distance(t.pos, h.pos) > d.trap_reach_m) {
                ++i;
                continue;
            }
            if (t.kind == 4) {
                damage_hero(h, d.spike_damage, 0, false);
                h.snare_left = d.snare_s;
                h.alarm_left = d.alarm_s;
                add_kleos(Faction::Daedalus, d.lure_kleos);
                traps_.erase(traps_.begin() + std::ptrdiff_t(i));
                continue;
            }
            if (t.kind == 1) damage_hero(h, d.spike_damage, 0, false);
            else if (t.kind == 2) h.snare_left = d.snare_s;
            else h.alarm_left = d.alarm_s;
            add_kleos(Faction::Daedalus, d.trap_kleos);
            traps_.erase(traps_.begin() + std::ptrdiff_t(i));
        }
    }
    for (Player& p : players_) {
        if (p.faction != Faction::Daedalus) continue;
        p.bronze = std::min(d.cap, p.bronze + (d.base_regen_per_s + d.per_intruder_per_s * inside) * double(dt));
    }
    intruder_seconds_ += double(inside) * double(dt);
    while (intruder_seconds_ >= d.intruder_s_per_kleos) {
        intruder_seconds_ -= d.intruder_s_per_kleos;
        add_kleos(Faction::Daedalus, 1);
    }
}

}  // namespace gorgo::game
