#!/usr/bin/env python3
"""Procedurally generates the Arcadia design map (maps/arcadia_proto/).

Usage: gen_arcadia.py [outdir] [--seed N] [--candidates N] [--jobs N]

Third setting after Crete and Troy. Same file format (map.json plus terrain/height/region/overlay
layers of one byte per tile; overlay 0 none, 1 river, 2 road, 3 ford, 4 cliff). Landlocked:
there is no sea. Athens and Argo, who need water, sit on a big lake (terrain 0 deep / 1 shallow,
both sailable) with ferry lanes (`lake_lanes`); Sparta and Thebes hold highland valleys.

Geography (x east, y south): the lake in the west, a high plateau with Megalopolis in the centre,
the rivers Ladon (north, with a cliff gorge) and Alpheus (south) running from the east edge to the
lake, Mount Cyllene (north-east) and Mount Maenalus (south) massifs. Two homes lie north of the
Ladon, two south of the Alpheus, so every faction crosses a ford to reach the centre.

No symmetry anywhere. Fairness is procedural: for each seed, the four homes are placed at (about)
the same foot distance from Megalopolis, each home gets a neutral city and a minor lair at one common
distance, and the three heroic lairs are picked from candidate sets to level the mean monster
distances; then a seed search scores the rest and keeps the best candidate within the 12% limits.
Integer hashing only, so output is reproducible and independent of the number of worker processes.
"""
import hashlib
import json
import math
import multiprocessing
import os
import struct
import sys
import time
import zlib
from collections import deque

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import seedutil  # noqa: E402
import check_arcadia as ca  # noqa: E402
import map_fairness as mf  # noqa: E402

SEED = 1
W, H = 192, 128
TILE_M = 16
LAKE_DEEP, LAKE_SHALLOW, SHORE, PLAIN, FOREST, HILL, MOUNTAIN = range(7)
TERRAIN = [("lake_deep", False, False, True), ("lake_shallow", False, False, True),
           ("shore", True, True, False), ("plain", True, True, False), ("forest", True, True, False),
           ("hill", True, False, False), ("mountain", True, False, False)]
FACTIONS = ["sparta", "thebes", "athens", "argo"]
GOODS = ["grain", "bronze", "silver", "favor"]
HOME_NAME = {"sparta": "Spartan Highland Camp", "thebes": "Cadmean Upland Hold", "athens": "Athenian Lake Landing",
             "argo": "Argive Ferry Quay"}
CITY_OF = {"athens": ("stymphalos", "Stymphalos"), "argo": ("orchomenus", "Orchomenus"),
           "sparta": ("tegea", "Tegea"), "thebes": ("mantinea", "Mantinea")}
PLATEAU_R = 13.0
GORGE_HALF = 9


def hash2(x, y, seed):
    h = (x * 374761393 + y * 668265263 + seed * 2246822519) & 0xFFFFFFFF
    h = ((h ^ (h >> 13)) * 1274126177) & 0xFFFFFFFF
    return ((h ^ (h >> 16)) & 0xFFFF) / 65535.0


def vnoise(x, y, seed):
    x0, y0 = math.floor(x), math.floor(y)
    fx, fy = x - x0, y - y0
    fx, fy = fx * fx * (3 - 2 * fx), fy * fy * (3 - 2 * fy)
    a = hash2(x0, y0, seed); b = hash2(x0 + 1, y0, seed)
    c = hash2(x0, y0 + 1, seed); d = hash2(x0 + 1, y0 + 1, seed)
    return (a * (1 - fx) + b * fx) * (1 - fy) + (c * (1 - fx) + d * fx) * fy


def fbm(x, y, seed, octaves=3):
    total, amp, norm, f = 0.0, 1.0, 0.0, 1.0
    for o in range(octaves):
        total += amp * vnoise(x * f, y * f, seed + o * 101)
        norm += amp; amp *= 0.5; f *= 2.0
    return total / norm


def tm_(p):
    return [round((p[0] + 0.5) * TILE_M, 1), round((p[1] + 0.5) * TILE_M, 1)]


