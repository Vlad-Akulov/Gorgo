// The generator behind "a fresh map every match". It follows tools/map/gen_proto0.py: a ridge with one pass across the
// middle, the two cities north of it (east and west, the port between them) and Sparta south. Each half is drawn from its
// own hashes, so it is never mirrored. Candidates are tried until one passes the fairness limits.
#include "gorgo/game/mapgen.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <functional>
#include <queue>
#include <sstream>
#include <utility>
#include <vector>

#include "gorgo/game/json.h"

namespace gorgo::game {
namespace {

constexpr int kW = 64, kH = 64;
constexpr int kTileCm = 800;
constexpr int kCandidates = 200;
// How far apart the sides may be, in percent of the larger value.
constexpr int kLimitPass = 7, kLimitArea = 10, kLimitCover = 30;

struct Model {
    const char* name;
    int radius_cm;
};
constexpr Model kModels[] = {{"cypress_flame", 135}, {"olive_mature", 45}, {"oak_small", 90}, {"oak_holm", 120},
                             {"pine_stone", 50},      {"column_ruin", 55},  {"cover_low", 110},
                             {"athenian_house", 290}, {"watch_tower", 190},
                             {"shrub_lentisk", 75}, {"shrub_broom", 75}, {"shrub_myrtle_flowering", 55}};
constexpr int kTreeModels = 5;  // the first five
constexpr int kHouseModel = 7, kTowerModel = 8;
constexpr int kShrubModel = 9, kShrubModels = 3;  // the bushes too tall to walk through
constexpr int kVillageTiles = 3;  // open ground this far round a village's tower (its houses stand within 25 m)
// Where default_maze_gates (maze_host.cpp) looks for the Labyrinth's shaft doors: kept open, with nothing else there.
constexpr int kShaftTiles[4][2] = {{14, 16}, {49, 16}, {14, 47}, {49, 47}};

struct Pt {
    int x = 0, y = 0;
};
struct Mark {
    const char* type;
    Pt at;
};
struct Prop {
    int model, x, y, yaw, scale;  // centimetres, degrees, percent
};

class Dice {
public:
    explicit Dice(uint64_t seed) : s_(seed) {}
    uint32_t next() {
        s_ += 0x9E3779B97F4A7C15ull;
        uint64_t z = s_;
        z = (z ^ (z >> 30)) * 0xBF58476D1CE4E5B9ull;
        z = (z ^ (z >> 27)) * 0x94D049BB133111EBull;
        return uint32_t((z ^ (z >> 31)) >> 32);
    }
    int range(int lo, int hi) { return lo + int(next() % uint32_t(hi - lo + 1)); }  // inclusive
    bool percent(int p) { return range(0, 99) < p; }

private:
    uint64_t s_;
};

int cell_noise(int x, int y, uint32_t salt) {  // 0..999
    uint32_t h = uint32_t(x) * 374761393u + uint32_t(y) * 668265263u + salt * 2246822519u;
    h = (h ^ (h >> 13)) * 1274126177u;
    return int(((h ^ (h >> 16)) & 0xFFFFu) % 1000u);
}

bool open_ground(char c) { return c == 'G' || c == 'F' || c == 'H'; }

struct Candidate {
    std::array<std::array<char, kW>, kH> t{}, r{};
    Pt sparta, thebes, athens, choke;
    std::vector<Mark> marks;
    std::vector<Pt> doors;
    std::vector<Pt> villages;  // a watch-tower each, with houses round it (scenery.cpp)
    std::array<int, kW> top{}, bottom{};  // the ridge's two faces, column by column
    int score = 0;
    bool ok = false;

    static bool inside(int x, int y) { return x >= 0 && y >= 0 && x < kW && y < kH; }

    // `p`, moved clear of the ridge if it falls on it or close beside it.
    Pt off_ridge(Pt p, int room) const {
        int hi = kH, lo = 0;
        for (int x = std::max(0, p.x - room); x <= std::min(kW - 1, p.x + room); ++x) hi = std::min(hi, top[size_t(x)]), lo = std::max(lo, bottom[size_t(x)]);
        if (p.y >= hi - room && p.y <= lo + room) p.y = p.y * 2 < hi + lo ? hi - room - 1 : lo + room + 1;
        return p;
    }

