#!/usr/bin/env python3
"""gen_scatter.py - cosmetic decoration scatter (trees, foliage, rocks) for crete_proto.

*** COSMETIC / CLIENT-ONLY DATA. THE SERVER MUST NEVER LOAD, REPLICATE OR HASH
*** scatter.bin. It has no gameplay meaning: no collision, no pathing, no vision
*** blocking, no resources. Clients regenerate or load it locally; it is a pure
*** function of (map layers, SEED) and is never part of the replicated state or
*** of any match-state checksum. Gameplay obstacles belong in the map layers.

Usage:
    gen_scatter.py [--map DIR] [--out DIR]        generate scatter.bin, kinds.json (into --out, default map dir), preview.png (/tmp/scatter_out)
    gen_scatter.py --check [--map DIR] [--out DIR] verify an existing output

Design
  * Everything is integer arithmetic. Randomness is a 32-bit integer hash
    (same family as gen_crete.hash2, but integer only). Positions are in
    decimetres (0.1 m); the map is 30720 x 20480 dm.
  * Points are generated over the WHOLE island. There is no mirroring or
    symmetry of any kind (the map itself is asymmetric).
  * Placement is dart throwing in hash-priority order over a jittered candidate
    grid (blue noise): a candidate is rejected if its footprint circle touches
    any already accepted footprint circle. Kinds are placed in passes
    (trees, rocks, shrubs, tufts) so big things claim space first.
  * Per-kind acceptance probability depends on terrain type, height, slope and
    a smooth integer clump noise; forest tiles are dense, rocks favour
    hills/mountains and steep ground.
  * Exclusions: sea, 40 m around every non-sea region centre (settlements),
    20 m around labyrinth gates, and any tile flagged in an optional
    tile with overlay.bin value 1..4 (river/road/ford/cliff; 1 byte per tile,
    same layout as terrain.bin).
  * If the map dir has sites.json (tools/map/gen_sites.py; order: gen_crete, gen_water_roads, gen_sites,
    gen_scatter) nothing is placed on a building plot (grown by 3 m) or on a cover object (its bounding
    circle grown by 2 m), footprint radius included.
  * kinds.json records sha256 of terrain/height/region/overlay and, if present, sites.json (inputs_sha256);
    --check fails as STALE if any of them changed since generation.

scatter.bin layout (little endian)
  header 28 bytes: char[4] "GSCT", u16 version(1), u16 n_kinds, u32 n_records,
                   u32 seed, u32 width_dm, u32 height_dm, u32 reserved(0)
  records 7 bytes each: u8 kind, u16 x_dm, u16 y_dm, u8 yaw (256 = 360 deg),
                        u8 scale (128 = 1.0)
  Records are sorted by (y_dm, x_dm, kind). kinds.json maps kind ids to names,
  footprint radius and scale ranges.
"""
import argparse
import hashlib
import json
import math
import os
import struct
import sys

import numpy as np

SEED = 7
MAGIC = b"GSCT"
VERSION = 1
HEADER = struct.Struct("<4sHHIIIII")
REC = struct.Struct("<BHHBB")
SETTLE_EXCL_DM = 400      # 40 m around region centres
GATE_EXCL_DM = 200
MAX_RECORDS = 150_000
INPUT_LAYERS = ("terrain", "height", "region", "overlay")
SITE_PLOT_MARGIN_M = 3
SITE_COVER_MARGIN_M = 2

BEACH, PLAIN, FOREST, HILL, MOUNTAIN = 2, 3, 4, 5, 6

