// The disasters (docs/features/disasters.md): world events that change the whole match, not a spot to hold.
#include <algorithm>
#include <cmath>
#include <deque>
#include <iterator>

#include "gorgo/game/sim.h"

namespace gorgo::game {

// Poseidon's wrath: rivers across the whole map for the rest of the match, two running east to west and one north to
// south, each broken by fords. Where they run is rolled per match.
std::vector<Sim::TileEdit> Sim::plan_flood() {
    const WorldEventConfig& c = config_.world_events;
    const GameMap& m = *map_;
    const char water = m.terrain_code("water");
    if (!water) return {};
    const int w = m.width(), h = m.height();
    std::vector<char> wet(size_t(w) * size_t(h), 0);
    // `across`: the river runs along x, at a row between `lo` and `hi` of the map; else along y, at a column.
    const auto river = [&](bool across, float lo, float hi) {
        const int length = across ? w : h, span = across ? h : w;
        const int home = int((lo + (hi - lo) * world_rand()) * float(span));
        const int phase = int(world_rand() * float(c.ford_every));
        int at = home;
        for (int i = 0; i < length; ++i) {
            const int was = at;
            if (i % 3 == 0) at = std::clamp(at + int(world_rand() * 3.0f) - 1, home - 3, home + 3);
            if ((i + phase) % std::max(1, c.ford_every) < c.ford_width) continue;
            for (int j = std::min(was, at); j < std::max(was, at) + c.river_width; ++j) {
                const int x = across ? i : j, y = across ? j : i;
                if (m.walkable_tile(x, y)) wet[size_t(y * w + x)] = 1;
            }
        }
    };
    river(true, 0.25f, 0.33f);
    river(true, 0.66f, 0.76f);
    river(false, 0.42f, 0.56f);
    std::vector<TileEdit> plan;
    for (int y = 0; y < h; ++y)
        for (int x = 0; x < w; ++x)
            if (wet[size_t(y * w + x)]) plan.push_back({x, y, water});
    trim_flood(plan);
    return plan;
}

// No water on or beside anything that stands, and no ground cut off: every piece of land that could be walked to from
// the Spartan's start still can be, dry-shod. Where the rivers would seal one off, they are left shallow enough to cross.
void Sim::trim_flood(std::vector<TileEdit>& plan) const {
    const GameMap& m = *map_;
    const int w = m.width(), h = m.height();
    std::vector<Vec2> places;
    for (const auto& [id, b] : buildings_) places.push_back(b.pos);
    for (const auto& [id, n] : nodes_) places.push_back(n.pos);
    for (const auto& [id, s] : shrines_) places.push_back(s.pos);
    for (const Stone& s : stones_) places.push_back(s.pos);
    for (const TradePost& p : posts_) places.push_back(p.pos);
    for (const Beacon& b : beacons_) places.push_back(b.pos);
    for (const MazePortal& p : portals_) places.push_back(p.surface);
    if (shop_.exists()) places.push_back(shop_.pos);
    if (port_.exists()) places.push_back(port_.pos);
    if (relic_.id) places.push_back(relic_.pos);
    for (const char* who : {"sparta", "thebes", "athens"})
        if (m.has_start(who)) places.push_back(m.start(who));
    const float clear = 1.5f * m.tile_size();
    std::erase_if(plan, [&](const TileEdit& e) {
        const Vec2 c = m.tile_center(e.tx, e.ty);
        return std::any_of(places.begin(), places.end(), [&](const Vec2 p) { return std::fabs(p.x - c.x) < clear && std::fabs(p.y - c.y) < clear; });
    });
    std::vector<char> wet(size_t(w) * size_t(h), 0);
    for (const TileEdit& e : plan) wet[size_t(e.ty * w + e.tx)] = 1;
    // Fewest flooded tiles from the start to every tile (0-1 breadth first), and the way there.
    const Vec2 from = m.has_start("sparta") ? m.start("sparta") : Vec2{};
    const int first = m.tile_of(from.y) * w + m.tile_of(from.x);
    if (!m.walkable_tile(first % w, first / w)) return;
    std::vector<int> cost(size_t(w) * size_t(h), 1 << 30), back(size_t(w) * size_t(h), -1);
    std::deque<int> todo{first};
    cost[size_t(first)] = 0;
    while (!todo.empty()) {
        const int i = todo.front();
        todo.pop_front();
        const int x = i % w, y = i / w;
        for (const auto& [nx, ny] : {std::pair{x + 1, y}, std::pair{x - 1, y}, std::pair{x, y + 1}, std::pair{x, y - 1}}) {
            if (!m.walkable_tile(nx, ny)) continue;
            const int n = ny * w + nx, step = wet[size_t(n)];
            if (cost[size_t(i)] + step >= cost[size_t(n)]) continue;
            cost[size_t(n)] = cost[size_t(i)] + step, back[size_t(n)] = i;
            if (step) todo.push_back(n);
            else todo.push_front(n);
        }
    }
    const std::vector<char> was = wet;
    for (int i = 0; i < w * h; ++i) {
        if (was[size_t(i)] || cost[size_t(i)] == 0 || cost[size_t(i)] >= 1 << 30) continue;
        for (int j = i; j >= 0; j = back[size_t(j)]) wet[size_t(j)] = 0;
    }
    std::erase_if(plan, [&](const TileEdit& e) { return !wet[size_t(e.ty * w + e.tx)]; });
}

void Sim::flood() {
    trim_flood(flood_);  // something may have been raised on the marked ground since
    for (const TileEdit& e : flood_) {
        map_->set_terrain(e.tx, e.ty, e.code);
        const auto old = std::find_if(edits_.begin(), edits_.end(), [&](const TileEdit& o) { return o.tx == e.tx && o.ty == e.ty; });
        if (old != edits_.end()) old->code = e.code;
        else edits_.push_back(e), ++flooded_tiles_;
    }
    flood_.clear();
    settle_ground();
}

// Circe's draught: for a while everyone above ground, of every side, is a pig. Pigs can walk and nothing else: no
// fighting, no work, no watch kept on a tower. Monsters come to feed on them.
int Sim::gaze() const {
    const WorldEventConfig& c = config_.world_events;
    for (const WorldEvent& e : world_events_) {
        if (e.kind != WorldEventKind::GorgonGaze) continue;
        const float t = e.total - e.left - c.gorgon_warn_s;
        if (t < 0) return 0;
        const float at = std::fmod(t, c.eye_shut_s + c.eye_stirs_s + c.eye_open_s);
        return at < c.eye_shut_s ? 0 : at < c.eye_shut_s + c.eye_stirs_s ? 1 : 2;
    }
    return 0;
}

bool Sim::pigs() const {
    for (const WorldEvent& e : world_events_)
        if (e.kind == WorldEventKind::CirceDraught && e.claimed) return true;
    return false;
}

void Sim::tick_circe(WorldEvent& e, float dt) {
    if (!e.claimed) {
        if (e.total - e.left < config_.world_events.circe_warn_s) return;
        e.claimed = true;
        call_feast();
        emit({Event::Type::WorldEvent, uint32_t(e.kind), 0, e.pos, {}, 3});
    }
    tick_feast(dt);
}

// A few monsters near each side's people, far enough off that a player who acts gets everyone away.
void Sim::call_feast() {
    struct Herd {
        Vec2 sum;
        int n = 0;
        bool hero = false;
    };
    std::vector<Herd> herds(players_.size());
    for (const auto& [id, u] : units_)
        if (u.hp > 0 && u.owner < herds.size() && !in_maze(u.pos)) herds[u.owner].sum = herds[u.owner].sum + u.pos, ++herds[u.owner].n;
    for (const auto& [id, h] : heroes_)
        if (h.alive && h.owner < herds.size() && !in_maze(h.pos)) herds[h.owner] = {h.pos, 1, true};
    larder_.assign(players_.size(), 0);
    for (size_t p = 0; p < herds.size(); ++p)  // one in three, and always one from a side that has two to spare
        if (!herds[p].hero && herds[p].n > 1) larder_[p] = std::max(1, herds[p].n / std::max(1, config_.world_events.feast_share));
    for (const Herd& herd : herds) {
        if (!herd.n) continue;
        const Vec2 middle = herd.sum * (1.0f / float(herd.n));
        const int count = herd.hero ? 2 : std::clamp(1 + herd.n / 4, 2, 6);
        const float from = 6.2831853f * world_rand();
        for (int i = 0; i < count; ++i) {
            const float a = from + 6.2831853f * float(i) / float(count);
            Beast b;
            b.id = new_id();
            b.kind = kWildKinds[std::min(std::size(kWildKinds) - 1, size_t(world_rand() * float(std::size(kWildKinds))))];
            b.home = b.pos = map_->nearest_walkable(middle + Vec2{std::cos(a), std::sin(a)} * config_.world_events.feast_from_m);
            b.hp = beast_max_hp(b.kind);
            b.summoned = b.feast = b.chasing = true;
            b.rest = 1.0f;  // a moment to see it coming
            beasts_[b.id] = b;
        }
    }
}

void Sim::bury(Vec2 at) {
    if (in_maze(at)) return;
    graves_.push_back(at);
    if (graves_.size() > size_t(std::max(1, config_.world_events.dead_max))) graves_.erase(graves_.begin());
}

// Where they fell, and if too few have fallen, round the living.
void Sim::raise_dead() {
    const WorldEventConfig& c = config_.world_events;
    std::vector<Vec2> spots = graves_;
    std::vector<Vec2> living;
    for (const auto& [id, u] : units_)
        if (u.hp > 0 && !in_maze(u.pos)) living.push_back(u.pos);
    for (const auto& [id, h] : heroes_)
        if (h.alive && !in_maze(h.pos)) living.push_back(h.pos);
    while (spots.size() < size_t(c.dead_min) && !living.empty()) {
        const Vec2 by = living[std::min(living.size() - 1, size_t(world_rand() * float(living.size())))];
        const float a = 6.2831853f * world_rand(), far = 22.0f + 18.0f * world_rand();
        spots.push_back(by + Vec2{std::cos(a), std::sin(a)} * far);
    }
    for (const Vec2 at : spots) {
        Beast b;
        b.id = new_id();
        b.kind = kSpartos;
        b.home = b.pos = map_->nearest_walkable(at);
        b.hp = c.dead_hp;
        b.summoned = b.feast = b.restless = b.risen = true;
        b.pile = c.dead_warn_s, b.alt = 2;  // bones on the ground until the warning is over
        beasts_[b.id] = b;
    }
    graves_.clear();
    share_out(2);  // the dead take at most half of a side: nobody is left with nothing
}

void Sim::share_out(int of) {
    larder_.assign(players_.size(), 0);
    for (const auto& [id, u] : units_)
        if (u.hp > 0 && u.owner < larder_.size()) ++larder_[u.owner];
    for (int& n : larder_) n /= of;
}

// Dionysus' revel: warned, then everyone above ground drifts about and swings at whoever is beside them.
void Sim::tick_revel(WorldEvent& e, float dt) {
    const WorldEventConfig& c = config_.world_events;
    if (e.left > c.revel_s) return;
    if (!e.claimed) {
        e.claimed = true;
        share_out(2);
        emit({Event::Type::WorldEvent, uint32_t(e.kind), 0, e.pos, {}, 3});
    }
    const float t = e.total - e.left;
    for (auto& [id, u] : units_) {
        if (u.hp <= 0 || u.stun > 0 || in_maze(u.pos)) continue;
        const float way = float(id) * 2.4f + t * 0.7f + 2.0f * std::sin(t * 1.3f + float(id));
        u.pos = map_->move_and_slide(u.pos, Vec2{std::cos(way), std::sin(way)} * (c.revel_stagger * dt), stats_of(u.kind).radius);
        if (u.swing <= 0) u.swing = c.revel_swing_s * float(id % 8) / 8.0f + 0.1f;  // not all at once
        if ((u.swing -= dt) > 0) continue;
        u.swing = c.revel_swing_s;
        Unit* by = nullptr;
        float best = c.revel_reach;
        for (auto& [oid, o] : units_)
            if (oid != id && o.hp > 0 && distance(o.pos, u.pos) <= best && o.owner < larder_.size() && (o.hp > c.revel_punch || larder_[o.owner] > 0)) best = distance(o.pos, u.pos), by = &o;
        if (!by) continue;
        u.heading = std::atan2(by->pos.y - u.pos.y, by->pos.x - u.pos.x);
        damage_unit(*by, c.revel_punch, 255);
        if (by->hp <= 0) --larder_[by->owner];
    }
}

void Sim::tick_feast(float dt) {
    const WorldEventConfig& c = config_.world_events;
    for (auto& [id, b] : beasts_) {
        if (!b.feast || b.hp <= 0) continue;
        if (b.pile > 0) {
            if ((b.pile -= dt) <= 0) b.pile = 0, b.alt = 0, b.chasing = true;
            continue;
        }
        b.repath_in -= dt;
        if ((b.rest -= dt) > 0) continue;  // feeding
        Unit* meat = nullptr;
        Hero* man = nullptr;
        float best = 1e30f;
        for (auto& [uid, u] : units_)
            if (u.hp > 0 && u.owner < larder_.size() && larder_[u.owner] > 0 && !in_maze(u.pos) && distance(u.pos, b.pos) < best) best = distance(u.pos, b.pos), meat = &u;
        for (auto& [hid, h] : heroes_)
            if (h.alive && h.shield <= 0 && !in_maze(h.pos) && distance(h.pos, b.pos) < best) best = distance(h.pos, b.pos), man = &h, meat = nullptr;
        if (!meat && !man) continue;
        const Vec2 at = man ? man->pos : meat->pos;
        if (best <= beast_radius(b) + 1.2f) {
            b.rest = b.restless ? c.dead_bite_s : c.feast_eat_s;
            b.path.clear();
            if (b.restless) {
                if (man) damage_hero(*man, c.dead_hero_bite, 0, false, 255);
                else {
                    damage_unit(*meat, c.dead_bite, 255);
                    if (meat->hp <= 0) --larder_[meat->owner];
                }
            }
            else if (man) damage_hero(*man, c.feast_hero_bite, 0, false, 255);
            else {
                damage_unit(*meat, std::max(1, (stats_of(meat->kind).hp + unit_hp_bonus(meat->owner, meat->kind)) * c.feast_bite_pct / 100), 255);
                if (meat->hp <= 0) --larder_[meat->owner];
            }
            continue;
        }
        if (b.repath_in <= 0 || b.path.empty()) {
            b.path = map_->find_path(b.pos, at, beast_radius(b));
            b.repath_in = 0.7f;
        }
        float step = (b.restless ? c.dead_speed : man ? c.feast_hero_speed : c.feast_speed) * dt;
        while (step > 0 && !b.path.empty()) {
            const Vec2 to = b.path.front() - b.pos;
            const float d = length(to);
            if (d <= step) {
                b.pos = b.path.front(), step -= d;
                b.path.erase(b.path.begin());
                continue;
            }
            b.pos = map_->move_and_slide(b.pos, to * (step / d), beast_radius(b));
            step = 0;
        }
    }
}

void Sim::end_circe() {
    std::erase_if(beasts_, [](const auto& entry) { return entry.second.feast; });
    for (auto& [id, u] : units_) u.repath_in = 0;
}

// A pig goes where it is sent, and that is all it does. (Its job or route is waiting when it is itself again.)
void Sim::tick_pig(Unit& u, float dt) {
    u.windup = u.rush_left = 0;
    u.target = 0;
    u.resume_attack_move = false;
    if (u.order == Unit::Order::Attack) u.order = Unit::Order::Idle, u.path.clear();
    if (u.order == Unit::Order::Idle) return;
    const float radius = stats_of(u.kind).radius;
    const Vec2 goal = push_clear(u.goal, radius);
    if (distance(u.pos, goal) <= 1.0f) {
        u.order = Unit::Order::Idle;
        u.path.clear();
        return;
    }
    if (u.path_index >= u.path.size() && u.repath_in <= 0) {
        u.path = path_between(u.pos, goal, radius);
        u.path_index = 0;
        u.repath_in = 0.5f;
        if (u.path.empty()) u.order = Unit::Order::Idle;
    }
    follow_path(u, config_.world_events.pig_speed, dt);
}

}  // namespace gorgo::game
