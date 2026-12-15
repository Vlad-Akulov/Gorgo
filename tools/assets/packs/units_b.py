"""Units B: Athenian and Argonaut infantry/specialists (more detailed than core humanoids)."""
import math

from registry import *  # noqa: F401,F403
from registry import asset

PI = math.pi
BLUE = (0.22, 0.38, 0.68)
BRONZE = (0.80, 0.60, 0.40)
CLAY = (0.76, 0.54, 0.36)
TEAL = (0.10, 0.48, 0.50)
GOLDISH = (0.86, 0.68, 0.26)
TAWNY = (0.80, 0.60, 0.30)


# ---- local geometry helpers (convex pieces, world space) ----------------------

def _sub(a, b): return (a[0] - b[0], a[1] - b[1], a[2] - b[2])
def _cross(a, b): return (a[1] * b[2] - a[2] * b[1], a[2] * b[0] - a[0] * b[2], a[0] * b[1] - a[1] * b[0])
def _norm(a):
    l = math.sqrt(a[0] ** 2 + a[1] ** 2 + a[2] ** 2) or 1.0
    return (a[0] / l, a[1] / l, a[2] / l)


def tube(m, mat, p0, p1, r0, r1=None, seg=6, cap=True, b0=None, b1=None, phase=0.0, up=None):
    """Frustum between two points. r = radius (or half-width a); b = half-width on the v axis (elliptical)."""
    r1 = r0 if r1 is None else r1
    b0 = r0 if b0 is None else b0
    b1 = r1 if b1 is None else b1
    d = _norm(_sub(p1, p0))
    ref = up or ((0, 1, 0) if abs(d[1]) < 0.9 else (1, 0, 0))
    u = _norm(_cross(d, ref))
    v = _cross(d, u)

    def ring(p, a, b):
        return [tuple(p[k] + u[k] * a * math.cos(phase + 2 * PI * i / seg) + v[k] * b * math.sin(phase + 2 * PI * i / seg)
                      for k in range(3)) for i in range(seg)]
    bot, top = ring(p0, r0, b0), ring(p1, r1, b1)
    tris = []
    for i in range(seg):
        j = (i + 1) % seg
        tris.append((bot[i], top[i], bot[j]))
        if r1 > 1e-6:
            tris.append((bot[j], top[i], top[j]))
        if cap:
            tris.append((p0, bot[i], bot[j]))
            if r1 > 1e-6:
                tris.append((p1, top[j], top[i]))
    m._add(mat, tris, (0, 0, 0), (0, 0, 0))


def prism(m, mat, p0, p1, w, t, w1=None, t1=None, up=None):
    """Rectangular bar from p0 to p1; w across u (horizontal-ish), t thickness."""
    k = math.sqrt(2) / 2
    w1 = w if w1 is None else w1
    t1 = t if t1 is None else t1
    tube(m, mat, p0, p1, w * k, w1 * k, 4, True, t * k, t1 * k, PI / 4, up)


def limb(m, mat, a, b, bend, r0, r1, seg=6):
    e = tuple((a[i] + b[i]) / 2 + bend[i] for i in range(3))
    tube(m, mat, a, e, r0, (r0 + r1) / 2, seg)
    tube(m, mat, e, b, (r0 + r1) / 2, r1, seg)
    m.sphere(mat, e, (r0 + r1) / 2 * 1.05, 2, seg)


def scale(m, sx, sy, sz):
    for k, ts in m.tris.items():
        m.tris[k] = [tuple((v[0] * sx, v[1] * sy, v[2] * sz) for v in t) for t in ts]


