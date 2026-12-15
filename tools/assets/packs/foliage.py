"""Foliage pack: bushes, grasses, flowers, crops and water plants (all neutral)."""
import functools
import math

from registry import *  # noqa: F401,F403
from registry import asset

TAU = 2 * math.pi


def grounded(fn):
    """Run the builder, then drop/raise the mesh so its lowest point is exactly y=0."""
    @functools.wraps(fn)
    def wrap(m, A, B):
        fn(m, A, B)
        lo = min(v[1] for ts in m.tris.values() for t in ts for v in t)
        for k, ts in m.tris.items():
            m.tris[k] = [tuple((v[0], v[1] - lo, v[2]) for v in t) for t in ts]
    return wrap


def h(*k):
    """Deterministic jitter in [0,1) from small integers."""
    n = 0
    for v in k:
        n = (n * 73856093 ^ (int(v) + 19349663) * 83492791) & 0xFFFFFF
    n = (n * 1103515245 + 12345) & 0x7FFFFFFF
    return ((n >> 8) & 0xFFFF) / 65536.0


def blade(m, mat, x, z, hgt, w, ang, bend=0.3, segs=2, thick=0.012, y=0.0, taper=0.15):
    """Thin curved blade: a chain of convex wedges; leans toward +Z before rotating by ang."""
    pts = []
    for i in range(segs + 1):
        t = i / segs
        wd = w * (1 - (1 - taper) * t) if i < segs else 0.0
        pts.append((wd, (0.0, hgt * t, bend * hgt * t * t)))
    for i in range(segs):
        w0, c0 = pts[i]
        w1, c1 = pts[i + 1]
        a, b = (-w0, c0[1], c0[2]), (w0, c0[1], c0[2])
        p = (0.0, (c0[1] + c1[1]) / 2, (c0[2] + c1[2]) / 2 - thick)
        if w1 == 0.0:
            tip = c1
            tris = [(a, b, tip), (a, b, p), (a, tip, p), (b, tip, p)]
        else:
            c, d = (w1, c1[1], c1[2]), (-w1, c1[1], c1[2])
            tris = [(a, b, c), (a, c, d), (a, b, p), (b, c, p), (c, d, p), (d, a, p)]
        m._add(mat, tris, (x, y, z), (0, ang, 0))


def tuft(m, mat, cx, cz, n, hmin, hmax, spread, w, seed, bend=0.35, segs=2):
    for i in range(n):
        r = spread * h(seed, i, 1)
        a = TAU * h(seed, i, 2)
        hh = hmin + (hmax - hmin) * h(seed, i, 3)
        blade(m, mat, cx + r * math.cos(a), cz + r * math.sin(a), hh, w, TAU * h(seed, i, 4),
              bend * (0.4 + h(seed, i, 5)), segs)


def blob(m, mat, pos, r, seed, squash=0.75, rings=3, seg=7):
    m.sphere(mat, pos, r, rings, seg, squash=squash, rot=(0, TAU * h(seed, 9), 0))


def dome(m, mat, cx, cz, r, hgt, seg=6):
    """Low leafy mound: a cone-ish frustum, cheap and sits on the ground."""
    m.cyl(mat, (cx, 0, cz), r, hgt, seg, r_top=r * 0.45, rot=(0, 0.5, 0))


# ---- Shrubs -------------------------------------------------------------------

@asset("laurel_bush", "neutral", "Sacred laurel shrub, scenery", (0.20, 0.42, 0.18), (0.30, 0.20, 0.12), 0.7)
@grounded
def laurel_bush(m, A, B):
    for i in range(3):
        a = TAU * i / 3 + 0.4
        m.cyl(B, (0.2 * math.cos(a), 0, 0.2 * math.sin(a)), 0.05, 0.5, 5, r_top=0.03,
              rot=(0.2 * math.sin(a), 0, -0.2 * math.cos(a)))
    blob(m, A, (0, 0.85, 0), 0.62, 1, 0.8)
    for i in range(5):
        a = TAU * i / 5 + 0.3
        blob(m, A, (0.42 * math.cos(a), 0.6 + 0.2 * h(2, i), 0.42 * math.sin(a)), 0.34 + 0.08 * h(3, i), i, 0.8, 2, 6)
    blob(m, A, (0.1, 1.3, -0.05), 0.35, 8, 0.8, 2, 6)


