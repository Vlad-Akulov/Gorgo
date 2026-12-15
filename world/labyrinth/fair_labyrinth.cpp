#include "fair_labyrinth.h"

#include <algorithm>
#include <cstdlib>
#include <tuple>

namespace gorgo::labyrinth::fair {
namespace {

constexpr int N = kSize, C = kCentre;
constexpr int kMaxDepth = 60, kShaftCap = 60, kGateCap = 36;
constexpr int kBraidNum = 1, kBraidDen = 5, kRepairLimit = 600, kAttempts = 8;
constexpr int DX[4] = {0, 1, 0, -1};
constexpr int DY[4] = {-1, 0, 1, 0};
constexpr std::uint8_t BIT[4] = {1, 2, 4, 8};

struct Rng {
    std::uint64_t s;
    explicit Rng(std::uint64_t seed) : s(seed) {}
    std::uint64_t next() {
        s += 0x9E3779B97F4A7C15ull;
        std::uint64_t z = s;
        z = (z ^ (z >> 30)) * 0xBF58476D1CE4E5B9ull;
        z = (z ^ (z >> 27)) * 0x94D049BB133111EBull;
        return z ^ (z >> 31);
    }
    int below(int n) { return static_cast<int>((next() >> 11) % static_cast<std::uint64_t>(n)); }
};

bool in_chamber(int x, int y) { return std::abs(x - C) <= kChamberR && std::abs(y - C) <= kChamberR; }
bool in_grid(int x, int y) { return x >= 0 && y >= 0 && x < N && y < N; }

struct Maze {
    std::vector<std::uint8_t> w = std::vector<std::uint8_t>(N * N, 0);
    bool has(int x, int y, int d) const { return (w[y * N + x] & BIT[d]) != 0; }
    void open(int x, int y, int d) {
        w[y * N + x] |= BIT[d];
        w[(y + DY[d]) * N + x + DX[d]] |= BIT[(d + 2) % 4];
    }
    int degree(int x, int y) const { 
        int v = w[y * N + x], c = 0;
        for (; v; v &= v - 1) ++c;
        return c;
    }
};

std::vector<int> bfs(const std::vector<std::uint8_t>& w, const std::vector<std::pair<int, int>>& src) {
    std::vector<int> dist(N * N, -1);
    std::vector<std::pair<int, int>> q;
    for (auto [x, y] : src) { dist[y * N + x] = 0; q.push_back({x, y}); }
    for (std::size_t i = 0; i < q.size(); ++i) {
        auto [x, y] = q[i];
        for (int d = 0; d < 4; ++d) {
            if (!(w[y * N + x] & BIT[d])) continue;
            int nx = x + DX[d], ny = y + DY[d];
            if (dist[ny * N + nx] < 0) { dist[ny * N + nx] = dist[y * N + x] + 1; q.push_back({nx, ny}); }
        }
    }
    return dist;
}

std::vector<std::pair<int, int>> chamber_cells() {
    std::vector<std::pair<int, int>> v;
    for (int y = 0; y < N; ++y)
        for (int x = 0; x < N; ++x)
            if (in_chamber(x, y)) v.push_back({x, y});
    return v;
}

std::vector<int> depths_of(const Maze& m) { return bfs(m.w, chamber_cells()); }

bool makes_block(const Maze& m, int x, int y, int d) {
    int qx = x + DX[d], qy = y + DY[d];
    for (int side : {1, 3}) {
        int sd = (d + side) % 4;
        int ax = x + DX[sd], ay = y + DY[sd], bx = qx + DX[sd], by = qy + DY[sd];
        if (!in_grid(ax, ay) || !in_grid(bx, by)) continue;
        if (m.has(x, y, sd) && m.has(qx, qy, sd) && m.has(ax, ay, d)) return true;
    }
    return false;
}

struct Group { std::vector<std::pair<int, int>> cells; int cap; };

std::array<Group, 2> groups() {
    const int last = N - 1;
    return {Group{{{0, 0}, {last, 0}, {last, last}, {0, last}}, kShaftCap},
            Group{{{C, 0}, {C, last}}, kGateCap}};
}

int group_spread(const std::vector<int>& dist, const Group& g) {
    int lo = 1 << 30, hi = -1;
    for (auto [x, y] : g.cells) { lo = std::min(lo, dist[y * N + x]); hi = std::max(hi, dist[y * N + x]); }
    return hi - lo;
}

int spread(const Maze& m) {
    auto dist = depths_of(m);
    int worst = 0;
    for (const auto& g : groups()) worst = std::max(worst, group_spread(dist, g));
    return worst;
}

void repair(Maze& m) {
    for (int iter = 0; iter < kRepairLimit; ++iter) {
        auto dist = depths_of(m);
        bool moved = false;
        for (const auto& g : groups()) {
            std::vector<int> ds;
            for (auto [x, y] : g.cells) ds.push_back(dist[y * N + x]);
            int lo = *std::min_element(ds.begin(), ds.end());
            int limit = lo <= g.cap ? std::min(g.cap, lo + kFairTol) : g.cap;
            int far = 0;  // max by (ds, -i): first index holding the maximum
            for (int i = 1; i < static_cast<int>(ds.size()); ++i) if (ds[i] > ds[far]) far = i;
            if (ds[far] <= limit) continue;
            auto dt = bfs(m.w, {g.cells[far]});
            int floor_d = std::min(lo, limit);
            bool have = false;
            std::tuple<int, int, int, int, int> best_key;
            int bx = 0, by = 0, bd = 0;
            for (int y = 0; y < N; ++y)
                for (int x = 0; x < N; ++x)
                    for (int d = 0; d < 2; ++d) {  // N and E cover every edge once
                        int nx = x + DX[d], ny = y + DY[d];
                        if (!in_grid(nx, ny) || m.has(x, y, d)) continue;
                        const int ends[2][4] = {{x, y, nx, ny}, {nx, ny, x, y}};
                        for (const auto& e : ends) {
                            int nd = dt[e[1] * N + e[0]] + 1 + dist[e[3] * N + e[2]];
                            if (nd >= ds[far]) continue;
                            auto key = std::make_tuple(nd >= floor_d ? 0 : 1, std::abs(nd - limit), y, x, d);
                            if (!have || key < best_key) {
                                if (!makes_block(m, x, y, d)) { have = true; best_key = key; bx = x; by = y; bd = d; }
                            }
                        }
                    }
            if (!have) continue;
            m.open(bx, by, bd);
            moved = true;
            break;
        }
        if (!moved) break;
    }
}

Maze build(Rng& rng) {
    Maze m;
    for (int y = C - kChamberR; y <= C + kChamberR; ++y)
        for (int x = C - kChamberR; x <= C + kChamberR; ++x) {
            if (x < C + kChamberR) m.open(x, y, 1);
            if (y < C + kChamberR) m.open(x, y, 2);
        }
    std::vector<char> seen(N * N, 0);
    for (int y = 0; y < N; ++y) for (int x = 0; x < N; ++x) seen[y * N + x] = in_chamber(x, y);
    struct Edge { int x, y, d; };
    std::vector<Edge> frontier;
    auto visit = [&](int x, int y) {
        for (int d = 0; d < 4; ++d) {
            int nx = x + DX[d], ny = y + DY[d];
            if (in_grid(nx, ny) && !seen[ny * N + nx]) frontier.push_back({x, y, d});
        }
    };
    for (int y = 0; y < N; ++y) for (int x = 0; x < N; ++x) if (in_chamber(x, y)) visit(x, y);
    while (!frontier.empty()) {
        int i = rng.below(static_cast<int>(frontier.size()));
        std::swap(frontier[i], frontier.back());
        Edge e = frontier.back();
        frontier.pop_back();
        int nx = e.x + DX[e.d], ny = e.y + DY[e.d];
        if (seen[ny * N + nx]) continue;
        seen[ny * N + nx] = 1;
        m.open(e.x, e.y, e.d);
        visit(nx, ny);
    }
    for (int y = 0; y < N; ++y)
        for (int x = 0; x < N; ++x) {
            if (in_chamber(x, y) || m.degree(x, y) != 1 || rng.below(kBraidDen) >= kBraidNum) continue;
            std::vector<int> cand;
            for (int d = 0; d < 4; ++d) {
                int nx = x + DX[d], ny = y + DY[d];
                if (in_grid(nx, ny) && !m.has(x, y, d) && !in_chamber(nx, ny) && !makes_block(m, x, y, d)) cand.push_back(d);
            }
            if (!cand.empty()) m.open(x, y, cand[rng.below(static_cast<int>(cand.size()))]);
        }
    for (int iter = 0; iter < 4000; ++iter) {
        auto dist = depths_of(m);
        int wx = -1, wy = -1;
        for (int y = 0; y < N; ++y)
            for (int x = 0; x < N; ++x)
                if (dist[y * N + x] > kMaxDepth && (wx < 0 || dist[y * N + x] > dist[wy * N + wx])) { wx = x; wy = y; }
        if (wx < 0) break;
        int best_d = -1, best_dist = 0;
        for (int d = 0; d < 4; ++d) {
            int nx = wx + DX[d], ny = wy + DY[d];
            if (!in_grid(nx, ny) || m.has(wx, wy, d) || in_chamber(nx, ny) || makes_block(m, wx, wy, d)) continue;
            if (best_d < 0 || dist[ny * N + nx] < best_dist) { best_d = d; best_dist = dist[ny * N + nx]; }
        }
        if (best_d < 0) break;
        m.open(wx, wy, best_d);
    }
    repair(m);
    return m;
}

}  // namespace

Layout generate(std::uint64_t match_seed, std::uint32_t season) {
    std::uint64_t seed = Rng(Rng(match_seed ^ 0xA5A5A5A5C0FFEE11ull).next() ^ Rng(season + 0x1000193ull).next()).next();
    Maze m;
    bool have = false;
    int m_spread = 0;
    for (int attempt = 0; attempt < kAttempts; ++attempt) {
        Rng rng(seed + static_cast<std::uint64_t>(attempt) * 0x9E3779B97F4A7C15ull);
        Maze cand = build(rng);
        int cs = spread(cand);
        if (!have || cs < m_spread) { m = std::move(cand); m_spread = cs; have = true; }
        if (m_spread <= kFairTol) break;
    }
    int phase = static_cast<int>(Rng(match_seed).next() & 1);
    int pair = (static_cast<int>(season & 1) + phase) & 1;  // 0: nw+se, 1: ne+sw
    Layout out;
    out.walls = m.w;
    out.shaft_open = {pair == 0, pair == 1, pair == 0, pair == 1};
    auto dist = depths_of(m);
    auto g = groups();
    out.shaft_spread = group_spread(dist, g[0]);
    out.gate_spread = group_spread(dist, g[1]);
    return out;
}

std::vector<int> depths(const Layout& l) { return bfs(l.walls, chamber_cells()); }

std::uint64_t hash(const Layout& l) {
    std::uint64_t h = 0xcbf29ce484222325ull;
    auto mix = [&](std::uint8_t b) { h ^= b; h *= 0x100000001b3ull; };
    for (auto b : l.walls) mix(b);
    for (bool o : l.shaft_open) mix(o ? 1 : 0);
    return h;
}

}  // namespace gorgo::labyrinth::fair