def figure(m, A, B, legs=None, torso=None, bulk=1.0, skirt=0.55, skirt_r=0.30, head=True, neck=True):
    """Common 1.8 m body facing +Z. Legs in `legs` (default B), torso in `torso` (default A)."""
    L = legs or B
    T = torso or A
    for x in (-0.11, 0.11):
        limb(m, L, (x, 0.9, 0), (x, 0.08, 0.0), (0, 0, 0.05), 0.085 * bulk, 0.05, 6)
        m.box(B if L == B else L, (x, 0, 0.05), (0.11, 0.08, 0.26))
    m.box(T, (0, 0.86, 0), (0.42 * bulk, 0.6, 0.24 * bulk))          # torso
    m.box(T, (0, 1.25, 0), (0.5 * bulk, 0.2, 0.26 * bulk))           # shoulders
    if skirt:
        tube(m, A, (0, 0.95, 0), (0, 0.95 - skirt, 0), 0.22 * bulk, skirt_r * bulk, 8, False)
    if neck:
        tube(m, B, (0, 1.4, 0), (0, 1.52, 0), 0.05, 0.05, 6)
    if head:
        m.sphere(B, (0, 1.6, 0), 0.115, 4, 8)


def belt(m, mat, bulk=1.0, y=0.9):
    tube(m, mat, (0, y, 0), (0, y + 0.07, 0), 0.235 * bulk, 0.235 * bulk, 8, False)


def shield_round(m, A, B, c, r, tilt=0.0):
    x, y, z = c
    tube(m, A, (x, y, z - 0.03), (x, y, z + 0.05), r * 0.92, r * 0.86, 12)
    tube(m, B, (x, y, z - 0.02), (x, y, z + 0.04), r, r, 12, False)
    m.sphere(B, (x, y, z + 0.05), r * 0.24, 2, 8, squash=0.5, rot=(PI / 2, 0, 0))


def spear(m, B, hand, top, length_below=0.5, tipmat=None):
    d = _norm(_sub(top, hand))
    base = tuple(hand[i] - d[i] * length_below for i in range(3))
    tube(m, B, base, top, 0.02, 0.016, 5)
    tip = tuple(top[i] + d[i] * 0.26 for i in range(3))
    tube(m, tipmat or B, top, tip, 0.035, 0.0, 5)


def arm(m, mat, sh, hand, bend, r=0.055):
    limb(m, mat, sh, hand, bend, r, r * 0.8, 6)
    m.sphere(mat, hand, r * 1.1, 2, 6)


def amphora(m, mat, c0, d, k=1.0, rb=1.0):
    d = _norm(d)
    pts = [(0.0, 0.05), (0.14, 0.2), (0.38, 0.30), (0.62, 0.26), (0.82, 0.12), (0.92, 0.07), (1.0, 0.1)]
    P = [tuple(c0[i] + d[i] * t * k for i in range(3)) for t, _ in pts]
    for i in range(len(pts) - 1):
        tube(m, mat, P[i], P[i + 1], pts[i][1] * rb, pts[i + 1][1] * rb, 8, cap=(i in (0, len(pts) - 2)))
    # handles
    side = _norm(_cross(d, (0, 0, 1) if abs(d[2]) < 0.9 else (1, 0, 0)))
    for sgn in (-1, 1):
        a = tuple(P[4][i] + side[i] * 0.07 * sgn * rb for i in range(3))
        b = tuple(P[5][i] + side[i] * 0.15 * sgn * rb for i in range(3))
        c = tuple(P[6][i] + side[i] * 0.09 * sgn * rb - d[i] * 0.04 for i in range(3))
        tube(m, mat, a, b, 0.018, 0.018, 4)
        tube(m, mat, b, c, 0.018, 0.018, 4)


# ---- ATHENS ------------------------------------------------------------------