@asset("thorn_scrub", "neutral", "Dry thorny scrub, scenery", (0.38, 0.40, 0.20), (0.35, 0.25, 0.15), 0.8)
@grounded
def thorn_scrub(m, A, B):
    m.sphere(A, (0, 0.3, 0), 0.4, 2, 6, squash=0.7)
    for i in range(9):
        a = TAU * i / 9 + h(1, i)
        L = 0.7 + 0.5 * h(2, i)
        tilt = 0.3 + 0.4 * h(3, i)
        m.cyl(B, (0.05 * math.cos(a), 0.15, 0.05 * math.sin(a)), 0.05, L, 4, r_top=0.0,
              rot=(tilt * math.sin(a), 0, -tilt * math.cos(a)), cap=False)
    for i in range(6):
        a = TAU * i / 6 + 0.5
        m.cyl(A, (0.35 * math.cos(a), 0.0, 0.35 * math.sin(a)), 0.1, 0.4 + 0.2 * h(4, i), 4, r_top=0.0,
              rot=(0.5 * math.sin(a), 0, -0.5 * math.cos(a)), cap=False)


# ---- Grasses and flowers ------------------------------------------------------

@asset("tall_grass_clump", "neutral", "Tall grass tuft, scenery", (0.36, 0.52, 0.20), (0.62, 0.62, 0.30), 0.4)
def tall_grass_clump(m, A, B):
    tuft(m, A, 0, 0, 10, 0.5, 1.1, 0.25, 0.045, 11)
    tuft(m, B, 0, 0, 4, 0.7, 1.2, 0.2, 0.04, 12)


@asset("tall_grass_patch", "neutral", "Wide patch of tall grass, 3 m", (0.36, 0.52, 0.20), (0.62, 0.62, 0.30), 1.5)
def tall_grass_patch(m, A, B):
    for k in range(7):
        a = TAU * k / 7
        r = 0.0 if k == 6 else 1.0 + 0.2 * h(5, k)
        tuft(m, A if k % 3 else B, r * math.cos(a), r * math.sin(a), 7, 0.45, 1.2, 0.5, 0.045, 20 + k)
    tuft(m, A, 0, 0, 5, 0.6, 1.3, 1.3, 0.05, 40)


def flower_patch(m, A, B, seed):
    for k in range(8):
        a = TAU * k / 8 + h(seed, k)
        r = 0.9 * math.sqrt(h(seed, k, 7)) + 0.1
        x, z = r * math.cos(a), r * math.sin(a)
        hh = 0.4 + 0.3 * h(seed, k, 8)
        blade(m, A, x, z, hh, 0.02, TAU * h(seed, k, 6), 0.1, 1, 0.01)
        blade(m, A, x + 0.05, z, hh * 0.5, 0.05, TAU * h(seed, k, 5), 0.5, 1, 0.01)
        m.sphere(B, (x, hh, z + 0.02), 0.07 + 0.03 * h(seed, k, 9), 2, 5, squash=0.7)
    tuft(m, A, 0, 0, 8, 0.15, 0.35, 1.0, 0.04, seed + 50, 0.5, 1)


@asset("wildflower_patch_red", "neutral", "Red poppy patch, scenery", (0.30, 0.50, 0.20), (0.78, 0.12, 0.10), 1.0)
def wildflower_patch_red(m, A, B):
    flower_patch(m, A, B, 100)