# id, name, group, footprint radius dm, scale lo, scale hi (128 = 1.0), colour
KINDS = [
    (0, "olive", "tree", 30, 100, 150, (120, 140, 70)),
    (1, "cypress", "tree", 16, 110, 170, (20, 70, 40)),
    (2, "stone_pine", "tree", 35, 100, 160, (40, 100, 50)),
    (3, "oak", "tree", 40, 100, 150, (60, 120, 40)),
    (4, "maquis_shrub", "shrub", 18, 90, 150, (90, 130, 60)),
    (5, "phrygana", "shrub", 10, 80, 140, (150, 150, 90)),
    (6, "herb_tuft", "tuft", 5, 80, 150, (170, 190, 100)),
    (7, "boulder", "rock", 15, 70, 190, (120, 120, 125)),
    (8, "outcrop", "rock", 30, 90, 170, (90, 90, 100)),
    (9, "scree", "rock", 12, 80, 140, (160, 150, 140)),
]
NK = len(KINDS)
PASSES = [[3, 2, 0, 1], [8, 7, 9], [4, 5], [6]]   # placement order
CELL_DM = {0: 50, 1: 40, 2: 45, 3: 40, 4: 30, 5: 24, 6: 20, 7: 60, 8: 80, 9: 30}

# base acceptance in permille of candidate cells, [kind][terrain 2..6]
#            beach plain forest hill mountain
BASE = {
    0: (20, 220, 150, 160, 0),
    1: (10, 60, 250, 120, 20),
    2: (140, 30, 600, 160, 60),
    3: (0, 40, 1000, 60, 0),
    4: (120, 220, 450, 260, 60),
    5: (260, 180, 80, 420, 300),
    6: (200, 330, 240, 150, 40),
    7: (30, 20, 30, 180, 220),
    8: (0, 0, 0, 100, 280),
    9: (30, 0, 0, 120, 240),
}
M32 = np.uint64(0xFFFFFFFF)


# --------------------------------------------------------------------------- hash
def hash32(x, y, salt):
    """Integer hash over numpy int arrays -> uint64 holding a 32-bit value."""
    x = np.asarray(x, dtype=np.int64).astype(np.uint64)
    y = np.asarray(y, dtype=np.int64).astype(np.uint64)
    h = (x * np.uint64(374761393) + y * np.uint64(668265263)
         + np.uint64((SEED * 2246822519 + salt * 3266489917) & 0xFFFFFFFF)) & M32
    h = ((h ^ (h >> np.uint64(13))) * np.uint64(1274126177)) & M32
    return (h ^ (h >> np.uint64(16))) & M32


def clump_noise(x_dm, y_dm, salt, cell_dm):
    """Smooth integer value noise 0..255 (lattice hash, linear fixed-point blend)."""
    x = np.asarray(x_dm, dtype=np.int64)
    y = np.asarray(y_dm, dtype=np.int64)
    ix, iy = x // cell_dm, y // cell_dm
    fx, fy = ((x % cell_dm) * 256) // cell_dm, ((y % cell_dm) * 256) // cell_dm

    def v(a, b):
        return (hash32(a, b, salt) >> np.uint64(8)).astype(np.int64) & 255
    top = v(ix, iy) * (256 - fx) + v(ix + 1, iy) * fx
    bot = v(ix, iy + 1) * (256 - fx) + v(ix + 1, iy + 1) * fx
    return (top * (256 - fy) + bot * fy) >> 16


