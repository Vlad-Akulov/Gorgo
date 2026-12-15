"""Trees A: cypress, pines, plane, oak, dead trees, olive, fig, palms, stump, log.
A = foliage, B = trunk. Cheap, with varied silhouettes for forest scattering."""
import functools
import math

from registry import *  # noqa: F401,F403
from registry import asset

BARK = (0.40, 0.28, 0.17)
PALE = (0.62, 0.58, 0.50)


def grounded(fn):
    """Shift the finished mesh so its lowest vertex is exactly y=0."""
    @functools.wraps(fn)
    def w(m, A, B):
        fn(m, A, B)
        lo = m.bounds()[0][1]
        for k, ts in m.tris.items():
            m.tris[k] = [tuple((v[0], v[1] - lo, v[2]) for v in t) for t in ts]
    return w


def rnd(i, salt=0):
    """Deterministic pseudo-random in [-1, 1]."""
    return math.sin((i + 1) * 12.9898 + salt * 78.233) * 43758.5453 % 2 - 1


def limb(m, mat, p0, p1, r0, r1=None, seg=5):
    """Frustum from point p0 to p1 (radius r0 -> r1)."""
    d = [p1[i] - p0[i] for i in range(3)]
    L = math.sqrt(sum(x * x for x in d))
    a = math.acos(max(-1, min(1, d[1] / L)))
    b = math.atan2(d[0], d[2])
    if p0[1] < 1e-6:  # keep tilted base ring from dipping below the ground
        p0 = (p0[0], r0 * math.sin(a), p0[2])
    m.cyl(mat, p0, r0, L, seg, r_top=r1, rot=(a, b, 0))


def blob(m, mat, pos, r, squash=0.8, rings=3, seg=7):
    m.sphere(mat, pos, r, rings, seg, squash=squash)


def cone(m, mat, pos, r, h, seg=7, r_top=0.0):
    m.cyl(mat, pos, r, h, seg, r_top=r_top)


# ---- Cypress ------------------------------------------------------------------

@asset("cypress_tall", "neutral", "Tall slim cypress, dressing", (0.16, 0.30, 0.17), BARK, 0.25)
@grounded
def cypress_tall(m, A, B):
    cone(m, B, (0, 0, 0), 0.22, 0.8, 5, 0.12)
    m.sphere(A, (0, 4.2, 0), 1.0, 4, 7, squash=4.0)  # tall flame shape
    blob(m, A, (0.15, 1.8, 0.1), 0.6, 1.5, 3, 6)


@asset("cypress_short", "neutral", "Short squat cypress, dressing", (0.18, 0.33, 0.19), BARK, 0.2)
@grounded
def cypress_short(m, A, B):
    cone(m, B, (0, 0, 0), 0.18, 0.5, 5, 0.1)
    m.sphere(A, (0.05, 1.9, 0), 0.7, 4, 7, squash=2.6)
    cone(m, A, (-0.1, 0.4, 0.05), 0.55, 1.2, 6, 0.3)


# ---- Pines ----------------------------------------------------------------------

@asset("aleppo_pine", "neutral", "Aleppo pine with umbrella-ish crown, wood node", (0.25, 0.38, 0.20), BARK, 0.35)
@grounded
def aleppo_pine(m, A, B):
    limb(m, B, (0, 0, 0), (0.3, 4.2, 0.1), 0.32, 0.18, 6)
    limb(m, B, (0.25, 3.4, 0.1), (-0.8, 5.0, 0.4), 0.12, 0.08, 4)
    for i, (x, y, z, r) in enumerate([(0.3, 5.0, 0.1, 1.7), (-0.9, 5.3, 0.4, 1.3), (1.3, 4.6, -0.5, 1.2), (0.0, 5.9, -0.2, 1.1)]):
        blob(m, A, (x, y, z), r, 0.5)


@asset("aleppo_pine_young", "neutral", "Young Aleppo pine, tiered cones", (0.28, 0.42, 0.22), BARK, 0.15)
@grounded
def aleppo_pine_young(m, A, B):
    limb(m, B, (0, 0, 0), (0.1, 2.2, 0), 0.14, 0.07, 5)
    for i in range(3):
        cone(m, A, (0.04 * i, 0.9 + i * 0.8, 0), 1.0 - i * 0.25, 1.1, 7)


# ---- Broadleaf --------------------------------------------------------------------

