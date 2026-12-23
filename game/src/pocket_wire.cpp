#include "gorgo/game/pocket_wire.h"

#include <algorithm>
#include <array>

#include "gorgo/game/messages.h"
#include "gorgo/net/byte_stream.h"

namespace gorgo::game {

using net::ByteReader;
using net::ByteWriter;

namespace {

constexpr size_t kCells = pocket::kGrid * pocket::kGrid;
constexpr size_t kBuf = 20000;  // worst case (checkerboard) arena; the net layer fragments reliable messages

std::vector<uint8_t> done(const std::array<uint8_t, kBuf>& b, const ByteWriter& w) {
    return {b.begin(), b.begin() + long(w.size())};
}

// Alternating run lengths over the cells, starting with a run of zeros (may be 0 long).
void put_runs(ByteWriter& w, const std::vector<uint8_t>& mask) {
    std::vector<uint16_t> runs;
    uint8_t cur = 0;
    uint16_t len = 0;
    for (size_t i = 0; i < kCells; ++i) {
        const uint8_t v = i < mask.size() && mask[i] ? 1 : 0;
        if (v == cur) { ++len; continue; }
        runs.push_back(len);
        cur = v;
        len = 1;
    }
    runs.push_back(len);
    w.u16(uint16_t(runs.size()));
    for (uint16_t r : runs) w.u16(r);
}

bool get_runs(ByteReader& r, std::vector<uint8_t>& out) {
    const size_t n = r.u16();
    if (!r.ok() || n == 0 || n > kCells + 1) return false;
    out.assign(kCells, 0);
    size_t pos = 0;
    uint8_t v = 0;
    for (size_t i = 0; i < n; ++i) {
        const size_t len = r.u16();
        if (!r.ok() || pos + len > kCells) return false;
        if (v) std::fill(out.begin() + long(pos), out.begin() + long(pos + len), uint8_t(1));
        pos += len;
        v ^= 1;
    }
    return pos == kCells;
}

}  // namespace

std::vector<uint8_t> encode(const PocketArenaMsg& m) {
    std::array<uint8_t, kBuf> b{};
    ByteWriter w(b);
    w.u8(uint8_t(DownMessage::PocketArena));
    w.u32(uint32_t(m.centre_x_cm)); w.u32(uint32_t(m.centre_y_cm)); w.u32(uint32_t(m.radius_cm));
    w.u64(m.opened_tick);
    w.u16(m.open_ticks); w.u16(m.argo_turn_ticks);
    for (uint8_t v : {m.ap_per_turn, m.attack_ap, m.overwatch_ap, m.range_cells, m.hit_pct, m.overwatch_hit_pct, m.cover_hit_penalty_pct,
                      m.cover_damage_cut_pct, m.intruder_speed_pct, m.objective_x, m.objective_y, m.units, m.patron})
        w.u8(v);
    put_runs(w, m.blocked);
    put_runs(w, m.cover);
    return done(b, w);
}

std::optional<PocketArenaMsg> decode_pocket_arena(std::span<const uint8_t> in) {
    ByteReader r(in);
    if (r.u8() != uint8_t(DownMessage::PocketArena)) return std::nullopt;
    PocketArenaMsg m;
    m.centre_x_cm = int32_t(r.u32()); m.centre_y_cm = int32_t(r.u32()); m.radius_cm = int32_t(r.u32());
    m.opened_tick = r.u64();
    m.open_ticks = r.u16(); m.argo_turn_ticks = r.u16();
    uint8_t* f[] = {&m.ap_per_turn, &m.attack_ap, &m.overwatch_ap, &m.range_cells, &m.hit_pct, &m.overwatch_hit_pct,
                    &m.cover_hit_penalty_pct, &m.cover_damage_cut_pct, &m.intruder_speed_pct, &m.objective_x, &m.objective_y, &m.units, &m.patron};
    for (uint8_t* p : f) *p = r.u8();
    if (!r.ok() || !get_runs(r, m.blocked) || !get_runs(r, m.cover) || !r.ok()) return std::nullopt;
    if (m.radius_cm <= 0 || m.radius_cm > pocket::kGrid / 2 * pocket::kCellCm || m.open_ticks == 0 || m.argo_turn_ticks == 0 ||
        m.units == 0 || m.units > pocket::kMaxUnits || m.objective_x >= pocket::kGrid || m.objective_y >= pocket::kGrid ||
        m.hit_pct > 100 || m.overwatch_hit_pct > 100 || m.cover_hit_penalty_pct > 100 || m.cover_damage_cut_pct > 100 ||
        m.intruder_speed_pct > 100)
        return std::nullopt;
    return m;
}

std::vector<uint8_t> encode(const PocketStateMsg& m) {
    std::array<uint8_t, kBuf> b{};
    ByteWriter w(b);
    w.u8(uint8_t(DownMessage::PocketState));
    w.u8(m.status);
    w.u64(m.tick);
    w.u8(m.turns_held);
    const size_t nu = std::min<size_t>(m.units.size(), pocket::kMaxUnits);
    w.u8(uint8_t(nu));
    for (size_t i = 0; i < nu; ++i) {
        const auto& u = m.units[i];
        w.u8(u.cx); w.u8(u.cy); w.u16(uint16_t(u.hp)); w.u8(u.ap); w.u8(u.flags);
    }
    const size_t ni = std::min(m.intruders.size(), kPocketMaxIntruders);
    w.u8(uint8_t(ni));
    for (size_t i = 0; i < ni; ++i) {
        const auto& e = m.intruders[i];
        w.u16(e.id); w.u8(e.cx); w.u8(e.cy); w.u8(e.flags);
    }
    const size_t nh = std::min(m.hits.size(), kPocketMaxHits);
    w.u8(uint8_t(nh));
    for (size_t i = 0; i < nh; ++i) {
        const auto& h = m.hits[i];
        w.u8(h.unit); w.u16(h.target); w.u16(uint16_t(h.damage)); w.u8(h.flags);
    }
    return done(b, w);
}

std::optional<PocketStateMsg> decode_pocket_state(std::span<const uint8_t> in) {
    ByteReader r(in);
    if (r.u8() != uint8_t(DownMessage::PocketState)) return std::nullopt;
    PocketStateMsg m;
    m.status = r.u8();
    m.tick = r.u64();
    m.turns_held = r.u8();
    const size_t nu = r.u8();
    if (!r.ok() || m.status > uint8_t(pocket::Status::kExpired) || nu > pocket::kMaxUnits) return std::nullopt;
    for (size_t i = 0; i < nu; ++i) {
        PocketUnitMsg u;
        u.cx = r.u8(); u.cy = r.u8(); u.hp = int16_t(r.u16()); u.ap = r.u8(); u.flags = r.u8();
        if (!r.ok() || u.cx >= pocket::kGrid || u.cy >= pocket::kGrid || (u.flags & ~3) != 0) return std::nullopt;
        m.units.push_back(u);
    }
    const size_t ni = r.u8();
    if (!r.ok() || ni > kPocketMaxIntruders) return std::nullopt;
    for (size_t i = 0; i < ni; ++i) {
        PocketIntruderMsg e;
        e.id = r.u16(); e.cx = r.u8(); e.cy = r.u8(); e.flags = r.u8();
        if (!r.ok() || e.cx >= pocket::kGrid || e.cy >= pocket::kGrid || (e.flags & ~1) != 0) return std::nullopt;
        m.intruders.push_back(e);
    }
    const size_t nh = r.u8();
    if (!r.ok() || nh > kPocketMaxHits) return std::nullopt;
    for (size_t i = 0; i < nh; ++i) {
        PocketHitMsg h;
        h.unit = r.u8(); h.target = r.u16(); h.damage = int16_t(r.u16()); h.flags = r.u8();
        if (!r.ok() || h.unit >= pocket::kMaxUnits || (h.flags & ~3) != 0) return std::nullopt;
        m.hits.push_back(h);
    }
    if (!r.ok()) return std::nullopt;
    return m;
}

std::vector<uint8_t> encode(const PocketOrdersMsg& m) {
    std::array<uint8_t, kBuf> b{};
    ByteWriter w(b);
    w.u8(uint8_t(UpMessage::PocketOrders));
    w.u8(m.unit);
    const size_t n = std::min<size_t>(m.orders.size(), pocket::kMaxOrders);
    w.u8(uint8_t(n));
    for (size_t i = 0; i < n; ++i) {
        const auto& o = m.orders[i];
        w.u8(uint8_t(o.kind)); w.u8(o.cx); w.u8(o.cy); w.u16(o.target);
    }
    return done(b, w);
}

std::optional<PocketOrdersMsg> decode_pocket_orders(std::span<const uint8_t> in) {
    ByteReader r(in);
    if (r.u8() != uint8_t(UpMessage::PocketOrders)) return std::nullopt;
    PocketOrdersMsg m;
    m.unit = r.u8();
    const size_t n = r.u8();
    if (!r.ok() || m.unit > pocket::kMaxUnits || n > pocket::kMaxOrders) return std::nullopt;
    for (size_t i = 0; i < n; ++i) {
        pocket::Order o;
        const uint8_t kind = r.u8();
        o.cx = r.u8(); o.cy = r.u8(); o.target = r.u16();
        if (!r.ok() || kind > uint8_t(pocket::OrderKind::kOverwatch)) return std::nullopt;
        if (kind == uint8_t(pocket::OrderKind::kMove) && (o.cx >= pocket::kGrid || o.cy >= pocket::kGrid)) return std::nullopt;
        o.kind = pocket::OrderKind(kind);
        m.orders.push_back(o);
    }
    if (!r.ok()) return std::nullopt;
    return m;
}

}  // namespace gorgo::game
