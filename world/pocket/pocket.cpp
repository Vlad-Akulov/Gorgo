#include "pocket.h"

#include <algorithm>
#include <cstdlib>
#include <iterator>

namespace gorgo::pocket {
namespace {

constexpr int N = kGrid;

uint64_t mix(uint64_t z) {
    z += 0x9E3779B97F4A7C15ull;
    z = (z ^ (z >> 30)) * 0xBF58476D1CE4E5B9ull;
    z = (z ^ (z >> 27)) * 0x94D049BB133111EBull;
    return z ^ (z >> 31);
}

constexpr int DX[4] = {0, 1, 0, -1};
constexpr int DY[4] = {-1, 0, 1, 0};

struct Fnv {
    uint64_t h = 0xcbf29ce484222325ull;
    void u(uint64_t v, int bytes = 8) {
        for (int i = 0; i < bytes; ++i) { h ^= (v >> (8 * i)) & 0xFF; h *= 0x100000001b3ull; }
    }
};

}  // namespace

Clock clock_at(const Config& cfg, uint64_t opened_tick, uint64_t tick) {
    Clock c;
    uint64_t t = tick > opened_tick ? tick - opened_tick : 0;
    uint64_t len = static_cast<uint64_t>(cfg.open_ticks) + cfg.argo_turn_ticks;
    c.round = t / len;
    uint64_t in = t % len;
    if (in < cfg.open_ticks) {
        c.phase = Phase::kOpen;
        c.ticks_in_phase = static_cast<uint32_t>(in);
        c.ticks_left = cfg.open_ticks - c.ticks_in_phase;
    } else {
        c.phase = Phase::kArgoTurn;
        c.ticks_in_phase = static_cast<uint32_t>(in - cfg.open_ticks);
        c.ticks_left = cfg.argo_turn_ticks - c.ticks_in_phase;
    }
    return c;
}

std::optional<Pocket> Pocket::open(const Config& cfg, uint64_t seed, uint64_t opened_tick,
                                   std::vector<uint8_t> blocked,
                                   std::span<const std::pair<uint8_t, uint8_t>> start,
                                   std::vector<uint8_t> cover) {
    if (cfg.open_ticks == 0 || cfg.argo_turn_ticks == 0 || cfg.radius_cm <= 0 || cfg.radius_cm > kGrid / 2 * kCellCm ||
        cfg.move_ticks_per_cell == 0 || cfg.attack_ticks == 0 || cfg.hit_pct > 100 || cfg.intruder_speed_pct_during_turn > 100 ||
        cfg.unit_hp <= 0 || cfg.cover_hit_penalty_pct > 100 || cfg.cover_damage_cut_pct > 100 ||
        cfg.overwatch_hit_pct > 100 || cfg.overwatch_arm_ticks == 0 || (!cover.empty() && cover.size() != static_cast<size_t>(N) * N) ||
        blocked.size() != static_cast<size_t>(N) * N || start.empty() || start.size() > kMaxUnits)
        return std::nullopt;
    Pocket p;
    p.cfg_ = cfg;
    p.seed_ = seed;
    p.opened_ = opened_tick;
    p.tick_ = opened_tick;
    p.blocked_ = std::move(blocked);
    p.cover_ = cover.empty() ? std::vector<uint8_t>(static_cast<size_t>(N) * N, 0) : std::move(cover);
    for (int gy = 0; gy < N; ++gy)
        for (int gx = 0; gx < N; ++gx) {
            int64_t dx = (gx - N / 2) * kCellCm + kCellCm / 2, dy = (gy - N / 2) * kCellCm + kCellCm / 2;
            if (dx * dx + dy * dy > static_cast<int64_t>(cfg.radius_cm) * cfg.radius_cm) p.blocked_[static_cast<size_t>(gy) * N + gx] = 1;
        }
    for (auto [cx, cy] : start) {
        if (cx >= N || cy >= N || p.blocked_[static_cast<size_t>(cy) * N + cx]) return std::nullopt;
        for (const Unit& u : p.units_) if (u.cx == cx && u.cy == cy) return std::nullopt;
        Unit u;
        u.cx = cx; u.cy = cy; u.hp = cfg.unit_hp;
        p.units_.push_back(u);
    }
    p.exec_.resize(p.units_.size());
    return p;
}

bool Pocket::inside(int32_t x_cm, int32_t y_cm) const {
    int64_t dx = static_cast<int64_t>(x_cm) - cfg_.centre_x_cm, dy = static_cast<int64_t>(y_cm) - cfg_.centre_y_cm;
    // Differences of two int32 can reach 2^32: reject far points before squaring, which would overflow int64.
    if (dx > cfg_.radius_cm || dx < -static_cast<int64_t>(cfg_.radius_cm) || dy > cfg_.radius_cm || dy < -static_cast<int64_t>(cfg_.radius_cm)) return false;
    return dx * dx + dy * dy <= static_cast<int64_t>(cfg_.radius_cm) * cfg_.radius_cm;
}

bool Pocket::walkable(int cx, int cy) const {
    return cx >= 0 && cy >= 0 && cx < N && cy < N && !blocked_[static_cast<size_t>(cy) * N + cx];
}

bool Pocket::covered(int cx, int cy) const {
    return cx >= 0 && cy >= 0 && cx < N && cy < N && cover_[static_cast<size_t>(cy) * N + cx] != 0;
}

std::optional<std::pair<int, int>> Pocket::cell_of(int32_t x_cm, int32_t y_cm) const {
    int64_t rx = static_cast<int64_t>(x_cm) - cfg_.centre_x_cm + (N / 2) * kCellCm;
    int64_t ry = static_cast<int64_t>(y_cm) - cfg_.centre_y_cm + (N / 2) * kCellCm;
    if (rx < 0 || ry < 0 || rx >= N * kCellCm || ry >= N * kCellCm) return std::nullopt;
    return std::make_pair(static_cast<int>(rx / kCellCm), static_cast<int>(ry / kCellCm));
}

Submit Pocket::submit(unsigned unit, std::span<const Order> orders) {
    if (status_ != Status::kOpen) return Submit::kClosed;
    if (unit >= units_.size()) return Submit::kNoSuchUnit;
    if (!units_[unit].alive()) return Submit::kUnitDead;
    if (orders.size() > kMaxOrders) return Submit::kTooMany;
    for (const Order& o : orders)
        if (o.kind == OrderKind::kMove && !walkable(o.cx, o.cy)) return Submit::kBadCell;
    exec_[unit].pending.assign(orders.begin(), orders.end());
    return Submit::kOk;
}

bool Pocket::line_of_sight(int ax, int ay, int bx, int by) const {
    // Integer Bresenham; the end cells themselves do not block.
    int dx = std::abs(bx - ax), dy = std::abs(by - ay);
    int sx = ax < bx ? 1 : -1, sy = ay < by ? 1 : -1;
    int err = dx - dy, x = ax, y = ay;
    while (x != bx || y != by) {
        int e2 = 2 * err;
        if (e2 > -dy) { err -= dy; x += sx; }
        if (e2 < dx) { err += dx; y += sy; }
        if ((x != bx || y != by) && !walkable(x, y)) return false;
    }
    return true;
}

std::vector<uint16_t> Pocket::find_path(int sx, int sy, int dx, int dy, int self) const {
    std::vector<uint16_t> path;
    if (!walkable(dx, dy) || (sx == dx && sy == dy)) return path;
    for (size_t i = 0; i < units_.size(); ++i)
        if (static_cast<int>(i) != self && units_[i].alive() && units_[i].cx == dx && units_[i].cy == dy) return path;
    std::vector<int16_t> parent(static_cast<size_t>(N) * N, -2);
    std::vector<uint16_t> q;
    const int s = sy * N + sx, d = dy * N + dx;
    parent[static_cast<size_t>(s)] = -1;
    q.push_back(static_cast<uint16_t>(s));
    for (size_t i = 0; i < q.size() && parent[static_cast<size_t>(d)] == -2; ++i) {
        int c = q[i], cx = c % N, cy = c / N;
        for (int k = 0; k < 4; ++k) {
            int nx = cx + DX[k], ny = cy + DY[k];
            if (!walkable(nx, ny)) continue;
            int n = ny * N + nx;
            if (parent[static_cast<size_t>(n)] != -2) continue;
            parent[static_cast<size_t>(n)] = static_cast<int16_t>(c);
            q.push_back(static_cast<uint16_t>(n));
        }
    }
    if (parent[static_cast<size_t>(d)] == -2) return path;
    for (int c = d; c != s; c = parent[static_cast<size_t>(c)]) path.push_back(static_cast<uint16_t>(c));
    std::reverse(path.begin(), path.end());
    return path;
}

uint32_t Pocket::intruder_speed_pct() const {
    return clock().phase == Phase::kArgoTurn ? cfg_.intruder_speed_pct_during_turn : 100;
}

void Pocket::damage_unit(unsigned unit, int32_t amount) {
    if (unit >= units_.size() || amount <= 0 || status_ != Status::kOpen) return;
    Unit& u = units_[unit];
    if (covered(u.cx, u.cy)) amount = amount * static_cast<int32_t>(100 - cfg_.cover_damage_cut_pct) / 100;
    int32_t hp = u.hp - amount;
    u.hp = static_cast<int16_t>(std::max<int32_t>(hp, 0));
    if (!u.alive()) { exec_[unit].queue.clear(); exec_[unit].pending.clear(); exec_[unit].path.clear(); exec_[unit].timer = 0; exec_[unit].armed = false; exec_[unit].ow_timer = 0; }
    bool any = false;
    for (const Unit& v : units_) any = any || v.alive();
    if (!any) status_ = Status::kWiped;
}

void Pocket::complete() {
    if (status_ == Status::kOpen) status_ = Status::kWon;
}

bool Pocket::at_cap(uint16_t id) const {
    auto it = std::lower_bound(dealt_.begin(), dealt_.end(), std::make_pair(id, int32_t(INT32_MIN)));
    return it != dealt_.end() && it->first == id && it->second >= cfg_.max_damage_per_target_per_round;
}

void Pocket::resolve_shot(size_t i, const Intruder& t, uint32_t hit_pct, bool overwatch, StepEvents& ev) {
    const Unit& u = units_[i];
    if (!inside(t.x_cm, t.y_cm)) return;
    auto c = cell_of(t.x_cm, t.y_cm);
    if (!c || std::max(std::abs(c->first - u.cx), std::abs(c->second - u.cy)) > cfg_.range_cells ||
        !line_of_sight(u.cx, u.cy, c->first, c->second))
        return;
    uint32_t pct = hit_pct;
    if (covered(c->first, c->second)) pct = pct > cfg_.cover_hit_penalty_pct ? pct - cfg_.cover_hit_penalty_pct : 0;
    uint64_t roll = mix(seed_ ^ (tick_ * 0xD6E8FEB86659FD93ull) ^ (static_cast<uint64_t>(i) << 40) ^ t.id ^ (overwatch ? 0xA5A5ull << 48 : 0)) % 100;
    if (roll >= pct) return;
    auto it = std::lower_bound(dealt_.begin(), dealt_.end(), std::make_pair(t.id, int32_t(INT32_MIN)));
    if (it == dealt_.end() || it->first != t.id) it = dealt_.insert(it, {t.id, 0});
    int32_t room = std::max<int32_t>(cfg_.max_damage_per_target_per_round - it->second, 0);
    int32_t dmg = std::min(cfg_.damage, room);
    it->second += dmg;
    ev.hits.push_back({static_cast<uint16_t>(i), t.id, dmg, dmg < cfg_.damage, overwatch});
}

// Overwatch runs in every phase. A ready unit reacts to the first intruder (lowest id) that
// moved to a new cell this tick inside its range and sight; the shot lands after a short delay
// and only if the target is still in sight then. One shot per arming.
void Pocket::run_overwatch(std::span<const Intruder> intruders, StepEvents& ev) {
    for (size_t i = 0; i < units_.size(); ++i) {
        Unit& u = units_[i];
        Exec& e = exec_[i];
        if (!u.alive()) continue;
        if (e.ow_timer > 0) {
            if (--e.ow_timer == 0)
                for (const Intruder& t : intruders)
                    if (t.id == e.ow_target) { resolve_shot(i, t, cfg_.overwatch_hit_pct, true, ev); break; }
            continue;
        }
        if (!e.armed) continue;
        const Intruder* pick = nullptr;
        for (const Intruder& t : intruders) {
            if (!inside(t.x_cm, t.y_cm) || (pick != nullptr && t.id >= pick->id)) continue;
            auto c = cell_of(t.x_cm, t.y_cm);
            if (!c) continue;
            uint16_t cell = static_cast<uint16_t>(c->second * N + c->first);
            auto prev = std::lower_bound(last_cell_.begin(), last_cell_.end(), std::make_pair(t.id, uint16_t(0)));
            bool moved = prev == last_cell_.end() || prev->first != t.id || prev->second != cell;
            if (!moved) continue;
            if (std::max(std::abs(c->first - u.cx), std::abs(c->second - u.cy)) > cfg_.range_cells ||
                !line_of_sight(u.cx, u.cy, c->first, c->second))
                continue;
            pick = &t;
        }
        if (pick != nullptr) {
            e.armed = false;
            e.ow_target = pick->id;
            e.ow_timer = std::max<uint32_t>(cfg_.overwatch_delay_ticks, 1);
        }
    }
}

void Pocket::run_turn_tick(std::span<const Intruder> intruders, StepEvents& ev) {
    auto find = [&](uint16_t id) -> const Intruder* {
        for (const Intruder& in : intruders) if (in.id == id) return &in;
        return nullptr;
    };
    for (size_t i = 0; i < units_.size(); ++i) {
        Unit& u = units_[i];
        Exec& e = exec_[i];
        if (!u.alive()) continue;
        if (e.timer > 0) {
            if (--e.timer > 0) continue;
            if (e.arming) {
                e.arming = false;
                e.armed = true;
            } else if (e.attacking) {
                e.attacking = false;
                const Intruder* t = find(e.attack_target);
                if (t != nullptr) resolve_shot(i, *t, cfg_.hit_pct, false, ev);
            } else if (!e.path.empty()) {
                int c = e.path.front();
                int nx = c % N, ny = c / N;
                bool occupied = false;
                for (size_t j = 0; j < units_.size(); ++j)
                    occupied = occupied || (j != i && units_[j].alive() && units_[j].cx == nx && units_[j].cy == ny);
                if (occupied) { e.path.clear(); continue; }
                u.cx = static_cast<uint8_t>(nx);
                u.cy = static_cast<uint8_t>(ny);
                e.path.erase(e.path.begin());
                if (!e.path.empty()) e.timer = cfg_.move_ticks_per_cell;
            }
            continue;
        }
        // Idle: start the next order that is actually possible. Impossible ones cost nothing.
        while (e.head < e.queue.size()) {
            const Order o = e.queue[e.head++];
            if (o.kind == OrderKind::kMove) {
                auto path = find_path(u.cx, u.cy, o.cx, o.cy, static_cast<int>(i));
                if (path.empty() || u.ap == 0) continue;
                if (path.size() > u.ap) path.resize(u.ap);   // go as far as the AP allow
                u.ap = static_cast<uint8_t>(u.ap - path.size());
                e.path = std::move(path);
                e.timer = cfg_.move_ticks_per_cell;
                break;
            }
            if (o.kind == OrderKind::kOverwatch) {
                if (u.ap < cfg_.overwatch_ap || e.armed) continue;
                u.ap = static_cast<uint8_t>(u.ap - cfg_.overwatch_ap);
                e.arming = true;
                e.timer = cfg_.overwatch_arm_ticks;
                break;
            }
            const Intruder* t = find(o.target);
            if (t == nullptr || u.ap < cfg_.attack_ap || !inside(t->x_cm, t->y_cm) || at_cap(o.target)) continue;  // at the cap: the shot would be wasted, so it costs nothing
            auto c = cell_of(t->x_cm, t->y_cm);
            if (!c || std::max(std::abs(c->first - u.cx), std::abs(c->second - u.cy)) > cfg_.range_cells ||
                !line_of_sight(u.cx, u.cy, c->first, c->second))
                continue;
            u.ap = static_cast<uint8_t>(u.ap - cfg_.attack_ap);
            e.attacking = true;
            e.attack_target = o.target;
            e.timer = cfg_.attack_ticks;
            break;
        }
    }
}

StepEvents Pocket::step(std::span<const Intruder> intruders) {
    StepEvents ev;
    if (status_ != Status::kOpen) return ev;
    const Clock before = clock_at(cfg_, opened_, tick_);
    ++tick_;
    if (tick_ - opened_ >= cfg_.lifetime_ticks) { status_ = Status::kExpired; return ev; }
    const Clock c = clock_at(cfg_, opened_, tick_);
    if (c.round != dealt_round_) { dealt_.clear(); dealt_round_ = c.round; }
    if (c.phase != before.phase) {
        ev.phase_changed = true;
        for (size_t i = 0; i < units_.size(); ++i) {
            Exec& e = exec_[i];
            e.queue.clear(); e.head = 0; e.path.clear(); e.timer = 0; e.attacking = false; e.arming = false;
            if (c.phase == Phase::kArgoTurn) { e.armed = false; e.ow_timer = 0; }
            if (c.phase == Phase::kArgoTurn && units_[i].alive()) {
                units_[i].ap = uint8_t(cfg_.ap_per_turn + bonus_ap_);
                e.queue = std::move(e.pending);
                e.pending.clear();
            }
        }
    }
    // Who is inside the disc now (sorted, so the result does not depend on input order).
    std::vector<uint16_t> now;
    for (const Intruder& in : intruders) if (inside(in.x_cm, in.y_cm)) now.push_back(in.id);
    std::sort(now.begin(), now.end());
    now.erase(std::unique(now.begin(), now.end()), now.end());
    std::set_difference(now.begin(), now.end(), inside_ids_.begin(), inside_ids_.end(), std::back_inserter(ev.entered));
    std::set_difference(inside_ids_.begin(), inside_ids_.end(), now.begin(), now.end(), std::back_inserter(ev.left));
    inside_ids_ = std::move(now);

    if (c.phase == Phase::kArgoTurn) run_turn_tick(intruders, ev);
    run_overwatch(intruders, ev);
    last_cell_.clear();
    for (const Intruder& in : intruders)
        if (auto cc = cell_of(in.x_cm, in.y_cm); cc && inside(in.x_cm, in.y_cm))
            last_cell_.push_back({in.id, static_cast<uint16_t>(cc->second * N + cc->first)});
    std::sort(last_cell_.begin(), last_cell_.end());
    return ev;
}

uint64_t Pocket::state_hash() const {
    Fnv f;
    f.u(tick_); f.u(static_cast<uint64_t>(status_), 1);
    for (size_t i = 0; i < units_.size(); ++i) {
        const Unit& u = units_[i];
        const Exec& e = exec_[i];
        f.u(u.cx, 1); f.u(u.cy, 1); f.u(static_cast<uint16_t>(u.hp), 2); f.u(u.ap, 1);
        f.u(e.head, 2); f.u(e.timer, 4); f.u(e.attacking, 1); f.u(e.attack_target, 2); f.u(e.arming, 1); f.u(e.armed, 1); f.u(e.ow_timer, 4); f.u(e.ow_target, 2);
        for (uint16_t p : e.path) f.u(p, 2);
        for (const Order& o : e.queue) { f.u(static_cast<uint64_t>(o.kind), 1); f.u(o.cx, 1); f.u(o.cy, 1); f.u(o.target, 2); }
        for (const Order& o : e.pending) { f.u(static_cast<uint64_t>(o.kind), 1); f.u(o.cx, 1); f.u(o.cy, 1); f.u(o.target, 2); }
    }
    for (auto& d : dealt_) { f.u(d.first, 2); f.u(static_cast<uint32_t>(d.second), 4); }
    for (uint16_t id : inside_ids_) f.u(id, 2);
    for (auto& l : last_cell_) { f.u(l.first, 2); f.u(l.second, 2); }
    return f.h;
}

PublicState public_state(const Pocket& p) {
    PublicState s;
    s.centre_x_cm = p.config().centre_x_cm;
    s.centre_y_cm = p.config().centre_y_cm;
    s.radius_cm = p.config().radius_cm;
    s.opened_tick = p.opened_tick();
    s.status = p.status();
    for (size_t i = 0; i < p.units().size(); ++i)
        if (p.units()[i].alive()) s.units_alive_mask = static_cast<uint8_t>(s.units_alive_mask | (1u << i));
    return s;
}

void pack(const PublicState& s, gorgo::net::ByteWriter& w) {
    w.u32(static_cast<uint32_t>(s.centre_x_cm));
    w.u32(static_cast<uint32_t>(s.centre_y_cm));
    w.u32(static_cast<uint32_t>(s.radius_cm));
    w.u64(s.opened_tick);
    w.u8(static_cast<uint8_t>(s.status));
    w.u8(s.units_alive_mask);
    w.u16(s.reserved);
}

bool unpack(gorgo::net::ByteReader& r, PublicState& out) {
    PublicState s;
    s.centre_x_cm = static_cast<int32_t>(r.u32());
    s.centre_y_cm = static_cast<int32_t>(r.u32());
    s.radius_cm = static_cast<int32_t>(r.u32());
    s.opened_tick = r.u64();
    uint8_t st = r.u8();
    s.units_alive_mask = r.u8();
    s.reserved = r.u16();
    if (!r.ok() || st > static_cast<uint8_t>(Status::kExpired) || s.units_alive_mask > 0x0F || s.reserved != 0 ||
        s.radius_cm <= 0 || s.radius_cm > kGrid / 2 * kCellCm)
        return false;
    s.status = static_cast<Status>(st);
    out = s;
    return true;
}

}  // namespace gorgo::pocket
