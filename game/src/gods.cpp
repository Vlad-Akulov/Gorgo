// The Gods' Devotion and powers (gods.h).
#include <algorithm>
#include <cmath>

#include "gorgo/game/sim.h"

namespace gorgo::game {

namespace {
const PowerInfo kPowers[] = {
    {Power::LameFoot, 40, 20.0f, false, "Lame foot", "slows the Spartan hero"},
    {Power::BadHarvest, 60, 45.0f, false, "Bad harvest", "halves Theban Bronze income"},
    {Power::MarketFever, 40, 40.0f, false, "Market fever", "everything at the Exchange costs more"},
    {Power::Earthquake, 80, 30.0f, true, "Earthquake", "hurts and stuns everything in an area"},
    {Power::Summon, 70, 25.0f, true, "Summon beast", "a hostile beast appears"},
    {Power::Stillness, 60, 40.0f, false, "Stillness", "every tooth field stops raising units"},
    {Power::RouseBeasts, 50, 40.0f, false, "Rouse the beasts", "dead beasts return and every beast hunts from farther"},
    {Power::WakeMinotaur, 90, 60.0f, false, "Wake the Minotaur", "the Labyrinth's Minotaur returns now, stronger"},
    {Power::Plague, 70, 45.0f, false, "Plague", "every Theban unit loses a quarter of its health"},
    {Power::SealShrines, 50, 40.0f, false, "Seal the shrines", "every shrine rests for a minute"},
    {Power::Smite, 60, 20.0f, true, "Smite", "a bolt lands at a point after a short warning"},
};
}  // namespace

const PowerInfo* power_info(uint32_t id) {
    for (const PowerInfo& p : kPowers)
        if (uint32_t(p.id) == id) return &p;
    return nullptr;
}

// Devotion the Gods hold: the Gods seat's own purse.
double Sim::devotion() const {
    for (const Player& p : players_)
        if (p.faction == Faction::Gods) return p.devotion;
    return 0;
}

bool Sim::has_gods() const {
    for (const Player& p : players_)
        if (p.faction == Faction::Gods) return true;
    return false;
}

void Sim::add_devotion(double amount) {
    for (Player& p : players_)
        if (p.faction == Faction::Gods) p.devotion = std::clamp(p.devotion + amount, 0.0, double(config_.gods.devotion_cap));
}

// Followers are the living Theban units; they pay the Gods a trickle.
void Sim::tick_gods(float dt) {
    if (!has_gods()) return;
    int followers = 0;
    for (const auto& [id, u] : units_) followers += u.hp > 0 && players_[u.owner].faction == Faction::Thebes;
    add_devotion(double(followers) * config_.gods.per_follower_per_s * dt);
    for (float& c : god_cd_) c = std::max(0.0f, c - dt);
    lame_left_ = std::max(0.0f, lame_left_ - dt);
    harvest_left_ = std::max(0.0f, harvest_left_ - dt);
    market_left_ = std::max(0.0f, market_left_ - dt);
    stillness_left_ = std::max(0.0f, stillness_left_ - dt);
    rouse_left_ = std::max(0.0f, rouse_left_ - dt);
    // Smites land when their warning runs out.
    const GodConfig& g = config_.gods;
    for (size_t i = 0; i < smites_.size();) {
        smites_[i].left -= dt;
        if (smites_[i].left > 0) {
            ++i;
            continue;
        }
        const Vec2 at = smites_[i].pos;
        smites_.erase(smites_.begin() + long(i));
        std::vector<uint32_t> hit;
        for (auto& [id, u] : units_)
            if (u.hp > 0 && distance(u.pos, at) <= g.smite_radius) hit.push_back(id);
        for (uint32_t id : hit) damage_unit(units_[id], g.smite_unit_damage, 255);
        for (auto& [id, h] : heroes_)
            if (h.alive && !in_maze(h.pos) && distance(h.pos, at) <= g.smite_radius) damage_hero(h, g.smite_hero_damage, 0, false);
        for (auto& [id, b] : buildings_)
            if (b.hp > 0 && b.faction == Faction::Thebes && distance(b.pos, at) <= g.smite_radius) damage_building(b, g.smite_building_damage, 255);
        emit({Event::Type::GodPower, uint32_t(Power::Smite), 0, at, {}, 2});  // 2 = the bolt lands
    }
}

// A share of what a Spartan deed pays goes to the Gods as Devotion.
void Sim::gods_share(int drachma) { add_devotion(double(drachma) * config_.gods.deed_share_pct / 100.0); }

int Sim::hero_speed_pct(const Hero& h) const { return lame_left_ > 0 ? std::min(h.speed_pct, config_.gods.lame_speed_pct) : h.speed_pct; }

CommandResult Sim::god_command(uint8_t player_index, const Command& c) {
    Player& p = players_[player_index];
    if (p.faction != Faction::Gods) return CommandResult::NotAllowed;
    const PowerInfo* info = power_info(c.building);
    if (!info) return CommandResult::Invalid;
    if (info->targeted && (!std::isfinite(c.target.x) || !std::isfinite(c.target.y) || c.target.x < 0 || c.target.y < 0 || c.target.x > map_->world_width() ||
                           c.target.y > map_->world_height()))
        return CommandResult::Invalid;
    if (god_cd_[size_t(info->id)] > 0) return CommandResult::OnCooldown;
    if (p.devotion < info->cost) return CommandResult::CannotAfford;
    const GodConfig& g = config_.gods;
    int effect = 0;  // for the event: units hit, beasts summoned
    switch (info->id) {
        case Power::LameFoot: lame_left_ = g.lame_s; break;
        case Power::BadHarvest: harvest_left_ = g.harvest_s; break;
        case Power::MarketFever: market_left_ = g.market_s; break;
        case Power::Stillness: stillness_left_ = g.stillness_s; break;
        case Power::Earthquake: {
            const Vec2 at = c.target;
            std::vector<uint32_t> hit;
            for (auto& [id, u] : units_)
                if (u.hp > 0 && distance(u.pos, at) <= g.quake_radius) hit.push_back(id);
            for (uint32_t id : hit) {
                Unit& u = units_[id];
                u.stun = std::max(u.stun, g.quake_stun_s);
                u.path.clear();
                damage_unit(u, g.quake_unit_damage, 255);
                ++effect;
            }
            for (auto& [id, h] : heroes_)
                if (h.alive && !in_maze(h.pos) && distance(h.pos, at) <= g.quake_radius) damage_hero(h, g.quake_hero_damage, 0, false);
            for (auto& [id, b] : buildings_)
                if (b.hp > 0 && b.faction == Faction::Thebes && distance(b.pos, at) <= g.quake_radius) damage_building(b, g.quake_building_damage, 255);
            break;
        }
        case Power::RouseBeasts:
            rouse_left_ = g.rouse_s;
            for (auto& [id, b] : beasts_) {
                if (b.hp > 0) continue;
                b.hp = config_.objectives.beast_hp, b.pos = b.home, b.respawn = 0, b.chasing = false;
                ++effect;
            }
            break;
        case Power::WakeMinotaur:
            if (!maze_) return CommandResult::Invalid;
            ++boss_.wakes;
            if (!boss_.alive) boss_.respawn = 0;  // back at once (tick_boss)
            effect = 1;
            break;
        case Power::Plague:
            for (auto& [id, u] : units_) {
                if (u.hp <= 0) continue;
                damage_unit(u, std::max(1, stats_of(u.kind).hp * g.plague_pct / 100), 255);
                ++effect;
            }
            break;
        case Power::SealShrines:
            for (auto& [id, s] : shrines_) {
                s.cooldown = std::max(s.cooldown, g.seal_s);
                s.progress = 0;
                ++effect;
            }
            break;
        case Power::Smite:
            smites_.push_back({c.target, g.smite_delay_s});
            effect = 1;
            break;
        case Power::Summon: {
            int alive = 0;
            for (const auto& [id, b] : beasts_) alive += b.summoned && b.hp > 0;
            if (alive >= g.summon_max) return CommandResult::Invalid;
            summon_beast(map_->nearest_walkable(c.target));
            effect = 1;
            break;
        }
    }
    p.devotion -= info->cost;
    god_cd_[size_t(info->id)] = info->cooldown_s;
    emit({Event::Type::GodPower, uint32_t(info->id), player_index, c.target, {}, effect});
    return CommandResult::Ok;
}

}  // namespace gorgo::game
