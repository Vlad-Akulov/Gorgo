#include "rooms.h"

#include <algorithm>
#include <numeric>
#include <vector>

namespace gorgo::labyrinth::rooms {
namespace {

uint64_t next(uint64_t& s) {
    s += 0x9E3779B97F4A7C15ull;
    uint64_t z = s;
    z = (z ^ (z >> 30)) * 0xBF58476D1CE4E5B9ull;
    z = (z ^ (z >> 27)) * 0x94D049BB133111EBull;
    return z ^ (z >> 31);
}

struct Union {
    std::array<int, kRoomCount> parent;
    Union() { std::iota(parent.begin(), parent.end(), 0); }
    int find(int x) {
        while (parent[size_t(x)] != x) x = parent[size_t(x)] = parent[size_t(parent[size_t(x)])];
        return x;
    }
    bool join(int a, int b) {
        a = find(a), b = find(b);
        if (a == b) return false;
        parent[size_t(a)] = b;
        return true;
    }
};

void shuffle(std::vector<int>& v, uint64_t& rng) {
    for (size_t i = v.size(); i > 1; --i) std::swap(v[i - 1], v[size_t(next(rng) % i)]);
}

}  // namespace

Ends ends(int link) {
    constexpr int kAcross = kRooms * (kRooms - 1);
    if (link < kAcross) {  // west-east
        const int i = link % (kRooms - 1), j = link / (kRooms - 1);
        return {room_index(i, j), room_index(i + 1, j)};
    }
    const int k = link - kAcross;  // north-south
    return {k, k + kRooms};
}

Links reshuffle(const Links& now, const Links& frozen, uint64_t rng_seed) {
    uint64_t rng = rng_seed;
    Links out;
    Union u;
    std::vector<int> loose, shut;
    for (int k = 0; k < kLinks; ++k) {
        if (!frozen.get(k)) loose.push_back(k);
        else if (now.get(k)) out.set(k, true), u.join(ends(k).a, ends(k).b);
        else shut.push_back(k);
    }
    shuffle(loose, rng);
    for (int k : loose)  // a spanning web first, then about one spare hallway in five so there is more than one way
        if (u.join(ends(k).a, ends(k).b) || next(rng) % 100 < 20) out.set(k, true);
    shuffle(shut, rng);
    for (int k : shut)
        if (u.join(ends(k).a, ends(k).b)) out.set(k, true);
    return out;
}

Links initial(uint64_t match_seed, uint32_t season) {
    return reshuffle(Links{}, Links{}, match_seed * 0xD1342543DE82EF95ull + season);
}

Shape shape(uint64_t match_seed, int room) {
    uint64_t s = match_seed ^ (uint64_t(room) * 0xA0761D6478BD642Full);
    return Shape(next(s) & 3);
}

fair::Layout build(uint64_t match_seed, const std::array<bool, 4>& shaft_open, const Links& links) {
    constexpr int N = fair::kSize;
    fair::Layout l;
    l.walls.assign(size_t(N) * N, 0);
    l.shaft_open = shaft_open;
    // Opens the edge between two neighbouring cells.
    const auto join = [&](int x0, int y0, int x1, int y1) {
        const int dir = x1 > x0 ? 1 : x1 < x0 ? 3 : y1 > y0 ? 2 : 0;
        l.walls[size_t(y0 * N + x0)] |= uint8_t(1 << dir);
        l.walls[size_t(y1 * N + x1)] |= uint8_t(1 << ((dir + 2) % 4));
    };
    for (int j = 0; j < kRooms; ++j)
        for (int i = 0; i < kRooms; ++i) {
            const int cx = centre_cell(i), cy = centre_cell(j);
            const bool chamber = cx == fair::kCentre && cy == fair::kCentre;
            const int r = chamber ? fair::kChamberR : 1;
            for (int y = cy - r; y <= cy + r; ++y)
                for (int x = cx - r; x <= cx + r; ++x) {
                    if (x < cx + r) join(x, y, x + 1, y);
                    if (y < cy + r) join(x, y, x, y + 1);
                    if (x >= cx + r || y >= cy + r) continue;
                    // The post between four floor cells: the chamber keeps its four pillars, a pillared hall all of its own.
                    const int px = x - (cx - r), py = y - (cy - r);
                    const bool keep = chamber ? (px == 0 || px == 3) && (py == 0 || py == 3) : shape(match_seed, room_index(i, j)) != Shape::Clear;
                    if (!keep) l.walls[size_t(y * N + x)] |= kOpenPost;
                }
            if (chamber) continue;
            // Walls inside: the edge between two of the room's cells (given from its north-west cell) is closed again.
            const auto wall = [&](int ax, int ay, int bx, int by) {
                const int x0 = cx - 1 + ax, y0 = cy - 1 + ay, x1 = cx - 1 + bx, y1 = cy - 1 + by;
                const int dir = x1 > x0 ? 1 : x1 < x0 ? 3 : y1 > y0 ? 2 : 0;
                l.walls[size_t(y0 * N + x0)] &= uint8_t(~(1 << dir));
                l.walls[size_t(y1 * N + x1)] &= uint8_t(~(1 << ((dir + 2) % 4)));
            };
            const Shape s = shape(match_seed, room_index(i, j));
            if (s == Shape::Pinwheel) wall(0, 0, 1, 0), wall(2, 0, 2, 1), wall(2, 2, 1, 2), wall(0, 2, 0, 1);
            if (s == Shape::Galleries) wall(0, 0, 0, 1), wall(2, 0, 2, 1), wall(0, 2, 0, 1), wall(2, 2, 2, 1);
        }
    for (int k = 0; k < kLinks; ++k) {
        if (!links.get(k)) continue;
        const Ends e = ends(k);
        int x = centre_cell(e.a % kRooms), y = centre_cell(e.a / kRooms);
        const int tx = centre_cell(e.b % kRooms), ty = centre_cell(e.b / kRooms);
        while (x != tx || y != ty) {
            const int nx = x + (tx > x), ny = y + (ty > y);
            join(x, y, nx, ny);
            x = nx, y = ny;
        }
    }
    // The entrances reach into the nearest room: the two gates, then the open shafts in the corners.
    join(fair::kCentre, 0, fair::kCentre, 1);
    join(fair::kCentre, N - 1, fair::kCentre, N - 2);
    const int corner[4][4] = {{0, 0, 1, 1}, {N - 1, 0, N - 2, 1}, {N - 1, N - 1, N - 2, N - 2}, {0, N - 1, 1, N - 2}};
    for (size_t s = 0; s < 4; ++s)
        if (shaft_open[s]) {
            const auto& c = corner[s];
            join(c[0], c[1], c[2], c[1]);
            join(c[2], c[1], c[2], c[3]);
        }
    return l;
}

}  // namespace gorgo::labyrinth::rooms
