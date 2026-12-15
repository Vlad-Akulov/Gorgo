#!/usr/bin/env python3
"""Procedurally generates the full-size Crete design map (maps/crete_proto/).

Usage: gen_crete.py [outdir] [--seed N] [--candidates N] [--jobs N]

Each seed jitters the coast, mountains, forests and every region seed point, so no
two seeds give the same island and nothing is mirrored. Fairness comes from search:
candidates for seeds seed..seed+N-1 are scored by map_fairness.fairness() and the
best one that passes the hard limits is written. Integer hashing only, so the output
is reproducible. The committed files are the source of truth for clients and the
server; rerun this script to change the map, then run check_map.py.

Coordinates: x grows east, y grows south, both in metres from the north-west
corner of the world. Height is metres above sea level. A tile is TILE_M metres.
"""
import hashlib
import json
import math
import multiprocessing
import os
import struct
import sys
import zlib

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import map_fairness  # noqa: E402
import seedutil  # noqa: E402

SEED = 1
JITTER = 0.6             # scales every seed-point / shape jitter; 1.0 = wild islands the search cannot balance
W, H = 192, 128          # tiles
TILE_M = 16
CX0, CY0 = 96.0, 64.0     # nominal island centre, in tiles
RX0, RY0 = 84.0, 44.0     # nominal island radii, in tiles

DEEP, SHALLOW, BEACH, PLAIN, FOREST, HILL, MOUNTAIN = range(7)
TERRAIN = [
    ("deep_sea", False, False, True),
    ("shallow_sea", False, False, True),
    ("beach", True, True, False),
    ("plain", True, True, False),
    ("forest", True, True, False),
    ("hill", True, False, False),
    ("mountain", True, False, False),
]

FACTIONS = ["sparta", "thebes", "athens", "argo"]
GOODS = ["grain", "bronze", "silver", "favor"]
CORNERS = {"nw": (-1, -1), "ne": (1, -1), "sw": (-1, 1), "se": (1, 1)}
HOME_OF = {"thebes": "nw", "athens": "ne", "sparta": "sw", "argo": "se"}
HOME_NAME = {"thebes": "Cadmea Landing", "athens": "Athenian Emporion",
             "sparta": "Lakonian Camp", "argo": "Argo Harbor"}
INNER_NAME = {"nw": "Kydonia", "ne": "Malia", "sw": "Phaistos", "se": "Zakros"}
OUTER_NAME = {"nw": "Harpy Cliffs NW", "ne": "Harpy Cliffs NE",
              "sw": "Harpy Cliffs SW", "se": "Harpy Cliffs SE"}
SEAS = [
    dict(id="sea_n", name="Cretan Sea"), dict(id="sea_s", name="Libyan Sea"),
    dict(id="sea_w", name="Western Strait"), dict(id="sea_e", name="Eastern Strait"),
]
LANES = [
    ("home_thebes", "port_n", "sea_n"), ("port_n", "home_athens", "sea_n"),
    ("home_sparta", "port_s", "sea_s"), ("port_s", "home_argo", "sea_s"),
    ("home_thebes", "home_sparta", "sea_w"), ("home_athens", "home_argo", "sea_e"),
]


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
        norm += amp
        amp *= 0.5
        f *= 2.0
    return total / norm