@asset("plane_tree", "neutral", "Plane tree with wide airy crown", (0.32, 0.50, 0.22), PALE, 0.4)
@grounded
def plane_tree(m, A, B):
    limb(m, B, (0, 0, 0), (0, 3.0, 0), 0.4, 0.28, 7)
    for i, a in enumerate((0.3, 2.4, 4.4)):
        limb(m, B, (0, 2.8, 0), (1.5 * math.cos(a), 4.6, 1.5 * math.sin(a)), 0.15, 0.08, 4)
        blob(m, A, (1.7 * math.cos(a), 4.9, 1.7 * math.sin(a)), 1.5, 0.7)
    blob(m, A, (0, 5.7, 0), 1.6, 0.65)


@asset("oak_broad", "neutral", "Broad oak, round crown", (0.22, 0.42, 0.16), BARK, 0.5)
@grounded
def oak_broad(m, A, B):
    limb(m, B, (0, 0, 0), (0, 2.2, 0), 0.5, 0.35, 7)
    limb(m, B, (0, 1.8, 0), (1.0, 3.0, 0.3), 0.2, 0.12, 5)
    limb(m, B, (0, 1.9, 0), (-0.9, 3.1, -0.4), 0.2, 0.12, 5)
    blob(m, A, (0, 4.0, 0), 2.2, 0.75, 4, 8)
    blob(m, A, (1.7, 3.4, 0.4), 1.4, 0.75)
    blob(m, A, (-1.6, 3.5, -0.4), 1.5, 0.75)
    blob(m, A, (0.3, 3.3, -1.5), 1.2, 0.75)


@asset("oak_old_gnarled", "neutral", "Ancient gnarled oak, thick leaning trunk", (0.20, 0.34, 0.14), (0.30, 0.22, 0.14), 0.8)
@grounded
def oak_old_gnarled(m, A, B):
    cone(m, B, (0, 0, 0), 0.9, 0.8, 7, 0.65)
    limb(m, B, (0, 0.7, 0), (0.5, 2.4, 0.2), 0.65, 0.45, 7)
    limb(m, B, (0.5, 2.3, 0.2), (1.9, 3.6, 0.2), 0.3, 0.14, 5)
    limb(m, B, (0.4, 2.3, 0.2), (-1.4, 3.7, -0.3), 0.28, 0.12, 5)
    limb(m, B, (0.5, 2.4, 0.2), (0.3, 4.2, 0.7), 0.22, 0.1, 5)
    blob(m, A, (2.0, 4.0, 0.2), 1.3, 0.6)
    blob(m, A, (-1.5, 4.1, -0.3), 1.3, 0.6)
    blob(m, A, (0.3, 4.8, 0.6), 1.5, 0.6)


# ---- Dead -------------------------------------------------------------------------

@asset("dead_tree", "neutral", "Bare dead tree, dressing", (0.35, 0.27, 0.20), (0.34, 0.27, 0.20), 0.3)
@grounded
def dead_tree(m, A, B):
    limb(m, B, (0, 0, 0), (0.1, 3.4, 0), 0.3, 0.1, 6)
    for i, (y, x, z) in enumerate([(1.6, 1.0, 0.2), (2.2, -0.9, -0.3), (2.8, 0.2, 0.8)]):
        limb(m, B, (0.03 * y, y, 0), (x, y + 0.9, z), 0.1, 0.03, 4)
    limb(m, B, (0.1, 3.3, 0), (0.7, 4.3, -0.3), 0.07, 0.02, 4)


@asset("dead_tree_leaning", "neutral", "Leaning dead tree with snapped limbs", (0.30, 0.25, 0.20), (0.30, 0.25, 0.20), 0.3)
@grounded
def dead_tree_leaning(m, A, B):
    limb(m, B, (0, 0, 0), (1.5, 3.0, 0.4), 0.3, 0.1, 6)
    limb(m, B, (0.7, 1.4, 0.2), (-0.4, 2.6, 0.6), 0.1, 0.03, 4)
    limb(m, B, (1.1, 2.2, 0.3), (2.3, 3.0, -0.3), 0.08, 0.03, 4)
    limb(m, B, (0.4, 0.8, 0.1), (0.3, 1.8, -0.9), 0.09, 0.03, 4)


