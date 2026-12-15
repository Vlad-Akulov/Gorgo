#!/usr/bin/env python3
"""Rivers, roads, fords and cliffs for the asymmetric Crete design map (post-process, read-only on the map).

Usage:
  gen_water_roads.py [MAP_DIR] [OUT_DIR]            generate roads_rivers.json, overlay.bin, preview_roads.png
  gen_water_roads.py [MAP_DIR] [OUT_DIR] --check    verify what is in OUT_DIR against the map layers

MAP_DIR defaults to maps/crete_proto, OUT_DIR to /tmp/roads_out.

No mirroring anywhere: everything is routed on the whole island. All routing arithmetic is
integer only (integer costs, integer heap keys, an integer hash for the tie-break noise).

Overlay values (overlay.bin, one byte per tile, same layout as terrain.bin):
  0 none, 1 river, 2 road, 3 ford/bridge (a road tile that crosses a river), 4 cliff.

Rivers are barriers for foot units: river (1) and cliff (4) tiles are not walkable; ford (3)
tiles are. 6 to 10 rivers rise on the Ida / Dikte massifs (sources picked by a seeded integer RNG)
and run downhill to the sea. Each home gets one barrier river between it and Knossos (it rises
on the flank of the home's massif, runs to the north or south coast); the others rise elsewhere on
the massifs. Each river head is closed by a cliff wall: a 4-connected chain of impassable cliff
tiles (value 4) from the head through the hills to the sea (or to another wall), so river + wall
span coast to coast and cannot be walked around. The only crossings are the fords where roads
cross a river; fords are at least MIN_FORD_GAP tiles apart.

Fairness is soft: the generator tries a handful of deterministic variants (attempt 0, 1, ...) and
keeps the one that satisfies the hard rules and scores best on (a) the number of fords each home
needs to reach Knossos (spread 0 preferred, <= 1 acceptable) and (b) the road length home -> Knossos (spread <= 15%
wanted). Numbers are printed and stored in roads_rivers.json under "fairness".
"""
import collections
import hashlib
import heapq
import json
import os
import struct
import sys
import zlib

DEEP, SHALLOW, BEACH, PLAIN, FOREST, HILL, MOUNTAIN = range(7)
NONE, RIVER, ROAD, FORD, CLIFF = 0, 1, 2, 3, 4
MIN_FORD_GAP = 6      # Chebyshev tiles between two different fords
SEA = (DEEP, SHALLOW)
FORMAT = 1
HERE = os.path.dirname(os.path.abspath(__file__))
DEFAULT_MAP = os.path.join(HERE, "..", "..", "maps", "crete_proto")
DEFAULT_OUT = "/tmp/roads_out"

# integer step costs (x10), by terrain id; None = blocked
TERRAIN_COST = {DEEP: None, SHALLOW: None, BEACH: 12, PLAIN: 10, FOREST: 14, HILL: 18, MOUNTAIN: 32}
ROAD_COST = 4          # entering a tile that already carries a road
FORD_COST = 30         # entering a river tile (makes it a ford)
MAX_FORDS_PER_ROUTE = 2
RIVER_CLEAR = 4        # river tiles stay > 3 tiles (Chebyshev) from settlements and region centres
WALL_CLEAR = 3         # cliff tiles stay > 2 tiles from them
SOURCE_MIN_H = 80      # a river head is at least this high (metres)
MIN_RIVERS, MAX_RIVERS = 6, 10
ATTEMPTS = 40
LEN_SPREAD_GOAL = 15   # percent
N4 = ((1, 0), (-1, 0), (0, 1), (0, -1))
N8 = N4 + ((1, 1), (1, -1), (-1, 1), (-1, -1))
RIVER_WIDTH_M = 16


def sha(b):
    return hashlib.sha256(b).hexdigest()


def mix(a, b=0, c=0, d=0):
    """Integer hash to 32 bits (deterministic, no floats)."""
    h = (a * 0x9E3779B1 + b * 0x85EBCA77 + c * 0xC2B2AE3D + d * 0x27D4EB2F + 0x165667B1) & 0xFFFFFFFF
    h ^= h >> 15
    h = (h * 0x2C1B3C6D) & 0xFFFFFFFF
    h ^= h >> 12
    h = (h * 0x297A2D39) & 0xFFFFFFFF
    h ^= h >> 15
    return h


class Rng:
    def __init__(self, *seed):
        self.s = mix(*seed) or 1

    def next(self, n):
        self.s = mix(self.s, 7919)
        return self.s % n

    def shuffled(self, items):
        items = list(items)
        for i in range(len(items) - 1, 0, -1):
            j = self.next(i + 1)
            items[i], items[j] = items[j], items[i]
        return items


