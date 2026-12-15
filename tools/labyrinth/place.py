#!/usr/bin/env python3
"""Turn a generated Labyrinth layout into a list of kit-piece placements.

    python3 tools/labyrinth/place.py SEED SEASON [--glb out.glb] [--png out.png] [--out file.json]
    python3 tools/labyrinth/place.py --selftest

JSON goes to stdout unless --out is given. Standard library only. Docs: docs/labyrinth.md.

Layout model. gen.py gives 41x41 maze cells with *passage* bits (N=1 E=2 S=4 W=8,
set = open). The kit (tools/assets/packs/labyrinth_kit.py) is a *wall* kit: a piece is
a wall post at a lattice point with arms running half way to each neighbouring
lattice point. So walls are placed on the 42x42 lattice of cell corners ("vertex
pieces"), every cell gets a floor tile at its centre, and passages are 4 m
between lattice points, 3 m clear.

Local frame: origin at the north-west corner of the grid, x east, z south, y up,
metres. Cell (cx, cy) has its centre at (4cx+2, 0, 4cy+2); lattice vertex (i, j)
is at (4i, 0, 4j). World (map) metres: world_x = origin_world[0] + x and
world_y = origin_world[1] + z (the map's y axis is south, Godot's Z).

rot_deg is a rotation about +Y in Godot's sense (positive turns counter-clockwise
seen from above, so east turns to north). Kit pieces are authored in the final
(Godot) frame: north is -Z, east is +X.
"""
import argparse
import json
import math
import os
import struct
import sys
import zlib

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
sys.path.insert(0, os.path.join(HERE, "..", "assets"))
import gen  # noqa: E402

SIZE, CELL, C = gen.SIZE, gen.CELL_M, gen.C
N_, E_, S_, W_ = 1, 2, 4, 8

# Kit piece for each wall-arm count, with the mask it is authored with.
KIT = {"labyrinth_kit_end": W_, "labyrinth_kit_wall": E_ | W_, "labyrinth_kit_corner": N_ | E_,
       "labyrinth_kit_tjunction": N_ | E_ | W_, "labyrinth_kit_cross": N_ | E_ | S_ | W_}
KIT_FILE = {}  # piece name -> kit asset name (identical today)

# Knossos centre on the map (maps/crete_proto/map.json). The centre cell is centred under it.
KNOSSOS = (1528.0, 1016.0)
ORIGIN_WORLD = (KNOSSOS[0] - (4 * C + 2), KNOSSOS[1] - (4 * C + 2))
DEPTH_M = -8.0  # **(guess)** the layer sits 8 m under the surface; clients add this to y.


def rot_mask(mask, k):
    """Mask after k counter-clockwise quarter turns (E->N->W->S->E)."""
    out = 0
    for i in range(4):
        if mask & (1 << i):
            out |= 1 << ((i - k) % 4)
    return out


def pick(mask):
    """(kit piece name, rot_deg) for a non-zero wall-arm mask."""
    for name, base in KIT.items():
        for k in range(4):
            if rot_mask(base, k) == mask:
                return name, 90 * k
    raise ValueError(mask)


def segments(lab):
    """h[j][i]: wall between lattice (i,j) and (i+1,j). v[i][j]: wall between (i,j) and (i,j+1)."""
    w = lab["walls"]
    h = [[j in (0, SIZE) or not (w[j * SIZE + i] & N_) for i in range(SIZE)] for j in range(SIZE + 1)]
    v = [[i in (0, SIZE) or not (w[j * SIZE + i] & W_) for j in range(SIZE)] for i in range(SIZE + 1)]
    return h, v


def check_layout(lab):
    w = lab["walls"]
    for y in range(SIZE):
        for x in range(SIZE):
            c = w[y * SIZE + x]
            for d in range(4):
                nx, ny = x + gen.DX[d], y + gen.DY[d]
                inside = 0 <= nx < SIZE and 0 <= ny < SIZE
                if c & gen.BIT[d]:
                    assert inside, ("passage out of the grid", x, y, d)
                    assert w[ny * SIZE + nx] & gen.BIT[(d + 2) % 4], ("one-way passage", x, y, d)


