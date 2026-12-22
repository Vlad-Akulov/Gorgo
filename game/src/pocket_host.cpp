#include "gorgo/game/pocket_host.h"

#include <algorithm>

namespace gorgo::game {

std::unique_ptr<PocketHost> PocketHost::create(uint64_t seed, int32_t site_x_cm, int32_t site_y_cm, unsigned units) {
    pocket::MissionSpec spec;
    spec.seed = seed;
    spec.site_x_cm = site_x_cm;
    spec.site_y_cm = site_y_cm;
    spec.units = units;
    auto m = pocket::Mission::spawn(spec);
    if (!m) return nullptr;
    return std::unique_ptr<PocketHost>(new PocketHost(std::move(*m)));
}

bool PocketHost::step(std::span<const pocket::Intruder> intruders) {
    const pocket::StepEvents ev = mission_.step(intruders);
    const pocket::Pocket& p = mission_.pocket();
    inside_.clear();
    for (const auto& i : intruders)
        if (p.inside(i.x_cm, i.y_cm)) inside_.push_back(i);
    fresh_hits_ = ev.hits;
    for (const auto& h : ev.hits) hits_.push_back(h);
    return !ev.hits.empty() || ev.phase_changed || !ev.entered.empty() || !ev.left.empty();
}

PocketArenaMsg PocketHost::arena_msg() const {
    const pocket::Pocket& p = mission_.pocket();
    const pocket::Config& c = p.config();
    const pocket::Arena& a = mission_.arena();
    PocketArenaMsg m;
    m.centre_x_cm = c.centre_x_cm, m.centre_y_cm = c.centre_y_cm, m.radius_cm = c.radius_cm;
    m.opened_tick = p.opened_tick();
    m.open_ticks = uint16_t(c.open_ticks), m.argo_turn_ticks = uint16_t(c.argo_turn_ticks);
    m.ap_per_turn = c.ap_per_turn, m.attack_ap = c.attack_ap, m.overwatch_ap = c.overwatch_ap;
    m.range_cells = uint8_t(c.range_cells), m.hit_pct = uint8_t(c.hit_pct), m.overwatch_hit_pct = uint8_t(c.overwatch_hit_pct);
    m.cover_hit_penalty_pct = uint8_t(c.cover_hit_penalty_pct), m.cover_damage_cut_pct = uint8_t(c.cover_damage_cut_pct);
    m.intruder_speed_pct = uint8_t(c.intruder_speed_pct_during_turn);
    m.objective_x = a.objective_x, m.objective_y = a.objective_y;
    m.units = uint8_t(p.units().size());
    m.blocked.assign(size_t(pocket::kGrid) * pocket::kGrid, 0);
    m.cover.assign(m.blocked.size(), 0);
    for (int y = 0; y < pocket::kGrid; ++y)
        for (int x = 0; x < pocket::kGrid; ++x) {
            const size_t i = size_t(y) * pocket::kGrid + size_t(x);
            m.blocked[i] = p.walkable(x, y) ? 0 : 1;
            m.cover[i] = p.covered(x, y) ? 1 : 0;
        }
    return m;
}

PocketStateMsg PocketHost::take_state_msg() {
    const pocket::Pocket& p = mission_.pocket();
    PocketStateMsg m;
    m.status = uint8_t(p.status());
    m.tick = p.tick();
    m.turns_held = uint8_t(std::min<uint32_t>(mission_.turns_held(), 255));
    // While planning, `ap` is what the unit will have when the turn starts (base plus provisions).
    const bool planning = p.intruder_speed_pct() == 100 && p.status() == pocket::Status::kOpen;
    for (size_t i = 0; i < p.units().size(); ++i) {
        const pocket::Unit& u = p.units()[i];
        const uint8_t ap = planning && u.alive() ? uint8_t(p.config().ap_per_turn + p.bonus_ap()) : u.ap;
        m.units.push_back({u.cx, u.cy, u.hp, ap, uint8_t((u.alive() ? 1 : 0) | (p.unit_armed(unsigned(i)) ? 2 : 0))});
    }
    for (const auto& e : inside_) {
        if (m.intruders.size() >= kPocketMaxIntruders) break;
        const auto cell = p.cell_of(e.x_cm, e.y_cm);
        if (!cell) continue;
        m.intruders.push_back({e.id, uint8_t(cell->first), uint8_t(cell->second), 0});
    }
    for (const auto& h : hits_) {
        if (m.hits.size() >= kPocketMaxHits) break;
        m.hits.push_back({uint8_t(h.unit), h.target, int16_t(h.damage), uint8_t((h.capped ? 1 : 0) | (h.overwatch ? 2 : 0))});
    }
    hits_.clear();
    return m;
}

std::pair<int32_t, int32_t> PocketHost::cell_centre_cm(int cx, int cy) const {
    const pocket::Config& c = mission_.pocket().config();
    const int half = pocket::kGrid / 2;
    return {c.centre_x_cm + (cx - half) * pocket::kCellCm + pocket::kCellCm / 2, c.centre_y_cm + (cy - half) * pocket::kCellCm + pocket::kCellCm / 2};
}

std::optional<std::pair<int32_t, int32_t>> PocketHost::unit_pos_cm(unsigned unit) const {
    const auto units = mission_.pocket().units();
    if (unit >= units.size() || !units[unit].alive()) return std::nullopt;
    return cell_centre_cm(units[unit].cx, units[unit].cy);
}

pocket::Submit PocketHost::submit(const PocketOrdersMsg& m) { return mission_.pocket().submit(m.unit, m.orders); }

}  // namespace gorgo::game
