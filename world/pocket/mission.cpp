#include "mission.h"

#include <algorithm>
#include <cstdlib>

namespace gorgo::pocket {
namespace {

constexpr int N = kGrid;

struct Rng {
    uint64_t s;
    uint64_t next() {
        s += 0x9E3779B97F4A7C15ull;
        uint64_t z = s;
        z = (z ^ (z >> 30)) * 0xBF58476D1CE4E5B9ull;
        z = (z ^ (z >> 27)) * 0x94D049BB133111EBull;
        return z ^ (z >> 31);
    }
    int below(int n) { return static_cast<int>((next() >> 11) % static_cast<uint64_t>(n)); }
};

constexpr int DX[4] = {0, 1, 0, -1};
constexpr int DY[4] = {-1, 0, 1, 0};
// Eight compass directions, clockwise from north.
constexpr int CX[8] = {0, 1, 1, 1, 0, -1, -1, -1};
constexpr int CY[8] = {-1, -1, 0, 1, 1, 1, 0, -1};

bool in_disc(const Config& cfg, int gx, int gy) {
    int64_t dx = (gx - N / 2) * kCellCm + kCellCm / 2, dy = (gy - N / 2) * kCellCm + kCellCm / 2;
    return dx * dx + dy * dy <= static_cast<int64_t>(cfg.radius_cm) * cfg.radius_cm;
}

// Cells reachable from (sx, sy) over unblocked in-disc cells.
int reachable(const Config& cfg, const std::vector<uint8_t>& blocked, int sx, int sy) {
    std::vector<uint8_t> seen(static_cast<size_t>(N) * N, 0);
    std::vector<int> q{sy * N + sx};
    seen[static_cast<size_t>(sy * N + sx)] = 1;
    for (size_t i = 0; i < q.size(); ++i)
        for (int k = 0; k < 4; ++k) {
            int x = q[i] % N + DX[k], y = q[i] / N + DY[k];
            if (x < 0 || y < 0 || x >= N || y >= N || !in_disc(cfg, x, y) || blocked[static_cast<size_t>(y * N + x)] ||
                seen[static_cast<size_t>(y * N + x)])
                continue;
            seen[static_cast<size_t>(y * N + x)] = 1;
            q.push_back(y * N + x);
        }
    return static_cast<int>(q.size());
}

int walkable_count(const Config& cfg, const std::vector<uint8_t>& blocked) {
    int n = 0;
    for (int y = 0; y < N; ++y)
        for (int x = 0; x < N; ++x) n += in_disc(cfg, x, y) && !blocked[static_cast<size_t>(y * N + x)];
    return n;
}

}  // namespace

Arena generate_arena(uint64_t seed, const Config& cfg, unsigned units) {
    units = std::clamp<unsigned>(units, 1, kMaxUnits);
    Rng rng{seed ^ 0x41524745ull};  // "ARGE"
    Arena a;
    a.blocked.assign(static_cast<size_t>(N) * N, 0);
    a.cover.assign(static_cast<size_t>(N) * N, 0);
    const int obj = N / 2;
    a.objective_x = a.objective_y = static_cast<uint8_t>(obj);
    a.landing_dir = static_cast<uint8_t>(rng.below(8));
    // Landing zone: 24 cells from the centre along the compass direction, pulled in to stay in the disc.
    int lx = obj, ly = obj;
    for (int d = 24; d > 6; --d) {
        int x = obj + CX[a.landing_dir] * d * (CX[a.landing_dir] != 0 && CY[a.landing_dir] != 0 ? 7 : 10) / 10;
        int y = obj + CY[a.landing_dir] * d * (CX[a.landing_dir] != 0 && CY[a.landing_dir] != 0 ? 7 : 10) / 10;
        if (in_disc(cfg, x - 2, y - 2) && in_disc(cfg, x + 2, y + 2) && in_disc(cfg, x - 2, y + 2) && in_disc(cfg, x + 2, y - 2)) {
            lx = x; ly = y;
            break;
        }
    }
    auto protected_cell = [&](int x, int y) {
        return (std::abs(x - obj) <= 2 && std::abs(y - obj) <= 2) || (std::abs(x - lx) <= 3 && std::abs(y - ly) <= 3);
    };
    // Wall clusters: short random walks, kept only if the arena stays connected.
    const int total = walkable_count(cfg, a.blocked);
    int placed = 0;
    for (int attempt = 0; attempt < 60 && placed < 14; ++attempt) {
        std::vector<int> cells;
        int x = rng.below(N), y = rng.below(N);
        int len = 1 + rng.below(4);
        for (int i = 0; i < len; ++i) {
            if (x >= 0 && y >= 0 && x < N && y < N && in_disc(cfg, x, y) && !protected_cell(x, y) &&
                !a.blocked[static_cast<size_t>(y * N + x)])
                cells.push_back(y * N + x);
            int k = rng.below(4);
            x += DX[k]; y += DY[k];
        }
        if (cells.empty()) continue;
        for (int c : cells) a.blocked[static_cast<size_t>(c)] = 1;
        int expect = total - static_cast<int>(std::count(a.blocked.begin(), a.blocked.end(), uint8_t(1)));
        // Cells outside the disc were never counted in `total`; blocked marks only exist inside it.
        if (reachable(cfg, a.blocked, obj, obj) != expect) {
            for (int c : cells) a.blocked[static_cast<size_t>(c)] = 0;
            continue;
        }
        ++placed;
    }
    // Cover: scattered cells next to a wall (rubble beside ruins), never on the protected areas.
    int cover = 0;
    for (int attempt = 0; attempt < 400 && cover < 26; ++attempt) {
        int x = rng.below(N), y = rng.below(N);
        if (!in_disc(cfg, x, y) || a.blocked[static_cast<size_t>(y * N + x)] || a.cover[static_cast<size_t>(y * N + x)] ||
            protected_cell(x, y))
            continue;
        bool beside_wall = false;
        for (int k = 0; k < 4; ++k) {
            int nx = x + DX[k], ny = y + DY[k];
            beside_wall = beside_wall || (nx >= 0 && ny >= 0 && nx < N && ny < N && a.blocked[static_cast<size_t>(ny * N + nx)]);
        }
        if (!beside_wall && rng.below(4) != 0) continue;
        a.cover[static_cast<size_t>(y * N + x)] = 1;
        ++cover;
    }
    // Starts: a 2x2 block at the landing point.
    static const int off[4][2] = {{0, 0}, {1, 0}, {0, 1}, {1, 1}};
    for (unsigned i = 0; i < units; ++i)
        a.starts.push_back({static_cast<uint8_t>(lx + off[i][0]), static_cast<uint8_t>(ly + off[i][1])});
    return a;
}

std::optional<Mission> Mission::spawn(const MissionSpec& spec, Config cfg) {
    cfg.centre_x_cm = spec.site_x_cm;
    cfg.centre_y_cm = spec.site_y_cm;
    if (spec.units == 0 || spec.units > kMaxUnits || spec.objective_turns == 0) return std::nullopt;
    Arena a = generate_arena(spec.seed, cfg, spec.units);
    auto p = Pocket::open(cfg, spec.seed, spec.open_tick, a.blocked, a.starts, a.cover);
    if (!p) return std::nullopt;
    return Mission(std::move(*p), std::move(a), spec.objective_turns);
}

StepEvents Mission::step(std::span<const Intruder> intruders) {
    StepEvents ev = pocket_.step(intruders);
    // Each time the Argo turn ends, check the hold.
    if (ev.phase_changed && pocket_.status() == Status::kOpen && pocket_.clock().phase == Phase::kOpen) {
        bool unit_on = false;
        for (const Unit& u : pocket_.units())
            unit_on = unit_on || (u.alive() && u.cx == arena_.objective_x && u.cy == arena_.objective_y);
        bool contested = false;
        for (const Intruder& in : intruders) {
            auto c = pocket_.cell_of(in.x_cm, in.y_cm);
            contested = contested || (c && pocket_.inside(in.x_cm, in.y_cm) &&
                                      std::max(std::abs(c->first - arena_.objective_x), std::abs(c->second - arena_.objective_y)) <= kContestCells);
        }
        held_ = (unit_on && !contested) ? held_ + 1 : 0;
        if (held_ >= need_) pocket_.complete();
    }
    return ev;
}

}  // namespace gorgo::pocket
