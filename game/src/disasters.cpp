// The disasters (docs/features/disasters.md): world events that change the whole match, not a spot to hold.
#include <algorithm>
#include <cmath>
#include <deque>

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

}  // namespace gorgo::game
