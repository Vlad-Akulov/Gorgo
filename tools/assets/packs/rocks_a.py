"""Rocks, cliffs, peaks and shore dressing (neutral)."""
import math

from registry import *  # noqa: F401,F403
from registry import asset, WOOD

GREY = (0.50, 0.48, 0.45)
DGREY = (0.36, 0.35, 0.34)
OCHRE = (0.70, 0.55, 0.32)
SAND = (0.78, 0.68, 0.46)
SNOW = (0.93, 0.94, 0.95)
DARK = (0.12, 0.11, 0.11)


def _h(*k):
    """Small deterministic integer hash -> 0..1."""
    n = 0
    for v in k:
        n = (n * 31 + int(v) + 7) & 0xFFFF
    n = (n * 40503 + 12345) & 0xFFFF
    n ^= n >> 7
    n = (n * 2053) & 0xFFFF
    return (n % 1000) / 999.0


def blob(m, mat, x, z, rx, ry, rz, seed, yaw=0.0, seg=7, rings=4, jit=0.18, lift=0.0, flat_base=True):
    """Convex-ish rock: jittered low-res ellipsoid sitting on y=lift (base clamped flat)."""
    cy = ry * 0.75 + lift
    pts = []
    for i in range(rings + 1):
        phi = math.pi * i / rings
        row = []
        for j in range(seg if 0 < i < rings else 1):
            th = 2 * math.pi * j / seg
            f = 1 - jit + 2 * jit * _h(seed, i, j)
            px = rx * math.sin(phi) * math.cos(th) * f
            pz = rz * math.sin(phi) * math.sin(th) * f
            py = cy + ry * math.cos(phi) * f
            if flat_base:
                py = max(py, lift)
            c, s = math.cos(yaw), math.sin(yaw)
            row.append((x + px * c - pz * s, py, z + px * s + pz * c))
        pts.append(row)
    tris = []
    for j in range(seg):
        k = (j + 1) % seg
        tris.append((pts[0][0], pts[1][j], pts[1][k]))
        tris.append((pts[rings][0], pts[rings - 1][k], pts[rings - 1][j]))
    for i in range(1, rings - 1):
        for j in range(seg):
            k = (j + 1) % seg
            a, b, c2, d = pts[i][j], pts[i][k], pts[i + 1][k], pts[i + 1][j]
            tris += [(a, b, c2), (a, c2, d)]
    m._add(mat, tris, (0, 0, 0), (0, 0, 0))


def _rock(m, A, size, seed, x=0, z=0, mat=None, **kw):
    blob(m, mat or A, x, z, size, size * 0.8, size * 0.9, seed, yaw=seed * 0.7, **kw)


@asset("rock_small", "neutral", "Small decor rock", GREY, OCHRE, 0.5)
def rock_small(m, A, B):
    blob(m, A, 0, 0, 0.4, 0.3, 0.35, 1, yaw=0.4)
    blob(m, B, 0.38, 0.2, 0.15, 0.1, 0.14, 2)


@asset("rock_medium", "neutral", "Medium decor rock", GREY, OCHRE, 1.0)
def rock_medium(m, A, B):
    blob(m, A, 0, 0, 0.9, 0.7, 0.8, 3, yaw=0.9, seg=8, rings=5)
    blob(m, A, 0.8, 0.5, 0.35, 0.3, 0.3, 4)
    blob(m, B, -0.3, 0.55, 0.3, 0.12, 0.3, 5, lift=0.45)


@asset("rock_large", "neutral", "Large rock", GREY, OCHRE, 1.8)
def rock_large(m, A, B):
    blob(m, A, 0, 0, 1.7, 1.4, 1.5, 6, yaw=0.3, seg=9, rings=5)
    blob(m, A, 1.4, 0.9, 0.7, 0.6, 0.6, 7)
    blob(m, A, -1.0, -1.1, 0.7, 0.8, 0.7, 8)
    blob(m, B, -0.2, 0.3, 0.7, 0.3, 0.7, 9, lift=1.2, seg=6, rings=3)


@asset("boulder_cluster", "neutral", "Cluster of boulders", GREY, OCHRE, 3.0)
def boulder_cluster(m, A, B):
    for i, (x, z, s) in enumerate([(0, 0, 1.3), (1.9, 0.8, 0.9), (-1.7, 0.9, 1.0), (0.3, -1.9, 1.1), (2.0, -1.5, 0.6), (-1.2, -1.9, 0.6)]):
        blob(m, A if i != 3 else B, x, z, s, s * 0.8, s * 0.9, 10 + i, yaw=i, seg=7)


