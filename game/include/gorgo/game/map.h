// The shared map: one tile grid that every faction plays on.
//
// Format and rules: docs/prototype.md ("The map"). Positions in this class are
// in metres from the map's top-left corner, x to the right and y down the
// rows. Tile (tx, ty) covers [tx * tile, (tx + 1) * tile) in each axis.
#pragma once

#include <array>
#include <cstdint>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

#include "gorgo/game/json.h"

namespace gorgo::game {

struct Vec2 {
    float x = 0, y = 0;
    friend bool operator==(const Vec2&, const Vec2&) = default;
};
inline Vec2 operator+(Vec2 a, Vec2 b) { return {a.x + b.x, a.y + b.y}; }
inline Vec2 operator-(Vec2 a, Vec2 b) { return {a.x - b.x, a.y - b.y}; }
inline Vec2 operator*(Vec2 a, float s) { return {a.x * s, a.y * s}; }
float length(Vec2 v);
float distance(Vec2 a, Vec2 b);
// The vector scaled to length 1, or zero if it is (nearly) zero.
Vec2 normalized(Vec2 v);

struct TerrainType {
    std::string name;
    bool walkable = true;
    int cover = 0;
};

struct Landmark {
    std::string kind;  // a building the client draws that the game gives a use: "athenian_house", "watch_tower"
    Vec2 pos;
};

struct Feature {
    std::string type;  // "chokepoint", "bronze_mine", "sanctuary", ...
    int tx = 0, ty = 0;
    char region = 0;   // 0 if none
};

// What the models the client draws take up of the ground (shapes.inc): rounded boxes, round when both halves are 0.
constexpr float kShotHeight = 2.5f;  // the most of a solid thing that stops a shot, in metres above the ground
struct PropShape {
    std::string_view model;
    float x, z, hx, hz, r, h;  // at scale 1, in the model's own frame
};
struct BuildingPart {
    int kind, athens;  // kind 0 is the mine
    float x, z, hx, hz, h;
};
// How far from its origin a prop of this model reaches at scale 1 (0 if it blocks nothing).
float prop_reach(std::string_view model);

class GameMap {
public:
    static constexpr int kMaxSize = 256;

    // Parses and validates a map. On failure returns nullopt with a message
    // that names the problem.
    static std::optional<GameMap> parse(const Json& json, std::string* error = nullptr);
    static std::optional<GameMap> parse_text(std::string_view text, std::string* error = nullptr);
    static std::optional<GameMap> load_file(const std::string& path, std::string* error = nullptr);

    const std::string& name() const { return name_; }
    uint64_t seed() const { return seed_; }
    int width() const { return width_; }
    int height() const { return height_; }
    float tile_size() const { return tile_size_; }
    float world_width() const { return float(width_) * tile_size_; }
    float world_height() const { return float(height_) * tile_size_; }

    bool in_bounds_tile(int tx, int ty) const { return tx >= 0 && ty >= 0 && tx < width_ && ty < height_; }
    char terrain_char(int tx, int ty) const;                 // 0 outside the map
    const TerrainType* terrain_at_tile(int tx, int ty) const;  // nullptr outside the map
    bool walkable_tile(int tx, int ty) const;                // false outside the map
    const std::vector<Landmark>& landmarks() const { return landmarks_; }  // from <map>.solids.json
    void add_landmark(Landmark l) { landmarks_.push_back(std::move(l)); }
    char region_at_tile(int tx, int ty) const;               // 0 outside the map
    std::string region_name(char region) const;
    std::string region_kind(char region) const;

    int tile_of(float meters) const;  // floor(meters / tile), safe for negatives
    bool walkable(Vec2 p) const { return walkable_tile(tile_of(p.x), tile_of(p.y)); }
    Vec2 tile_center(int tx, int ty) const;

    // Moves a circle of `radius` by `delta`, sliding along obstacles instead of
    // stopping dead. Never ends inside a blocked tile or outside the map.
    Vec2 move_and_slide(Vec2 from, Vec2 delta, float radius) const;