class Gen:
    """One candidate island for one seed."""

    def __init__(self, seed):
        self.seed = seed

    def jit(self, tag, amp):
        """Deterministic jitter in [-amp, amp] from (seed, tag)."""
        t = sum((i + 1) * ord(c) for i, c in enumerate(tag))
        return (hash2(t, t * 7 + 3, self.seed + 9001) * 2 - 1) * amp * JITTER

    def build(self):
        S, jit = self.seed, self.jit
        self.CX, self.CY = CX0 + jit("cx", 3), CY0 + jit("cy", 3)
        self.RX, self.RY = RX0 + jit("rx", 6), RY0 + jit("ry", 4)
        self.tilt = jit("tilt", 0.10)
        CX, CY = self.CX, self.CY
        land_defs = []

        def add(id, name, kind, pos, weight, goods, **extra):
            land_defs.append(dict(id=id, name=name, kind=kind, seed=pos, weight=weight,
                                  goods=goods, **extra))
        add("knossos", "Knossos", "sacred_polis", (CX + jit("kx", 4), CY + jit("ky", 3)), 1.15,
            dict(grain=1, bronze=0, silver=2, favor=4),
            note="Palace on the surface; the Labyrinth lies beneath it.")
        for fac, c in HOME_OF.items():
            sx, sy = CORNERS[c]
            add(f"home_{fac}", HOME_NAME[fac], "home",
                (CX + sx * (47.5 + jit("hx" + c, 6)), CY + sy * (24.9 + jit("hy" + c, 4.5))),
                1.0, dict(grain=3, bronze=1, silver=1, favor=0), faction=fac)
        for c, (sx, sy) in CORNERS.items():
            add(f"polis_{c}", INNER_NAME[c], "neutral_polis",
                (CX + sx * (24.5 + jit("px" + c, 5)), CY + sy * (13.5 + jit("py" + c, 3.5))), 1.0,
                dict(grain=4, bronze=0, silver=1, favor=1))
        for c, (sx, sy) in CORNERS.items():
            add(f"wild_{c}", OUTER_NAME[c], "wild",
                (CX + sx * (62.5 + jit("wx" + c, 5)), CY + sy * (17.5 + jit("wy" + c, 4))), 1.0,
                dict(grain=0, bronze=1, silver=0, favor=2), minor_monster="harpy_flock")
        add("ida", "Mount Ida", "mountain", (CX - 54.5 + jit("ix", 6), CY + jit("iy", 8)), 1.15,
            dict(grain=0, bronze=4, silver=3, favor=0))
        add("dikte", "Mount Dikte", "mountain", (CX + 54.5 + jit("dx", 6), CY + jit("dy", 8)), 1.15,
            dict(grain=0, bronze=4, silver=3, favor=0))
        add("port_n", "Heraklion Harbor", "port", (CX + jit("nx", 12), CY - 31 + jit("ny", 3)), 0.9,
            dict(grain=1, bronze=0, silver=3, favor=0))
        add("port_s", "Matala Harbor", "port", (CX + jit("sx", 12), CY + 31 + jit("sy", 3)), 0.9,
            dict(grain=1, bronze=0, silver=3, favor=0))
        self.LAND = land_defs
        # mountain massifs: own size and height per seed
        self.massifs = []
        for r in land_defs:
            if r["kind"] == "mountain":
                self.massifs.append((r["seed"], 10.5 + 5.5 * (jit("ms" + r["id"], 1) * .5 + .5),
                                     165 + 80 * (jit("mp" + r["id"], 1) * .5 + .5)))
        # procedural balancing: nudge Voronoi weights so the four homes (and the four poleis)
        # own similar areas whatever the coast did; the seed still decides where everything is
        for _ in range(5):
            self.assign_regions()
            for group in ("home", "neutral_polis"):
                rs = [r for r in land_defs if r["kind"] == group]
                tiles = {r["id"]: self.region.count(self.ridx[r["id"]]) for r in rs}
                mean = sum(tiles.values()) / len(rs)
                for r in rs:
                    r["weight"] *= (mean / max(tiles[r["id"]], 1)) ** 0.5
        self.render()
        return self.document()

    def ell(self, x, y):
        dx, dy = x - self.CX, y - self.CY
        c, s = math.cos(self.tilt), math.sin(self.tilt)
        return math.hypot((dx * c + dy * s) / self.RX, (-dx * s + dy * c) / self.RY)

    def _prepare(self):
        """Everything render() needs that does not depend on the Voronoi weights (computed once per candidate).

        The land mask, noise, coast flags, massif heights and the sea layers are pure functions of the seed
        and the (fixed) region seed points; only the weights change between balancing passes.
        """
        if getattr(self, "_prep", None):
            return
        S, LAND = self.seed, self.LAND
        CX, CY = self.CX, self.CY
        w2, w3 = self.jit("w2", 6.28), self.jit("w3", 6.28)
        seeds = [r["seed"] for r in LAND]
        land = [[False] * W for _ in range(H)]
        for y in range(H):
            fy = y + 0.5
            lrow = land[y]
            for x in range(W):
                fx = x + 0.5
                rim = 0.95 + 0.30 * (fbm(fx * 0.07, fy * 0.09, S + 7) - 0.5)
                a = math.atan2(fy - CY, fx - CX)
                rim += 0.07 * math.sin(2 * a + w2) + 0.05 * math.sin(3 * a + w3)
                ok = self.ell(fx, fy) < rim
                if not ok:  # land is always present under every region seed
                    for sx, sy in seeds:
                        if math.hypot(fx - sx, fy - sy) < 4.0:
                            ok = True
                            break
                lrow[x] = ok
        self.land = land
        ridx = {rid: i for i, rid in enumerate([r["id"] for r in LAND] + [s["id"] for s in SEAS])}
        sea_idx = [ridx[s["id"]] for s in SEAS]
        pi = math.pi
        tiles = []       # land tiles: (i, fx, fy, hypot to every region seed, coast, n, hmt, forest)
        sea_region = {}  # i -> region index
        sea_terrain = {}
        for y in range(H):
            fy = y + 0.5
            for x in range(W):
                i = y * W + x
                fx = x + 0.5
                if land[y][x]:
                    coast = False
                    for dx, dy in ((1, 0), (-1, 0), (0, 1), (0, -1)):
                        nx, ny = x + dx, y + dy
                        if not (0 <= nx < W and 0 <= ny < H and land[ny][nx]):
                            coast = True
                            break
                    n = fbm(fx * 0.12, fy * 0.12, S + 1)
                    hmt = 0.0
                    for (sx, sy), sig, peak in self.massifs:
                        d = math.hypot(fx - sx, (fy - sy) * 1.2)
                        hmt = max(hmt, peak * math.exp(-(d / sig) ** 2))
                    forest = hash2(int(fx * 0.35), int(fy * 0.35), S + 3) > 0.45 and fbm(fx * 0.2, fy * 0.2, S + 5) > 0.5
                    ds = tuple(math.hypot(fx - sx, (fy - sy) * 1.25) for sx, sy in seeds)
                    tiles.append((i, ds, coast, n, hmt, forest))
                else:
                    a = math.atan2((fy - CY) / self.RY, (fx - CX) / self.RX)
                    sector = (0 if -pi / 4 <= a < pi / 4 else
                              1 if pi / 4 <= a < 3 * pi / 4 else
                              2 if -3 * pi / 4 <= a < -pi / 4 else 3)
                    # sea order in SEAS: n, s, w, e
                    name = ("sea_e", "sea_s", "sea_n", "sea_w")[sector]
                    sea_region[i] = ridx[name]
                    near = False
                    for dx in range(-3, 4):
                        for dy in range(-3, 4):
                            nx, ny = x + dx, y + dy
                            if 0 <= nx < W and 0 <= ny < H and land[ny][nx]:
                                near = True
                                break
                        if near:
                            break
                    sea_terrain[i] = SHALLOW if near else DEEP
        self._prep = (tiles, sea_region, sea_terrain, ridx)
        self.ridx = ridx
        self.region_ids = [r["id"] for r in LAND] + [s["id"] for s in SEAS]

    def assign_regions(self):
        """Region layer only (all the balancing loop needs)."""
        self._prepare()
        tiles, sea_region, _, ridx = self._prep
        ws = [r["weight"] for r in self.LAND]
        region = bytearray(W * H)
        for i, v in sea_region.items():
            region[i] = v
        for t in tiles:
            vals = [d / wt for d, wt in zip(t[1], ws)]
            region[t[0]] = vals.index(min(vals))
        self.region = region
        return region

    def render(self):
        self.assign_regions()
        tiles, _, sea_terrain, ridx = self._prep
        region = self.region
        LAND = self.LAND
        kinds = [r["kind"] for r in LAND]
        terrain = bytearray(W * H); height = bytearray(W * H)
        for i, t in sea_terrain.items():
            terrain[i] = t
        for i, ds, coast, n, hmt, forest in tiles:
            kind = kinds[region[i]]
            h = 8 + 110 * max(0.0, n - 0.25) + hmt
            if kind in ("home", "sacred_polis", "neutral_polis", "port"):
                h = 4 + 10 * n + hmt * 0.3
            if coast:
                t, h = BEACH, min(h, 3)
            elif h > 120:
                t = MOUNTAIN
            elif h > 48:
                t = HILL
            elif forest:
                t = FOREST
            else:
                t = PLAIN
            terrain[i], height[i] = t, int(min(255, h))
        self.terrain, self.height = terrain, height

    def coast_radius(self, a):
        """Distance (tiles, in the elliptic frame) from the centre to the last land tile along angle a."""
        last = 0.0
        for k in range(1, 200):
            r = k * 0.01
            x = self.CX + r * self.RX * math.cos(a); y = self.CY + r * self.RY * math.sin(a)
            xi, yi = int(x), int(y)
            if 0 <= xi < W and 0 <= yi < H and self.land[yi][xi]:
                last = r
        return last

    def document(self):
        S, LAND, CX, CY = self.seed, self.LAND, self.CX, self.CY
        region_ids, ridx = self.region_ids, self.ridx
        terrain, height, region = self.terrain, self.height, self.region
        stats = {rid: dict(tiles=0, sx=0.0, sy=0.0, coast=False) for rid in region_ids}
        adj = {rid: set() for rid in region_ids}
        for y in range(H):
            for x in range(W):
                rid = region_ids[region[y * W + x]]
                s = stats[rid]
                s["tiles"] += 1; s["sx"] += x + 0.5; s["sy"] += y + 0.5
                for dx, dy in ((1, 0), (0, 1)):
                    nx, ny = x + dx, y + dy
                    if nx < W and ny < H:
                        other = region_ids[region[ny * W + nx]]
                        if other != rid:
                            adj[rid].add(other); adj[other].add(rid)
                if terrain[y * W + x] == BEACH:
                    s["coast"] = True

        def tile_m(t):
            return [round(t[0] * TILE_M, 1), round(t[1] * TILE_M, 1)]

        def snap_land(r):
            sx, sy = r["seed"]
            best, bd = None, 1e9
            for y in range(H):
                for x in range(W):
                    if region_ids[region[y * W + x]] == r["id"] and terrain[y * W + x] in ((PLAIN, FOREST, HILL, MOUNTAIN) if r['kind'] == 'mountain' else (PLAIN, FOREST, HILL)):
                        d = (round(math.hypot(x + 0.5 - sx, y + 0.5 - sy), 6), y, x)
                        if best is None or d < bd:
                            best, bd = (x + 0.5, y + 0.5), d
            if best is None:
                raise ValueError(f"region {r['id']} has no inland tile")
            return best

        def nearest_beach(rid, to):
            best, bd = None, 1e9
            for y in range(H):
                for x in range(W):
                    if region_ids[region[y * W + x]] == rid and terrain[y * W + x] == BEACH:
                        d = math.hypot(x + 0.5 - to[0], y + 0.5 - to[1])
                        if d < bd:
                            best, bd = (x + 0.5, y + 0.5), d
            if best is None:
                raise ValueError(f"region {rid} has no beach")
            return best

        regions = []
        for r in LAND:
            s = stats[r["id"]]
            entry = dict(id=r["id"], index=ridx[r["id"]], name=r["name"], kind=r["kind"],
                         center=tile_m(snap_land(r)), tiles=s["tiles"], coastal=s["coast"],
                         neighbors=sorted(adj[r["id"]]), goods=r["goods"])
            for k in ("faction", "note", "minor_monster"):
                if k in r:
                    entry[k] = r[k]
            regions.append(entry)
        for sea in SEAS:
            s = stats[sea["id"]]
            if not s["tiles"]:
                raise ValueError("empty sea")
            regions.append(dict(id=sea["id"], index=ridx[sea["id"]], name=sea["name"], kind="sea",
                                center=tile_m((s["sx"] / s["tiles"], s["sy"] / s["tiles"])),
                                tiles=s["tiles"], coastal=True, neighbors=sorted(adj[sea["id"]]),
                                goods=dict(grain=0, bronze=0, silver=0, favor=0)))
        by_id = {r["id"]: r for r in regions}

        homes = {}
        for fac in FACTIONS:
            rid = f"home_{fac}"
            c = by_id[rid]["center"]
            beach = nearest_beach(rid, (c[0] / TILE_M, c[1] / TILE_M))
            homes[fac] = dict(region=rid, capital=c, spawn_radius_m=40, harbor=tile_m(beach),
                              note="capital is where the city-builder/RTS core sits; harbor is where ships dock")

        # sea lanes: offshore arcs that follow this seed's coast (3 tiles outside the last land tile)
        def ang(p):
            return math.atan2((p[1] - CY) / self.RY, (p[0] - CX) / self.RX)

        def offshore(a):
            r = self.coast_radius(a) + 0.08
            return (CX + r * self.RX * math.cos(a), CY + r * self.RY * math.sin(a))
        lanes = []
        for i, (a_id, b_id, sea) in enumerate(LANES):
            pa = nearest_beach(a_id, (CX + 2 * (by_id[a_id]["center"][0] / TILE_M - CX),
                                      CY + 2 * (by_id[a_id]["center"][1] / TILE_M - CY)))
            pb = nearest_beach(b_id, (CX + 2 * (by_id[b_id]["center"][0] / TILE_M - CX),
                                      CY + 2 * (by_id[b_id]["center"][1] / TILE_M - CY)))
            a0, a1 = ang(pa), ang(pb)
            da = (a1 - a0 + math.pi) % (2 * math.pi) - math.pi
            pts = [pa] + [offshore(a0 + da * k / 8) for k in range(9)] + [pb]
            length = sum(math.hypot(pts[j + 1][0] - pts[j][0], pts[j + 1][1] - pts[j][1]) for j in range(len(pts) - 1)) * TILE_M
            lanes.append(dict(id=f"lane_{i}", a=a_id, b=b_id, sea=sea, length_m=round(length),
                              waypoints=[tile_m(p) for p in pts]))

        # monster routes follow the new geometry
        ring_ids = sorted(("polis_nw", "polis_ne", "polis_se", "polis_sw"),
                          key=lambda rid: ang([v / TILE_M for v in by_id[rid]["center"]]))
        coast_loop = []
        for k in range(16):
            a = 2 * math.pi * k / 16 + math.pi / 16
            r = 0.86 * self.coast_radius(a)
            coast_loop.append(tile_m((CX + r * self.RX * math.cos(a), CY + r * self.RY * math.sin(a))))
        monsters = [
            dict(id="minotaur", tier="legend", species="minotaur", behavior="minotaur", home="labyrinth",
                 position=by_id["knossos"]["center"], layer="labyrinth",
                 reward=["horn_relic", "kleos_big", "labyrinth_victory"],
                 note="Never leaves the Labyrinth; grows stronger each failed attempt."),
            dict(id="cretan_bull", tier="heroic", species="cretan_bull", behavior="cretan_bull", home="polis_ring",
                 route=[by_id[r]["center"] for r in ring_ids], route_closed=True,
                 start_index="seeded", reward=["tusk_relic", "kleos_medium"],
                 note="Roams the four neutral poleis; whoever it tramples loses the city's output for a season. "
                      "Bait that pulls every genre into one fight."),
            dict(id="talos", tier="heroic", species="talos", behavior="talos", home="coast",
                 route=coast_loop, route_closed=True, start_index="seeded",
                 reward=["bronze_haul", "ichor_relic"],
                 note="Bronze giant that circles the coast on a fixed schedule; the schedule is public."),
            dict(id="scylla", tier="heroic", species="scylla", behavior="scylla", home="sea_w",
                 position=by_id["sea_w"]["center"], layer="sea",
                 reward=["lane_open", "kleos_medium"], note="Guards the Western Strait lane."),
        ]
        for c in CORNERS:
            monsters.append(dict(id=f"harpies_{c}", tier="minor", species="harpy_flock", behavior="harpy_flock_roost", home=f"wild_{c}",
                                 position=by_id[f"wild_{c}"]["center"], layer="surface",
                                 reward=["favor_small"], note="Nesting flock; air-defence if allied."))
        monsters.append(dict(id="charybdis", tier="heroic", species="charybdis", behavior="charybdis", home="sea_e",
                             position=by_id["sea_e"]["center"], layer="sea",
                             reward=["lane_open", "kleos_medium"],
                             note="Whirlpool guarding the Eastern Strait; its tide cycle is public, so the lane is timed."))
        for mo in monsters:
            if "route" in mo:
                mo["seed"] = seedutil.monster_seed(S, mo["id"])  # base seed; runtime: splitmix64(base ^ match_seed)
        kc = by_id["knossos"]["center"]
        # Fair labyrinth (world/labyrinth/fair_labyrinth.cpp, client fair_labyrinth_gen.gd gate_cells): gates at
        # cells (20,0) and (20,40) of the 41x41 grid, i.e. 20 cells = 80 m north and south of the centre cell.
        gate_off = 20 * 4
        labyrinth = dict(
            layer="labyrinth", entrances=[
                dict(id="gate_n", position=[kc[0], round(kc[1] - gate_off, 1)]),
                dict(id="gate_s", position=[kc[0], round(kc[1] + gate_off, 1)])],
            size_cells=[41, 41], cell_m=4,
            reshuffle="each season; the maze is a pure function of (match_seed, season), so the server "
                      "replicates only the season number and every client regenerates the same maze",
            shaft_regions=["polis_nw", "polis_ne", "polis_se", "polis_sw"],
            shafts_open_per_season=2,
            note="Shaft pairs open between neighbouring poleis of the ring, giving a short cut past the centre.")

        layers = {}
        for name, data in (("terrain", terrain), ("height", height), ("region", region)):
            layers[name] = dict(file=f"{name}.bin", bytes_per_tile=1, sha256=hashlib.sha256(data).hexdigest())
        return dict(
            format=1, id="crete_proto", name="Crete (prototype)", seed=S, symmetry="none",
            size_tiles=[W, H], tile_m=TILE_M, size_m=[W * TILE_M, H * TILE_M],
            axes="x east, y south, metres from north-west corner; height in metres",
            layers=layers,
            terrain_types=[dict(id=i, name=n, walkable=w, buildable=b, sailable=s)
                           for i, (n, w, b, s) in enumerate(TERRAIN)],
            factions=FACTIONS, goods=GOODS,
            regions=regions, homes=homes, sea_lanes=lanes,
            monsters=monsters, hazards=[], labyrinth=labyrinth)


