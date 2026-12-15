"""Shared helpers for the nature packs (trees, shrubs, grass, rocks).

Everything is deterministic: pass a seed, get the same mesh. Not a pack itself
(registers no assets); packs import from here.
"""
import math
import random


def blob(m, mat, pos, radii, seed, rings=3, seg=7, jitter=0.18, flat_base=False, rot=(0, 0, 0)):
    """Lumpy ellipsoid (star-shaped, so the winding fix in Mesh._add holds).

    radii=(rx, ry, rz). jitter is the fractional radial noise. With flat_base the
    lower pole is clamped to y=0 relative to `pos`, which gives rocks a flat
    bottom so they sit on the ground. Triangle count is about 2*seg*(rings-1).
    """
    rnd = random.Random(seed)
    rx, ry, rz = radii
    pts = []
    for i in range(rings + 1):
        phi = math.pi * i / rings
        row = []
        for j in range(1 if i in (0, rings) else seg):
            th = 2 * math.pi * j / seg
            k = 1 + rnd.uniform(-jitter, jitter)
            y = ry * math.cos(phi) * k
            if flat_base and y < 0:
                y = 0.0
            row.append((rx * math.sin(phi) * math.cos(th) * k, y, rz * math.sin(phi) * math.sin(th) * k))
        pts.append(row)
    tris = []
    for i in range(rings):
        for j in range(seg):
            k = (j + 1) % seg
            a = pts[i][j % len(pts[i])]
            b = pts[i][k % len(pts[i])]
            c = pts[i + 1][k % len(pts[i + 1])]
            d = pts[i + 1][j % len(pts[i + 1])]
            if i > 0:
                tris.append((a, b, c))
            if i < rings - 1:
                tris.append((a, c, d))
    tris = [t for t in tris if t[0] != t[1] and t[1] != t[2] and t[0] != t[2]]
    m._add(mat, tris, pos, rot)


def blade(m, mat, pos, height, width=0.06, lean=(0.0, 0.0), yaw=0.0):
    """Single flat grass blade/reed leaf: a tall thin pyramid (4 tris)."""
    cy, sy = math.cos(yaw), math.sin(yaw)
    w = width / 2
    base = [(-w, 0, 0), (w, 0, 0), (0, 0, w)]
    tip = (lean[0], height, lean[1])
    pts = [((x * cy + z * sy), y, (-x * sy + z * cy)) for x, y, z in base]
    tip = ((tip[0] * cy + tip[2] * sy), tip[1], (-tip[0] * sy + tip[2] * cy))
    tris = [(pts[0], pts[1], tip), (pts[1], pts[2], tip), (pts[2], pts[0], tip), (pts[0], pts[2], pts[1])]
    m._add(mat, tris, pos, (0, 0, 0))