@asset("rock_spire", "neutral", "Tall rock spire", GREY, OCHRE, 1.6)
def rock_spire(m, A, B):
    m.cyl(A, (0, 0, 0), 1.4, 4.0, 7, r_top=0.35)
    m.cyl(A, (0, 3.9, 0), 0.4, 3.0, 6, r_top=0.0)
    blob(m, B, 0.9, 0.7, 0.6, 0.5, 0.6, 11)
    blob(m, A, -1.1, -0.5, 0.7, 0.9, 0.6, 12)
    m.cyl(B, (0, 2.0, 0), 1.0, 0.25, 7, r_top=0.95)  # ochre band


@asset("cliff_face_wall", "neutral", "Cliff wall tile edge, 4 m wide, 6 m tall", GREY, OCHRE, 2.0)
def cliff_face_wall(m, A, B):
    for i, (x, w, hh) in enumerate([(-1.4, 1.5, 5.6), (0.0, 1.6, 6.0), (1.4, 1.5, 5.4)]):
        blob(m, A, x, 0, w, hh / 1.75, 0.9, 20 + i, seg=6, rings=5, jit=0.1)
    for i, (x, y) in enumerate([(-1.2, 0.0), (0.8, 0.0), (0.0, 0.0)]):
        blob(m, B, x * 1.0, 0.95, 0.9, 1.0, 0.5, 30 + i, seg=6, rings=3, jit=0.12) if i < 2 else None
    m.box(B, (0, 0, 0.7), (3.6, 0.9, 1.0))  # talus ledge at the foot


@asset("cliff_corner", "neutral", "Cliff corner piece, 6 m tall", GREY, OCHRE, 2.2)
def cliff_corner(m, A, B):
    blob(m, A, 0, 0, 1.7, 3.2, 1.7, 40, seg=7, rings=5, jit=0.1)
    blob(m, A, 1.7, 0, 1.4, 2.8, 1.0, 41, seg=6, rings=4, jit=0.1)
    blob(m, A, 0, 1.7, 1.0, 2.6, 1.4, 42, seg=6, rings=4, jit=0.1)
    blob(m, B, 1.2, 1.2, 0.8, 0.8, 0.8, 43)
    blob(m, B, 0.1, 0.1, 1.0, 0.4, 1.0, 44, lift=5.0, seg=6, rings=3, flat_base=False)


@asset("scree_patch", "neutral", "Loose stone debris patch", GREY, OCHRE, 2.0)
def scree_patch(m, A, B):
    for i in range(14):
        a = i * 2.4
        r = 0.3 + 1.6 * _h(50, i) ** 0.7
        s = 0.12 + 0.18 * _h(51, i)
        blob(m, A if i % 3 else B, r * math.cos(a), r * math.sin(a), s * 1.3, s * 0.7, s, 52 + i, seg=5, rings=3, jit=0.2)


@asset("mountain_peak_small", "neutral", "Small decor mountain, 12 m tall", GREY, OCHRE, 6.0)
def mountain_peak_small(m, A, B):
    m.cyl(A, (0, 0, 0), 6.0, 7.0, 7, r_top=2.0)
    m.cyl(A, (0, 6.9, 0), 2.3, 5.1, 6, r_top=0.0)
    m.cyl(B, (3.2, 0, 2.0), 3.0, 4.0, 6, r_top=0.3)
    m.cyl(A, (-3.5, 0, -1.5), 2.8, 5.0, 6, r_top=0.0)


@asset("mountain_peak_snowcap", "neutral", "Snow-capped mountain, 12 m tall", GREY, SNOW, 6.0)
def mountain_peak_snowcap(m, A, B):
    m.cyl(A, (0, 0, 0), 6.0, 6.0, 7, r_top=2.4)
    m.cyl(A, (0, 5.9, 0), 2.6, 4.0, 7, r_top=1.0)
    m.cyl(B, (0, 9.8, 0), 1.05, 2.2, 7, r_top=0.0)  # snow cap
    m.cyl(B, (0, 7.2, 0), 1.9, 1.0, 7, r_top=1.6, cap=False)
    m.cyl(A, (-3.6, 0, 1.6), 2.6, 5.0, 6, r_top=0.0)
    m.cyl(B, (-3.6, 3.7, 1.6), 0.9, 1.3, 6, r_top=0.0)


