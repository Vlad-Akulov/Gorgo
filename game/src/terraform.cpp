// The Gods reshape the ground (docs/features/god-terraforming.md): raise a crag, loose a river, cleave a pass. Each is
// an omen like any other power; when it strikes, tiles of the sim's own map change for the rest of the match.
#include <algorithm>
#include <cmath>
#include <cstdlib>

#include "gorgo/game/sim.h"

namespace gorgo::game {

namespace {
constexpr int kRiverSearch = 12;  // tiles: how far a river can be drawn from existing water
constexpr int kRiverLength = 8;   // tiles of new water at most
constexpr int kPassLength = 10;   // tiles of mountain a pass can cut through
constexpr size_t kMaxEdits = 96;  // changed tiles in one match
}  // namespace

// The tiles a power aimed at `aim` would change, and what to. Empty: it cannot be done there.
std::vector<Sim::TileEdit> Sim::plan_terraform(Power power, Vec2 aim, std::vector<Vec2> also) const {
    const GameMap& m = *map_;
    const int ax = m.tile_of(aim.x), ay = m.tile_of(aim.y);
    if (!m.in_bounds_tile(ax, ay)) return {};
    const auto named = [&](int tx, int ty, std::string_view name) {
        const TerrainType* t = m.terrain_at_tile(tx, ty);
        return t && t->name == name;
    };
    std::vector<TileEdit> plan;
    if (power == Power::RaiseCrag) {
        plan.push_back({ax, ay, m.terrain_code("mountain")});
    } else if (power == Power::River) {
        // From the nearest water to the aimed tile, one side-by-side step at a time (no diagonal gaps to slip through).
        int sx = -1, sy = -1;
        float best = 1e30f;
        for (int ty = ay - kRiverSearch; ty <= ay + kRiverSearch; ++ty)
            for (int tx = ax - kRiverSearch; tx <= ax + kRiverSearch; ++tx) {
                const float d = float((tx - ax) * (tx - ax) + (ty - ay) * (ty - ay));
                if (d < best && named(tx, ty, "water")) best = d, sx = tx, sy = ty;
            }
        if (sx < 0) return {};
        int x = sx, y = sy;
        const int dx = std::abs(ax - sx), dy = std::abs(ay - sy), stepx = ax > sx ? 1 : -1, stepy = ay > sy ? 1 : -1;
        int err = dx - dy;
        while ((x != ax || y != ay) && int(plan.size()) < kRiverLength) {
            if (x != ax && (y == ay || 2 * err > -dy)) err -= dy, x += stepx;
            else err += dx, y += stepy;
            if (m.walkable_tile(x, y)) plan.push_back({x, y, m.terrain_code("water")});
        }
    } else if (power == Power::Pass) {
        if (!named(ax, ay, "mountain")) return {};
        // Cut whichever way through the ridge is shorter, from open ground to open ground.
        for (const auto& [ux, uy] : {std::pair{1, 0}, std::pair{0, 1}}) {
            int lo = 0, hi = 0;
            while (named(ax - (lo + 1) * ux, ay - (lo + 1) * uy, "mountain")) ++lo;
            while (named(ax + (hi + 1) * ux, ay + (hi + 1) * uy, "mountain")) ++hi;
            const bool opens = m.walkable_tile(ax - (lo + 1) * ux, ay - (lo + 1) * uy) && m.walkable_tile(ax + (hi + 1) * ux, ay + (hi + 1) * uy);
            const int len = lo + hi + 1;
            if (!opens || len > kPassLength || (!plan.empty() && len >= int(plan.size()))) continue;
            plan.clear();
            for (int i = -lo; i <= hi; ++i) plan.push_back({ax + i * ux, ay + i * uy, m.terrain_code("grass")});
        }
    }
    if (plan.empty() || edits_.size() - flooded_tiles_ + plan.size() > kMaxEdits) return {};
    if (power == Power::Pass) return plan;  // opening ground can break nothing

    // Never on top of something that stands there, and never cutting the map in two.
    std::vector<Vec2> places;
    for (const auto& [id, b] : buildings_) places.push_back(b.pos);
    for (const auto& [id, n] : nodes_) places.push_back(n.pos);
    for (const auto& [id, s] : shrines_) places.push_back(s.pos);
    for (const Stone& s : stones_) places.push_back(s.pos);
    for (const TradePost& p : posts_) places.push_back(p.pos);
    for (const Beacon& b : beacons_) places.push_back(b.pos);
    for (const MazePortal& p : portals_) places.push_back(p.surface);
    if (!portals_.empty()) places.push_back(way_home_);
    if (shop_.exists()) places.push_back(shop_.pos);
    if (port_.exists()) places.push_back(port_.pos);
    if (relic_.id) places.push_back(relic_.pos);
    for (const Vec2 p : scenery_places()) places.push_back(p);
    for (const char* who : {"athens", "sparta", "thebes"})
        if (m.has_start(who)) places.push_back(m.start(who));
    const float clear = m.tile_size();
    for (const TileEdit& e : plan) {
        const Vec2 c = m.tile_center(e.tx, e.ty);
        for (const Vec2 p : places)
            if (std::fabs(p.x - c.x) < clear && std::fabs(p.y - c.y) < clear) return {};
    }
    for (const Vec2 p : also) {  // (whoever stands on a changing tile is set down beside it: settle_ground)
        const bool under = std::any_of(plan.begin(), plan.end(), [&](const TileEdit& e) { return e.tx == m.tile_of(p.x) && e.ty == m.tile_of(p.y); });
        if (!under) places.insert(places.begin(), p);
    }
    const auto reachable = [&](const GameMap& g) {  // which of the places can be walked to from the first start
        std::vector<char> seen(size_t(g.width() * g.height()), 0);
        std::vector<int> todo;
        const Vec2 from = places.back();
        const auto visit = [&](int tx, int ty) {
            if (!g.walkable_tile(tx, ty) || seen[size_t(ty * g.width() + tx)]) return;
            seen[size_t(ty * g.width() + tx)] = 1;
            todo.push_back(ty * g.width() + tx);
        };
        visit(g.tile_of(from.x), g.tile_of(from.y));
        while (!todo.empty()) {
            const int i = todo.back();
            todo.pop_back();
            const int x = i % g.width(), y = i / g.width();
            visit(x + 1, y), visit(x - 1, y), visit(x, y + 1), visit(x, y - 1);
        }
        std::vector<char> out;
        for (const Vec2 p : places) out.push_back(g.walkable(p) && seen[size_t(g.tile_of(p.y) * g.width() + g.tile_of(p.x))]);
        return out;
    };
    for (const TileEdit& e : plan)  // ground spoiled for good beside a far-behind town is harm to it too
        if (power != Power::Pass && spared_town_within(m.tile_center(e.tx, e.ty), config_.gods.pity_clear_m)) return {};
    if (places.empty()) return plan;
    GameMap after = m;
    for (const TileEdit& e : plan) after.set_terrain(e.tx, e.ty, e.code);
    const auto before_r = reachable(m), after_r = reachable(after);
    for (size_t i = 0; i < places.size(); ++i)
        if (before_r[i] && !after_r[i]) return {};
    return plan;
}

void Sim::terraform(Power power, Vec2 aim, std::vector<Vec2> also) {
    const auto plan = plan_terraform(power, aim, std::move(also));  // things may have moved in since the cast
    if (plan.empty()) return;
    const GodConfig& g = config_.gods;
    if (power == Power::RaiseCrag)
        heave(map_->tile_center(plan[0].tx, plan[0].ty), g.crag_reach, g.crag_unit_damage, g.crag_hero_damage, g.quake_stun_s);
    else if (power == Power::River) {
        heave(aim, g.river_reach, g.river_unit_damage, g.river_hero_damage, g.river_stun_s);
    } else {
        const TileEdit& mid = plan[plan.size() / 2];
        lodes_.push_back({new_id(), map_->tile_center(mid.tx, mid.ty), g.lode_s});
    }
    for (const TileEdit& e : plan) {
        map_->set_terrain(e.tx, e.ty, e.code);
        TileEdit* have = nullptr;
        for (TileEdit& old : edits_)
            if (old.tx == e.tx && old.ty == e.ty) have = &old;
        if (have) have->code = e.code;
        else edits_.push_back(e), edits_.back().id = new_id();
    }
    settle_ground();
}

// The ground has changed: whoever was standing on it is set down on the nearest open ground, and everyone plans their
// way again.
void Sim::settle_ground() {
    for (auto& [id, u] : units_) {
        if (!in_maze(u.pos) && !map_->walkable(u.pos)) u.pos = map_->nearest_walkable(u.pos);
        u.path.clear();
        u.path_index = 0;
        u.repath_in = 0;
    }
    for (auto& [id, h] : heroes_)
        if (!in_maze(h.pos) && !map_->walkable(h.pos)) h.pos = map_->nearest_walkable(h.pos);
    for (auto& [id, b] : beasts_) {
        // The Labyrinth lies off the map, so none of it is "walkable": leave its beasts below.
        if (!in_maze(b.pos) && !map_->walkable(b.pos)) b.pos = map_->nearest_walkable(b.pos);
        if (!in_maze(b.home) && !map_->walkable(b.home)) b.home = map_->nearest_walkable(b.home);
    }
}

void Sim::heave(Vec2 at, float reach, int unit_damage, int hero_damage, float stun_s) {
    god_blow(at, reach, unit_damage, hero_damage, unit_damage, 0, stun_s);  // buildings are never buried or flooded
}

void Sim::tick_lodes(float dt) {
    const GodConfig& g = config_.gods;
    std::erase_if(lodes_, [&](Lode& l) {
        l.left -= dt;
        for (auto& [id, h] : heroes_)
            if (h.alive && !in_maze(h.pos) && h.owner < players_.size() && distance(h.pos, l.pos) <= g.lode_reach) {
                players_[h.owner].drachma += g.lode_drachma;
                players_[h.owner].goods += g.lode_goods;
                emit({Event::Type::ObjectiveDone, l.id, h.owner, l.pos, {}, g.lode_drachma});
                return true;
            }
        for (auto& [id, u] : units_)
            if (u.hp > 0 && u.owner < players_.size() && distance(u.pos, l.pos) <= g.lode_reach) {
                players_[u.owner].bronze += g.lode_bronze;
                emit({Event::Type::ObjectiveDone, l.id, u.owner, l.pos, {}, g.lode_bronze});
                return true;
            }
        return l.left <= 0;
    });
}

}  // namespace gorgo::game
