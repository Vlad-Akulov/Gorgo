// The Argo's computer captain (docs/features/argo-voyages.md): it plays the seat while nobody else does. It gives the
// same orders a person would, under the same rules, once per round: one of the crew makes for the star, the others
// shoot what they can see and close on what they cannot, and whoever has points left over watches.
#include <algorithm>
#include <cstdlib>

#include "gorgo/game/pocket_host.h"

namespace gorgo::game {

namespace {
constexpr int kN = pocket::kGrid;
constexpr uint32_t kPlanTicksLeft = 20;  // a second before the turn: the others have had time to move
constexpr int kShotsPerTarget = 3;       // three hits are all a target can take in a round
constexpr int kShootFromCells = 9;       // closes to here, inside its 12, so a target that steps back is still in range
constexpr int kStandByCells = 4;         // with nothing to shoot, waits about this far from the star

int apart(int ax, int ay, int bx, int by) { return std::max(std::abs(ax - bx), std::abs(ay - by)); }

// Steps from (sx, sy) to every cell, -1 where there is no way.
std::vector<int> steps_from(const pocket::Pocket& p, int sx, int sy) {
    std::vector<int> d(size_t(kN) * kN, -1), open{sy * kN + sx};
    d[size_t(open[0])] = 0;
    for (size_t i = 0; i < open.size(); ++i) {
        const int x = open[i] % kN, y = open[i] / kN;
        for (const auto& [nx, ny] : {std::pair{x, y - 1}, {x + 1, y}, {x, y + 1}, {x - 1, y}}) {
            if (!p.walkable(nx, ny) || d[size_t(ny * kN + nx)] >= 0) continue;
            d[size_t(ny * kN + nx)] = d[size_t(open[i])] + 1;
            open.push_back(ny * kN + nx);
        }
    }
    return d;
}
}  // namespace

void PocketHost::plan_bot(std::span<const pocket::Intruder> intruders) {
    pocket::Pocket& p = mission_.pocket();
    if (p.status() != pocket::Status::kOpen || p.clock().phase != pocket::Phase::kOpen || p.clock().ticks_left != kPlanTicksLeft) return;
    const pocket::Config& cfg = p.config();
    const int ox = mission_.arena().objective_x, oy = mission_.arena().objective_y;

    struct Foe {
        uint16_t id;
        int x, y, shots;
    };
    std::vector<Foe> foes;
    for (const pocket::Intruder& in : intruders)
        if (const auto c = p.cell_of(in.x_cm, in.y_cm); c && p.inside(in.x_cm, in.y_cm)) foes.push_back({in.id, c->first, c->second, 0});
    // Those holding the star off come first.
    const auto contests = [&](const Foe& f) { return apart(f.x, f.y, ox, oy) <= pocket::Mission::kContestCells; };

    const auto units = p.units();
    std::vector<std::vector<int>> reach(units.size());
    int holder = -1;
    for (size_t i = 0; i < units.size(); ++i) {
        if (!units[i].alive()) continue;
        reach[i] = steps_from(p, units[i].cx, units[i].cy);
        const int d = reach[i][size_t(oy * kN + ox)];
        if (d >= 0 && (holder < 0 || d < reach[size_t(holder)][size_t(oy * kN + ox)])) holder = int(i);
    }
    std::vector<int> taken;  // where the crew stands or is bound: no two in one cell
    for (const pocket::Unit& u : units)
        if (u.alive()) taken.push_back(u.cy * kN + u.cx);
    const auto free_cell = [&](int cell) { return std::find(taken.begin(), taken.end(), cell) == taken.end(); };

    for (size_t n = 0; n < units.size(); ++n) {
        // The holder plans first, so the star's cell is spoken for.
        const size_t i = holder < 0 ? n : (n == 0 ? size_t(holder) : (n <= size_t(holder) ? n - 1 : n));
        const pocket::Unit& u = units[i];
        if (!u.alive()) continue;
        int ap = cfg.ap_per_turn + p.bonus_ap();
        int x = u.cx, y = u.cy;
        std::vector<pocket::Order> orders;
        // The foe to shoot from (cx, cy): in range and in sight, not already spoken for.
        const auto target_from = [&](int cx, int cy, int range) {
            Foe* best = nullptr;
            int best_d = 1 << 20;
            for (Foe& f : foes) {
                const int d = apart(cx, cy, f.x, f.y) - (contests(f) ? kN : 0);
                if (f.shots >= kShotsPerTarget || apart(cx, cy, f.x, f.y) > range || d >= best_d || !p.line_of_sight(cx, cy, f.x, f.y)) continue;
                best = &f, best_d = d;
            }
            return best;
        };
        const auto walk_to = [&](int cell) {
            const int steps = reach[i][size_t(cell)];
            if (steps <= 0 || ap <= 0) return;
            orders.push_back({pocket::OrderKind::kMove, uint8_t(cell % kN), uint8_t(cell / kN), 0});
            taken.push_back(cell);
            if (steps <= ap) {
                x = cell % kN, y = cell / kN;
                ap -= steps;
            } else {
                ap = 0;  // still on the way when the turn ends
            }
        };
        if (int(i) == holder) {
            walk_to(oy * kN + ox);
        } else if (!target_from(x, y, cfg.range_cells)) {
            // Nothing in sight from here: the nearest cell that sees a foe (cover counts as a step nearer), or else one by the star.
            int best = -1, best_cost = 1 << 20;
            for (int cell = 0; cell < kN * kN; ++cell) {
                const int steps = reach[i][size_t(cell)];
                if (steps < 0 || !free_cell(cell)) continue;
                const int cx = cell % kN, cy = cell / kN;
                const int cost = steps * 2 - (p.covered(cx, cy) ? 3 : 0);
                if (cost >= best_cost) continue;
                if (foes.empty() ? apart(cx, cy, ox, oy) != kStandByCells : !target_from(cx, cy, kShootFromCells)) continue;
                best = cell, best_cost = cost;
            }
            if (best >= 0) walk_to(best);
        }
        while (ap >= cfg.attack_ap && orders.size() + 1 < size_t(pocket::kMaxOrders)) {
            Foe* f = target_from(x, y, cfg.range_cells);
            if (!f) break;
            ++f->shots;
            ap -= cfg.attack_ap;
            orders.push_back({pocket::OrderKind::kAttack, 0, 0, f->id});
        }
        if (ap >= cfg.overwatch_ap) orders.push_back({pocket::OrderKind::kOverwatch, 0, 0, 0});
        p.submit(unsigned(i), orders);
    }
}

}  // namespace gorgo::game