def _hoplite(m, A, B, argo=False):
    figure(m, A, B, skirt=0.5, skirt_r=0.30)
    belt(m, B)
    for x in (-0.11, 0.11):  # greaves
        tube(m, B, (x, 0.09, 0.02), (x, 0.5, 0.04), 0.07, 0.085, 6, False)
    tube(m, B, (0, 1.38, 0), (0, 1.08, 0), 0.25, 0.22, 8, False)  # cuirass band (bronze)
    # helmet
    m.sphere(B, (0, 1.63, 0), 0.145, 4, 8)
    m.box(B, (0, 1.5, 0.11), (0.05, 0.14, 0.04))          # nasal guard
    for x in (-0.11, 0.11):
        m.box(B, (x, 1.5, 0.03), (0.03, 0.14, 0.15))      # cheek guards
    for i in range(4):  # crest, arching front to back
        t = i / 3.0
        z = 0.1 - 0.26 * t
        y = 1.74 + 0.1 * math.sin(PI * (t * 0.8 + 0.1))
        m.box(A, (0, y, z), (0.05, 0.12, 0.1))
    if argo:
        m.box(B, (0, 1.58, -0.0), (0.2, 0.03, 0.2))
    # shield (left)
    if argo:
        tube(m, A, (-0.36, 1.05, 0.14), (-0.36, 1.05, 0.22), 0.3, 0.27, 10, True, 0.52, 0.48)
        tube(m, B, (-0.36, 1.05, 0.15), (-0.36, 1.05, 0.21), 0.32, 0.32, 10, False, 0.54, 0.54)
        tube(m, A, (-0.36, 1.05, 0.14), (-0.36, 1.05, 0.23), 0.3, 0.27, 10, True, 0.5, 0.46)
        for sgn in (-1, 1):   # gold ram horns emblem
            prism(m, B, (-0.36, 1.05, 0.245), (-0.36 + 0.14 * sgn, 1.22, 0.245), 0.04, 0.03)
            prism(m, B, (-0.36, 1.05, 0.245), (-0.36 + 0.14 * sgn, 0.88, 0.245), 0.04, 0.03)
    else:
        shield_round(m, A, B, (-0.36, 1.05, 0.17), 0.4)
    arm(m, B, (-0.27, 1.32, 0), (-0.34, 1.02, 0.12), (-0.04, -0.02, 0.07))
    # spear (right)
    arm(m, B, (0.27, 1.32, 0), (0.4, 1.05, 0.22), (0.07, -0.02, 0.1))
    spear(m, B, (0.4, 1.05, 0.22), (0.4, 2.0, 0.22), 1.05, A if argo else B)
    # short cape
    m.box(A, (0, 0.78, -0.15), (0.46, 0.62, 0.04), rot=(0.08, 0, 0))
    # sword at hip
    m.box(B, (0.27, 0.62, -0.02), (0.04, 0.3, 0.06), rot=(0, 0, -0.15))


@asset("athenian_hoplite", "athens", "Athenian line infantry: spear, round shield, crested helm",
       BLUE, BRONZE, 0.5)
def athenian_hoplite(m, A, B):
    _hoplite(m, A, B)


@asset("argonaut_hoplite", "argo", "Argonaut line infantry: spear, oval shield with gold emblem, teal cape",
       TEAL, GOLDISH, 0.5)
def argonaut_hoplite(m, A, B):
    _hoplite(m, A, B, argo=True)
    m.box(B, (0, 1.85, -0.03), (0.04, 0.12, 0.28))  # taller gold crest fin


def _bow(m, mat, hand, size=0.58, bulge=0.12, drop=0.0):
    x, y, z = hand
    pts = []
    n = 6
    for i in range(n + 1):
        t = -1 + 2.0 * i / n
        pts.append((x, y + t * size, z + bulge * (1 - t * t) + drop * t * t))
    for i in range(n):
        tube(m, mat, pts[i], pts[i + 1], 0.03, 0.03, 4, False)
    tube(m, mat, pts[0], pts[-1], 0.012, 0.012, 3, False)  # string


def _archer(m, A, B, argo=False):
    figure(m, A, B, legs=A if not argo else B, torso=A, skirt=0.38, skirt_r=0.27)
    belt(m, B)
    # bow arm extended, string arm drawn back
    arm(m, B, (-0.27, 1.32, 0), (-0.28, 1.36, 0.5), (0, 0.04, 0.0), 0.05)
    arm(m, B, (0.27, 1.32, 0), (0.1, 1.38, 0.18), (0.1, 0.0, 0.08), 0.05)
    _bow(m, B, (-0.28, 1.36, 0.5))
    tube(m, B, (0.1, 1.38, 0.18), (-0.28, 1.37, 0.78), 0.008, 0.008, 3, False)  # nocked arrow
    tube(m, A, (-0.28, 1.37, 0.78), (-0.28, 1.37, 0.84), 0.025, 0.0, 4)
    # quiver on the back with arrow tops
    tube(m, B, (0.1, 0.95, -0.17), (0.18, 1.5, -0.2), 0.06, 0.07, 6)
    for dx in (-0.025, 0.0, 0.03):
        tube(m, A, (0.17 + dx, 1.5, -0.2), (0.18 + dx, 1.65, -0.2), 0.012, 0.02, 4, False)
    tube(m, A, (0.18, 1.32, -0.13), (-0.2, 0.98, 0.14), 0.02, 0.02, 4, False)  # strap
    # leg wrappings / boots
    for x in (-0.11, 0.11):
        tube(m, B, (x, 0.0, 0.0), (x, 0.28, 0.0), 0.075, 0.075, 6, False)


