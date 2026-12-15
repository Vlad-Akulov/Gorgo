#!/usr/bin/env python3
"""gen_sites.py - building plots and static cover for a Gorgo map (writes sites.json, format 1).

Usage:  gen_sites.py [--map DIR] [--out DIR] [--preview PNG | --no-preview]
        (default map: maps/crete_proto; --out default: the map dir; preview default /tmp/sites_<map dir>.png)

Pipeline order: gen_crete, gen_water_roads, gen_sites, gen_scatter (scatter keeps clear of sites.json).
Reads terrain.bin, height.bin, region.bin, overlay.bin and map.json. Everything is integer arithmetic
(an integer hash, integer slopes, integer polygon tests), no mirror symmetry of any kind. The schema, the
balance rules and the pocket mapping are in docs/world-sites.md.

(a) Plots: axis aligned square footprints (12 / 24 / 48 m) on flat buildable ground with no river, cliff,
    wall, road or ford tile under them, at least 4 m apart. Per site class every site gets the same count
    per size class (the minimum the worst site can host, capped at the class target), so no faction is
    cramped. Docks sit on beach tiles next to sailable water. Troy gets plots inside its walls and one
    siege camp per home on the ring outside.
(b) Cover: low walls, fences, rubble, ruins, boulders and olive clumps near settlements, fords, gates,
    lairs and roads, plus a fill whose density depends on the region class. Never inside 20 m of a lair.
    The cover count within 200 m of the four capitals is equalised exactly.
"""
import argparse
import hashlib
import json
import math
import os

import numpy as np

TILE = 16
M32 = 0xFFFFFFFF
LAIR_CLEAR_DM = 200          # no cover within 20 m of a lair centre
LAIR_PLOT_CLEAR_M = 30       # no plot within 30 m of a lair centre
PLOT_GAP_M = 4
HOME_DISK_M = 200
SNAP_MAX_M = 200            # a shrine / mine / camp anchor moves at most this far to find buildable ground
SIZES = {"small": 12, "medium": 24, "large": 48}
# max smoothed slope in percent under the whole footprint
SLOPE_LIMIT = {"small": 32, "medium": 26, "large": 20}
ALLOWED = {"small": (2, 3, 4), "medium": (2, 3), "large": (2, 3)}   # terrain ids

# class: (large, medium, small targets, nominal radius m, clearance from the anchor m, balanced across the class)
CLASSES = {
    "home": (3, 8, 16, 260, 44, True),
    "centre": (4, 10, 20, 300, 24, False),
    "neutral": (2, 6, 12, 240, 24, True),
    "island": (0, 2, 5, 120, 16, False),
    "port": (1, 3, 8, 220, 24, True),
    "camp": (0, 4, 10, 200, 24, False),
    "shrine": (0, 1, 4, 120, 12, False),
    "mine": (0, 1, 3, 120, 12, False),
    "troy_inner": (3, 10, 24, 160, 20, False),
    "troy_camp": (1, 6, 14, 150, 0, True),
}
DOCKS = {"home": 4, "port": 6, "camp": 6, "neutral": 3, "centre": 3, "shrine": 2}   # per harbor
DOCK_REACH_M = 40            # archipelago: docks within 40 m of their harbor

COVER = {  # kind: (w range dm, d range dm, h range dm)
    "low_wall": ((30, 80), (6, 8), (8, 10)),
    "fence": ((40, 100), (2, 3), (10, 12)),
    "rubble": ((20, 40), (20, 40), (6, 9)),
    "olive_clump": ((40, 60), (40, 60), (25, 35)),
    "ruin_wall": ((30, 70), (6, 10), (20, 28)),
    "ruin_block": ((25, 40), (25, 40), (16, 22)),
    "boulder": ((16, 28), (16, 24), (12, 20)),
}
CTX_RANK = {"gate": 0, "lair": 1, "ford": 2, "settle": 3, "road": 4, "fill": 5}
MIX = {  # context -> weighted kinds
    "settle": (("low_wall", 25), ("fence", 20), ("ruin_block", 10), ("ruin_wall", 10), ("rubble", 10),
               ("olive_clump", 15), ("boulder", 10)),
    "ford": (("boulder", 30), ("low_wall", 25), ("olive_clump", 25), ("rubble", 20)),
    "gate": (("ruin_wall", 30), ("low_wall", 30), ("boulder", 20), ("rubble", 20)),
    "lair": (("boulder", 40), ("ruin_block", 20), ("rubble", 20), ("ruin_wall", 20)),
    "road": (("low_wall", 25), ("boulder", 20), ("olive_clump", 20), ("fence", 15), ("rubble", 10),
             ("ruin_block", 10)),
    "fill_open": (("olive_clump", 25), ("low_wall", 20), ("ruin_block", 15), ("ruin_wall", 10),
                  ("fence", 15), ("rubble", 15)),
    "fill_rock": (("boulder", 70), ("rubble", 15), ("ruin_block", 15)),
}
# region class -> (settle ring multiplier in percent, road marker spacing m, fill density per km2)
RCLASS = {"centre": (250, 56, 900), "neutral": (150, 80, 600), "port": (120, 80, 450), "camp": (120, 80, 450),
          "island": (100, 80, 400), "home": (100, 110, 420), "wild": (60, 130, 300), "mountain": (60, 130, 350)}
SETTLE_BASE = {"home": 36, "centre": 60, "neutral": 36, "island": 12, "port": 24, "camp": 20, "shrine": 10,
               "mine": 10, "troy_inner": 48, "troy_camp": 18}


# --------------------------------------------------------------------------- hash
class Hasher:
    def __init__(self, seed):
        self.seed = seed & M32

    def __call__(self, a, b=0, c=0):
        """Integer hash to 32 bits; a, b, c are ints or int64 arrays (below 2**21)."""
        a, b, c = (np.asarray(v, dtype=np.int64) for v in (a, b, c))
        x = (a * 0x9E3779B1 + b * 0x85EBCA77 + c * 0xC2B2AE3D + self.seed * 0x27D4EB2F) & M32
        x ^= x >> 15
        x = (x * 0x2C1B3C6D) & M32
        x ^= x >> 12
        x = (x * 0x297A2D39) & M32
        x ^= x >> 15
        return x