@asset("cave_mouth", "neutral", "Cave entrance dressing", GREY, DARK, 2.5)
def cave_mouth(m, A, B):
    blob(m, A, -1.8, 0, 1.0, 2.0, 1.2, 60, seg=6, rings=4)
    blob(m, A, 1.8, 0, 1.0, 1.9, 1.2, 61, seg=6, rings=4)
    blob(m, A, 0, -0.3, 2.5, 1.3, 1.3, 62, lift=1.9, seg=8, rings=4)
    blob(m, A, 0, -0.8, 2.4, 2.0, 1.2, 63, lift=2.4, seg=7, rings=3)
    m.box(B, (0, 0, -0.1), (2.5, 2.3, 0.4))  # dark opening
    blob(m, A, 2.6, 1.0, 0.5, 0.4, 0.5, 64)


@asset("sea_stack", "neutral", "Coastal sea stack", GREY, SAND, 2.0)
def sea_stack(m, A, B):
    m.cyl(A, (0, 0, 0), 1.8, 2.5, 8, r_top=1.1)
    m.cyl(A, (0, 2.5, 0), 1.1, 3.0, 7, r_top=0.8)
    m.cyl(B, (0, 5.5, 0), 0.8, 0.3, 7, r_top=0.7)
    blob(m, A, 1.6, 0.8, 0.7, 0.6, 0.6, 70)
    blob(m, B, -1.5, -0.7, 0.5, 0.3, 0.5, 71)


@asset("tidal_rock_beach", "neutral", "Beach patch with tidal rocks", GREY, SAND, 3.0)
def tidal_rock_beach(m, A, B):
    m.cyl(B, (0, 0, 0), 3.0, 0.12, 12, r_top=2.9)
    for i, (x, z, s) in enumerate([(0.8, 0.4, 0.8), (-1.2, -0.6, 0.6), (1.4, -1.3, 0.45), (-0.6, 1.5, 0.4), (0, -1.6, 0.35)]):
        blob(m, A, x, z, s, s * 0.7, s * 0.85, 80 + i, lift=0.08, seg=6, rings=3)


@asset("driftwood_beach", "neutral", "Driftwood logs on sand", WOOD, SAND, 2.0)
def driftwood_beach(m, A, B):
    m.cyl(B, (0, 0, 0), 2.0, 0.08, 10, r_top=1.95)
    for i, (x, z, r, l, yaw) in enumerate([(-0.9, 0.2, 0.17, 2.2, 0.3), (0.2, -0.5, 0.13, 1.7, -0.6), (0.7, 0.6, 0.1, 1.2, 1.2)]):
        m.cyl(A, (x, r + 0.08, z), r, l, 8, r_top=r * 0.75, rot=(math.pi / 2, yaw, 0))
    m.cyl(A, (-0.2, 0.28, -0.1), 0.04, 0.8, 5, r_top=0.0, rot=(math.pi / 2 * 0.9, 1.0, 0))


@asset("stone_pile_cairn", "neutral", "Stacked stone cairn", GREY, OCHRE, 0.7)
def stone_pile_cairn(m, A, B):
    y = 0.0
    for i, (r, h) in enumerate([(0.6, 0.3), (0.5, 0.25), (0.4, 0.22), (0.3, 0.2), (0.2, 0.18)]):
        blob(m, B if i == 3 else A, 0.04 * ((i * 3) % 3 - 1), 0.03 * (i % 2), r, h / 0.75 * 0.5, r * 0.9, 90 + i, lift=y, seg=7, rings=3, jit=0.1)
        y += h * 0.9
    blob(m, B, 0, 0, 0.1, 0.12, 0.1, 99, lift=y, seg=5, rings=3)


@asset("mesa_outcrop", "neutral", "Flat-topped layered mesa", OCHRE, GREY, 3.5)
def mesa_outcrop(m, A, B):
    layers = [(3.5, 3.2, 1.2, A), (3.2, 3.0, 0.8, B), (3.0, 2.8, 1.1, A), (2.8, 2.7, 0.7, B), (2.7, 2.6, 0.8, A)]
    y = 0.0
    for r0, r1, h, c in layers:
        m.cyl(c, (0, y, 0), r0, h, 8, r_top=r1)
        y += h
    blob(m, B, 4.0, 1.0, 0.8, 0.6, 0.7, 98)