    void clear(Pt c, int left, int up, int right, int down) {
        for (int y = c.y - up; y <= c.y + down; ++y)
            for (int x = c.x - left; x <= c.x + right; ++x)
                if (inside(x, y)) t[size_t(y)][size_t(x)] = 'G';
    }

    void blob(Pt c, int radius_sq, char code, bool only_grass) {
        for (int y = c.y - 8; y <= c.y + 8; ++y)
            for (int x = c.x - 8; x <= c.x + 8; ++x) {
                if (!inside(x, y)) continue;
                const int d = (x - c.x) * (x - c.x) + (y - c.y) * (y - c.y) + cell_noise(x, y, uint32_t(c.x * 71 + c.y)) % 5;
                char& at = t[size_t(y)][size_t(x)];
                if (d < radius_sq && (!only_grass || at == 'G')) at = code;
            }
    }

    // Walking distance from `from` in tenths of a tile (straight 10, diagonal 14); -1 where there is no way.
    std::vector<int> distances(Pt from) const {
        std::vector<int> d(kW * kH, -1);
        using Node = std::pair<int, int>;
        std::priority_queue<Node, std::vector<Node>, std::greater<>> todo;
        todo.push({0, from.y * kW + from.x});
        while (!todo.empty()) {
            const auto [cost, i] = todo.top();
            todo.pop();
            if (d[size_t(i)] >= 0) continue;
            d[size_t(i)] = cost;
            const int x = i % kW, y = i / kW;
            for (int dy = -1; dy <= 1; ++dy)
                for (int dx = -1; dx <= 1; ++dx) {
                    const int nx = x + dx, ny = y + dy;
                    if ((dx == 0 && dy == 0) || !inside(nx, ny) || !open_ground(t[size_t(ny)][size_t(nx)]) || d[size_t(ny * kW + nx)] >= 0) continue;
                    // no squeezing between two blocked tiles that touch at a corner
                    if (dx != 0 && dy != 0 && (!open_ground(t[size_t(y)][size_t(nx)]) || !open_ground(t[size_t(ny)][size_t(x)]))) continue;
                    todo.push({cost + (dx != 0 && dy != 0 ? 14 : 10), ny * kW + nx});
                }
        }
        return d;
    }

    // Two villages, never mirrored: a northern one about as far to walk from each city, and a southern one about that
    // far from the Spartan. Picked after the map has been judged, so they change nothing but the trees under them.
    void settle(uint32_t salt) {
        const std::vector<int> from[3] = {distances(thebes), distances(athens), distances(sparta)};
        const auto room = [&](Pt p) {
            if (std::abs(p.x - 8) + std::abs(p.y - 40) < 9) return false;  // (the riddle stones)
            for (const Mark& m : marks)
                if (std::abs(m.at.x - p.x) <= kVillageTiles + 1 && std::abs(m.at.y - p.y) <= kVillageTiles + 1) return false;
            for (const Pt home : {sparta, thebes, athens})
                if (std::abs(home.x - p.x) <= 8 && std::abs(home.y - p.y) <= 7) return false;
            for (const auto& g : kShaftTiles)
                if (std::abs(g[0] - p.x) <= kVillageTiles + 1 && std::abs(g[1] - p.y) <= kVillageTiles + 1) return false;
            for (int y = p.y - kVillageTiles; y <= p.y + kVillageTiles; ++y)
                for (int x = p.x - kVillageTiles; x <= p.x + kVillageTiles; ++x)
                    if (!inside(x, y) || !open_ground(t[size_t(y)][size_t(x)]) || r[size_t(y)][size_t(x)] == 'c') return false;
            return true;
        };
        Dice dice(uint64_t(salt) * 0xD6E8FEB86659FD93ull + 11);
        // Any of the spots that are fair enough; failing that, the fairest one there is.
        const auto pick = [&](bool north, const auto& unfairness) {
            std::vector<Pt> fair;
            Pt best{-1, -1};
            int worst = 1 << 30;
            for (int y = north ? 0 : kH / 2; y < (north ? kH / 2 : kH); ++y)
                for (int x = 0; x < kW; ++x) {
                    if (!room({x, y})) continue;
                    const int u = unfairness(size_t(y * kW + x));
                    if (u <= 10) fair.push_back({x, y});
                    if (u < worst) worst = u, best = {x, y};
                }
            return fair.empty() ? best : fair[size_t(dice.range(0, int(fair.size()) - 1))];
        };
        const auto apart = [](int a, int b) { return std::abs(a - b) * 100 / std::max(1, std::max(a, b)); };
        villages.clear();
        int walk = 200;  // tenths of a tile: about 160 m
        const Pt up = pick(true, [&](size_t i) {
            const int mean = (from[0][i] + from[1][i]) / 2;
            return apart(from[0][i], from[1][i]) + (mean < 130 ? 130 - mean : mean > 260 ? mean - 260 : 0);
        });
        if (up.x >= 0) villages.push_back(up), walk = (from[0][size_t(up.y * kW + up.x)] + from[1][size_t(up.y * kW + up.x)]) / 2;
        const Pt down = pick(false, [&](size_t i) { return apart(from[2][i], walk); });
        if (down.x >= 0) villages.push_back(down);
        for (const Pt v : villages) clear(v, kVillageTiles, kVillageTiles, kVillageTiles, kVillageTiles);
    }