@asset("wildflower_patch_yellow", "neutral", "Yellow wildflower patch, scenery", (0.30, 0.50, 0.20), (0.92, 0.80, 0.18), 1.0)
def wildflower_patch_yellow(m, A, B):
    flower_patch(m, A, B, 200)


@asset("reeds_clump", "neutral", "Reeds and cattails for water edges", (0.45, 0.55, 0.25), (0.40, 0.25, 0.12), 0.6)
def reeds_clump(m, A, B):
    for i in range(9):
        r = 0.3 * h(7, i, 1)
        a = TAU * h(7, i, 2)
        x, z = r * math.cos(a), r * math.sin(a)
        hh = 1.3 + 0.8 * h(7, i, 3)
        blade(m, A, x, z, hh, 0.035, TAU * h(7, i, 4), 0.25 * h(7, i, 5), 3, 0.01, taper=0.4)
    for i in range(3):
        a = TAU * i / 3 + 0.6
        x, z = 0.12 * math.cos(a), 0.12 * math.sin(a)
        hh = 1.2 + 0.4 * i
        m.cyl(A, (x, 0, z), 0.012, hh, 4, cap=False)
        m.cyl(B, (x, hh, z), 0.05, 0.22, 6, r_top=0.035)


@asset("ferns", "neutral", "Forest-floor ferns, scenery", (0.18, 0.45, 0.20), (0.30, 0.55, 0.25), 0.7)
def ferns(m, A, B):
    for i in range(9):
        a = TAU * i / 9 + 0.2 * h(8, i)
        L = 0.6 + 0.3 * h(8, i, 1)
        blade(m, A if i % 2 else B, 0.05 * math.cos(a), 0.05 * math.sin(a), L, 0.11, -a + math.pi / 2,
              0.9 + 0.4 * h(8, i, 2), 3, 0.015, taper=0.5)
    for i in range(3):
        blade(m, A, 0, 0, 0.8 + 0.1 * i, 0.08, TAU * i / 3 + 1.0, 0.1, 2, 0.015)


# ---- Cultivated ---------------------------------------------------------------

@asset("vine_trellis", "neutral", "Grape trellis arbour, 2 m long", (0.25, 0.45, 0.18), (0.40, 0.15, 0.45), 1.1)
def vine_trellis(m, A, B):
    for x in (-0.95, 0.95):
        for z in (-0.3, 0.3):
            m.cyl(A, (x, 0, z), 0.05, 2.0, 5, r_top=0.045)
    for z in (-0.3, 0.3):
        m.box(A, (0, 2.0, z), (2.1, 0.07, 0.07))
    for x in (-0.95, 0, 0.95):
        m.box(A, (x, 2.0, 0), (0.07, 0.07, 0.7))
    for i in range(8):
        x = -0.9 + 0.26 * i
        m.sphere(A, (x, 2.15 + 0.05 * h(9, i), 0.12 * (h(9, i, 2) - 0.5)), 0.2, 2, 6, squash=0.55)
    for i in range(5):
        x = -0.8 + 0.4 * i
        z = 0.34 if i % 2 else -0.34
        m.box(A, (x, 1.0 + 0.2 * h(9, i, 3), z * 1.05), (0.3, 1.0, 0.06))
        m.sphere(B, (x, 1.75, z * 1.2), 0.1, 2, 5)
        m.sphere(B, (x + 0.09, 1.6, z * 1.2), 0.1, 2, 5)
        m.sphere(B, (x - 0.04, 1.5, z * 1.2), 0.1, 2, 5)


@asset("lavender_row", "neutral", "Row of lavender, 4 m long", (0.42, 0.52, 0.38), (0.55, 0.38, 0.75), 2.0)
@grounded
def lavender_row(m, A, B):
    for k in range(5):
        x = -1.7 + 0.85 * k
        m.sphere(A, (x, 0.22, 0), 0.4, 2, 6, squash=0.7)
        for i in range(8):
            a = TAU * i / 8 + k
            sx, sz = x + 0.2 * math.cos(a), 0.16 * math.sin(a)
            hh = 0.5 + 0.12 * h(10, k, i)
            m.cyl(A, (sx, 0.1, sz), 0.012, hh - 0.1, 4, cap=False,
                  rot=(0.2 * math.sin(a), 0, -0.2 * math.cos(a)))
            m.cyl(B, (sx + 0.04 * math.cos(a), hh, sz + 0.04 * math.sin(a)), 0.05, 0.3, 5, r_top=0.02)