@asset("olive_grove_tree", "neutral", "Grove olive with twisted split trunk", (0.46, 0.55, 0.38), (0.36, 0.28, 0.20), 0.5)
@grounded
def olive_grove_tree(m, A, B):
    cone(m, B, (0, 0, 0), 0.5, 0.6, 6, 0.38)
    limb(m, B, (0, 0.5, 0), (-0.5, 1.7, 0.2), 0.28, 0.16, 5)
    limb(m, B, (0, 0.5, 0), (0.6, 1.9, -0.1), 0.26, 0.15, 5)
    limb(m, B, (-0.5, 1.7, 0.2), (-0.3, 2.4, 0.6), 0.14, 0.08, 4)
    blob(m, A, (-0.7, 2.6, 0.5), 1.1, 0.6)
    blob(m, A, (0.8, 2.5, -0.1), 1.2, 0.6)
    blob(m, A, (0.0, 3.0, 0.3), 1.0, 0.55)


@asset("fig_tree", "neutral", "Low spreading fig tree", (0.30, 0.48, 0.20), (0.50, 0.44, 0.38), 0.35)
@grounded
def fig_tree(m, A, B):
    limb(m, B, (0, 0, 0), (0.1, 1.2, 0), 0.3, 0.2, 6)
    limb(m, B, (0.1, 1.1, 0), (1.2, 1.9, 0.3), 0.14, 0.08, 4)
    limb(m, B, (0.1, 1.1, 0), (-1.1, 1.8, -0.2), 0.14, 0.08, 4)
    blob(m, A, (1.3, 2.3, 0.3), 1.2, 0.6)
    blob(m, A, (-1.2, 2.2, -0.2), 1.2, 0.6)
    blob(m, A, (0.1, 2.7, 0.1), 1.4, 0.55, 4, 8)


# ---- Palms --------------------------------------------------------------------------

def fronds(m, A, top, n, length, droop, phase=0.0):
    for i in range(n):
        a = phase + 2 * math.pi * i / n
        e = (top[0] + length * math.cos(a), top[1] - droop + 0.15 * rnd(i, 3), top[2] + length * math.sin(a))
        mid = (top[0] + 0.55 * length * math.cos(a), top[1] + 0.35, top[2] + 0.55 * length * math.sin(a))
        limb(m, A, top, mid, 0.14, 0.12, 3)
        limb(m, A, mid, e, 0.12, 0.0, 3)


@asset("palm_date", "neutral", "Date palm", (0.30, 0.46, 0.18), (0.45, 0.33, 0.20), 0.25)
@grounded
def palm_date(m, A, B):
    limb(m, B, (0, 0, 0), (0.1, 5.0, 0), 0.28, 0.2, 6)
    for y in (1.0, 2.0, 3.0, 4.0):
        m.cyl(B, (0.02 * y, y, 0), 0.3, 0.1, 6)
    fronds(m, A, (0.1, 5.0, 0), 7, 2.0, 1.0)


@asset("palm_coconut_leaning", "neutral", "Coconut palm leaning, coastal", (0.28, 0.50, 0.22), (0.50, 0.38, 0.24), 0.25)
@grounded
def palm_coconut_leaning(m, A, B):
    limb(m, B, (0, 0, 0), (0.7, 2.6, 0.1), 0.25, 0.18, 6)
    limb(m, B, (0.7, 2.6, 0.1), (2.0, 4.6, 0.3), 0.18, 0.13, 6)
    blob(m, B, (2.0, 4.5, 0.3), 0.22, 1.0, 3, 6)
    fronds(m, A, (2.0, 4.7, 0.3), 7, 1.9, 1.1, 0.4)


# ---- Ground bits ---------------------------------------------------------------------

@asset("tree_stump", "neutral", "Cut tree stump with cut top face", (0.60, 0.46, 0.30), BARK, 0.45)
@grounded
def tree_stump(m, A, B):
    cone(m, B, (0, 0, 0), 0.55, 0.55, 8, 0.42)
    m.cyl(A, (0, 0.55, 0), 0.42, 0.02, 8)
    m.box(B, (0.45, 0, 0.2), (0.3, 0.12, 0.2), rot=(0, 0.5, 0))


@asset("fallen_log", "neutral", "Fallen log lying along X", (0.60, 0.46, 0.30), (0.38, 0.27, 0.17), 0.4)
@grounded
def fallen_log(m, A, B):
    m.cyl(B, (-1.6, 0.38, 0), 0.38, 3.2, 8, r_top=0.32, rot=(0, 0, -math.pi / 2))
    m.cyl(A, (1.6, 0.38, 0), 0.31, 0.02, 8, rot=(0, 0, -math.pi / 2))
    m.box(B, (-1.0, 0, 0.45), (0.5, 0.18, 0.12), rot=(0, 0.3, 0))
    limb(m, B, (-0.3, 0.55, 0.2), (0.2, 1.0, 0.8), 0.07, 0.03, 4)
