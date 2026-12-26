// The old buildings strewn about the map (docs/features/scenery.md): village houses, their watch-towers, the ruins at
// the sanctuaries and the broken gate at the pass. Each does one small thing for every side. Numbers are in SceneryConfig.
#include <algorithm>

#include "gorgo/game/sim.h"

namespace gorgo::game {

void Sim::init_scenery() {
    const SceneryConfig& c = config_.scenery;
    const auto add = [&](SiteKind kind, Vec2 pos) {
        Site s;
        s.id = new_id();
        s.kind = kind;
        s.pos = pos;
        sites_.push_back(s);
    };
    // A watch-tower makes a village of the houses round it.
    for (const auto& t : map_->landmarks()) {
        if (t.kind != "watch_tower") continue;
        std::vector<Vec2> doors;
        for (const auto& h : map_->landmarks())
            if (h.kind == "athenian_house" && distance(h.pos, t.pos) <= c.village_span) doors.push_back(h.pos);
        if (!doors.empty()) add(SiteKind::Village, t.pos), sites_.back().doors = doors;
        add(SiteKind::Tower, t.pos);
    }
    for (const Feature* f : map_->features_of("sanctuary")) add(SiteKind::Ruin, map_->tile_center(f->tx, f->ty));
}

std::vector<Vec2> Sim::scenery_places() const {
    std::vector<Vec2> out = gates_;
    for (const Site& s : sites_) {
        if (!is_old_building(s.kind)) continue;
        if (s.doors.empty()) out.push_back(s.pos);
        else out.insert(out.end(), s.doors.begin(), s.doors.end());
    }
    for (const GameMap::Block& b : map_->fixed_blocks()) out.push_back(b.pos);  // the port's stoa, crane and shacks
    return out;
}

bool Sim::in_gate(Vec2 p) const {
    for (const Vec2 g : gates_)
        if (distance(p, g) <= config_.scenery.gate_radius) return true;
    return false;
}

bool Sim::at_site(const Site& s, Vec2 p) const {
    const SceneryConfig& c = config_.scenery;
    if (s.kind == SiteKind::Village) return std::any_of(s.doors.begin(), s.doors.end(), [&](Vec2 d) { return distance(p, d) <= c.door_radius; });
    return distance(p, s.pos) <= (s.kind == SiteKind::Tower ? c.tower_radius : s.kind == SiteKind::Mouth ? c.mouth_radius : c.ruin_radius);
}

// Villages and ruins answer whoever steps in (a picket standing there collects nothing); a tower must be climbed.
void Sim::tick_scenery(float dt) {
    const SceneryConfig& c = config_.scenery;
    for (Player& p : players_) p.delve_cd = std::max(0.0f, p.delve_cd - dt);
    for (Site& s : sites_) {
        s.rest = std::max(0.0f, s.rest - dt);
        s.view_left = std::max(0.0f, s.view_left - dt);
        if (s.view_left <= 0) s.watcher = kNoWatcher;
        std::vector<uint32_t> now;
        std::vector<std::pair<uint32_t, uint8_t>> here;  // {who, whose}: units first, then the Spartan
        for (const auto& [id, u] : units_)
            if (u.hp > 0 && u.owner < players_.size() && at_site(s, u.pos)) here.push_back({id, u.owner});
        for (const auto& [id, h] : heroes_)
            if (h.alive && !in_maze(h.pos) && at_site(s, h.pos)) here.push_back({id, h.owner});
        for (const auto& [id, who] : here) now.push_back(id);

        if (s.kind == SiteKind::Tripod) {
            for (const auto& [id, who] : here)
                if (s.view_left > 0 && take_tripod(s, who)) break;
        } else if (s.kind == SiteKind::Mouth) {
            // The first city or Corinthian unit there with its turn come round; it must stay a moment.
            const auto it = std::find_if(here.begin(), here.end(), [&](const auto& v) {
                const Faction f = players_[v.second].faction;
                return (f == Faction::Thebes || f == Faction::Athens || f == Faction::Merchants) && players_[v.second].delve_cd <= 0;
            });
            if (s.rest > 0 || it == here.end() || pigs()) s.climb = 0;
            else if ((s.climb += dt) >= c.mouth_wait_s) delve_mouth(s, it->second);
        } else if (s.kind == SiteKind::Tower) {
            if (s.rest > 0 || here.empty() || pigs()) {
                s.climb = 0;
            } else if ((s.climb += dt) >= c.climb_s) {
                look_out(s, here.back().second);  // the Spartan, if he is among them
            }
        } else if (s.rest <= 0 && !pigs()) {
            for (const auto& [id, who] : here)
                if (std::find(s.on.begin(), s.on.end(), id) == s.on.end() && (s.kind == SiteKind::Village ? visit_village(s, who) : search_ruin(s, who))) break;
        }
        s.on = std::move(now);
    }
    std::erase_if(sites_, [](const Site& s) { return s.kind == SiteKind::Tripod && s.view_left <= 0; });
}

// Every view is told what a building gave, and to whom.
void Sim::found(const Site& s, uint8_t player, int got) {
    if (is_old_building(s.kind)) pact_progress(player, PactTask::Visit);
    emit({Event::Type::SceneryFound, s.id, player, s.pos, {}, scenery_value(s.kind, got)});
}

// The silver on a city's offering tripod, for the Spartan or a Corinthian, once.
bool Sim::take_tripod(Site& s, uint8_t player) {
    Player& p = players_[player];
    const SceneryConfig& c = config_.scenery;
    int got = 0;
    if (p.faction == Faction::Sparta) pay_spartan(player, c.tripod_drachma, 0, "tripod"), got = c.tripod_drachma;
    else if (p.faction == Faction::Merchants) p.bronze += double(c.tripod_silver), got = c.tripod_silver;
    else return false;
    s.view_left = 0;
    found(s, player, got);
    return true;
}

// The people in the houses. False when they have nothing this side can use, and they wait for the next caller.
bool Sim::visit_village(Site& s, uint8_t player) {
    const SceneryConfig& c = config_.scenery;
    Player& p = players_[player];
    int got = 0;
    switch (p.faction) {
        case Faction::Thebes:
        case Faction::Athens:  // a villager comes to town as a Worker
            if (population(player) >= population_cap(player)) return false;
            spawn_unit(player, UnitKind::Worker, s.doors.front() + Vec2{0.0f, c.door_radius});
            got = 1;
            break;
        case Faction::Merchants: p.bronze += double(c.village_silver), got = c.village_silver; break;  // they buy wares
        case Faction::Sparta: {  // bread and bound wounds
            Hero* h = hero_of(player);
            if (!h || h->hp >= hero_max_hp(player)) return false;
            got = hero_max_hp(player) - h->hp;
            h->hp = hero_max_hp(player);
            break;
        }
        default: return false;
    }
    s.rest = c.village_rest_s;
    found(s, player, got);
    return true;
}

// What was left on the old altar, for the first to come.
bool Sim::search_ruin(Site& s, uint8_t player) {
    const SceneryConfig& c = config_.scenery;
    Player& p = players_[player];
    int got = 0;
    switch (p.faction) {
        case Faction::Sparta: pay_spartan(player, c.ruin_drachma, 0, "ruin"), got = c.ruin_drachma; break;
        case Faction::Thebes: p.wood += double(c.ruin_wood), got = c.ruin_wood; break;
        case Faction::Athens:
        case Faction::Merchants: p.bronze += double(c.ruin_silver), got = c.ruin_silver; break;
        default: return false;
    }
    s.rest = c.ruin_rest_s;
    found(s, player, got);
    return true;
}

// Something from just inside the dark. A Spartan down there keeps them out.
bool Sim::delve_mouth(Site& s, uint8_t player) {
    const SceneryConfig& c = config_.scenery;
    for (const auto& [id, h] : heroes_)
        if (h.alive && in_maze(h.pos)) return false;
    Player& p = players_[player];
    int got = p.faction == Faction::Thebes ? c.mouth_wood : p.faction == Faction::Athens ? c.mouth_silver : c.mouth_corinth;
    if (p.faction == Faction::Thebes) p.wood += double(got);
    else p.bronze += double(got);
    s.rest = p.delve_cd = c.mouth_rest_s;
    s.climb = 0;
    found(s, player, got);
    return true;
}

// From the top: the side sees far round the tower for a while. Corinth already see the whole road, and hear a price.
void Sim::look_out(Site& s, uint8_t player) {
    const SceneryConfig& c = config_.scenery;
    Player& p = players_[player];
    int got = int(c.view_s);
    if (p.faction == Faction::Merchants) p.bronze += double(c.tower_silver), got = c.tower_silver;
    else s.watcher = player, s.view_left = c.view_s;
    s.rest = c.tower_rest_s;
    s.climb = 0;
    found(s, player, got);
}

}  // namespace gorgo::game
