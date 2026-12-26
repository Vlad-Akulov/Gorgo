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
    for (const Vec2 p : scenery_places()) places.push_back(p);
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
    raise_ground(flood_);
    flood_.clear();
}

// Lay a disaster's or a great work's ground. No tile the plan was not trimmed for, and none cut off.
void Sim::raise_ground(std::vector<TileEdit>& plan) {
    trim_flood(plan);  // something may have been raised on the marked ground since
    for (TileEdit& e : plan) {
        change_tile(e);
    }
    settle_ground();
}

// Change one tile for good, and remember it for the clients.
void Sim::change_tile(const TileEdit& e) {
    map_->set_terrain(e.tx, e.ty, e.code);
    const auto old = std::find_if(edits_.begin(), edits_.end(), [&](const TileEdit& o) { return o.tx == e.tx && o.ty == e.ty; });
    if (old != edits_.end()) old->code = e.code;
    else edits_.push_back({e.tx, e.ty, e.code, e.id ? e.id : new_id()}), ++flooded_tiles_;
}

// Athens' Long Walls: a square of rock round the city with a gate in the middle of each side.
void Sim::plan_walls() {
    const GameMap& m = *map_;
    const char rock = m.terrain_code("mountain");
    if (!rock || !m.has_start("athens")) return;
    const Vec2 home = m.start("athens");
    const int cx = m.tile_of(home.x), cy = m.tile_of(home.y), r = config_.world_events.walls_radius;
    std::vector<TileEdit> plan;
    for (int y = cy - r; y <= cy + r; ++y)
        for (int x = cx - r; x <= cx + r; ++x) {
            if (std::max(std::abs(x - cx), std::abs(y - cy)) != r || x == cx || y == cy) continue;  // a one-tile gate mid-side
            if (!m.walkable_tile(x, y)) continue;
            plan.push_back({x, y, rock});  // whoever stands there is set down beside it
        }
    raise_ground(plan);
}

// ---- Prometheus' fire ----

bool Sim::kindle(int tx, int ty) {
    const WorldEventConfig& c = config_.world_events;
    if (!map_->walkable_tile(tx, ty) || fires_.size() >= size_t(c.fire_max)) return false;
    for (const Fire& f : fires_)
        if (f.tx == tx && f.ty == ty) return false;
    for (const Vec2 p : scenery_places())  // burnt ground is cleared of what stood on it, so houses are spared
        if (map_->tile_of(p.x) == tx && map_->tile_of(p.y) == ty) return false;
    fires_.push_back({tx, ty, c.fire_tile_s, new_id()});
    return true;
}

// Harm from the world and the gods. A unit made with adamantium is god-touched: it can be worn down to a quarter of its
// health and no further, so a march of them arrives. The cold (`spare`) takes nobody below that.
void Sim::harm_unit(Unit& u, int amount, bool spare) {
    if (spare || u.kind == UnitKind::Brute || u.kind == UnitKind::Ballista) {
        const int left = u.hp - (stats_of(u.kind).hp + unit_hp_bonus(u.owner, u.kind)) / 4;
        amount = std::min(amount, u.stone > 0 ? left / 2 : left);  // (stone takes double)
        if (amount <= 0) return;
    }
    damage_unit(u, amount, 255);
}