    void build(uint32_t salt) {
        Dice dice(uint64_t(salt) * 0xBF58476D1CE4E5B9ull + 1);
        const uint32_t north = salt * 4 + 1, south = salt * 4 + 2;
        // The ridge wanders: its middle and thickness are set every 16 columns and run straight between; each column
        // then has its own northern and southern face.
        std::array<int, 5> mid{}, half_width{};
        for (size_t i = 0; i < mid.size(); ++i) mid[i] = dice.range(27, 36), half_width[i] = dice.range(3, 6);
        for (int x = 0; x < kW; ++x) {
            const size_t i = size_t(x / 16);
            const int f = x % 16, m = (mid[i] * (16 - f) + mid[i + 1] * f) / 16, h = (half_width[i] * (16 - f) + half_width[i + 1] * f) / 16;
            top[size_t(x)] = m - h - cell_noise(x / 2, 5, north) % 3 + 1;
            bottom[size_t(x)] = m + h + cell_noise(x / 2, 9, south) % 3 - 1;
        }
        const int side = dice.percent(50) ? 1 : -1;  // which of the two cities is east
        choke.x = 32 + dice.range(-9, 9);
        choke.y = (top[size_t(choke.x)] + bottom[size_t(choke.x)]) / 2;
        // The starts are set out from the pass, so that all three have about as far to walk to it.
        sparta = {choke.x + dice.range(-9, 9), std::clamp(choke.y + dice.range(22, 26), 52, 57)};
        const auto city = [&](int to) { return Pt{std::clamp(choke.x + to * dice.range(13, 17), 8, 55), std::clamp(choke.y - dice.range(21, 25), 6, 11)}; };
        thebes = city(side);
        athens = city(-side);
        const Pt port{32 + dice.range(-4, 4), 3};

        // Sea round the edge, and forest in patches.
        for (int y = 0; y < kH; ++y)
            for (int x = 0; x < kW; ++x) {
                const uint32_t s = y < kH / 2 ? north : south;
                const int edge = 2 + cell_noise(x / 2, y / 2, s) % 3;
                char c = 'G';
                if (x < edge || x >= kW - edge) c = 'W';
                else if (cell_noise(x / 3, y / 3, s + 9) > 760 && y > 8 && y < kH - 9) c = 'F';
                t[size_t(y)][size_t(x)] = c;
                r[size_t(y)][size_t(x)] = y < kH / 2 ? 'a' : 'b';
            }
        // Lakes and hills, drawn separately for each half. (One roll a statement: a seed must give one map whatever
        // compiler built the game, and the order of a call's arguments is the compiler's choice.)
        for (int half = 0; half < 2; ++half) {
            const auto row = [half](int u) { return half == 0 ? u : kH - 1 - u; };  // u counts in from the map's edge
            for (int i = dice.range(1, 2); i > 0; --i) {
                const int size = dice.range(10, 26), x = dice.range(8, 55), y = row(dice.range(13, 19));
                blob({x, y}, size, 'W', false);
            }
            for (int i = dice.range(2, 5); i > 0; --i) {
                const int size = dice.range(5, 12), x = dice.range(6, 57), y = row(dice.range(8, 22));
                blob({x, y}, size, 'H', true);
            }
        }
        // The northern coast, so the Merchants' ships have open water to sail.
        for (int x = 0; x < kW; ++x) t[0][size_t(x)] = 'W';
        // A wood with a sanctuary in each half.
        std::array<Pt, 2> sanct;
        for (int half = 0; half < 2; ++half) {
            const Pt c{dice.percent(50) ? dice.range(8, 18) : dice.range(45, 55), half == 0 ? dice.range(15, 20) : dice.range(43, 48)};
            sanct[size_t(half)] = c;
            for (int y = c.y - 5; y <= c.y + 5; ++y)
                for (int x = c.x - 6; x <= c.x + 6; ++x) {
                    if (!inside(x, y) || t[size_t(y)][size_t(x)] == 'W') continue;
                    r[size_t(y)][size_t(x)] = half == 0 ? 'd' : 'e';
                    if (cell_noise(x, y, salt * 4 + 3) > 450) t[size_t(y)][size_t(x)] = 'F';
                }
        }
        // The ridge, and the one pass through it.
        int highest = kH, lowest = 0;
        for (int x = 0; x < kW; ++x) {
            for (int y = top[size_t(x)]; y <= bottom[size_t(x)]; ++y)
                if (t[size_t(y)][size_t(x)] != 'W') t[size_t(y)][size_t(x)] = 'M';
        }
        for (int x = choke.x - 12; x <= choke.x + 12; ++x)
            if (x >= 0 && x < kW) highest = std::min(highest, top[size_t(x)]), lowest = std::max(lowest, bottom[size_t(x)]);
        const int lean_n = dice.range(-5, 5), lean_s = dice.range(-5, 5), wide_n = dice.range(2, 3), wide_s = dice.range(2, 3);
        for (int y = highest - 2; y <= lowest + 2; ++y) {
            const int d = y - choke.y, base = d < 0 ? wide_n : wide_s;
            const int cx = choke.x + (d < 0 ? lean_n : lean_s) * d / 11;
            const int hw = d == 0 ? base : base + std::abs(d) / 4 + (cell_noise(y, 3, salt) > 700 ? 1 : 0);
            for (int x = cx - hw; x < cx + hw; ++x)
                if (x >= 2 && x < kW - 2) t[size_t(y)][size_t(x)] = 'G';
        }
        for (int y = highest; y <= lowest; ++y)
            for (int x = choke.x - 12; x <= choke.x + 12; ++x)
                if (inside(x, y) && t[size_t(y)][size_t(x)] != 'W') r[size_t(y)][size_t(x)] = 'c';
        clear(choke, 1, 0, 1, 0);

        for (const Pt home : {sparta, thebes, athens}) clear(home, 6, 4, 6, 4);
        marks.clear();
        marks.push_back({"chokepoint", choke});
        clear(port, 2, 1, 2, 2);
        marks.push_back({"port", port});
        // The harbour bay comes right up to the dock (after the clearings, which would fill it in).
        for (int x = port.x - 5; x <= port.x + 5; ++x) t[1][size_t(x)] = 'W';
        for (int x = port.x - 3; x <= port.x + 3; ++x) t[size_t(port.y - 1)][size_t(x)] = 'W';
        for (Pt s : sanct) {
            s = off_ridge(s, 2);
            clear(s, 1, 1, 1, 1);
            marks.push_back({"sanctuary", s});
        }
        // The two Labyrinth doors: one on each side of the ridge, on opposite flanks, open to the south (where the
        // strategy camera looks from).
        const bool west_north = dice.percent(50);
        const int door_north = west_north ? dice.range(7, 11) : dice.range(52, 56), door_south = west_north ? dice.range(52, 56) : dice.range(7, 11);
        int above = kH, below = 0;
        for (int i = -2; i <= 2; ++i) above = std::min(above, top[size_t(door_north + i)]), below = std::max(below, bottom[size_t(door_south + i)]);
        doors = {{door_north, above - 5}, {door_south, below + 3}};
        for (const Pt d : doors) {
            clear(d, 2, 1, 2, 3);
            marks.push_back({"labyrinth_door", d});
        }
        for (const auto& g : kShaftTiles) clear({g[0], g[1]}, 1, 1, 1, 3);
        const auto at_a_shaft = [](Pt p) {
            return std::any_of(std::begin(kShaftTiles), std::end(kShaftTiles), [&](const int* g) { return std::abs(p.x - g[0]) < 4 && std::abs(p.y - g[1]) < 4; });
        };
        // Trade posts, beacons and shrines, each about where the fixed map keeps them.
        const auto site = [&](const char* type, int x, int y) {
            Pt p;
            for (int tries = 0; tries < 20; ++tries) {  // apart from the doors and from each other
                p = off_ridge({x + dice.range(-3, 3), y + dice.range(-2, 2)}, 2);
                if (at_a_shaft(p)) p.x += p.x < kW / 2 ? 5 : -5;
                if (std::none_of(marks.begin(), marks.end(), [&](const Mark& m) { return std::abs(m.at.x - p.x) < 3 && std::abs(m.at.y - p.y) < 3; })) break;
            }
            clear(p, 1, 1, 1, 1);
            marks.push_back({type, p});
        };
        site("trade_post", 19, 20), site("trade_post", 45, 22), site("trade_post", 15, 43), site("trade_post", 49, 42);
        site("beacon", 9, 23), site("beacon", 54, 40), site("beacon", 32, 45), site("beacon", 32, 18);
        site("shrine", 22, 51), site("shrine", 42, 51), site("shrine", 32, 40);
        // Bronze: four on each side of the ridge. Thebes' stand round the village, each its own way from the middle (the
        // sim draws any farther out back to it, where they would heap up); the Spartan's last is up by the pass.
        const auto mine = [&](Pt home, int down, int reach_x, int lo, int hi) {
            for (int tries = 0; tries < 80; ++tries) {
                const Pt p{home.x + dice.range(-reach_x, reach_x), home.y + down * dice.range(lo, hi)};
                if (p.x < 7 || p.x > kW - 8 || p.y < 4 || p.y > kH - 5 || off_ridge(p, 2).y != p.y) continue;
                const bool crowded = std::any_of(marks.begin(), marks.end(), [&](const Mark& m) { return std::abs(m.at.x - p.x) + std::abs(m.at.y - p.y) < 6; });
                if (crowded || at_a_shaft(p) || std::abs(p.x - home.x) + std::abs(p.y - home.y) < 7) continue;
                clear(p, 1, 1, 1, 1);
                marks.push_back({"bronze_mine", p});
                return;
            }
        };
        const std::size_t before = marks.size();
        for (const Pt off : {Pt{-3, 0}, Pt{3, 0}, Pt{2, -2}, Pt{-2, -2}}) {
            const Pt p{thebes.x + off.x, thebes.y + off.y};
            clear(p, 1, 1, 1, 1);
            marks.push_back({"bronze_mine", p});
        }
        for (int i = 0; i < 3; ++i) mine(sparta, -1, 13, -3, 9);
        mine(sparta, -1, 8, 13, 16);
        const bool all_mines = marks.size() == before + 8;
        for (const Pt home : {sparta, thebes, athens}) clear(home, 3, 2, 3, 2);

        // Nothing open may be cut off: what cannot be walked to becomes water, or rock on the ridge.
        const std::vector<int> from_sparta = distances(sparta);
        for (int y = 0; y < kH; ++y)
            for (int x = 0; x < kW; ++x)
                if (open_ground(t[size_t(y)][size_t(x)]) && from_sparta[size_t(y * kW + x)] < 0)
                    t[size_t(y)][size_t(x)] = y >= top[size_t(x)] && y <= bottom[size_t(x)] ? 'M' : 'W';

        // Fairness.
        const auto at = [](const std::vector<int>& d, Pt p) { return d[size_t(p.y * kW + p.x)]; };
        bool reach = all_mines && at(from_sparta, thebes) >= 0 && at(from_sparta, athens) >= 0;
        for (const Mark& m : marks) reach = reach && at(from_sparta, m.at) >= 0;
        for (const auto& g : kShaftTiles) reach = reach && at(from_sparta, {g[0], g[1]}) >= 0;
        const std::vector<int> from_choke = distances(choke);
        const auto apart = [](int a, int b) { return std::abs(a - b) * 100 / std::max(1, std::max(a, b)); };
        const int ds = at(from_choke, sparta), dt = at(from_choke, thebes), da = at(from_choke, athens);
        int area[2] = {0, 0}, cover[2] = {0, 0};
        for (int y = 0; y < kH; ++y)
            for (int x = 0; x < kW; ++x) {
                area[y / (kH / 2)] += open_ground(t[size_t(y)][size_t(x)]) ? 1 : 0;
                cover[y / (kH / 2)] += t[size_t(y)][size_t(x)] == 'F' ? 1 : 0;
            }
        const int pass = std::max(apart(ds, dt), apart(dt, da)), ground = apart(area[0], area[1]), trees = apart(cover[0], cover[1]);
        // The pass is the only way over: with its ground shut, the cities cannot be reached.
        Candidate shut = *this;
        for (int y = 0; y < kH; ++y)
            for (int x = 0; x < kW; ++x)
                if (r[size_t(y)][size_t(x)] == 'c') shut.t[size_t(y)][size_t(x)] = 'M';
        reach = reach && at(shut.distances(sparta), thebes) < 0;
        ok = reach && ds > 0 && pass <= kLimitPass && apart(ds, da) <= kLimitPass && ground <= kLimitArea && trees <= kLimitCover;
        score = (reach ? 0 : 100000) + pass * 30 / kLimitPass + ground * 10 / kLimitArea + trees * 10 / kLimitCover;
    }
};

Candidate choose(uint32_t seed) {
    Candidate best;  // used only if none passes
    for (int i = 0; i < kCandidates; ++i) {
        Candidate c;
        c.build(seed * 64u + uint32_t(i));
        if (c.ok) return c.settle(seed), c;
        if (i == 0 || c.score < best.score) best = std::move(c);
    }
    best.settle(seed);
    return best;
}

// The trees, columns and cover, placed by the client's old rules: off the middle of a tile, clear of the sites, and not
// so near each other that a walker is pocketed.
std::vector<Prop> place_props(const Candidate& c, uint32_t seed) {
    std::vector<Prop> out;
    Dice dice(uint64_t(seed) * 0x94D049BB133111EBull + 7);
    const auto centre = [](Pt p) { return Pt{p.x * kTileCm + kTileCm / 2, p.y * kTileCm + kTileCm / 2}; };
    const auto near = [](int x, int y, Pt q, int reach) {
        const long long dx = x - q.x, dy = y - q.y;
        return dx * dx + dy * dy < static_cast<long long>(reach) * reach;
    };
    const auto radius = [](const Prop& p) { return kModels[p.model].radius_cm * p.scale / 100; };
    const auto plant = [&](int model, int x, int y, int scale) {
        Prop p{model, x, y, dice.range(0, 359), scale};
        const int r = radius(p), tx = x / kTileCm, ty = y / kTileCm;
        const Pt mid = centre({tx, ty});
        if (near(p.x, p.y, mid, r + 100)) p.x = mid.x + (p.x < mid.x ? -1 : 1) * (r + 110);
        for (const Mark& m : c.marks)
            if (near(p.x, p.y, centre(m.at), r + (m.type[0] == 'l' ? 1400 : std::string(m.type) == "port" ? 2600 : 700))) return;
        for (const Pt home : {c.sparta, c.thebes, c.athens})
            if (near(p.x, p.y, centre(home), r + 3000)) return;
        for (const auto& g : kShaftTiles)
            if (near(p.x, p.y, centre({g[0], g[1]}), r + 1400)) return;
        for (const Pt v : c.villages)  // the cook-fire that shows someone is home stays in sight (scenery.gd)
            if (near(p.x, p.y, {centre(v).x + 700, centre(v).y + 300}, r + 300)) return;
        for (const Prop& o : out)
            if (near(p.x, p.y, {o.x, o.y}, r + radius(o) + 170)) return;  // a Brute is 1.6 m across
        out.push_back(p);
    };
    // The villages: a tower in the middle and five houses round it, none on the middle of a tile, where paths run.
    for (const Pt v : c.villages) {
        const Pt at = centre(v);
        out.push_back({kTowerModel, at.x, at.y, dice.range(0, 359), 100});
        for (int k = 0; k < 5; ++k) {
            const double a = k * 1.2566 + dice.range(0, 30) / 100.0, far = 2200.0 * dice.range(80, 115) / 100.0;
            Pt p{at.x + int(std::cos(a) * far), at.y + int(std::sin(a) * far)};
            const Pt mid = centre({p.x / kTileCm, p.y / kTileCm});
            const int keep = kModels[kHouseModel].radius_cm + 100;
            if (near(p.x, p.y, mid, keep)) p.x = mid.x + (p.x < mid.x ? -1 : 1) * (keep + 10);
            out.push_back({kHouseModel, p.x, p.y, int(360.0 - a * 57.296 + 360.0) % 360, 100});
        }
    }
    // Ruins and cover at the pass and the sanctuaries.
    for (const Mark& m : c.marks) {
        const Pt at = centre(m.at);
        const std::string type = m.type;
        if (type == "sanctuary") {
            for (const Pt o : {Pt{460, 200}, Pt{-200, 460}, Pt{-460, -200}, Pt{200, -460}}) out.push_back({5, at.x + o.x, at.y + o.y, 0, 100});
        } else if (type == "chokepoint") {
            for (const int s : {-1, 1}) {
                out.push_back({5, at.x + s * 900, at.y - 200, 0, 100});
                out.push_back({5, at.x + s * 900, at.y + 200, 0, 100});
                out.push_back({6, at.x + s * 400, at.y + 400, s > 0 ? 17 : 343, 100});
                out.push_back({6, at.x + s * 400, at.y - 400, s > 0 ? 343 : 17, 100});
            }
        }
    }
    // A column that the ground did not leave room for is not placed.
    out.erase(std::remove_if(out.begin(), out.end(), [&](const Prop& p) { return !open_ground(c.t[size_t(p.y / kTileCm)][size_t(p.x / kTileCm)]); }), out.end());
    for (int ty = 0; ty < kH; ++ty)
        for (int tx = 0; tx < kW; ++tx) {
            const char code = c.t[size_t(ty)][size_t(tx)];
            const int count = code == 'F' ? dice.range(2, 3) : (code == 'G' || code == 'H') && dice.percent(3) ? 1 : 0;
            for (int i = 0; i < count; ++i) {
                const int size = dice.range(80, 130), y = ty * kTileCm + dice.range(0, kTileCm - 1), x = tx * kTileCm + dice.range(0, kTileCm - 1);
                plant(dice.range(0, kTreeModels - 1), x, y, size);
            }
        }
    for (int ty = 0; ty < kH; ++ty)
        for (int tx = 0; tx < kW; ++tx) {
            const char code = c.t[size_t(ty)][size_t(tx)];
            if ((code != 'G' && code != 'H') || !dice.percent(12)) continue;
            const int size = dice.range(90, 150), y = ty * kTileCm + dice.range(0, kTileCm - 1), x = tx * kTileCm + dice.range(0, kTileCm - 1);
            plant(kShrubModel + dice.range(0, kShrubModels - 1), x, y, size);
        }
    return out;
}

}  // namespace

float solid_model_radius(const std::string& model) {
    for (const Model& m : kModels)
        if (model == m.name) return float(m.radius_cm) / 100.0f;
    return 0.0f;
}

std::string generate_map_json(uint32_t seed) {
    const Candidate c = choose(seed);
    std::ostringstream o;
    o << "{\"format\":1,\"name\":\"Fresh map " << seed << "\",\"seed\":" << seed << ",\"tile_size_m\":" << kTileCm / 100
      << ",\"width\":" << kW << ",\"height\":" << kH;
    const auto rows = [&](const char* key, const std::array<std::array<char, kW>, kH>& grid) {
        o << ",\n\"" << key << "\":[";
        for (int y = 0; y < kH; ++y) o << (y ? ",\n\"" : "\n\"") << std::string(grid[size_t(y)].begin(), grid[size_t(y)].end()) << '"';
        o << ']';
    };
    rows("terrain", c.t);
    rows("regions", c.r);
    o << R"(,
"legend":{"G":{"name":"grass","walkable":true,"cover":0},"F":{"name":"forest","walkable":true,"cover":1},"H":{"name":"hill","walkable":true,"cover":0},"M":{"name":"mountain","walkable":false},"W":{"name":"water","walkable":false}},
"region_info":{"a":{"name":"Northern Fields","kind":"wild"},"b":{"name":"Southern Plain","kind":"wild"},"c":{"name":"The Gate","kind":"contested"},"d":{"name":"Northern Wood","kind":"wild"},"e":{"name":"Southern Wood","kind":"wild"}})";
    o << ",\n\"starts\":{\"sparta\":[" << c.sparta.x << ',' << c.sparta.y << "],\"thebes\":[" << c.thebes.x << ',' << c.thebes.y << "],\"athens\":["
      << c.athens.x << ',' << c.athens.y << "]},\n\"features\":[";
    bool first = true;
    for (const Mark& m : c.marks) {
        o << (first ? "\n" : ",\n") << "{\"type\":\"" << m.type << "\",\"x\":" << m.at.x << ",\"y\":" << m.at.y << ",\"region\":\""
          << c.r[size_t(m.at.y)][size_t(m.at.x)] << "\"}";
        first = false;
    }
    o << "],\n\"props\":[";
    first = true;
    for (const Prop& p : place_props(c, seed)) {
        o << (first ? "\n" : ",\n") << "[\"" << kModels[p.model].name << "\"," << p.x << ',' << p.y << ',' << p.yaw << ',' << p.scale << ']';
        first = false;
    }
    o << "]}\n";
    return o.str();
}