def score_seed(s):
    """Build and score one candidate. Returns (table_row, fairness_or_None); pure function of s."""
    g = Gen(s)
    try:
        doc = g.build()
        f = map_fairness.fairness(doc, g.terrain)
    except ValueError as e:
        return dict(seed=s, score=None, ok=False, note=str(e)), None
    return dict(seed=s, score=f["score"], ok=f["ok"], reachable=f["reachable"], spreads=f["spreads"]), f


def _score_row(s):
    return score_seed(s)[0]


def search(seed, n, quiet=False, jobs=None):
    """Score candidates seed..seed+n-1; return (best_gen, best_doc, best_fairness) and the table.

    Candidates are scored in worker processes (jobs, default cpu count; 1 = serial in-process). The result
    does not depend on jobs: rows come back in seed order and the first lowest-scoring passing seed wins.
    The winner is rebuilt in this process so no large objects cross process boundaries.
    """
    seeds = list(range(seed, seed + n))
    jobs = max(1, min(jobs or os.cpu_count() or 1, len(seeds)))
    if jobs == 1:
        table = [_score_row(s) for s in seeds]
    else:
        with multiprocessing.Pool(jobs) as pool:
            table = pool.map(_score_row, seeds, chunksize=1)
    best_row = None
    for row in table:
        if row["ok"] and (best_row is None or row["score"] < best_row["score"]):
            best_row = row
    if best_row is None:
        return None, table
    g = Gen(best_row["seed"])
    doc = g.build()
    f = map_fairness.fairness(doc, g.terrain)
    return (g, doc, f), table