def hash32(a, b):
    """Small integer hash for decoration choices (portable: 32-bit wrap)."""
    x = (a * 0x9E3779B1 + b * 0x85EBCA6B + 0x27D4EB2F) & 0xFFFFFFFF
    x ^= x >> 15
    x = (x * 0x2C1B3C6D) & 0xFFFFFFFF
    x ^= x >> 12
    return x


def place(lab):
    check_layout(lab)
    w = lab["walls"]
    h, v = segments(lab)
    x0, y0, x1, y1 = lab["centre"]["cells"]
    gate_cells = {tuple(g["cell"]): g["id"] for g in lab["gates"]}
    open_shafts = {tuple(s["cell"]): s["id"] for s in lab["shafts"] if s["open"]}
    shaft_cells = {tuple(s["cell"]) for s in lab["shafts"]}
    out = []

    def add(piece, at, cell, rot, x, z):
        out.append({"piece": piece, "at": at, "cell": list(cell), "rot_deg": rot,
                    "pos_m": [x, 0.0, z]})

    def centre_of(cx, cy):
        return float(CELL * cx + CELL // 2), float(CELL * cy + CELL // 2)

    # Floors: one per cell, none under the chamber (it has its own slab), a shaft where open.
    for cy in range(SIZE):
        for cx in range(SIZE):
            if x0 <= cx <= x1 and y0 <= cy <= y1:
                continue
            x, z = centre_of(cx, cy)
            add("labyrinth_kit_shaft" if (cx, cy) in open_shafts else "labyrinth_kit_floor", "cell", (cx, cy), 0, x, z)
    cx, cz = centre_of(C, C)
    add("labyrinth_kit_chamber_floor", "cell", (C, C), 0, cx, cz)

    # Doors sit on the outer wall at each gate cell; the two lattice posts keep their other arms.
    door_edges = set()
    for (gx, gy), _ in sorted(gate_cells.items()):
        j = 0 if gy == 0 else SIZE
        door_edges.add((j, gx))
        add("labyrinth_kit_door", "edge", (gx, gy), 0, float(CELL * gx + CELL // 2), float(CELL * j))

    # Wall posts on the lattice.
    for j in range(SIZE + 1):
        for i in range(SIZE + 1):
            m = 0
            if j > 0 and v[i][j - 1]:
                m |= N_
            if i < SIZE and h[j][i] and (j, i) not in door_edges:
                m |= E_
            if j < SIZE and v[i][j]:
                m |= S_
            if i > 0 and h[j][i - 1] and (j, i - 1) not in door_edges:
                m |= W_
            if m:
                name, rot = pick(m)
                add(name, "vertex", (i, j), rot, float(CELL * i), float(CELL * j))

    # Pillars: four inside the chamber, on lattice points a cell and a half from its centre.
    for i, j in ((x0 + 1, y0 + 1), (x1, y0 + 1), (x0 + 1, y1), (x1, y1)):
        add("labyrinth_kit_pillar", "vertex", (i, j), 0, float(CELL * i), float(CELL * j))

    # Torches: every dead end, the chamber corners, and about one corridor cell in ten.
    for cy in range(SIZE):
        for cx in range(SIZE):
            if x0 <= cx <= x1 and y0 <= cy <= y1:
                continue
            m = w[cy * SIZE + cx]
            deg = bin(m).count("1")
            if (cx, cy) in shaft_cells or (cx, cy) in gate_cells:
                continue
            want = deg == 1 or (deg == 2 and hash32(cx, cy) % 10 == 0)
            if not want:
                continue
            x, z = centre_of(cx, cy)
            closed = [d for d in range(4) if not m & gen.BIT[d]]
            d = closed[hash32(cx, cy) % len(closed)] if deg == 2 else [d for d in range(4) if m & gen.BIT[d]][0] ^ 2
            add("labyrinth_kit_torch", "cell", (cx, cy), 0, x + 1.2 * gen.DX[d], z + 1.2 * gen.DY[d])
    for (cx_, cy_) in ((x0, y0), (x1, y0), (x0, y1), (x1, y1)):
        x, z = centre_of(cx_, cy_)
        sx = 1 if cx_ == x0 else -1
        sy = 1 if cy_ == y0 else -1
        # corner cells of the chamber: tuck the torch against the outer corner of the room
        add("labyrinth_kit_torch", "cell", (cx_, cy_), 0, x - 1.4 * sx, z - 1.4 * sy)
    return out


def layout_json(seed, season):
    lab = gen.generate(seed, season)
    return {"format": 1, "seed": seed, "season": season, "hash": lab["hash"],
            "size_cells": lab["size"], "cell_m": CELL,
            "origin_world_m": list(ORIGIN_WORLD), "depth_m": DEPTH_M,
            "gates": [{"id": g["id"], "cell": g["cell"]} for g in lab["gates"]],
            "shafts": lab["shafts"], "placements": place(lab)}, lab


# ---- verification against the real kit geometry ------------------------------

def kit_meshes():
    import importlib
    import registry
    importlib.import_module("packs.labyrinth_kit")
    return {a["name"]: registry.build(a) for a in registry.ASSETS if a["name"].startswith("labyrinth_")}


def yrot(p, deg):
    t = math.radians(deg)
    c, s = math.cos(t), math.sin(t)
    return (p[0] * c + p[2] * s, p[1], -p[0] * s + p[2] * c)


def sides_with_wall(mesh, rot):
    """Which sides (N,E,S,W) have tall wall geometry reaching the cell edge after rotating."""
    found = 0
    for ts in mesh.tris.values():
        for t in ts:
            for p in t:
                x, y, z = yrot(p, rot)
                if y < 2.0:
                    continue
                if z < -1.99 and abs(x) < 0.6:
                    found |= N_
                if x > 1.99 and abs(z) < 0.6:
                    found |= E_
                if z > 1.99 and abs(x) < 0.6:
                    found |= S_
                if x < -1.99 and abs(z) < 0.6:
                    found |= W_
    return found


def selftest():
    meshes = kit_meshes()
    bad = 0
    for name, base in KIT.items():
        mesh = meshes[KIT_FILE.get(name, name)]
        for mask in range(1, 16):
            try:
                n2, rot = pick(mask)
            except ValueError:
                continue
            if n2 != name:
                continue
            got = sides_with_wall(mesh, rot)
            ok = got == mask
            bad += not ok
            if not ok:
                print(f"FAIL {name} rot {rot}: wanted {mask:04b} got {got:04b}")
    cover = sorted({m for m in range(1, 16)} - {m for m in range(1, 16) if _picks(m)})
    assert not cover, ("masks with no piece", cover)
    door = sides_with_wall(meshes["labyrinth_kit_door"], 0)
    assert door == E_ | W_, door
    print("kit rotation check:", "FAILED" if bad else "ok", "(all 15 non-empty masks map to a piece)")
    return bad


def _picks(m):
    try:
        pick(m)
        return True
    except ValueError:
        return False


# ---- previews ---------------------------------------------------------------

def to_glb(doc, path):
    import registry
    from mesh import Mesh, write_glb
    meshes = kit_meshes()
    out = Mesh()
    for p in doc["placements"]:
        src = meshes[KIT_FILE.get(p["piece"], p["piece"])]
        for mat, ts in src.tris.items():
            out.materials.setdefault(mat, src.materials[mat])
            dst = out.tris.setdefault(mat, [])
            x0, _, z0 = p["pos_m"]
            for t in ts:
                dst.append(tuple((lambda q: (q[0] + x0, q[1], q[2] + z0))(yrot(v, p["rot_deg"])) for v in t))
    write_glb(out, path, "labyrinth_preview")
    return out.tri_count()


def to_png(doc, lab, path, px=6):
    """Top-down picture: floor, walls (from placements' masks), shafts, gates, chamber."""
    n = SIZE * CELL * px + 1
    img = [bytearray(b"\x20\x1c\x18" * n) for _ in range(n)]

    def rect(x0, z0, x1, z1, col):
        for r in range(max(0, int(z0 * px)), min(n, int(z1 * px) + 1)):
            row = img[r]
            for c in range(max(0, int(x0 * px)), min(n, int(x1 * px) + 1)):
                row[3 * c:3 * c + 3] = bytes(col)

    for p in doc["placements"]:
        x, _, z = p["pos_m"]
        name = p["piece"]
        if name == "labyrinth_kit_floor":
            rect(x - 2, z - 2, x + 2, z + 2, (150, 135, 110))
        elif name == "labyrinth_kit_chamber_floor":
            rect(x - 10, z - 10, x + 10, z + 10, (190, 150, 90))
        elif name == "labyrinth_kit_shaft":
            rect(x - 2, z - 2, x + 2, z + 2, (70, 150, 220))
    for p in doc["placements"]:
        name = p["piece"]
        x, _, z = p["pos_m"]
        if name in KIT:
            base = KIT[name]
            m = rot_mask(base, p["rot_deg"] // 90)
            rect(x - 0.5, z - 0.5, x + 0.5, z + 0.5, (40, 36, 32))
            for bit, (dx, dz) in ((N_, (0, -1)), (E_, (1, 0)), (S_, (0, 1)), (W_, (-1, 0))):
                if m & bit:
                    rect(min(x, x + 2 * dx) - (0.5 if dz else 0), min(z, z + 2 * dz) - (0.5 if dx else 0),
                         max(x, x + 2 * dx) + (0.5 if dz else 0), max(z, z + 2 * dz) + (0.5 if dx else 0),
                         (40, 36, 32))
        elif name == "labyrinth_kit_door":
            rect(x - 2, z - 0.7, x + 2, z + 0.7, (230, 60, 60))
        elif name == "labyrinth_kit_torch":
            rect(x - 0.4, z - 0.4, x + 0.4, z + 0.4, (255, 190, 40))
        elif name == "labyrinth_kit_pillar":
            rect(x - 0.6, z - 0.6, x + 0.6, z + 0.6, (230, 230, 230))
    raw = b"".join(b"\x00" + bytes(r) for r in img)

    def chunk(t, d):
        c = struct.pack(">I", len(d)) + t + d
        return c + struct.pack(">I", zlib.crc32(t + d) & 0xFFFFFFFF)

    with open(path, "wb") as f:
        f.write(b"\x89PNG\r\n\x1a\n" + chunk(b"IHDR", struct.pack(">IIBBBBB", n, n, 8, 2, 0, 0, 0))
                + chunk(b"IDAT", zlib.compress(raw, 6)) + chunk(b"IEND", b""))


def main():
    ap = argparse.ArgumentParser(description=__doc__.split("\n")[0])
    ap.add_argument("seed", type=int, nargs="?")
    ap.add_argument("season", type=int, nargs="?")
    ap.add_argument("--glb")
    ap.add_argument("--png")
    ap.add_argument("--out")
    ap.add_argument("--selftest", action="store_true")
    a = ap.parse_args()
    if a.selftest:
        sys.exit(1 if selftest() else 0)
    if a.seed is None or a.season is None:
        ap.error("SEED and SEASON are required")
    doc, lab = layout_json(a.seed, a.season)
    if a.glb:
        print("preview glb:", to_glb(doc, a.glb), "triangles", file=sys.stderr)
    if a.png:
        to_png(doc, lab, a.png)
    text = json.dumps(doc, separators=(",", ":"))
    if a.out:
        with open(a.out, "w") as f:
            f.write(text + "\n")
    else:
        print(text)


if __name__ == "__main__":
    main()
