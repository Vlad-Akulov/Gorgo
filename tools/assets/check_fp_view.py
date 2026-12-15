#!/usr/bin/env python3
"""Check the first-person viewmodel stays out of the lower-left third of the screen.

Projects spartan_fp_shield and spartan_fp_spear at packs/fp_viewmodel.REST_OFFSET with a
78 degree vertical fov and counts how much of the lower-left cell (x < 1/3 W, y > 2/3 H) each
covers, at several aspect ratios. Exit 1 if either covers any of it at 16:10 or wider.
Stdlib only:  python3 tools/assets/check_fp_view.py
"""
import importlib
import math
import os
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import packs  # noqa: E402,F401
from registry import ASSETS, build  # noqa: E402

fp = importlib.import_module("packs.fp_viewmodel")
FOV, NEAR = 78.0, 0.05
ASPECTS = [("4:3", 4 / 3, False), ("16:10", 16 / 10, True), ("16:9", 16 / 9, True), ("21:9", 21 / 9, True)]
GX, GY = 160, 90


def clip_near(tri):
    out = []
    for i in range(3):
        a, b = tri[i], tri[(i + 1) % 3]
        ina, inb = -a[2] >= NEAR, -b[2] >= NEAR
        if ina:
            out.append(a)
        if ina != inb:
            t = (-NEAR - a[2]) / (b[2] - a[2])
            out.append(tuple(a[k] + (b[k] - a[k]) * t for k in range(3)))
    return out


def project(model, aspect):
    off = fp.REST_OFFSET[model]
    a = next(x for x in ASSETS if x["name"] == model)
    mesh = build(a)
    th = math.tan(math.radians(FOV / 2))
    polys = []
    for tris in mesh.tris.values():
        for t in tris:
            p = clip_near([tuple(v[k] + off[k] for k in range(3)) for v in t])
            if len(p) >= 3:
                pts = [(x / (-z) / (th * aspect), y / (-z) / th) for x, y, z in p]
                polys.extend((pts[0], pts[i], pts[i + 1]) for i in range(1, len(pts) - 1))
    return polys


def covered(polys):
    """Set of (i, j) sample cells of the screen (i left to right, j bottom to top) that are covered."""
    hit = set()
    for p0, p1, p2 in polys:
        xs, ys = (p0[0], p1[0], p2[0]), (p0[1], p1[1], p2[1])
        i0, i1 = max(0, int((min(xs) + 1) / 2 * GX - 1)), min(GX - 1, int((max(xs) + 1) / 2 * GX + 1))
        j0, j1 = max(0, int((min(ys) + 1) / 2 * GY - 1)), min(GY - 1, int((max(ys) + 1) / 2 * GY + 1))
        d = (p1[1] - p2[1]) * (p0[0] - p2[0]) + (p2[0] - p1[0]) * (p0[1] - p2[1])
        if abs(d) < 1e-12:
            continue
        for i in range(i0, i1 + 1):
            x = (i + 0.5) / GX * 2 - 1
            for j in range(j0, j1 + 1):
                y = (j + 0.5) / GY * 2 - 1
                u = ((p1[1] - p2[1]) * (x - p2[0]) + (p2[0] - p1[0]) * (y - p2[1])) / d
                v = ((p2[1] - p0[1]) * (x - p2[0]) + (p0[0] - p2[0]) * (y - p2[1])) / d
                if u >= 0 and v >= 0 and u + v <= 1:
                    hit.add((i, j))
    return hit


def main():
    bad = 0
    for model in fp.REST_OFFSET:
        for name, asp, must in ASPECTS:
            hit = covered(project(model, asp))
            cell = [c for c in hit if c[0] < GX / 3 and c[1] < GY / 3]
            tot = len(hit) / (GX * GY)
            print(f"{model:20s} {name:6s} screen {tot*100:4.1f}%  lower-left third {len(cell):4d} samples"
                  + ("" if must else "  (info only)"))
            if must and cell:
                bad += 1
    print("FAIL" if bad else "OK")
    return 1 if bad else 0


if __name__ == "__main__":
    sys.exit(main())
