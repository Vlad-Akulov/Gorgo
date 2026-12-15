#!/usr/bin/env python3
"""Generates maps/proto0.json: the 64x64 map for prototype 0 (Sparta shooter vs Thebes RTS).

Format: docs/prototype.md, section "The map". The map is one grid shared by
every faction; regions are labels on it. It is the "Knossos Gate" in small:
Thebes holds the north, Sparta the south, and the only land route between
them is a pass through a mountain ridge across the middle. The map is
mirror-symmetric north to south (row y mirrors row 63-y), so the two starts
are exactly the same walking distance from the pass.
"""
import json
import os
import sys

W = H = 64
SEED = 1


def noise(x, y, s):
    h = (x * 374761393 + y * 668265263 + s * 2246822519) & 0xFFFFFFFF
    h = ((h ^ (h >> 13)) * 1274126177) & 0xFFFFFFFF
    return ((h ^ (h >> 16)) & 0xFFFF) / 65535.0


def build():
    t = [["G"] * W for _ in range(H)]
    r = [["a"] * W for _ in range(H)]          # a: Thebes plain (north)
    half = H // 2
    for y in range(half):                       # build the north half, mirror later
        for x in range(W):
            # water along the west and east edges, ragged
            edge = 2 + int(noise(x // 2, y // 2, SEED) * 3)
            if x < edge or x >= W - edge:
                t[y][x] = "W"
            # a lake in the north-west for the Thebans' river
            elif (x - 12) ** 2 + (y - 14) ** 2 < 14:
                t[y][x] = "W"
            # forest patches
            elif noise(x // 3, y // 3, SEED + 1) > 0.72 and y > 8:
                t[y][x] = "F"
    # the central ridge: rows 27..31 are mountain except the pass
    for y in range(27, half):
        for x in range(W):
            if t[y][x] != "W":
                t[y][x] = "M"
    for y in range(24, half):                   # the pass, 6 tiles wide, funnelled
        gap = 3 + max(0, (y - 24)) // 2
        for x in range(32 - gap, 32 + gap):
            if t[y][x] != "W":
                t[y][x] = "G"
    for y in range(24, half):
        for x in range(W):
            if r[y][x] == "a" and t[y][x] != "W" and 26 <= y and 24 <= x <= 39:
                r[y][x] = "c"                   # c: the Gate (pass and its mouth)
    # an eastern wood and shrine, forest region 'd'
    for y in range(10, 24):
        for x in range(46, 60):
            if t[y][x] in "GF":
                r[y][x] = "d"
                if noise(x, y, SEED + 2) > 0.45:
                    t[y][x] = "F"
    # keep starts and mines clear
    for y in range(3, 12):
        for x in range(26, 38):
            t[y][x] = "G"
    for (mx, my) in MINES_N:
        for dy in (-1, 0, 1):
            for dx in (-1, 0, 1):
                t[my + dy][mx + dx] = "G"
    # mirror north half into the south half, region letters mirror too (a->b, d->e)
    swap = {"a": "b", "d": "e", "c": "c"}
    for y in range(half):
        for x in range(W):
            t[H - 1 - y][x] = t[y][x]
            r[H - 1 - y][x] = swap[r[y][x]]
    return ["".join(row) for row in t], ["".join(row) for row in r]


MINES_N = [(22, 9), (41, 10), (32, 17)]     # near the Theban start (32,6)
SANCTUARY_N = (52, 16)


def main(path):
    terrain, regions = build()
    feats = [{"type": "chokepoint", "x": 32, "y": 31, "region": "c"}]
    # Mines mirror too: the south ones feed Spartan upgrades. The mine at (32,22)
    # sits just short of the pass and pulls Thebes forward; its twin does the same for Sparta.
    for (x, y) in MINES_N + [(32, 22)]:
        feats.append({"type": "bronze_mine", "x": x, "y": y, "region": "a"})
        feats.append({"type": "bronze_mine", "x": x, "y": H - 1 - y, "region": "b"})
    feats.append({"type": "sanctuary", "x": SANCTUARY_N[0], "y": SANCTUARY_N[1], "region": "d"})
    feats.append({"type": "sanctuary", "x": SANCTUARY_N[0], "y": H - 1 - SANCTUARY_N[1], "region": "e"})
    doc = {
        "format": 1, "name": "Knossos Gate (prototype 0)", "seed": SEED,
        "tile_size_m": 4, "width": W, "height": H,
        "terrain": terrain,
        "legend": {"G": {"name": "grass", "walkable": True, "cover": 0},
                   "F": {"name": "forest", "walkable": True, "cover": 1},
                   "M": {"name": "mountain", "walkable": False},
                   "W": {"name": "water", "walkable": False}},
        "regions": regions,
        "region_info": {
            "a": {"name": "Cadmea Fields", "kind": "polis"},
            "b": {"name": "Lakonian Plain", "kind": "polis"},
            "c": {"name": "The Gate", "kind": "contested"},
            "d": {"name": "Northern Wood", "kind": "wild"},
            "e": {"name": "Southern Wood", "kind": "wild"}},
        "starts": {"thebes": [32, 6], "sparta": [32, H - 1 - 6]},
        "features": feats,
    }
    with open(path, "w") as f:
        json.dump(doc, f, indent=1)
        f.write("\n")


if __name__ == "__main__":
    out = sys.argv[1] if len(sys.argv) > 1 else os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "..", "maps", "proto0.json")
    main(out)
