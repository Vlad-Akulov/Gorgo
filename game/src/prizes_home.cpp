// The Labyrinth's prizes are carried home (docs/features/labyrinth-prizes.md): one way up, then a run to the camp.
#include <algorithm>

#include "gorgo/game/sim.h"

namespace gorgo::game {

// One place for the whole match: on the line from his camp to the cities, most of the way there, so that they are nearer
// to it than he is to home. It stands in the open, clear of the gates and of everything else with a place of its own.
void Sim::choose_way_home() {
    way_home_ = portals_.empty() ? Vec2{} : portals_.front().surface;
    const GameMap& m = *map_;
    if (portals_.empty() || !m.has_start("sparta") || !m.has_start("thebes")) return;
    const Vec2 camp = m.start("sparta");
    const Vec2 cities = m.has_start("athens") ? (m.start("thebes") + m.start("athens")) * 0.5f : m.start("thebes");
    const Vec2 want = camp + (cities - camp) * 0.7f;
    std::vector<Vec2> taken;
    for (const auto& [id, n] : nodes_) taken.push_back(n.pos);
    for (const auto& [id, s] : shrines_) taken.push_back(s.pos);
    for (const Stone& s : stones_) taken.push_back(s.pos);
    for (const TradePost& p : posts_) taken.push_back(p.pos);
    for (const Beacon& b : beacons_) taken.push_back(b.pos);
    for (const Site& s : sites_) taken.push_back(s.pos);
    if (shop_.exists()) taken.push_back(shop_.pos);
    if (port_.exists()) taken.push_back(port_.pos);
    const int cx = m.tile_of(want.x), cy = m.tile_of(want.y);
    float best = 1e30f;
    for (int ty = cy - 10; ty <= cy + 10; ++ty)
        for (int tx = cx - 10; tx <= cx + 10; ++tx) {
            const Vec2 at = m.tile_center(tx, ty);
            const float d = distance(at, want);
            if (d >= best) continue;
            bool clear = distance(m.push_out(at, 4.0f), at) < 0.01f;  // no tree or rock where he climbs out
            for (int oy = -1; oy <= 1; ++oy)
                for (int ox = -1; ox <= 1; ++ox) clear = clear && m.walkable_tile(tx + ox, ty + oy);
            for (const Vec2 p : taken) clear = clear && distance(p, at) > 12.0f;
            for (const MazePortal& p : portals_) clear = clear && distance(p.surface, at) > 60.0f;
            if (clear && !m.find_path(camp, at).empty()) best = d, way_home_ = at;
        }
}

void Sim::carry_prize(uint8_t player, int kleos, const char* why) {
    if (player >= players_.size() || kleos <= 0) return;
    Player& p = players_[player];
    if (p.faction != Faction::Sparta || !map_->has_start("sparta")) return add_kleos(p.faction, kleos, why);
    p.prize_fate = 0;
    for (auto& [what, n] : p.prizes)
        if (what == why) {
            n += kleos;
            return;
        }
    p.prizes.emplace_back(why, kleos);
}

int Sim::carried_kleos(uint8_t player) const {
    int sum = 0;
    if (player < players_.size())
        for (const auto& [what, n] : players_[player].prizes) sum += n;
    return sum;
}

void Sim::tick_prizes() {
    if (!map_->has_start("sparta")) return;
    for (const auto& [id, h] : heroes_) {
        if (!h.alive || h.owner >= players_.size() || players_[h.owner].prizes.empty()) continue;
        if (distance(h.pos, map_->start("sparta")) > kCampReachM) continue;
        Player& p = players_[h.owner];
        for (const auto& [what, n] : p.prizes) add_kleos(p.faction, n, what);
        p.prizes.clear();
        p.prize_fate = 1;
    }
}

}  // namespace gorgo::game