void Sim::tick_fire(WorldEvent& e, float dt) {
    const WorldEventConfig& c = config_.world_events;
    const GameMap& m = *map_;
    if (e.total - e.left < c.fire_warn_s) return;
    const char forest = m.terrain_code("forest"), grass = m.terrain_code("grass");
    const auto wooded = [&](int x, int y) { return m.walkable_tile(x, y) && m.terrain_char(x, y) == forest; };
    if (!e.claimed) {  // it breaks out in a few woods
        e.claimed = true;
        fire_spread_in_ = c.fire_spread_s, fire_spark_in_ = c.fire_spark_s;
        std::vector<std::pair<int, int>> woods;
        for (int y = 0; y < m.height(); ++y)
            for (int x = 0; x < m.width(); ++x)
                if (wooded(x, y)) woods.push_back({x, y});
        for (int i = 0; i < c.fire_starts && !woods.empty(); ++i) {
            const auto [x, y] = woods[std::min(woods.size() - 1, size_t(world_rand() * float(woods.size())))];
            kindle(x, y);
        }
        emit({Event::Type::WorldEvent, uint32_t(e.kind), 0, e.pos, {}, 3});
    }
    const bool raging = e.left > c.fire_tile_s;  // at the end it only burns out
    if (raging && (fire_spread_in_ -= dt) <= 0) {
        fire_spread_in_ = c.fire_spread_s;
        const std::vector<Fire> now = fires_;
        for (const Fire& f : now)
            for (const auto& [x, y] : {std::pair{f.tx + 1, f.ty}, std::pair{f.tx - 1, f.ty}, std::pair{f.tx, f.ty + 1}, std::pair{f.tx, f.ty - 1}})
                if (wooded(x, y) && world_rand() < c.fire_spread_chance) kindle(x, y);
    }
    if (raging && (fire_spark_in_ -= dt) <= 0) {  // near somebody of every side, grass or not, never on a building
        fire_spark_in_ = c.fire_spark_s;
        std::vector<Vec2> of(players_.size());
        std::vector<int> seen(players_.size(), 0);
        const auto pick = [&](uint8_t owner, Vec2 at) {
            if (owner < of.size() && !in_maze(at) && world_rand() < 1.0f / float(++seen[owner])) of[owner] = at;
        };
        for (const auto& [id, u] : units_) pick(u.owner, u.pos);
        for (const auto& [id, h] : heroes_)
            if (h.alive) pick(h.owner, h.pos);
        for (size_t p = 0; p < of.size(); ++p) {
            if (!seen[p]) continue;
            const float a = 6.2831853f * world_rand();
            const Vec2 at = of[p] + Vec2{std::cos(a), std::sin(a)} * (1.5f * m.tile_size());
            const bool built = std::any_of(buildings_.begin(), buildings_.end(), [&](const auto& b) { return distance(b.second.pos, at) < 1.5f * m.tile_size(); });
            if (!built && at.x > 0 && at.y > 0) kindle(m.tile_of(at.x), m.tile_of(at.y));
        }
    }
    bool bared = false;
    std::erase_if(fires_, [&](Fire& f) {
        if ((f.left -= dt) > 0) return false;
        if (wooded(f.tx, f.ty) && grass) {  // the wood is gone for good
            change_tile({f.tx, f.ty, grass, 0});
            bared = true;
        }
        return true;
    });
    if (bared) settle_ground();
    if ((scorch_in_ -= dt) > 0) return;
    scorch_in_ = 0.5f;
    const auto alight = [&](Vec2 at) {
        return !in_maze(at) && std::any_of(fires_.begin(), fires_.end(), [&](const Fire& f) { return f.tx == m.tile_of(at.x) && f.ty == m.tile_of(at.y); });
    };
    for (auto& [id, u] : units_)
        if (u.hp > 0 && alight(u.pos)) harm_unit(u, c.fire_dps / 2);
    for (auto& [id, h] : heroes_)
        if (h.alive && h.shield <= 0 && alight(h.pos)) damage_hero(h, c.fire_dps / 2, 0, false, 255);
}

// ---- Boreas' winter ----

bool Sim::warm(Vec2 at) const {
    const WorldEventConfig& c = config_.world_events;
    if (in_maze(at)) return true;
    for (const auto& [id, b] : buildings_)
        if (b.hp > 0 && distance(b.pos, at) <= c.warm_building_m) return true;
    for (const auto& [id, s] : shrines_)
        if (distance(s.pos, at) <= c.warm_shrine_m) return true;
    for (const Beacon& b : beacons_)
        if (b.lit && distance(b.pos, at) <= c.warm_shrine_m) return true;
    // The counter, the harbour and the Spartan's own hearth.
    if (shop_.exists() && distance(shop_.pos, at) <= c.warm_building_m) return true;
    if (port_.exists() && distance(port_.pos, at) <= c.warm_building_m) return true;
    return map_->has_start("sparta") && distance(map_->start("sparta"), at) <= c.warm_building_m;
}

bool Sim::wintering() const {
    return std::any_of(world_events_.begin(), world_events_.end(), [](const WorldEvent& e) { return e.kind == WorldEventKind::BoreasWinter; });
}

// Their own roofs, the shrines, the counter and the harbour; an enemy's roof is warm too, but no bot walks to it.
Vec2 Sim::shelter(uint8_t owner, Vec2 from) const {
    Vec2 best = from;
    float near = 1e30f;
    const auto look = [&](Vec2 at) {
        if (const float d = distance(at, from); d < near) near = d, best = at;
    };
    for (const auto& [id, b] : buildings_)
        if (b.hp > 0 && b.owner == owner) look(b.pos);
    for (const auto& [id, s] : shrines_) look(s.pos);
    if (shop_.exists()) look(shop_.pos);
    if (port_.exists()) look(port_.pos);
    if (owner < players_.size() && players_[owner].faction == Faction::Sparta && map_->has_start("sparta")) look(map_->start("sparta"));
    return best;
}

bool Sim::burning(Vec2 at) const {
    if (in_maze(at)) return false;
    return std::any_of(fires_.begin(), fires_.end(), [&](const Fire& f) { return distance(map_->tile_center(f.tx, f.ty), at) < map_->tile_size() * 1.1f; });
}