def sha(path):
    return hashlib.sha256(open(path, "rb").read()).hexdigest()


# --------------------------------------------------------------------------- world
class World:
    def __init__(self, base):
        self.base = base
        self.doc = json.load(open(os.path.join(base, "map.json")))
        d = self.doc
        self.W, self.H = d["size_tiles"]
        rd = lambda n: np.fromfile(os.path.join(base, n + ".bin"), np.uint8).reshape(self.H, self.W)
        self.terr, self.hgt, self.reg, self.ov = rd("terrain"), rd("height"), rd("region"), rd("overlay")
        self.src = {n: sha(os.path.join(base, n + ".bin")) for n in ("terrain", "height", "region", "overlay")}
        self.map_sha = sha(os.path.join(base, "map.json"))
        self.h = Hasher(d["seed"] * 7919 + 17)
        self.rid = {r["index"]: r["id"] for r in d["regions"]}
        self.regions = {r["id"]: r for r in d["regions"]}
        self.rindex = {r["id"]: r["index"] for r in d["regions"]}
        hh = self.hgt.astype(np.int32)
        p = np.pad(hh, 1, mode="edge")
        sm = sum(p[1 + dy:1 + dy + self.H, 1 + dx:1 + dx + self.W] for dy in (-1, 0, 1) for dx in (-1, 0, 1)) // 9
        q = np.pad(sm, 1, mode="edge")
        gx = ((q[1:-1, 2:] - q[1:-1, :-2]) * 100 // (2 * TILE)).astype(np.int64)
        gy = ((q[2:, 1:-1] - q[:-2, 1:-1]) * 100 // (2 * TILE)).astype(np.int64)
        self.slope = np.sqrt(gx * gx + gy * gy).astype(np.int64)
        self.prefix = {}
        for s, name in ((12, "small"), (24, "medium"), (48, "large")):
            ok = np.isin(self.terr, ALLOWED[name]) & (self.ov == 0) & (self.slope <= SLOPE_LIMIT[name])
            self.prefix[s] = self._prefix(~ok)
        self.cover_ok = np.isin(self.terr, (2, 3, 5, 6)) & (self.ov == 0)
        self.islands = "storms" in d          # archipelago: separate land masses, harbors and docks
        self.lairs = self._lairs()
        self.avoid = self._avoid()
        self.rclass = {r["id"]: self._rclass(r) for r in d["regions"] if r["kind"] not in ("sea", "lake")}

    def _prefix(self, bad):
        P = np.zeros((self.H + 1, self.W + 1), np.int32)
        P[1:, 1:] = np.cumsum(np.cumsum(bad.astype(np.int32), 0), 1)
        return P

    @staticmethod
    def _rclass(r):
        return {"home": "home", "sacred_polis": "centre", "centre_city": "centre", "siege_city": "centre",
                "neutral_polis": "neutral", "neutral_city": "neutral", "island_city": "island", "port": "port",
                "legend_island": "centre", "shrine": "island",
                "beachhead": "camp", "wild": "wild", "mountain": "mountain"}.get(r["kind"], "wild")

    def tile_at(self, x_m, y_m):
        return min(max(int(x_m) // TILE, 0), self.W - 1), min(max(int(y_m) // TILE, 0), self.H - 1)

    def region_of(self, x_m, y_m):
        tx, ty = self.tile_at(x_m, y_m)
        return self.rid.get(int(self.reg[ty, tx]))

    def fits(self, s, cx, cy):
        """Vector: the footprint of size s centred at (cx, cy) metres has no bad tile under it."""
        hs = s // 2
        x0, x1 = (cx - hs) // TILE, (cx + hs - 1) // TILE
        y0, y1 = (cy - hs) // TILE, (cy + hs - 1) // TILE
        inb = (x0 >= 0) & (y0 >= 0) & (x1 < self.W) & (y1 < self.H)
        x0c, y0c = np.clip(x0, 0, self.W - 1), np.clip(y0, 0, self.H - 1)
        x1c, y1c = np.clip(x1, 0, self.W - 1), np.clip(y1, 0, self.H - 1)
        P = self.prefix[s]
        bad = P[y1c + 1, x1c + 1] - P[y0c, x1c + 1] - P[y1c + 1, x0c] + P[y0c, x0c]
        return inb & (bad == 0)

    def _avoid(self):
        """Lairs plus (archipelago) the positions of sea monsters: plots and cover keep 20-30 m clear of all."""
        out = set(self.lairs)
        if self.islands:
            out |= {(int(mo["position"][0] * 10), int(mo["position"][1] * 10)) for mo in self.doc.get("monsters", [])
                    if "position" in mo}
        return sorted(out)

    def _lairs(self):
        """Lair centres and roaming-route points on land, decimetres (labyrinth monsters have none)."""
        out = []
        for mo in self.doc.get("monsters", []):
            if mo.get("layer") == "labyrinth" or "position" not in mo:
                continue
            for p in [mo["position"]] + list(mo.get("route", [])):
                tx, ty = self.tile_at(p[0], p[1])
                if self.terr[ty, tx] >= 2:
                    out.append((int(p[0] * 10), int(p[1] * 10)))
        return sorted(set(out))


# --------------------------------------------------------------------------- polygon (integer)
def poly_dm(doc):
    w = doc.get("siege", {}).get("walls", {}).get("polygon")
    return [(int(round(x * 10)), int(round(y * 10))) for x, y in w] if w else None


def in_poly(poly, x, y):
    """Vector point-in-polygon (crossing number, integer cross multiplication). x, y int64 arrays in dm."""
    inside = np.zeros(np.shape(x), bool)
    n = len(poly)
    for i in range(n):
        x1, y1 = poly[i]
        x2, y2 = poly[(i + 1) % n]
        if y1 == y2:
            continue
        cond = (y1 > y) != (y2 > y)
        lhs = (x - x1) * (y2 - y1)
        rhs = (y - y1) * (x2 - x1)
        left = (lhs < rhs) if y2 > y1 else (lhs > rhs)
        inside ^= cond & left
    return inside


RING8 = [(a, b) for a in (-1, 0, 1) for b in (-1, 0, 1) if a or b]


def poly_ok(poly, mode, X, Y, half_dm, margin_dm):
    """Eight points of the footprint grown by margin_dm must all be inside / outside the wall polygon."""
    ok = np.ones(len(X), bool)
    for a, b in RING8:
        inside = in_poly(poly, X * 10 + a * (half_dm + margin_dm), Y * 10 + b * (half_dm + margin_dm))
        ok &= inside if mode == "inside" else ~inside
    return ok


# --------------------------------------------------------------------------- sites
def land_regions(W):
    return [r for r in W.doc["regions"] if r["kind"] not in ("sea", "lake")]


def build_sites(W):
    d = W.doc
    sites = []

    def add(sid, cls, region, anchor, owner=None, harbor=None, **kw):
        s = {"id": sid, "class": cls, "region": region, "anchor": anchor, "owner": owner, "harbor": harbor}
        s.update(kw)
        sites.append(s)
    homes = d["homes"]
    shrine_regions = {s["region"] for s in d.get("shrines", [])}
    mine_regions = {s["region"] for s in d.get("mines", [])}
    for r in land_regions(W):
        k, rid, c = r["kind"], r["id"], [int(r["center"][0]), int(r["center"][1])]
        if k == "home":
            f = r["faction"]
            hb = homes[f].get("harbor")
            add("home_" + f, "home", rid, c, owner=f, harbor=[int(hb[0]), int(hb[1])] if hb else None)
        elif k in ("sacred_polis", "centre_city", "legend_island"):
            add(rid, "centre", rid, c)
        elif k in ("neutral_polis", "neutral_city"):
            add(rid, "neutral", rid, c)
        elif k == "shrine":
            add("shrine_" + rid, "shrine", rid, c, snap=True)
        elif k == "island_city":
            add(rid, "island", rid, c)
        elif k == "port":
            add(rid, "port", rid, c, harbor=c)
        elif k == "beachhead":
            add(rid, "camp", rid, c, harbor=c)
        elif k == "mountain" and rid not in mine_regions:
            add("mine_" + rid, "mine", rid, c, snap=True)
        elif k == "wild" and rid not in shrine_regions and rid not in mine_regions:
            add("shrine_" + rid, "shrine", rid, c, snap=True)
    for s in d.get("shrines", []):
        add("shrine_" + s["id"], "shrine", s["region"], [int(s["position"][0]), int(s["position"][1])], snap=True)
    for s in d.get("mines", []):
        add("mine_" + s["id"], "mine", s["region"], [int(s["position"][0]), int(s["position"][1])], snap=True)
    if W.islands:       # every harbor listed in map.json gets docks; home harbors are the capital ones
        for s in sites:
            hs = [h["position"] for h in d.get("harbors", []) if h["region"] == s["region"]]
            if s["class"] == "home" and s["harbor"]:
                hs = [s["harbor"]] + [h for h in hs if [int(h[0]), int(h[1])] != s["harbor"]]
            hs = [[int(h[0]), int(h[1])] for h in hs]
            if hs:
                s["harbor"] = hs[0]
                s["harbors"] = hs
    if poly_dm(d):
        sg = d["siege"]
        c = [int(sg["center"][0]), int(sg["center"][1])]
        add("troy_inner", "troy_inner", sg["region"], list(c), poly="inside")
        for f in sorted(homes):
            hx, hy = homes[f]["capital"]
            dx, dy = int(hx) - c[0], int(hy) - c[1]
            n = max(1, math.isqrt(dx * dx + dy * dy))
            add("troy_camp_" + f, "troy_camp", sg["region"], [c[0] + dx * 250 // n, c[1] + dy * 250 // n],
                owner=f, poly="outside", snap=True)
    return sorted(sites, key=lambda s: s["id"])


class Plots:
    """Accepted plot rectangles with a vectorised gap check."""

    def __init__(self):
        self.r = np.zeros((0, 4), np.int64)

    def free(self, x0, y0, x1, y1):
        r = self.r
        if not len(r):
            return True
        hit = (x0 < r[:, 2] + PLOT_GAP_M) & (r[:, 0] < x1 + PLOT_GAP_M) & \
              (y0 < r[:, 3] + PLOT_GAP_M) & (r[:, 1] < y1 + PLOT_GAP_M)
        return not hit.any()

    def add(self, x0, y0, x1, y1):
        self.r = np.vstack([self.r, [[x0, y0, x1, y1]]])


def yaw_toward(dx, dy):
    if abs(dx) >= abs(dy):
        return 0 if dx >= 0 else 180
    return 90 if dy >= 0 else 270


def site_candidates(W, site, size, rmax, poly):
    """Candidate centres (metres) for one size class of one site, best first: arrays X, Y."""
    s = SIZES[size]
    ax, ay = site["anchor"]
    cls = CLASSES[site["class"]]
    r0, excl = cls[3], cls[4]
    xs = np.arange(((ax - rmax) // 4) * 4, ax + rmax + 1, 4, dtype=np.int64)
    ys = np.arange(((ay - rmax) // 4) * 4, ay + rmax + 1, 4, dtype=np.int64)
    X, Y = np.meshgrid(xs, ys)
    X, Y = X.ravel(), Y.ravel()
    d2 = (X - ax) ** 2 + (Y - ay) ** 2
    ok = (d2 <= rmax * rmax) & (d2 >= (excl + s // 2) ** 2)
    X, Y, d2 = X[ok], Y[ok], d2[ok]
    ok = W.fits(s, X, Y)
    X, Y, d2 = X[ok], Y[ok], d2[ok]
    tx, ty = np.clip(X // TILE, 0, W.W - 1), np.clip(Y // TILE, 0, W.H - 1)
    ok = W.reg[ty, tx] == W.rindex[site["region"]]
    X, Y, d2 = X[ok], Y[ok], d2[ok]
    for (lx, ly) in W.avoid:
        ok = (X * 10 - lx) ** 2 + (Y * 10 - ly) ** 2 >= (LAIR_PLOT_CLEAR_M * 10 + s * 5) ** 2
        X, Y, d2 = X[ok], Y[ok], d2[ok]
    if site.get("poly") and poly:
        margin = 60 if site["poly"] == "inside" else 400
        ok = poly_ok(poly, site["poly"], X, Y, s * 5, margin)
        X, Y, d2 = X[ok], Y[ok], d2[ok]
    score = d2 + W.h(X, Y, 31 + s) % max(1, r0 * r0 // 3)
    order = np.lexsort((Y, X, score))
    return X[order], Y[order]


def snap_anchor(W, site, poly):
    """Move an anchor to the nearest tile centre of its region where a small plot fits."""
    ax, ay = site["anchor"]
    ys, xs = np.nonzero(W.reg == W.rindex[site["region"]])
    cx, cy = xs * TILE + TILE // 2, ys * TILE + TILE // 2
    ok = W.fits(12, cx, cy)
    cx, cy = cx[ok], cy[ok]
    if site.get("poly") == "outside" and poly:
        ok = poly_ok(poly, "outside", cx, cy, 80, 400)
        cx, cy = cx[ok], cy[ok]
    d2 = (cx - ax) ** 2 + (cy - ay) ** 2
    ok = d2 <= SNAP_MAX_M ** 2
    cx, cy, d2 = cx[ok], cy[ok], d2[ok]
    if not len(cx):
        return False     # nothing buildable close to the resource: the site gets no plots
    i = int(np.lexsort((cy, cx, d2))[0])
    site["anchor"] = [int(cx[i]), int(cy[i])]
    return True


def dock_candidates(W, site, harbor=None):
    """Beach tiles of the site region next to sailable water, nearest the harbor first: (x, y, yaw)."""
    hx, hy = harbor or site["harbor"]
    out = []
    ys, xs = np.nonzero((W.terr == 2) & (W.reg == W.rindex[site["region"]]) & (W.ov == 0))
    for tx, ty in zip(xs.tolist(), ys.tolist()):
        face = None
        for dirs in (((1, 0, 0), (0, 1, 90), (-1, 0, 180), (0, -1, 270)),
                     ((1, 1, 0), (-1, 1, 180), (-1, -1, 180), (1, -1, 0))):
            for dx, dy, yaw in dirs:
                nx, ny = tx + dx, ty + dy
                if 0 <= nx < W.W and 0 <= ny < W.H and W.terr[ny, nx] <= 1:
                    face = yaw
                    break
            if face is not None:
                break
        if face is None:
            continue
        cx, cy = tx * TILE + TILE // 2, ty * TILE + TILE // 2
        if not W.fits(12, np.array([cx]), np.array([cy]))[0]:
            continue
        if harbor and (cx - hx) ** 2 + (cy - hy) ** 2 > DOCK_REACH_M ** 2:
            continue
        if harbor and any((cx * 10 - lx) ** 2 + (cy * 10 - ly) ** 2 < (LAIR_PLOT_CLEAR_M * 10 + 60) ** 2
                          for lx, ly in W.avoid):
            continue
        out.append(((cx - hx) ** 2 + (cy - hy) ** 2, cx, cy, face))
    out.sort()
    return [(cx, cy, face) for _, cx, cy, face in out]


def place_plots(W, sites, targets, dock_targets, poly):
    """Greedy placement of every site in id order -> ({site id: {size: [(x, y)], 'dock': [...]}}, Plots)."""
    plots = Plots()
    got = {}
    for site in sites:
        r0 = CLASSES[site["class"]][3]
        res = {}
        def do_docks(res=res, site=site):
            res["dock"] = []
            res["dock_by"] = []
            for hb in site.get("harbors", ()):      # archipelago: dock_targets is per harbor
                n0 = len(res["dock"])
                for cx, cy, face in dock_candidates(W, site, hb):
                    if len(res["dock"]) - n0 >= dock_targets[site["id"]]:
                        break
                    if plots.free(cx - 6, cy - 6, cx + 6, cy + 6):
                        plots.add(cx - 6, cy - 6, cx + 6, cy + 6)
                        res["dock"].append((cx, cy, face))
                res["dock_by"].append(len(res["dock"]) - n0)
            if site.get("harbor") and not site.get("harbors"):
                for cx, cy, face in dock_candidates(W, site):
                    if len(res["dock"]) >= dock_targets[site["id"]]:
                        break
                    if plots.free(cx - 6, cy - 6, cx + 6, cy + 6):
                        plots.add(cx - 6, cy - 6, cx + 6, cy + 6)
                        res["dock"].append((cx, cy, face))
        if W.islands:        # docks first so the plots do not take the few beach tiles at the harbor
            do_docks()
        for size in ("large", "medium", "small"):
            want = targets[site["id"]][size]
            res[size] = []
            if want <= 0:
                continue
            hs = SIZES[size] // 2
            X, Y = site_candidates(W, site, size, 2 * r0, poly)
            for x, y in zip(X.tolist(), Y.tolist()):
                if plots.free(x - hs, y - hs, x + hs, y + hs):
                    plots.add(x - hs, y - hs, x + hs, y + hs)
                    res[size].append((x, y))
                    if len(res[size]) >= want:
                        break
        if not W.islands:
            do_docks()
        got[site["id"]] = res
    return got, plots


def balanced_plots(W, sites, poly):
    """Place, then lower every site of a balanced class to the minimum count, and re-place until stable."""
    targets, dtargets = {}, {}
    for s in sites:
        c = CLASSES[s["class"]]
        targets[s["id"]] = {"large": c[0], "medium": c[1], "small": c[2]}
        dtargets[s["id"]] = DOCKS.get(s["class"], 0) if s.get("harbor") else 0
    for _ in range(8):
        got, plots = place_plots(W, sites, targets, dtargets, poly)
        changed = False
        groups = {}
        for s in sites:
            if CLASSES[s["class"]][5]:
                groups.setdefault(s["class"], []).append(s)
        for cls, ss in groups.items():
            for size in ("large", "medium", "small"):
                m = min(len(got[s["id"]][size]) for s in ss)
                for s in ss:
                    if targets[s["id"]][size] != m:
                        targets[s["id"]][size] = m
                        changed = True
            ds = [s for s in ss if s.get("harbor")]
            if cls in ("home", "port", "camp") and ds:
                m = min([min(got[s["id"]]["dock_by"]) if s.get("harbors") else len(got[s["id"]]["dock"])
                         for s in ds])
                for s in ds:
                    if dtargets[s["id"]] != m:
                        dtargets[s["id"]] = m
                        changed = True
        if not changed:
            return got, plots
    raise SystemExit("plot balancing did not converge")


KIND_SEQ = {  # size -> class -> kind by acceptance rank (cycled); every site of a class uses the same pattern
    "large": {"home": ("temple", "barracks", "farm"), "centre": ("temple", "temple", "market", "barracks"),
              "neutral": ("temple", "market"), "port": ("market",), "troy_inner": ("temple", "barracks", "market"),
              "troy_camp": ("barracks",)},
    "medium": {"home": ("market", "barracks", "farm", "house", "farm", "barracks", "house", "farm"),
               "centre": ("market", "market", "barracks", "farm", "house", "barracks", "house", "farm", "house", "market"),
               "neutral": ("market", "barracks", "farm", "house", "farm", "house"),
               "port": ("market", "house", "barracks"), "island": ("house", "market"),
               "camp": ("barracks", "house", "barracks", "house"), "shrine": ("temple",), "mine": ("barracks",),
               "troy_inner": ("market", "barracks", "house", "house", "barracks", "market", "house", "house",
                              "barracks", "house"),
               "troy_camp": ("barracks", "house", "barracks", "house", "barracks", "house")},
}


def kind_for(cls, size, rank, count):
    if size == "small":
        if cls == "shrine" and rank == 0:
            return "temple"
        if cls == "mine" and rank == 0:
            return "barracks"
        if cls in ("troy_inner", "home", "centre", "neutral") and rank >= count * 3 // 4:
            return "wall_tower"
        if cls == "troy_camp":
            return "barracks" if rank % 3 == 0 else "house"
        return "house"
    return KIND_SEQ[size].get(cls, ("house",))[rank % len(KIND_SEQ[size].get(cls, ("house",)))]


def emit_plots(W, sites, got):
    out = []
    for s in sites:
        ax, ay = s["anchor"]
        r = got[s["id"]]
        for size in ("large", "medium", "small"):
            lst = r[size]
            for rank, (x, y) in enumerate(lst):
                out.append({"id": "%s.%s%02d" % (s["id"], size[0], rank + 1), "site": s["id"],
                            "region": W.region_of(x, y), "size": size, "w": SIZES[size], "x": x, "y": y,
                            "yaw": yaw_toward(ax - x, ay - y), "kind": kind_for(s["class"], size, rank, len(lst))})
        for rank, (x, y, face) in enumerate(r["dock"]):
            out.append({"id": "%s.d%02d" % (s["id"], rank + 1), "site": s["id"], "region": W.region_of(x, y),
                        "size": "small", "w": 12, "x": x, "y": y, "yaw": face, "kind": "dock"})
    return out


# --------------------------------------------------------------------------- cover
def pick_kind(mix, hv):
    v = hv % sum(w for _, w in mix)
    for k, w in mix:
        if v < w:
            return k
        v -= w
    return mix[-1][0]


class CoverBuilder:
    def __init__(self, W, plots):
        self.W = W
        self.objs = []
        self.grid = {}
        self.occ = np.zeros((W.H * TILE, W.W * TILE), bool)     # 1 m cells blocked by plots + 2 m
        for x0, y0, x1, y1 in plots.r.tolist():
            self.occ[max(0, y0 - 2):y1 + 2, max(0, x0 - 2):x1 + 2] = True
        self.open_pts = []   # (x, y, radius) dm: spawn discs and gate mouths stay open
        for hm in W.doc["homes"].values():
            self.open_pts.append((int(hm["capital"][0] * 10), int(hm["capital"][1] * 10),
                                  int(hm.get("spawn_radius_m", 40) * 10)))
        for g in W.doc.get("siege", {}).get("gates", []):
            for p in (g["position"], g["approach"]):
                self.open_pts.append((int(p[0] * 10), int(p[1] * 10), 120))
        for g in W.doc.get("labyrinth", {}).get("entrances", []):
            self.open_pts.append((int(g["position"][0] * 10), int(g["position"][1] * 10), 120))

    def try_place(self, x, y, kind, ctx, hv, yaw=None):
        """Place one object at (x, y) dm if legal."""
        W = self.W
        (wl, wh), (dl, dh), (hl, hh) = COVER[kind]
        w = wl + (hv >> 3) % (wh - wl + 1)
        dd = dl + (hv >> 9) % (dh - dl + 1)
        h = hl + (hv >> 15) % (hh - hl + 1)
        if yaw is None:
            yaw = ((hv >> 20) % 24) * 15
        rb = (math.isqrt(w * w + dd * dd) + 1) // 2 + 1
        if x - rb < 0 or y - rb < 0 or x + rb >= W.W * TILE * 10 or y + rb >= W.H * TILE * 10:
            return False
        for tx in range((x - rb) // (TILE * 10), (x + rb) // (TILE * 10) + 1):
            for ty in range((y - rb) // (TILE * 10), (y + rb) // (TILE * 10) + 1):
                if not W.cover_ok[ty, tx]:
                    return False
        if self.occ[(y - rb) // 10:(y + rb) // 10 + 1, (x - rb) // 10:(x + rb) // 10 + 1].any():
            return False
        for (lx, ly) in W.avoid:
            if (x - lx) ** 2 + (y - ly) ** 2 < (LAIR_CLEAR_DM + rb) ** 2:
                return False
        for (ox, oy, orr) in self.open_pts:
            if (x - ox) ** 2 + (y - oy) ** 2 < (orr + rb) ** 2:
                return False
        gx, gy = x // 100, y // 100
        for ax in range(gx - 1, gx + 2):
            for ay in range(gy - 1, gy + 2):
                for o in self.grid.get((ax, ay), ()):
                    if (o["x"] - x) ** 2 + (o["y"] - y) ** 2 < (o["rb"] + rb + 15) ** 2:
                        return False
        o = {"kind": kind, "x": x, "y": y, "w": w, "d": dd, "h": h, "yaw": yaw,
             "cover": "full" if (h >= 15 and kind != "olive_clump") else "half", "ctx": ctx, "rb": rb, "hv": hv}
        self.grid.setdefault((gx, gy), []).append(o)
        self.objs.append(o)
        return True

    def ring(self, cx, cy, rin, rout, count, ctx, mix, salt, step=70):
        """Jittered lattice candidates in the annulus rin..rout (dm) in hash order; place up to `count`."""
        W = self.W
        xs = np.arange(((cx - rout) // step) * step, cx + rout + 1, step, dtype=np.int64)
        ys = np.arange(((cy - rout) // step) * step, cy + rout + 1, step, dtype=np.int64)
        X, Y = np.meshgrid(xs, ys)
        X, Y = X.ravel(), Y.ravel()
        hj = W.h(X // 10, Y // 10, salt)
        X = X + (hj % (step // 2)).astype(np.int64) - step // 4
        Y = Y + ((hj >> 8) % (step // 2)).astype(np.int64) - step // 4
        d2 = (X - cx) ** 2 + (Y - cy) ** 2
        ok = (d2 >= rin * rin) & (d2 <= rout * rout) & (X > 0) & (Y > 0)
        ok &= (X < W.W * TILE * 10) & (Y < W.H * TILE * 10)
        X, Y = X[ok], Y[ok]
        hv = W.h(X, Y, salt + 1)
        placed = 0
        for i in np.lexsort((Y, X, hv)).tolist():
            if self.try_place(int(X[i]), int(Y[i]), pick_kind(mix, int(hv[i]) >> 4), ctx, int(hv[i])):
                placed += 1
                if placed >= count:
                    break
        return placed


def ford_centres(W):
    """Centre (metres) of every 8-connected group of ford tiles."""
    ys, xs = np.nonzero(W.ov == 3)
    pts = sorted(zip(xs.tolist(), ys.tolist()))
    pset, seen, out = set(pts), set(), []
    for p in pts:
        if p in seen:
            continue
        comp, stack = [], [p]
        seen.add(p)
        while stack:
            q = stack.pop()
            comp.append(q)
            for dx in (-1, 0, 1):
                for dy in (-1, 0, 1):
                    n = (q[0] + dx, q[1] + dy)
                    if n in pset and n not in seen:
                        seen.add(n)
                        stack.append(n)
        out.append((sum(c[0] for c in comp) * TILE // len(comp) + TILE // 2,
                    sum(c[1] for c in comp) * TILE // len(comp) + TILE // 2))
    return out


def road_yaw(W, tx, ty):
    """Road direction near a tile, quantised to 0 (east), 45, 90 (south), 135 degrees, from tile moments."""
    sxx = syy = sxy = 0
    for dy in range(-3, 4):
        for dx in range(-3, 4):
            x, y = tx + dx, ty + dy
            if 0 <= x < W.W and 0 <= y < W.H and W.ov[y, x] == 2:
                sxx += dx * dx
                syy += dy * dy
                sxy += dx * dy
    a, b = sxx - syy, 2 * sxy
    if abs(b) * 29 < abs(a) * 12:
        return 0 if a >= 0 else 90
    if abs(a) * 29 < abs(b) * 12:
        return 45 if b > 0 else 135
    return 45 if b > 0 else 135


def build_cover(W, sites, plots):
    cb = CoverBuilder(W, plots)
    h = W.h
    doc = W.doc
    mult = lambda rid: RCLASS[W.rclass.get(rid, "wild")]
    for i, g in enumerate(doc.get("siege", {}).get("gates", [])):
        cb.ring(int(g["approach"][0] * 10), int(g["approach"][1] * 10), 180, 800, 10, "gate", MIX["gate"], 1000 + i)
    for i, g in enumerate(doc.get("labyrinth", {}).get("entrances", [])):
        cb.ring(int(g["position"][0] * 10), int(g["position"][1] * 10), 180, 800, 8, "gate", MIX["gate"], 1100 + i)
    for i, (lx, ly) in enumerate(W.lairs):
        cb.ring(lx, ly, LAIR_CLEAR_DM + 20, 700, 8, "lair", MIX["lair"], 1200 + i)
    for i, (fx, fy) in enumerate(ford_centres(W)):
        cb.ring(fx * 10, fy * 10, 140, 700, 8 * mult(W.region_of(fx, fy))[0] // 100 + 2, "ford", MIX["ford"], 1300 + i)
    if W.islands:        # harbor / dock clusters stand in for fords and gates
        for i, hb in enumerate(doc.get("harbors", [])):
            cb.ring(int(hb["position"][0] * 10), int(hb["position"][1] * 10), 140, 600,
                    5 * mult(hb["region"])[0] // 100 + 1, "settle", MIX["settle"], 1350 + i * 3)
    for i, s in enumerate(sites):
        m = 100 if s["class"].startswith("troy") else mult(s["region"])[0]
        cb.ring(s["anchor"][0] * 10, s["anchor"][1] * 10, 300, (CLASSES[s["class"]][3] + 40) * 10,
                SETTLE_BASE[s["class"]] * m // 100, "settle", MIX["settle"], 1400 + i * 3)
    # roads: spaced markers over road tiles; an object a few metres beside the road, parallel to it
    ys, xs = np.nonzero(W.ov == 2)
    tiles = sorted(zip(xs.tolist(), ys.tolist()), key=lambda t: (int(h(t[0], t[1], 1500)), t))
    marks = []
    perp = {0: (0, 1), 45: (-7, 7), 90: (1, 0), 135: (7, 7)}
    for (tx, ty) in tiles:
        sp = mult(W.rid.get(int(W.reg[ty, tx])))[1] * 10
        cx, cy = tx * 160 + 80, ty * 160 + 80
        if any((cx - mx) ** 2 + (cy - my) ** 2 < sp * sp for mx, my in marks):
            continue
        marks.append((cx, cy))
        yaw = road_yaw(W, tx, ty)
        hv = int(h(tx, ty, 1501))
        px, py = perp[yaw]
        side = 1 if hv & 1 else -1
        for off in (200, 260, 320):          # decimetres from the road centre line
            kind = pick_kind(MIX["road"], hv >> 4)
            done = False
            for sd in (side, -side):
                if abs(px) + abs(py) == 1:
                    x, y = cx + sd * px * off, cy + sd * py * off
                else:
                    x, y = cx + sd * px * off // 10, cy + sd * py * off // 10
                done = cb.try_place(x, y, kind, "road", int(h(tx + sd, ty, 1502)), yaw=yaw)
                if done:
                    break
            if done:
                break
    # fill by region class
    for r in land_regions(W):
        rid = r["id"]
        count = r["tiles"] * 256 * mult(rid)[2] // 1_000_000
        ri = W.rindex[rid]
        rys, rxs = np.nonzero(W.reg == ri)
        step = 90
        xs_ = np.arange(int(rxs.min()) * 160, (int(rxs.max()) + 1) * 160, step, dtype=np.int64)
        ys_ = np.arange(int(rys.min()) * 160, (int(rys.max()) + 1) * 160, step, dtype=np.int64)
        X, Y = np.meshgrid(xs_, ys_)
        X, Y = X.ravel(), Y.ravel()
        hj = h(X // 10, Y // 10, 1600)
        X = X + (hj % 45).astype(np.int64)
        Y = Y + ((hj >> 8) % 45).astype(np.int64)
        tx, ty = np.clip(X // 160, 0, W.W - 1), np.clip(Y // 160, 0, W.H - 1)
        ok = (W.reg[ty, tx] == ri) & W.cover_ok[ty, tx] & (X < W.W * 160) & (Y < W.H * 160)
        X, Y = X[ok], Y[ok]
        hv = h(X, Y, 1601)
        placed = 0
        for i in np.lexsort((Y, X, hv)).tolist():
            x, y, hh = int(X[i]), int(Y[i]), int(hv[i])
            mix = MIX["fill_rock"] if W.terr[y // 160, x // 160] in (5, 6) else MIX["fill_open"]
            if cb.try_place(x, y, pick_kind(mix, hh >> 4), "fill", hh):
                placed += 1
                if placed >= count:
                    break
    return cb


def equalise_homes(W, cb):
    """Trim the capital discs to the same cover count (drop fill, then road, ... first). Returns (before, target)."""
    disk = {}
    for f, hm in sorted(W.doc["homes"].items()):
        cx, cy = int(hm["capital"][0] * 10), int(hm["capital"][1] * 10)
        disk[f] = [o for o in cb.objs if (o["x"] - cx) ** 2 + (o["y"] - cy) ** 2 <= (HOME_DISK_M * 10) ** 2]
    before = {f: len(v) for f, v in disk.items()}
    target = min(before.values())
    drop = set()
    for objs in disk.values():
        objs = sorted(objs, key=lambda o: (-CTX_RANK[o["ctx"]], -o["hv"], o["x"], o["y"]))
        drop.update(id(o) for o in objs[:len(objs) - target])
    cb.objs = [o for o in cb.objs if id(o) not in drop]
    return before, target


def emit_cover(W, cb):
    out = []
    for i, o in enumerate(sorted(cb.objs, key=lambda o: (o["y"], o["x"], o["kind"]))):
        out.append({"id": "c%04d" % (i + 1), "kind": o["kind"], "x": round(o["x"] / 10, 1), "y": round(o["y"] / 10, 1),
                    "w": round(o["w"] / 10, 1), "d": round(o["d"] / 10, 1), "h": round(o["h"] / 10, 1),
                    "yaw": o["yaw"], "cover": o["cover"], "region": W.region_of(o["x"] // 10, o["y"] // 10),
                    "ctx": o["ctx"]})
    return out


# --------------------------------------------------------------------------- document
def count_by_region(W, plots, cover):
    out = {}
    for r in land_regions(W):
        out[r["id"]] = {"plots": {"small": 0, "medium": 0, "large": 0, "dock": 0}, "cover": {"half": 0, "full": 0},
                        "area_km2": round(r["tiles"] * 256 / 1e6, 3)}
    for p in plots:
        out[p["region"]]["plots"]["dock" if p["kind"] == "dock" else p["size"]] += 1
    for c in cover:
        out[c["region"]]["cover"][c["cover"]] += 1
    for v in out.values():
        v["cover_per_km2"] = int((v["cover"]["half"] + v["cover"]["full"]) / max(v["area_km2"], 0.001))
    return out


def home_fairness(W, plots, cover, before):
    res = {"plots_per_home": {}, "cover_within_200m": {}, "cover_within_200m_before_trim": before}
    for f, hm in sorted(W.doc["homes"].items()):
        cx, cy = hm["capital"]
        mine = [p for p in plots if p["site"] == "home_" + f]
        res["plots_per_home"][f] = {k: sum(1 for p in mine if (p["kind"] == "dock") == (k == "dock") and
                                           (k == "dock" or p["size"] == k)) for k in ("large", "medium", "small", "dock")}
        res["cover_within_200m"][f] = sum(1 for c in cover if (c["x"] - cx) ** 2 + (c["y"] - cy) ** 2 <= HOME_DISK_M ** 2)
    v = list(res["cover_within_200m"].values())
    res["cover_spread_pct"] = round((max(v) - min(v)) * 100 / max(1, max(v)), 2)
    return res


def generate(base):
    W = World(base)
    poly = poly_dm(W.doc)
    sites = build_sites(W)
    sites = [s for s in sites if not s.get("snap") or snap_anchor(W, s, poly)]
    got, rects = balanced_plots(W, sites, poly)
    plots = emit_plots(W, sites, got)
    cb = build_cover(W, sites, rects)
    before, _target = equalise_homes(W, cb)
    cover = emit_cover(W, cb)
    doc = {
        "format": 1, "map_id": W.doc["id"], "seed": W.doc["seed"], "symmetry": "none",
        "units": "metres from the NW corner (x east, y south). Plots: centre x, y (integer metres), w = side. "
                 "Cover: centre x, y; w along yaw, d across, h up. yaw in degrees clockwise seen from above, "
                 "0 = local x along world +x (east), 90 = south",
        "source_sha256": dict(W.src), "map_json_sha256": W.map_sha,
        "rules": {
            "plot_sizes_m": SIZES, "slope_limit_pct": SLOPE_LIMIT, "plot_gap_m": PLOT_GAP_M,
            "plot_yaw_step_deg": 90, "cover_yaw_step_deg": 15, "lair_clear_m": LAIR_CLEAR_DM // 10,
            "home_cover_disc_m": HOME_DISK_M,
            "cover_value": "full when h >= 1.5 m and kind is not olive_clump, else half",
            "pocket_mapping": "2 m grid aligned to the pocket origin. A cell is cut by an object when its centre lies "
                              "inside the object's rectangle (w x d, rotated by yaw) grown by 1 m on every side; the "
                              "cell holding the object's centre is always cut. half -> cover mask cell (walkable, no "
                              "effect on sight, hit chance -25); full -> blocked cell (wall: no walking, blocks sight). "
                              "Plots are not cut by the pocket.",
        },
        "sites": [{k: v for k, v in s.items() if k not in ("snap", "harbors")} for s in sites],
        "plots": plots, "cover": cover,
        "counts": {"plots": len(plots), "cover": len(cover), "regions": count_by_region(W, plots, cover)},
        "fairness": home_fairness(W, plots, cover, before),
    }
    return doc, W


def dumps(doc):
    """Compact JSON, one plot / cover record per line (stable and diffable)."""
    parts = []
    for k, v in doc.items():
        if k in ("plots", "cover"):
            rows = ",\n".join("  " + json.dumps(r, separators=(",", ":")) for r in v)
            parts.append(' "%s": [\n%s\n ]' % (k, rows))
        else:
            parts.append(" %s: %s" % (json.dumps(k), json.dumps(v, separators=(",", ":"))))
    return "{\n" + ",\n".join(parts) + "\n}\n"


def preview(W, doc, path):
    from PIL import Image, ImageDraw
    S = 2   # 1 px = 2 m
    w, h = W.W * TILE // S, W.H * TILE // S
    pal = {0: (20, 40, 90), 1: (40, 90, 140), 2: (225, 210, 160), 3: (170, 165, 100), 4: (60, 100, 55),
           5: (130, 115, 90), 6: (150, 150, 150)}
    img = np.zeros((h, w, 3), np.uint8)
    ty = np.minimum(np.arange(h) * S // TILE, W.H - 1)
    tx = np.minimum(np.arange(w) * S // TILE, W.W - 1)
    t = W.terr[np.ix_(ty, tx)]
    for k, c in pal.items():
        img[t == k] = c
    ov = W.ov[np.ix_(ty, tx)]
    for v, c in ((1, (60, 120, 220)), (2, (90, 70, 50)), (3, (230, 230, 120)), (4, (40, 40, 40))):
        img[ov == v] = c
    im = Image.fromarray((img.astype(np.int32) * 7 // 10 + 30).astype(np.uint8))
    dr = ImageDraw.Draw(im)
    pc = {"house": (240, 240, 240), "farm": (240, 220, 60), "barracks": (230, 60, 50), "temple": (190, 80, 230),
          "market": (250, 150, 40), "wall_tower": (120, 120, 120), "dock": (60, 230, 230)}
    for p in doc["plots"]:
        hs = p["w"] // 2
        dr.rectangle([(p["x"] - hs) // S, (p["y"] - hs) // S, (p["x"] + hs) // S, (p["y"] + hs) // S],
                     outline=pc[p["kind"]], fill=pc[p["kind"]] if p["size"] == "small" else None)
    for c in doc["cover"]:
        col = (255, 80, 80) if c["cover"] == "full" else (80, 255, 120)
        px, py = int(c["x"]) // S, int(c["y"]) // S
        dr.rectangle([px - 1, py - 1, px + 1, py + 1], fill=col)
    for (lx, ly) in W.lairs:
        x, y = lx // 10 // S, ly // 10 // S
        dr.ellipse([x - 10, y - 10, x + 10, y + 10], outline=(255, 0, 255))
    for hm in W.doc["homes"].values():
        cx, cy, r = int(hm["capital"][0]) // S, int(hm["capital"][1]) // S, HOME_DISK_M // S
        dr.ellipse([cx - r, cy - r, cx + r, cy + r], outline=(255, 255, 255))
    im.save(path)


def main():
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    here = os.path.dirname(os.path.abspath(__file__))
    ap.add_argument("--map", default=os.path.join(here, "..", "..", "maps", "crete_proto"))
    ap.add_argument("--out", default=None)
    ap.add_argument("--preview", default=None)
    ap.add_argument("--no-preview", action="store_true")
    a = ap.parse_args()
    out = a.out or a.map
    doc, W = generate(a.map)
    os.makedirs(out, exist_ok=True)
    open(os.path.join(out, "sites.json"), "w").write(dumps(doc))
    if not a.no_preview:
        preview(W, doc, a.preview or "/tmp/sites_%s.png" % os.path.basename(os.path.normpath(a.map)))
    c = doc["counts"]
    print("%s: %d plots, %d cover" % (doc["map_id"], c["plots"], c["cover"]))
    print("  plots per home:", json.dumps(doc["fairness"]["plots_per_home"]))
    print("  cover within 200 m of capitals: %s (before trim %s)" % (doc["fairness"]["cover_within_200m"],
                                                                      doc["fairness"]["cover_within_200m_before_trim"]))


if __name__ == "__main__":
    main()
