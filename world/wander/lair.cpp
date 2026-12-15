#include "lair.h"

#include <algorithm>

namespace gorgo::wander {
namespace {

constexpr uint64_t kGolden = 0x9E3779B97F4A7C15ull;
constexpr uint64_t kAttemptMul = 0xD1B54A32D192ED03ull;
constexpr uint64_t kPhaseSalt = 0x1A15ull;
constexpr int kTries = 16;
constexpr int64_t kProbeCm = 100;  // ground probe spacing along a leg (a tile is typically 1600 cm)

uint64_t ceil_div(uint64_t a, uint64_t b) { return a / b + (a % b != 0); }

uint64_t dist_cm(int64_t dx, int64_t dy) {  // ceil(sqrt(dx^2 + dy^2))
    uint64_t d2 = uint64_t(dx * dx) + uint64_t(dy * dy);
    uint64_t len = isqrt(d2);
    if (len * len < d2) ++len;
    return len;
}

}  // namespace

bool GroundMask::at(Point p) const {
    if (p.x < 0 || p.y < 0 || tile_cm <= 0) return false;
    int64_t tx = p.x / tile_cm, ty = p.y / tile_cm;
    if (tx >= width || ty >= height) return false;
    return ok[size_t(ty * width + tx)] != 0;
}

std::optional<LairWander> LairWander::make(const LairConfig& cfg, LairError* err) {
    auto fail = [&](LairError e) {
        if (err) *err = e;
        return std::optional<LairWander>();
    };
    if (cfg.radius_cm == 0 || cfg.radius_cm > uint32_t(kCoordLimit)) return fail(LairError::kBadRadius);
    if (cfg.speed_cmps == 0 || cfg.speed_cmps > kMaxSpeedCmps) return fail(LairError::kBadSpeed);
    if (cfg.tick_hz == 0 || cfg.tick_hz > kMaxTickHz) return fail(LairError::kBadTickHz);
    if (cfg.pause_ticks > kMaxPauseTicks) return fail(LairError::kBadPause);
    if (std::abs(int64_t(cfg.center.x)) + cfg.radius_cm > uint32_t(kCoordLimit) ||
        std::abs(int64_t(cfg.center.y)) + cfg.radius_cm > uint32_t(kCoordLimit))
        return fail(LairError::kOutOfRange);
    LairWander w;
    w.cfg_ = cfg;
    w.leg_max_ = std::max<uint64_t>(1, ceil_div(uint64_t(cfg.radius_cm) * cfg.tick_hz, cfg.speed_cmps));
    w.slot_ = 2 * (w.leg_max_ + cfg.pause_ticks);
    if (err) *err = LairError::kOk;
    return w;
}

Point LairWander::target(uint64_t seed, uint64_t k) const {
    const Point c = cfg_.center;
    const int64_t R = cfg_.radius_cm;
    if (cfg_.ground && !cfg_.ground->at(c)) return c;
    for (int a = 0; a < kTries; ++a) {
        uint64_t h = splitmix64(seed + k * kGolden + uint64_t(a) * kAttemptMul);
        int64_t x = int64_t((h & 0xFFFFFFFFull) % uint64_t(2 * R + 1)) - R;
        int64_t y = int64_t((h >> 32) % uint64_t(2 * R + 1)) - R;
        if (x * x + y * y > R * R) continue;
        Point p{int32_t(c.x + x), int32_t(c.y + y)};
        if (cfg_.ground) {
            const int64_t n = std::max<int64_t>(1, int64_t(ceil_div(dist_cm(x, y), kProbeCm)));
            bool ok = true;
            for (int64_t i = 1; i <= n && ok; ++i)
                ok = cfg_.ground->at({int32_t(c.x + x * i / n), int32_t(c.y + y * i / n)});
            if (!ok) continue;
        }
        return p;
    }
    return c;
}

LairSample LairWander::sample(uint64_t seed, uint64_t tick) const {
    const uint64_t phase = splitmix64(seed ^ kPhaseSalt) % slot_;
    const uint64_t t = tick + phase;
    const uint64_t k = t / slot_, o = t % slot_;
    const Point c = cfg_.center;
    const Point p = target(seed, k);
    const int64_t dx = int64_t(p.x) - c.x, dy = int64_t(p.y) - c.y;
    LairSample s;
    s.pos = c;
    if (dx == 0 && dy == 0) return s;  // no valid trip: rests at the centre
    const uint64_t T = std::max<uint64_t>(1, ceil_div(dist_cm(dx, dy) * cfg_.tick_hz, cfg_.speed_cmps));
    const uint16_t out = atan2_turns(dy, dx), back = atan2_turns(-dy, -dx);
    const uint64_t pause = cfg_.pause_ticks;
    if (o < T) {
        s.pos = {int32_t(c.x + dx * int64_t(o) / int64_t(T)), int32_t(c.y + dy * int64_t(o) / int64_t(T))};
        s.heading = out;
        s.moving = true;
    } else if (o < T + pause) {
        s.pos = p;
        s.heading = out;
    } else if (o < 2 * T + pause) {
        const int64_t r = int64_t(o - T - pause);
        s.pos = {int32_t(p.x - dx * r / int64_t(T)), int32_t(p.y - dy * r / int64_t(T))};
        s.heading = back;
        s.moving = true;
    } else {
        s.pos = c;
        s.heading = back;
    }
    return s;
}

PackedState lair_state(const LairWander& w, uint64_t seed, uint16_t id, uint64_t tick) {
    LairSample s = w.sample(seed, tick);
    PackedState o;
    o.tick = tick;
    o.x = s.pos.x;
    o.y = s.pos.y;
    o.id = id;
    o.heading = s.heading;
    o.next_waypoint = 0;
    o.mode = uint8_t(Mode::kPatrol);
    o.flags = s.moving ? kFlagMoving : 0;
    return o;
}

}  // namespace gorgo::wander