void Sim::tick_winter(WorldEvent& e, float dt) {
    const WorldEventConfig& c = config_.world_events;
    if (e.total - e.left < c.winter_warn_s) return;
    if (!e.claimed) e.claimed = true, cold_in_ = 1.0f, emit({Event::Type::WorldEvent, uint32_t(e.kind), 0, e.pos, {}, 3});
    const bool bite = (cold_in_ -= dt) <= 0;
    if (bite) cold_in_ = 1.0f;
    const bool over = e.left <= dt;
    // The cold takes only those who stand still out in it: a march keeps the blood going, so no army dies on the road.
    if (bite && !over)
        for (auto& [id, u] : units_) {
            const bool still = distance(u.pos, u.cold_at) < 0.5f;
            u.cold_at = u.pos;
            if (u.hp <= 0 || !still || warm(u.pos)) continue;
            u.chill = std::max(u.chill, 1.0f);  // stiff, and drawn frosted
            harm_unit(u, c.cold_dps, true);
        }
    for (auto& [id, h] : heroes_) {
        h.freezing = h.alive && !over && length(h.vel) < 1.0f && !warm(h.pos);
        if (h.freezing && bite && h.shield <= 0) damage_hero(h, c.cold_hero_dps, 0, false, 255);
    }
}

// ---- Apollo's plague ----
// One in three of every side's people, and the Spartan, waste away. Only another faction's hearth cures, and only while
// its owner holds the sufferer a friend: a building of theirs, Corinth's counter, the Spartan's camp.

bool Sim::hearth(uint8_t guest, Vec2 from, Vec2& at, uint8_t& host) const {
    float best = 1e30f;
    const auto offer = [&](Vec2 pos, uint8_t owner) {
        if (owner != guest && friendly(owner, guest) && distance(pos, from) < best) best = distance(pos, from), at = pos, host = owner;
    };
    for (const auto& [id, b] : buildings_)
        if (b.hp > 0 && b.build_left <= 0) offer(b.pos, b.owner);
    for (const Player& p : players_) {
        if (p.faction == Faction::Merchants && shop_.exists()) offer(shop_.pos, p.index);
        if (p.faction == Faction::Sparta && map_->has_start("sparta")) offer(map_->start("sparta"), p.index);
    }
    return best < 1e30f;
}

void Sim::tick_plague(WorldEvent& e, float dt) {
    const WorldEventConfig& c = config_.world_events;
    if (e.total - e.left < c.plague_warn_s) return;
    if (!e.claimed) {
        e.claimed = true, plague_in_ = 1.0f;
        int count[256] = {};
        for (auto& [id, u] : units_)
            if (u.hp > 0 && !u.giant && count[u.owner]++ % std::max(1, c.plague_one_in) == 0) u.sick = true;
        for (auto& [id, h] : heroes_) h.sick = h.alive;
        emit({Event::Type::WorldEvent, uint32_t(e.kind), 0, e.pos, {}, 3});
    }
    const bool bite = (plague_in_ -= dt) <= 0;
    if (bite) plague_in_ = 1.0f;
    const auto cured = [&](uint8_t guest, Vec2 at, int kleos) {
        Vec2 spot{};
        uint8_t host = 255;
        if (!hearth(guest, at, spot, host) || distance(spot, at) > c.cure_reach) return false;
        add_kleos(players_[host].faction, kleos, {"plague: a guest cured", faction_of(guest)}, KleosFrom::Events);
        return true;
    };
    for (auto& [id, u] : units_) {
        if (!u.sick || u.hp <= 0) continue;
        if (cured(u.owner, u.pos, c.cure_kleos)) u.sick = false;
        else if (bite) harm_unit(u, c.plague_dps);
    }
    for (auto& [id, h] : heroes_) {
        if (!h.alive) h.sick = false;
        if (!h.sick || in_maze(h.pos)) continue;
        if (cured(h.owner, h.pos, c.cure_hero_kleos)) h.sick = false;
        else if (bite && h.shield <= 0) damage_hero(h, c.plague_hero_dps, 0, false, 255);
    }
}

// ---- The Olympic truce ----

bool Sim::truce_on() const {
    for (const WorldEvent& e : world_events_)
        if (e.kind == WorldEventKind::OlympicTruce) return e.claimed;
    return false;
}

bool Sim::truce_holds(uint8_t a, uint8_t b) const {
    if (a >= players_.size() || b >= players_.size() || players_[a].faction == players_[b].faction || !truce_on()) return false;
    return !(oath_broken_ & (1u << size_t(players_[a].faction))) && !(oath_broken_ & (1u << size_t(players_[b].faction)));
}