@asset("athenian_archer", "athens", "Athenian archer (Scythian-style cap, trousers, bow)",
       BLUE, BRONZE, 0.45)
def athenian_archer(m, A, B):
    _archer(m, A, B)
    # Scythian cap: floppy peak bent forward, ear flaps
    tube(m, A, (0, 1.64, 0), (0, 1.86, 0.02), 0.135, 0.09, 8)
    tube(m, A, (0, 1.86, 0.02), (0, 1.97, 0.14), 0.09, 0.0, 6)
    for x in (-0.11, 0.11):
        m.box(A, (x, 1.5, -0.01), (0.04, 0.2, 0.17))
    m.box(A, (0, 1.5, -0.1), (0.2, 0.2, 0.04))


@asset("argonaut_archer", "argo", "Argonaut archer (Cretan-style hood, long bow, quiver)",
       TEAL, GOLDISH, 0.45)
def argonaut_archer(m, A, B):
    _archer(m, A, B, argo=True)
    tube(m, A, (0, 1.58, -0.02), (0, 1.8, -0.02), 0.145, 0.1, 8)   # hood
    tube(m, A, (0, 1.8, -0.02), (0, 1.9, -0.12), 0.1, 0.0, 6)
    m.box(A, (0, 1.2, -0.17), (0.46, 0.6, 0.05), rot=(0.1, 0, 0))   # cloak
    tube(m, B, (0, 1.72, 0), (0, 1.76, 0), 0.135, 0.135, 8, False)  # gold band


@asset("athenian_porter", "athens", "Athenian porter/builder-worker carrying a huge amphora on his back",
       BLUE, CLAY, 0.55)
def athenian_porter(m, A, B):
    figure(m, A, B, skirt=0.42, skirt_r=0.28)
    belt(m, B, y=0.88)
    tube(m, A, (0, 1.72, 0), (0, 1.77, 0), 0.125, 0.125, 8, False)  # headband
    m.box(B, (0, 1.62, 0.1), (0.14, 0.03, 0.04))                    # brow
    amphora(m, B, (0.0, 0.78, -0.36), (0.12, 1.0, -0.12), 1.0, 1.0)
    # sling strap across chest and shoulder
    prism(m, A, (-0.24, 1.35, 0.1), (0.22, 0.95, 0.12), 0.07, 0.03)
    # arms hold the amphora
    arm(m, B, (0.27, 1.32, 0), (0.22, 1.62, -0.3), (0.12, 0.02, 0.04))
    arm(m, B, (-0.27, 1.32, 0), (-0.14, 1.05, -0.32), (-0.1, 0.0, -0.02))
    # tool pouch/coil of rope at hip
    m.box(A, (-0.25, 0.7, 0.0), (0.08, 0.14, 0.14))
    for x in (-0.11, 0.11):
        tube(m, A, (x, 0.0, 0.0), (x, 0.1, 0.0), 0.07, 0.07, 6, False)  # sandals


@asset("athenian_merchant", "athens", "Athenian merchant: long robe, hat, coin purse, walking staff",
       BLUE, BRONZE, 0.5)