# --------------------------------------------------------------------------- map
class MapData:
    def __init__(self, mapdir):
        self.doc = json.load(open(os.path.join(mapdir, "map.json")))
        self.W, self.H = self.doc["size_tiles"]
        self.tile_dm = self.doc["tile_m"] * 10
        self.w_dm, self.h_dm = self.W * self.tile_dm, self.H * self.tile_dm
        rd = lambda n: np.fromfile(os.path.join(mapdir, n + ".bin"), np.uint8).reshape(self.H, self.W)
        self.terrain, self.height, self.region = rd("terrain"), rd("height"), rd("region")
        h = self.height.astype(np.int32)
        p = np.pad(h, 1, mode="edge")
        sm = sum(p[1 + dy:1 + dy + self.H, 1 + dx:1 + dx + self.W] for dy in (-1, 0, 1) for dx in (-1, 0, 1)) // 9
        q = np.pad(sm, 1, mode="edge")
        gx = (q[1:-1, 2:] - q[1:-1, :-2]) * 100 // (2 * self.doc["tile_m"])   # percent slope
        gy = (q[2:, 1:-1] - q[:-2, 1:-1]) * 100 // (2 * self.doc["tile_m"])
        self.slope = np.sqrt(gx.astype(np.int64) ** 2 + gy.astype(np.int64) ** 2).astype(np.int32)
        self.settle = [(int(r["center"][0] * 10), int(r["center"][1] * 10)) for r in self.doc["regions"]
                       if r["kind"] != "sea"]
        self.gates = [(int(g["position"][0] * 10), int(g["position"][1] * 10))
                      for g in self.doc["labyrinth"]["entrances"]]
        self.overlay = rd("overlay")
        self.blocked = (self.overlay >= 1) & (self.overlay <= 4)     # (H, W) per tile
        self.inputs_sha = {n: hashlib.sha256(open(os.path.join(mapdir, n + ".bin"), "rb").read()).hexdigest()
                           for n in INPUT_LAYERS}
        self.sites = None          # plot rects (x0, y0, x1, y1 m) and cover circles (x, y, r m) from sites.json
        sp = os.path.join(mapdir, "sites.json")
        if os.path.exists(sp):
            raw = open(sp, "rb").read()
            self.inputs_sha["sites"] = hashlib.sha256(raw).hexdigest()
            sj = json.loads(raw)
            self.sites = ([(p["x"] - p["w"] // 2, p["y"] - p["w"] // 2, p["x"] + p["w"] // 2, p["y"] + p["w"] // 2)
                           for p in sj["plots"]],
                          [(c["x"], c["y"], math.hypot(c["w"], c["d"]) / 2) for c in sj["cover"]])
        self._excl = {}

    def site_mask(self, extra_dm):
        """(h_m, w_m) bool raster, 1 m cells: True where a footprint of radius extra_dm would touch a plot or cover."""
        if self.sites is None:
            return None
        if extra_dm not in self._excl:
            ex = -(-extra_dm // 10)
            mk = np.zeros((self.h_dm // 10, self.w_dm // 10), bool)
            for x0, y0, x1, y1 in self.sites[0]:
                m_ = SITE_PLOT_MARGIN_M + ex
                mk[max(0, y0 - m_):y1 + m_, max(0, x0 - m_):x1 + m_] = True
            for x, y, r in self.sites[1]:
                m_ = int(r) + 1 + SITE_COVER_MARGIN_M + ex
                mk[max(0, int(y) - m_):int(y) + m_ + 1, max(0, int(x) - m_):int(x) + m_ + 1] = True
            self._excl[extra_dm] = mk
        return self._excl[extra_dm]


# --------------------------------------------------------------------------- generate
def generate(m):
    grid = {}        # spatial hash: (gx, gy) -> list of (x, y, r)
    GC = 128         # 12.8 m buckets
    rmax = max(k[3] for k in KINDS)
    recs = []        # (kind, x, y, yaw, scale)
    n_by_pass = []
    for kinds in PASSES:
        cand = []
        for k in kinds:
            _, name, grp, r, slo, shi, _c = KINDS[k]
            c = CELL_DM[k]
            nx, ny = m.w_dm // c + 1, m.h_dm // c + 1
            ii, jj = np.meshgrid(np.arange(nx, dtype=np.int64), np.arange(ny, dtype=np.int64))
            ii, jj = ii.ravel(), jj.ravel()
            h1 = hash32(ii, jj, 100 + k)
            h2 = hash32(ii, jj, 200 + k)
            h3 = hash32(ii, jj, 300 + k)
            x = ii * c + (h1 % np.uint64(c)).astype(np.int64)
            y = jj * c + (h2 % np.uint64(c)).astype(np.int64)
            ok = (x < m.w_dm) & (y < m.h_dm)
            tx, ty = np.minimum(x // m.tile_dm, m.W - 1), np.minimum(y // m.tile_dm, m.H - 1)
            ter = m.terrain[ty, tx].astype(np.int64)
            ok &= (ter >= BEACH)
            ter_i = np.clip(ter - BEACH, 0, 4)
            base = np.array(BASE[k], dtype=np.int64)[ter_i]
            # forest tiles are explicitly denser for tree/shrub groups
            hgt = m.height[ty, tx].astype(np.int64)
            slp = m.slope[ty, tx].astype(np.int64)
            n1 = clump_noise(x, y, 400 + k, 480)       # 48 m patches
            n2 = clump_noise(x, y, 500 + k, 160)       # 16 m detail
            clump = (n1 * 3 + n2) // 4                  # 0..255
            fac = np.full(x.shape, 256, np.int64)
            if grp == "tree":
                fac = np.where(hgt > 150, fac * np.clip(260 - hgt, 0, 110) // 110, fac)  # tree line
                fac = np.where(slp > 45, fac * 3 // 10, fac)
                fac = fac * np.clip(clump * 2 - 60, 20, 420) // 256 if k in (0, 2, 3) else fac * np.clip(clump + 60, 60, 300) // 256
            elif grp == "rock":
                fac = np.where(slp > 25, fac * 2, fac)
                fac = np.where(slp > 60, fac * 2, fac)
                fac = fac * np.clip(clump * 2 - 80, 10, 440) // 256
            else:
                fac = fac * np.clip(clump + 50, 50, 330) // 256
                fac = np.where(slp > 70, fac // 2, fac)
            p = base * fac // 256                        # permille
            ok &= (h3 % np.uint64(1000)).astype(np.int64) < p
            for (sx, sy) in m.settle:
                ok &= (x - sx) ** 2 + (y - sy) ** 2 > (SETTLE_EXCL_DM + r) ** 2
            for (gx_, gy_) in m.gates:
                ok &= (x - gx_) ** 2 + (y - gy_) ** 2 > (GATE_EXCL_DM + r) ** 2
            ok &= ~m.blocked[ty, tx]
            sm = m.site_mask(r)
            if sm is not None:
                ok &= ~sm[np.minimum(y // 10, sm.shape[0] - 1), np.minimum(x // 10, sm.shape[1] - 1)]
            idx = np.nonzero(ok)[0]
            h4 = hash32(ii[idx], jj[idx], 600 + k)
            yaw = (h4 & np.uint64(255)).astype(np.int64)
            sc = slo + ((h4 >> np.uint64(8)) % np.uint64(shi - slo + 1)).astype(np.int64)
            prio = hash32(ii[idx], jj[idx], 700 + k)
            for a in range(len(idx)):
                cand.append((int(prio[a]), k, int(x[idx[a]]), int(y[idx[a]]), int(yaw[a]), int(sc[a])))
        cand.sort()                                      # priority, then deterministic tie-break
        acc = 0
        for _p, k, x, y, yaw, sc in cand:
            r = KINDS[k][3]
            gx_, gy_ = x // GC, y // GC
            span = (r + rmax) // GC + 1
            clash = False
            for ax in range(gx_ - span, gx_ + span + 1):
                for ay in range(gy_ - span, gy_ + span + 1):
                    for (ox, oy, orr) in grid.get((ax, ay), ()):
                        if (ox - x) ** 2 + (oy - y) ** 2 < (orr + r) ** 2:
                            clash = True
                            break
                    if clash:
                        break
                if clash:
                    break
            if clash:
                continue
            grid.setdefault((gx_, gy_), []).append((x, y, r))
            recs.append((k, x, y, yaw, sc))
            acc += 1
        n_by_pass.append(acc)
    recs.sort(key=lambda r: (r[2], r[1], r[0]))
    return recs, n_by_pass


def pack(m, recs):
    out = bytearray(HEADER.pack(MAGIC, VERSION, NK, len(recs), SEED, m.w_dm, m.h_dm, 0))
    for r in recs:
        out += REC.pack(*r)
    return bytes(out)


def kinds_json(m, data, recs):
    cnt = [0] * NK
    for r in recs:
        cnt[r[0]] += 1
    return {
        "format": 1,
        "cosmetic_only": True,
        "server_must_never_replicate": "Purely visual client-side decoration. No collision, pathing, vision or "
                                       "resource meaning. The server must not load, send, or checksum it.",
        "seed": SEED, "map": m.doc["id"], "size_dm": [m.w_dm, m.h_dm],
        "units": {"position": "decimetres from NW corner (x east, y south)", "yaw": "u8, 256 = 360 deg",
                  "scale": "u8, 128 = 1.0"},
        "record": "u8 kind, u16 x_dm, u16 y_dm, u8 yaw, u8 scale (little endian)",
        "header": "char[4] GSCT, u16 version, u16 n_kinds, u32 n_records, u32 seed, u32 w_dm, u32 h_dm, u32 0",
        "inputs_sha256": m.inputs_sha, "records": len(recs), "scatter_sha256": hashlib.sha256(data).hexdigest(),
        "kinds": [{"id": k[0], "name": k[1], "group": k[2], "radius_dm": k[3],
                   "scale_range": [k[4], k[5]], "count": cnt[k[0]]} for k in KINDS],
    }


def preview(m, recs, path):
    from PIL import Image
    s = 2   # px per 4 m... map is 3072 m -> 1536 px wide (2 m / px)
    w, h = m.w_dm // 20, m.h_dm // 20
    pal = {0: (20, 40, 90), 1: (40, 90, 140), 2: (225, 210, 160), 3: (190, 180, 110),
           4: (70, 110, 60), 5: (140, 125, 95), 6: (150, 150, 150)}
    img = np.zeros((h, w, 3), np.uint8)
    ty = np.minimum(np.arange(h) * 20 // m.tile_dm, m.H - 1)
    tx = np.minimum(np.arange(w) * 20 // m.tile_dm, m.W - 1)
    t = m.terrain[np.ix_(ty, tx)]
    for k, c in pal.items():
        img[t == k] = c
    img = (img.astype(np.int32) * 6 // 10 + 40).astype(np.uint8)
    for k, x, y, _yaw, _sc in recs:
        c = KINDS[k][6]
        px, py = x // 20, y // 20
        if 0 <= px < w and 0 <= py < h:
            img[py, px] = c
            if KINDS[k][3] >= 25 and px + 1 < w:
                img[py, px + 1] = c
    Image.fromarray(img).save(path)


# --------------------------------------------------------------------------- check
def check(m, out):
    ok = True

    def rep(name, good, info=""):
        nonlocal ok
        ok &= bool(good)
        print("%-34s %s %s" % (name, "PASS" if good else "FAIL", info))

    data = open(os.path.join(out, "scatter.bin"), "rb").read()
    magic, ver, nk, n, seed, wdm, hdm, _ = HEADER.unpack_from(data)
    rep("header", magic == MAGIC and ver == VERSION and nk == NK and wdm == m.w_dm and hdm == m.h_dm
        and len(data) == HEADER.size + n * REC.size, "n=%d bytes=%d" % (n, len(data)))
    rep("record count < 150k", n < MAX_RECORDS, str(n))
    recs = [REC.unpack_from(data, HEADER.size + i * REC.size) for i in range(n)]
    # determinism: regenerate and compare bytes
    recs2, _ = generate(m)
    rep("deterministic (regen identical)", pack(m, recs2) == data)
    meta = json.load(open(os.path.join(out, "kinds.json")))
    stale = [n for n in m.inputs_sha if meta.get("inputs_sha256", {}).get(n) != m.inputs_sha[n]]
    stale += [n for n in meta.get("inputs_sha256", {}) if n not in m.inputs_sha]
    rep("not stale (input layer sha256)", not stale, "stale layers: %s" % stale if stale else "")
    rep("records unique", len(set(recs)) == n)
    # overlap
    GC = 128
    grid = {}
    for k, x, y, _a, _b in recs:
        grid.setdefault((x // GC, y // GC), []).append((x, y, KINDS[k][3]))
    rm = max(k[3] for k in KINDS)
    span = (2 * rm) // GC + 1
    bad = 0
    for (gx, gy), lst in grid.items():
        for ax in range(gx - span, gx + span + 1):
            for ay in range(gy - span, gy + span + 1):
                if (ax, ay) < (gx, gy):
                    continue
                other = grid.get((ax, ay), ())
                for i, (x1, y1, r1) in enumerate(lst):
                    for j, (x2, y2, r2) in enumerate(other):
                        if (ax, ay) == (gx, gy) and j <= i:
                            continue
                        if (x1 - x2) ** 2 + (y1 - y2) ** 2 < (r1 + r2) ** 2:
                            bad += 1
    rep("no footprint overlap", bad == 0, "violations=%d" % bad)
    # terrain stats / density
    arr = np.array(recs, dtype=np.int64).reshape(-1, 5)
    tx = np.minimum(arr[:, 1] // m.tile_dm, m.W - 1)
    ty = np.minimum(arr[:, 2] // m.tile_dm, m.H - 1)
    ter = m.terrain[ty, tx]
    nt = ter
    rep("none on sea", (nt >= BEACH).all(), "violations=%d" % int((nt < BEACH).sum()))
    tile_area = (m.tile_dm / 10) ** 2
    dens = {}
    for t in range(BEACH, MOUNTAIN + 1):
        nt = int((m.terrain == t).sum())
        dens[t] = (ter == t).sum() * 100.0 / max(1, nt * tile_area)   # per 100 m^2
    print("  density per 100 m^2:", {t: round(d, 2) for t, d in dens.items()})
    rep("density bounds (0 < d < 8 /100m2)", all(0 < d < 8 for d in dens.values()))
    trees = np.isin(arr[:, 0], [0, 1, 2, 3])
    tdens = {t: (trees & (ter == t)).sum() * 100.0 / max(1, int((m.terrain == t).sum()) * tile_area)
             for t in (PLAIN, FOREST)}
    rep("forest tree density > 1.5x plain", tdens[FOREST] > 1.5 * tdens[PLAIN], str({t: round(v, 2) for t, v in tdens.items()}))
    rocks = np.isin(arr[:, 0], [7, 8, 9])
    frac = (rocks & np.isin(ter, [HILL, MOUNTAIN])).sum() / max(1, rocks.sum())
    rep("rocks mostly on hill/mountain", frac > 0.75, "%.1f%%" % (100 * frac))
    # settlement exclusion
    near = 0
    for (sx, sy) in m.settle:
        near += int((((arr[:, 1] - sx) ** 2 + (arr[:, 2] - sy) ** 2) < SETTLE_EXCL_DM ** 2).sum())
    rep("none within 40 m of region centres", near == 0, "violations=%d" % near)
    hit = int(m.blocked[ty, tx].sum())
    rep("none on overlay 1..4", hit == 0, "violations=%d" % hit)
    gv = 0
    for (gx_, gy_) in m.gates:
        gv += int((((arr[:, 1] - gx_) ** 2 + (arr[:, 2] - gy_) ** 2) < GATE_EXCL_DM ** 2).sum())
    rep("none within 20 m of gates", gv == 0, "violations=%d" % gv)
    if m.sites is not None:
        sv = 0
        for k, x, y, _a, _b in recs:
            r = KINDS[k][3]
            mk = m.site_mask(r)
            sv += int(mk[min(y // 10, mk.shape[0] - 1), min(x // 10, mk.shape[1] - 1)])
        rep("none on a plot or cover object", sv == 0, "violations=%d" % sv)
    rep("kinds.json hash matches", meta["scatter_sha256"] == hashlib.sha256(data).hexdigest()
        and meta["records"] == n)
    print("CHECK", "OK" if ok else "FAILED")
    return ok


def main():
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    here = os.path.dirname(os.path.abspath(__file__))
    ap.add_argument("--map", default=os.path.join(here, "..", "..", "maps", "crete_proto"))
    ap.add_argument("--out", default=None, help="scatter.bin/kinds.json dir (default: the map dir)")
    ap.add_argument("--preview", default="/tmp/scatter_out", help="preview.png dir (never the map dir by default)")
    ap.add_argument("--check", action="store_true")
    a = ap.parse_args()
    m = MapData(a.map)
    a.out = a.out or a.map
    if a.check:
        sys.exit(0 if check(m, a.out) else 1)
    os.makedirs(a.out, exist_ok=True)
    os.makedirs(a.preview, exist_ok=True)
    recs, per_pass = generate(m)
    data = pack(m, recs)
    open(os.path.join(a.out, "scatter.bin"), "wb").write(data)
    json.dump(kinds_json(m, data, recs), open(os.path.join(a.out, "kinds.json"), "w"), indent=1)
    preview(m, recs, os.path.join(a.preview, "preview.png"))
    print("wrote %d records (%d bytes); per pass %s" % (len(recs), len(data), per_pass))


if __name__ == "__main__":
    main()