class Map:
    def __init__(self, base):
        self.base = base
        self.m = json.load(open(os.path.join(base, "map.json")))
        self.w, self.h = self.m["size_tiles"]
        self.tile_m = self.m["tile_m"]
        assert self.tile_m == 16
        L = self.m["layers"]
        self.raw = {k: open(os.path.join(base, v["file"]), "rb").read() for k, v in L.items()}
        self.terr, self.hgt, self.reg = self.raw["terrain"], self.raw["height"], self.raw["region"]
        self.rid = {r["index"]: r["id"] for r in self.m["regions"]}
        self.regions = {r["id"]: r for r in self.m["regions"]}
        self.seed = self.m.get("seed") or 0

    def t(self, x, y):
        return self.terr[y * self.w + x]

    def ht(self, x, y):
        return self.hgt[y * self.w + x]

    def region_at(self, x, y):
        return self.rid[self.reg[y * self.w + x]]

    def inside(self, x, y):
        return 0 <= x < self.w and 0 <= y < self.h

    def coastal(self, x, y):
        return any(self.inside(x + dx, y + dy) and self.t(x + dx, y + dy) in SEA for dx, dy in N4)


def metres(x, y, tile_m=16):
    return [x * tile_m + tile_m // 2, y * tile_m + tile_m // 2]


def tile_of(p):
    return int(p[0]) // 16, int(p[1]) // 16


# ---------------------------------------------------------------- nodes ---
def find_nodes(M):
    """name -> tile. homes by faction, knossos, polis ids, wild ids, ports (beach tile nearest the centre),
    plus the massif centres (only used as clearance points)."""
    nodes, kinds = {}, {}
    for r in M.m["regions"]:
        if r["kind"] == "sea":
            continue
        c = tile_of(r["center"])
        if r["kind"] == "port":
            beach = [(max(abs(x - c[0]), abs(y - c[1])), y, x) for y in range(M.h) for x in range(M.w)
                     if M.t(x, y) == BEACH and M.region_at(x, y) == r["id"]]
            _, y, x = min(beach)
            c = (x, y)
        nodes[r["id"]] = c
        kinds[r["id"]] = r["kind"]
    for f, hm in M.m["homes"].items():
        nodes[f] = tile_of(hm["capital"])
        kinds[f] = "home_capital"
        nodes.pop(hm["region"], None)
        kinds.pop(hm["region"], None)
    return nodes, kinds


def clear_of(nodes, x, y, d):
    return all(max(abs(x - nx), abs(y - ny)) >= d for nx, ny in nodes.values())


# ---------------------------------------------------------- flood fill ---
def filled_heights(M):
    """Priority flood from the sea (4-neighbour): F >= height and every land tile has a 4-neighbour
    path of non-increasing F down to the sea."""
    INF = 1 << 30
    F = [[INF] * M.w for _ in range(M.h)]
    pq = []
    for y in range(M.h):
        for x in range(M.w):
            if M.t(x, y) in SEA:
                F[y][x] = 0
                heapq.heappush(pq, (0, x, y))
    while pq:
        f, x, y = heapq.heappop(pq)
        if f > F[y][x]:
            continue
        for dx, dy in N4:
            nx, ny = x + dx, y + dy
            if not M.inside(nx, ny):
                continue
            nf = max(f, M.ht(nx, ny))
            if nf < F[ny][nx]:
                F[ny][nx] = nf
                heapq.heappush(pq, (nf, nx, ny))
    return F


def ball(tiles, r):
    out = set()
    for x, y in tiles:
        for dx in range(-r, r + 1):
            for dy in range(-r, r + 1):
                out.add((x + dx, y + dy))
    return out


# --------------------------------------------------------------- rivers ---
def route_river(M, F, nodes, src, avoid, goal, salt):
    """Cheapest 4-connected path from src to a coast tile satisfying goal(x, y), never going uphill in F."""
    INF = 1 << 30
    dist = {src: 0}
    prev = {}
    pq = [(0, src[0], src[1])]
    end = None
    while pq:
        d, x, y = heapq.heappop(pq)
        if d > dist[(x, y)]:
            continue
        if (x, y) != src and M.coastal(x, y) and goal(x, y):
            end = (x, y)
            break
        for dx, dy in N4:
            nx, ny = x + dx, y + dy
            if not M.inside(nx, ny) or M.t(nx, ny) in SEA or F[ny][nx] > F[y][x] or (nx, ny) in avoid:
                continue
            if not clear_of(nodes, nx, ny, RIVER_CLEAR):
                continue
            c = 10 + (6 if F[ny][nx] == F[y][x] else 0) + mix(nx, ny, salt) % 6
            nd = d + c
            if nd < dist.get((nx, ny), INF):
                dist[(nx, ny)] = nd
                prev[(nx, ny)] = (x, y)
                heapq.heappush(pq, (nd, nx, ny))
    if end is None:
        return None
    path = [end]
    while path[-1] != src:
        path.append(prev[path[-1]])
    path.reverse()
    return path


def massif_edges(M, rid):
    """Candidate head tiles of a massif: high hill/mountain tiles on its outer rim (first or last tile
    of the massif in a column or a row). Returned sorted, as (x, y)."""
    idx = next(r["index"] for r in M.m["regions"] if r["id"] == rid)
    tiles = {(x, y) for y in range(M.h) for x in range(M.w)
             if M.reg[y * M.w + x] == idx and M.t(x, y) in (HILL, MOUNTAIN) and M.ht(x, y) >= SOURCE_MIN_H}
    out = set()
    for x, y in tiles:
        if (x, y - 1) not in tiles or (x, y + 1) not in tiles or (x - 1, y) not in tiles or (x + 1, y) not in tiles:
            out.add((x, y))
    return sorted(out)


def massif_of_home(M, home_tile):
    best = None
    for rid in ("ida", "dikte"):
        c = tile_of(M.regions[rid]["center"])
        d = max(abs(c[0] - home_tile[0]), abs(c[1] - home_tile[1]))
        if best is None or d < best[0]:
            best = (d, rid, c)
    return best[1], best[2]


def build_rivers(M, F, nodes, rng, attempt):
    """Returns [(name, massif, path)]: one barrier river per home, then seeded extras up to 6..10 in all."""
    homes = list(M.m["homes"])
    edges = {rid: massif_edges(M, rid) for rid in ("ida", "dikte")}
    rivers, used = [], set()
    heads = []

    def try_river(rid, cands, goal, tag):
        for k, src in enumerate(rng.shuffled(cands)[:24]):
            avoid = ball(used, 2)
            avoid.discard(src)
            if src in used or any(max(abs(src[0] - hx), abs(src[1] - hy)) < 8 for hx, hy in heads):
                continue
            if not clear_of(nodes, src[0], src[1], RIVER_CLEAR):
                continue
            p = route_river(M, F, nodes, src, avoid, goal(src), mix(attempt, len(rivers), k))
            if p and len(p) >= 8:
                used.update(p)
                heads.append(src)
                rivers.append((f"{tag}", rid, p))
                return True
        return False
    for f in homes:
        ht_ = nodes[f]
        rid, c = massif_of_home(M, ht_)
        north = ht_[1] < c[1]
        east = ht_[0] >= c[0]
        cands = [p for p in edges[rid]
                 if (p[0] >= ht_[0] + 6 if east else p[0] <= ht_[0] - 6)
                 and (p[1] <= c[1] - 6 if north else p[1] >= c[1] + 6)]
        if north:
            top = {}
            for p in cands:
                top[p[0]] = min(top.get(p[0], 999), p[1])
            cands = sorted((x, y) for x, y in top.items())
        else:
            bot = {}
            for p in cands:
                bot[p[0]] = max(bot.get(p[0], -1), p[1])
            cands = sorted((x, y) for x, y in bot.items())
        goal = (lambda s, n=north: (lambda x, y: y <= s[1] - 12)) if north else (lambda s: (lambda x, y: y >= s[1] + 12))
        assert try_river(rid, cands, goal, f"{f}"), f"no barrier river for {f}"
    want = MIN_RIVERS + rng.next(MAX_RIVERS - MIN_RIVERS + 1) - len(rivers)
    pool = [(rid, p) for rid in ("ida", "dikte") for p in edges[rid]]
    pool = rng.shuffled(pool)
    n_extra = 0
    for rid, p in pool:
        if n_extra >= want:
            break
        if try_river(rid, [p], lambda s: (lambda x, y: True), f"x{n_extra}"):
            n_extra += 1
    return rivers


def route_cliff(M, nodes, head, own_first, river_all, targets, F):
    """Cheapest 4-connected chain of beach/hill/mountain tiles from the river head to the sea (or to an
    existing wall tile in targets). Integer costs favour the highest ground (the ridge)."""
    INF = 1 << 30
    bad = ball(river_all - set(own_first), 2)
    dist = {head: 0}
    prev = {}
    pq = [(0, head[0], head[1])]
    end = None
    while pq:
        d, x, y = heapq.heappop(pq)
        if d > dist[(x, y)]:
            continue
        if (x, y) != head and ((x, y) in targets or M.coastal(x, y)):
            end = (x, y)
            break
        for dx, dy in N4:
            nx, ny = x + dx, y + dy
            if not M.inside(nx, ny) or (nx, ny) in river_all or (nx, ny) in bad:
                continue
            if M.t(nx, ny) not in (BEACH, HILL, MOUNTAIN) or not clear_of(nodes, nx, ny, WALL_CLEAR):
                continue
            nd = d + 10 + (255 - M.ht(nx, ny)) // 10
            if nd < dist.get((nx, ny), INF):
                dist[(nx, ny)] = nd
                prev[(nx, ny)] = (x, y)
                heapq.heappush(pq, (nd, nx, ny))
    if end is None:
        return None
    path = [end]
    while path[-1] != head:
        path.append(prev[path[-1]])
    path.reverse()
    return path[1:]          # the head tile itself stays a river tile


def build_cliffs(M, F, nodes, rivers):
    river_all = set()
    for _, _, p in rivers:
        river_all.update(p)
    cliffs, used = [], set()
    for name, rid, p in rivers:
        w = route_cliff(M, nodes, p[0], p[:3], river_all, used, F)
        if w is None:
            return None
        used.update(w)
        cliffs.append((name, w))
    return cliffs


# ---------------------------------------------------------------- roads ---
def astar(M, a, b, river, road, cliff):
    """Integer A* on the whole map. Returns the tile path or None."""
    INF = 1 << 30

    def step_cost(x, y):
        if (x, y) in river:
            return FORD_COST
        if (x, y) in road:
            return ROAD_COST
        return TERRAIN_COST[M.t(x, y)]

    def blocked(x, y):
        return M.t(x, y) in SEA or (x, y) in cliff

    fords = [t for t in road if t in river]

    def ford_ok(x, y):
        # a new ford tile must touch an existing ford or be >= MIN_FORD_GAP from all of them
        return all(max(abs(x - fx), abs(y - fy)) <= 1 or max(abs(x - fx), abs(y - fy)) >= MIN_FORD_GAP
                   for fx, fy in fords)

    hfun = lambda x, y: ROAD_COST * max(abs(x - b[0]), abs(y - b[1]))
    g = {a: 0}
    prev = {}
    pq = [(hfun(*a), 0, a[0], a[1])]
    while pq:
        f, d, x, y = heapq.heappop(pq)
        if d > g[(x, y)]:
            continue
        if (x, y) == b:
            break
        for dx, dy in N8:
            nx, ny = x + dx, y + dy
            if not M.inside(nx, ny) or blocked(nx, ny):
                continue
            if (nx, ny) in river and (nx, ny) not in road and not ford_ok(nx, ny):
                continue
            c = step_cost(nx, ny)
            if dx and dy:
                # no corner cutting past sea, cliff or river tiles
                if blocked(x + dx, y) or blocked(x, y + dy) or (x + dx, y) in river or (x, y + dy) in river:
                    continue
                c = c * 14 // 10
            nd = d + c
            if nd < g.get((nx, ny), INF):
                g[(nx, ny)] = nd
                prev[(nx, ny)] = (x, y)
                heapq.heappush(pq, (nd + hfun(nx, ny), nd, nx, ny))
    if b not in g:
        return None
    p = [b]
    while p[-1] != a:
        p.append(prev[p[-1]])
    p.reverse()
    return p


def simplify(tiles):
    """Drop interior points of straight runs."""
    if len(tiles) <= 2:
        return list(tiles)
    out = [tiles[0]]
    for i in range(1, len(tiles) - 1):
        d1 = (tiles[i][0] - tiles[i - 1][0], tiles[i][1] - tiles[i - 1][1])
        d2 = (tiles[i + 1][0] - tiles[i][0], tiles[i + 1][1] - tiles[i][1])
        if d1 != d2:
            out.append(tiles[i])
    out.append(tiles[-1])
    return out


def count_runs(path, river):
    runs, inside = 0, False
    for p in path:
        r = p in river
        if r and not inside:
            runs += 1
        inside = r
    return runs


def road_routes(M, nodes, kinds):
    """(from, to, kind) in build order; earlier roads give a discount to later ones."""
    homes = list(M.m["homes"])
    polis = [n for n in nodes if kinds[n] in ("neutral_polis",)]
    ports = [n for n in nodes if kinds[n] == "port"]
    wild = [n for n in nodes if kinds[n] == "wild"]
    cheb = lambda a, b: max(abs(nodes[a][0] - nodes[b][0]), abs(nodes[a][1] - nodes[b][1]))
    near = lambda a, cands: min(cands, key=lambda c: (cheb(a, c), c))
    routes = [(h, "knossos", "trunk") for h in homes]
    routes += [(p, "knossos", "feeder") for p in polis]
    routes += [(h, near(h, polis), "feeder") for h in homes]
    routes += [(p, "knossos", "port") for p in ports]
    routes += [(h, near(h, ports), "coast") for h in homes]
    routes += [(p, near(p, ports), "feeder") for p in polis]
    routes += [(w, near(w, homes), "feeder") for w in wild]
    return routes


def road_length(a, b):
    return 10 if (a[0] == b[0] or a[1] == b[1]) else 14


# ------------------------------------------------------------- generate ---
def build(M, F, nodes, kinds, attempt):
    """One deterministic variant. Returns (doc, overlay) or None when it cannot be built."""
    rng = Rng(M.seed, attempt, 4242)
    try:
        rivers = build_rivers(M, F, nodes, rng, attempt)
    except AssertionError:
        return None
    if not (MIN_RIVERS <= len(rivers) <= MAX_RIVERS):
        return None
    cliffs = build_cliffs(M, F, nodes, rivers)
    if cliffs is None:
        return None
    river, cliff = set(), set()
    for _, _, p in rivers:
        river.update(p)
    for _, p in cliffs:
        cliff.update(p)
    road, roads_t = set(), []
    for fa, fb, kind in road_routes(M, nodes, kinds):
        path = astar(M, nodes[fa], nodes[fb], river, road, cliff)
        if path is None:
            return None
        road.update(path)
        roads_t.append((fa, fb, kind, path))

    overlay = bytearray(M.w * M.h)
    pts = lambda tl: [metres(x, y) for x, y in tl]
    rivers_out, cliffs_out, roads_out, fords_out = [], [], [], []
    rname = {}
    for name, rid, p in rivers:
        for t in p:
            overlay[t[1] * M.w + t[0]] = RIVER
            rname[t] = f"river_{name}"
        rivers_out.append(dict(id=f"river_{name}", width_m=RIVER_WIDTH_M, massif=rid,
                               source_region=M.region_at(*p[0]), points=pts(simplify(p))))
    for name, w in cliffs:
        for t in w:
            overlay[t[1] * M.w + t[0]] = CLIFF
        cliffs_out.append(dict(id=f"cliff_{name}", river=f"river_{name}", points=pts(simplify(w))))
    seen_ids = collections.Counter()
    for fa, fb, kind, path in roads_t:
        rid_ = f"road_{fa}__{fb}"
        seen_ids[rid_] += 1
        if seen_ids[rid_] > 1:
            rid_ += f"_{seen_ids[rid_]}"
        length = sum(road_length(a, b) * 16 // 10 for a, b in zip(path, path[1:]))
        roads_out.append(dict(id=rid_, **{"from": fa}, to=fb, kind=kind, points=pts(simplify(path)),
                              fords=count_runs(path, river), length_m=length))
        for t in path:
            o = t[1] * M.w + t[0]
            overlay[o] = FORD if overlay[o] in (RIVER, FORD) else ROAD
    for i, v in enumerate(overlay):
        if v == FORD:
            x, y = i % M.w, i // M.w
            fords_out.append(dict(position=metres(x, y), river=rname[(x, y)], tile=[x, y]))
    doc = dict(
        format=FORMAT, map_id=M.m["id"], seed=M.m.get("seed"), tile_m=M.tile_m, size_m=M.m["size_m"],
        axes=M.m["axes"], symmetry="none", attempt=attempt,
        source_sha256={k: sha(v) for k, v in M.raw.items()},
        overlay=dict(file="overlay.bin", bytes_per_tile=1, sha256=sha(bytes(overlay)),
                     values={"0": "none", "1": "river", "2": "road", "3": "ford_or_bridge", "4": "cliff"},
                     walkable_on_foot=[0, 2, 3], min_ford_gap_tiles=MIN_FORD_GAP),
        rivers=rivers_out, cliffs=cliffs_out, roads=roads_out, fords=fords_out)
    return doc, bytes(overlay)


def generate(M):
    F = filled_heights(M)
    nodes, kinds = find_nodes(M)
    best = None
    for attempt in range(ATTEMPTS):
        res = build(M, F, nodes, kinds, attempt)
        if res is None:
            print(f"attempt {attempt}: no valid layout")
            continue
        doc, ov = res
        lines = []
        fails, soft = evaluate(M, doc, ov, F, nodes, lambda ok, msg: lines.append((ok, msg)))
        score = (len(fails), soft["ford_spread"], max(0, soft["len_spread_pct"] - LEN_SPREAD_GOAL),
                 soft["len_spread_pct"])
        print(f"attempt {attempt}: hard fails {len(fails)}, rivers {len(doc['rivers'])}, "
              f"ford spread {soft['ford_spread']}, road length spread {soft['len_spread_pct']}%")
        if best is None or score < best[0]:
            best = (score, doc, ov, soft)
        if score[:3] == (0, 0, 0):   # no fails, every home the same ford count, lengths within goal
            break
    assert best is not None and best[0][0] == 0, "no attempt satisfied the hard rules"
    doc, ov, soft = best[1], best[2], best[3]
    doc["fairness"] = soft
    return doc, ov


PALETTE = {DEEP: (20, 52, 96), SHALLOW: (52, 110, 150), BEACH: (222, 205, 150),
           PLAIN: (120, 160, 80), FOREST: (62, 112, 62), HILL: (150, 140, 90), MOUNTAIN: (130, 126, 122)}


def write_png(path, w, h, px):
    raw = b"".join(b"\x00" + bytes(px[y * w * 3:(y + 1) * w * 3]) for y in range(h))

    def chunk(t, d):
        c = struct.pack(">I", len(d)) + t + d
        return c + struct.pack(">I", zlib.crc32(t + d) & 0xFFFFFFFF)
    with open(path, "wb") as f:
        f.write(b"\x89PNG\r\n\x1a\n" + chunk(b"IHDR", struct.pack(">IIBBBBB", w, h, 8, 2, 0, 0, 0))
                + chunk(b"IDAT", zlib.compress(raw, 9)) + chunk(b"IEND", b""))


def preview(M, doc, overlay, path, scale=6):
    w, h = M.w * scale, M.h * scale
    px = bytearray(w * h * 3)

    def put(x, y, c):
        if 0 <= x < w and 0 <= y < h:
            o = (y * w + x) * 3
            px[o:o + 3] = bytes(c)

    def rect(tx, ty, c, inset=0):
        for dy in range(inset, scale - inset):
            for dx in range(inset, scale - inset):
                put(tx * scale + dx, ty * scale + dy, c)
    for y in range(M.h):
        for x in range(M.w):
            t = M.t(x, y)
            c = PALETTE[t]
            sh = 1.0 + (M.ht(x, y) - 60) / 600.0 if t >= BEACH else 1.0
            rect(x, y, tuple(max(0, min(255, int(v * sh))) for v in c))
    for y in range(M.h):
        for x in range(M.w):
            v = overlay[y * M.w + x]
            if v == RIVER:
                rect(x, y, (40, 120, 235))
            elif v == CLIFF:
                rect(x, y, (30, 20, 20))
            elif v == ROAD:
                rect(x, y, (120, 70, 30), 1)
            elif v == FORD:
                rect(x, y, (250, 60, 60))
    col = {"sparta": (210, 40, 40), "thebes": (150, 60, 200), "athens": (245, 245, 250), "argo": (240, 180, 30)}
    for fac, hm in M.m["homes"].items():
        tx, ty = int(hm["capital"][0]) // 16, int(hm["capital"][1]) // 16
        for dy in range(-1, 2):
            for dx in range(-1, 2):
                rect(tx + dx, ty + dy, col[fac])
    for r in M.m["regions"]:
        if r["kind"] in ("neutral_polis", "sacred_polis"):
            tx, ty = int(r["center"][0]) // 16, int(r["center"][1]) // 16
            rect(tx, ty, (255, 255, 255) if r["kind"] == "neutral_polis" else (255, 90, 90))
    write_png(path, w, h, px)


def rasterize(points_m):
    """Tiles covered by a polyline whose segments are straight in one of 8 directions."""
    pts = [(p[0] // 16, p[1] // 16) for p in points_m]
    out = [pts[0]]
    for (x0, y0), (x1, y1) in zip(pts, pts[1:]):
        dx, dy = x1 - x0, y1 - y0
        n = max(abs(dx), abs(dy))
        if dx and dy and abs(dx) != abs(dy):
            raise ValueError("segment is not 8-directional")
        sx, sy = (dx > 0) - (dx < 0), (dy > 0) - (dy < 0)
        for k in range(1, n + 1):
            out.append((x0 + sx * k, y0 + sy * k))
    return out


def flood(M, passable, starts, corners=False):
    """8-neighbour reachability without corner cutting."""
    seen = set(starts)
    stack = list(starts)
    while stack:
        x, y = stack.pop()
        for dx, dy in N8:
            nx, ny = x + dx, y + dy
            if not (0 <= nx < M.w and 0 <= ny < M.h) or (nx, ny) in seen or not passable(nx, ny):
                continue
            if dx and dy and not corners and (not passable(x + dx, y) or not passable(x, y + dy)):
                continue
            seen.add((nx, ny))
            stack.append((nx, ny))
    return seen


# ---------------------------------------------------------------- check ---
def evaluate(M, doc, ov, F, nodes, emit):
    """Run every check; emit(ok, msg) per check. Returns (failed messages, soft fairness numbers)."""
    fails = []

    def ok(cond, msg):
        emit(bool(cond), msg)
        if not cond:
            fails.append(msg)
    W, H = M.w, M.h
    ok(doc["format"] == FORMAT, "format is 1")
    ok(doc["source_sha256"] == {k: sha(v) for k, v in M.raw.items()}, "built from the current map layers (sha256 match)")
    ok(len(ov) == W * H and sha(ov) == doc["overlay"]["sha256"], "overlay.bin size and sha256 match")
    ok(set(ov) <= {0, 1, 2, 3, 4}, "overlay values are in 0..4")
    ok(len({r["id"] for r in doc["rivers"]}) == len(doc["rivers"]) and len({r["id"] for r in doc["roads"]}) == len(doc["roads"]),
       "ids are unique")
    ok(MIN_RIVERS <= len(doc["rivers"]) <= MAX_RIVERS, f"{len(doc['rivers'])} rivers ({MIN_RIVERS} to {MAX_RIVERS} wanted)")
    # overlay matches the polylines
    exp = bytearray(W * H)
    rt = {}
    for r in doc["rivers"]:
        for p in rasterize(r["points"]):
            exp[p[1] * W + p[0]] = RIVER
            rt[p] = r["id"]
    for r in doc["cliffs"]:
        for p in rasterize(r["points"]):
            exp[p[1] * W + p[0]] = CLIFF
    for r in doc["roads"]:
        for p in rasterize(r["points"]):
            o = p[1] * W + p[0]
            exp[o] = FORD if exp[o] == RIVER else (exp[o] if exp[o] == FORD else ROAD)
    ok(bytes(exp) == ov, "overlay equals the rasterised polylines")
    # land, settlements, downhill
    ok(all(M.t(*tile_of(p)) >= BEACH for r in doc["rivers"] for p in r["points"]), "river points are on land")
    good = True
    for r in doc["rivers"]:
        tl = rasterize(r["points"])
        if any(F[b[1]][b[0]] > F[a[1]][a[0]] for a, b in zip(tl, tl[1:])):
            good = False
        if not M.coastal(*tl[-1]):
            good = False
        if any(max(abs(a[0] - n[0]), abs(a[1] - n[1])) < RIVER_CLEAR for a in tl for n in nodes.values()):
            good = False
    ok(good, "every river flows downhill (non-increasing filled height), ends at the sea, stays 3 tiles clear of settlements")
    ok(all(M.ht(*rasterize(r["points"])[0]) >= SOURCE_MIN_H for r in doc["rivers"]), f"every river starts high on the mountain flank (>= {SOURCE_MIN_H} m)")
    ok(all(r["source_region"] in ("ida", "dikte") and M.region_at(*rasterize(r["points"])[0]) == r["source_region"]
           for r in doc["rivers"]), "rivers rise on Ida or Dikte")
    ok(all(M.t(x, y) >= BEACH for y in range(H) for x in range(W) if ov[y * W + x]), "overlay features lie on land")
    ok(all(M.t(x, y) in (BEACH, HILL, MOUNTAIN) for y in range(H) for x in range(W) if ov[y * W + x] == CLIFF),
       "cliffs are on hill, mountain or coast-end beach tiles")
    ok(all(ov[y * W + x] != FORD or (x, y) in rt for y in range(H) for x in range(W)), "every ford lies on a river tile")
    ok(len(doc["fords"]) == sum(1 for v in ov if v == FORD), "fords list matches the overlay")
    # reachability with fords as the only crossings
    homes = {f: tile_of(hm["capital"]) for f, hm in M.m["homes"].items()}
    kn = tile_of(M.regions["knossos"]["center"])
    walk = lambda x, y: M.t(x, y) >= BEACH and ov[y * W + x] not in (RIVER, CLIFF)
    reach = flood(M, walk, [kn])
    for f, p in homes.items():
        ok(p in reach, f"{f} reaches Knossos on foot (rivers crossable at fords only)")
    land = [r for r in M.m["regions"] if r["kind"] != "sea"]
    lost = [r["id"] for r in land if tile_of(r["center"]) not in reach]
    ok(not lost, "every land region centre stays reachable on foot" + (f" (cut: {lost})" if lost else ""))
    nof = flood(M, lambda x, y: M.t(x, y) >= BEACH and ov[y * W + x] not in (RIVER, FORD, CLIFF), [kn])
    cut = [f for f, p in homes.items() if p not in nof]
    ok(len(cut) >= 2, f"rivers are barriers: {len(cut)} homes would need a ford to reach Knossos ({', '.join(cut)})")
    # rivers are barriers: every river head is closed by a cliff wall that runs to the sea
    cl = {(i % W, i // W) for i, v in enumerate(ov) if v == CLIFF}
    walled = True
    for r in doc["rivers"]:
        head = rasterize(r["points"])[0]
        seen, stack = set(), [q_ for q_ in ((head[0] + dx, head[1] + dy) for dx, dy in N4) if q_ in cl]
        seen.update(stack)
        while stack:
            x, y = stack.pop()
            for dx, dy in N4:
                q_ = (x + dx, y + dy)
                if q_ in cl and q_ not in seen:
                    seen.add(q_)
                    stack.append(q_)
        walled &= any(M.coastal(x, y) for x, y in seen)
    ok(walled, "every river head is closed by a cliff wall that runs to the sea")
    # fords: distinct fords (8-connected clusters of ford tiles) are far apart
    ft = {(i % W, i // W) for i, v in enumerate(ov) if v == FORD}
    clus, left = [], set(ft)
    while left:
        c0 = [left.pop()]
        for t in c0:
            for dx, dy in N8:
                n_ = (t[0] + dx, t[1] + dy)
                if n_ in left:
                    left.discard(n_)
                    c0.append(n_)
        clus.append(c0)
    gap = min((min(max(abs(a[0] - b[0]), abs(a[1] - b[1])) for a in c1 for b in c2)
               for i, c1 in enumerate(clus) for c2 in clus[i + 1:]), default=99)
    ok(gap >= MIN_FORD_GAP, f"{len(clus)} fords, closest pair {gap} tiles apart (>= {MIN_FORD_GAP})")
    # per home: fewest fords on a road route to Knossos (0-1 BFS) and shortest road length (Dijkstra)
    road = lambda x, y: ov[y * W + x] >= ROAD
    soft = dict(fords={}, road_len_m={})
    for f, p in homes.items():
        dist = {p: 0}
        dq = collections.deque([p])
        while dq:
            x, y = dq.popleft()
            for dx, dy in N8:
                nx, ny = x + dx, y + dy
                if not M.inside(nx, ny) or not road(nx, ny):
                    continue
                c = 1 if (ov[ny * W + nx] == FORD and ov[y * W + x] != FORD) else 0
                nd = dist[(x, y)] + c
                if nd < dist.get((nx, ny), 1 << 30):
                    dist[(nx, ny)] = nd
                    (dq.appendleft if c == 0 else dq.append)((nx, ny))
        ok(kn in dist and dist[kn] <= MAX_FORDS_PER_ROUTE,
           f"{f} -> Knossos by road crosses {dist.get(kn, 'inf')} river(s) (<= {MAX_FORDS_PER_ROUTE})")
        soft["fords"][f] = dist.get(kn, 99)
        ld = {p: 0}
        pq = [(0, p[0], p[1])]
        while pq:
            d, x, y = heapq.heappop(pq)
            if d > ld[(x, y)]:
                continue
            for dx, dy in N8:
                nx, ny = x + dx, y + dy
                if not M.inside(nx, ny) or not road(nx, ny):
                    continue
                if dx and dy and not (road(x + dx, y) and road(x, y + dy)):
                    pass     # road tiles may bend diagonally; the walk check above already proved passability
                nd = d + road_length((x, y), (nx, ny))
                if nd < ld.get((nx, ny), 1 << 30):
                    ld[(nx, ny)] = nd
                    heapq.heappush(pq, (nd, nx, ny))
        soft["road_len_m"][f] = ld.get(kn, 1 << 30) * 16 // 10
    fv, lv = list(soft["fords"].values()), list(soft["road_len_m"].values())
    soft["ford_spread"] = max(fv) - min(fv)
    soft["len_spread_pct"] = (max(lv) - min(lv)) * 100 // max(lv)
    emit(True, f"info fords home->Knossos: {soft['fords']} (spread {soft['ford_spread']}, wanted <= 1)")
    emit(True, f"info road length home->Knossos (m): {soft['road_len_m']} (spread {soft['len_spread_pct']}%, wanted <= {LEN_SPREAD_GOAL}%)")
    # roads connect every home, polis, port and Knossos
    targets = dict(homes)
    targets["knossos"] = kn
    for r in land:
        if r["kind"] in ("neutral_polis", "sacred_polis"):
            targets[r["id"]] = tile_of(r["center"])
    start = homes["thebes"]
    comp = flood(M, lambda x, y: ov[y * W + x] >= ROAD, [start], corners=True) if ov[start[1] * W + start[0]] >= ROAD else set()
    for name, p in targets.items():
        ok(p in comp, f"road network reaches {name}")
    for pid in ("port_n", "port_s"):
        ends = [r for r in doc["roads"] if pid in (r["from"], r["to"])]
        ok(bool(ends) and all(tile_of(r["points"][0] if r["from"] == pid else r["points"][-1]) in comp for r in ends),
           f"road network reaches {pid}")
    return fails, soft


def check(M, out):
    doc = json.load(open(os.path.join(out, "roads_rivers.json")))
    ov = open(os.path.join(out, doc["overlay"]["file"]), "rb").read()
    F = filled_heights(M)
    nodes, _ = find_nodes(M)

    def emit(ok_, msg):
        print(("info " + msg[5:]) if msg.startswith("info ") else (("ok   " if ok_ else "FAIL ") + msg))
    fails, _ = evaluate(M, doc, ov, F, nodes, emit)
    print("FAILED" if fails else "all checks passed")
    return 1 if fails else 0


def main(argv):
    args = [a for a in argv if not a.startswith("--")]
    base = args[0] if args else DEFAULT_MAP
    out = args[1] if len(args) > 1 else DEFAULT_OUT
    M = Map(base)
    os.makedirs(out, exist_ok=True)
    if "--check" in argv:
        return check(M, out)
    doc, overlay = generate(M)
    with open(os.path.join(out, "overlay.bin"), "wb") as f:
        f.write(overlay)
    with open(os.path.join(out, "roads_rivers.json"), "w") as f:
        json.dump(doc, f, indent=1)
        f.write("\n")
    preview(M, doc, overlay, os.path.join(out, "preview_roads.png"))
    print(f"wrote {out}: {len(doc['rivers'])} rivers, {len(doc['roads'])} roads, {len(doc['fords'])} fords (attempt {doc['attempt']})")
    return 0


if __name__ == "__main__":
    sys.exit(main(sys.argv[1:]))
