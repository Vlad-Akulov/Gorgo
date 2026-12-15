#!/usr/bin/env python3
"""Procedurally generates the Plain of Troy design map (maps/troy_proto/).

Usage: gen_troy.py [outdir] [--seed N] [--candidates N] [--jobs N]

Second setting after Crete. Same file format (map.json plus terrain/height/region layers
of one byte per tile, plus overlay.bin: 0 none, 1 river, 2 road, 3 ford, 4 cliff or wall),
and a new `siege` object: the walls of Troy, three gates, the siege timer and the prize.

Geography (x east, y south): the Aegean on the west, a coastal plain, the rivers Simois (north)
and Scamander (south) running from Mount Ida in the east to the sea, Troy on its hill near the
centre-east inside a ring of walls, the Achaean beachhead on the shore. Two homes lie north of
the Simois, two south of the Scamander, so every faction must cross a ford to reach Troy.

No mirror symmetry anywhere. Fairness is procedural: for each seed, the four homes are placed
at (about) the same foot distance from Troy, each home gets a neutral city and a monster lair at
the same distance, the two sea serpents sit in open water (600 m from every capital and harbor, 400 m offshore) at the berths
that level out the mean monster distances; then a seed search scores the rest (goods, areas, what the construction cannot fix)
and keeps the best candidate within the 12% limits. Integer hashing only, so output is
reproducible and independent of the number of worker processes.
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
import check_troy as ct  # noqa: E402

SEED = 1
W, H = 192, 128
TILE_M = 16
DEEP, SHALLOW, BEACH, PLAIN, FOREST, HILL, MOUNTAIN = range(7)
TERRAIN = [("deep_sea", False, False, True), ("shallow_sea", False, False, True),
           ("beach", True, True, False), ("plain", True, True, False), ("forest", True, True, False),
           ("hill", True, False, False), ("mountain", True, False, False)]
FACTIONS = ["sparta", "thebes", "athens", "argo"]
GOODS = ["grain", "bronze", "silver", "favor"]
HOME_NAME = {"sparta": "Lakonian Camp", "thebes": "Cadmea Landing", "athens": "Athenian Emporion",
             "argo": "Argo Harbor"}
CITY_NAMES = ["Zeleia", "Dardania", "Thymbra", "Lyrnessus"]   # assigned by west-east order, east first
WALL_R = 8.5
SERPENT_HOME_M = 600.0       # sea serpents stay this far from every capital and harbor
SERPENT_OFFSHORE_M = 400.0    # and this far from any non-sea tile
SEASONS = ["spring", "summer", "autumn", "winter"]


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


def line4(x0, y0, x1, y1):
    """4-connected tile line (no diagonal gaps, so it blocks 8-neighbour walkers)."""
    pts = [(x0, y0)]
    x, y = x0, y0
    dx, dy = abs(x1 - x0), abs(y1 - y0)
    sx, sy = (1 if x1 > x0 else -1), (1 if y1 > y0 else -1)
    err = dx - dy
    while (x, y) != (x1, y1):
        if 2 * err > -dy and x != x1 and (2 * err >= dy or y == y1):
            err -= dy; x += sx
        else:
            err += dx; y += sy
        pts.append((x, y))
    return pts


def nearest_on_polygon(poly_m, pt):
    """Closest point (rounded to 0.1 m) of the closed polygon `poly_m` to `pt`."""
    best = None
    for k in range(len(poly_m)):
        ax, ay = poly_m[k]
        bx, by = poly_m[(k + 1) % len(poly_m)]
        dx, dy = bx - ax, by - ay
        t = max(0.0, min(1.0, ((pt[0] - ax) * dx + (pt[1] - ay) * dy) / (dx * dx + dy * dy)))
        q = (round(ax + t * dx, 1), round(ay + t * dy, 1))
        d = math.hypot(q[0] - pt[0], q[1] - pt[1])
        if best is None or d < best[0]:
            best = (d, q)
    return best[1]


class Gen:
    def __init__(self, seed):
        self.seed = seed

    def jit(self, tag, amp):
        t = sum((i + 1) * ord(c) for i, c in enumerate(tag))
        return (hash2(t, t * 7 + 3, self.seed + 9001) * 2 - 1) * amp

    def pick(self, cands, tag):
        """Deterministic pick from [(x, y), ...] by hash."""
        return max(cands, key=lambda c: (hash2(c[0], c[1], self.seed + sum(map(ord, tag))), c))

    # ------------------------------------------------------------------ terrain
    def coastx(self, y):
        S = self.seed
        c = (34 + 6 * math.sin(y * 0.05 + self.ph) + 9 * (fbm(y * 0.04, 7.3, S + 11) * 2 - 1)
             + max(0.0, 17 - y) * 3.2)
        return c

    def build_terrain(self):
        S, jit = self.seed, self.jit
        self.ph = jit("ph", 3.0)
        self.tx, self.ty = 113 + jit("tx", 5), 62 + jit("ty", 5)
        self.ida_x = 188 + jit("ix", 3)
        self.ix, self.iy = 9 + jit("tnx", 2.5), 76 + jit("tny", 9)
        for dy in (-7, 0, 7):
            if self.coastx(self.iy + dy) - (self.ix + 6.5) < 9:
                raise ValueError("Tenedos too close to the mainland")
        n = W * H
        terr, hgt = bytearray(n), bytearray(n)
        land = [False] * n
        isl = [False] * n
        for y in range(H):
            cy = self.coastx(y + 0.5)
            for x in range(W):
                fx, fy = x + 0.5, y + 0.5
                nz = fbm(fx * 0.12, fy * 0.12, S + 2) * 2 - 1
                if fx > cy + 2.5 * nz:
                    land[y * W + x] = True
                e = math.hypot((fx - self.ix) / 6.5, (fy - self.iy) / 5.0)
                if e < 1.0 + 0.25 * nz:
                    land[y * W + x] = True
                    isl[y * W + x] = True
        self.land, self.isl = land, isl

        def is_land(x, y):
            return x >= W or y < 0 or y >= H or (x >= 0 and land[y * W + x])   # the map edges are land except in the west
        tx, ty = self.tx, self.ty
        for y in range(H):
            for x in range(W):
                i = y * W + x
                fx, fy = x + 0.5, y + 0.5
                if land[i]:
                    coast = any(not is_land(x + dx, y + dy) for dx, dy in ((1, 0), (-1, 0), (0, 1), (0, -1)))
                    nz = fbm(fx * 0.1, fy * 0.1, S + 1)
                    h = 6 + 70 * max(0.0, nz - 0.35)
                    h += 250 * math.exp(-(((fx - self.ida_x) / 24.0) ** 2 + ((fy - (ty + self.jit("iy", 6))) / 46.0) ** 2))
                    d = math.hypot(fx - tx, fy - ty)
                    h += 55 * math.exp(-(d / 9.0) ** 2)
                    if isl[i]:
                        h = 5 + 14 * nz
                    if coast:
                        t, h = BEACH, min(h, 3)
                    elif d < WALL_R + 2.5:
                        t = PLAIN
                    elif h > 120:
                        t = MOUNTAIN
                    elif h > 48:
                        t = HILL
                    elif hash2(int(fx * 0.35), int(fy * 0.35), S + 3) > 0.5 and fbm(fx * 0.2, fy * 0.2, S + 5) > 0.5:
                        t = FOREST
                    else:
                        t = PLAIN
                    terr[i], hgt[i] = t, int(min(255, h))
                else:
                    near = any(is_land(x + dx, y + dy) for dx in range(-3, 4) for dy in range(-3, 4))
                    terr[i] = SHALLOW if near else DEEP
        self.terr, self.hgt = terr, hgt

    # ------------------------------------------------------------------ overlay: rivers, fords, walls
    def build_overlay(self):
        S, jit = self.seed, self.jit
        ov = bytearray(W * H)
        tx, ty = self.tx, self.ty
        self.river_rows = {}
        rivers = {}
        for name, y0, rid in (("simois", ty - 25 + jit("sy", 3), 1), ("scamander", ty + 25 + jit("cy", 3), 2)):
            tiles, prev = [], None
            for x in range(W - 1, -1, -1):
                yf = y0 + 6 * (fbm(x * 0.03, 5.5 + rid * 9, S + 31) * 2 - 1) + 3 * math.sin(x * 0.11 + rid)
                y = max(1, min(H - 2, int(round(yf))))
                ys = range(min(prev, y), max(prev, y) + 1) if prev is not None else [y]
                stop = False
                for yy in ys:
                    if self.terr[yy * W + x] <= SHALLOW:
                        stop = True
                        break
                    tiles.append((x, yy))
                if stop:
                    break
                prev = y
            rivers[name] = tiles
            rows = {}
            for (x, y) in tiles:
                lo, hi = rows.get(x, (y, y))
                rows[x] = (min(lo, y), max(hi, y))
            self.river_rows[name] = rows
            for (x, y) in tiles:
                ov[y * W + x] = 1
            if len(tiles) < 120:
                raise ValueError("river too short")
            for (x, y) in tiles:
                if math.hypot(x + .5 - tx, y + .5 - ty) < WALL_R + 5:
                    raise ValueError("river through Troy")
        self.rivers = rivers
        # fords: one on one river, two on the other (seeded)
        two = "scamander" if hash2(1, 2, S + 41) > 0.5 else "simois"
        fords = []
        for name, tiles in rivers.items():
            cols = sorted({x for x, _ in tiles})
            lo = max(cols[0] + 12, 40)
            hi = min(cols[-1] - 1, 150)
            if name == two:
                spots = [lo + int((tx - 8 - lo) * hash2(3, 4, S + 43)), int(tx) + 6 + int((hi - tx - 6) * hash2(5, 6, S + 47))]
            else:
                spots = [int(lo + (hi - lo) * (0.2 + 0.6 * hash2(7, 8, S + 53)))]
            for fx in spots:
                fx = max(lo, min(hi, fx))
                fords.append((name, fx))
                for (x, y) in tiles:
                    if abs(x - fx) <= 1:
                        ov[y * W + x] = 3
        self.fords = fords
        # walls: a wobbly polygon around Troy, 3 gates
        nv = 30
        poly = []
        for k in range(nv):
            a = 2 * math.pi * k / nv + self.jit("wa%d" % k, 0.04)
            r = WALL_R * (1 + 0.16 * (fbm(math.cos(a) * 1.7 + 5, math.sin(a) * 1.7 + 5, S + 61) * 2 - 1)) + self.jit("wr%d" % k, 0.5)
            poly.append((tx + r * math.cos(a), ty + r * math.sin(a)))
        poly_m = [(round(px * TILE_M, 1), round(py * TILE_M, 1)) for px, py in poly]
        wall = []
        pts = [(int(round(px)), int(round(py))) for px, py in poly]
        for k in range(nv):
            a, b = pts[k], pts[(k + 1) % nv]
            for p in line4(a[0], a[1], b[0], b[1]):
                if p not in wall:
                    wall.append(p)
        wallset = set(wall)
        a0 = math.pi + self.jit("g0", 0.45)             # Scaean, facing the sea
        a1 = -math.pi / 2 + self.jit("g1", 0.5)         # Dardanian, north
        a2 = math.pi / 4 + self.jit("g2", 0.55)         # Trojan Gate, south-east
        gates = []
        for gid, name, a in (("scaean", "Scaean Gate", a0), ("dardanian", "Dardanian Gate", a1),
                             ("trojan", "Trojan Gate", a2)):
            # the wall point nearest to the ray at angle a
            gx, gy = min(wall, key=lambda p: (abs(((math.atan2(p[1] + .5 - ty, p[0] + .5 - tx) - a + math.pi) % (2 * math.pi)) - math.pi), p))
            # the gate sits exactly ON the wall polygon: project the wall tile's centre onto the
            # nearest polygon edge (the polygon as stored, in metres at 0.1 m); the tile that
            # contains that point is the gate tile.
            pos = nearest_on_polygon(poly_m, ((gx + .5) * TILE_M, (gy + .5) * TILE_M))
            gx, gy = int(pos[0] // TILE_M), int(pos[1] // TILE_M)
            cells = [p for p in wall if math.hypot(p[0] - gx, p[1] - gy) <= 1.6]
            if (gx, gy) not in cells:
                cells.append((gx, gy))
            cells.sort()
            ox = tx + (math.hypot(gx + .5 - tx, gy + .5 - ty) + 2.6) * math.cos(a)
            oy = ty + (math.hypot(gx + .5 - tx, gy + .5 - ty) + 2.6) * math.sin(a)
            gates.append(dict(id=gid, name=name, cells=cells, centre=(gx, gy), approach=(int(ox), int(oy)), angle=a, pos_m=pos))
        for g in gates:
            for c in g["cells"]:
                wallset.discard(c)
        for g in gates:
            if any(math.hypot(g["centre"][0] - o["centre"][0], g["centre"][1] - o["centre"][1]) < 6 for o in gates if o is not g):
                raise ValueError("gates too close")
        for (x, y) in wallset:
            ov[y * W + x] = 4
        for g in gates:
            for (x, y) in g["cells"]:
                ov[y * W + x] = 2
        self.gates, self.wall_poly, self.ov = gates, poly, ov
        self.wall_tiles = len(wallset)

    # ------------------------------------------------------------------ placement
    def grid(self):
        return ct.cost_grid(self.terr, self.ov, W, H)

    def place(self):
        S, jit = self.seed, self.jit
        terr, ov = self.terr, self.ov
        tx, ty = int(self.tx), int(self.ty)
        grid = self.grid()
        self.gridc = grid
        dT = ct.dijkstra(W, H, grid, [(tx, ty)])
        if dT[(ty) * W + tx] != 0:
            raise ValueError("bad Troy centre")
        # distance to the nearest beach (4-connected over land) for the coastal homes
        bd = [10 ** 6] * (W * H)
        q = deque()
        for i in range(W * H):
            if terr[i] == BEACH and not self.isl[i]:
                bd[i] = 0
                q.append(i)
        while q:
            i = q.popleft()
            x, y = i % W, i // W
            for dx, dy in ((1, 0), (-1, 0), (0, 1), (0, -1)):
                nx, ny = x + dx, y + dy
                if 0 <= nx < W and 0 <= ny < H and self.land[ny * W + nx] and bd[ny * W + nx] > bd[i] + 1:
                    bd[ny * W + nx] = bd[i] + 1
                    q.append(ny * W + nx)
        sim, sca = self.river_rows["simois"], self.river_rows["scamander"]

        def zone(coastal, north):
            out = []
            for y in range(4, H - 4):
                for x in range(28, 168):
                    i = y * W + x
                    if terr[i] not in ((PLAIN,) if coastal else (PLAIN, FOREST)) or ov[i] or dT[i] == math.inf or self.isl[i]:
                        continue
                    if coastal and not (2 <= bd[i] <= 7 and x < 95):
                        continue
                    if not coastal and not (60 <= x <= 172 and bd[i] >= 9):
                        continue
                    if north:
                        r = sim.get(x)
                        if r is None or y >= r[0] - 6:
                            continue
                    else:
                        r = sca.get(x)
                        if r is None or y <= r[1] + 6:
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
            z = sorted(dT[y * W + x] for x, y in zones[f])
            if len(z) < 40:
                raise ValueError(f"zone of {f} too small")
            bands.append((z[int(len(z) * 0.02)], z[int(len(z) * 0.98) - 1]))
        lo, hi = max(b[0] for b in bands), min(b[1] for b in bands)
        if hi - lo < 1.0:
            raise ValueError("no common Troy distance for the four homes")
        D = lo + (hi - lo) * (0.35 + 0.3 * hash2(15, 16, S + 79))
        placed = []   # (x, y) of every thing already placed, for separation
        self.D = D

        def far(p, d):
            return all(math.hypot(p[0] - q[0], p[1] - q[1]) >= d for q in placed)
        tcent = (self.tx, self.ty)
        placed.append(tcent)
        caps = {}
        for f in FACTIONS:
            for tol in (1.0, 2.0, 3.5):
                c = [p for p in zones[f] if abs(dT[p[1] * W + p[0]] - D) <= tol and far(p, 24)]
                if c:
                    break
            if not c:
                raise ValueError(f"no home tile for {f}")
            caps[f] = self.pick(c, "home" + f)
            placed.append(caps[f])
        self.caps = caps
        dh = {f: ct.dijkstra(W, H, grid, [caps[f]]) for f in FACTIONS}
        # the Achaean beachhead on the shore between the rivers
        yc = int(ty + jit("cyc", 7))
        cands = [(x, y) for y in range(yc - 6, yc + 7) for x in range(30, 80)
                 if terr[y * W + x] == PLAIN and 3 <= bd[y * W + x] <= 5 and not ov[y * W + x] and dT[y * W + x] < math.inf]
        if not cands:
            raise ValueError("no beachhead")
        self.camp = self.pick(cands, "camp")
        placed.append(self.camp)
        # one neutral city per home at the same foot distance, then one monster lair per home
        Dc = 30 + 8 * hash2(17, 18, S + 83)
        cities = []
        for f in FACTIONS:
            for tol in (1.0, 2.0, 3.5):
                c = [(x, y) for y in range(4, H - 4) for x in range(30, 170)
                     if terr[y * W + x] in (PLAIN, FOREST) and not ov[y * W + x] and not self.isl[y * W + x]
                     and abs(dh[f][y * W + x] - Dc) <= tol and dT[y * W + x] >= 18 and far((x, y), 14)
                     and all(dh[o][y * W + x] >= Dc + 4 - tol for o in FACTIONS if o != f)]
                if c:
                    break
            if not c:
                raise ValueError(f"no city for {f}")
            p = self.pick(c, "city" + f)
            cities.append(p)
            placed.append(p)
        self.cities = cities
        Lc = 36 + 8 * hash2(19, 20, S + 89)
        lairs = {}
        for f in FACTIONS:
            for tol in (1.0, 2.0, 3.5):
                c = [(x, y) for y in range(4, H - 4) for x in range(30, 170)
                     if terr[y * W + x] in (PLAIN, FOREST, HILL) and not ov[y * W + x] and not self.isl[y * W + x]
                     and abs(dh[f][y * W + x] - Lc) <= tol and dT[y * W + x] >= 14 and far((x, y), 10)
                     and all(dh[o][y * W + x] >= Lc + 4 - tol for o in FACTIONS if o != f)]
                if c:
                    break
            if not c:
                raise ValueError(f"no lair for {f}")
            lairs[f] = self.pick(c, "lair" + f)
            placed.append(lairs[f])
        self.lairs = lairs

    # ------------------------------------------------------------------ regions
    def render_regions(self):
        S, jit = self.seed, self.jit
        tx, ty = self.tx, self.ty
        order = sorted(range(4), key=lambda k: -self.cities[k][0])      # easternmost first
        self.city_ids = {}
        defs = []

        def add(id, name, kind, seed, weight, goods, **extra):
            defs.append(dict(id=id, name=name, kind=kind, seed=seed, weight=weight, goods=goods, **extra))
        add("troy", "Troy (Ilion)", "siege_city", (tx, ty), 1.0, dict(grain=2, bronze=2, silver=1, favor=4),
            note="Walled neutral city on its hill. Whoever holds it when the walls fall takes the prize.")
        add("achaean_camp", "Achaean Beachhead", "beachhead", self.camp, 0.6, dict(grain=1, bronze=0, silver=0, favor=2),
            note="The ships drawn up on the shore; the first foothold for the sea factions.")
        for f in FACTIONS:
            add(f"home_{f}", HOME_NAME[f], "home", self.caps[f], 1.0, dict(grain=3, bronze=1, silver=1, favor=0), faction=f)
        for rank, k in enumerate(order):
            cid = CITY_NAMES[rank].lower()
            add(cid, CITY_NAMES[rank], "neutral_city", self.cities[k], 1.0, dict(grain=3, bronze=0, silver=1, favor=1))
        add("tenedos", "Tenedos", "island_city", (self.ix, self.iy), 1.0, dict(grain=1, bronze=0, silver=3, favor=1),
            note="Island city off the shore; reached by ship only.")
        add("ida", "Mount Ida", "mountain", (self.ida_x - 14, ty + jit("iy2", 6)), 1.3, dict(grain=0, bronze=4, silver=3, favor=0))
        add("simois_vale", "Simois Vale", "wild", (tx + 4, max(10.0, ty - 44 + jit("wn", 4))), 1.0, dict(grain=1, bronze=1, silver=0, favor=1))
        add("scamander_flats", "Scamander Flats", "wild", (tx + 4, min(H - 10.0, ty + 44 + jit("ws", 4))), 1.0, dict(grain=1, bronze=1, silver=0, favor=1))
        sea_ids = ["sea_hellespont", "sea_aegean"]
        self.defs = defs
        self.region_ids = [d["id"] for d in defs] + sea_ids
        ridx = {rid: i for i, rid in enumerate(self.region_ids)}
        self.ridx = ridx
        land, terr = self.land, self.terr
        for _ in range(4):
            self._voronoi()
            tiles = {d["id"]: sum(1 for v in self.region if v == ridx[d["id"]]) for d in defs}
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
                if self.isl[i]:
                    region[i] = ridx["tenedos"]
                elif self.land[i]:
                    if math.hypot(fx - tx, fy - ty) <= WALL_R + 2.5:
                        region[i] = ridx["troy"]
                        continue
                    best, bd = None, 1e9
                    for d in defs:
                        if d["id"] == "tenedos":
                            continue
                        sx, sy = d["seed"]
                        v = math.hypot(fx - sx, fy - sy) / d["weight"]
                        if v < bd:
                            best, bd = d, v
                    region[i] = ridx[best["id"]]
                else:
                    region[i] = ridx["sea_hellespont" if y < 36 else "sea_aegean"]
        self.region = region

    # ------------------------------------------------------------------ roads (A* from every home to Troy)
    def roads(self):
        tx, ty = int(self.tx), int(self.ty)
        parent = [-1] * (W * H)
        ct.dijkstra(W, H, self.gridc, [(tx, ty)], parent)
        starts = list(self.caps.values()) + [self.camp]
        for (x, y) in starts:
            i = y * W + x
            while i != -1 and i != ty * W + tx:
                if self.ov[i] == 0:
                    self.ov[i] = 2
                i = parent[i]

    # ------------------------------------------------------------------ monsters and lanes
    def snap_walk(self, x, y, rad=3):
        best = None
        for dy in range(-rad, rad + 1):
            for dx in range(-rad, rad + 1):
                nx, ny = int(x) + dx, int(y) + dy
                if 0 <= nx < W and 0 <= ny < H and self.terr[ny * W + nx] >= BEACH and self.ov[ny * W + nx] in (0, 2, 3):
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

    def sea_pos(self, y):
        cx = self.coastx(y + 0.5)
        x = max(2, int(cx) - 6)
        if self.terr[y * W + x] > SHALLOW:
            raise ValueError("serpent berth is not water")
        return (x, y)

    def monsters(self, tm):
        tm_ = lambda p: [round((p[0] + 0.5) * TILE_M, 1), round((p[1] + 0.5) * TILE_M, 1)]
        S, jit = self.seed, self.jit
        tx, ty = int(self.tx), int(self.ty)
        sca = self.river_rows["scamander"]
        xcands = []
        for xc in range(int(tx) - 30, int(tx) + 31, 3):
            row = sca.get(xc)
            if row is not None:
                xcands.append((xc, (row[0] + row[1]) // 2))
        if not xcands:
            raise ValueError("no Scamander near Troy")
        # Chimaera: a mountain tile on Ida
        tgt = (self.ida_x - 16, ty + jit("chy", 14))
        cands = [(x, y) for y in range(H) for x in range(W) if self.terr[y * W + x] == MOUNTAIN and not self.ov[y * W + x]]
        if not cands:
            raise ValueError("no mountain for the Chimaera")
        chim = min(cands, key=lambda p: (math.hypot(p[0] - tgt[0], p[1] - tgt[1]), p))
        # Porkes and Ketos: open-water berths. Each must be at least SERPENT_HOME_M from every capital and harbor
        # and SERPENT_OFFSHORE_M from any non-sea tile (so it sits in deep water); among those, the north and
        # south berths are chosen so that each home's mean monster distance evens out.
        caps = {f: ((self.caps[f][0] + .5) * TILE_M, (self.caps[f][1] + .5) * TILE_M) for f in FACTIONS}
        keep = list(caps.values()) + [(h[0], h[1]) for h in getattr(self, "harbors", [])]
        yc = self.camp[1]
        near = deque()
        land_d = [-1] * (W * H)
        for i, t in enumerate(self.terr):
            if t > SHALLOW:
                land_d[i] = 0
                near.append(i)
        while near:                      # chessboard-free 4-neighbour flood: tiles to the nearest land
            i = near.popleft()
            x, y = i % W, i // W
            for nx, ny in ((x + 1, y), (x - 1, y), (x, y + 1), (x, y - 1)):
                if 0 <= nx < W and 0 <= ny < H and land_d[ny * W + nx] < 0:
                    land_d[ny * W + nx] = land_d[i] + 1
                    near.append(ny * W + nx)
        sea_n, sea_s = [], []
        for y in range(max(2, yc - 60), min(H - 2, yc + 61), 2):
            for x in range(2, W // 2, 2):
                i = y * W + x
                if self.terr[i] != DEEP or land_d[i] < 0 or land_d[i] * TILE_M < SERPENT_OFFSHORE_M:
                    continue
                p = tm_((x, y))
                if min(math.hypot(p[0] - k[0], p[1] - k[1]) for k in keep) < SERPENT_HOME_M:
                    continue
                (sea_n if y < yc else sea_s).append(((x, y), p))
        best = None
        for xanthus in xcands:
            base = [tm_(xanthus), tm_(chim)]
            for p1, m1 in sea_n:
                for p2, m2 in sea_s:
                    ps = base + [m1, m2]
                    means = [sum(math.hypot(p[0] - c[0], p[1] - c[1]) for p in ps) / 4 for c in caps.values()]
                    sp = (max(means) - min(means)) / max(means)
                    key = (round(sp, 4), xanthus[0], p1[1], p2[1], p1[0], p2[0])
                    if best is None or key < best[0]:
                        best = (key, p1, p2, xanthus)
        if best is None:
            raise ValueError("no serpent berths")
        xanthus = best[3]
        porkes, ketos = best[1], best[2]
        lairf = self.lairs
        mons = [
            dict(id="xanthus", tier="legend", species="river_god", behavior="river_god_xanthus", home="scamander", position=tm_(xanthus),
                 layer="surface", reward=["river_crown", "kleos_big", "ford_mastery"],
                 note="The river-god of the Scamander, roused by the war. Floods the fords while he lives."),
            dict(id="chimaera", tier="heroic", species="chimaera", behavior="chimera", home="ida", position=tm_(chim), layer="surface",
                 reward=["fire_relic", "kleos_medium"], note="Lion, goat and serpent on the slopes of Ida."),
            dict(id="porkes", tier="heroic", species="sea_serpent", behavior="cetus_sea_beast", home="sea_hellespont" if porkes[1] < 36 else "sea_aegean",
                 position=tm_(porkes), layer="sea", reward=["lane_open", "kleos_medium"],
                 note="Sea serpent north of the beachhead. Twin of Ketos; the lanes to the camp are only safe if both are down."),
            dict(id="ketos", tier="heroic", species="sea_serpent", behavior="cetus_sea_beast", home="sea_hellespont" if ketos[1] < 36 else "sea_aegean",
                 position=tm_(ketos), layer="sea", reward=["lane_open", "kleos_medium"],
                 note="Sea serpent south of the beachhead."),
        ]
        # (id, species, behavior entry in assets/behavior, roams a loop, loop phase)
        spec = {"athens": ("harpies_cliff", "harpy_flock", "harpy_flock_roost", False, 0.0),
                "argo": ("crabs_marsh", "giant_crab", "giant_crab_karkinos", False, 0.0),
                "sparta": ("wolves_ida", "wolf_pack", "wolf_pack_wolf", True, 0.5),
                "thebes": ("harpies_ida", "harpy_flock", "harpy", True, 2.1)}
        for f in FACTIONS:
            mid, sp, beh, roam, ph = spec[f]
            p = lairf[f]
            m = dict(id=mid, tier="minor", species=sp, behavior=beh, home=f"lair_{f}", position=tm_(p), layer="surface",
                     reward=["favor_small"], note="Neutral lair, one near each home so no faction has the legends to itself.")
            if roam:
                m["route"] = [tm_(q) for q in self.loop(p[0], p[1], 6, 5, 6, ph)]
                m["route_closed"] = True
                m["start_index"] = "seeded"
                m["seed"] = seedutil.monster_seed(S, mid)  # base seed; runtime: splitmix64(base ^ match_seed)
            mons.append(m)
        return mons

    def lanes(self, regions_by_id):
        tmid = lambda p: [round((p[0] + 0.5) * TILE_M, 1), round((p[1] + 0.5) * TILE_M, 1)]
        terr = self.terr

        def beach(rid, to):
            ri = self.ridx[rid]
            best = None
            for y in range(H):
                for x in range(W):
                    if self.region[y * W + x] == ri and terr[y * W + x] == BEACH:
                        d = (math.hypot(x - to[0], y - to[1]), y, x)
                        if best is None or d < best:
                            best = d
            if best is None:
                raise ValueError(f"{rid} has no beach")
            return (best[2], best[1])

        def sea_nbrs(p):
            return [(p[0] + dx, p[1] + dy) for dx in (-1, 0, 1) for dy in (-1, 0, 1)
                    if 0 <= p[0] + dx < W and 0 <= p[1] + dy < H and terr[(p[1] + dy) * W + p[0] + dx] <= SHALLOW]

        def sail(a, b):
            goal = set(sea_nbrs(b))
            prev, dq = {}, deque()
            for s in sea_nbrs(a):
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
                        if (dx or dy) and n not in prev and 0 <= n[0] < W and 0 <= n[1] < H and terr[n[1] * W + n[0]] <= SHALLOW:
                            if dx and dy and (terr[c[1] * W + n[0]] > SHALLOW or terr[n[1] * W + c[0]] > SHALLOW):
                                continue
                            prev[n] = c
                            dq.append(n)
            if end is None:
                raise ValueError("no sea route")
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
        camp_c = self.camp
        ends = [("home_athens", "achaean_camp"), ("home_argo", "achaean_camp"),
                ("home_athens", "tenedos"), ("home_argo", "tenedos"), ("achaean_camp", "tenedos")]
        for i, (ra, rb) in enumerate(ends):
            ca = tuple(int(v / TILE_M) for v in regions_by_id[ra]["center"])
            cb = tuple(int(v / TILE_M) for v in regions_by_id[rb]["center"])
            pa, pb = beach(ra, cb), beach(rb, ca)
            pts = [pa] + sail(pa, pb) + [pb]
            wp = [tmid(p) for p in pts]
            length = sum(math.hypot(wp[j + 1][0] - wp[j][0], wp[j + 1][1] - wp[j][1]) for j in range(len(wp) - 1))
            mid = pts[len(pts) // 2]
            out.append(dict(id=f"lane_{i}", a=ra, b=rb, sea="sea_hellespont" if mid[1] < 36 else "sea_aegean",
                            length_m=round(length), waypoints=wp))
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
        stats = {rid: dict(tiles=0, sx=0.0, sy=0.0, coast=False) for rid in rids}
        adj = {rid: set() for rid in rids}
        for y in range(H):
            for x in range(W):
                rid = rids[region[y * W + x]]
                s = stats[rid]
                s["tiles"] += 1; s["sx"] += x + 0.5; s["sy"] += y + 0.5
                for dx, dy in ((1, 0), (0, 1)):
                    nx, ny = x + dx, y + dy
                    if nx < W and ny < H:
                        o = rids[region[ny * W + nx]]
                        if o != rid:
                            adj[rid].add(o); adj[o].add(rid)
                if terr[y * W + x] == BEACH:
                    s["coast"] = True
        tile_m = lambda t: [round(t[0] * TILE_M, 1), round(t[1] * TILE_M, 1)]

        def snap(d):
            sx, sy = d["seed"]
            ok = (PLAIN, FOREST, HILL, MOUNTAIN) if d["kind"] == "mountain" else (PLAIN, FOREST, HILL)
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
        regions = []
        centers = {}
        for d in self.defs:
            s = stats[d["id"]]
            if d["kind"] == "home":
                c = (self.caps[d["faction"]][0] + 0.5, self.caps[d["faction"]][1] + 0.5)
            elif d["kind"] == "siege_city":
                c = (int(self.tx) + 0.5, int(self.ty) + 0.5)
            elif d["kind"] in ("neutral_city", "beachhead"):
                p = self.camp if d["kind"] == "beachhead" else d["seed"]
                c = (p[0] + 0.5, p[1] + 0.5)
            else:
                c = snap(d)
            centers[d["id"]] = c
            e = dict(id=d["id"], index=ridx[d["id"]], name=d["name"], kind=d["kind"], center=tile_m(c),
                     tiles=s["tiles"], coastal=s["coast"], neighbors=sorted(adj[d["id"]]), goods=d["goods"])
            for k in ("faction", "note"):
                if k in d:
                    e[k] = d[k]
            regions.append(e)
        for sid, name in (("sea_hellespont", "Hellespont"), ("sea_aegean", "Aegean Sea")):
            s = stats[sid]
            if not s["tiles"]:
                raise ValueError("empty sea")
            regions.append(dict(id=sid, index=ridx[sid], name=name, kind="sea",
                                center=tile_m((s["sx"] / s["tiles"], s["sy"] / s["tiles"])), tiles=s["tiles"],
                                coastal=True, neighbors=sorted(adj[sid]), goods=dict(grain=0, bronze=0, silver=0, favor=0)))
        by_id = {r["id"]: r for r in regions}
        for f in FACTIONS:
            if by_id[f"home_{f}"]["tiles"] < 300:
                raise ValueError("home region too small")

        def nearest_beach(rid, to):
            best = None
            for y in range(H):
                for x in range(W):
                    if rids[region[y * W + x]] == rid and terr[y * W + x] == BEACH:
                        k = (math.hypot(x + .5 - to[0], y + .5 - to[1]), y, x)
                        if best is None or k < best:
                            best = k
            return None if best is None else (best[2] + 0.5, best[1] + 0.5)
        homes = {}
        for f in FACTIONS:
            c = by_id[f"home_{f}"]["center"]
            b = nearest_beach(f"home_{f}", (c[0] / TILE_M, c[1] / TILE_M))
            if f in ("athens", "argo") and b is None:
                raise ValueError(f"{f} has no coast")
            if f in ("athens", "argo") and math.hypot(b[0] - c[0] / TILE_M, b[1] - c[1] / TILE_M) > 9:
                raise ValueError(f"{f} harbor too far")
            homes[f] = dict(region=f"home_{f}", capital=c, spawn_radius_m=40,
                            harbor=tile_m(b) if b else None,
                            note="capital is where the city-builder/RTS core sits; harbor is where ships dock (null: inland home)")
        lanes = self.lanes(by_id)
        self.harbors = [h["harbor"] for h in homes.values() if h["harbor"]]
        mons = self.monsters(TILE_M)
        sg = []
        tx, ty = self.tx, self.ty
        for g in self.gates:
            gx, gy = g["centre"]
            sg.append(dict(id=g["id"], name=g["name"], position=list(g["pos_m"]),
                           approach=tile_m((g["approach"][0] + .5, g["approach"][1] + .5)),
                           facing_deg=round(math.degrees(g["angle"]) % 360, 1), width_tiles=3,
                           tiles=[list(c) for c in g["cells"]]))
        season_ticks = 21600
        siege = dict(
            city="troy", region="troy", center=tile_m((int(tx) + .5, int(ty) + .5)),
            walls=dict(polygon=[tile_m(p) for p in self.wall_poly], tiles=self.wall_tiles, overlay_value=4,
                       height_m=12, note="Wall tiles are overlay 4 (they block foot units like cliffs); the gate cells are road (2)."),
            gates=sg,
            timer=dict(tick_hz=60, season_ticks=season_ticks, seasons=SEASONS, start_season="spring",
                       fall_after_seasons=3, fall_tick=3 * season_ticks,
                       breach_stages_tick=[int(3 * season_ticks * 0.5), int(3 * season_ticks * 0.75), int(3 * season_ticks * 0.9)],
                       guess=True,
                       note="GUESS: a season is 6 minutes at 60 Hz, the walls fall at the end of autumn (18 minutes), "
                            "and crack in three public stages at 50%, 75% and 90%."),
            prize=dict(kleos=60, guess=True, relic="palladion",
                       holder_rule="the faction with the most control of region 'troy' at fall_tick (ties: nobody)",
                       note="GUESS: 60 Kleos is 40% of proto0's goal of 150, so holding Troy decides a match but does not end it alone. "
                            "Holding it earlier pays nothing, which is what forces the alliances and then the betrayal."))
        layers = {}
        for name, data in (("terrain", terr), ("height", self.hgt), ("region", region)):
            layers[name] = dict(file=f"{name}.bin", bytes_per_tile=1, sha256=hashlib.sha256(data).hexdigest())
        return dict(
            format=1, id="troy_proto", name="Plain of Troy (prototype)", seed=S, symmetry="none",
            size_tiles=[W, H], tile_m=TILE_M, size_m=[W * TILE_M, H * TILE_M],
            axes="x east, y south, metres from north-west corner; height in metres",
            layers=layers,
            overlay=dict(file="overlay.bin", bytes_per_tile=1, sha256=hashlib.sha256(ov).hexdigest(),
                         values={"0": "none", "1": "river", "2": "road", "3": "ford", "4": "cliff or wall"}),
            terrain_types=[dict(id=i, name=n, walkable=w, buildable=b, sailable=s) for i, (n, w, b, s) in enumerate(TERRAIN)],
            factions=FACTIONS, goods=GOODS, regions=regions, homes=homes, sea_lanes=lanes,
            monsters=mons, hazards=[], siege=siege,
            rivers=[dict(id=n, name=("Simois" if n == "simois" else "Scamander"), tiles=len(t),
                         mouth=tile_m((t[-1][0] + .5, t[-1][1] + .5))) for n, t in self.rivers.items()],
            fords=[dict(river=n, column=fx, x_m=fx * TILE_M + 8) for n, fx in self.fords])


# ---------------------------------------------------------------------- search
def evaluate(seed):
    g = Gen(seed)
    try:
        doc = g.build()
        f = ct.fairness(doc, g.terr, g.ov)
    except ValueError as e:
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
    keys = ["troy_path", "city_path", "lair_path", "goods_nearest", "monster_mean_m", "home_area_tiles"]
    print("seed  score   ok  " + " ".join(k[:9].rjust(9) for k in keys))
    for t in sorted(table, key=lambda t: (t["score"] is None, t["score"] or 0))[:24]:
        sp = t.get("spreads")
        cells = " ".join(f"{sp[k]:9.1%}" for k in keys) if sp else t.get("note", "")
        print(f"{t['seed']:4d} {t['score'] if t['score'] is not None else float('nan'):6.3f}  "
              f"{'Y' if t['ok'] else 'n'}{'*' if t['seed'] == chosen else ' '} {cells}")


PALETTE = {DEEP: (20, 52, 96), SHALLOW: (52, 110, 150), BEACH: (222, 205, 150), PLAIN: (120, 160, 80),
           FOREST: (62, 112, 62), HILL: (150, 140, 90), MOUNTAIN: (130, 126, 122)}


def write_preview(path, terr, hgt, region, ov, doc, scale=5):
    w, h = W * scale, H * scale
    px = bytearray(w * h * 3)

    def put(x, y, c):
        if 0 <= x < w and 0 <= y < h:
            o = (y * w + x) * 3
            px[o:o + 3] = bytes(c)
    ovc = {1: (40, 90, 200), 2: (150, 110, 70), 3: (240, 220, 90), 4: (60, 50, 50)}
    for y in range(H):
        for x in range(W):
            i = y * W + x
            c = PALETTE[terr[i]]
            sh = 1.0 + (hgt[i] - 60) / 600.0 if terr[i] >= BEACH else 1.0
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
        if r["kind"] in ("neutral_city", "island_city", "beachhead"):
            dot(*r["center"], (255, 255, 255), 3)
        if r["kind"] == "siege_city":
            dot(*r["center"], (255, 90, 90), 4)
    for g in doc["siege"]["gates"]:
        dot(*g["position"], (255, 255, 0), 2)
    for m in doc["monsters"]:
        dot(*m["position"], (0, 0, 0), 3)
    for lane in doc["sea_lanes"]:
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
    f = ct.fairness(doc, g.terr, g.ov)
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
    seed, n, out, jobs = SEED, 192, None, min(os.cpu_count() or 1, 8)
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
    out = out or os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "..", "maps", "troy_proto")
    os.makedirs(out, exist_ok=True)
    main(out, seed, n, jobs)