void Sim::tick_truce(WorldEvent& e) {
    if (e.claimed || e.total - e.left < config_.world_events.truce_warn_s) return;
    e.claimed = true;
    // Whoever is at blows lets go; only a fresh order (or a javelin) breaks the oath from here on.
    for (auto& [id, u] : units_) {
        if (u.order != Unit::Order::Attack) continue;
        if (!units_.count(u.target) && !heroes_.count(u.target) && !buildings_.count(u.target)) continue;
        u.order = u.resume_attack_move ? Unit::Order::AttackMove : Unit::Order::Idle;  // a march goes on
        u.target = u.ordered = 0;
        u.path.clear();
        u.repath_in = 0;
    }
    emit({Event::Type::WorldEvent, uint32_t(e.kind), 0, e.pos, {}, 3});
}

// The first blow of a side under the truce: it pays the one struck, and from now on it is fair game.
void Sim::break_oath(uint8_t victim, uint8_t attacker) {
    for (const WorldEvent& e : world_events_) {
        if (e.kind != WorldEventKind::OlympicTruce || !e.claimed) continue;
        const Faction who = players_[attacker].faction;
        const uint16_t bit = uint16_t(1u << size_t(who));
        // (what was already in the air when the truce began is forgiven)
        if ((oath_broken_ & bit) || (oath_broken_ & (1u << size_t(players_[victim].faction))) || e.total - e.left < config_.world_events.truce_warn_s + 1.5f) return;
        oath_broken_ |= bit;
        const int owed = std::clamp(kleos(who), 0, config_.world_events.oath_kleos);
        add_kleos(who, -owed, {"broke the Olympic truce", faction_of(victim)}, KleosFrom::Events);
        add_kleos(players_[victim].faction, owed, {"struck during the Olympic truce", who}, KleosFrom::Events);
        emit({Event::Type::WorldEvent, uint32_t(e.kind), uint32_t(who), e.pos, {}, 4});
    }
}

void Sim::end_truce() {
    uint16_t paid = 0;
    for (const Player& p : players_) {
        const uint16_t bit = uint16_t(1u << size_t(p.faction));
        if (p.faction == Faction::Gods || (oath_broken_ & bit) || (paid & bit)) continue;
        paid |= bit;
        add_kleos(p.faction, config_.world_events.truce_kept_kleos, "Olympic truce kept", KleosFrom::Events);
    }
    oath_broken_ = 0;
}

int Sim::sale_pct() const { return event_pct(WorldEventKind::MarketDay) * (truce_on() ? config_.world_events.truce_sale_pct : 100) / 100; }

// ---- Sisyphus: Corinth's hired blades cheat death, once each. A Cyclops never does: it would come back for ever. ----

void Sim::cheat_death(const Unit& u) {
    if (u.owner >= players_.size() || !is_hired(u.kind) || u.giant || u.returned || !blessed(u.owner, PactBoon::Sisyphus)) return;
    returns_.push_back({u.owner, u.kind, config_.world_events.sisyphus_s});
}

void Sim::tick_returns(float dt) {
    std::erase_if(returns_, [&](Return& r) {
        if ((r.left -= dt) > 0 || !shop_.exists()) return false;
        const uint32_t id = spawn_unit(r.owner, r.kind, shop_.pos + Vec2{-4.0f, 0.0f});
        Unit* u = find_unit(id);
        u->returned = true;
        emit({Event::Type::UnitSown, id, r.owner, u->pos, {}, int(r.kind)});
        return true;
    });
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
        b.kind = kShade;  // not the Labyrinth's Spartos, which never comes above ground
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
        harm_unit(*by, c.revel_punch);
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
        b.grudge = std::max(0.0f, b.grudge - dt);
        Hero* sore_hero = nullptr;
        Unit* sore_unit = nullptr;
        beast_foe(b, sore_hero, sore_unit);
        if (sore_hero || sore_unit) {  // hurt, it drops what it was after
            man = sore_hero, meat = sore_unit;
            best = distance(man ? man->pos : meat->pos, b.pos);
        }
        if (!meat && !man) continue;
        const Vec2 at = man ? man->pos : meat->pos;
        if (best <= beast_radius(b) + 1.2f) {
            b.rest = b.restless ? c.dead_bite_s : c.feast_eat_s;
            b.path.clear();
            if (b.restless) {
                if (man) damage_hero(*man, c.dead_hero_bite, 0, false, 255);
                else {
                    harm_unit(*meat, c.dead_bite);
                    if (meat->hp <= 0) --larder_[meat->owner];
                }
            }
            else if (man) damage_hero(*man, c.feast_hero_bite, 0, false, 255);
            else {
                harm_unit(*meat, std::max(1, (stats_of(meat->kind).hp + unit_hp_bonus(meat->owner, meat->kind)) * c.feast_bite_pct / 100));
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
