#!/usr/bin/env python3
"""Generates maps/proto0.json: the 64x64 map for prototype 0 (Sparta shooter vs Thebes RTS).

Usage: gen_proto0.py [out.json] [--seed N] [--candidates N] [--jobs N]

Format: docs/prototype.md, section "The map". One grid shared by every faction;
regions are labels on it. Thebes holds the north, Sparta the south, and the only
land route between them is one pass through a mountain ridge across the middle.

The map is NOT mirrored. Each half (lake, forests, the wood and its sanctuary, mine
sites, the shape of the ridge's two faces and the lean of the pass) is generated
from the seed with its own hashes, so the halves differ. Fairness comes from search,
as in gen_crete.py: candidates for seeds seed..seed+N-1 are scored, the best one that
passes the hard rules and the balance limits is written. Integer hashing only, so
output is reproducible.
"""
import json
import math
import multiprocessing
import os
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from map_fairness import dijkstra_flat, pad_grid  # noqa: E402

W = H = 64
SEED = 1
HALF = H // 2
STARTS = {"thebes": (32, 6), "sparta": (32, 57)}
CHOKE = (32, 31)
# balance limits (fractions of the larger value)
LIM_CHOKE, LIM_AREA, LIM_COVER = 0.12, 0.10, 0.20
MINE_RANGE = 20


def noise(x, y, s):
    h = (x * 374761393 + y * 668265263 + s * 2246822519) & 0xFFFFFFFF
    h = ((h ^ (h >> 13)) * 1274126177) & 0xFFFFFFFF
    return ((h ^ (h >> 16)) & 0xFFFF) / 65535.0


def rnd(seed, tag, lo, hi):
    """Integer in [lo, hi] from (seed, tag)."""
    return lo + int(noise(tag, tag * 31 + 7, seed + 77) * (hi - lo + 1) * 0.9999)