def athenian_merchant(m, A, B):
    # long robe
    tube(m, A, (0, 0.0, 0), (0, 1.42, 0), 0.38, 0.22, 10, True)
    m.box(A, (0, 1.25, 0), (0.52, 0.2, 0.28))
    tube(m, B, (0, 0.0, 0), (0, 0.06, 0), 0.385, 0.385, 10, False)   # hem trim
    belt(m, B, y=0.95)
    # himation over shoulder
    prism(m, B, (-0.26, 1.36, 0.14), (0.22, 0.7, 0.18), 0.13, 0.05)
    tube(m, B, (0, 1.4, 0), (0, 1.52, 0), 0.05, 0.05, 6)
    m.sphere(B, (0, 1.6, 0), 0.115, 4, 8)
    m.sphere(B, (0, 1.5, 0.06), 0.07, 2, 6)  # beard
    # petasos hat
    tube(m, A, (0, 1.69, 0), (0, 1.71, 0), 0.27, 0.27, 10)
    tube(m, A, (0, 1.7, 0), (0, 1.85, 0), 0.13, 0.08, 8)
    # coin purse on belt + coins hand
    m.sphere(B, (0.22, 0.85, 0.2), 0.09, 3, 7)
    tube(m, A, (0.22, 0.93, 0.2), (0.22, 0.97, 0.2), 0.04, 0.02, 5)
    arm(m, B, (0.27, 1.32, 0), (0.2, 1.0, 0.24), (0.05, 0, 0.07))
    # staff left
    arm(m, B, (-0.27, 1.32, 0), (-0.38, 1.05, 0.2), (-0.05, 0, 0.07))
    tube(m, B, (-0.38, 0.0, 0.2), (-0.38, 1.85, 0.2), 0.025, 0.02, 5)
    m.sphere(B, (-0.38, 1.88, 0.2), 0.05, 2, 6)
    # satchel on back
    m.box(A, (0, 0.8, -0.2), (0.34, 0.34, 0.12))


@asset("athenian_marine", "athens", "Athenian marine (epibates): linen cuirass, pilos helm, short sword, boarding hook",
       BLUE, BRONZE, 0.5)
def athenian_marine(m, A, B):
    figure(m, A, B, skirt=0.0)
    # pteruges strips
    for i in range(10):
        a = 2 * PI * i / 10
        c = (0.215 * math.sin(a), 0.7, 0.215 * math.cos(a))
        m.box(B, (c[0], 0.66, c[2]), (0.1, 0.3, 0.03), rot=(0, a, 0))
    tube(m, A, (0, 0.62, 0), (0, 1.42, 0), 0.215, 0.25, 8, False)
    belt(m, B, y=0.86)
    for x in (-0.11, 0.11):
        tube(m, A, (x, 0.0, 0.0), (x, 0.3, 0.0), 0.07, 0.075, 6, False)  # boots
    # pilos helmet
    tube(m, B, (0, 1.65, 0), (0, 1.85, 0), 0.14, 0.04, 8)
    m.sphere(B, (0, 1.64, 0), 0.13, 3, 8)
    # small shield strapped to left arm
    shield_round(m, A, B, (-0.34, 1.05, 0.14), 0.27)
    arm(m, B, (-0.27, 1.32, 0), (-0.3, 1.04, 0.1), (-0.05, 0, 0.06))
    # sword raised in right hand
    arm(m, B, (0.27, 1.32, 0), (0.38, 1.4, 0.3), (0.1, 0.0, 0.0))
    prism(m, B, (0.38, 1.4, 0.3), (0.42, 1.92, 0.45), 0.06, 0.02, 0.03, 0.015, up=(1, 0, 0))
    m.box(B, (0.38, 1.38, 0.3), (0.16, 0.03, 0.04))
    # grappling hook + rope coil at hip
    for i in range(8):
        a0, a1 = 2 * PI * i / 8, 2 * PI * (i + 1) / 8
        tube(m, A, (-0.3 + 0.1 * math.cos(a0), 0.66 + 0.1 * math.sin(a0), -0.02),
             (-0.3 + 0.1 * math.cos(a1), 0.66 + 0.1 * math.sin(a1), -0.02), 0.025, 0.025, 4, False)
    m.box(B, (0.27, 0.65, -0.1), (0.04, 0.24, 0.04))
    # shoulder cape tie
    m.box(A, (0, 1.0, -0.15), (0.4, 0.5, 0.04))


# ---- ARGO --------------------------------------------------------------------