class Gen:
    def __init__(self, seed):
        self.seed = seed

    def jit(self, tag, amp):
        t = sum((i + 1) * ord(c) for i, c in enumerate(tag))
        return (hash2(t, t * 7 + 3, self.seed + 9001) * 2 - 1) * amp

    def pick(self, cands, tag):
        return max(cands, key=lambda c: (hash2(c[0], c[1], self.seed + sum(map(ord, tag))), c))

    def sample(self, cands, n, tag):
        """Deterministic subsample of at most n candidates."""
        cands = sorted(cands, key=lambda c: (hash2(c[0], c[1], self.seed + sum(map(ord, tag))), c))
        return cands[:n]

    # ------------------------------------------------------------------ terrain
    def build_terrain(self):
        S, jit = self.seed, self.jit
        self.lx, self.ly = 40 + jit("lx", 3), 64 + jit("ly", 4)
        self.lrx, self.lry = 14 + jit("lrx", 1.5), 40 + jit("lry", 2)
        self.tx, self.ty = 108 + jit("tx", 4), 64 + jit("ty", 4)
        self.cyx, self.cyy = 158 + jit("cyx", 5), 16 + jit("cyy", 4)
        self.max_, self.may = 98 + jit("mx", 5), 116 + jit("my", 3)
        n = W * H
        terr, hgt = bytearray(n), bytearray(n)
        water = [False] * n
        for y in range(H):
            for x in range(W):
                fx, fy = x + 0.5, y + 0.5
                nz = fbm(fx * 0.12, fy * 0.12, S + 2) * 2 - 1
                e = math.hypot((fx - self.lx) / self.lrx, (fy - self.ly) / self.lry)
                if e < 1.0 + 0.14 * nz:
                    water[y * W + x] = True
        # distance (4-connected) from the water, over land
        wd = [10 ** 6] * n
        q = deque()
        for i in range(n):
            if water[i]:
                wd[i] = 0
                q.append(i)
        while q:
            i = q.popleft()
            x, y = i % W, i // W
            for dx, dy in ((1, 0), (-1, 0), (0, 1), (0, -1)):
                nx, ny = x + dx, y + dy
                if 0 <= nx < W and 0 <= ny < H and wd[ny * W + nx] > wd[i] + 1:
                    wd[ny * W + nx] = wd[i] + 1
                    q.append(ny * W + nx)
        self.water, self.wd = water, wd
        tx, ty = self.tx, self.ty
        for y in range(H):
            for x in range(W):
                i = y * W + x
                fx, fy = x + 0.5, y + 0.5
                if water[i]:
                    e = math.hypot((fx - self.lx) / self.lrx, (fy - self.ly) / self.lry)
                    terr[i] = LAKE_DEEP if wd[i] == 0 and all(wd[(y + dy) * W + x + dx] == 0 for dx, dy in ((1, 0), (-1, 0), (0, 1), (0, -1))
                                                              if 0 <= x + dx < W and 0 <= y + dy < H) and e < 0.78 else LAKE_SHALLOW
                    continue
                nz = fbm(fx * 0.1, fy * 0.1, S + 1)
                h = 10 + 62 * max(0.0, nz - 0.38)
                h += 200 * max(0.0, fbm(fx * 0.04, fy * 0.04, S + 9) - 0.47)
                h += 260 * math.exp(-(((fx - self.cyx) / 15.0) ** 2 + ((fy - self.cyy) / 11.0) ** 2))
                h += 250 * math.exp(-(((fx - self.max_) / 17.0) ** 2 + ((fy - self.may) / 10.0) ** 2))
                d = math.hypot(fx - tx, fy - ty)
                p = max(0.0, min(1.0, (PLATEAU_R + 10 - d) / 10.0))
                h = h * (1 - p) + (96 + 6 * nz) * p
                if wd[i] <= 2:
                    t, h = SHORE, min(h, 4 + wd[i] * 2)
                elif d < PLATEAU_R:
                    t = PLAIN
                elif h > 135:
                    t = MOUNTAIN
                elif h > 66:
                    t = HILL
                elif hash2(int(fx * 0.35), int(fy * 0.35), S + 3) > 0.5 and fbm(fx * 0.2, fy * 0.2, S + 5) > 0.5:
                    t = FOREST
                else:
                    t = PLAIN
                terr[i], hgt[i] = t, int(min(255, h))
        self.terr, self.hgt = terr, hgt

    # ------------------------------------------------------------------ overlay: rivers, gorge, fords
    def build_overlay(self):
        S, jit = self.seed, self.jit
        ov = bytearray(W * H)
        tx, ty = self.tx, self.ty
        rivers, rows_of = {}, {}
        for name, y0, rid in (("ladon", ty - 27 + jit("ly1", 3), 1), ("alpheus", ty + 27 + jit("ly2", 3), 2)):
            tiles, prev, hit = [], None, False
            for x in range(W - 1, -1, -1):
                yf = y0 + 4 * (fbm(x * 0.03, 5.5 + rid * 9, S + 31) * 2 - 1) + 2 * math.sin(x * 0.11 + rid)
                y = max(1, min(H - 2, int(round(yf))))
                ys = range(min(prev, y), max(prev, y) + 1) if prev is not None else [y]
                for yy in ys:
                    if self.terr[yy * W + x] <= LAKE_SHALLOW:
                        hit = True
                        break
                    tiles.append((x, yy))
                if hit:
                    break
                prev = y
            if not hit or len(tiles) < 120:
                raise ValueError("river misses the lake")
            rows = {}
            for (x, y) in tiles:
                lo, hi = rows.get(x, (y, y))
                rows[x] = (min(lo, y), max(hi, y))
            rows_of[name] = rows
            rivers[name] = tiles
            for (x, y) in tiles:
                if math.hypot(x + .5 - tx, y + .5 - ty) < PLATEAU_R + 3:
                    raise ValueError("river through the plateau")
                ov[y * W + x] = 1
        self.rivers, self.river_rows = rivers, rows_of
        # the Ladon gorge: cliffs on both banks for a stretch, one open ledge on the north bank (the lair)
        lad = rows_of["ladon"]
        gx = int(118 + jit("gx", 6))
        if gx + GORGE_HALF + 16 > W - 2 or gx not in lad:
            raise ValueError("no gorge")
        self.gorge = gx
        ledge = gx
        for x in range(gx - GORGE_HALF, gx + GORGE_HALF + 1):
            lo, hi = lad[x]
            for y in (lo - 1, lo - 2, hi + 1, hi + 2):
                i = y * W + x
                if ov[i] == 0 and self.terr[i] > LAKE_SHALLOW and not (abs(x - ledge) <= 1 and y in (lo - 1, lo - 2)):
                    ov[i] = 4
        self.ledge = (ledge, lad[ledge][0] - 2)
        # fords: two on each river, outside the gorge
        fords = []
        alp = rows_of["alpheus"]
        spec = [("ladon", int(self.lx + self.lrx) + 14, gx - GORGE_HALF - 6, 61),
                ("ladon", gx + GORGE_HALF + 6, 176, 62),
                ("alpheus", int(self.lx + self.lrx) + 14, int(tx) - 8, 63),
                ("alpheus", int(tx) + 8, 176, 64)]
        for name, lo, hi, tag in spec:
            if hi - lo < 4:
                raise ValueError("no room for a ford")
            fx = lo + int((hi - lo) * (0.15 + 0.7 * hash2(tag, tag + 1, S + tag)))
            fords.append((name, fx))
            for (x, y) in rivers[name]:
                if abs(x - fx) <= 1:
                    ov[y * W + x] = 3
        self.fords, self.ov = fords, ov

    # ------------------------------------------------------------------ placement
    def gridc(self):
        return ca.padded_grid(self.terr, self.ov, W, H)

    def dist_from(self, grid, t):
        d = mf.dijkstra_flat(W, H, grid, [(t[1] + 1) * (W + 2) + t[0] + 1])
        return lambda x, y: d[(y + 1) * (W + 2) + x + 1]

    def rowat(self, name, x):
        rows = self.river_rows[name]
        if x in rows:
            return rows[x]
        return rows[min(rows)] if x < min(rows) else rows[max(rows)]

    def snap_walk(self, x, y, rad=3):
        best = None
        for dy in range(-rad, rad + 1):
            for dx in range(-rad, rad + 1):
                nx, ny = int(x) + dx, int(y) + dy
                if 0 <= nx < W and 0 <= ny < H and self.terr[ny * W + nx] >= SHORE and self.ov[ny * W + nx] in (0, 2, 3):
                    d = (dx * dx + dy * dy, ny, nx)
                    if best is None or d < best:
                        best = d
        return (best[2], best[1]) if best else None

    def loop(self, cx, cy, rx, ry, n=6, phase=0.0):
        pts = []
        for k in range(n):
            a = phase + 2 * math.pi * k / n
            p = self.snap_walk(cx + rx * math.cos(a), cy + ry * math.sin(a))
            if p is None:
                p = (int(cx), int(cy))
            pts.append(p)
        return pts

    def place(self):
        S, jit = self.seed, self.jit
        terr, ov, wd = self.terr, self.ov, self.wd
        tx, ty = int(self.tx), int(self.ty)
        grid = self.gridc()
        dT = self.dist_from(grid, (tx, ty))
        if dT(tx, ty) != 0:
            raise ValueError("bad centre")

        def zone(coastal, north):
            out = []
            for y in range(4, H - 4):
                for x in range(20, 175):
                    i = y * W + x
                    if terr[i] not in (PLAIN, FOREST) or ov[i] or dT(x, y) == math.inf:
                        continue
                    if math.hypot(x - self.ledge[0], y - self.ledge[1]) < 30:
                        continue
                    if coastal and not (3 <= wd[i] <= 10 and x >= self.lx - 6 and x < 100):
                        continue
                    if not coastal and not (112 <= x <= 172 and wd[i] >= 9):
                        continue
                    rn = "ladon" if north else "alpheus"
                    if coastal and x < min(self.river_rows[rn]) + 2:
                        if (y >= self.ly - 8) if north else (y <= self.ly + 8):
                            continue
                        out.append((x, y))
                        continue
                    r = self.rowat(rn, x)
                    if north and y >= r[0] - 8:
                        continue
                    if not north and y <= r[1] + 8:
                        continue
                    out.append((x, y))
            return out
        athens_north = hash2(11, 12, S + 71) > 0.5
        sparta_north = hash2(13, 14, S + 73) > 0.5
        want = {"athens": (True, athens_north), "argo": (True, not athens_north),
                "sparta": (False, sparta_north), "thebes": (False, not sparta_north)}
        zones = {f: zone(*want[f]) for f in FACTIONS}
        bands = []
        for f in FACTIONS:
            z = sorted(dT(x, y) for x, y in zones[f])
            if len(z) < 40:
                raise ValueError(f"zone of {f} too small")
            bands.append((z[int(len(z) * 0.02)], z[int(len(z) * 0.98) - 1]))
        lo, hi = max(b[0] for b in bands), min(b[1] for b in bands)
        if hi - lo < 1.0:
            raise ValueError("no common centre distance for the four homes")
        D = lo + (hi - lo) * (0.35 + 0.3 * hash2(15, 16, S + 79))
        placed = [(self.tx, self.ty)]

        def far(p, d):
            return all(math.hypot(p[0] - q[0], p[1] - q[1]) >= d for q in placed)
        caps = {}
        for f in FACTIONS:
            for tol in (1.0, 2.0, 3.5):
                c = [p for p in zones[f] if abs(dT(*p) - D) <= tol and far(p, 24)]
                if c:
                    break
            if not c:
                raise ValueError(f"no home tile for {f}")
            caps[f] = self.pick(c, "home" + f)
            placed.append(caps[f])
        self.caps = caps
        capl = list(caps.values())
        dh = {f: self.dist_from(grid, caps[f]) for f in FACTIONS}
        home_far = lambda x, y, d: all(math.hypot(x - c[0], y - c[1]) >= d for c in capl)
        # one neutral city per home at one common foot distance (Stymphalos stays on the lake shore)
        Dc = 30 + 8 * hash2(17, 18, S + 83)
        cities = {}
        for f in FACTIONS:
            for tol in (1.0, 2.0, 3.5):
                c = [(x, y) for y in range(4, H - 4) for x in range(20, 175)
                     if terr[y * W + x] in (PLAIN, FOREST) and not ov[y * W + x]
                     and abs(dh[f](x, y) - Dc) <= tol and dT(x, y) >= 18 and far((x, y), 14)
                     and (3 <= wd[y * W + x] <= 7 if f == "athens" else wd[y * W + x] >= 9)
                     and all(dh[o](x, y) >= Dc + 4 - tol for o in FACTIONS if o != f)]
                if c:
                    break
            if not c:
                raise ValueError(f"no city for {f}")
            cities[f] = self.pick(c, "city" + f)
            placed.append(cities[f])
        self.cities = cities
        Lc = 40 + 8 * hash2(19, 20, S + 89)
        lairs = {}
        for f in FACTIONS:
            for tol in (1.0, 2.0, 3.5):
                c = [(x, y) for y in range(4, H - 4) for x in range(20, 175)
                     if terr[y * W + x] in (PLAIN, FOREST, HILL) and not ov[y * W + x]
                     and abs(dh[f](x, y) - Lc) <= tol and dT(x, y) >= 14 and far((x, y), 10)
                     and home_far(x, y, 33)
                     and all(dh[o](x, y) >= Lc + 4 - tol for o in FACTIONS if o != f)]
                if c:
                    break
            if not c:
                raise ValueError(f"no lair for {f}")
            lairs[f] = self.pick(c, "lair" + f)
            placed.append(lairs[f])
        self.lairs = lairs
        # heroic lairs: Ladon fixed in the gorge, the rest chosen to level mean distances
        ledge = self.ledge
        if self.terr[ledge[1] * W + ledge[0]] < SHORE or ov[ledge[1] * W + ledge[0]] != 0 or dT(*ledge) == math.inf \
                or not home_far(ledge[0], ledge[1], 26):
            raise ValueError("bad gorge ledge")
        placed.append(ledge)
        lion_c = [(x, y) for y in range(4, H - 4) for x in range(20, 175)
                  if terr[y * W + x] == HILL and not ov[y * W + x] and dT(x, y) < math.inf
                  and home_far(x, y, 28) and far((x, y), 8)]
        birds_c = [(x, y) for y in range(4, H - 4) for x in range(20, 120)
                   if terr[y * W + x] == SHORE and not ov[y * W + x] and dT(x, y) < math.inf
                   and home_far(x, y, 27) and far((x, y), 8)]
        boar_c = []
        for (x, y) in self.sample([(x, y) for y in range(10, H - 10) for x in range(24, 170)
                                   if terr[y * W + x] in (PLAIN, FOREST) and not ov[y * W + x]
                                   and dT(x, y) < math.inf and home_far(x, y, 34) and far((x, y), 8)], 90, "boar"):
            lp = self.loop(x, y, 7, 5, 6, 0.4)
            if all(home_far(px, py, 26) and dT(px, py) < math.inf for px, py in lp):
                boar_c.append(((x, y), lp))
        if len(lion_c) < 5 or len(birds_c) < 5 or len(boar_c) < 5:
            raise ValueError("too few heroic lair candidates")
        lion_c = self.sample(lion_c, 36, "lion")
        birds_c = self.sample(birds_c, 36, "birds")
        boar_c = boar_c[:36]
        cm = [((c[0] + .5) * TILE_M, (c[1] + .5) * TILE_M) for c in capl]
        P = lambda p: ((p[0] + .5) * TILE_M, (p[1] + .5) * TILE_M)
        dsum = lambda p: [math.hypot(P(p)[0] - c[0], P(p)[1] - c[1]) for c in cm]
        base = dsum(ledge)
        dl = [dsum(p) for p in lion_c]
        db = [dsum(p) for p in birds_c]
        dr = [dsum(c[1][0]) for c in boar_c]
        best = None
        for i, a in enumerate(dl):
            for j, b in enumerate(db):
                ab = [base[k] + a[k] + b[k] for k in range(4)]
                for k, c in enumerate(dr):
                    tot = [(ab[q] + c[q]) / 4 for q in range(4)]
                    sp = (max(tot) - min(tot)) / max(tot)
                    key = (round(sp, 4), i, j, k)
                    if best is None or key < best:
                        best = key
        _, i, j, k = best
        self.lion, self.birds, (self.boar, self.boar_loop) = lion_c[i], birds_c[j], boar_c[k]

    # ------------------------------------------------------------------ regions
    def render_regions(self):
        S, jit = self.seed, self.jit
        tx, ty = self.tx, self.ty
        defs = []

        def add(id, name, kind, seed, weight, goods, **extra):
            defs.append(dict(id=id, name=name, kind=kind, seed=seed, weight=weight, goods=goods, **extra))
        add("megalopolis", "Megalopolis", "centre_city", (tx, ty), 1.0, dict(grain=2, bronze=2, silver=1, favor=3),
            note="Great city on the high plateau; the common goal, a ford away from every home.")
        for f in FACTIONS:
            add(f"home_{f}", HOME_NAME[f], "home", self.caps[f], 1.0, dict(grain=3, bronze=1, silver=1, favor=0), faction=f)
            cid, cname = CITY_OF[f]
            add(cid, cname, "neutral_city", self.cities[f], 1.0, dict(grain=3, bronze=0, silver=1, favor=1))
        add("cyllene", "Mount Cyllene", "mountain", (self.cyx, self.cyy + 5), 1.3, dict(grain=0, bronze=4, silver=3, favor=0),
            note="North-east massif; the mines of Cyllene.")
        add("maenalus", "Mount Maenalus", "mountain", (self.max_, self.may - 5), 1.3, dict(grain=0, bronze=2, silver=1, favor=4),
            note="South massif of Pan; shrines of Pan on its slopes.")
        add("ladon_gorge", "Ladon Gorge", "wild", self.ledge, 0.7, dict(grain=0, bronze=2, silver=0, favor=2),
            note="Cliff gorge of the Ladon; the dragon's lair.")
        add("pheneos_vale", "Pheneos Vale", "wild", (tx + 36 + jit("pv", 4), ty - 40 + jit("pv2", 4)), 1.0,
            dict(grain=4, bronze=0, silver=0, favor=1), note="Pastoral valley.")
        add("alpheus_vale", "Alpheus Vale", "wild", (tx + 30 + jit("av", 4), ty + 40 + jit("av2", 4)), 1.0,
            dict(grain=4, bronze=0, silver=0, favor=1), note="Pastoral valley.")
        add("pan_grove", "Grove of Pan", "wild", (tx - 28 + jit("pg", 4), ty + 34 + jit("pg2", 4)), 0.9,
            dict(grain=1, bronze=0, silver=0, favor=4), note="Shrines of Pan among the oaks.")
        add("lykaion_mines", "Lykaion Mines", "wild", (tx + 52 + jit("lm", 4), ty + jit("lm2", 5)), 1.0,
            dict(grain=0, bronze=3, silver=3, favor=0), note="Copper and silver workings between the rivers.")
        self.defs = defs
        self.region_ids = [d["id"] for d in defs] + ["lake_stymphalian"]
        self.ridx = {rid: i for i, rid in enumerate(self.region_ids)}
        for _ in range(4):
            self._voronoi()
            tiles = {d["id"]: sum(1 for v in self.region if v == self.ridx[d["id"]]) for d in defs}
            hs = [d for d in defs if d["kind"] == "home"]
            mean = sum(tiles[d["id"]] for d in hs) / 4
            for d in hs:
                d["weight"] *= (mean / max(tiles[d["id"]], 1)) ** 0.5
        self._voronoi()

    def _voronoi(self):
        defs, ridx, tx, ty = self.defs, self.ridx, self.tx, self.ty
        region = bytearray(W * H)
        for y in range(H):
            for x in range(W):
                i = y * W + x
                fx, fy = x + 0.5, y + 0.5
                if self.water[i]:
                    region[i] = ridx["lake_stymphalian"]
                    continue
                if math.hypot(fx - tx, fy - ty) <= PLATEAU_R + 2.5:
                    region[i] = ridx["megalopolis"]
                    continue
                best, bd = None, 1e9
                for d in defs:
                    sx, sy = d["seed"]
                    v = math.hypot(fx - sx, fy - sy) / d["weight"]
                    if v < bd:
                        best, bd = d, v
                region[i] = ridx[best["id"]]
        self.region = region

    # ------------------------------------------------------------------ roads (shortest paths from every home to the centre)
    def roads(self):
        tx, ty = int(self.tx), int(self.ty)
        pw = W + 2
        grid = self.gridc()
        # Dijkstra with parents from the centre (small local copy so the shared helper stays untouched)
        import heapq
        dist = {}
        parent = {}
        src = (ty + 1) * pw + tx + 1
        dist[src] = 0.0
        pq = [(0.0, src)]
        todo = {(c[1] + 1) * pw + c[0] + 1 for c in self.caps.values()}
        s2 = math.sqrt(2)
        while pq and todo:
            d, i = heapq.heappop(pq)
            if d > dist.get(i, math.inf):
                continue
            todo.discard(i)
            for o in (-1, 1, -pw, pw, -pw - 1, -pw + 1, pw - 1, pw + 1):
                n = i + o
                c = grid[n]
                if c is None:
                    continue
                if o not in (-1, 1, -pw, pw):
                    a = 1 if o in (1, pw + 1, -pw + 1) else -1
                    b = pw if o > 0 else -pw
                    if grid[i + a] is None or grid[i + b] is None:
                        continue
                    nd = d + c * s2
                else:
                    nd = d + c
                if nd < dist.get(n, math.inf):
                    dist[n] = nd
                    parent[n] = i
                    heapq.heappush(pq, (nd, n))
        for (x, y) in self.caps.values():
            i = (y + 1) * pw + x + 1
            while i != src and i in parent:
                px, py = i % pw - 1, i // pw - 1
                if self.ov[py * W + px] == 0:
                    self.ov[py * W + px] = 2
                i = parent[i]

    # ------------------------------------------------------------------ monsters
    def monsters(self):
        lion, birds, boar, bl = self.lion, self.birds, self.boar, self.boar_loop
        mons = [
            dict(id="ladon", tier="legend", species="hundred_headed_dragon", behavior="ladon", home="ladon_gorge", position=tm_(self.ledge),
                 layer="surface", reward=["dragon_scales", "kleos_big", "river_mastery"],
                 note="The hundred-headed dragon of the Ladon gorge; it guards the golden apples and the river's passes."),
            dict(id="erymanthian_boar", tier="heroic", species="giant_boar", behavior="giant_boar_erymanthian", home="roaming", position=tm_(bl[0]),
                 layer="surface", route=[tm_(q) for q in bl], route_closed=True, start_index="seeded",
                 reward=["boar_tusk", "kleos_medium"], note="Roams a loop of the uplands between the rivers."),
            dict(id="nemean_lion", tier="heroic", species="lion", behavior="nemean_lion", home="lair_hill", position=tm_(lion),
                 layer="surface", reward=["lion_pelt", "kleos_medium"], note="Lairs on a hill; its hide turns bronze."),
            dict(id="stymphalian_birds", tier="heroic", species="bronze_bird_flock", behavior="stymphalian_bird", home="lake_marsh", position=tm_(birds),
                 layer="surface", reward=["bronze_feathers", "kleos_medium"], note="A flock in the marsh on the lake shore."),
        ]
        spec = {"sparta": ("wolves_cyllene", "wolf_pack", "wolf_pack_wolf", True, 0.5),
                "thebes": ("maenads", "maenad_band", "maenad_frenzied", True, 2.1),
                "athens": ("satyrs_lake", "satyr_pack", "satyr_raider", False, 0.0),
                "argo": ("satyrs_maenalus", "satyr_pack", "satyr_raider", False, 0.0)}
        for f in FACTIONS:
            mid, sp, beh, roam, ph = spec[f]
            p = self.lairs[f]
            m = dict(id=mid, tier="minor", species=sp, behavior=beh, home=f"lair_{f}", position=tm_(p), layer="surface",
                     reward=["favor_small"], note="Neutral lair, one near each home so no faction has the legends to itself.")
            if roam:
                m["route"] = [tm_(q) for q in self.loop(p[0], p[1], 6, 5, 6, ph)]
                m["route_closed"] = True
                m["start_index"] = "seeded"
            mons.append(m)
        for m in mons:
            if "route" in m:
                m["seed"] = seedutil.monster_seed(self.seed, m["id"])
        return mons

    # ------------------------------------------------------------------ ferries
    def lanes(self, by_id):
        terr = self.terr
        wat = lambda x, y: 0 <= x < W and 0 <= y < H and terr[y * W + x] <= LAKE_SHALLOW

        def shore(rid, to):
            ri, best = self.ridx[rid], None
            for y in range(H):
                for x in range(W):
                    if self.region[y * W + x] == ri and terr[y * W + x] == SHORE and self.wd[y * W + x] == 1:
                        d = (math.hypot(x - to[0], y - to[1]), y, x)
                        if best is None or d < best:
                            best = d
            if best is None:
                raise ValueError(f"{rid} has no shore")
            return (best[2], best[1])

        def nbrs(p):
            return [(p[0] + dx, p[1] + dy) for dx in (-1, 0, 1) for dy in (-1, 0, 1) if wat(p[0] + dx, p[1] + dy)]

        def sail(a, b):
            goal = set(nbrs(b))
            prev, dq = {}, deque()
            for s in nbrs(a):
                prev[s] = None
                dq.append(s)
            end = None
            while dq:
                c = dq.popleft()
                if c in goal:
                    end = c
                    break
                for dx in (-1, 0, 1):
                    for dy in (-1, 0, 1):
                        n = (c[0] + dx, c[1] + dy)
                        if (dx or dy) and n not in prev and wat(*n) and (not (dx and dy) or (wat(c[0] + dx, c[1]) and wat(c[0], c[1] + dy))):
                            prev[n] = c
                            dq.append(n)
            if end is None:
                raise ValueError("no lake route")
            path = []
            while end is not None:
                path.append(end)
                end = prev[end]
            path.reverse()
            keep = path[::4]
            if keep[-1] != path[-1]:
                keep.append(path[-1])
            return keep
        out = []
        for i, (ra, rb) in enumerate([("home_athens", "home_argo"), ("home_athens", "stymphalos"), ("home_argo", "stymphalos")]):
            ca_ = tuple(int(v / TILE_M) for v in by_id[ra]["center"])
            cb = tuple(int(v / TILE_M) for v in by_id[rb]["center"])
            pa, pb = shore(ra, cb), shore(rb, ca_)
            pts = [pa] + sail(pa, pb) + [pb]
            wp = [tm_(p) for p in pts]
            length = sum(math.hypot(wp[j + 1][0] - wp[j][0], wp[j + 1][1] - wp[j][1]) for j in range(len(wp) - 1))
            out.append(dict(id=f"lane_{i}", a=ra, b=rb, lake="lake_stymphalian", length_m=round(length), waypoints=wp))
        return out

    # ------------------------------------------------------------------ document
    def build(self):
        self.build_terrain()
        self.build_overlay()
        self.place()
        self.render_regions()
        self.roads()
        return self.document()

    def document(self):
        S, terr, region, ov = self.seed, self.terr, self.region, self.ov
        rids, ridx = self.region_ids, self.ridx
        stats = {rid: dict(tiles=0, shore=False) for rid in rids}
        adj = {rid: set() for rid in rids}
        for y in range(H):
            for x in range(W):
                rid = rids[region[y * W + x]]
                s = stats[rid]
                s["tiles"] += 1
                for dx, dy in ((1, 0), (0, 1)):
                    nx, ny = x + dx, y + dy
                    if nx < W and ny < H:
                        o = rids[region[ny * W + nx]]
                        if o != rid:
                            adj[rid].add(o); adj[o].add(rid)
                if terr[y * W + x] == SHORE:
                    s["shore"] = True
        tile_m = lambda t: [round(t[0] * TILE_M, 1), round(t[1] * TILE_M, 1)]

        def snap(d, ok=(PLAIN, FOREST, HILL)):
            sx, sy = d["seed"]
            best = None
            for y in range(H):
                for x in range(W):
                    i = y * W + x
                    if rids[region[i]] == d["id"] and terr[i] in ok and ov[i] == 0:
                        k = (round(math.hypot(x + 0.5 - sx, y + 0.5 - sy), 6), y, x)
                        if best is None or k < best:
                            best = k
            if best is None:
                raise ValueError(f"region {d['id']} has no inland tile")
            return (best[2] + 0.5, best[1] + 0.5)
        regions, byd = [], {}
        for d in self.defs:
            s = stats[d["id"]]
            if d["kind"] == "home":
                c = (self.caps[d["faction"]][0] + 0.5, self.caps[d["faction"]][1] + 0.5)
            elif d["kind"] in ("neutral_city", "centre_city"):
                c = (int(d["seed"][0]) + 0.5, int(d["seed"][1]) + 0.5)
            elif d["id"] == "ladon_gorge":
                c = (self.ledge[0] + 0.5, self.ledge[1] + 0.5)
            else:
                c = snap(d, (PLAIN, FOREST, HILL, MOUNTAIN) if d["kind"] == "mountain" else (PLAIN, FOREST, HILL))
            byd[d["id"]] = c
            e = dict(id=d["id"], index=ridx[d["id"]], name=d["name"], kind=d["kind"], center=tile_m(c),
                     tiles=s["tiles"], coastal=s["shore"], neighbors=sorted(adj[d["id"]]), goods=d["goods"])
            for k in ("faction", "note"):
                if k in d:
                    e[k] = d[k]
            regions.append(e)
        lk = stats["lake_stymphalian"]
        lx = [i for i in range(W * H) if region[i] == ridx["lake_stymphalian"]]
        regions.append(dict(id="lake_stymphalian", index=ridx["lake_stymphalian"], name="Lake Stymphalia", kind="lake",
                            center=tile_m((sum(i % W for i in lx) / len(lx) + .5, sum(i // W for i in lx) / len(lx) + .5)),
                            tiles=lk["tiles"], coastal=True, neighbors=sorted(adj["lake_stymphalian"]),
                            goods=dict(grain=0, bronze=0, silver=0, favor=0)))
        by_id = {r["id"]: r for r in regions}
        for f in FACTIONS:
            if by_id[f"home_{f}"]["tiles"] < 300:
                raise ValueError("home region too small")
        homes = {}
        for f in FACTIONS:
            c = by_id[f"home_{f}"]["center"]
            b = None
            if f in ("athens", "argo"):
                best = None
                for y in range(H):
                    for x in range(W):
                        if terr[y * W + x] == SHORE and self.wd[y * W + x] == 1 and rids[region[y * W + x]] == f"home_{f}":
                            k = (math.hypot(x + .5 - c[0] / TILE_M, y + .5 - c[1] / TILE_M), y, x)
                            if best is None or k < best:
                                best = k
                if best is None or best[0] > 9:
                    raise ValueError(f"{f} harbor too far")
                b = (best[2] + .5, best[1] + .5)
            homes[f] = dict(region=f"home_{f}", capital=c, spawn_radius_m=40, harbor=tile_m(b) if b else None,
                            note="capital is where the city-builder/RTS core sits; harbor is where ferries dock (null: highland home)")
        # shrines of Pan and mines: nearest walkable open tile of the named region
        def where(rid, target, ok):
            best = None
            for y in range(H):
                for x in range(W):
                    i = y * W + x
                    if rids[region[i]] == rid and terr[i] in ok and ov[i] == 0:
                        k = (math.hypot(x - target[0], y - target[1]), y, x)
                        if best is None or k < best:
                            best = k
            if best is None:
                raise ValueError(f"no tile for {rid}")
            return tm_((best[2], best[1]))
        pg = by_id["pan_grove"]["center"]
        shrines = [dict(id="pan_grove", region="pan_grove", position=where("pan_grove", (pg[0] / TILE_M, pg[1] / TILE_M), (PLAIN, FOREST)), favor_per_min=3),
                   dict(id="pan_maenalus", region="maenalus", position=where("maenalus", (self.max_, self.may - 8), (HILL, MOUNTAIN)), favor_per_min=2),
                   dict(id="pan_cyllene", region="cyllene", position=where("cyllene", (self.cyx - 6, self.cyy + 12), (HILL, MOUNTAIN)), favor_per_min=2)]
        lm = by_id["lykaion_mines"]["center"]
        mines = [dict(id="mine_lykaion", region="lykaion_mines", ore="silver", position=where("lykaion_mines", (lm[0] / TILE_M, lm[1] / TILE_M), (HILL, PLAIN)), yield_per_min=3),
                 dict(id="mine_cyllene", region="cyllene", ore="bronze", position=where("cyllene", (self.cyx, self.cyy + 14), (HILL, MOUNTAIN)), yield_per_min=4),
                 dict(id="mine_maenalus", region="maenalus", ore="bronze", position=where("maenalus", (self.max_ + 8, self.may - 10), (HILL, MOUNTAIN)), yield_per_min=2)]
        lanes = self.lanes(by_id)
        mons = self.monsters()
        rules = dict(
            id="pan_panic_and_snow", guess=True,
            note="GUESS: the design doc names no Arcadia rule twist. Mountain country plays by two rules. "
                 "Winter snow: in the winter season, tiles above snow_line_m close to wagons and caravans and cost foot units double, "
                 "so the passes over Cyllene and Maenalus shut and the fords and valley roads carry all trade. "
                 "Pan's panic: the faction holding a shrine of Pan may, once per season, spend Favor to panic enemy units within "
                 "panic_radius_m of that shrine (they flee for panic_seconds).",
            winter_snow=dict(season="winter", snow_line_m=120, foot_cost_mult=2.0, wagons_blocked=True),
            pan_panic=dict(radius_m=120, seconds=6, favor_cost=20, per_season=1, shrines=[s["id"] for s in shrines]))
        layers = {}
        for name, data in (("terrain", terr), ("height", self.hgt), ("region", region)):
            layers[name] = dict(file=f"{name}.bin", bytes_per_tile=1, sha256=hashlib.sha256(data).hexdigest())
        return dict(
            format=1, id="arcadia_proto", name="Arcadia (prototype)", seed=S, symmetry="none",
            size_tiles=[W, H], tile_m=TILE_M, size_m=[W * TILE_M, H * TILE_M],
            axes="x east, y south, metres from north-west corner; height in metres",
            layers=layers,
            overlay=dict(file="overlay.bin", bytes_per_tile=1, sha256=hashlib.sha256(ov).hexdigest(),
                         values={"0": "none", "1": "river", "2": "road", "3": "ford", "4": "cliff"}),
            terrain_types=[dict(id=i, name=n, walkable=w, buildable=b, sailable=s) for i, (n, w, b, s) in enumerate(TERRAIN)],
            factions=FACTIONS, goods=GOODS, regions=regions, homes=homes, lake_lanes=lanes,
            monsters=mons, hazards=[], shrines=shrines, mines=mines, rules=rules,
            rivers=[dict(id=n, name=n.capitalize(), tiles=len(t), mouth=tile_m((t[-1][0] + .5, t[-1][1] + .5)))
                    for n, t in self.rivers.items()],
            fords=[dict(river=n, column=fx, x_m=fx * TILE_M + 8) for n, fx in self.fords],
            gorge=dict(river="ladon", columns=[self.gorge - GORGE_HALF, self.gorge + GORGE_HALF], overlay_value=4,
                       lair=tm_(self.ledge), note="Cliffs on both banks except the open ledge where the dragon lairs."))


# ---------------------------------------------------------------------- search
def evaluate(seed):
    g = Gen(seed)
    try:
        doc = g.build()
        f = ca.fairness(doc, g.terr, g.ov)
    except (ValueError, KeyError) as e:
        return dict(seed=seed, score=None, ok=False, note=str(e))
    return dict(seed=seed, score=f["score"], ok=f["ok"], spreads=f["spreads"])


def search(seed, n, jobs):
    seeds = list(range(seed, seed + n))
    if jobs <= 1:
        res = [evaluate(s) for s in seeds]
    else:
        with multiprocessing.Pool(jobs) as pool:
            res = list(pool.imap_unordered(evaluate, seeds))
    res.sort(key=lambda t: t["seed"])
    return res


def print_table(table, chosen):
    keys = ["centre_path", "city_path", "lair_path", "goods_nearest", "monster_mean_m", "home_area_tiles"]
    print("seed  score   ok  " + " ".join(k[:9].rjust(9) for k in keys))
    for t in sorted(table, key=lambda t: (t["score"] is None, t["score"] or 0))[:24]:
        sp = t.get("spreads")
        cells = " ".join(f"{sp[k]:9.1%}" for k in keys) if sp else t.get("note", "")
        print(f"{t['seed']:4d} {t['score'] if t['score'] is not None else float('nan'):6.3f}  "
              f"{'Y' if t['ok'] else 'n'}{'*' if t['seed'] == chosen else ' '} {cells}")
    fails = {}
    for t in table:
        if t["score"] is None:
            fails[t["note"]] = fails.get(t["note"], 0) + 1
    if fails:
        print("rejected seeds:", ", ".join(f"{k} x{v}" for k, v in sorted(fails.items(), key=lambda kv: -kv[1])))


PALETTE = {LAKE_DEEP: (22, 60, 110), LAKE_SHALLOW: (60, 125, 165), SHORE: (150, 160, 110), PLAIN: (125, 165, 85),
           FOREST: (60, 110, 60), HILL: (155, 140, 95), MOUNTAIN: (135, 128, 122)}


def write_preview(path, terr, hgt, region, ov, doc, scale=5):
    w, h = W * scale, H * scale
    px = bytearray(w * h * 3)

    def put(x, y, c):
        if 0 <= x < w and 0 <= y < h:
            o = (y * w + x) * 3
            px[o:o + 3] = bytes(c)
    ovc = {1: (40, 90, 200), 2: (150, 110, 70), 3: (240, 220, 90), 4: (60, 40, 40)}
    for y in range(H):
        for x in range(W):
            i = y * W + x
            c = PALETTE[terr[i]]
            sh = 1.0 + (hgt[i] - 60) / 500.0 if terr[i] >= SHORE else 1.0
            c = tuple(max(0, min(255, int(v * sh))) for v in c)
            if ov[i]:
                c = ovc[ov[i]]
            for dy in range(scale):
                for dx in range(scale):
                    put(x * scale + dx, y * scale + dy, c)
            if ov[i] == 0:
                if x + 1 < W and region[i + 1] != region[i]:
                    for k in range(scale):
                        put(x * scale + scale - 1, y * scale + k, (30, 30, 30))
                if y + 1 < H and region[i + W] != region[i]:
                    for k in range(scale):
                        put(x * scale + k, y * scale + scale - 1, (30, 30, 30))
    col = {"sparta": (210, 40, 40), "thebes": (150, 60, 200), "athens": (240, 240, 250), "argo": (240, 180, 30)}

    def dot(mx, my, c, r=4):
        for dy in range(-r, r + 1):
            for dx in range(-r, r + 1):
                put(int(mx / TILE_M * scale) + dx, int(my / TILE_M * scale) + dy, c)
    for fac, hm in doc["homes"].items():
        dot(*hm["capital"], col[fac], 6)
    for r in doc["regions"]:
        if r["kind"] == "neutral_city":
            dot(*r["center"], (255, 255, 255), 3)
        if r["kind"] == "centre_city":
            dot(*r["center"], (255, 90, 90), 5)
    for s in doc["shrines"]:
        dot(*s["position"], (120, 255, 200), 2)
    for s in doc["mines"]:
        dot(*s["position"], (255, 140, 0), 2)
    for m in doc["monsters"]:
        dot(*m["position"], (0, 0, 0), 3)
        for q in m.get("route", []):
            dot(*q, (0, 0, 0), 1)
    for lane in doc["lake_lanes"]:
        for a, b in zip(lane["waypoints"], lane["waypoints"][1:]):
            n = int(max(abs(b[0] - a[0]), abs(b[1] - a[1])) / TILE_M * scale) + 1
            for k in range(0, n, 3):
                dot(a[0] + (b[0] - a[0]) * k / n, a[1] + (b[1] - a[1]) * k / n, (230, 230, 230), 0)
    raw = b"".join(b"\x00" + bytes(px[y * w * 3:(y + 1) * w * 3]) for y in range(h))

    def chunk(t, d):
        c = struct.pack(">I", len(d)) + t + d
        return c + struct.pack(">I", zlib.crc32(t + d) & 0xFFFFFFFF)
    with open(path, "wb") as f:
        f.write(b"\x89PNG\r\n\x1a\n" + chunk(b"IHDR", struct.pack(">IIBBBBB", w, h, 8, 2, 0, 0, 0))
                + chunk(b"IDAT", zlib.compress(raw, 9)) + chunk(b"IEND", b""))


def main(outdir, seed, n, jobs):
    t0 = time.time()
    table = search(seed, n, jobs)
    ok = [t for t in table if t["ok"]]
    if not ok:
        print_table(table, None)
        sys.exit("no candidate passed the hard limits; widen --candidates")
    best = min(ok, key=lambda t: (t["score"], t["seed"]))
    g = Gen(best["seed"])
    doc = g.build()
    f = ca.fairness(doc, g.terr, g.ov)
    print_table(table, best["seed"])
    top = sorted(ok, key=lambda t: (t["score"], t["seed"]))[:8]
    doc["fairness"] = dict(
        limit=f["limit"], score=f["score"], spreads=f["spreads"], values=f["values"],
        search=dict(first_seed=seed, candidates=n, passed=len(ok), built=sum(t["score"] is not None for t in table),
                    top=[dict(seed=t["seed"], score=t["score"]) for t in top]))
    for name, data in (("terrain", g.terr), ("height", g.hgt), ("region", g.region), ("overlay", g.ov)):
        with open(os.path.join(outdir, f"{name}.bin"), "wb") as fh:
            fh.write(data)
    with open(os.path.join(outdir, "map.json"), "w") as fh:
        json.dump(doc, fh, indent=1)
        fh.write("\n")
    write_preview(os.path.join(outdir, "preview.png"), g.terr, g.hgt, g.region, g.ov, doc)
    print(f"chosen seed {doc['seed']} score {f['score']}  ({time.time() - t0:.0f}s, {jobs} jobs)")


if __name__ == "__main__":
    args = sys.argv[1:]
    seed, n, out, jobs = SEED, 96, None, min(os.cpu_count() or 1, 8)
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
    out = out or os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "..", "maps", "arcadia_proto")
    os.makedirs(out, exist_ok=True)
    main(out, seed, n, jobs)