def print_table(table, chosen):
    keys = ["knossos_path", "polis_path", "mountain_path", "goods_nearest", "monster_mean_m",
            "home_area_tiles", "polis_area_tiles"]
    print("seed  score   ok  " + " ".join(k[:9].rjust(9) for k in keys))
    for t in sorted(table, key=lambda t: (t["score"] is None, t["score"] or 0)):
        sp = t.get("spreads")
        cells = " ".join(f"{sp[k]:9.1%}" for k in keys) if sp else t.get("note", "")
        print(f"{t['seed']:4d} {t['score'] if t['score'] is not None else float('nan'):6.3f}  "
              f"{'Y' if t['ok'] else 'n'}{'*' if t['seed'] == chosen else ' '} {cells}")


def main(outdir, seed=SEED, n=64, jobs=None):
    best, table = search(seed, n, jobs=jobs)
    if best is None:
        print_table(table, None)
        sys.exit("no candidate passed the hard limits; widen --candidates")
    g, doc, f = best
    print_table(table, doc["seed"])
    top = sorted((t for t in table if t["ok"]), key=lambda t: t["score"])[:8]
    doc["fairness"] = dict(
        limit=f["limit"], score=f["score"], spreads=f["spreads"], values=f["values"],
        search=dict(first_seed=seed, candidates=n, passed=sum(t["ok"] for t in table),
                    top=[dict(seed=t["seed"], score=t["score"]) for t in top]))
    for name, data in (("terrain", g.terrain), ("height", g.height), ("region", g.region)):
        with open(os.path.join(outdir, f"{name}.bin"), "wb") as fh:
            fh.write(data)
    with open(os.path.join(outdir, "map.json"), "w") as fh:
        json.dump(doc, fh, indent=1, sort_keys=False)
        fh.write("\n")
    write_preview(os.path.join(outdir, "preview.png"), g.terrain, g.height, g.region, doc)
    print(f"chosen seed {doc['seed']} score {f['score']}")


