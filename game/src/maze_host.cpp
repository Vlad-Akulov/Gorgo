#include "gorgo/game/hades.h"
#include "gorgo/game/maze_host.h"

#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <string>

namespace gorgo::game {

namespace {
using labyrinth::fair::kCentre;
using labyrinth::fair::kChamberR;
using labyrinth::fair::kSize;
namespace rooms = labyrinth::rooms;

constexpr int kTiles = 4 * kSize + 1;  // 1 m tiles: 165 x 165
constexpr float kNavOffsetM = 0.5f;    // map frame minus this = the Minotaur's frame (= the kit's frame)
}  // namespace

// The kit's geometry exactly (docs/labyrinth.md, "Kit and conventions"): wall posts on the 4 m lattice 1 m thick, so a
// cell's clear floor is the 3 x 3 tiles 4x+1..4x+3, and an open passage is the 3 tiles of the lattice line between two
// cells. The lattice posts and every closed segment stay wall. The map is the kit frame shifted by half a metre.
std::shared_ptr<const GameMap> build_maze_map(const labyrinth::fair::Layout& l, bool with_hades) {
    if (l.walls.size() != size_t(kSize) * kSize) return nullptr;
    std::vector<std::string> rows(size_t(kTiles), std::string(size_t(kTiles), '#'));
    auto open_bit = [&](int cx, int cy, int bit) { return (l.walls[size_t(cy * kSize + cx)] >> bit) & 1; };
    for (int cy = 0; cy < kSize; ++cy)
        for (int cx = 0; cx < kSize; ++cx) {
            if ((l.walls[size_t(cy * kSize + cx)] & 15) == 0) continue;  // solid rock
            if (l.walls[size_t(cy * kSize + cx)] & rooms::kOpenPost) rows[size_t(4 * cy + 4)][size_t(4 * cx + 4)] = '.';
            for (int dy = 1; dy <= 3; ++dy)
                for (int dx = 1; dx <= 3; ++dx) rows[size_t(4 * cy + dy)][size_t(4 * cx + dx)] = '.';
            if (cx + 1 < kSize && open_bit(cx, cy, 1))
                for (int d = 1; d <= 3; ++d) rows[size_t(4 * cy + d)][size_t(4 * cx + 4)] = '.';
            if (cy + 1 < kSize && open_bit(cx, cy, 2))
                for (int d = 1; d <= 3; ++d) rows[size_t(4 * cy + 4)][size_t(4 * cx + d)] = '.';
        }
    const int width = with_hades ? hades::kWidthTiles : kTiles;
    if (with_hades)
        for (int y = 0; y < kTiles; ++y) {
            rows[size_t(y)].resize(size_t(width), '#');
            for (int x = hades::kX0; x < hades::kX1; ++x)
                if (hades::floor_at(x, y)) rows[size_t(y)][size_t(x)] = '.';
        }
    std::string text = "{\"format\":1,\"name\":\"Labyrinth\",\"tile_size_m\":1,\"width\":" + std::to_string(width) +
                       ",\"height\":" + std::to_string(kTiles) +
                       ",\"legend\":{\".\":{\"name\":\"floor\",\"walkable\":true},\"#\":{\"name\":\"wall\",\"walkable\":false,\"cover\":3}}"
                       ",\"terrain\":[";
    std::string reg = "\"regions\":[";
    for (int y = 0; y < kTiles; ++y) {
        text += (y ? ",\"" : "\"") + rows[size_t(y)] + "\"";
        reg += (y ? ",\"" : "\"") + std::string(size_t(width), 'a') + "\"";
    }
    text += "]," + reg + "],\"region_info\":{\"a\":{\"name\":\"Labyrinth\",\"kind\":\"maze\"}},";
    text += "\"starts\":{\"sparta\":[82,81],\"thebes\":[82,83]},\"features\":[]}";  // both in the chamber
    std::string err;
    auto m = GameMap::parse_text(text, &err);
    if (!m) return nullptr;
    return std::make_shared<const GameMap>(std::move(*m));
}

uint64_t maze_seed(uint64_t match_seed, uint8_t build) { return match_seed ^ (uint64_t(build) * 0xD1B54A32D192ED03ull); }

labyrinth::fair::Layout maze_layout(uint64_t match_seed, uint32_t season, const rooms::Links& links, uint8_t build) {
    return rooms::build(maze_seed(match_seed, build), labyrinth::fair::generate(match_seed, season).shaft_open, links);
}

// The 84 hallway bits leave the top four of the last byte free for the building's number.
static_assert(rooms::kLinks <= 84);
void links_to_row(const rooms::Links& links, NodeState& row, uint8_t build) {
    row.x_cm = int32_t(uint32_t(links.lo)), row.y_cm = int32_t(uint32_t(links.lo >> 32));
    row.progress = uint8_t(links.hi), row.reserved[0] = uint8_t(links.hi >> 8), row.reserved[1] = uint8_t(((links.hi >> 16) & 15) | (build << 4));
}

uint8_t build_from_row(const NodeState& row) { return uint8_t(row.reserved[1] >> 4); }

rooms::Links links_from_row(const NodeState& row) {
    rooms::Links l;
    l.lo = uint64_t(uint32_t(row.x_cm)) | (uint64_t(uint32_t(row.y_cm)) << 32);
    l.hi = uint32_t(row.progress) | (uint32_t(row.reserved[0]) << 8) | (uint32_t(row.reserved[1] & 15) << 16);
    return l;
}

std::vector<Vec2> default_maze_gates(const GameMap& map, size_t n) {
    // Out on the flanks, away from the central chokepoint where the armies meet: two on the middle edges, four in the
    // quarters. Exploring the map is what finds them (no arrows point at them).
    const float w = map.world_width(), h = map.world_height();
    const Vec2 spots[6] = {{0.10f, 0.50f}, {0.90f, 0.50f}, {0.22f, 0.26f}, {0.78f, 0.26f}, {0.22f, 0.74f}, {0.78f, 0.74f}};
    std::vector<Vec2> out;
    // A map that names where its doors go (a generated one) has cleared the ground for them.
    for (const Feature* f : map.features_of("labyrinth_door"))
        if (out.size() < n) out.push_back(map.tile_center(f->tx, f->ty));
    // A gate stands in the open: the nearest tile with open ground on every side of it, and three tiles of it to the
    // south, where the strategy camera looks from, so neither rock nor cliff covers the door.
    const auto open = [&](int tx, int ty) {
        for (int oy = -1; oy <= 3; ++oy)
            for (int ox = -1; ox <= 1; ++ox)
                if (!map.walkable_tile(tx + ox, ty + oy)) return false;
        return true;
    };
    for (size_t i = out.size(); i < n && i < 6; ++i) {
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

namespace {
uint64_t draw(uint64_t& s) {
    s += 0x9E3779B97F4A7C15ull;
    uint64_t z = s;
    z = (z ^ (z >> 30)) * 0xBF58476D1CE4E5B9ull;
    z = (z ^ (z >> 27)) * 0x94D049BB133111EBull;
    return z ^ (z >> 31);
}
}  // namespace

// Never deals a feature to the chamber, a room a gate or shaft opens into, or a vault room.
RoomPlan maze_room_plan(uint64_t match_seed, uint32_t season, uint8_t build) {
    match_seed = maze_seed(match_seed, build);
    RoomPlan p;
    p.rng = match_seed * 0x9E3779B97F4A7C15ull + season + 0x5851F42D4C957F2Dull;
    const int last = rooms::kRooms - 1;
    for (int room = 0; room < rooms::kRoomCount; ++room) {
        const int i = room % rooms::kRooms, j = room / rooms::kRooms;
        const bool door = (i == 3 && (j == 0 || j == last)) || ((i == 0 || i == last) && (j == 0 || j == last));
        p.kind[size_t(room)] = i == 3 && j == 3 ? RoomKind::Chamber : door ? RoomKind::Door : RoomKind::Lamps;
    }
    // One shard vault per quarter, in one of the three rooms nearest that quarter's corner (not the corner room itself,
    // which the shaft opens into).
    for (int q = 0; q < 4; ++q) {
        const int i = q & 1 ? last : 0, j = q & 2 ? last : 0;
        const int di = q & 1 ? -1 : 1, dj = q & 2 ? -1 : 1;
        const int pick[3] = {rooms::room_index(i + di, j), rooms::room_index(i, j + dj), rooms::room_index(i + di, j + dj)};
        const int room = pick[draw(p.rng) % 3];
        p.vaults.push_back(room);
        p.kind[size_t(room)] = RoomKind::Vault;
    }
    std::vector<int> can;
    for (int room = 0; room < rooms::kRoomCount; ++room)
        if (p.kind[size_t(room)] == RoomKind::Lamps) can.push_back(room);
    for (size_t i = can.size(); i > 1; --i) std::swap(can[i - 1], can[size_t(draw(p.rng) % i)]);
    size_t next = 0;
    const auto deal = [&](std::vector<int>& list, int n, RoomKind kind) {
        for (int k = 0; k < n; ++k) list.push_back(can[next]), p.kind[size_t(can[next++])] = kind;
    };
    deal(p.dens, MazeHost::kDens, RoomKind::Den);
    deal(p.shrines, MazeHost::kShrines, RoomKind::Shrine);
    deal(p.hoards, MazeHost::kHoards, RoomKind::Treasure);
    deal(p.traps, MazeHost::kTraps, RoomKind::Trap);
    deal(p.kings, 1, RoomKind::King);
    deal(p.sown, 1, RoomKind::Sown);
    deal(p.altars, 1, RoomKind::Blood);
    deal(p.races, 1, RoomKind::Race);
    // The quiet rooms take the six looks in turn (they are already shuffled).
    for (int k = 0; next < can.size(); ++next, ++k) p.kind[size_t(can[next])] = RoomKind(int(RoomKind::Flooded) + k % 6);
    return p;
}

namespace {
labyrinth::MinotaurConfig minotaur_config() {
    labyrinth::MinotaurConfig c;
    c.patrol_max_depth = 200;  // hallways make long walks; it may go anywhere it can reach
    // A tenth faster than the library's own pace (the person asked, 2026-12-24).
    // Then pressed harder (beta, 2026-12-26): quicker on the hunt, keener, slower to give up and quicker back up.
    c.patrol_cm_per_tick = 28, c.track_cm_per_tick = 40, c.charge_cm_per_tick = 72;
    c.sight_cells = 18, c.hear_quiet_cells = 14, c.hear_loud_cells = 18;
    c.track_memory_ticks = 400, c.stun_ticks = 20, c.feed_ticks = 30, c.chain_stun_ticks = 11;
    c.chain_charges = 2;  // it charges, gathers itself for a moment and charges again, three times over, before it reels
    return c;
}
Vec2 room_pos(int room) {
    return maze_to_world_pos(maze_cell_centre(rooms::centre_cell(room % rooms::kRooms), rooms::centre_cell(room / rooms::kRooms)));
}
}  // namespace

MazeHost::MazeHost(uint64_t match_seed, uint32_t season, bool with_hades)
    : hades_(with_hades), layout_(maze_layout(match_seed, season, rooms::initial(match_seed, season))), graph_(layout_), map_(build_maze_map(layout_, with_hades)), match_seed_(match_seed), layout_season_(season) {
    shafts_ = layout_.shaft_open;
    links_ = rooms::initial(match_seed, season);
    minotaur_ = std::make_unique<labyrinth::Minotaur>(&graph_, minotaur_config(), match_seed ^ season);
    furnish();
}

void MazeHost::furnish() {
    RoomPlan plan = maze_room_plan(match_seed_, layout_season_, build_);
    rng_ = plan.rng;
    plan_ = plan;
    vault_rooms_ = plan.vaults;
    std::vector<bool> taken;
    for (const Vault& v : vaults_) taken.push_back(v.taken);
    vaults_.clear(), shrines_.clear(), hoards_.clear(), feature_rooms_.clear();
    for (size_t i = 0; i < vault_rooms_.size(); ++i) vaults_.push_back({room_pos(vault_rooms_[i]), i < taken.size() && taken[i]});
    den_rooms_ = plan.dens;
    for (int room : plan.shrines) shrines_.push_back({room_pos(room), 0, {}});
    for (int room : plan.hoards) hoards_.push_back({room_pos(room), false});
    for (const auto* list : {&plan.dens, &plan.shrines, &plan.hoards, &plan.traps, &plan.kings, &plan.sown, &plan.altars, &plan.races}) feature_rooms_.insert(feature_rooms_.end(), list->begin(), list->end());
    move_exit();
}

void MazeHost::regenerate() {
    build_ = uint8_t((build_ + 1) % kMazeBuilds);
    const uint64_t seed = maze_seed(match_seed_, build_);
    const unsigned level = minotaur_->level();
    links_ = rooms::initial(seed, layout_season_);
    layout_ = rooms::build(seed, shafts_, links_);
    graph_ = labyrinth::NavGraph(layout_);
    map_ = build_maze_map(layout_, hades_);
    ++respawns_;
    minotaur_ = std::make_unique<labyrinth::Minotaur>(&graph_, minotaur_config(), seed ^ (uint64_t(respawns_) << 32));
    while (minotaur_->level() < level) minotaur_->fail_attempt();
    den_state_ = {};
    sealed_ = -1, seal_left_ = 0, sealed_den_ = kByGods, chamber_rest_ = 0;
    resting_.clear(), in_room_.clear();
    gilded_.clear(), king_taken_ = false, king_hold_ = sow_hold_ = waves_done_ = sown_alive_ = 0;
    broken_ = {}, ram_link_ = -1, ram_rest_ = 0, quiet_ = 0;
    gifts_ = blood_hold_ = 0, blood_wait_ = blood_weak_ = false;
    stone_ = -1, stone_left_ = stone_time_ = touched_ = race_hold_ = 0, racer_ = 0, race_won_ = race_wait_ = false;
    beat_ = 0;
    exit_rest_ = 0, rewarded_.clear();  // everything is to be won again: all but the vaults' adamantium, once a match each
    furnish();
}

std::vector<Vec2> MazeHost::traps() const {
    std::vector<Vec2> out;
    for (int room : plan_.traps) out.push_back(room_pos(room));
    return out;
}

Vec2 MazeHost::king_pos() const { return room_pos(plan_.kings[0]); }
Vec2 MazeHost::sown_pos() const { return room_pos(plan_.sown[0]); }

Vec2 MazeHost::blood_pos() const { return room_pos(plan_.altars[0]); }
Vec2 MazeHost::race_pos() const { return room_pos(plan_.races[0]); }
Vec2 MazeHost::stone_pos(int stone) const { return race_pos() + Vec2{float(stone % 3 - 1), float(stone / 3 - 1)} * kStoneGapM; }

void MazeHost::step_altar(const std::vector<Body>& heroes, Outcome& out) {
    const Body* giver = nullptr;
    for (const Body& b : heroes)
        if (distance(b.pos, blood_pos()) <= kBloodReachM) giver = &b;
    if (giver == nullptr) blood_wait_ = false;
    const bool offering = giver != nullptr && !blood_wait_ && gifts_ < kGifts;
    blood_weak_ = offering && !giver->can_bleed;
    blood_hold_ = offering && giver->can_bleed ? blood_hold_ + 1 : 0;
    if (blood_hold_ < kBloodTicks) return;
    blood_hold_ = 0, blood_wait_ = true;
    ++gifts_;
    out.bled = giver->id;
}

int MazeHost::steps_to_stone(int from, int to) const {
    const Vec2 first = stone_pos(0);
    const int cx = int((first.x - kMazeWorldX) / 4.0f), cy = int(first.y / 4.0f);  // the room's north-west cell
    std::array<int, 9> steps{};
    steps.fill(-1);
    steps[size_t(from)] = 0;
    std::vector<int> queue{from};
    for (size_t at = 0; at < queue.size(); ++at) {
        const int here = queue[at], x = here % 3, y = here / 3;
        const uint8_t open = layout_.walls[size_t((cy + y) * kSize + cx + x)];
        const int nx[4] = {x, x + 1, x, x - 1}, ny[4] = {y - 1, y, y + 1, y};  // N E S W, the walls' bit order
        for (int d = 0; d < 4; ++d) {
            if (!((open >> d) & 1) || nx[d] < 0 || nx[d] > 2 || ny[d] < 0 || ny[d] > 2) continue;
            const int next = ny[d] * 3 + nx[d];
            if (steps[size_t(next)] < 0) steps[size_t(next)] = steps[size_t(here)] + 1, queue.push_back(next);
        }
    }
    return steps[size_t(to)] < 0 ? 4 : steps[size_t(to)];
}

void MazeHost::light_stone(int from) {
    int next = from;
    while (next == from || next == 4) next = int(draw(rng_) % 9);
    stone_ = next;
    stone_time_ = stone_left_ = kStoneBaseTicks + kStoneStepTicks * steps_to_stone(from, next);
}

void MazeHost::step_race(const std::vector<Body>& heroes, Outcome& out) {
    if (race_won_) return;
    if (stone_ < 0) {
        const Body* starter = nullptr;
        for (const Body& b : heroes)
            if (distance(b.pos, race_pos()) <= kStoneReachM) starter = &b;
        if (starter == nullptr) race_wait_ = false;
        race_hold_ = starter != nullptr && !race_wait_ ? race_hold_ + 1 : 0;
        if (race_hold_ < kRaceStartTicks) return;
        race_hold_ = 0, touched_ = 0, racer_ = starter->id;
        light_stone(4);
        return;
    }
    const Body* racer = nullptr;
    for (const Body& b : heroes)
        if (b.id == racer_) racer = &b;
    if (racer != nullptr && distance(racer->pos, stone_pos(stone_)) <= kStoneReachM) {
        if (++touched_ < kStones) return light_stone(stone_);
        race_won_ = true, stone_ = -1;
        ++deeds_[racer_];
        out.raced = racer_;
        return;
    }
    if (racer == nullptr || --stone_left_ <= 0) stone_ = -1, touched_ = 0, race_wait_ = true;  // too slow: dark again
}

std::vector<Vec2> MazeHost::dens() const {
    std::vector<Vec2> out;
    for (int room : den_rooms_) out.push_back(room_pos(room));
    return out;
}

// A room on the outer ring, away from the gates, the shafts, the vaults, the filled rooms and where it was before.
void MazeHost::move_exit() {
    std::vector<int> can;
    for (int room = 0; room < rooms::kRoomCount; ++room) {
        const int i = room % rooms::kRooms, j = room / rooms::kRooms, last = rooms::kRooms - 1;
        const bool ring = i == 0 || j == 0 || i == last || j == last;
        const bool door = (i == 3 && (j == 0 || j == last)) || ((i == 0 || i == last) && (j == 0 || j == last));
        if (ring && !door && room != exit_room_ && std::find(vault_rooms_.begin(), vault_rooms_.end(), room) == vault_rooms_.end() &&
            std::find(feature_rooms_.begin(), feature_rooms_.end(), room) == feature_rooms_.end())
            can.push_back(room);
    }
    exit_room_ = can[size_t(draw(rng_) % can.size())];
}

Vec2 MazeHost::exit_pos() const { return room_pos(exit_room_); }

void MazeHost::shift(const std::vector<Body>& heroes, float keep_m) {
    const Vec2 beast{kMazeWorldX + kNavOffsetM + float(minotaur_->state().x) / 100.0f, kNavOffsetM + float(minotaur_->state().y) / 100.0f};
    // Distance from a point to the straight line between a hallway's two room centres.
    const auto near = [](Vec2 p, Vec2 a, Vec2 b) {
        const Vec2 on{std::clamp(p.x, std::min(a.x, b.x), std::max(a.x, b.x)), std::clamp(p.y, std::min(a.y, b.y), std::max(a.y, b.y))};
        return distance(p, on);
    };
    rooms::Links frozen;
    for (int k = 0; k < rooms::kLinks; ++k) {
        const rooms::Ends e = rooms::ends(k);
        const Vec2 a = room_pos(e.a), b = room_pos(e.b);
        if (broken_.get(k)) {  // a smashed wall is not built up again
            frozen.set(k, true);
            continue;
        }
        bool keep = beast_alive_ && links_.get(k) && near(beast, a, b) < 6.0f;  // never wall the Minotaur into the rock
        for (const Body& h : heroes) keep = keep || near(h.pos, a, b) < keep_m;
        frozen.set(k, keep);
    }
    const rooms::Links next = rooms::reshuffle(links_, frozen, draw(rng_));
    if (next != links_) apply(next);
}

void MazeHost::apply(const rooms::Links& links) {
    links_ = links;
    layout_ = rooms::build(maze_seed(match_seed_, build_), shafts_, links_);
    graph_ = labyrinth::NavGraph(layout_);
    map_ = build_maze_map(layout_, hades_);
    minotaur_->relayout();
}

void MazeHost::set_den_beast(size_t den, bool alive, Vec2 pos) {
    if (den < den_state_.size()) den_state_[den].alive = alive, den_state_[den].pos = pos;
}

bool MazeHost::step_seal(const std::vector<Body>& heroes, Outcome& out) {
    const auto within = [](Vec2 p, Vec2 c, float r) { return std::abs(p.x - c.x) <= r && std::abs(p.y - c.y) <= r; };
    for (Den& d : den_state_)
        if (d.rest > 0) --d.rest;
    if (sealed_ >= 0) {
        const Vec2 c = room_pos(sealed_);
        const bool slain = sealed_den_ >= 0 ? !den_state_[size_t(sealed_den_)].alive
                         : sealed_den_ == kByBones ? sown_alive_ <= 0 : sealed_den_ == kByChamber && !beast_alive_;
        const float hold_m = sealed_den_ == kByChamber ? 10.0f : 6.0f;
        bool held = false;
        for (const Body& b : heroes)
            if (within(b.pos, c, hold_m)) {
                held = true;
                if (slain) ++deeds_[b.id];
                if (slain && sealed_den_ == kByBones) out.reaped.push_back({b.id, waves_done_});
            }
        if (!slain && held && --seal_left_ > 0) return false;
        const int by = sealed_den_;
        if (by == kByBones) {
            if (out.reaped.empty()) out.slept = true;
            else ++waves_done_;
        }
        const bool den = by >= 0;
        if (by == kByChamber) chamber_rest_ = kDenRestTicks;
        if (den) {
            Den& d = den_state_[size_t(by)];
            d.rest = kDenRestTicks, d.slain = slain;
            if (!slain) out.dozed = by, d.alive = false;
        }
        sealed_ = -1, sealed_den_ = kByGods;
        const rooms::Links was = links_;
        if (before_seal_ != links_) apply(before_seal_);
        if (by == kByGods) shift(heroes, kStirKeepM);  // the Gods' doors open on a different Labyrinth
        return was != links_;
    }
    const Vec2 beast{kMazeWorldX + kNavOffsetM + float(minotaur_->state().x) / 100.0f, kNavOffsetM + float(minotaur_->state().y) / 100.0f};
    const int chamber = rooms::room_index(rooms::kRooms / 2, rooms::kRooms / 2);
    if (chamber_rest_ > 0) --chamber_rest_;
    else if (beast_alive_ && within(beast, room_pos(chamber), 8.0f) && shut(chamber, kByChamber, kChamberTicks, heroes, kChamberInsideM, 20.0f)) {
        out.sealed = true;
        return true;
    }
    for (size_t k = 0; k < den_rooms_.size() && k < den_state_.size(); ++k) {
        const Vec2 c = room_pos(den_rooms_[k]);
        Den& d = den_state_[k];
        if (d.slain || d.rest > 0 || (d.alive && !within(d.pos, c, 6.0f)) || (beast_alive_ && distance(beast, c) < 12.0f)) continue;
        if (shut(den_rooms_[k], int(k), kSealTicks, heroes)) {
            if (!d.alive) out.roused = int(k), d.alive = true, d.pos = c;
            out.sealed = true;
            return true;
        }
    }
    // The sown field: standing in its middle wakes the next wave behind shut doors.
    const Vec2 field = sown_pos();
    const Body* sower = nullptr;
    for (const Body& b : heroes)
        if (waves_done_ < kWaves && distance(b.pos, field) <= kSowReachM) sower = &b;
    sow_hold_ = sower != nullptr ? std::min(sow_hold_ + 1, kSowTicks) : 0;
    if (sower != nullptr && sow_hold_ == kSowTicks && !(beast_alive_ && distance(beast, field) < 12.0f) &&
        shut(plan_.sown[0], kByBones, kWaveTicks, heroes)) {
        sow_hold_ = 0, sown_alive_ = waves_done_ + 1;
        out.woke = sower->id;
        out.sealed = true;
        return true;
    }
    return false;
}

// Closes every hallway into `room` if a hero is well inside it and nobody is in one of those hallways.
bool MazeHost::shut(int room, int den, int ticks, const std::vector<Body>& heroes, float inside_m, float doorway_m) {
    const Vec2 c = room_pos(room);
    bool inside = false;
    for (const Body& b : heroes) {
        if (std::abs(b.pos.x - c.x) <= inside_m && std::abs(b.pos.y - c.y) <= inside_m) inside = true;
        else if (distance(b.pos, c) < doorway_m) return false;  // someone in a hallway that would vanish
    }
    if (!inside) return false;
    rooms::Links closed = links_;
    for (int l = 0; l < rooms::kLinks; ++l)
        if (const rooms::Ends e = rooms::ends(l); e.a == room || e.b == room) closed.set(l, false);
    before_seal_ = links_;
    sealed_ = room, sealed_den_ = den, seal_left_ = ticks;
    apply(closed);
    return true;
}

// The room a cell stands in, or -1 in a hallway.
static int room_holding(int cx, int cy) {
    for (int room = 0; room < rooms::kRoomCount; ++room) {
        const int i = room % rooms::kRooms, j = room / rooms::kRooms;
        const int r = i == rooms::kRooms / 2 && j == rooms::kRooms / 2 ? kChamberR : 1;
        if (std::abs(cx - rooms::centre_cell(i)) <= r && std::abs(cy - rooms::centre_cell(j)) <= r) return room;
    }
    return -1;
}

void MazeHost::aim_ram(const std::vector<Body>& heroes) {
    if (ram_rest_ > 0) {
        --ram_rest_;
        return;
    }
    const labyrinth::MinotaurState& s = minotaur_->state();
    if (sealed_ >= 0 || minotaur_->ramming() || (s.mode != labyrinth::Mode::kPatrol && s.mode != labyrinth::Mode::kTrack)) return;
    const int mine = room_holding(s.x / 400, s.y / 400);
    if (mine < 0) return;
    for (const Body& b : heroes) {
        const int his = room_holding(int((b.pos.x - kMazeWorldX - kNavOffsetM) / 4.0f), int((b.pos.y - kNavOffsetM) / 4.0f));
        if (his < 0) continue;
        for (int k = 0; k < rooms::kLinks; ++k) {
            const rooms::Ends e = rooms::ends(k);
            if (links_.get(k) || !((e.a == mine && e.b == his) || (e.a == his && e.b == mine))) continue;
            const bool across = e.b == e.a + 1;  // west-east, else north-south
            const int dir = across ? (his > mine ? 1 : 3) : (his > mine ? 2 : 0);
            const int cell = labyrinth::cell_index(rooms::centre_cell(mine % rooms::kRooms), rooms::centre_cell(mine / rooms::kRooms));
            minotaur_->ram(cell, dir, kRamTicks);
            ram_link_ = k, ram_rest_ = gilded(b.id) ? kRamRestTicks / 2 : kRamRestTicks;  // twice as often after the gold
            return;
        }
    }
}

bool MazeHost::turn(const std::vector<Body>& heroes) {
    if (sealed_ >= 0 || heroes.empty()) return false;
    const int chamber = rooms::room_index(rooms::kRooms / 2, rooms::kRooms / 2);
    for (int room = 0; room < rooms::kRoomCount; ++room)
        if (room != chamber && shut(room, kByGods, kTurnTicks, heroes)) return true;
    const rooms::Links was = links_;
    shift(heroes, kStirKeepM);
    return was != links_;
}

Vec2 MazeHost::heart_pos() const { return maze_to_world_pos(maze_cell_centre(kCentre, kCentre)); }

std::vector<Vec2> MazeHost::entrance_positions() const {
    std::vector<Vec2> out;
    for (const MazeCell& c : maze_entrances(layout_)) out.push_back(maze_to_world_pos(maze_cell_centre(c.x, c.y)));
    return out;
}

void MazeHost::respawn(int deaths) {
    ++respawns_;
    minotaur_ = std::make_unique<labyrinth::Minotaur>(&graph_, minotaur_config(), match_seed_ ^ layout_season_ ^ (uint64_t(respawns_) << 32));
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

int MazeHost::raid(Vec2 at) {
    for (size_t h = 0; h < hoards_.size(); ++h)
        if (!hoards_[h].taken && distance(at, hoards_[h].pos) <= kHoardReachM) {
            hoards_[h].taken = true;
            return int(h);
        }
    return -1;
}

bool MazeHost::drink(Vec2 at) {
    for (Altar& a : shrines_)
        if (a.rest <= 0 && distance(at, a.pos) <= kShrineReachM) {
            a.rest = kShrineRestTicks;
            a.standing.clear();
            return true;
        }
    return false;
}

void MazeHost::refill() {
    if (in_room_.empty())
        for (size_t h = 0; h < hoards_.size(); ++h) hoards_[h].taken = false;
}

MazeHost::Outcome MazeHost::step(const std::vector<Body>& heroes) {
    Outcome out;
    std::vector<labyrinth::Intruder> in;
    std::vector<uint32_t> ids;
    if (exit_rest_ > 0 && --exit_rest_ == 0) move_exit();
    bool moved = false;  // a hero walked into another room (or into the Labyrinth)
    std::map<uint32_t, int> now_in;
    const bool was_empty = in_room_.empty();
    bool refilled = false;
    for (const Body& b : heroes) {
        if (in_room_.count(b.id)) continue;  // already below
        latest_prize_ = prizes_[b.id] = int(draw(rng_) % kPrizes);
        if (!was_empty || refilled) continue;
        refilled = true;
        for (size_t h = 0; h < hoards_.size(); ++h) hoards_[h].taken = false, hoard_kinds_[h] = int(draw(rng_) % kPrizes);
    }
    ++beat_;
    // Quiet for too long and he catches the scent: he knows where someone stands, and comes.
    quiet_ = !heroes.empty() && beast_alive_ && minotaur_->state().mode == labyrinth::Mode::kPatrol ? quiet_ + 1 : 0;
    const bool scent = quiet_ >= kScentTicks;
    const std::vector<Vec2> pits = traps();
    for (size_t t = 0; t < pits.size(); ++t) {
        const bool fire = t >= kFireFrom, first = trap_phase(t) == 0;
        if (!first && !(fire && trap_phase(t) == kTrapBeat / 2)) continue;
        for (const Body& b : heroes) {
            const float dx = b.pos.x - pits[t].x;
            if (std::abs(dx) > kTrapHalfM || std::abs(b.pos.y - pits[t].y) > kTrapHalfM) continue;
            if (!fire || (dx < 0) == first) out.spiked.push_back(b.id);
        }
    }
    for (const Body& b : heroes) {
        const auto room_of = [](float cell_m) { return std::clamp(int(std::lround((cell_m - 10.5f) / (4.0f * rooms::kPitch))), 0, rooms::kRooms - 1); };
        const int room = rooms::room_index(room_of(b.pos.x - kMazeWorldX), room_of(b.pos.y));
        const auto was = in_room_.find(b.id);
        moved = moved || was == in_room_.end() || was->second != room;
        now_in[b.id] = room;
        labyrinth::Intruder i;
        i.id = uint16_t(ids.size() + 1);
        i.x_cm = int32_t((b.pos.x - kMazeWorldX - kNavOffsetM) * 100.0f);
        i.y_cm = int32_t((b.pos.y - kNavOffsetM) * 100.0f);
        i.loud = b.loud;
        i.marked = gilded_.count(b.id) != 0 || scent || b.angered;
        in.push_back(i);
        ids.push_back(b.id);
        if (in_chamber(b.pos) && rewarded_.insert(b.id).second) out.reached.push_back(b.id);
        for (size_t v = 0; v < vaults_.size(); ++v)
            if (!vaults_[v].taken && distance(b.pos, vaults_[v].pos) <= kVaultReachM) {
                vaults_[v].taken = true;
                ++deeds_[b.id];
                out.looted.push_back({b.id, v});
            }
    }
    for (Altar& a : shrines_) {
        if (a.rest > 0) {
            --a.rest;
            continue;
        }
        std::map<uint32_t, int> standing;
        for (const Body& b : heroes) {
            if (distance(b.pos, a.pos) > kShrineReachM) continue;
            const int held = a.standing[b.id] + 1;
            standing[b.id] = held;
            if (held >= kShrineTicks && a.rest == 0) out.blessed.push_back(b.id), a.rest = kShrineRestTicks;
        }
        a.standing = a.rest > 0 ? std::map<uint32_t, int>{} : std::move(standing);
    }
    std::map<uint32_t, int> resting;
    for (const Body& b : heroes)
        for (int room = 0; room < rooms::kRoomCount; ++room) {
            const RoomKind kind = plan_.kind[size_t(room)];
            if (kind == RoomKind::Garden && distance(b.pos, room_pos(room)) <= kGardenReachM) {
                resting[b.id] = resting_[b.id] + 1;
                if (resting[b.id] % kMendTicks == 0) out.mended.push_back(b.id);
            }
        }
    resting_ = std::move(resting);
    bool stir = false;  // greed stirs the Labyrinth: an emptied hoard redraws every hallway but those at a hero's room
    for (const Body& b : heroes)
        for (size_t h = 0; h < hoards_.size(); ++h)
            if (!hoards_[h].taken && distance(b.pos, hoards_[h].pos) <= kHoardReachM) {
                hoards_[h].taken = true;
                out.hoards.push_back({b.id, h});
                ++deeds_[b.id];
                stir = true;
            }
    for (const Body& b : heroes)
        if (exit_rest_ == 0 && distance(b.pos, exit_pos()) <= kExitReachM) {
            out.escaped.push_back(b.id);
            exit_rest_ = kExitRestTicks;
            moved = true;
        }
    in_room_ = std::move(now_in);
    const Body* taker = nullptr;
    for (const Body& b : heroes)
        if (!king_taken_ && distance(b.pos, king_pos()) <= kKingReachM) taker = &b;
    king_hold_ = taker != nullptr ? king_hold_ + 1 : 0;
    if (king_hold_ >= kKingTicks) {
        king_taken_ = true, king_hold_ = 0;
        gilded_.insert(taker->id);
        out.gilded = taker->id;
    }
    step_altar(heroes, out);
    step_race(heroes, out);
    const bool walls = step_seal(heroes, out);
    out.shifted = walls;
    if (sealed_ < 0 && !walls && (moved || stir)) {
        const auto before = links_;
        std::vector<Body> staying;
        for (const Body& b : heroes)
            if (std::find(out.escaped.begin(), out.escaped.end(), b.id) == out.escaped.end()) staying.push_back(b);
        shift(staying, stir && !moved ? kStirKeepM : kShiftKeepM);
        out.shifted = !(links_ == before);
    }
    if (!beast_alive_) return out;
    aim_ram(heroes);
    const labyrinth::StepResult r = minotaur_->step(std::span<const labyrinth::Intruder>(in.data(), in.size()));
    if (r.rammed && ram_link_ >= 0) {
        rooms::Links open = links_;
        open.set(ram_link_, true);
        broken_.set(ram_link_, true);
        before_seal_.set(ram_link_, true);  // (a den that shut meanwhile opens again onto the hole)
        ram_link_ = -1;
        apply(open);
        out.shifted = true;
    }
    if (r.hit && *r.hit >= 1 && *r.hit <= ids.size()) {
        out.caught.push_back(ids[*r.hit - 1]);
        if (sealed_ >= 0) seal_left_ = 1;  // the bull's blow bursts the doors: nobody is gored twice behind shut walls
    }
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
    m.flags = s.mode == labyrinth::Mode::kStunned || s.mode == labyrinth::Mode::kRam ? 0 : kMonsterMoving;
    m.kind = kMonsterKindMinotaur;
    return m;
}

}  // namespace gorgo::game