@asset("argonaut_helmsman", "argo", "Argonaut helmsman at a steering oar; stands on a stern platform",
       TEAL, GOLDISH, 0.8)
def argonaut_helmsman(m, A, B):
    # stern platform (planks) and rail post
    m.box(B, (0, 0, 0), (1.0, 0.1, 1.3))
    m.box(A, (0, 0.1, 0), (0.9, 0.04, 1.2))
    tube(m, B, (0.55, 0.1, -0.35), (0.55, 1.1, -0.35), 0.05, 0.05, 6)
    # body (offset on the platform, y lifted by 0.14)
    n0 = len(m.tris.get(A, [])), len(m.tris.get(B, []))
    figure(m, A, B, skirt=0.45, skirt_r=0.29)
    belt(m, B)
    for k, c in enumerate((A, B)):
        for t in range(n0[k], len(m.tris[c])):
            tri = m.tris[c][t]
            m.tris[c][t] = tuple((v[0], v[1] + 0.14, v[2]) for v in tri)
    # headband and beard
    tube(m, A, (0, 1.78, 0), (0, 1.83, 0), 0.105, 0.105, 8, False)
    m.sphere(B, (0, 1.65, 0.07), 0.08, 2, 6)
    # steering oar: long loom from the hands down into the water behind
    grip = (0.34, 1.5, 0.22)
    tail = (0.7, 0.2, -1.5)
    tube(m, B, grip, tail, 0.035, 0.03, 6)
    prism(m, A, (0.66, 0.28, -1.38), (0.72, 0.1, -1.95), 0.24, 0.05, 0.28, 0.04, up=(0, 1, 0))
    tube(m, A, (0.5, 1.02, -0.36), (0.6, 1.14, -0.34), 0.04, 0.04, 6)   # lashing
    arm(m, B, (0.27, 1.46, 0), (0.34, 1.5, 0.22), (0.1, 0.05, 0.05))
    arm(m, B, (-0.27, 1.46, 0), (0.2, 1.22, 0.05), (-0.02, 0.05, 0.16))
    m.box(A, (0, 0.95, -0.16), (0.42, 0.7, 0.04))  # cloak


@asset("argonaut_sorcerer_medea", "argo", "Medea: robed sorceress with gold-orb staff and floating orb",
       TEAL, GOLDISH, 0.5)
def argonaut_sorcerer_medea(m, A, B):
    tube(m, A, (0, 0.0, 0), (0, 1.4, 0), 0.4, 0.2, 10, True)   # robe
    tube(m, B, (0, 0.0, 0), (0, 0.06, 0), 0.405, 0.405, 10, False)
    tube(m, B, (0, 0.95, 0), (0, 1.0, 0), 0.215, 0.215, 8, False)  # gold sash
    m.box(A, (0, 1.22, 0), (0.46, 0.2, 0.24))
    tube(m, B, (0, 1.38, 0), (0, 1.43, 0), 0.19, 0.19, 8, False)   # collar
    tube(m, B, (0, 1.42, 0), (0, 1.52, 0), 0.045, 0.045, 6)
    m.sphere(B, (0, 1.6, 0), 0.11, 4, 8)
    # veil / hood and diadem
    tube(m, A, (0, 1.55, -0.07), (0, 1.8, -0.07), 0.16, 0.1, 8)
    tube(m, A, (0, 0.8, -0.14), (0, 1.55, -0.1), 0.2, 0.15, 8, False)
    tube(m, B, (0, 1.64, 0), (0, 1.68, 0), 0.112, 0.112, 8, False)
    m.box(B, (0, 1.72, 0.12), (0.05, 0.08, 0.03))
    # right arm with staff, wide sleeve
    tube(m, A, (0.25, 1.32, 0), (0.42, 1.0, 0.25), 0.07, 0.13, 6, False)
    m.sphere(B, (0.42, 1.0, 0.27), 0.05, 2, 6)
    tube(m, B, (0.42, 0.0, 0.27), (0.42, 2.0, 0.27), 0.025, 0.022, 5)
    m.sphere(B, (0.42, 2.12, 0.27), 0.11, 3, 8)
    for sgn in (-1, 1):  # prongs cradling the orb
        tube(m, B, (0.42, 1.98, 0.27), (0.42 + 0.1 * sgn, 2.2, 0.27), 0.015, 0.012, 4, False)
    # left arm raised, floating orb
    tube(m, A, (-0.25, 1.32, 0), (-0.38, 1.3, 0.35), 0.07, 0.14, 6, False)
    m.sphere(B, (-0.38, 1.34, 0.38), 0.05, 2, 6)
    m.sphere(B, (-0.38, 1.6, 0.4), 0.09, 3, 8)
    # cape
    m.box(A, (0, 0.5, -0.2), (0.44, 0.95, 0.04), rot=(0.12, 0, 0))


