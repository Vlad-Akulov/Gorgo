#include "nav.h"

#include <algorithm>
#include <cstdlib>

namespace gorgo::labyrinth {
namespace {

constexpr int N = fair::kSize;

uint64_t splitmix_next(uint64_t& s) {
    s += 0x9E3779B97F4A7C15ull;
    uint64_t z = s;
    z = (z ^ (z >> 30)) * 0xBF58476D1CE4E5B9ull;
    z = (z ^ (z >> 27)) * 0x94D049BB133111EBull;
    return z ^ (z >> 31);
}

bool on_centre(int32_t x, int32_t y) {
    return x % kCellCm == kCellCm / 2 && y % kCellCm == kCellCm / 2;
}

}  // namespace

int cell_of_cm(int32_t x_cm, int32_t y_cm) {
    int cx = std::clamp(x_cm / kCellCm, 0, N - 1);
    int cy = std::clamp(y_cm / kCellCm, 0, N - 1);
    return cell_index(cx, cy);
}

NavGraph::NavGraph(const fair::Layout& layout) : walls_(layout.walls) {
    depth_.assign(kCells, -1);
    std::vector<int> q;
    const int lo = fair::kCentre - fair::kChamberR, hi = fair::kCentre + fair::kChamberR;
    for (int y = lo; y <= hi; ++y)
        for (int x = lo; x <= hi; ++x) {
            depth_[static_cast<size_t>(cell_index(x, y))] = 0;
            q.push_back(cell_index(x, y));
        }
    for (size_t i = 0; i < q.size(); ++i)
        for (int d = 0; d < 4; ++d) {
            int n = neighbour(q[i], d);
            if (n >= 0 && depth_[static_cast<size_t>(n)] < 0) {
                depth_[static_cast<size_t>(n)] = static_cast<int16_t>(depth_[static_cast<size_t>(q[i])] + 1);
                q.push_back(n);
            }
        }
}

int NavGraph::neighbour(int cell, int dir) const {
    if (!open(cell, dir)) return -1;
    int x = cell % N + kDx[dir], y = cell / N + kDy[dir];
    if (x < 0 || y < 0 || x >= N || y >= N) return -1;
    return cell_index(x, y);
}

std::vector<int16_t> NavGraph::distance_field(int goal) const {
    std::vector<int16_t> dist(kCells, -1);
    std::vector<int> q{goal};
    dist[static_cast<size_t>(goal)] = 0;
    for (size_t i = 0; i < q.size(); ++i)
        for (int d = 0; d < 4; ++d) {
            int n = neighbour(q[i], d);
            if (n >= 0 && dist[static_cast<size_t>(n)] < 0) {
                dist[static_cast<size_t>(n)] = static_cast<int16_t>(dist[static_cast<size_t>(q[i])] + 1);
                q.push_back(n);
            }
        }
    return dist;
}

int NavGraph::step_toward(int cell, const std::vector<int16_t>& field) const {
    int here = field[static_cast<size_t>(cell)];
    if (here <= 0) return -1;
    for (int d = 0; d < 4; ++d) {
        int n = neighbour(cell, d);
        if (n >= 0 && field[static_cast<size_t>(n)] == here - 1) return d;
    }
    return -1;
}

int NavGraph::aligned_dir(int a, int b) {
    int ax = a % N, ay = a / N, bx = b % N, by = b / N;
    if (ax == bx && ay != by) return by < ay ? 0 : 2;
    if (ay == by && ax != bx) return bx > ax ? 1 : 3;
    return -1;
}

bool NavGraph::line_of_sight(int a, int b, int max_cells) const {
    if (a == b) return true;
    int d = aligned_dir(a, b);
    if (d < 0) return false;
    int len = std::abs(a % N - b % N) + std::abs(a / N - b / N);
    if (len > max_cells) return false;
    for (int c = a; c != b;) {
        c = neighbour(c, d);
        if (c < 0) return false;
    }
    return true;
}

// ---- replication ------------------------------------------------------------

void pack(const MinotaurState& s, gorgo::net::ByteWriter& w) {
    w.u64(s.tick);
    w.u64(s.rng);
    w.u32(static_cast<uint32_t>(s.x));
    w.u32(static_cast<uint32_t>(s.y));
    w.u16(s.goal);
    w.u16(s.target_id);
    w.u32(s.timer);
    w.u8(static_cast<uint8_t>(s.mode));
    w.u8(s.dir);
    w.u8(s.attempts);
}

bool unpack(gorgo::net::ByteReader& r, MinotaurState& out) {
    MinotaurState s;
    s.tick = r.u64();
    s.rng = r.u64();
    s.x = static_cast<int32_t>(r.u32());
    s.y = static_cast<int32_t>(r.u32());
    s.goal = r.u16();
    s.target_id = r.u16();
    s.timer = r.u32();
    uint8_t mode = r.u8();
    s.dir = r.u8();
    s.attempts = r.u8();
    if (!r.ok() || mode > static_cast<uint8_t>(Mode::kRam) || s.dir > 3) return false;
    if (s.x < 0 || s.x >= kExtentCm || s.y < 0 || s.y >= kExtentCm) return false;
    if (s.goal != kNoCell && s.goal >= kCells) return false;
    s.mode = static_cast<Mode>(mode);
    out = s;
    return true;
}

bool plausible(const NavGraph& g, const MinotaurConfig&, const MinotaurState& s) {
    if (s.x < 0 || s.x >= kExtentCm || s.y < 0 || s.y >= kExtentCm || s.dir > 3) return false;
    if (s.goal != kNoCell && s.goal >= kCells) return false;
    if (s.timer > 1u << 20) return false;
    // On a centre line: both coordinates on centres, or exactly one, in transit between open cells.
    bool cx = s.x % kCellCm == kCellCm / 2, cy = s.y % kCellCm == kCellCm / 2;
    if (!cx && !cy) return false;
    if (!(cx && cy)) {
        int a = cell_of_cm(s.x, s.y);
        int d = cx ? 2 : 1;                    // moving along y or x: the next cell is S or E
        int off = cx ? s.y % kCellCm : s.x % kCellCm;
        if (off > kCellCm / 2) {               // past the centre: the open edge is to the next cell
            if (g.neighbour(a, d) < 0) return false;
        } else if (g.neighbour(a, (d + 2) % 4) < 0) {  // before the centre: edge to the previous cell
            return false;
        }
    }
    return true;
}

// ---- agent -------------------------------------------------------------------

Minotaur::Minotaur(const NavGraph* g, const MinotaurConfig& c, const MinotaurState& s, std::vector<uint16_t> patrol)
    : g_(g), cfg_(c), eff_(scaled(c, s.attempts)), s_(s), patrol_(std::move(patrol)) {}

Minotaur::Minotaur(const NavGraph* graph, const MinotaurConfig& cfg, uint64_t seed) : g_(graph), cfg_(cfg), eff_(cfg) {
    int centre = cell_index(fair::kCentre, fair::kCentre);
    s_.x = cell_centre_cm(centre % N);
    s_.y = cell_centre_cm(centre / N);
    s_.rng = seed ^ 0x4D494E4F54415552ull;  // "MINOTAUR"
    for (int c = 0; c < kCells; ++c)
        if (graph->depth(c) >= 0 && graph->depth(c) <= cfg.patrol_max_depth) patrol_.push_back(static_cast<uint16_t>(c));
}

std::optional<Minotaur> Minotaur::restore(const NavGraph* graph, const MinotaurConfig& cfg, const MinotaurState& s) {
    if (!plausible(*graph, cfg, s)) return std::nullopt;
    Minotaur m(graph, cfg, 0);
    m.s_ = s;
    m.eff_ = scaled(cfg, s.attempts);
    return m;
}

MinotaurConfig scaled(const MinotaurConfig& b, unsigned level) {
    if (level > kMaxLevel) level = kMaxLevel;
    MinotaurConfig c = b;
    auto pct = [&](uint32_t v) { return static_cast<uint32_t>((static_cast<uint64_t>(v) * (100 + 10 * level)) / 100); };
    c.patrol_cm_per_tick = pct(b.patrol_cm_per_tick);
    c.track_cm_per_tick = pct(b.track_cm_per_tick);
    c.charge_cm_per_tick = pct(b.charge_cm_per_tick);
    c.sight_cells = b.sight_cells + static_cast<int>(level);
    c.hear_quiet_cells = b.hear_quiet_cells + static_cast<int>(level);
    c.hear_loud_cells = b.hear_loud_cells + static_cast<int>(level);
    auto sooner = [&](uint32_t v) { uint32_t cut = 8 * level; return v > cut + 10 ? v - cut : (v < 10 ? v : 10u); };
    c.stun_ticks = sooner(b.stun_ticks);
    c.feed_ticks = sooner(b.feed_ticks);
    c.chain_stun_ticks = sooner(b.chain_stun_ticks);
    return c;
}

void Minotaur::end_charge(StepResult& res) {
    const bool again = chained_ < eff_.chain_charges;
    chained_ = again ? chained_ + 1 : 0;
    s_.mode = Mode::kStunned;
    s_.timer = again ? eff_.chain_stun_ticks : eff_.stun_ticks;
    res.mode_changed = true;
}

void Minotaur::fail_attempt() {
    if (s_.attempts < 255) ++s_.attempts;
    eff_ = scaled(cfg_, s_.attempts);
}

void Minotaur::relayout() {
    patrol_.clear();
    for (int c = 0; c < kCells; ++c)
        if (g_->depth(c) >= 0 && g_->depth(c) <= cfg_.patrol_max_depth) patrol_.push_back(static_cast<uint16_t>(c));
    s_.goal = kNoCell;
    s_.timer = s_.mode == Mode::kTrack ? 0 : s_.timer;
    if (s_.mode == Mode::kTrack) s_.mode = Mode::kPatrol;
}

void Minotaur::ram(int cell, int dir, uint32_t windup) {
    ram_cell_ = cell;
    ram_dir_ = static_cast<uint8_t>(dir & 3);
    ram_ticks_ = windup;
}

uint64_t Minotaur::rand() { return splitmix_next(s_.rng); }

bool Minotaur::at_centre() const { return on_centre(s_.x, s_.y); }

void Minotaur::stagger(uint32_t ticks) {
    if (s_.mode == Mode::kStunned || s_.mode == Mode::kRam) return;
    chained_ = 0;
    s_.mode = Mode::kStunned;
    s_.timer = ticks;
}

uint32_t Minotaur::speed() const {
    const uint32_t half = chilled_ ? 2 : 1;
    switch (s_.mode) {
        case Mode::kPatrol: return eff_.patrol_cm_per_tick / half;
        case Mode::kTrack: return eff_.track_cm_per_tick / half;
        case Mode::kCharge: return eff_.charge_cm_per_tick / half;
        default: return 0;
    }
}

void Minotaur::pick_patrol_goal(int from) {
    // Level 0 patrols anywhere. Each two escalation levels it draws one more candidate and takes the one
    // farthest from the chamber, so a Minotaur that has caught people starts to lurk near the entrances
    // (waiting there stops being safe).
    const int draws = 1 + std::min<int>(s_.attempts, kMaxLevel) / 2;
    for (int tries = 0; tries < 8; ++tries) {
        int c = -1;
        for (int d = 0; d < draws; ++d) {
            const int cand = patrol_[static_cast<size_t>(rand() % patrol_.size())];
            if (c < 0 || g_->depth(cand) < g_->depth(c)) c = cand;
        }
        if (c != from) { s_.goal = static_cast<uint16_t>(c); return; }
    }
    s_.goal = patrol_.front() == from ? patrol_.back() : patrol_.front();
}

void Minotaur::decide(std::span<const Intruder> intruders, StepResult& res) {
    const int me = cell();
    const Mode before = s_.mode;

    // Sense: the nearest intruder in a straight open corridor is seen; otherwise
    // the nearest by walking distance within hearing range is heard.
    const Intruder* seen = nullptr;
    int seen_len = 1 << 30;
    const Intruder* heard = nullptr;
    int heard_len = 1 << 30;
    std::vector<int16_t> field;
    if (!intruders.empty()) field = g_->distance_field(me);
    for (const Intruder& in : intruders) {
        int ic = cell_of_cm(in.x_cm, in.y_cm);
        if (g_->line_of_sight(me, ic, eff_.sight_cells)) {
            int len = std::abs(me % N - ic % N) + std::abs(me / N - ic / N);
            if (len < seen_len || (len == seen_len && in.id < seen->id)) { seen = &in; seen_len = len; }
        }
        int pd = field[static_cast<size_t>(ic)];
        int reach = in.loud ? eff_.hear_loud_cells : eff_.hear_quiet_cells;
        if (pd >= 0 && (in.marked || pd <= reach) && (pd < heard_len || (pd == heard_len && in.id < heard->id))) {
            heard = &in;
            heard_len = pd;
        }
    }

    if (ram_cell_ >= 0) {
        if (seen != nullptr) {
            ram_cell_ = -1;  // no wall between them after all
        } else if (me == ram_cell_) {
            s_.mode = Mode::kRam;
            s_.dir = ram_dir_;
            s_.timer = ram_ticks_;
            s_.goal = kNoCell;
            res.mode_changed = true;
            return;
        } else {
            s_.mode = Mode::kTrack;
            s_.goal = static_cast<uint16_t>(ram_cell_);
            s_.timer = eff_.track_memory_ticks;
            const int d = g_->step_toward(me, g_->distance_field(ram_cell_));
            if (d >= 0) s_.dir = static_cast<uint8_t>(d);
            res.mode_changed = s_.mode != before;
            return;
        }
    }

    // With a run of charges set, a charge is committed: it cannot be steered once under way, so a step aside dodges it.
    if (seen != nullptr && !(s_.mode == Mode::kCharge && eff_.chain_charges > 0)) {
        int ic = cell_of_cm(seen->x_cm, seen->y_cm);
        s_.goal = static_cast<uint16_t>(ic);
        s_.target_id = seen->id;
        int d = ic == me ? s_.dir : NavGraph::aligned_dir(me, ic);
        s_.timer = 0;
        s_.mode = Mode::kCharge;
        s_.dir = static_cast<uint8_t>(d);
    } else if (s_.mode == Mode::kCharge) {
        // Lost sight: keep running straight until a wall stops the charge.
        if (g_->neighbour(me, s_.dir) < 0 || s_.timer >= static_cast<uint32_t>(eff_.sight_cells) + 4) {
            end_charge(res);
        } else {
            ++s_.timer;  // cells run blind
        }
    } else if (heard != nullptr) {
        s_.goal = static_cast<uint16_t>(cell_of_cm(heard->x_cm, heard->y_cm));
        s_.target_id = heard->id;
        s_.mode = Mode::kTrack;
        s_.timer = eff_.track_memory_ticks;
    } else if (s_.mode == Mode::kTrack) {
        if (s_.timer > 0) --s_.timer;
        if (s_.timer == 0 || me == s_.goal) { s_.mode = Mode::kPatrol; s_.goal = kNoCell; chained_ = 0; }
    }

    if (s_.mode == Mode::kPatrol && (s_.goal == kNoCell || s_.goal == me)) pick_patrol_goal(me);

    // Choose the way to walk (a charge keeps its direction).
    if (s_.mode == Mode::kPatrol || s_.mode == Mode::kTrack) {
        if (s_.goal != kNoCell && s_.goal != me) {
            int d = g_->step_toward(me, g_->distance_field(s_.goal));
            if (d >= 0) s_.dir = static_cast<uint8_t>(d);
        }
    }
    res.mode_changed = s_.mode != before;
}

StepResult Minotaur::step(std::span<const Intruder> intruders) {
    StepResult res;
    ++s_.tick;

    // Feed pause or stun: it can be neither hit by nor hit anyone until the timer runs out.
    if (s_.mode == Mode::kStunned) {
        if (s_.timer > 0) --s_.timer;
        if (s_.timer == 0) { s_.mode = Mode::kTrack; s_.timer = eff_.track_memory_ticks; res.mode_changed = true; }
        return res;
    }

    // Catch: anyone inside melee range gets hit, then the Minotaur pauses to feed.
    {
        const Intruder* best = nullptr;
        int64_t best_d2 = 0;
        for (const Intruder& in : intruders) {
            // int64 differences, and far points rejected before squaring (int32 extremes overflow otherwise)
            const int64_t dx = static_cast<int64_t>(in.x_cm) - s_.x, dy = static_cast<int64_t>(in.y_cm) - s_.y;
            const int64_t horns = eff_.horns_cm;
            if (dx > horns || dx < -horns || dy > horns || dy < -horns) continue;
            const int64_t d2 = dx * dx + dy * dy;
            // close by, or dead ahead down an open way (never through a wall)
            const int64_t ahead = dx * kDx[s_.dir & 3] + dy * kDy[s_.dir & 3], aside = dx * kDy[s_.dir & 3] - dy * kDx[s_.dir & 3];
            const int me = cell(), him = cell_of_cm(in.x_cm, in.y_cm);
            const bool gored = ahead > 0 && ahead <= horns && aside <= eff_.melee_cm && aside >= -static_cast<int64_t>(eff_.melee_cm) &&
                               (him == me || g_->neighbour(me, s_.dir & 3) == him);
            if (d2 > static_cast<int64_t>(eff_.melee_cm) * eff_.melee_cm && !gored) continue;
            if (best == nullptr || d2 < best_d2 || (d2 == best_d2 && in.id < best->id)) { best = &in; best_d2 = d2; }
        }
        if (best != nullptr) {
            res.hit = best->id;
            fail_attempt();
            chained_ = 0;
            ram_cell_ = -1;
            s_.mode = Mode::kStunned;
            s_.timer = eff_.feed_ticks;
            res.mode_changed = true;
            return res;
        }
    }

    if (s_.mode == Mode::kRam) {
        if (s_.timer > 0) --s_.timer;
        if (s_.timer == 0) {
            s_.mode = Mode::kCharge;
            ram_cell_ = -1;
            res.mode_changed = res.rammed = true;
        }
        return res;
    }

    if (at_centre()) {
        decide(intruders, res);
    }
    uint32_t sp = speed();
    if (sp == 0) return res;

    // Walk toward the next centre along dir, stopping exactly on it.
    if (at_centre() && g_->neighbour(cell(), s_.dir) < 0) {
        if (s_.mode == Mode::kCharge) end_charge(res);  // ran into a wall
        return res;
    }
    int dir = s_.dir;
    int32_t& axis = (dir % 2 == 0) ? s_.y : s_.x;
    int sign = (dir == 1 || dir == 2) ? 1 : -1;
    int32_t off = ((axis % kCellCm) + kCellCm) % kCellCm;  // 0..399; centre at 200
    int32_t to_next;                                       // cm to the next centre in `sign`
    if (sign > 0) to_next = off < kCellCm / 2 ? kCellCm / 2 - off : kCellCm / 2 + kCellCm - off;
    else to_next = off > kCellCm / 2 ? off - kCellCm / 2 : off + kCellCm / 2;
    int32_t move = std::min<int32_t>(static_cast<int32_t>(sp), to_next);
    axis += sign * move;
    return res;
}

MinotaurState extrapolate(const MinotaurConfig& cfg, const MinotaurState& s, uint64_t to_tick) {
    MinotaurState o = s;
    if (to_tick <= s.tick) return o;
    o.tick = to_tick;
    uint32_t sp = s.mode == Mode::kPatrol ? cfg.patrol_cm_per_tick
                : s.mode == Mode::kTrack  ? cfg.track_cm_per_tick
                : s.mode == Mode::kCharge ? cfg.charge_cm_per_tick : 0;
    uint64_t left = (to_tick - s.tick) * sp;
    int dir = s.dir;
    int32_t& axis = (dir % 2 == 0) ? o.y : o.x;
    int sign = (dir == 1 || dir == 2) ? 1 : -1;
    // Only along the centre line: if the other coordinate is mid-edge we do not know the way.
    bool other_on_centre = (dir % 2 == 0 ? o.x : o.y) % kCellCm == kCellCm / 2;
    if (!other_on_centre) return o;
    int32_t off = ((axis % kCellCm) + kCellCm) % kCellCm;
    int32_t to_next;
    if (sign > 0) to_next = off < kCellCm / 2 ? kCellCm / 2 - off : kCellCm / 2 + kCellCm - off;
    else to_next = off > kCellCm / 2 ? off - kCellCm / 2 : off + kCellCm / 2;
    int32_t move = static_cast<int32_t>(std::min<uint64_t>(left, static_cast<uint64_t>(to_next)));
    axis += sign * move;
    return o;
}

}  // namespace gorgo::labyrinth