    // Things standing on open ground that nothing walks through (trunks, bushes, columns, houses): a box of `half`
    // turned by `yaw`, rounded by `radius`; a circle when `half` is zero. Read from <map>.solids.json beside the map
    // file, which the client writes from what it draws.
    struct Solid {
        Vec2 pos;
        float radius = 0;
        Vec2 half{};
        float yaw = 0;  // as the client turns a model: about the up axis, radians
        float top = kShotHeight;  // shots this high above the ground fly over it
    };
    // Is `p` on the timber dock that runs out from the port (where the map's port faces the sea)?
    bool on_dock(Vec2 p) const;
    void add_solid(Solid s) { add_solid(s, s.pos); }
    void add_solid(Solid s, Vec2 origin);  // `origin`: where the thing it is part of stands (it goes when that ground does)
    // Everything that blocks of one drawn model, at `pos`, turned and scaled as it is drawn.
    void add_prop(std::string_view model, Vec2 pos, float yaw, float scale);
    // Is `p` inside one of them? Given `above` (a shot's height over the ground), only things that reach higher count.
    bool in_solid(Vec2 p, float above = 0) const;
    size_t solid_count() const { return solid_count_; }
    // Buildings and mines: boxes that come and go during a match (footprint() below), replaced as a whole.
    struct Block {
        Vec2 pos, half;
        bool shot = false;  // stops shots too (buildings do not: they are hit)
        float top = kShotHeight;  // as Solid's
    };
    void set_blocks(std::vector<Block> blocks);  // what has been built this tick, on top of what the map itself has
    const std::vector<Block>& fixed_blocks() const { return fixed_blocks_; }  // the map's own, which never come down
    // Adds the boxes of a building (or, kind 0, a mine) standing at `pos`. Tooth fields and wheat fields are walked
    // over and add none, except Athens' tooth field, which is a market stall. Kinds 20 and up are the fixtures below.
    static constexpr int kShrine = 20, kTradePost = 21, kWatchFire = 22, kRiddleStone = 23, kExchange = 24, kMazeGate = 25, kWolfDen = 26, kFair = 27, kSpartanCamp = 28;
    static void add_building_blocks(std::vector<Block>& out, int kind, bool athens, Vec2 pos);
    // Pushes a circle of `radius` at `p` out of any solid or block it overlaps.
    Vec2 push_out(Vec2 p, float radius) const;
    // A short way from `from` to `to` (within a dozen metres) past the things the tile routes cannot see: trunks, posts and
    // fixtures can pocket a wide walker between them. Empty when the straight line is already clear of them, or none is found.
    std::vector<Vec2> way_round(Vec2 from, Vec2 to, float radius) const;
    // Whether a walker of `radius` there stands in a building. (push_out cannot tell: between two that overlap, each
    // pushes it back into the other and it ends where it began.)
    bool in_block(Vec2 p, float radius) const { return crosses_block(p, p, radius - 0.01f); }

    // The height of the ground at a point, in metres: 0 on grass, hills rise to a few metres and slope smoothly (the
    // height of each tile corner is the mean of the WALKABLE tiles that meet there, so the foot of a mountain is at the
    // level of the land beside it, and everything that stands on the ground follows it). The client builds the same surface.
    float ground_height(Vec2 p) const;
    float corner_height(int cx, int cy) const;
    // How high the obstacle on a tile stands, in metres: 0 for open ground (and water, which you can throw across), a
    // few metres for forest (a lob clears it), a great deal for mountains.
    float blocker_height_tile(int tx, int ty) const;
    // Whether the tile stops sight lines and javelins: blocked terrain except
    // water (you can see and throw across a river).
    bool blocks_sight_tile(int tx, int ty) const;
    // How far a ray from `from` along the unit vector `dir` goes, up to
    // `max_distance`, before it meets terrain that blocks sight.
    float ray_distance(Vec2 from, Vec2 dir, float max_distance) const;

    // The nearest walkable tile centre to `p` (p itself if it is walkable).
    Vec2 nearest_walkable(Vec2 p) const;

    // Waypoints from `from` to `to` that avoid blocked tiles, not including
    // `from`. Empty if there is no route. If `to` is not walkable the route
    // goes to the nearest walkable tile. `radius` is the walker's: a leg that a building stands across is routed
    // round it on a finer grid, through gaps wide enough for that walker.
    std::vector<Vec2> find_path(Vec2 from, Vec2 to, float radius = 0.55f) const;
    // Length of that route in metres, or a negative number if there is none.
    float path_length(Vec2 from, Vec2 to) const;

    // Reshaping (the Gods): change one tile to a terrain the map's legend names, clearing whatever grew there.
    char terrain_code(std::string_view name) const;  // 0 if the legend has none
    void set_terrain(int tx, int ty, char code);

    Vec2 start(const std::string& faction) const;  // metres; (0,0) if missing
    bool has_start(const std::string& faction) const;
    const std::vector<Feature>& features() const { return features_; }
    std::vector<const Feature*> features_of(std::string_view type) const;

    // Checks the extra rules prototype 0 relies on (docs/prototype.md): starts
    // connected, a chokepoint, starts about equally far from it, and bronze
    // within reach of the Theban start. Returns one message per broken rule.
    std::vector<std::string> prototype_problems() const;

private:
    struct RegionInfo {
        std::string name, kind;
    };

    std::string name_;
    uint64_t seed_ = 0;
    int width_ = 0, height_ = 0;
    float tile_size_ = 4.0f;
    std::vector<char> terrain_, regions_;
    std::array<TerrainType, 256> legend_{};
    std::vector<Landmark> landmarks_;
    struct Placed {
        Solid s;
        float cos = 1, sin = 0;
        int tile = 0;  // where its thing stands
        bool gone = false;
    };
    std::vector<Placed> solids_;
    std::vector<std::vector<uint32_t>> near_;  // per tile: the solids a walker there might touch
    Vec2 pushed_once(Vec2 p, float radius) const;
    // The way from `from` to `to` among buildings, on a half-metre grid near the two. Empty if there is none.
    std::vector<Vec2> detour(Vec2 from, Vec2 to, float radius) const;
    std::vector<Block> blocks_;
    std::vector<std::vector<uint32_t>> blocks_near_;  // per tile: the blocks a walker there might touch
    std::vector<size_t> blocks_tiles_;                // the tiles with any
    void index_blocks();
    std::vector<Block> fixed_blocks_;  // the port and the Spartan's camp
    void add_port_blocks();            // if the port stands on the water
    void add_camp_blocks();
    bool crosses_block(Vec2 a, Vec2 b, float radius) const;
    size_t solid_count_ = 0;
    std::array<bool, 256> in_legend_{};
    std::array<RegionInfo, 256> region_info_{};
    std::vector<std::pair<std::string, std::pair<int, int>>> starts_;
    std::vector<Feature> features_;
};

}  // namespace gorgo::game