@asset("wheat_field_patch", "neutral", "4x4 m wheat farmland tile (Grain)", (0.82, 0.68, 0.25), (0.30, 0.20, 0.12), 2.8)
def wheat_field_patch(m, A, B):
    m.box(B, (0, 0, 0), (4.0, 0.08, 4.0))
    for i in range(8):
        for j in range(8):
            x = -1.75 + 0.5 * i + 0.1 * (h(11, i, j) - 0.5)
            z = -1.75 + 0.5 * j + 0.1 * (h(11, i, j, 1) - 0.5)
            hh = 0.8 + 0.25 * h(11, i, j, 2)
            blade(m, A, x, z, hh, 0.07, TAU * h(11, i, j, 3), 0.25, 1, 0.02, y=0.08, taper=0.4)
            blade(m, A, x + 0.06, z, hh * 0.9, 0.06, TAU * h(11, i, j, 4), 0.3, 1, 0.02, y=0.08, taper=0.4)


@asset("barley_stook", "neutral", "Stacked barley sheaves, scenery", (0.80, 0.66, 0.30), (0.50, 0.36, 0.16), 0.6)
@grounded
def barley_stook(m, A, B):
    for i in range(6):
        a = TAU * i / 6
        m.cyl(A, (0.28 * math.cos(a), 0, 0.28 * math.sin(a)), 0.1, 1.15, 5, r_top=0.03,
              rot=(0.22 * math.sin(a), 0, -0.22 * math.cos(a)), cap=False)
    m.cyl(A, (0, 0, 0), 0.3, 0.9, 7, r_top=0.12)
    m.cyl(B, (0, 0.65, 0), 0.19, 0.08, 7)
    m.cyl(A, (0, 1.05, 0), 0.15, 0.2, 6, r_top=0.0)
    m.cyl(B, (0, 0.25, 0), 0.33, 0.06, 7, r_top=0.32)


@asset("grape_vines_row", "neutral", "Vineyard row on posts, 4 m long", (0.28, 0.46, 0.18), (0.38, 0.14, 0.42), 2.0)
def grape_vines_row(m, A, B):
    for x in (-2.0, 0.0, 2.0):
        m.cyl(A, (x, 0, 0), 0.05, 1.5, 5)
    m.box(A, (0, 1.2, 0), (4.0, 0.03, 0.03))
    m.box(A, (0, 0.6, 0), (4.0, 0.03, 0.03))
    for i in range(8):
        x = -1.75 + 0.5 * i
        m.sphere(A, (x, 1.0 + 0.1 * h(12, i), 0), 0.34, 2, 6, squash=0.9)
        if i % 2 == 0:
            for k in range(3):
                m.sphere(B, (x + 0.1 * k - 0.1, 0.55 - 0.07 * (k % 2), 0.2), 0.1, 2, 5)


@asset("thistle_cluster", "neutral", "Spiky thistles, scenery", (0.40, 0.50, 0.30), (0.62, 0.25, 0.60), 0.5)
def thistle_cluster(m, A, B):
    for i in range(5):
        a = TAU * i / 5 + 0.3
        r = 0.18 if i else 0.0
        x, z = r * math.cos(a), r * math.sin(a)
        hh = 0.6 + 0.3 * h(13, i)
        m.cyl(A, (x, 0, z), 0.02, hh, 4, r_top=0.015, cap=False)
        m.sphere(A, (x, hh, z), 0.07, 2, 5)
        m.cyl(B, (x, hh + 0.04, z), 0.06, 0.1, 5, r_top=0.02)
        for k in range(2):
            blade(m, A, x, z, 0.25 + 0.1 * k, 0.07, TAU * h(13, i, k) + k, 0.8, 1, 0.012, y=0.1 + 0.15 * k, taper=0.3)
    tuft(m, A, 0, 0, 6, 0.2, 0.4, 0.3, 0.05, 14, 0.7, 1)