PALETTE = {DEEP: (20, 52, 96), SHALLOW: (52, 110, 150), BEACH: (222, 205, 150),
           PLAIN: (120, 160, 80), FOREST: (62, 112, 62), HILL: (150, 140, 90), MOUNTAIN: (130, 126, 122)}


def write_preview(path, terrain, height, region, doc, scale=5):
    w, h = W * scale, H * scale
    px = bytearray(w * h * 3)

    def put(x, y, c):
        if 0 <= x < w and 0 <= y < h:
            o = (y * w + x) * 3
            px[o:o + 3] = bytes(c)
    for y in range(H):
        for x in range(W):
            i = y * W + x
            c = PALETTE[terrain[i]]
            sh = 1.0 + (height[i] - 60) / 600.0 if terrain[i] >= BEACH else 1.0
            c = tuple(max(0, min(255, int(v * sh))) for v in c)
            border = (x + 1 < W and region[i + 1] != region[i]) or (y + 1 < H and region[i + W] != region[i])
            for dy in range(scale):
                for dx in range(scale):
                    put(x * scale + dx, y * scale + dy, c)
            if border:
                for k in range(scale):
                    put(x * scale + scale - 1, y * scale + k, (30, 30, 30)) if x + 1 < W and region[i + 1] != region[i] else None
                    put(x * scale + k, y * scale + scale - 1, (30, 30, 30)) if y + 1 < H and region[i + W] != region[i] else None
    col = {"sparta": (210, 40, 40), "thebes": (150, 60, 200), "athens": (240, 240, 250), "argo": (240, 180, 30)}

    def dot(mx, my, c, r=4):
        for dy in range(-r, r + 1):
            for dx in range(-r, r + 1):
                put(int(mx / TILE_M * scale) + dx, int(my / TILE_M * scale) + dy, c)
    for fac, hm in doc["homes"].items():
        dot(*hm["capital"], col[fac], 6)
    for r in doc["regions"]:
        if r["kind"] in ("neutral_polis", "sacred_polis", "port"):
            dot(*r["center"], (255, 255, 255) if r["kind"] != "sacred_polis" else (255, 90, 90), 3)
    for m in doc["monsters"]:
        if "position" in m:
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


if __name__ == "__main__":
    args = sys.argv[1:]
    seed, n, out, jobs = SEED, 64, None, None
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
    out = out or os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "..", "maps", "crete_proto")
    os.makedirs(out, exist_ok=True)
    main(out, seed, n, jobs)
