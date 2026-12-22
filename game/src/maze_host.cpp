#include "gorgo/game/maze_host.h"

#include <algorithm>
#include <cstdlib>
#include <string>

namespace gorgo::game {

namespace {
using labyrinth::fair::kCentre;
using labyrinth::fair::kChamberR;
using labyrinth::fair::kSize;

constexpr int kTiles = 4 * kSize + 1;  // 1 m tiles: 165 x 165
constexpr float kNavOffsetM = 0.5f;    // map frame minus this = the Minotaur's frame (= the kit's frame)
}  // namespace

// The kit's geometry exactly (docs/labyrinth.md, "Kit and conventions"): wall posts on the 4 m lattice 1 m thick, so a
// cell's clear floor is the 3 x 3 tiles 4x+1..4x+3, and an open passage is the 3 tiles of the lattice line between two
// cells. The lattice posts and every closed segment stay wall. The map is the kit frame shifted by half a metre.
std::shared_ptr<const GameMap> build_maze_map(const labyrinth::fair::Layout& l) {
    if (l.walls.size() != size_t(kSize) * kSize) return nullptr;
    std::vector<std::string> rows(size_t(kTiles), std::string(size_t(kTiles), '#'));
    auto open_bit = [&](int cx, int cy, int bit) { return (l.walls[size_t(cy * kSize + cx)] >> bit) & 1; };
    for (int cy = 0; cy < kSize; ++cy)
        for (int cx = 0; cx < kSize; ++cx) {
            for (int dy = 1; dy <= 3; ++dy)
                for (int dx = 1; dx <= 3; ++dx) rows[size_t(4 * cy + dy)][size_t(4 * cx + dx)] = '.';
            if (cx + 1 < kSize && open_bit(cx, cy, 1))
                for (int d = 1; d <= 3; ++d) rows[size_t(4 * cy + d)][size_t(4 * cx + 4)] = '.';
            if (cy + 1 < kSize && open_bit(cx, cy, 2))
                for (int d = 1; d <= 3; ++d) rows[size_t(4 * cy + 4)][size_t(4 * cx + d)] = '.';
        }
    std::string text = "{\"format\":1,\"name\":\"Labyrinth\",\"tile_size_m\":1,\"width\":" + std::to_string(kTiles) +
                       ",\"height\":" + std::to_string(kTiles) +
                       ",\"legend\":{\".\":{\"name\":\"floor\",\"walkable\":true},\"#\":{\"name\":\"wall\",\"walkable\":false,\"cover\":3}}"
                       ",\"terrain\":[";
    std::string reg = "\"regions\":[";
    for (int y = 0; y < kTiles; ++y) {
        text += (y ? ",\"" : "\"") + rows[size_t(y)] + "\"";
        reg += (y ? ",\"" : "\"") + std::string(size_t(kTiles), 'a') + "\"";
    }
    text += "]," + reg + "],\"region_info\":{\"a\":{\"name\":\"Labyrinth\",\"kind\":\"maze\"}},";
    text += "\"starts\":{\"sparta\":[1,1],\"thebes\":[" + std::to_string(kTiles - 2) + "," + std::to_string(kTiles - 2) + "]},\"features\":[]}";
    std::string err;
    auto m = GameMap::parse_text(text, &err);
    if (!m) return nullptr;
    return std::make_shared<const GameMap>(std::move(*m));
}

std::vector<Vec2> default_maze_gates(const GameMap& map, size_t n) {
    // Out on the flanks, away from the central chokepoint where the armies meet: two on the middle edges, four in the
    // quarters. Exploring the map is what finds them (no arrows point at them).
    const float w = map.world_width(), h = map.world_height();
    const Vec2 spots[6] = {{0.10f, 0.50f}, {0.90f, 0.50f}, {0.22f, 0.26f}, {0.78f, 0.26f}, {0.22f, 0.74f}, {0.78f, 0.74f}};
    std::vector<Vec2> out;
    // A gate stands in the open: the nearest tile with open ground on every side of it, and three tiles of it to the
    // south, where the strategy camera looks from, so neither rock nor cliff covers the door.
    const auto open = [&](int tx, int ty) {
        for (int oy = -1; oy <= 3; ++oy)
            for (int ox = -1; ox <= 1; ++ox)
                if (!map.walkable_tile(tx + ox, ty + oy)) return false;
        return true;
    };
    for (size_t i = 0; i < n && i < 6; ++i) {
        const Vec2 want{w * spots[i].x, h * spots[i].y};
        const int cx = map.tile_of(want.x), cy = map.tile_of(want.y);
        Vec2 best = map.nearest_walkable(want);
        float best_d = 1e30f;
        for (int ty = cy - 8; ty <= cy + 8; ++ty)
            for (int tx = cx - 8; tx <= cx + 8; ++tx) {
                const float d = distance(map.tile_center(tx, ty), want);
                if (d < best_d && open(tx, ty)) best_d = d, best = map.tile_center(tx, ty);
            }
        out.push_back(best);
    }
    return out;
}

std::vector<MazeCell> maze_entrances(const labyrinth::fair::Layout& l) {
    const int last = kSize - 1;
    std::vector<MazeCell> out{{kCentre, 0}, {kCentre, last}};
    const MazeCell shafts[4] = {{0, 0}, {last, 0}, {last, last}, {0, last}};
    for (size_t i = 0; i < 4; ++i)
        if (l.shaft_open[i]) out.push_back(shafts[i]);
    return out;
}

MazeHost::MazeHost(uint64_t match_seed, uint32_t season)
    : layout_(labyrinth::fair::generate(match_seed, season)), graph_(layout_), map_(build_maze_map(layout_)), match_seed_(match_seed), layout_season_(season) {
    minotaur_ = std::make_unique<labyrinth::Minotaur>(&graph_, labyrinth::MinotaurConfig{}, match_seed ^ season);
    // One shard vault per quarter: among that quarter's dead ends at least 18 steps from the chamber, the one the seed
    // picks (the deepest dead end when the quarter has none that far). Never inside the chamber.
    const std::vector<int> depth = labyrinth::fair::depths(layout_);
    uint64_t rng = match_seed * 0x9E3779B97F4A7C15ull + season + 0x5851F42D4C957F2Dull;
    for (int q = 0; q < 4; ++q) {
        std::vector<int> far, any;
        for (int cy = 0; cy < kSize; ++cy)
            for (int cx = 0; cx < kSize; ++cx) {
                if ((cx > kCentre ? 1 : 0) + (cy > kCentre ? 2 : 0) != q || std::abs(cx - kCentre) <= kChamberR + 1 || std::abs(cy - kCentre) <= kChamberR + 1) continue;
                const uint8_t bits = layout_.walls[size_t(cy * kSize + cx)] & 15;
                const int d = depth[size_t(cy * kSize + cx)];
                if (d < 0 || (bits & (bits - 1)) != 0 || bits == 0) continue;
                any.push_back(cy * kSize + cx);
                if (d >= 18) far.push_back(cy * kSize + cx);
            }
        if (any.empty()) continue;
        rng ^= rng >> 30, rng *= 0xBF58476D1CE4E5B9ull, rng ^= rng >> 27, rng *= 0x94D049BB133111EBull, rng ^= rng >> 31;
        int cell;
        if (!far.empty()) cell = far[size_t(rng % far.size())];
        else cell = *std::max_element(any.begin(), any.end(), [&](int a, int b) { return depth[size_t(a)] < depth[size_t(b)]; });
        vaults_.push_back({maze_to_world_pos(maze_cell_centre(cell % kSize, cell / kSize)), false});
    }
}

Vec2 MazeHost::heart_pos() const { return maze_to_world_pos(maze_cell_centre(kCentre, kCentre)); }

std::vector<Vec2> MazeHost::entrance_positions() const {
    std::vector<Vec2> out;
    for (const MazeCell& c : maze_entrances(layout_)) out.push_back(maze_to_world_pos(maze_cell_centre(c.x, c.y)));
    return out;
}

void MazeHost::respawn(int deaths) {
    ++respawns_;
    minotaur_ = std::make_unique<labyrinth::Minotaur>(&graph_, labyrinth::MinotaurConfig{}, match_seed_ ^ layout_season_ ^ (uint64_t(respawns_) << 32));
    for (int i = 0; i < deaths && i < int(labyrinth::kMaxLevel); ++i) minotaur_->fail_attempt();
}

void MazeHost::enrage(int levels) {
    for (int i = 0; i < levels; ++i) minotaur_->fail_attempt();
}

bool MazeHost::in_chamber(Vec2 world) const {
    const Vec2 nav = {world.x - kMazeWorldX - kNavOffsetM, world.y - kNavOffsetM};
    const int cx = int(nav.x / 4.0f), cy = int(nav.y / 4.0f);
    return nav.x >= 0 && nav.y >= 0 && std::abs(cx - kCentre) <= kChamberR && std::abs(cy - kCentre) <= kChamberR;
}

MazeHost::Outcome MazeHost::step(const std::vector<Body>& heroes) {
    Outcome out;
    std::vector<labyrinth::Intruder> in;
    std::vector<uint32_t> ids;
    for (const Body& b : heroes) {
        labyrinth::Intruder i;
        i.id = uint16_t(ids.size() + 1);
        i.x_cm = int32_t((b.pos.x - kMazeWorldX - kNavOffsetM) * 100.0f);
        i.y_cm = int32_t((b.pos.y - kNavOffsetM) * 100.0f);
        i.loud = b.loud;
        in.push_back(i);
        ids.push_back(b.id);
        if (in_chamber(b.pos) && rewarded_.insert(b.id).second) out.reached.push_back(b.id);
        for (size_t v = 0; v < vaults_.size(); ++v)
            if (!vaults_[v].taken && distance(b.pos, vaults_[v].pos) <= kVaultReachM) {
                vaults_[v].taken = true;
                out.looted.push_back({b.id, v});
            }
    }
    const labyrinth::StepResult r = minotaur_->step(std::span<const labyrinth::Intruder>(in.data(), in.size()));
    if (r.hit && *r.hit >= 1 && *r.hit <= ids.size()) out.caught.push_back(ids[*r.hit - 1]);
    return out;
}

MonsterState MazeHost::monster_state() const {
    const labyrinth::MinotaurState& s = minotaur_->state();
    MonsterState m;
    m.x_cm = int32_t((kMazeWorldX + kNavOffsetM) * 100.0f) + s.x;
    m.y_cm = int32_t(kNavOffsetM * 100.0f) + s.y;
    static const uint16_t kHeading[4] = {49152, 0, 16384, 32768};  // N E S W (0 = +x, turning toward +y)
    m.heading = kHeading[s.dir & 3];
    m.id = kMinotaurMonsterId;
    m.mode = uint8_t(s.mode);
    m.flags = s.mode == labyrinth::Mode::kStunned ? 0 : kMonsterMoving;
    m.kind = kMonsterKindMinotaur;
    return m;
}

}  // namespace gorgo::game
