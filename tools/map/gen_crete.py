#!/usr/bin/env python3
"""Generates the full-size Crete design map (maps/crete_proto/).

Everything is derived from the hand-authored skeleton below plus a seed, with
integer hashing only, so the output is reproducible. The committed files are
the source of truth for clients and the server; rerun this script to change
the map, then run validate_map.py.

Coordinates: x grows east, y grows south, both in metres from the north-west
corner of the world. Height is metres above sea level. A tile is TILE_M metres.
"""
import hashlib
import json
import math
import os
import struct
import sys
import zlib

SEED = 1
W, H = 192, 128          # tiles
TILE_M = 16
CX, CY = 96.0, 64.0       # island centre, in tiles
RX, RY = 84.0, 44.0       # island radii, in tiles

# terrain type ids (kept in sync with TERRAIN below)
DEEP, SHALLOW, BEACH, PLAIN, FOREST, HILL, MOUNTAIN = range(7)
TERRAIN = [
    # name, walk (foot units), build, sail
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


def hash2(x, y, seed):
    h = (x * 374761393 + y * 668265263 + seed * 2246822519) & 0xFFFFFFFF
    h = ((h ^ (h >> 13)) * 1274126177) & 0xFFFFFFFF
    return ((h ^ (h >> 16)) & 0xFFFF) / 65535.0


def vnoise(x, y, seed):
    """Smooth value noise in [0,1]."""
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


def mirror(x, y):
    """4-fold mirror about the island centre: the prototype is fair by construction."""
    return abs(x - CX), abs(y - CY)


# --- hand-authored skeleton ---------------------------------------------------
# Offsets are (dx, dy) in tiles from the island centre, for the north-east
# quadrant; mirrored to the other quadrants where "mirror" says so.
def q(dx, dy, sx, sy):
    return (CX + dx * sx, CY + dy * sy)

LAND = []  # filled below: dicts with id, name, kind, seed point, weight, goods

def add(id, name, kind, pos, weight, goods, **extra):
    LAND.append(dict(id=id, name=name, kind=kind, seed=pos, weight=weight,
                     goods=goods, **extra))

add("knossos", "Knossos", "sacred_polis", (CX, CY), 1.15,
    dict(grain=1, bronze=0, silver=2, favor=4),
    note="Palace on the surface; the Labyrinth lies beneath it.")

# corners: signs are (sx, sy) with -1 = west/north
CORNERS = {
    "nw": (-1, -1), "ne": (1, -1), "sw": (-1, 1), "se": (1, 1),
}
HOME_OF = {"thebes": "nw", "athens": "ne", "sparta": "sw", "argo": "se"}
HOME_NAME = {"thebes": "Cadmea Landing", "athens": "Athenian Emporion",
             "sparta": "Lakonian Camp", "argo": "Argo Harbor"}
INNER_NAME = {"nw": "Kydonia", "ne": "Malia", "sw": "Phaistos", "se": "Zakros"}
OUTER_NAME = {"nw": "Harpy Cliffs NW", "ne": "Harpy Cliffs NE",
              "sw": "Harpy Cliffs SW", "se": "Harpy Cliffs SE"}

for fac, c in HOME_OF.items():
    sx, sy = CORNERS[c]
    add(f"home_{fac}", HOME_NAME[fac], "home", q(0.80 * RX * 0.7071, 0.80 * RY * 0.7071, sx, sy),
        1.0, dict(grain=3, bronze=1, silver=1, favor=0), faction=fac)
for c, (sx, sy) in CORNERS.items():
    add(f"polis_{c}", INNER_NAME[c], "neutral_polis", q(24.5, 13.5, sx, sy), 1.0,
        dict(grain=4, bronze=0, silver=1, favor=1))
for c, (sx, sy) in CORNERS.items():
    add(f"wild_{c}", OUTER_NAME[c], "wild", q(62.5, 17.5, sx, sy), 1.0,
        dict(grain=0, bronze=1, silver=0, favor=2), minor_monster="harpy_flock")
add("ida", "Mount Ida", "mountain", (CX - 54.5, CY), 1.15,
    dict(grain=0, bronze=4, silver=3, favor=0))
add("dikte", "Mount Dikte", "mountain", (CX + 54.5, CY), 1.15,
    dict(grain=0, bronze=4, silver=3, favor=0))
add("port_n", "Heraklion Harbor", "port", (CX, CY - 31), 0.9,
    dict(grain=1, bronze=0, silver=3, favor=0))
add("port_s", "Matala Harbor", "port", (CX, CY + 31), 0.9,
    dict(grain=1, bronze=0, silver=3, favor=0))

SEAS = [
    dict(id="sea_n", name="Cretan Sea", dir=(0, -1)),
    dict(id="sea_s", name="Libyan Sea", dir=(0, 1)),
    dict(id="sea_w", name="Western Strait", dir=(-1, 0)),
    dict(id="sea_e", name="Eastern Strait", dir=(1, 0)),
]

# Sea lanes between ports. Each is routed offshore along the island's rim.
PORT_OF_HOME = {f: f"home_{f}" for f in FACTIONS}
LANES = [
    ("home_thebes", "port_n", "sea_n"), ("port_n", "home_athens", "sea_n"),
    ("home_sparta", "port_s", "sea_s"), ("port_s", "home_argo", "sea_s"),
    ("home_thebes", "home_sparta", "sea_w"), ("home_athens", "home_argo", "sea_e"),
]


def main(outdir):
    land_ids = [r["id"] for r in LAND]
    sea_ids = [s["id"] for s in SEAS]
    region_ids = land_ids + sea_ids
    ridx = {rid: i for i, rid in enumerate(region_ids)}
    assert len(region_ids) < 255

    terrain = bytearray(W * H)
    height = bytearray(W * H)
    region = bytearray(W * H)

    def ell(x, y):
        return math.hypot((x - CX) / RX, (y - CY) / RY)

    # land mask and a first pass at heights, mirrored
    land = [[False] * W for _ in range(H)]
    for y in range(H):
        for x in range(W):
            mx, my = mirror(x + 0.5, y + 0.5)
            rim = 0.90 + 0.55 * (fbm(mx * 0.07, my * 0.09, SEED + 7) - 0.5)
            land[y][x] = ell(x + 0.5, y + 0.5) < rim

    def is_land(x, y):
        return 0 <= x < W and 0 <= y < H and land[y][x]

    for y in range(H):
        for x in range(W):
            i = y * W + x
            fx, fy = x + 0.5, y + 0.5
            if land[y][x]:
                best, bd = None, 1e9
                for r in LAND:
                    sx, sy = r["seed"]
                    d = math.hypot(fx - sx, (fy - sy) * 1.25) / r["weight"]
                    if d < bd:
                        best, bd = r, d
                region[i] = ridx[best["id"]]
                coast = any(not is_land(x + dx, y + dy)
                            for dx, dy in ((1, 0), (-1, 0), (0, 1), (0, -1)))
                mx, my = mirror(fx, fy)
                n = fbm(mx * 0.12, my * 0.12, SEED + 1)
                hmt = 0.0
                for r in LAND:
                    if r["kind"] == "mountain":
                        sx, sy = r["seed"]
                        d = math.hypot(fx - sx, (fy - sy) * 1.2)
                        hmt = max(hmt, 200 * math.exp(-(d / 13.0) ** 2))
                h = 8 + 110 * max(0.0, n - 0.25) + hmt
                kind = best["kind"]
                if kind in ("home", "sacred_polis", "neutral_polis", "port"):
                    h = 4 + 10 * n + hmt * 0.3        # settlements sit on gentle ground
                if coast:
                    t, h = BEACH, min(h, 3)
                elif h > 120:
                    t = MOUNTAIN
                elif h > 48:
                    t = HILL
                elif hash2(int(mx * 0.35), int(my * 0.35), SEED + 3) > 0.45 and fbm(mx * 0.2, my * 0.2, SEED + 5) > 0.5:
                    t = FOREST
                else:
                    t = PLAIN
                terrain[i], height[i] = t, int(min(255, h))
            else:
                # sea region by sector of the ellipse; shallow within 0.08 of the rim
                a = math.atan2((fy - CY) / RY, (fx - CX) / RX)
                sector = ("sea_e" if -math.pi / 4 <= a < math.pi / 4 else
                          "sea_s" if math.pi / 4 <= a < 3 * math.pi / 4 else
                          "sea_n" if -3 * math.pi / 4 <= a < -math.pi / 4 else "sea_w")
                region[i] = ridx[sector]
                near = any(is_land(x + dx, y + dy) for dx in range(-3, 4) for dy in range(-3, 4))
                terrain[i] = SHALLOW if near else DEEP
                height[i] = 0

    # --- derived region data -------------------------------------------------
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
        """Nearest tile owned by the region and not sea, to the seed point."""
        sx, sy = r["seed"]
        best, bd = None, (1e9, 1e9)
        for y in range(H):
            for x in range(W):
                if region_ids[region[y * W + x]] == r["id"] and terrain[y * W + x] in (PLAIN, FOREST, HILL):
                    # ties go to the tile nearer the island centre, so mirrored regions pick mirrored tiles
                    d = (round(math.hypot(x + 0.5 - sx, y + 0.5 - sy), 6),
                         round(math.hypot(x + 0.5 - CX, y + 0.5 - CY), 6))
                    if d < bd:
                        best, bd = (x + 0.5, y + 0.5), d
        return best

    def nearest_beach(rid, to):
        best, bd = None, 1e9
        for y in range(H):
            for x in range(W):
                if region_ids[region[y * W + x]] == rid and terrain[y * W + x] == BEACH:
                    d = math.hypot(x + 0.5 - to[0], y + 0.5 - to[1])
                    if d < bd:
                        best, bd = (x + 0.5, y + 0.5), d
        return best

    regions = []
    for r in LAND:
        s = stats[r["id"]]
        centre = snap_land(r)
        entry = dict(
            id=r["id"], index=ridx[r["id"]], name=r["name"], kind=r["kind"],
            center=tile_m(centre), tiles=s["tiles"], coastal=s["coast"],
            neighbors=sorted(adj[r["id"]]), goods=r["goods"])
        for k in ("faction", "note", "minor_monster"):
            if k in r:
                entry[k] = r[k]
        regions.append(entry)
    for sidx, sea in enumerate(SEAS):
        s = stats[sea["id"]]
        regions.append(dict(id=sea["id"], index=ridx[sea["id"]], name=sea["name"], kind="sea",
                            center=tile_m((s["sx"] / s["tiles"], s["sy"] / s["tiles"])),
                            tiles=s["tiles"], coastal=True,
                            neighbors=sorted(adj[sea["id"]]), goods=dict(grain=0, bronze=0, silver=0, favor=0)))

    by_id = {r["id"]: r for r in regions}

    # --- home cities -----------------------------------------------------------
    homes = {}
    for fac in FACTIONS:
        rid = f"home_{fac}"
        c = by_id[rid]["center"]
        beach = nearest_beach(rid, (c[0] / TILE_M, c[1] / TILE_M))
        homes[fac] = dict(
            region=rid, capital=c, spawn_radius_m=40,
            harbor=tile_m(beach),
            # the shooter's drop-in point and the RTS's first-base area sit apart from the capital
            note="capital is where the city-builder/RTS core sits; harbor is where ships dock")

    # --- sea lanes -----------------------------------------------------------------
    def rim_point(tile_xy, d=1.10):
        a = math.atan2((tile_xy[1] - CY) / RY, (tile_xy[0] - CX) / RX)
        return a, (CX + d * RX * math.cos(a), CY + d * RY * math.sin(a))

    lanes = []
    for i, (a_id, b_id, sea) in enumerate(LANES):
        pa = nearest_beach(a_id, (CX + 2 * (by_id[a_id]["center"][0] / TILE_M - CX),
                                  CY + 2 * (by_id[a_id]["center"][1] / TILE_M - CY)))
        pb = nearest_beach(b_id, (CX + 2 * (by_id[b_id]["center"][0] / TILE_M - CX),
                                  CY + 2 * (by_id[b_id]["center"][1] / TILE_M - CY)))
        a0, p0 = rim_point(pa); a1, p1 = rim_point(pb)
        da = (a1 - a0 + math.pi) % (2 * math.pi) - math.pi
        pts = [pa] + [(CX + 1.10 * RX * math.cos(a0 + da * k / 6), CY + 1.10 * RY * math.sin(a0 + da * k / 6))
                      for k in range(7)] + [pb]
        length = sum(math.hypot(pts[j + 1][0] - pts[j][0], pts[j + 1][1] - pts[j][1]) for j in range(len(pts) - 1)) * TILE_M
        lanes.append(dict(id=f"lane_{i}", a=a_id, b=b_id, sea=sea, length_m=round(length),
                          waypoints=[tile_m(p) for p in pts]))

    # --- monsters ---------------------------------------------------------------------
    def ring(points_regions):
        return [by_id[r]["center"] for r in points_regions]

    coast_loop = []
    for k in range(16):
        a = 2 * math.pi * k / 16 + math.pi / 16
        coast_loop.append(tile_m((CX + 0.80 * RX * math.cos(a), CY + 0.80 * RY * math.sin(a))))
    monsters = [
        dict(id="minotaur", tier="legend", species="minotaur", home="labyrinth",
             position=by_id["knossos"]["center"], layer="labyrinth",
             reward=["horn_relic", "kleos_big", "labyrinth_victory"],
             note="Never leaves the Labyrinth; grows stronger each failed attempt."),
        dict(id="cretan_bull", tier="heroic", species="cretan_bull", home="polis_ring",
             route=ring(["polis_nw", "polis_ne", "polis_se", "polis_sw"]), route_closed=True,
             start_index="seeded", reward=["tusk_relic", "kleos_medium"],
             note="Roams the four neutral poleis; whoever it tramples loses the city's output for a season. "
                  "Bait that pulls every genre into one fight."),
        dict(id="talos", tier="heroic", species="talos", home="coast",
             route=coast_loop, route_closed=True, start_index="seeded",
             reward=["bronze_haul", "ichor_relic"],
             note="Bronze giant that circles the coast on a fixed schedule; the schedule is public."),
        dict(id="scylla", tier="heroic", species="scylla", home="sea_w",
             position=by_id["sea_w"]["center"], layer="sea",
             reward=["lane_open", "kleos_medium"], note="Guards the Western Strait lane."),
    ]
    for c in CORNERS:
        monsters.append(dict(id=f"harpies_{c}", tier="minor", species="harpy_flock", home=f"wild_{c}",
                             position=by_id[f"wild_{c}"]["center"], layer="surface",
                             reward=["favor_small"], note="Nesting flock; air-defence if allied."))
    monsters.append(dict(id="charybdis", tier="heroic", species="charybdis", home="sea_e",
                         position=by_id["sea_e"]["center"], layer="sea",
                         reward=["lane_open", "kleos_medium"],
                         note="Whirlpool guarding the Eastern Strait; its tide cycle is public, so the lane is timed. "
                              "Mirror of Scylla so east and west lanes are equally hard."))
    hazards = []

    labyrinth = dict(
        layer="labyrinth", entrances=[
            dict(id="gate_n", position=tile_m((CX, CY - 3))), dict(id="gate_s", position=tile_m((CX, CY + 3)))],
        size_cells=[41, 41], cell_m=4,
        reshuffle="each season; the maze is a pure function of (match_seed, season), so the server "
                  "replicates only the season number and every client regenerates the same maze",
        shaft_regions=["polis_nw", "polis_ne", "polis_se", "polis_sw"],
        shafts_open_per_season=2,
        note="Shaft pairs open between mirrored poleis, giving a short cut past the centre.")

    layers = {}
    for name, data in (("terrain", terrain), ("height", height), ("region", region)):
        fn = f"{name}.bin"
        with open(os.path.join(outdir, fn), "wb") as f:
            f.write(data)
        layers[name] = dict(file=fn, bytes_per_tile=1, sha256=hashlib.sha256(data).hexdigest())

    doc = dict(
        format=1, id="crete_proto", name="Crete (prototype)", seed=SEED,
        symmetry="mirror_xy",
        size_tiles=[W, H], tile_m=TILE_M, size_m=[W * TILE_M, H * TILE_M],
        axes="x east, y south, metres from north-west corner; height in metres",
        layers=layers,
        terrain_types=[dict(id=i, name=n, walkable=w, buildable=b, sailable=s)
                       for i, (n, w, b, s) in enumerate(TERRAIN)],
        factions=FACTIONS, goods=GOODS,
        regions=regions, homes=homes, sea_lanes=lanes,
        monsters=monsters, hazards=hazards, labyrinth=labyrinth,
    )
    with open(os.path.join(outdir, "map.json"), "w") as f:
        json.dump(doc, f, indent=1, sort_keys=False)
        f.write("\n")
    write_preview(os.path.join(outdir, "preview.png"), terrain, height, region, doc)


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
    out = sys.argv[1] if len(sys.argv) > 1 else os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "..", "maps", "crete_proto")
    os.makedirs(out, exist_ok=True)
    main(out)