class Cand:
    """One candidate map for one seed. Half 0 is Thebes (north), half 1 is Sparta (south)."""

    def __init__(self, seed):
        self.seed = seed
        self.t = [["G"] * W for _ in range(H)]
        self.r = [["a"] * W for _ in range(H)]
        self.mines = []        # (x, y, region)
        self.sanct = []        # (x, y, region)
        self.ok = True
        self.build()

    def y_of(self, half, u):
        """Row for depth u from the map edge of the half (0 = outer edge)."""
        return u if half == 0 else H - 1 - u

    def build(self):
        S, t, r = self.seed, self.t, self.r
        # per-half salts; every parameter below is drawn per half, never copied between halves
        salt = [S * 4 + 1, S * 4 + 2]
        for half in (0, 1):
            s = salt[half]
            lo, hi = (0, HALF - 1) if half == 0 else (HALF, H - 1)
            thr = 0.66 + 0.10 * noise(1, 1, s)             # forest threshold
            fsc = 2 + int(noise(2, 2, s) * 2.99)            # forest patch scale 2..4
            ox, oy = rnd(s, 3, 0, 40), rnd(s, 4, 0, 40)
            # lake: Thebes keeps a lake near the north-west (covers 10,12); Sparta's sits on a random side
            if half == 0:
                lc = (12 + rnd(s, 5, -1, 1), 14 + rnd(s, 6, -1, 1))
                lr2 = rnd(s, 7, 18, 28)
            else:
                lc = (rnd(s, 5, 9, 17) if noise(8, 8, s) < 0.5 else rnd(s, 5, 46, 54), rnd(s, 6, 11, 21))
                lr2 = rnd(s, 7, 14, 26)
            lake_sq = lambda x, u: (x - lc[0]) ** 2 + ((u - lc[1]) * (1.0 + 0.5 * (half == 1) * noise(9, 9, s))) ** 2 < lr2
            # wood box: where region d/e lies
            east = (half == 0) or noise(10, 10, s) < 0.5
            bx0 = rnd(s, 11, 44, 47) if east else rnd(s, 11, 4, 7)
            bw = rnd(s, 12, 11, 14)
            bu0, bu1 = rnd(s, 13, 8, 11), rnd(s, 14, 22, 25)
            for y in range(lo, hi + 1):
                u = y if half == 0 else H - 1 - y
                for x in range(W):
                    edge = 2 + int(noise(x // 2, y // 2, s) * 3)
                    if x < edge or x >= W - edge:
                        t[y][x] = "W"
                    elif lake_sq(x, u):
                        t[y][x] = "W"
                    elif noise((x + ox) // fsc, (y + oy) // fsc, s + 1) > thr and u > 8:
                        t[y][x] = "F"
            # wood region and its extra trees
            reg = "d" if half == 0 else "e"
            for u in range(bu0, bu1):
                y = self.y_of(half, u)
                for x in range(bx0, min(W - 1, bx0 + bw)):
                    if t[y][x] in "GF":
                        r[y][x] = reg
                        if noise(x, y, s + 2) > 0.45 + 0.1 * noise(15, 15, s):
                            t[y][x] = "F"
            # start clearing, own size per half
            sx, sy = STARTS["thebes" if half == 0 else "sparta"]
            cw, ch = rnd(s, 16, 4, 6), rnd(s, 17, 3, 5)
            for y in range(sy - ch, sy + ch + 1):
                for x in range(sx - cw, sx + cw + 1):
                    if 0 <= y < H:
                        t[y][x] = "G"
            home = "a" if half == 0 else "b"
            # mines: three near the start, one forward by the pass
            placed = []
            for k in range(3):
                for tr in range(60):
                    mx = 32 + rnd(s, 100 + k * 60 + tr, -14, 14)
                    mu = abs(sy - self.y_of(half, 0)) + rnd(s, 400 + k * 60 + tr, -4, 9) + (3 if abs(mx - 32) < 4 else 0)
                    my = self.y_of(half, mu)
                    if not (8 <= mx <= 55 and 4 <= my <= 59) or t[my][mx] == "W":
                        continue
                    if abs(my - sy) + abs(mx - sx) < 6 or any(abs(mx - px) + abs(my - py) < 8 for px, py in placed):
                        continue
                    placed.append((mx, my))
                    break
                else:
                    self.ok = False
            fx = 32 + rnd(s, 800, -8, 8)
            fy = self.y_of(half, rnd(s, 801, 21, 23) if half == 0 else rnd(s, 801, 21, 23))
            placed.append((fx, fy))
            for (mx, my) in placed:
                for dy in (-1, 0, 1):
                    for dx in (-1, 0, 1):
                        t[my + dy][mx + dx] = "G"
                self.mines.append((mx, my, home))
            # sanctuary inside the wood box
            for tr in range(60):
                ax = bx0 + 2 + rnd(s, 900 + tr, 0, max(0, bw - 5))
                ay = self.y_of(half, rnd(s, 1000 + tr, bu0 + 2, bu1 - 3))
                if t[ay][ax] != "W" and all(t[ay + d][ax + e] != "W" for d in (-1, 0, 1) for e in (-1, 0, 1)):
                    for d in (-1, 0, 1):
                        for e in (-1, 0, 1):
                            t[ay + d][ax + e] = "G"
                            r[ay + d][ax + e] = reg
                    self.sanct.append((ax, ay, reg))
                    break
            else:
                self.ok = False
            for y in range(lo, hi + 1):                    # south half is region b outside the wood
                if half == 1:
                    for x in range(W):
                        if r[y][x] == "a":
                            r[y][x] = "b"
        # the ridge: each column has its own north face and south face
        for x in range(W):
            rt = 25 + int(noise(x // 2, 5, salt[0]) * 3.99)            # 25..28, Thebes' face
            rb = 38 - int(noise(x // 2, 9, salt[1]) * 3.99)            # 35..38, Sparta's face
            for y in range(rt, rb + 1):
                if t[y][x] != "W":
                    t[y][x] = "M"
        # the pass: leans a different way above and below the choke, own width per side
        lean_n, lean_s = rnd(S, 2001, -5, 5), rnd(S, 2002, -5, 5)
        wn, ws = rnd(S, 2003, 2, 3), rnd(S, 2004, 2, 3)
        for y in range(20, 44):
            d = y - CHOKE[1]
            lean, base = (lean_n, wn) if d < 0 else (lean_s, ws)
            cx = CHOKE[0] + int(round(lean * d / 11.0))
            hw = base + (abs(d) // 4) + (1 if noise(y, 3, S) > 0.7 else 0)
            if d == 0:
                cx, hw = CHOKE[0], base
            for x in range(cx - hw, cx + hw + (1 if d % 2 else 0)):
                if 2 <= x < W - 2 and (y not in range(0, 0)):
                    t[y][x] = "G"
        # region c, the Gate: pass and mouths
        cx0, cx1 = rnd(S, 2005, 21, 24), rnd(S, 2006, 40, 43)
        for y in range(26, 38):
            for x in range(cx0, cx1 + 1):
                if t[y][x] != "W":
                    r[y][x] = "c"
        # starts must be on clear ground; the choke on the pass
        for (x, y) in list(STARTS.values()) + [CHOKE]:
            t[y][x] = "G"
        # make sure regions of mine/sanctuary tiles agree with what they sit on
        for i, (x, y, g) in enumerate(self.mines):
            self.mines[i] = (x, y, r[y][x])
        for i, (x, y, g) in enumerate(self.sanct):
            self.sanct[i] = (x, y, r[y][x])

    # ---- scoring ----
    def evaluate(self, prune=False):
        """Score the candidate. With prune=True, return None as soon as a hard rule or soft limit that
        the dijkstra-free metrics already decide fails: such a candidate can never be chosen or counted
        as passed, so nothing observable changes."""
        if not self.ok:
            return None
        t = self.t
        res = {}
        cx, cy = CHOKE
        res["starts_walk"] = all(t[y][x] in "GF" for x, y in STARTS.values())
        res["pin"] = t[12][10] == "W"      # the north lake must still cover (10,12), the tile the client tests pin
        area = {"thebes": 0, "sparta": 0}
        cover = {"thebes": 0, "sparta": 0}
        for y in range(H):
            n = "thebes" if y < HALF else "sparta"
            row = t[y]
            area[n] += row.count("G") + row.count("F")
            cover[n] += row.count("F")
        res["area"], res["cover"] = area, cover
        sp = lambda a, b: abs(a - b) / max(a, b, 1e-9)
        res["sp_area"] = sp(area["thebes"], area["sparta"])
        res["sp_cover"] = sp(cover["thebes"], cover["sparta"])
        # the pass is the only route: row 31 is one contiguous run through the choke
        row = [x for x in range(W) if t[cy][x] in "GF"]
        run = bool(row) and row == list(range(row[0], row[-1] + 1)) and cx in row
        if prune and not (res["starts_walk"] and res["pin"] and run
                          and res["sp_area"] <= LIM_AREA and res["sp_cover"] <= LIM_COVER):
            return None
        pw = W + 2
        walk = [1.0 if c in "GF" else None for row_ in t for c in row_]
        grid = pad_grid(W, H, (walk[y * W:(y + 1) * W] for y in range(H)))
        pid = lambda x, y: (y + 1) * pw + x + 1
        st = {n: pid(*STARTS[n]) for n in STARTS}
        targets = [st["sparta"], pid(cx, cy)] + [pid(x, y) for (x, y, g) in self.mines + self.sanct]
        dist = {n: dijkstra_flat(W, H, grid, [st[n]], targets) for n in STARTS}
        ds = {n: (lambda d: (lambda x, y: d[pid(x, y)]))(dist[n]) for n in STARTS}
        res["reach"] = ds["thebes"](*STARTS["sparta"]) < math.inf
        # closing row 31 must split the map
        blocked = list(grid)
        for x in range(W):
            blocked[pid(x, cy)] = None
        dn = dijkstra_flat(W, H, blocked, [st["thebes"]], [st["sparta"]])
        res["only_pass"] = run and dn[st["sparta"]] == math.inf
        dc = {n: ds[n](cx, cy) for n in STARTS}
        res["choke_d"] = dc
        mine = {}
        for n, home in (("thebes", "a"), ("sparta", "b")):
            mine[n] = sorted(round(ds[n](x, y), 1) for (x, y, g) in self.mines if g == home)
        res["mines"] = mine
        res["near"] = {n: sum(1 for d in v if d <= MINE_RANGE) for n, v in mine.items()}
        # every mine and sanctuary reachable
        res["feat_reach"] = all(ds["thebes"](x, y) < math.inf for (x, y, g) in self.mines + self.sanct)
        res["sp_choke"] = sp(dc["thebes"], dc["sparta"]) if max(dc.values()) < math.inf else 1.0
        mt, ms = mine["thebes"][:2], mine["sparta"][:2]
        res["sp_mine"] = sp(sum(mt) or 1, sum(ms) or 1) if len(mt) == 2 and len(ms) == 2 else 1.0
        res["sp_nearcount"] = abs(res["near"]["thebes"] - res["near"]["sparta"])
        res["pass_hard"] = (res["reach"] and res["only_pass"] and res["starts_walk"] and res["feat_reach"]
                            and res["near"]["thebes"] >= 2 and res["near"]["sparta"] >= 2 and res["pin"])
        res["pass_soft"] = (res["sp_choke"] <= LIM_CHOKE and res["sp_area"] <= LIM_AREA
                            and res["sp_cover"] <= LIM_COVER)
        res["score"] = round(res["sp_choke"] / LIM_CHOKE + res["sp_area"] / LIM_AREA
                             + res["sp_cover"] / LIM_COVER + res["sp_mine"] / 0.15
                             + 0.5 * res["sp_nearcount"], 4)
        res["ok"] = bool(res["pass_hard"] and res["pass_soft"])
        return res

    def document(self):
        feats = [{"type": "chokepoint", "x": CHOKE[0], "y": CHOKE[1], "region": "c"}]
        for (x, y, g) in sorted(self.mines, key=lambda m: (m[2], m[1], m[0])):
            feats.append({"type": "bronze_mine", "x": x, "y": y, "region": g})
        for (x, y, g) in self.sanct:
            feats.append({"type": "sanctuary", "x": x, "y": y, "region": g})
        return {
            "format": 1, "name": "Knossos Gate (prototype 0)", "seed": self.seed,
            "tile_size_m": 4, "width": W, "height": H,
            "terrain": ["".join(row) for row in self.t],
            "legend": {"G": {"name": "grass", "walkable": True, "cover": 0},
                       "F": {"name": "forest", "walkable": True, "cover": 1},
                       "M": {"name": "mountain", "walkable": False},
                       "W": {"name": "water", "walkable": False}},
            "regions": ["".join(row) for row in self.r],
            "region_info": {
                "a": {"name": "Cadmea Fields", "kind": "polis"},
                "b": {"name": "Lakonian Plain", "kind": "polis"},
                "c": {"name": "The Gate", "kind": "contested"},
                "d": {"name": "Northern Wood", "kind": "wild"},
                "e": {"name": "Southern Wood", "kind": "wild"}},
            "starts": {"thebes": list(STARTS["thebes"]), "sparta": list(STARTS["sparta"])},
            "features": feats,
        }


def _eval_seed(s):
    """Build and score one candidate (pure function of s). Returns the evaluation or None."""
    return Cand(s).evaluate(prune=True)


def search(seed, n, jobs=None):
    """Score seeds seed..seed+n-1 (in worker processes unless jobs == 1); the first lowest-scoring
    passing seed wins, independent of jobs. The winner is rebuilt in this process."""
    seeds = list(range(seed, seed + n))
    jobs = max(1, min(jobs or os.cpu_count() or 1, len(seeds)))
    if jobs == 1:
        results = [_eval_seed(s) for s in seeds]
    else:
        with multiprocessing.Pool(jobs) as pool:
            results = pool.map(_eval_seed, seeds, chunksize=4)
    table, best = list(zip(seeds, results)), None
    for s, e in table:
        if e and e["ok"] and (best is None or e["score"] < best[1]["score"]):
            best = (s, e)
    if best is None:
        raise SystemExit(f"no candidate in seeds {seed}..{seed + n - 1} passed; raise --candidates")
    c = Cand(best[0])
    return (c, c.evaluate()), table


def main(path, seed=SEED, n=300, jobs=None):
    (c, e), table = search(seed, n, jobs)
    print(f"{sum(1 for _, x in table if x and x['ok'])}/{n} candidates passed")
    print(f"chosen seed {c.seed} score {e['score']}")
    print(f"choke distance  thebes {e['choke_d']['thebes']:.1f} sparta {e['choke_d']['sparta']:.1f}  spread {e['sp_choke']:.1%}")
    print(f"mines (path tiles) thebes {e['mines']['thebes']} sparta {e['mines']['sparta']}  first-two spread {e['sp_mine']:.1%}")
    print(f"area thebes {e['area']['thebes']} sparta {e['area']['sparta']}  spread {e['sp_area']:.1%}")
    print(f"cover thebes {e['cover']['thebes']} sparta {e['cover']['sparta']}  spread {e['sp_cover']:.1%}")
    with open(path, "w") as f:
        json.dump(c.document(), f, indent=1)
        f.write("\n")
    for row in c.document()["terrain"]:
        print(row)


if __name__ == "__main__":
    args = sys.argv[1:]
    out = os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "..", "maps", "proto0.json")
    seed, n, jobs = SEED, 300, None
    while args:
        a = args.pop(0)
        if a == "--seed":
            seed = int(args.pop(0))
        elif a == "--candidates":
            n = int(args.pop(0))
        elif a == "--jobs":
            jobs = int(args.pop(0))
        else:
            out = a
    main(out, seed, n, jobs)