std::optional<GameMap> parse_generated_map(const std::string& document, std::string* error) {
    auto map = GameMap::parse_text(document, error);
    if (!map) return map;
    const auto doc = Json::parse(document);
    const Json* list = doc ? doc->find("props") : nullptr;
    if (!list || !list->as_array()) return map;
    for (const Json& row : *list->as_array()) {
        const auto* p = row.as_array();
        if (!p || p->size() != 5 || !(*p)[0].as_string() || !(*p)[1].as_number() || !(*p)[2].as_number() || !(*p)[4].as_number()) continue;
        const float scale = float(*(*p)[4].as_number()) / 100.0f;
        const std::string& model = *(*p)[0].as_string();
        const Vec2 at{float(*(*p)[1].as_number()) / 100.0f, float(*(*p)[2].as_number()) / 100.0f};
        const float yaw = (*p)[3].as_number() ? float(*(*p)[3].as_number()) * 3.14159265f / 180.0f : 0.0f;
        map->add_prop(model, at, yaw, scale);
        if (model == "athenian_house" || model == "watch_tower") map->add_landmark({model, at});
    }
    return map;
}

std::optional<GameMap> generate_map(uint32_t seed) { return parse_generated_map(generate_map_json(seed)); }

std::string write_generated_map(const std::string& maps_dir, uint32_t seed) {
    namespace fs = std::filesystem;
    const std::string name = "generated/fresh-" + std::to_string(seed);
    std::error_code ec;
    const fs::path dir = fs::path(maps_dir) / "generated", file = fs::path(maps_dir) / (name + ".json");
    fs::create_directories(dir, ec);
    for (const auto& old : fs::directory_iterator(dir, ec))
        if (old.path() != file && old.path().filename().string().rfind("fresh-", 0) == 0) fs::remove(old.path(), ec);
    const std::string document = generate_map_json(seed);
    // Two bridges on one computer write the same map: each writes aside and moves it into place whole.
    const fs::path aside = fs::path(file.string() + "." + std::to_string(std::rand()) + ".tmp");
    {
        std::ofstream out(aside, std::ios::binary);
        out << document;
        if (!out) return {};
    }
    fs::rename(aside, file, ec);
    if (ec) fs::remove(aside, ec);
    return fs::exists(file) ? name : std::string();
}

}  // namespace gorgo::game