@asset("ivy_wall_climber", "neutral", "Ivy climbing a wall, 1 m wide, hugs z=0 plane", (0.20, 0.42, 0.20), (0.12, 0.30, 0.15), 0.5)
@grounded
def ivy_wall_climber(m, A, B):
    m.box(B, (0.0, 0, 0), (0.05, 2.6, 0.05))
    for i in range(18):
        y = 0.1 + 0.14 * i
        for s in (-1, 1):
            if h(15, i, s) < 0.25:
                continue
            x = s * (0.1 + 0.3 * h(15, i, s, 1))
            ang = TAU * h(15, i, s, 2)
            m.box(A if (i + s) % 2 else B, (x, y, 0.0), (0.22, 0.2, 0.04), rot=(0, 0, ang), y0=False)
        m.box(B, (0.18 * math.sin(i), y, 0.04), (0.03, 0.18, 0.03))


@asset("mushrooms_ring", "neutral", "Fairy ring of toadstools, 1.2 m across", (0.75, 0.18, 0.15), (0.90, 0.86, 0.72), 0.8)
def mushrooms_ring(m, A, B):
    for i in range(10):
        a = TAU * i / 10 + 0.2 * h(16, i)
        r = 0.55 + 0.1 * h(16, i, 1)
        x, z = r * math.cos(a), r * math.sin(a)
        s = 0.7 + 0.6 * h(16, i, 2)
        m.cyl(B, (x, 0, z), 0.04 * s, 0.14 * s, 5, r_top=0.035 * s)
        m.sphere(A, (x, 0.12 * s, z), 0.1 * s, 2, 6, squash=0.7)
    m.cyl(B, (0.0, 0, 0.05), 0.03, 0.1, 5)
    m.sphere(A, (0.0, 0.09, 0.05), 0.07, 2, 6, squash=0.7)


@asset("lily_pads", "neutral", "Lily pads with a flower, lies on water", (0.22, 0.48, 0.25), (0.92, 0.60, 0.72), 1.0)
@grounded
def lily_pads(m, A, B):
    for i in range(7):
        a = TAU * i / 7 + 0.4 * h(17, i)
        r = 0.2 + 0.6 * h(17, i, 1)
        rad = 0.2 + 0.15 * h(17, i, 2)
        m.cyl(A, (r * math.cos(a), 0.0, r * math.sin(a)), rad, 0.03, 8, rot=(0, TAU * h(17, i, 3), 0))
    for k in range(5):
        a = TAU * k / 5
        m.cyl(B, (0.05 * math.cos(a), 0.03, 0.05 * math.sin(a)), 0.07, 0.1, 4, r_top=0.02,
              rot=(0.5 * math.sin(a), 0, -0.5 * math.cos(a)))
    m.sphere(B, (0.0, 0.07, 0.0), 0.04, 2, 5)


@asset("seaweed_clump", "neutral", "Kelp and seaweed for shallows", (0.20, 0.42, 0.28), (0.40, 0.45, 0.20), 0.5)
def seaweed_clump(m, A, B):
    for i in range(11):
        r = 0.3 * h(18, i, 1)
        a = TAU * h(18, i, 2)
        hh = 0.7 + 0.8 * h(18, i, 3)
        blade(m, A if i % 3 else B, r * math.cos(a), r * math.sin(a), hh, 0.07, TAU * h(18, i, 4),
              0.5 * (h(18, i, 5) - 0.3), 4, 0.015, taper=0.5)