@asset("argonaut_heracles_heavy", "argo", "Heracles: 2.4 m heavy with lion-skin cape and huge studded club",
       TEAL, TAWNY, 0.9)
def argonaut_heracles_heavy(m, A, B):
    figure(m, A, B, bulk=1.45, skirt=0.4, skirt_r=0.3)
    # thick limbs and chest
    m.box(B, (0, 1.1, 0.12), (0.6, 0.34, 0.1))          # chest
    for sgn in (-1, 1):
        m.sphere(B, (0.36 * sgn, 1.32, 0), 0.14, 3, 8)  # shoulders
        tube(m, B, (0.1 * sgn, 0.12, 0.02), (0.1 * sgn, 0.4, 0.02), 0.1, 0.1, 6, False)  # shin bands
    belt(m, B, bulk=1.45, y=0.9)
    tube(m, A, (0, 0.94, 0), (0, 0.98, 0), 0.34, 0.34, 8, False)
    # lion-skin cape: back sheet, shoulder drape, head and paws
    m.box(B, (0, 0.75, -0.2), (0.66, 0.7, 0.07), rot=(0.1, 0, 0))
    tube(m, B, (-0.36, 1.38, -0.02), (0.36, 1.38, -0.02), 0.14, 0.14, 8, False, 0.17, 0.17)
    m.sphere(B, (-0.3, 1.2, 0.2), 0.12, 3, 8)                                # lion head
    m.box(B, (-0.3, 1.14, 0.34), (0.12, 0.1, 0.14))                          # snout
    for x in (-0.38, -0.22):
        m.sphere(B, (x, 1.32, 0.18), 0.04, 2, 5)                             # ears
    m.sphere(A, (-0.3, 1.18, 0.42), 0.025, 2, 5)                             # nose
    for x in (-0.12, 0.12):
        m.sphere(B, (x, 1.12, 0.2), 0.05, 2, 6)                              # knotted paws
    # head: beard and headband
    m.sphere(B, (0, 1.52, 0.09), 0.1, 3, 7)
    tube(m, A, (0, 1.63, 0), (0, 1.68, 0), 0.112, 0.112, 8, False)
    # left arm rests on hip
    limb(m, B, (-0.4, 1.3, 0), (-0.3, 0.92, 0.1), (-0.12, 0, 0.0), 0.1, 0.075)
    m.sphere(B, (-0.3, 0.92, 0.1), 0.08, 2, 6)
    # right arm grips club
    limb(m, B, (0.4, 1.3, 0), (0.5, 1.0, 0.3), (0.12, 0, 0.1), 0.1, 0.075)
    m.sphere(B, (0.5, 1.0, 0.3), 0.09, 2, 6)
    # huge club leaning on the ground in front: thick end low, spikes
    c0, c1 = (0.78, 0.1, 0.75), (0.48, 1.45, 0.28)
    tube(m, B, c0, c1, 0.21, 0.055, 8)
    for i, t in enumerate((0.25, 0.4, 0.55)):
        for k in range(4):
            a = PI / 2 * k + i * 0.7
            cc = tuple(c0[j] + (c1[j] - c0[j]) * t for j in range(3))
            tube(m, A, cc, (cc[0] + 0.2 * math.cos(a), cc[1] + 0.02, cc[2] + 0.2 * math.sin(a)), 0.04, 0.0, 4, False)
    scale(m, 1.1, 1.38, 1.1)
