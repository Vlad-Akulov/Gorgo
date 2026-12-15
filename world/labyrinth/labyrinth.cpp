#include "labyrinth.h"

#include <cstddef>

namespace gorgo::labyrinth {

std::uint64_t splitmix64(std::uint64_t& state) {
    state += 0x9E3779B97F4A7C15ULL;
    std::uint64_t z = state;
    z = (z ^ (z >> 30)) * 0xBF58476D1CE4E5B9ULL;
    z = (z ^ (z >> 27)) * 0x94D049BB133111EBULL;
    return z ^ (z >> 31);
}

namespace {

// Uniform in [0, n) via rejection (no modulo bias, integer only).
std::uint32_t below(std::uint64_t& st, std::uint32_t n) {
    const std::uint64_t limit = (~0ULL) - ((~0ULL) % n) - 1;  // largest accepted value
    for (;;) {
        const std::uint64_t r = splitmix64(st);
        if (r <= limit) return static_cast<std::uint32_t>(r % n);
    }
}

}  // namespace

Labyrinth generate(std::uint64_t match_seed, std::uint32_t season, int size) {
    Labyrinth l;
    if (size < 21 || (size % 2) == 0) return l;
    l.size = size;
    const int n = size;
    l.floor.assign(static_cast<std::size_t>(n) * n, 0);
    auto at = [&](int x, int y) -> std::uint8_t& { return l.floor[static_cast<std::size_t>(y) * n + x]; };

    std::uint64_t st = match_seed ^ 0xA5A5A5A5DEADBEEFULL;
    (void)splitmix64(st);
    st ^= static_cast<std::uint64_t>(season) * 0xD6E8FEB86659FD93ULL + 0x1234567ULL;
    (void)splitmix64(st);

    // Perfect maze on odd-coordinate nodes, iterative randomized DFS.
    const int nodes = (n - 1) / 2;
    std::vector<Cell> stack;
    stack.reserve(static_cast<std::size_t>(nodes) * nodes);
    const int sx = 1 + 2 * static_cast<int>(below(st, static_cast<std::uint32_t>(nodes)));
    const int sy = 1 + 2 * static_cast<int>(below(st, static_cast<std::uint32_t>(nodes)));
    at(sx, sy) = 1;
    stack.push_back({sx, sy});
    static const int dx[4] = {0, 1, 0, -1};
    static const int dy[4] = {-1, 0, 1, 0};
    while (!stack.empty()) {
        const Cell c = stack.back();
        int opts[4];
        int k = 0;
        for (int d = 0; d < 4; ++d) {
            const int nx = c.x + 2 * dx[d], ny = c.y + 2 * dy[d];
            if (nx >= 1 && ny >= 1 && nx < n - 1 && ny < n - 1 && !at(nx, ny)) opts[k++] = d;
        }
        if (k == 0) {
            stack.pop_back();
            continue;
        }
        const int d = opts[below(st, static_cast<std::uint32_t>(k))];
        at(c.x + dx[d], c.y + dy[d]) = 1;
        at(c.x + 2 * dx[d], c.y + 2 * dy[d]) = 1;
        stack.push_back({c.x + 2 * dx[d], c.y + 2 * dy[d]});
    }

    // Goal chamber 5x5 at the centre.
    const int mid = n / 2;
    l.centre = {mid, mid};
    l.chamber_x0 = mid - 2;
    l.chamber_y0 = mid - 2;
    l.chamber_x1 = mid + 2;
    l.chamber_y1 = mid + 2;
    for (int y = l.chamber_y0; y <= l.chamber_y1; ++y)
        for (int x = l.chamber_x0; x <= l.chamber_x1; ++x) at(x, y) = 1;

    // Gates: 12 cells north / south of centre (48 m, as in map.json; scaled 3/5 of the half-size for other sizes), plus a stub
    // corridor cell that joins them to the maze. Each stub is stepped toward the
    // centre until it touches floor; since every odd node is floor this ends fast.
    const int goff = mid * 3 / 5;  // 12 for 41
    l.gate_n = {mid, mid - goff};
    l.gate_s = {mid, mid + goff};
    for (const Cell g : {l.gate_n, l.gate_s}) {
        const int step = g.y < mid ? 1 : -1;
        int y = g.y;
        at(g.x, y) = 1;
        while (!(at(g.x - 1, y) || at(g.x + 1, y) || at(g.x, y + step))) {
            y += step;
            at(g.x, y) = 1;
        }
        // Guarantee a link: ensure the next cell toward centre is floor too.
        if (!(at(g.x - 1, y) || at(g.x + 1, y))) at(g.x, y + step) = 1;
    }

    // Braiding: knock out interior walls that separate two floor cells.
    std::vector<Cell> cand;
    for (int y = 1; y < n - 1; ++y)
        for (int x = 1; x < n - 1; ++x) {
            if (at(x, y)) continue;
            const bool h = at(x - 1, y) && at(x + 1, y);
            const bool v = at(x, y - 1) && at(x, y + 1);
            if (h != v) cand.push_back({x, y});  // exactly one axis open: a true wall between rooms
        }
    for (std::size_t i = cand.size(); i > 1; --i) {
        const std::size_t j = below(st, static_cast<std::uint32_t>(i));
        const Cell t = cand[i - 1];
        cand[i - 1] = cand[j];
        cand[j] = t;
    }
    const int want = n / 2 + static_cast<int>(below(st, 8));  // 20..27 loops for 41
    for (const Cell c : cand) {
        if (l.loops_added >= want) break;
        at(c.x, c.y) = 1;
        ++l.loops_added;
    }

    // Shaft candidates: a random odd node in an 8x8 window at each corner.
    const int win = 4;  // nodes per window side -> cells 1..7
    const int hi = nodes - win;
    const int corner_x[4] = {0, hi, hi, 0};
    const int corner_y[4] = {0, 0, hi, hi};
    for (int i = 0; i < 4; ++i) {
        const int ox = corner_x[i] + static_cast<int>(below(st, win));
        const int oy = corner_y[i] + static_cast<int>(below(st, win));
        l.shafts[static_cast<std::size_t>(i)] = {1 + 2 * ox, 1 + 2 * oy};
    }
    return l;
}

std::uint64_t hash(const Labyrinth& l) {
    std::uint64_t h = 0xCBF29CE484222325ULL;
    auto mix = [&](std::uint64_t v) {
        for (int i = 0; i < 4; ++i) {
            h ^= (v >> (8 * i)) & 0xFF;
            h *= 0x100000001B3ULL;
        }
    };
    mix(static_cast<std::uint32_t>(l.size));
    for (std::uint8_t b : l.floor) {
        h ^= b;
        h *= 0x100000001B3ULL;
    }
    for (const Cell c : {l.gate_n, l.gate_s, l.centre}) {
        mix(static_cast<std::uint32_t>(c.x));
        mix(static_cast<std::uint32_t>(c.y));
    }
    for (const Cell c : l.shafts) {
        mix(static_cast<std::uint32_t>(c.x));
        mix(static_cast<std::uint32_t>(c.y));
    }
    return h;
}

int reachable_count(const Labyrinth& l, Cell from) {
    if (!l.is_floor(from.x, from.y)) return 0;
    std::vector<std::uint8_t> seen(l.floor.size(), 0);
    std::vector<Cell> q;
    q.push_back(from);
    seen[static_cast<std::size_t>(from.y) * l.size + from.x] = 1;
    int count = 0;
    for (std::size_t i = 0; i < q.size(); ++i) {
        const Cell c = q[i];
        ++count;
        const int dx[4] = {0, 1, 0, -1};
        const int dy[4] = {-1, 0, 1, 0};
        for (int d = 0; d < 4; ++d) {
            const int nx = c.x + dx[d], ny = c.y + dy[d];
            if (!l.is_floor(nx, ny)) continue;
            auto& s = seen[static_cast<std::size_t>(ny) * l.size + nx];
            if (s) continue;
            s = 1;
            q.push_back({nx, ny});
        }
    }
    return count;
}

int floor_count(const Labyrinth& l) {
    int c = 0;
    for (std::uint8_t b : l.floor) c += b ? 1 : 0;
    return c;
}

}  // namespace gorgo::labyrinth
