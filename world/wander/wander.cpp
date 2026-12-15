#include "wander.h"

#include <algorithm>

namespace gorgo::wander {

namespace {

// atan(2^-i) in 2^32 units per full turn.
constexpr int64_t kAtan[20] = {
    536870912, 316933406, 167458907, 85004756, 42667331, 21354465, 10679838,
    5340245,   2670163,   1335087,   667544,   333772,   166886,   83443,
    41722,     20861,     10430,     5215,     2608,     1304};
constexpr int64_t kCordicInvGain = 652032874;  // 2^30 / 1.64676...

int64_t clampc(int64_t v) { return std::clamp<int64_t>(v, -kCoordLimit, kCoordLimit); }

uint64_t ceil_div(uint64_t a, uint64_t b) { return a / b + (a % b != 0); }

}  // namespace

uint64_t isqrt(uint64_t v) {
    uint64_t r = 0, bit = uint64_t(1) << 62;
    while (bit > v) bit >>= 2;
    while (bit) {
        if (v >= r + bit) {
            v -= r + bit;
            r = (r >> 1) + bit;
        } else {
            r >>= 1;
        }
        bit >>= 2;
    }
    return r;
}

uint64_t splitmix64(uint64_t x) {
    x += 0x9E3779B97F4A7C15ull;
    x = (x ^ (x >> 30)) * 0xBF58476D1CE4E5B9ull;
    x = (x ^ (x >> 27)) * 0x94D049BB133111EBull;
    return x ^ (x >> 31);
}

uint64_t effective_route_seed(uint64_t base, uint64_t match_seed) {
    return splitmix64(base ^ match_seed);
}

uint64_t parse_seed(std::string_view d, bool* ok) {
    auto fail = [&]() { if (ok) *ok = false; return uint64_t(0); };
    if (d.empty() || d.size() > 20 || (d.size() > 1 && d[0] == '0')) return fail();
    uint64_t v = 0;
    for (char c : d) {
        if (c < '0' || c > '9') return fail();
        uint64_t digit = uint64_t(c - '0');
        if (v > (UINT64_MAX - digit) / 10) return fail();
        v = v * 10 + digit;
    }
    if (ok) *ok = true;
    return v;
}

uint16_t atan2_turns(int64_t dy, int64_t dx) {
    if (dx == 0 && dy == 0) return 0;
    // Inputs are limited to ~2^32 by callers; scale up for precision.
    int64_t x = dx * 65536, y = dy * 65536;
    int64_t z = 0;
    if (x < 0) {  // rotate by half a turn into the right half-plane
        x = -x;
        y = -y;
        z = int64_t(1) << 31;
    }
    for (int i = 0; i < 20; ++i) {
        int64_t d = y < 0 ? 1 : -1;
        int64_t nx = x - d * (y >> i);
        int64_t ny = y + d * (x >> i);
        x = nx;
        y = ny;
        z -= d * kAtan[i];
    }
    // z is in 2^32 units; round to 2^16.
    return uint16_t(uint64_t((z + (int64_t(1) << 15)) >> 16));
}

void heading_dir(uint16_t heading, int32_t& cx, int32_t& cy) {
    unsigned q = heading >> 14;
    int64_t z = int64_t(heading & 0x3FFF) << 16;  // 0..90 deg in 2^32 units
    int64_t x = kCordicInvGain, y = 0;
    for (int i = 0; i < 20; ++i) {
        int64_t d = z >= 0 ? 1 : -1;
        int64_t nx = x - d * (y >> i);
        int64_t ny = y + d * (x >> i);
        x = nx;
        y = ny;
        z -= d * kAtan[i];
    }
    // Q30 -> Q14 with rounding.
    int32_t c = int32_t((x + (1 << 15)) >> 16), s = int32_t((y + (1 << 15)) >> 16);
    switch (q) {
        case 0: cx = c; cy = s; break;
        case 1: cx = -s; cy = c; break;
        case 2: cx = -c; cy = -s; break;
        default: cx = s; cy = -c; break;
    }
}

std::optional<Route> Route::make(const RouteConfig& cfg, RouteError* err) {
    auto fail = [&](RouteError e) -> std::optional<Route> {
        if (err) *err = e;
        return std::nullopt;
    };
    size_t n = cfg.points.size();
    if (n < 2) return fail(RouteError::kTooFewPoints);
    if (n > kMaxWaypoints) return fail(RouteError::kTooManyPoints);
    if (cfg.speed_cmps == 0 || cfg.speed_cmps > kMaxSpeedCmps) return fail(RouteError::kBadSpeed);
    if (cfg.tick_hz == 0 || cfg.tick_hz > kMaxTickHz) return fail(RouteError::kBadTickHz);
    if (!cfg.pause_per_waypoint.empty() && cfg.pause_per_waypoint.size() != n) return fail(RouteError::kBadPause);
    if (cfg.pause_ticks > kMaxPauseTicks) return fail(RouteError::kBadPause);
    for (uint32_t p : cfg.pause_per_waypoint)
        if (p > kMaxPauseTicks) return fail(RouteError::kBadPause);
    for (const Point& p : cfg.points)
        if (p.x < -kCoordLimit || p.x > kCoordLimit || p.y < -kCoordLimit || p.y > kCoordLimit)
            return fail(RouteError::kOutOfRange);

    Route r;
    r.pts_ = cfg.points;
    r.speed_ = cfg.speed_cmps;
    r.hz_ = cfg.tick_hz;
    r.pause_.assign(n, cfg.pause_ticks);
    if (!cfg.pause_per_waypoint.empty()) r.pause_ = cfg.pause_per_waypoint;
    r.cum_.assign(n + 1, 0);
    for (size_t i = 0; i < n; ++i) {
        const Point& a = r.pts_[i];
        const Point& b = r.pts_[(i + 1) % n];
        int64_t dx = int64_t(b.x) - a.x, dy = int64_t(b.y) - a.y;
        if (dx == 0 && dy == 0) return fail(RouteError::kZeroLengthSegment);
        uint64_t d2 = uint64_t(dx * dx) + uint64_t(dy * dy);
        uint64_t len = isqrt(d2);
        if (len * len < d2) ++len;
        uint64_t ticks = std::max<uint64_t>(1, ceil_div(len * r.hz_, r.speed_));
        r.seg_len_.push_back(len);
        r.seg_ticks_.push_back(ticks);
        r.seg_heading_.push_back(atan2_turns(dy, dx));
        r.length_ += len;
        r.cum_[i + 1] = r.cum_[i] + ticks + r.pause_[(i + 1) % n];
    }
    if (err) *err = RouteError::kOk;
    return r;
}

uint16_t Route::start_index(uint64_t seed) const {
    return uint16_t(splitmix64(seed) % pts_.size());
}

Sample Route::sample(uint64_t seed, uint64_t tick) const {
    const size_t n = pts_.size();
    const uint64_t cycle = cum_[n];
    uint64_t t = (tick % cycle + cum_[start_index(seed)]) % cycle;
    // Segment i with cum_[i] <= t < cum_[i+1].
    size_t i = size_t(std::upper_bound(cum_.begin(), cum_.end(), t) - cum_.begin()) - 1;
    uint64_t in_seg = t - cum_[i];
    Sample s;
    s.segment = uint16_t(i);
    s.heading = seg_heading_[i];
    const Point& a = pts_[i];
    const Point& b = pts_[(i + 1) % n];
    uint64_t T = seg_ticks_[i];
    if (in_seg < T) {
        int64_t dx = int64_t(b.x) - a.x, dy = int64_t(b.y) - a.y;
        s.pos.x = int32_t(a.x + dx * int64_t(in_seg) / int64_t(T));
        s.pos.y = int32_t(a.y + dy * int64_t(in_seg) / int64_t(T));
        s.moving = true;
        s.next_waypoint = uint16_t((i + 1) % n);
        s.eta_ticks = T - in_seg;
    } else {
        s.pos = b;
        s.moving = false;
        uint64_t left = cum_[i + 1] - t;
        s.pause_left = left;
        s.next_waypoint = uint16_t((i + 2) % n);
        s.eta_ticks = left + seg_ticks_[(i + 1) % n];
    }
    return s;
}

uint64_t Route::ticks_until_arrival(uint64_t seed, uint64_t tick, uint16_t wp) const {
    const size_t n = pts_.size();
    const uint64_t cycle = cum_[n];
    size_t prev = (size_t(wp) + n - 1) % n;
    uint64_t arrive = cum_[prev] + seg_ticks_[prev];  // within [1, cycle)
    uint64_t t = (tick % cycle + cum_[start_index(seed)]) % cycle;
    return (arrive % cycle + cycle - t) % cycle;
}

bool valid(const AggroConfig& a, const Route& r) {
    return a.aggro_radius_cm > 0 && a.leash_radius_cm > a.aggro_radius_cm &&
           a.tether_radius_cm > 0 && a.reaggro_radius_cm <= a.aggro_radius_cm &&
           a.melee_radius_cm < a.aggro_radius_cm && a.chase_speed_cmps > 0 &&
           a.chase_speed_cmps <= kMaxSpeedCmps && a.return_speed_cmps > r.speed_cmps() &&
           a.return_speed_cmps <= kMaxSpeedCmps && a.leash_radius_cm <= uint32_t(kCoordLimit) &&
           a.tether_radius_cm <= uint32_t(kCoordLimit) && a.snap_radius_cm > 0;
}

void pack(const PackedState& s, gorgo::net::ByteWriter& w) {
    w.u64(s.tick);
    w.u32(uint32_t(s.x));
    w.u32(uint32_t(s.y));
    w.u16(s.id);
    w.u16(s.heading);
    w.u16(s.next_waypoint);
    w.u8(s.mode);
    w.u8(s.flags);
}

bool unpack(gorgo::net::ByteReader& r, PackedState& out) {
    PackedState s;
    s.tick = r.u64();
    s.x = int32_t(r.u32());
    s.y = int32_t(r.u32());
    s.id = r.u16();
    s.heading = r.u16();
    s.next_waypoint = r.u16();
    s.mode = r.u8();
    s.flags = r.u8();
    if (!r.ok() || s.mode > uint8_t(Mode::kReturn) || (s.flags & ~kFlagMoving) != 0 ||
        s.x < -kCoordLimit || s.x > kCoordLimit || s.y < -kCoordLimit || s.y > kCoordLimit)
        return false;
    out = s;
    return true;
}

PackedState extrapolate(const Route& route, uint64_t seed, const AggroConfig& cfg,
                        const PackedState& s, uint64_t to_tick) {
    PackedState o = s;
    o.tick = to_tick;
    if (to_tick <= s.tick) { o.tick = s.tick; return o; }
    if (s.mode == uint8_t(Mode::kPatrol)) {
        Sample p = route.sample(seed, to_tick);
        o.x = p.pos.x; o.y = p.pos.y; o.heading = p.heading;
        o.next_waypoint = p.next_waypoint;
        o.flags = p.moving ? kFlagMoving : 0;
        return o;
    }
    uint32_t spd = s.mode == uint8_t(Mode::kChase) ? cfg.chase_speed_cmps : cfg.return_speed_cmps;
    uint64_t dt = std::min<uint64_t>(to_tick - s.tick, 1u << 20);
    int32_t cx, cy;
    heading_dir(s.heading, cx, cy);
    // distance Q8 per tick, as in Agent::step
    int64_t step = std::max<int64_t>(1, int64_t(spd) * 256 / route.tick_hz());
    int64_t dist_q8 = step * int64_t(dt);  // <= 2^25 * 2^20
    o.x = int32_t(clampc(int64_t(s.x) + ((int64_t(cx) * dist_q8) >> 22)));
    o.y = int32_t(clampc(int64_t(s.y) + ((int64_t(cy) * dist_q8) >> 22)));
    return o;
}

Agent::Agent(const Route* route, uint64_t seed, uint16_t id, const AggroConfig& cfg, uint64_t start_tick)
    : route_(route), seed_(seed), id_(id), cfg_(cfg), tick_(start_tick) {
    Sample s = route_->sample(seed_, tick_);
    qx_ = int64_t(s.pos.x) * 256;
    qy_ = int64_t(s.pos.y) * 256;
    heading_ = s.heading;
    moving_ = s.moving;
}

void Agent::move_toward(int64_t gx, int64_t gy, uint32_t speed_cmps, uint32_t stop_cm) {
    int64_t dx = gx - qx_, dy = gy - qy_;
    uint64_t d = isqrt(uint64_t(dx * dx) + uint64_t(dy * dy));
    uint64_t stop = uint64_t(stop_cm) * 256;
    if (d <= stop || d == 0) { moving_ = false; return; }
    int64_t step = std::max<int64_t>(1, int64_t(speed_cmps) * 256 / route_->tick_hz());
    int64_t room = int64_t(d - stop);
    if (step > room) step = room;
    qx_ += dx * step / int64_t(d);
    qy_ += dy * step / int64_t(d);
    heading_ = atan2_turns(dy, dx);
    moving_ = true;
}

void Agent::step(std::optional<Point> target) {
    ++tick_;
    Sample sched = route_->sample(seed_, tick_);
    int64_t sx = int64_t(sched.pos.x) * 256, sy = int64_t(sched.pos.y) * 256;
    int64_t tx = 0, ty = 0;
    uint64_t tdist = UINT64_MAX;  // Q8 distance monster -> target
    if (target) {
        tx = clampc(target->x) * 256;
        ty = clampc(target->y) * 256;
        int64_t dx = tx - qx_, dy = ty - qy_;
        tdist = isqrt(uint64_t(dx * dx) + uint64_t(dy * dy));
    }
    auto sched_dist = [&] {
        int64_t dx = sx - qx_, dy = sy - qy_;
        return isqrt(uint64_t(dx * dx) + uint64_t(dy * dy));
    };
    switch (mode_) {
        case Mode::kPatrol:
            if (target && tdist < uint64_t(cfg_.aggro_radius_cm) * 256) {
                mode_ = Mode::kChase;
                move_toward(tx, ty, cfg_.chase_speed_cmps, cfg_.melee_radius_cm);
            } else {
                qx_ = sx; qy_ = sy;
                heading_ = sched.heading;
                moving_ = sched.moving;
            }
            break;
        case Mode::kChase:
            if (!target || tdist > uint64_t(cfg_.leash_radius_cm) * 256 ||
                sched_dist() > uint64_t(cfg_.tether_radius_cm) * 256) {
                mode_ = Mode::kReturn;
                move_toward(sx, sy, cfg_.return_speed_cmps, 0);
            } else {
                move_toward(tx, ty, cfg_.chase_speed_cmps, cfg_.melee_radius_cm);
            }
            break;
        case Mode::kReturn:
            if (target && tdist < uint64_t(cfg_.reaggro_radius_cm) * 256 &&
                sched_dist() <= uint64_t(cfg_.tether_radius_cm) * 256) {
                mode_ = Mode::kChase;
                move_toward(tx, ty, cfg_.chase_speed_cmps, cfg_.melee_radius_cm);
            } else if (sched_dist() <= uint64_t(cfg_.snap_radius_cm) * 256) {
                mode_ = Mode::kPatrol;
                qx_ = sx; qy_ = sy;
                heading_ = sched.heading;
                moving_ = sched.moving;
            } else {
                move_toward(sx, sy, cfg_.return_speed_cmps, 0);
            }
            break;
    }
}

PackedState Agent::pack_state() const {
    PackedState s;
    s.tick = tick_;
    Point p = position();
    s.x = p.x;
    s.y = p.y;
    s.id = id_;
    s.heading = heading_;
    s.next_waypoint = route_->sample(seed_, tick_).next_waypoint;
    s.mode = uint8_t(mode_);
    s.flags = moving_ ? kFlagMoving : 0;
    return s;
}

}  // namespace gorgo::wander
