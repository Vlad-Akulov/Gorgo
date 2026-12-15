#!/usr/bin/env python3
"""Rivers and roads proposal for the Crete design map (post-process, read-only on the map).

Usage:
  gen_water_roads.py [MAP_DIR] [OUT_DIR]            generate roads_rivers.json, overlay.bin, preview_roads.png
  gen_water_roads.py [MAP_DIR] [OUT_DIR] --check    verify what is in OUT_DIR against the map layers

MAP_DIR defaults to maps/crete_proto, OUT_DIR to /tmp/roads_out.

Everything is routed inside the north-west quadrant (tiles x<=95, y<=63) and
mirrored to the other three, so the 4-fold mirror symmetry holds by construction
(and --check verifies it independently). All routing arithmetic is integer only:
integer costs, integer heap keys, tile-centre coordinates in whole metres.

Overlay values (overlay.bin, one byte per tile, same layout as terrain.bin):
  0 none, 1 river, 2 road, 3 ford/bridge (a road tile that crosses a river), 4 cliff.

Rivers are barriers for foot units: river (1) and cliff (4) tiles are not walkable; ford (3)
tiles are. Each river rises against a cliff wall: a 4-connected chain of impassable cliff
tiles (value 4) laid along the high Ida ridge from the river head to the sea. River + cliff
wall therefore span coast to coast and cannot be walked around; the only crossings are the
fords where the road network crosses a river. Fords are at least MIN_FORD_GAP tiles apart.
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
N4 = ((1, 0), (-1, 0), (0, 1), (0, -1))
N8 = N4 + ((1, 1), (1, -1), (-1, 1), (-1, -1))

# which road routes to build in the NW quadrant: (from, to, kind). Order matters:
# earlier roads give a discount to later ones, so the network shares trunks.
ROUTES = [
    ("home", "knossos", "trunk"),
    ("polis", "knossos", "feeder"),
    ("home", "polis", "feeder"),
    ("port", "knossos", "port"),
    ("home", "port", "coast"),
    ("polis", "port", "feeder"),
    ("home", "pass", "pass"),
    ("home", "wild", "feeder"),    # crosses the western river into the pocket behind the cliff wall
]
RIVER_NAMES = ("a", "b")
RIVER_WIDTH_M = 16


def sha(b):
    return hashlib.sha256(b).hexdigest()


class Map:
    def __init__(self, base):
        self.base = base
        self.m = json.load(open(os.path.join(base, "map.json")))
        self.w, self.h = self.m["size_tiles"]
        self.tile_m = self.m["tile_m"]
        assert self.tile_m == 16 and self.w % 2 == 0 and self.h % 2 == 0
        L = self.m["layers"]
        self.raw = {k: open(os.path.join(base, v["file"]), "rb").read() for k, v in L.items()}
        self.terr, self.hgt, self.reg = self.raw["terrain"], self.raw["height"], self.raw["region"]
        self.rid = {r["index"]: r["id"] for r in self.m["regions"]}
        self.regions = {r["id"]: r for r in self.m["regions"]}
        self.qw, self.qh = self.w // 2, self.h // 2          # quadrant is x<qw, y<qh

    def t(self, x, y):
        return self.terr[y * self.w + x]

    def ht(self, x, y):
        return self.hgt[y * self.w + x]

    def region_at(self, x, y):
        return self.rid[self.reg[y * self.w + x]]

    def mx(self, x):
        return self.w - 1 - x

    def my(self, y):
        return self.h - 1 - y

    def tile_of(self, pos_m):
        return pos_m[0] // self.tile_m, pos_m[1] // self.tile_m

    def in_q(self, x, y):
        return 0 <= x < self.qw and 0 <= y < self.qh


def metres(x, y, tile_m=16):
    return [x * tile_m + tile_m // 2, y * tile_m + tile_m // 2]


# ---------------------------------------------------------------- nodes ---
def canonical_nodes(M):
    """Canonical (NW quadrant) tile of every node kind, derived from map.json."""
    q = lambda x, y: (min(x, M.w - 1 - x), min(y, M.h - 1 - y))
    nodes = {}
    c = M.regions["knossos"]["center"]
    nodes["knossos"] = q(*[int(v) // 16 for v in c])
    c = M.m["homes"]["thebes"]["capital"]
    nodes["home"] = q(*[int(v) // 16 for v in c])
    c = M.regions["polis_nw"]["center"]
    nodes["polis"] = q(*[int(v) // 16 for v in c])
    c = M.regions["wild_nw"]["center"]
    nodes["wild"] = q(*[int(v) // 16 for v in c])
    # port: the northernmost beach tile of port_n on its column
    pc = M.regions["port_n"]["center"]
    px = int(pc[0]) // 16
    py = next(y for y in range(M.h) if M.t(px, y) == BEACH and M.region_at(px, y) == "port_n")
    nodes["port"] = q(px, py)
    # west pass: first non-mountain, non-hill tile on the axis row, scanning east from the mountain
    y = M.qh - 1
    x = next(x for x in range(M.qw) if M.t(x, y) in (PLAIN, FOREST) and
             all(M.t(xx, y) in (PLAIN, FOREST, BEACH, HILL, MOUNTAIN) for xx in range(x, M.qw)))
    # require a run of plain/forest of 3 so it is not a lone tile
    while not all(M.t(x + k, y) in (PLAIN, FOREST) for k in range(3)):
        x += 1
    nodes["pass"] = (x, y)
    return nodes


# ---------------------------------------------------------- flood fill ---
def filled_heights(M):
    """Priority-flood in the NW quadrant with reflecting borders: F >= height and every
    land tile has a 4-neighbour path of non-increasing F down to the sea. Symmetric by
    construction because the quadrant is the domain."""
    qw, qh = M.qw, M.qh
    INF = 1 << 30
    F = [[INF] * qw for _ in range(qh)]
    pq = []
    for y in range(qh):
        for x in range(qw):
            if M.t(x, y) in SEA:
                F[y][x] = 0
                heapq.heappush(pq, (0, x, y))
    while pq:
        f, x, y = heapq.heappop(pq)
        if f > F[y][x]:
            continue
        for dx, dy in N4:
            nx, ny = x + dx, y + dy
            if not (0 <= nx < qw and 0 <= ny < qh):
                continue      # reflecting border: the mirrored neighbour is the tile itself
            nf = max(f, M.ht(nx, ny))
            if nf < F[ny][nx]:
                F[ny][nx] = nf
                heapq.heappush(pq, (nf, nx, ny))
    return F


# --------------------------------------------------------------- rivers ---
def settle_dist(nodes, x, y):
    return min(max(abs(x - nx), abs(y - ny)) for nx, ny in nodes.values())


def route_river(M, F, nodes, src, avoid):
    """Cheapest 4-connected path from src to a coast tile, never going uphill in F."""
    qw, qh = M.qw, M.qh
    INF = 1 << 30
    dist = {src: 0}
    prev = {}
    pq = [(0, src[0], src[1])]
    goal = None
    while pq:
        d, x, y = heapq.heappop(pq)
        if d > dist[(x, y)]:
            continue
        if any(M.t(x + dx, y + dy) in SEA for dx, dy in N4 if 0 <= x + dx < M.w and 0 <= y + dy < M.h):
            goal = (x, y)
            break
        for dx, dy in N4:
            nx, ny = x + dx, y + dy
            # stay 2+ tiles away from the mirror axes so mirrored copies never touch
            if not (0 <= nx <= qw - 3 and 0 <= ny <= qh - 3):
                continue
            if M.t(nx, ny) in SEA or F[ny][nx] > F[y][x] or (nx, ny) in avoid:
                continue
            sd = settle_dist(nodes, nx, ny)
            if sd <= 3:
                continue
            c = 10 + (6 if F[ny][nx] == F[y][x] else 0) + (max(0, 9 - sd) * 6)
            nd = d + c
            if nd < dist.get((nx, ny), INF):
                dist[(nx, ny)] = nd
                prev[(nx, ny)] = (x, y)
                heapq.heappush(pq, (nd, nx, ny))
    if goal is None:
        return None
    path = [goal]
    while path[-1] != src:
        path.append(prev[path[-1]])
    path.reverse()
    return path


def pick_sources(M):
    """Two deterministic sources on the Ida flank (the NW quadrant holds the mountain)."""
    cand = [(x, y) for y in range(M.qh - 4) for x in range(M.qw - 3)
            if M.region_at(x, y) == "ida" and M.ht(x, y) >= 110]
    a = min(cand, key=lambda p: (p[1], p[0]))                 # northernmost flank tile
    b = max(cand, key=lambda p: (p[0], -p[1]))                # eastern-most flank tile
    return a, b


def build_rivers(M, F, nodes):
    srcs = pick_sources(M)
    rivers, used = [], set()
    for name, src in zip(RIVER_NAMES, srcs):
        avoid = set()
        for (ux, uy) in used:
            for dx in range(-2, 3):
                for dy in range(-2, 3):
                    avoid.add((ux + dx, uy + dy))
        avoid.discard(src)
        path = route_river(M, F, nodes, src, avoid)
        assert path, f"river {name} found no route from {src}"
        used.update(path)
        rivers.append((name, path))
    return rivers


def route_cliff(M, nodes, src, river, targets):
    """Cheapest 4-connected chain of hill/mountain (and final beach) tiles from src to the sea (or to an
    existing cliff tile in targets). Integer costs favour the highest ground (the ridge)."""
    qw, qh = M.qw, M.qh
    INF = 1 << 30
    keep_off = list(nodes.values())
    for r in M.m["regions"]:
        if r["kind"] != "sea":
            keep_off.append(tuple(int(v) // 16 for v in r["center"]))
    keep_off = [(min(x, M.w - 1 - x), min(y, M.h - 1 - y)) for x, y in keep_off]
    dist = {src: 0}
    prev = {}
    pq = [(0, src[0], src[1])]
    goal = None
    while pq:
        d, x, y = heapq.heappop(pq)
        if d > dist[(x, y)]:
            continue
        if (x, y) != src and ((x, y) in targets or
                              any(M.t(x + dx, y + dy) in SEA for dx, dy in N4 if 0 <= x + dx < M.w and 0 <= y + dy < M.h)):
            goal = (x, y)
            break
        for dx, dy in N4:
            nx, ny = x + dx, y + dy
            if not (0 <= nx <= qw - 3 and 0 <= ny <= qh - 3) or (nx, ny) in river:
                continue
            if M.t(nx, ny) not in (BEACH, HILL, MOUNTAIN):
                continue
            if any(max(abs(nx - kx), abs(ny - ky)) <= 2 for kx, ky in keep_off):
                continue
            nd = d + 10 + (255 - M.ht(nx, ny)) // 10
            if nd < dist.get((nx, ny), INF):
                dist[(nx, ny)] = nd
                prev[(nx, ny)] = (x, y)
                heapq.heappush(pq, (nd, nx, ny))
    assert goal is not None, f"no cliff route from {src}"
    path = [goal]
    while path[-1] != src:
        path.append(prev[path[-1]])
    path.reverse()
    return path[1:]          # the head tile itself stays a river tile


def build_cliffs(M, nodes, rivers):
    """One cliff chain per river head; the first chain runs to the sea, later ones may end on it."""
    river = set()
    for _, p in rivers:
        river.update(p)
    cliffs, used = [], set()
    for name, p in reversed(rivers):       # the last river (southernmost head) lays the main wall first
        path = route_cliff(M, nodes, p[0], river, used)
        used.update(path)
        cliffs.append((name, path))
    return cliffs


# ---------------------------------------------------------------- roads ---
def fords_of(river, road):
    return {t for t in road if t in river}


def astar(M, a, b, river, road, cliff=frozenset()):
    """Integer A* in the NW quadrant. Returns the tile path."""
    qw, qh = M.qw, M.qh
    INF = 1 << 30

    def step_cost(x, y):
        if (x, y) in river:
            return FORD_COST
        if (x, y) in road:
            return ROAD_COST
        return TERRAIN_COST[M.t(x, y)]

    def blocked(x, y):
        return M.t(x, y) in SEA or (x, y) in cliff

    fords = fords_of(river, road)

    def ford_ok(x, y):
        # a new ford tile must be a continuation (touching) of an existing ford or >= MIN_FORD_GAP from all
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
            if not (0 <= nx < qw and 0 <= ny < qh) or blocked(nx, ny):
                continue
            if (nx, ny) in river and (nx, ny) not in road and not ford_ok(nx, ny):
                continue
            c = step_cost(nx, ny)
            if dx and dy:
                # no corner cutting past sea or river tiles
                if blocked(x + dx, y) or blocked(x, y + dy) or (x + dx, y) in river or (x, y + dy) in river:
                    continue
                c = c * 14 // 10
            nd = d + c
            if nd < g.get((nx, ny), INF):
                g[(nx, ny)] = nd
                prev[(nx, ny)] = (x, y)
                heapq.heappush(pq, (nd + hfun(nx, ny), nd, nx, ny))
    assert b in g, f"no road route {a}->{b}"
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


# ------------------------------------------------------------- generate ---
QUADS = (("nw", False, False), ("ne", True, False), ("sw", False, True), ("se", True, True))


def mirror_tiles(M, tiles, fx, fy):
    return [(M.mx(x) if fx else x, M.my(y) if fy else y) for x, y in tiles]


def to_points(tiles):
    return [metres(x, y) for x, y in tiles]


def node_id(M, name, x, y):
    if name == "pass":
        return "pass_w" if x < M.qw else "pass_e"
    return M.region_at(x, y)


def generate(M):
    F = filled_heights(M)
    nodes = canonical_nodes(M)
    rivers_q = build_rivers(M, F, nodes)
    river = set()
    for _, p in rivers_q:
        river.update(p)
    cliffs_q = build_cliffs(M, nodes, rivers_q)
    cliff = set()
    for _, p in cliffs_q:
        cliff.update(p)
    road = set()
    roads_q = []
    for fa, fb, kind in ROUTES:
        path = astar(M, nodes[fa], nodes[fb], river, road, cliff)
        assert not (set(path) & cliff)
        road.update(path)
        roads_q.append((fa, fb, kind, path))

    overlay = bytearray(M.w * M.h)
    rivers_out, roads_out, fords_out = [], [], []
    seen_roads = {}

    def put(tiles, v):
        for x, y in tiles:
            o = y * M.w + x
            overlay[o] = max(overlay[o], v) if v != FORD else FORD

    # rivers
    for name, path in rivers_q:
        for qn, fx, fy in QUADS:
            tl = mirror_tiles(M, path, fx, fy)
            put(tl, RIVER)
            rivers_out.append(dict(id=f"river_{name}_{qn}", width_m=RIVER_WIDTH_M,
                                   source_region="", points=to_points(simplify(tl))))
    # cliffs
    cliffs_out = []
    for name, path in cliffs_q:
        for qn, fx, fy in QUADS:
            tl = mirror_tiles(M, path, fx, fy)
            put(tl, CLIFF)
            cliffs_out.append(dict(id=f"cliff_{name}_{qn}", river=f"river_{name}_{qn}", points=to_points(simplify(tl))))
    # roads
    for fa, fb, kind, path in roads_q:
        for qn, fx, fy in QUADS:
            tl = mirror_tiles(M, path, fx, fy)
            ida = node_id(M, fa, *tl[0])
            idb = node_id(M, fb, *tl[-1])
            roads_out.append(dict(
                id=f"road_{ida}__{idb}__{qn}", **{"from": ida}, to=idb, kind=kind,
                points=to_points(simplify(tl)), _tiles=tl, _fords=count_runs(path, river)))
            for p in tl:
                overlay[p[1] * M.w + p[0]] = FORD if overlay[p[1] * M.w + p[0]] in (RIVER, FORD) else ROAD
    # axis links: where a node sits on a mirror axis, join it to its mirror image
    links = {}
    for nm, (x, y) in nodes.items():
        if x == M.qw - 1 or y == M.qh - 1:
            tiles = {(x, y), (M.mx(x), y), (x, M.my(y)), (M.mx(x), M.my(y))}
            for (ax, ay) in tiles:
                for bx, by in ((M.mx(ax), ay), (ax, M.my(ay))):
                    if (bx, by) != (ax, ay) and abs(bx - ax) + abs(by - ay) == 1:
                        key = tuple(sorted(((ax, ay), (bx, by))))
                        links[key] = nm
    for i, (key, nm) in enumerate(sorted(links.items())):
        ida = node_id(M, nm, *key[0])
        roads_out.append(dict(id=f"link_{i}", **{"from": ida}, to=node_id(M, nm, *key[1]), kind="link",
                              points=to_points(list(key)), _tiles=list(key), _fords=0))
        for p in key:
            overlay[p[1] * M.w + p[0]] = ROAD
    # finalize
    for r in roads_out:
        t = r.pop("_tiles")
        r["fords"] = r.pop("_fords")
        r["length_m"] = sum(max(abs(a[0] - b[0]), abs(a[1] - b[1])) * 16 if (a[0] == b[0] or a[1] == b[1])
                            else max(abs(a[0] - b[0]), abs(a[1] - b[1])) * 16 * 14 // 10
                            for a, b in zip(t, t[1:]))
    for r in rivers_out:
        r["source_region"] = M.region_at(*[v // 16 for v in r["points"][0]])
    ford_tiles = [(i % M.w, i // M.w) for i, v in enumerate(overlay) if v == FORD]
    rtiles = {}
    for name, path in rivers_q:
        for qn, fx, fy in QUADS:
            for p in mirror_tiles(M, path, fx, fy):
                rtiles[p] = f"river_{name}_{qn}"
    for (x, y) in ford_tiles:
        fords_out.append(dict(position=metres(x, y), river=rtiles[(x, y)], tile=[x, y]))
    doc = dict(
        format=FORMAT, map_id=M.m["id"], seed=M.m.get("seed"), tile_m=M.tile_m, size_m=M.m["size_m"],
        axes=M.m["axes"],
        source_sha256={k: sha(v) for k, v in M.raw.items()},
        overlay=dict(file="overlay.bin", bytes_per_tile=1, sha256=sha(bytes(overlay)),
                     values={"0": "none", "1": "river", "2": "road", "3": "ford_or_bridge", "4": "cliff"},
                     walkable_on_foot=[0, 2, 3], min_ford_gap_tiles=MIN_FORD_GAP),
        rivers=rivers_out, cliffs=cliffs_out, roads=roads_out, fords=fords_out)
    return doc, bytes(overlay)


# -------------------------------------------------------------- preview ---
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


# ---------------------------------------------------------------- check ---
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


def check(M, out):
    fails = []

    def ok(cond, msg):
        print(("ok   " if cond else "FAIL ") + msg)
        if not cond:
            fails.append(msg)
    doc = json.load(open(os.path.join(out, "roads_rivers.json")))
    ov = open(os.path.join(out, doc["overlay"]["file"]), "rb").read()
    W, H = M.w, M.h
    ok(doc["format"] == FORMAT, "format is 1")
    ok(doc["source_sha256"] == {k: sha(v) for k, v in M.raw.items()}, "built from the current map layers (sha256 match)")
    ok(len(ov) == W * H and sha(ov) == doc["overlay"]["sha256"], "overlay.bin size and sha256 match")
    ok(set(ov) <= {0, 1, 2, 3, 4}, "overlay values are in 0..4")
    ok(all(ov[y * W + x] == ov[y * W + W - 1 - x] == ov[(H - 1 - y) * W + x] for y in range(H) for x in range(W)),
       "overlay is 4-fold mirror symmetric")
    # geometry symmetric (point lists mirrored as sets, direction kept for rivers)
    rset = {tuple(map(tuple, r["points"])) for r in doc["rivers"]}
    mir = lambda pts, fx, fy: tuple((W * 16 - p[0] if fx else p[0], H * 16 - p[1] if fy else p[1]) for p in pts)
    ok(all(mir(p, fx, fy) in rset for p in rset for fx, fy in ((1, 0), (0, 1), (1, 1))), "rivers are 4-fold mirror symmetric")
    sset = {tuple(sorted(map(tuple, r["points"]))) if r["kind"] == "link" else tuple(map(tuple, r["points"])) for r in doc["roads"]}
    sym = True
    for r in doc["roads"]:
        for fx, fy in ((1, 0), (0, 1), (1, 1)):
            m_ = mir(r["points"], fx, fy)
            k = tuple(sorted(m_)) if r["kind"] == "link" else m_
            sym &= k in sset
    ok(sym, "roads are 4-fold mirror symmetric")
    ok(len({r["id"] for r in doc["rivers"]}) == len(doc["rivers"]) and len({r["id"] for r in doc["roads"]}) == len(doc["roads"]),
       "ids are unique")
    cset = {tuple(map(tuple, r["points"])) for r in doc["cliffs"]}
    ok(all(mir(p, fx, fy) in cset for p in cset for fx, fy in ((1, 0), (0, 1), (1, 1))), "cliffs are 4-fold mirror symmetric")
    ok(len(doc["rivers"]) == 8, f"{len(doc['rivers'])} rivers (2 per quadrant, mirrored)")
    # overlay matches the polylines
    exp = bytearray(W * H)
    rt, qt = {}, set()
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
    F = filled_heights(M)
    fold = lambda x, y: (min(x, W - 1 - x), min(y, H - 1 - y))
    rv_land = all(M.t(*(p[0] // 16, p[1] // 16)) >= BEACH for r in doc["rivers"] for p in r["points"])
    ok(rv_land, "river points are on land")
    nodes = canonical_nodes(M)
    keep = True
    for r in doc["rivers"]:
        tl = [fold(*t) for t in rasterize(r["points"])]
        if any(F[b[1]][b[0]] > F[a[1]][a[0]] for a, b in zip(tl, tl[1:])):
            keep = False
        last = tl[-1]
        mx_, my_ = rasterize(r["points"])[-1]
        if not any(M.t(mx_ + dx, my_ + dy) in SEA for dx, dy in N4):
            keep = False
        if any(max(abs(a[0] - n[0]), abs(a[1] - n[1])) <= 3 for a in tl for n in nodes.values()):
            keep = False
    ok(keep, "every river flows downhill (non-increasing filled height), ends at the sea, avoids settlements")
    ok(all(M.ht(*fold(*rasterize(r["points"])[0])) >= 90 for r in doc["rivers"]), "every river starts high on the mountain flank")
    ok(all(r["source_region"] in ("ida", "dikte") for r in doc["rivers"]), "rivers rise on Ida or Dikte")
    # roads on walkable land only
    ok(all(M.t(x, y) >= BEACH for y in range(H) for x in range(W) if ov[y * W + x] in (ROAD, FORD)), "roads and fords are on land")
    ok(all(M.t(x, y) in (BEACH, HILL, MOUNTAIN) for y in range(H) for x in range(W) if ov[y * W + x] == CLIFF), "cliffs are on hill, mountain or coast-end beach tiles")
    ok(all(ov[y * W + x] != FORD or (x, y) in rt for y in range(H) for x in range(W)), "every ford lies on a river tile")
    ok(len(doc["fords"]) == sum(1 for v in ov if v == FORD), "fords list matches the overlay")
    # reachability with fords only as crossings
    homes = {f: tuple(int(v) // 16 for v in hm["capital"]) for f, hm in M.m["homes"].items()}
    kn = tuple(int(v) // 16 for v in M.regions["knossos"]["center"])
    walk = lambda x, y: M.t(x, y) >= BEACH and ov[y * W + x] not in (RIVER, CLIFF)
    reach = flood(M, walk, [kn])
    for f, p in homes.items():
        ok(p in reach, f"{f} reaches Knossos on foot (rivers crossable at fords only)")
    land = [r for r in M.m["regions"] if r["kind"] != "sea"]
    lost = [r["id"] for r in land if tuple(int(v) // 16 for v in r["center"]) not in reach]
    ok(not lost, "every land region centre stays reachable" + (f" (cut: {lost})" if lost else ""))
    # information: would rivers alone cut anyone off if there were no fords?
    nof = flood(M, lambda x, y: M.t(x, y) >= BEACH and ov[y * W + x] not in (RIVER, FORD, CLIFF), [kn])
    cut = [f for f, p in homes.items() if p not in nof]
    print(f"info {len(cut)} homes would need a ford to reach Knossos: {cut}")
    ok(len(cut) >= 2, "at least two homes need a ford to reach Knossos on foot")
    # rivers are barriers: river + cliff wall spans from the sea to the sea
    coast = lambda x, y: any(M.t(x + dx, y + dy) in SEA for dx, dy in N4 if 0 <= x + dx < W and 0 <= y + dy < H)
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
        walled &= any(coast(x, y) for x, y in seen)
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
    # fords per route: 0-1 BFS over road tiles, counting entries into ford runs
    road = lambda x, y: ov[y * W + x] >= ROAD
    for f, p in homes.items():
        dist = {p: 0}
        dq = collections.deque([p])
        while dq:
            x, y = dq.popleft()
            for dx, dy in N8:
                nx, ny = x + dx, y + dy
                if not (0 <= nx < W and 0 <= ny < H) or not road(nx, ny):
                    continue
                c = 1 if (ov[ny * W + nx] == FORD and ov[y * W + x] != FORD) else 0
                nd = dist[(x, y)] + c
                if nd < dist.get((nx, ny), 1 << 30):
                    dist[(nx, ny)] = nd
                    (dq.appendleft if c == 0 else dq.append)((nx, ny))
        ok(kn in dist and dist[kn] <= MAX_FORDS_PER_ROUTE,
           f"{f} -> Knossos by road crosses {dist.get(kn, 'inf')} river(s) (<= {MAX_FORDS_PER_ROUTE})")
    # roads connect every home, polis, port and Knossos
    targets = dict(homes)
    for r in land:
        if r["kind"] in ("neutral_polis", "sacred_polis"):
            targets[r["id"]] = tuple(int(v) // 16 for v in r["center"])
    start = homes["thebes"]
    comp = flood(M, lambda x, y: ov[y * W + x] >= ROAD, [start], corners=True) if ov[start[1] * W + start[0]] >= ROAD else set()
    for name, p in targets.items():
        ok(p in comp, f"road network reaches {name}")
    for pid in ("port_n", "port_s"):
        ends = [r for r in doc["roads"] if pid in (r["from"], r["to"])]
        ok(bool(ends) and all(tuple(v // 16 for v in (r["points"][0] if r["from"] == pid else r["points"][-1])) in comp for r in ends),
           f"road network reaches {pid}")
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
    print(f"wrote {out}: {len(doc['rivers'])} rivers, {len(doc['roads'])} roads, {len(doc['fords'])} fords")
    return 0


if __name__ == "__main__":
    sys.exit(main(sys.argv[1:]))
