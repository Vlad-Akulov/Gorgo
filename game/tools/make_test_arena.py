#!/usr/bin/env python3
"""Writes tests/data/test_arena.json: a small symmetric map for the game tests.

Not a real map (those come from the map stream). Two halves joined by a gap in
a mountain wall, with the chokepoint in the gap, starts mirrored on each side.
"""
import json, pathlib

W = H = 64
rows = [["G"] * W for _ in range(H)]
regions = [["w"] * W for _ in range(H)]
for y in range(H):
    for x in range(W):
        if 30 <= x <= 33:
            rows[y][x] = "M"
            regions[y][x] = "g"
        elif x > 33:
            regions[y][x] = "e"
# the gap
for y in range(29, 35):
    for x in range(30, 34):
        rows[y][x] = "G"
        regions[y][x] = "c"
# water along the top and bottom edges
for x in range(W):
    for y in (0, 1, H - 2, H - 1):
        rows[y][x] = "W"
# a few forests, mirrored
for (x, y, w, h) in [(10, 10, 6, 5), (12, 46, 5, 6), (20, 24, 3, 3)]:
    for yy in range(y, y + h):
        for xx in range(x, x + w):
            rows[yy][xx] = "F"
            rows[yy][W - 1 - xx] = "F"

m = {
    "format": 1,
    "name": "test_arena",
    "seed": 1,
    "tile_size_m": 4,
    "width": W,
    "height": H,
    "terrain": ["".join(r) for r in rows],
    "legend": {
        "G": {"name": "grass", "walkable": True, "cover": 0},
        "F": {"name": "forest", "walkable": True, "cover": 1},
        "M": {"name": "mountain", "walkable": False},
        "W": {"name": "water", "walkable": False},
    },
    "regions": ["".join(r) for r in regions],
    "region_info": {
        "w": {"name": "West plain", "kind": "wilds"},
        "e": {"name": "East plain", "kind": "wilds"},
        "g": {"name": "The wall", "kind": "wilds"},
        "c": {"name": "The pass", "kind": "chokepoint"},
    },
    "starts": {"sparta": [8, 32], "thebes": [55, 32]},
    "features": [
        {"type": "chokepoint", "x": 32, "y": 32, "region": "c"},
        {"type": "bronze_mine", "x": 50, "y": 24, "region": "e"},
        {"type": "bronze_mine", "x": 50, "y": 40, "region": "e"},
        {"type": "bronze_mine", "x": 13, "y": 24, "region": "w"},
        {"type": "bronze_mine", "x": 13, "y": 40, "region": "w"},
    ],
}
out = pathlib.Path(__file__).resolve().parent.parent / "tests" / "data" / "test_arena.json"
out.write_text(json.dumps(m, indent=1) + "\n")
print("wrote", out)
