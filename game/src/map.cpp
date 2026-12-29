#include "gorgo/game/map.h"

#include <algorithm>
#include <cmath>
#include <fstream>
#include <functional>
#include <queue>
#include <sstream>

namespace gorgo::game {

float length(Vec2 v) { return std::sqrt(v.x * v.x + v.y * v.y); }
float distance(Vec2 a, Vec2 b) { return length(a - b); }
namespace {
constexpr PropShape kPropShapes[] = {
#define SHAPE(model, x, z, hx, hz, r, h) {model, x, z, hx, hz, r, h},
#define PART(kind, athens, x, z, hx, hz)
#define FIXTURE(kind, athens, x, z, hx, hz, h)
#include "gorgo/game/shapes.inc"
#undef SHAPE
#undef PART
#undef FIXTURE
};
constexpr BuildingPart kBuildingParts[] = {
#define SHAPE(model, x, z, hx, hz, r, h)
#define PART(kind, athens, x, z, hx, hz) {kind, athens, x, z, hx, hz, kShotHeight},
#define FIXTURE(kind, athens, x, z, hx, hz, h) {kind, athens, x, z, hx, hz, h},
#include "gorgo/game/shapes.inc"
#undef SHAPE
#undef PART
#undef FIXTURE
};
constexpr float kWalkerReach = 3.5f;  // no walker is wider: solids are listed in every tile this near them
}  // namespace

float prop_reach(std::string_view model) {
    float far = 0;
    for (const PropShape& s : kPropShapes)
        if (s.model == model) far = std::max(far, std::hypot(std::fabs(s.x) + s.hx, std::fabs(s.z) + s.hz) + s.r);
    return far;
}

void GameMap::add_building_blocks(std::vector<Block>& out, int kind, bool athens, Vec2 pos) {
    bool own = false;  // Athens has rows of its own for this kind
    for (const BuildingPart& p : kBuildingParts) own = own || (athens && p.kind == kind && p.athens == 1);
    for (const BuildingPart& p : kBuildingParts)
        if (p.kind == kind && p.athens == (own ? 1 : 0)) out.push_back({pos + Vec2{p.x, p.z}, {p.hx, p.hz}, kind >= kShrine, p.h});
}

void GameMap::set_blocks(std::vector<Block> blocks) {
    blocks.insert(blocks.end(), fixed_blocks_.begin(), fixed_blocks_.end());
    blocks_ = std::move(blocks);
    index_blocks();
}

void GameMap::index_blocks() {
    for (const size_t i : blocks_tiles_) blocks_near_[i].clear();
    blocks_tiles_.clear();
    if (blocks_.empty()) return;
    blocks_near_.resize(size_t(width_) * size_t(height_));
    for (uint32_t k = 0; k < blocks_.size(); ++k) {
        const Block& b = blocks_[k];
        const float fx = b.half.x + kWalkerReach, fy = b.half.y + kWalkerReach;
        for (int y = std::max(0, tile_of(b.pos.y - fy)); y <= std::min(height_ - 1, tile_of(b.pos.y + fy)); ++y)
            for (int x = std::max(0, tile_of(b.pos.x - fx)); x <= std::min(width_ - 1, tile_of(b.pos.x + fx)); ++x) {
                const size_t i = size_t(y) * size_t(width_) + size_t(x);
                if (blocks_near_[i].empty()) blocks_tiles_.push_back(i);
                blocks_near_[i].push_back(k);
            }
    }
}

void GameMap::add_prop(std::string_view model, Vec2 pos, float yaw, float scale) {
    const float c = std::cos(yaw), s = std::sin(yaw);
    for (const PropShape& k : kPropShapes)
        if (k.model == model) {
            const Vec2 at = pos + Vec2{k.x * c + k.z * s, -k.x * s + k.z * c} * scale;
            const float top = k.h < kShotHeight ? std::min(kShotHeight, k.h * scale) : kShotHeight;
            add_solid({at, k.r * scale, Vec2{k.hx, k.hz} * scale, yaw, top}, pos);
        }
}

Vec2 normalized(Vec2 v) {
    const float l = length(v);
    return l < 1e-6f ? Vec2{} : Vec2{v.x / l, v.y / l};
}

namespace {

bool fail(std::string* error, const std::string& message) {
    if (error) *error = message;
    return false;
}

std::optional<int> int_member(const Json& obj, std::string_view key) {
    const Json* v = obj.find(key);
    if (!v) return std::nullopt;
    auto n = v->as_int();
    if (!n || *n < INT32_MIN || *n > INT32_MAX) return std::nullopt;
    return int(*n);
}

}  // namespace

std::optional<GameMap> GameMap::parse(const Json& json, std::string* error) {
    GameMap m;
    auto bad = [&](const std::string& message) -> std::optional<GameMap> {
        fail(error, message);
        return std::nullopt;
    };

    if (!json.is_object()) return bad("the map must be a JSON object");
    if (int_member(json, "format") != 1) return bad("\"format\" must be 1");
    if (const Json* n = json.find("name")) {
        const std::string* s = n->as_string();
        if (!s) return bad("\"name\" must be a string");
        m.name_ = *s;
    }
    if (const Json* s = json.find("seed")) {
        auto v = s->as_int();
        if (!v || *v < 0) return bad("\"seed\" must be a non-negative whole number");
        m.seed_ = uint64_t(*v);
    }
    if (const Json* t = json.find("tile_size_m")) {
        auto v = t->as_number();
        if (!v || !(*v >= 0.5) || *v > 64.0) return bad("\"tile_size_m\" must be a number from 0.5 to 64");
        m.tile_size_ = float(*v);
    }
    auto w = int_member(json, "width");
    auto h = int_member(json, "height");
    if (!w || !h || *w < 1 || *h < 1 || *w > kMaxSize || *h > kMaxSize)
        return bad("\"width\" and \"height\" must be whole numbers from 1 to 256");
    m.width_ = *w;
    m.height_ = *h;

    // Legend first: the terrain rows are checked against it.
    const Json* legend = json.find("legend");
    if (!legend || !legend->is_object()) return bad("\"legend\" must be an object");
    for (const auto& [key, val] : *legend->as_object()) {
        if (key.size() != 1) return bad("legend keys must be single characters, got \"" + key + "\"");
        const auto idx = static_cast<unsigned char>(key[0]);
        const Json* name = val.find("name");
        const Json* walk = val.find("walkable");
        if (!val.is_object() || !name || !name->as_string() || !walk || !walk->as_bool())
            return bad("legend entry \"" + key + "\" needs a \"name\" string and a \"walkable\" boolean");
        TerrainType t;
        t.name = *name->as_string();
        t.walkable = *walk->as_bool();
        if (const Json* c = val.find("cover")) {
            auto v = c->as_int();
            if (!v || *v < 0 || *v > 3) return bad("legend entry \"" + key + "\": \"cover\" must be 0 to 3");
            t.cover = int(*v);
        }
        m.legend_[idx] = std::move(t);
        m.in_legend_[idx] = true;
    }

    auto read_rows = [&](const char* field, std::vector<char>& out) -> bool {
        const Json* rows = json.find(field);
        const Json::Array* a = rows ? rows->as_array() : nullptr;
        if (!a || int(a->size()) != m.height_)
            return fail(error, std::string("\"") + field + "\" must be an array of " + std::to_string(m.height_) + " strings");
        out.reserve(size_t(m.width_) * size_t(m.height_));
        for (size_t y = 0; y < a->size(); ++y) {
            const std::string* row = (*a)[y].as_string();
            if (!row || int(row->size()) != m.width_)
                return fail(error, std::string("\"") + field + "\" row " + std::to_string(y) + " must be a string of " +
                                       std::to_string(m.width_) + " characters");
            out.insert(out.end(), row->begin(), row->end());
        }
        return true;
    };
    if (!read_rows("terrain", m.terrain_) || !read_rows("regions", m.regions_)) return std::nullopt;
    for (size_t i = 0; i < m.terrain_.size(); ++i) {
        if (!m.in_legend_[static_cast<unsigned char>(m.terrain_[i])])
            return bad(std::string("terrain character '") + m.terrain_[i] + "' at tile (" + std::to_string(i % size_t(m.width_)) +
                       ", " + std::to_string(i / size_t(m.width_)) + ") is not in the legend");
    }

    if (const Json* info = json.find("region_info")) {
        if (!info->is_object()) return bad("\"region_info\" must be an object");
        for (const auto& [key, val] : *info->as_object()) {
            if (key.size() != 1) return bad("region_info keys must be single characters");
            const Json* name = val.find("name");
            const Json* kind = val.find("kind");
            if (!name || !name->as_string() || !kind || !kind->as_string())
                return bad("region_info entry \"" + key + "\" needs \"name\" and \"kind\" strings");
            m.region_info_[static_cast<unsigned char>(key[0])] = {*name->as_string(), *kind->as_string()};
        }
    }
    for (char c : m.regions_) {
        if (m.region_info_[static_cast<unsigned char>(c)].name.empty())
            return bad(std::string("region character '") + c + "' is used but has no entry in \"region_info\"");
    }

    const Json* starts = json.find("starts");
    if (!starts || !starts->is_object()) return bad("\"starts\" must be an object");
    for (const auto& [faction, pos] : *starts->as_object()) {
        const Json::Array* a = pos.as_array();
        if (!a || a->size() != 2 || !(*a)[0].as_int() || !(*a)[1].as_int())
            return bad("start \"" + faction + "\" must be [x, y] in tiles");
        const int tx = int(*(*a)[0].as_int()), ty = int(*(*a)[1].as_int());
        if (!m.walkable_tile(tx, ty)) return bad("start \"" + faction + "\" is not on a walkable tile");
        m.starts_.push_back({faction, {tx, ty}});
    }

    if (const Json* feats = json.find("features")) {
        const Json::Array* a = feats->as_array();
        if (!a) return bad("\"features\" must be an array");
        for (const Json& f : *a) {
            const Json* type = f.find("type");
            auto x = int_member(f, "x");
            auto y = int_member(f, "y");
            if (!type || !type->as_string() || !x || !y) return bad("each feature needs \"type\" (string), \"x\" and \"y\" (whole numbers)");
            if (!m.in_bounds_tile(*x, *y)) return bad("feature \"" + *type->as_string() + "\" is outside the map");
            Feature feature{*type->as_string(), *x, *y, 0};
            if (const Json* r = f.find("region")) {
                const std::string* rs = r->as_string();
                if (!rs || rs->size() != 1) return bad("a feature's \"region\" must be a single character");
                feature.region = (*rs)[0];
            }
            m.features_.push_back(std::move(feature));
        }
    }
    m.add_port_blocks();
    m.add_camp_blocks();
    return m;
}

std::optional<GameMap> GameMap::parse_text(std::string_view text, std::string* error) {
    std::string json_error;
    auto json = Json::parse(text, &json_error);
    if (!json) {
        fail(error, "not valid JSON: " + json_error);
        return std::nullopt;
    }
    return parse(*json, error);
}

std::optional<GameMap> GameMap::load_file(const std::string& path, std::string* error) {
    std::ifstream in(path, std::ios::binary);
    if (!in) {
        fail(error, "cannot open " + path);
        return std::nullopt;
    }
    std::ostringstream ss;
    ss << in.rdbuf();
    auto map = parse_text(ss.str(), error);
    if (!map) return map;
    // The solid things the client draws on this map, if it has a list of them.
    const size_t dot = path.rfind(".json");
    if (dot == std::string::npos) return map;
    std::ifstream extra(path.substr(0, dot) + ".solids.json", std::ios::binary);
    if (!extra) return map;
    std::ostringstream es;
    es << extra.rdbuf();
    const auto doc = Json::parse(es.str());
    if (const Json* sites = doc ? doc->find("sites") : nullptr; sites && sites->as_array())
        for (const Json& row : *sites->as_array()) {
            const auto* c = row.as_array();
            if (!c || c->size() != 3 || !(*c)[0].as_string() || !(*c)[1].as_number() || !(*c)[2].as_number()) continue;
            map->add_landmark({*(*c)[0].as_string(), {float(*(*c)[1].as_number()), float(*(*c)[2].as_number())}});
        }
    const Json* list = doc ? doc->find("props") : nullptr;
    if (!list || !list->as_array()) return map;
    for (const Json& row : *list->as_array()) {
        const auto* c = row.as_array();  // [model, x, y, yaw, scale], as the client draws it
        if (!c || c->size() != 5 || !(*c)[0].as_string() || !(*c)[1].as_number() || !(*c)[2].as_number() || !(*c)[3].as_number() || !(*c)[4].as_number()) continue;
        map->add_prop(*(*c)[0].as_string(), {float(*(*c)[1].as_number()), float(*(*c)[2].as_number())}, float(*(*c)[3].as_number()), float(*(*c)[4].as_number()));
    }
    return map;
}

char GameMap::terrain_char(int tx, int ty) const { return in_bounds_tile(tx, ty) ? terrain_[size_t(ty) * size_t(width_) + size_t(tx)] : 0; }
char GameMap::region_at_tile(int tx, int ty) const { return in_bounds_tile(tx, ty) ? regions_[size_t(ty) * size_t(width_) + size_t(tx)] : 0; }

const TerrainType* GameMap::terrain_at_tile(int tx, int ty) const {
    if (!in_bounds_tile(tx, ty)) return nullptr;
    return &legend_[static_cast<unsigned char>(terrain_char(tx, ty))];
}
bool GameMap::walkable_tile(int tx, int ty) const {
    const TerrainType* t = terrain_at_tile(tx, ty);
    return t && t->walkable;
}
std::string GameMap::region_name(char r) const { return region_info_[static_cast<unsigned char>(r)].name; }
std::string GameMap::region_kind(char r) const { return region_info_[static_cast<unsigned char>(r)].kind; }

int GameMap::tile_of(float meters) const { return int(std::floor(meters / tile_size_)); }
Vec2 GameMap::tile_center(int tx, int ty) const { return {(float(tx) + 0.5f) * tile_size_, (float(ty) + 0.5f) * tile_size_}; }

namespace {
// True if a circle at p with the given radius touches only walkable tiles.
bool fits(const GameMap& m, Vec2 p, float r) {
    const int x0 = m.tile_of(p.x - r), x1 = m.tile_of(p.x + r);
    const int y0 = m.tile_of(p.y - r), y1 = m.tile_of(p.y + r);
    for (int ty = y0; ty <= y1; ++ty)
        for (int tx = x0; tx <= x1; ++tx)
            if (!m.walkable_tile(tx, ty)) return false;
    return true;
}

// The nearest point to `p` where a walker of radius `r` stands clear of the walls, or `p` if none is close.
Vec2 eased(const GameMap& m, Vec2 p, float r) {
    for (const float d : {0.002f, 0.05f, 0.15f, 0.3f, r})
        for (const Vec2 dir : {Vec2{1, 0}, Vec2{-1, 0}, Vec2{0, 1}, Vec2{0, -1}, Vec2{1, 1}, Vec2{-1, 1}, Vec2{1, -1}, Vec2{-1, -1}})
            if (const Vec2 q = p + dir * d; fits(m, q, r)) return q;
    return p;
}
}  // namespace

Vec2 GameMap::move_and_slide(Vec2 from, Vec2 delta, float radius) const {
    // Small steps, so a fast mover cannot jump over a thin obstacle.
    const float step_max = std::max(0.1f, tile_size_ * 0.25f);
    const int steps = std::max(1, int(std::ceil(length(delta) / step_max)));
    const Vec2 step = delta * (1.0f / float(steps));
    Vec2 p = from;
    // A walker already a hair inside a wall (a rounding in the Labyrinth's shifted frame, or set down or closed in too
    // near one) would be refused every step, for good: first ease it clear.
    if (!fits(*this, p, radius) && walkable_tile(tile_of(p.x), tile_of(p.y))) p = eased(*this, p, radius);
    for (int i = 0; i < steps; ++i) {
        const Vec2 before = p;
        if (fits(*this, {p.x + step.x, p.y}, radius)) p.x += step.x;
        if (fits(*this, {p.x, p.y + step.y}, radius)) p.y += step.y;
        if (solid_count_ || !blocks_.empty()) {
            Vec2 out = push_out(p, radius);
            // Dead on a trunk, pushing straight back would stop the walker: lean to one side so it goes round.
            if (distance(out, before) < length(step) * 0.2f && distance(out, p) > 0.001f) {
                const Vec2 side = normalized({-step.y, step.x}) * length(step);
                out = push_out(out + side, radius);
            }
            // Wedged between two things, the push out of one ends inside the other: stay put rather than pass through.
            if (fits(*this, out, radius) && (distance(pushed_once(out, radius - 0.02f), out) < 1e-4f || !(pushed_once(before, radius - 0.02f) == before)))
                p = out;
            else p = before;
        }
    }
    return p;
}

char GameMap::terrain_code(std::string_view name) const {
    for (size_t c = 1; c < legend_.size(); ++c)
        if (in_legend_[c] && legend_[c].name == name) return char(c);
    return 0;
}

void GameMap::set_terrain(int tx, int ty, char code) {
    if (!in_bounds_tile(tx, ty) || !in_legend_[static_cast<unsigned char>(code)]) return;
    const size_t i = size_t(ty) * size_t(width_) + size_t(tx);
    terrain_[i] = code;
    if (!near_.empty())
        for (const uint32_t k : near_[i])
            if (Placed& p = solids_[k]; !p.gone && p.tile == int(i)) p.gone = true, --solid_count_;
}

// What stands on the land of the port and stops a walker, where tools/assets/blender/harbour.py draws it: move one,
// move the other. {along the coast, out to sea (negative: inland), half width, half depth} in metres from the shore;
// the sea is north on every map that has a port, so along-the-coast runs west and out-to-sea runs north. They are
// blocks, like buildings, so that walkers find their way round them; unlike buildings they never come down.
void GameMap::add_port_blocks() {
    static constexpr float kParts[][4] = {
        {-13.0f, -10.0f, 4.0f, 2.0f},  // the stoa
        {8.0f, -2.0f, 1.0f, 1.0f},     // the crane
        {11.7f, -9.7f, 2.0f, 1.6f},    // amphorae, crates and sacks
        {18.0f, -9.0f, 0.5f, 1.2f},    // the net frame
        {-14.6f, -3.6f, 1.64f, 1.3f},  // the shacks
        {-22.5f, -7.4f, 1.45f, 1.45f},
        {15.6f, -3.9f, 1.7f, 1.26f},
        {22.6f, -9.2f, 1.47f, 1.56f},
        {15.0f, -15.2f, 1.77f, 1.3f}};
    for (const Feature& f : features_) {
        const TerrainType* sea = f.type == "port" ? terrain_at_tile(f.tx, f.ty - 1) : nullptr;
        if (!sea || sea->name != "water") continue;
        const Vec2 shore = tile_center(f.tx, f.ty) + Vec2{0.0f, -4.0f};
        for (const auto& part : kParts) fixed_blocks_.push_back({shore + Vec2{-part[0], -part[1]}, {part[2], part[3]}});
    }
    blocks_ = fixed_blocks_;
    index_blocks();
}

// The Spartan's camp round the spot he starts on (client/scripts/spartan_camp.gd draws it). Its back is to the near edge
// of the map, so the way inland stays open: on a map's north side the whole camp is turned about.
void GameMap::add_camp_blocks() {
    if (!has_start("sparta")) return;
    const Vec2 home = start("sparta");
    if (region_kind(region_at_tile(tile_of(home.x), tile_of(home.y))) == "maze") return;  // the Labyrinth's way in is no camp
    const float turn = home.y < world_height() * 0.5f ? -1.0f : 1.0f;
    std::vector<Block> camp;
    add_building_blocks(camp, kSpartanCamp, false, {});
    for (const Block& b : camp) fixed_blocks_.push_back({home + b.pos * turn, b.half, b.shot, b.top});
    blocks_ = fixed_blocks_;
    index_blocks();
}

bool GameMap::on_dock(Vec2 p) const {
    static constexpr float kLine[][2] = {{2.0f, 0.6f}, {1.0f, 7.0f}, {-3.0f, 12.5f}, {-9.0f, 15.5f}};
    constexpr float kHalf = 2.2f;
    for (const Feature& f : features_) {
        const TerrainType* sea = f.type == "port" ? terrain_at_tile(f.tx, f.ty - 1) : nullptr;
        if (!sea || sea->name != "water") continue;
        const Vec2 shore = tile_center(f.tx, f.ty) + Vec2{0.0f, -4.0f};
        for (size_t i = 0; i + 1 < std::size(kLine); ++i) {
            const Vec2 a = shore + Vec2{-kLine[i][0], -kLine[i][1]}, b = shore + Vec2{-kLine[i + 1][0], -kLine[i + 1][1]};
            const Vec2 ab = b - a, ap = p - a;
            const float t = std::clamp((ap.x * ab.x + ap.y * ab.y) / (ab.x * ab.x + ab.y * ab.y), 0.0f, 1.0f);
            if (distance(p, a + ab * t) <= kHalf) return true;
        }
    }
    return false;
}

void GameMap::add_solid(Solid s, Vec2 origin) {
    const int tx = tile_of(origin.x), ty = tile_of(origin.y);
    const float reach = length(s.half) + s.radius;
    if (!in_bounds_tile(tx, ty) || !(reach > 0) || reach > 12.0f) return;
    if (near_.empty()) near_.resize(size_t(width_) * size_t(height_));
    const uint32_t k = uint32_t(solids_.size());
    solids_.push_back({s, std::cos(s.yaw), std::sin(s.yaw), ty * width_ + tx, false});
    const float far = reach + kWalkerReach;
    for (int y = std::max(0, tile_of(s.pos.y - far)); y <= std::min(height_ - 1, tile_of(s.pos.y + far)); ++y)
        for (int x = std::max(0, tile_of(s.pos.x - far)); x <= std::min(width_ - 1, tile_of(s.pos.x + far)); ++x)
            near_[size_t(y) * size_t(width_) + size_t(x)].push_back(k);
    ++solid_count_;
}

Vec2 GameMap::pushed_once(Vec2 p, float radius) const {
    const int bx = tile_of(p.x), by = tile_of(p.y);
    static const std::vector<uint32_t> none;
    for (const uint32_t k : !blocks_.empty() && in_bounds_tile(bx, by) ? blocks_near_[size_t(by) * size_t(width_) + size_t(bx)] : none) {
        const Block& b = blocks_[k];
        const float hx = b.half.x + radius, hy = b.half.y + radius;
        const float dx = p.x - b.pos.x, dy = p.y - b.pos.y;
        if (std::fabs(dx) >= hx || std::fabs(dy) >= hy) continue;
        if (b.shot) {  // a fixture: out along the line from its middle, so a walker slides round it as round a trunk
            const float k2 = 1.0f / std::max({std::fabs(dx) / hx, std::fabs(dy) / hy, 1e-3f});
            p = dx == 0 && dy == 0 ? Vec2{b.pos.x + hx, b.pos.y} : Vec2{b.pos.x + dx * k2, b.pos.y + dy * k2};
            continue;
        }
        // out through the nearest face
        if (hx - std::fabs(dx) < hy - std::fabs(dy)) p.x = b.pos.x + (dx < 0 ? -hx : hx);
        else p.y = b.pos.y + (dy < 0 ? -hy : hy);
    }
    const int cx = tile_of(p.x), cy = tile_of(p.y);
    if (!solid_count_ || !in_bounds_tile(cx, cy)) return p;
    for (const uint32_t k : near_[size_t(cy) * size_t(width_) + size_t(cx)]) {
        const Placed& o = solids_[k];
        if (o.gone) continue;
        const Vec2 d = p - o.s.pos, h = o.s.half;
        const float min = o.s.radius + radius;
        if (std::fabs(d.x) >= h.x + h.y + min || std::fabs(d.y) >= h.x + h.y + min) continue;
        Vec2 at{d.x * o.cos - d.y * o.sin, d.x * o.sin + d.y * o.cos};  // in its own frame
        const auto gap = [h](Vec2 q) { return distance(q, {std::clamp(q.x, -h.x, h.x), std::clamp(q.y, -h.y, h.y)}); };
        if (gap(at) >= min) continue;
        // Out along the line from the middle, not by the nearest face: a walker then slides round a box as round a
        // trunk, and cannot come to rest against the flat of a wall.
        const Vec2 ray = length(at) > 1e-4f ? normalized(at) : Vec2{1, 0};
        float in = length(at), out = in + h.x + h.y + min;
        for (int i = 0; i < 14; ++i) {
            const float mid = (in + out) * 0.5f;
            (gap(ray * mid) < min ? in : out) = mid;
        }
        at = ray * out;
        p = o.s.pos + Vec2{at.x * o.cos + at.y * o.sin, -at.x * o.sin + at.y * o.cos};
    }
    return p;
}

std::vector<Vec2> GameMap::way_round(Vec2 from, Vec2 to, float radius) const {
    const auto clear = [&](Vec2 p) { return fits(*this, p, radius) && distance(pushed_once(p, radius - 0.02f), p) < 1e-4f; };
    const float dist = distance(from, to);
    bool straight = true;
    for (float d = 0.4f; d < dist && straight; d += 0.4f) straight = clear(from + (to - from) * (d / dist));
    if (straight) return {};  // only other walkers are in the way, if anything is

    constexpr int kHalf = 24, kSide = 2 * kHalf + 1;
    constexpr float kCell = 0.5f;
    const auto at = [&](int i) { return from + Vec2{float(i % kSide - kHalf) * kCell, float(i / kSide - kHalf) * kCell}; };
    std::vector<int> parent(size_t(kSide * kSide), -1);
    std::vector<int> queue{kHalf * kSide + kHalf};
    parent[size_t(queue[0])] = queue[0];
    for (size_t head = 0; head < queue.size(); ++head) {  // breadth first: the grid is small and this is rare
        const int i = queue[head], x = i % kSide, y = i / kSide;
        if (distance(at(i), to) <= 0.75f) {
            std::vector<Vec2> way{to};
            int step = 0;
            for (int k = i; parent[size_t(k)] != k; k = parent[size_t(k)]) {  // keep only the turns
                const int move = k - parent[size_t(k)];
                if (move != step) way.push_back(at(k));
                step = move;
            }
            std::reverse(way.begin(), way.end());
            return way;
        }
        for (const auto& [dx, dy] : {std::pair{1, 0}, {-1, 0}, {0, 1}, {0, -1}, {1, 1}, {-1, 1}, {1, -1}, {-1, -1}}) {
            const int nx = x + dx, ny = y + dy;
            if (nx < 0 || ny < 0 || nx >= kSide || ny >= kSide) continue;
            const int n = ny * kSide + nx;
            if (parent[size_t(n)] >= 0 || !clear(at(n)) || (dx && dy && (!clear(at(i + dx)) || !clear(at(i + dy * kSide))))) continue;
            parent[size_t(n)] = i;
            queue.push_back(n);
        }
    }
    return {};
}

// The parts of one thing overlap, so leaving one can lead into the next: go again until nothing moves.
Vec2 GameMap::push_out(Vec2 p, float radius) const {
    for (int pass = 0; pass < 4; ++pass) {
        const Vec2 q = pushed_once(p, radius);
        if (distance(q, p) < 1e-4f) break;
        p = q;
    }
    return p;
}

bool GameMap::in_solid(Vec2 p, float above) const {
    const int cx = tile_of(p.x), cy = tile_of(p.y);
    if (!in_bounds_tile(cx, cy)) return false;
    if (!blocks_.empty())
        for (const uint32_t k : blocks_near_[size_t(cy) * size_t(width_) + size_t(cx)])
            if (const Block& b = blocks_[k]; b.shot && above < b.top && std::fabs(p.x - b.pos.x) < b.half.x && std::fabs(p.y - b.pos.y) < b.half.y) return true;
    if (!solid_count_) return false;
    for (const uint32_t k : near_[size_t(cy) * size_t(width_) + size_t(cx)]) {
        const Placed& o = solids_[k];
        if (o.gone || above >= o.s.top) continue;
        const Vec2 d = p - o.s.pos, h = o.s.half;
        const Vec2 at{d.x * o.cos - d.y * o.sin, d.x * o.sin + d.y * o.cos};
        const Vec2 core{std::clamp(at.x, -h.x, h.x), std::clamp(at.y, -h.y, h.y)};
        const float gap = distance(at, core);
        if (gap < o.s.radius || (gap == 0 && h.x > 0 && h.y > 0)) return true;
    }
    return false;
}

bool GameMap::crosses_block(Vec2 a, Vec2 b, float radius) const {
    if (blocks_.empty()) return false;
    const Vec2 d = b - a;
    const auto meets = [&](const Block& k) {
        const float hx = k.half.x + radius, hy = k.half.y + radius;
        if (std::min(a.x, b.x) > k.pos.x + hx || std::max(a.x, b.x) < k.pos.x - hx || std::min(a.y, b.y) > k.pos.y + hy || std::max(a.y, b.y) < k.pos.y - hy) return false;
        const int steps = std::max(1, int(std::ceil(length(d))));
        for (int i = 0; i <= steps; ++i) {
            const Vec2 p = a + d * (float(i) / float(steps));
            if (std::fabs(p.x - k.pos.x) < hx && std::fabs(p.y - k.pos.y) < hy) return true;
        }
        return false;
    };
    const int x0 = std::max(0, tile_of(std::min(a.x, b.x))), x1 = std::min(width_ - 1, tile_of(std::max(a.x, b.x)));
    const int y0 = std::max(0, tile_of(std::min(a.y, b.y))), y1 = std::min(height_ - 1, tile_of(std::max(a.y, b.y)));
    if ((x1 - x0 + 1) * (y1 - y0 + 1) > 12) return std::any_of(blocks_.begin(), blocks_.end(), meets);  // a long line
    for (int y = y0; y <= y1; ++y)
        for (int x = x0; x <= x1; ++x)
            for (const uint32_t k : blocks_near_[size_t(y) * size_t(width_) + size_t(x)])
                if (meets(blocks_[k])) return true;
    return false;
}

namespace {
float tile_ground(const TerrainType* t) {
    if (!t) return 0.0f;
    if (t->name == "mountain") return 13.0f;
    if (t->name == "water") return -1.6f;
    if (t->name == "hill") return 3.0f;
    return 0.0f;
}
}  // namespace

float GameMap::corner_height(int cx, int cy) const {
    float walk = 0, all = 0;
    int nw = 0, na = 0;
    for (int oy = -1; oy <= 0; ++oy)
        for (int ox = -1; ox <= 0; ++ox) {
            const TerrainType* t = terrain_at_tile(cx + ox, cy + oy);
            const float h = tile_ground(t);
            all += h, ++na;
            if (t && t->walkable) walk += h, ++nw;
        }
    return nw > 0 ? walk / float(nw) : all / float(na);
}

float GameMap::ground_height(Vec2 p) const {
    const float fx = std::clamp(p.x / tile_size_, 0.0f, float(width_) - 0.001f);
    const float fy = std::clamp(p.y / tile_size_, 0.0f, float(height_) - 0.001f);
    const int ix = int(fx), iy = int(fy);
    const float tx = fx - float(ix), ty = fy - float(iy);
    const float a = corner_height(ix, iy), b = corner_height(ix + 1, iy), c = corner_height(ix, iy + 1), d = corner_height(ix + 1, iy + 1);
    return (a + (b - a) * tx) * (1 - ty) + (c + (d - c) * tx) * ty;
}

float GameMap::blocker_height_tile(int tx, int ty) const {
    const TerrainType* t = terrain_at_tile(tx, ty);
    if (!t) return 100.0f;
    if (t->name == "mountain") return 40.0f;
    if (t->name == "forest") return 0.0f;  // open ground: only the trunks drawn on it (solids) stop a shot
    return t->walkable ? 0.0f : (t->name == "water" ? 0.0f : 40.0f);
}

bool GameMap::blocks_sight_tile(int tx, int ty) const {
    const TerrainType* t = terrain_at_tile(tx, ty);
    if (!t) return true;  // the edge of the world
    return !t->walkable && t->name != "water";
}

float GameMap::ray_distance(Vec2 from, Vec2 dir, float max_distance) const {
    const float step = tile_size_ * 0.25f;
    for (float d = 0; d < max_distance; d += step) {
        const Vec2 p = from + dir * d;
        if (blocks_sight_tile(tile_of(p.x), tile_of(p.y))) return std::max(0.0f, d - step);
    }
    return max_distance;
}

Vec2 GameMap::nearest_walkable(Vec2 p) const {
    const int cx = std::clamp(tile_of(p.x), 0, width_ - 1), cy = std::clamp(tile_of(p.y), 0, height_ - 1);
    if (walkable(p)) return p;
    for (int ring = 0; ring < std::max(width_, height_); ++ring) {
        float best = 1e30f;
        Vec2 best_pos = p;
        bool found = false;
        for (int ty = cy - ring; ty <= cy + ring; ++ty) {
            for (int tx = cx - ring; tx <= cx + ring; ++tx) {
                if (std::max(std::abs(tx - cx), std::abs(ty - cy)) != ring || !walkable_tile(tx, ty)) continue;
                const Vec2 c = tile_center(tx, ty);
                if (distance(c, p) < best) {
                    best = distance(c, p);
                    best_pos = c;
                    found = true;
                }
            }
        }
        if (found) return best_pos;
    }
    return p;
}

std::vector<Vec2> GameMap::detour(Vec2 from, Vec2 to, float radius) const {
    constexpr float kCell = 0.5f, kMargin = 14.0f;
    const Vec2 lo{std::min(from.x, to.x) - kMargin, std::min(from.y, to.y) - kMargin};
    const int w = int((std::fabs(to.x - from.x) + 2 * kMargin) / kCell) + 1, h = int((std::fabs(to.y - from.y) + 2 * kMargin) / kCell) + 1;
    if (w * h > 40000) return {};  // too far apart to search this finely
    auto at = [&](int x, int y) { return Vec2{lo.x + float(x) * kCell, lo.y + float(y) * kCell}; };
    auto open_point = [&](Vec2 p) { return fits(*this, p, radius) && push_out(p, radius) == p; };
    std::vector<int8_t> passable(size_t(w) * size_t(h), -1);  // looked at only when the search gets there
    auto ok = [&](int x, int y) {
        int8_t& v = passable[size_t(y) * size_t(w) + size_t(x)];
        if (v < 0) v = open_point(at(x, y)) ? 1 : 0;
        return v == 1;
    };
    std::vector<float> cost(size_t(w) * size_t(h), 1e30f);
    std::vector<int> parent(size_t(w) * size_t(h), -1);
    using Node = std::pair<float, int>;
    std::priority_queue<Node, std::vector<Node>, std::greater<>> open;
    const int sx = int(std::lround((from.x - lo.x) / kCell)), sy = int(std::lround((from.y - lo.y) / kCell));
    cost[size_t(sy) * size_t(w) + size_t(sx)] = 0;
    open.push({distance(at(sx, sy), to), sy * w + sx});
    int end = -1;
    while (!open.empty() && end < 0) {
        const auto [f, idx] = open.top();
        open.pop();
        const int cx = idx % w, cy = idx / w;
        if (f - distance(at(cx, cy), to) > cost[size_t(idx)] + 1e-3f) continue;
        if (distance(at(cx, cy), to) <= kCell * 1.5f) end = idx;
        for (int dy = -1; dy <= 1; ++dy)
            for (int dx = -1; dx <= 1; ++dx) {
                const int nx = cx + dx, ny = cy + dy;
                if ((dx == 0 && dy == 0) || nx < 0 || ny < 0 || nx >= w || ny >= h || !ok(nx, ny)) continue;
                const size_t n = size_t(ny) * size_t(w) + size_t(nx);
                const float c = cost[size_t(idx)] + (dx != 0 && dy != 0 ? 1.41421356f : 1.0f) * kCell;
                if (c < cost[n]) cost[n] = c, parent[n] = idx, open.push({c + distance(at(nx, ny), to), int(n)});
            }
    }
    if (end < 0) return {};
    std::vector<Vec2> cells;
    for (int i = end; parent[size_t(i)] >= 0; i = parent[size_t(i)]) cells.push_back(at(i % w, i / w));
    std::reverse(cells.begin(), cells.end());
    if (open_point(to)) cells.push_back(to);
    auto clear_line = [&](Vec2 a, Vec2 b) {
        const int steps = std::max(1, int(std::ceil(distance(a, b) / 0.25f)));
        for (int i = 1; i <= steps; ++i)
            if (!open_point(a + (b - a) * (float(i) / float(steps)))) return false;
        return true;
    };
    std::vector<Vec2> out;
    Vec2 anchor = from;
    for (size_t i = 0; i < cells.size();) {
        size_t far = i;
        for (size_t j = i + 1; j < cells.size() && clear_line(anchor, cells[j]); ++j) far = j;
        out.push_back(cells[far]);
        anchor = cells[far];
        i = far + 1;
    }
    return out;
}

std::vector<Vec2> GameMap::find_path(Vec2 from, Vec2 to, float radius) const {
    const int sx = tile_of(from.x), sy = tile_of(from.y);
    if (!walkable_tile(sx, sy)) return {};
    const bool target_ok = walkable(to);
    const Vec2 goal = target_ok ? to : nearest_walkable(to);
    const int gx = tile_of(goal.x), gy = tile_of(goal.y);
    if (!walkable_tile(gx, gy)) return {};
    if (sx == gx && sy == gy) return {push_out(goal, 0.6f)};

    const size_t n = size_t(width_) * size_t(height_);
    std::vector<float> cost(n, 1e30f);
    std::vector<int> parent(n, -1);
    struct Node {
        float f;
        int idx;
        bool operator>(const Node& o) const { return f > o.f; }
    };
    std::priority_queue<Node, std::vector<Node>, std::greater<>> open;
    auto index = [&](int x, int y) { return size_t(y) * size_t(width_) + size_t(x); };
    auto heuristic = [&](int x, int y) {
        const float dx = float(std::abs(x - gx)), dy = float(std::abs(y - gy));
        return (dx + dy) + (1.41421356f - 2.0f) * std::min(dx, dy);
    };
    cost[index(sx, sy)] = 0;
    open.push({heuristic(sx, sy), int(index(sx, sy))});
    bool found = false;
    while (!open.empty()) {
        const Node cur = open.top();
        open.pop();
        const int cx = cur.idx % width_, cy = cur.idx / width_;
        if (cx == gx && cy == gy) {
            found = true;
            break;
        }
        if (cur.f - heuristic(cx, cy) > cost[size_t(cur.idx)] + 1e-3f) continue;  // an older, worse entry
        for (int dy = -1; dy <= 1; ++dy) {
            for (int dx = -1; dx <= 1; ++dx) {
                if (dx == 0 && dy == 0) continue;
                const int nx = cx + dx, ny = cy + dy;
                if (!walkable_tile(nx, ny)) continue;
                // No cutting corners: a diagonal step needs both side tiles open.
                if (dx != 0 && dy != 0 && (!walkable_tile(cx + dx, cy) || !walkable_tile(cx, cy + dy))) continue;
                float c = cost[size_t(cur.idx)] + (dx != 0 && dy != 0 ? 1.41421356f : 1.0f);
                if (!blocks_.empty() && crosses_block(tile_center(cx, cy), tile_center(nx, ny), 0.6f)) c += 4.0f;  // go round a building
                if (c < cost[index(nx, ny)]) {
                    cost[index(nx, ny)] = c;
                    parent[index(nx, ny)] = cur.idx;
                    open.push({c + heuristic(nx, ny), int(index(nx, ny))});
                }
            }
        }
    }
    if (!found) return {};

    std::vector<Vec2> tiles;
    for (int i = int(index(gx, gy)); i != -1; i = parent[size_t(i)]) tiles.push_back(tile_center(i % width_, i / width_));
    std::reverse(tiles.begin(), tiles.end());
    if (target_ok && !tiles.empty()) tiles.back() = goal;
    if (solid_count_ || !blocks_.empty())  // no waypoint inside a trunk or a wall
        for (Vec2& t : tiles) t = push_out(t, std::max(0.6f, radius + 0.02f));
    // Nor one too close to a wall for this walker to stand on: in the Labyrinth's 1 m tiles a wide one would stop dead.
    const float wide = std::max(0.5f, radius + 0.002f);
    for (Vec2& t : tiles)
        if (!fits(*this, t, wide)) t = eased(*this, t, wide);
    // The walker skips its own tile's centre, unless a building stands between it and the next one and no way round
    // leads from where it stands: then going back through the centre is the way round. (Going back whenever one stood
    // between sent a walker that asks again twice a second to and fro for good.)
    bool skip = tiles.size() < 2 || !crosses_block(from, tiles[1], 0.3f);
    for (size_t j = 1; !skip && j < std::min(tiles.size(), size_t(4)); ++j) skip = !detour(from, tiles[j], radius + 0.02f).empty();
    if (skip && !tiles.empty()) tiles.erase(tiles.begin());

    // String pulling: skip waypoints that can be passed over in a straight line.
    auto clear_line = [&](Vec2 a, Vec2 b) {
        const float len = distance(a, b);
        const int steps = std::max(1, int(std::ceil(len / (tile_size_ * 0.25f))));
        for (int i = 1; i <= steps; ++i) {
            const Vec2 p = a + (b - a) * (float(i) / float(steps));
            if (!fits(*this, p, wide)) return false;
        }
        if (solid_count_ || !blocks_.empty()) {  // trunks are thin: look closer for them
            const int fine = std::max(1, int(std::ceil(len / 0.5f)));
            for (int i = 1; i < fine; ++i) {
                const Vec2 p = a + (b - a) * (float(i) / float(fine));
                if (!(push_out(p, 0.55f) == p)) return false;
            }
        }
        return true;
    };
    std::vector<Vec2> out;
    Vec2 anchor = from;
    size_t i = 0;
    while (i < tiles.size()) {
        size_t far = i;  // the last one seen in a straight line: looked for from the end, where one look often finds it
        for (size_t j = tiles.size(); j-- > i;)
            if (clear_line(anchor, tiles[j])) {
                far = j;
                break;
            }
        // A building across this leg: find the way round it, to this tile or one of the next few.
        if (far == i && !blocks_.empty() && !clear_line(anchor, tiles[i]) && crosses_block(anchor, tiles[i], radius - 0.03f)) {
            std::vector<Vec2> round;
            size_t j = i;
            for (; j < std::min(tiles.size(), i + 4); ++j)
                if (!(round = detour(anchor, tiles[j], radius + 0.02f)).empty()) break;
            if (!round.empty()) {
                out.insert(out.end(), round.begin(), round.end());
                anchor = round.back();
                i = j + 1;
                continue;
            }
        }
        out.push_back(tiles[far]);
        anchor = tiles[far];
        i = far + 1;
    }
    return out;
}

float GameMap::path_length(Vec2 from, Vec2 to) const {
    auto path = find_path(from, to);
    if (path.empty()) return -1.0f;
    float len = 0;
    Vec2 prev = from;
    for (Vec2 p : path) {
        len += distance(prev, p);
        prev = p;
    }
    return len;
}

bool GameMap::has_start(const std::string& faction) const {
    return std::any_of(starts_.begin(), starts_.end(), [&](const auto& s) { return s.first == faction; });
}
Vec2 GameMap::start(const std::string& faction) const {
    for (const auto& [name, pos] : starts_)
        if (name == faction) return tile_center(pos.first, pos.second);
    return {};
}
std::vector<const Feature*> GameMap::features_of(std::string_view type) const {
    std::vector<const Feature*> out;
    for (const Feature& f : features_)
        if (f.type == type) out.push_back(&f);
    return out;
}

std::vector<std::string> GameMap::prototype_problems() const {
    std::vector<std::string> problems;
    if (!has_start("sparta") || !has_start("thebes")) {
        problems.push_back("the map needs starts for both \"sparta\" and \"thebes\"");
        return problems;
    }
    const Vec2 sparta = start("sparta"), thebes = start("thebes");
    if (path_length(sparta, thebes) < 0) problems.push_back("the Spartan and Theban starts are not connected by a walkable route");

    auto chokepoints = features_of("chokepoint");
    if (chokepoints.empty()) {
        problems.push_back("the map has no \"chokepoint\" feature");
    } else {
        const Vec2 choke = tile_center(chokepoints[0]->tx, chokepoints[0]->ty);
        const float a = path_length(sparta, choke), b = path_length(thebes, choke);
        if (a < 0 || b < 0) {
            problems.push_back("a start cannot reach the chokepoint");
        } else if (std::fabs(a - b) > 0.15f * std::max(a, b)) {
            problems.push_back("the starts are not about equally far from the chokepoint (" + std::to_string(int(a)) + " m and " +
                               std::to_string(int(b)) + " m; they may differ by at most 15%)");
        }
    }

    int near_mines = 0;
    for (const Feature* f : features_of("bronze_mine")) {
        const float len = path_length(thebes, tile_center(f->tx, f->ty));
        if (len >= 0 && len <= 30.0f * tile_size_) ++near_mines;
    }
    if (near_mines < 2) problems.push_back("fewer than two \"bronze_mine\" features are within 30 tiles of the Theban start");
    return problems;
}

}  // namespace gorgo::game
