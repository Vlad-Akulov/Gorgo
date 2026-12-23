"""Monsters A: the heroic-tier roaming legends of the map."""
import math

from registry import *  # noqa: F401,F403
from registry import asset

NEUTRAL = "neutral"


# ---- helpers (builders face +Z, y up) ----------------------------------------

def _basis(d):
    l = math.sqrt(sum(x * x for x in d)) or 1.0
    d = tuple(x / l for x in d)
    up = (0, 1, 0) if abs(d[1]) < 0.9 else (1, 0, 0)
    u = (d[1] * up[2] - d[2] * up[1], d[2] * up[0] - d[0] * up[2], d[0] * up[1] - d[1] * up[0])
    ul = math.sqrt(sum(x * x for x in u))
    u = tuple(x / ul for x in u)
    v = (d[1] * u[2] - d[2] * u[1], d[2] * u[0] - d[0] * u[2], d[0] * u[1] - d[1] * u[0])
    return u, v


def limb(m, mat, a, b, r0, r1, seg=6, squash=1.0):
    """Tapered convex prism from point a (radius r0) to b (radius r1; 0 gives a point)."""
    d = tuple(b[i] - a[i] for i in range(3))
    u, v = _basis(d)
    ring = lambda p, r: [tuple(p[i] + r * (math.cos(2 * math.pi * k / seg) * u[i]
                                          + squash * math.sin(2 * math.pi * k / seg) * v[i]) for i in range(3))
                         for k in range(seg)]
    ra = ring(a, r0)
    tris = []
    if r1 <= 1e-6:
        for k in range(seg):
            j = (k + 1) % seg
            tris += [(ra[k], b, ra[j]), (a, ra[k], ra[j])]
    else:
        rb = ring(b, r1)
        for k in range(seg):
            j = (k + 1) % seg
            tris += [(ra[k], rb[k], ra[j]), (ra[j], rb[k], rb[j]), (a, ra[k], ra[j]), (b, rb[j], rb[k])]
    m._add(mat, tris, (0, 0, 0), (0, 0, 0))


def chain(m, mat, pts, radii, seg=6):
    for i in range(len(pts) - 1):
        limb(m, mat, pts[i], pts[i + 1], radii[i], radii[i + 1], seg)


def ell(m, mat, c, rx, ry, rz, rings=4, seg=8, rot=(0, 0, 0)):
    pts = []
    for i in range(rings + 1):
        phi = math.pi * i / rings
        pts.append([(rx * math.sin(phi) * math.cos(2 * math.pi * j / seg), ry * math.cos(phi),
                     rz * math.sin(phi) * math.sin(2 * math.pi * j / seg)) for j in range(seg)])
    tris = []
    for i in range(rings):
        for j in range(seg):
            k = (j + 1) % seg
            a, b, cc, d = pts[i][j], pts[i][k], pts[i + 1][k], pts[i + 1][j]
            if i > 0:
                tris.append((a, b, cc))
            if i < rings - 1:
                tris.append((a, cc, d))
    # Poles: top/bottom fans are triangles of ring i=0 / rings (degenerate otherwise); add them
    top, bot = (0, ry, 0), (0, -ry, 0)
    for j in range(seg):
        k = (j + 1) % seg
        tris.append((top, pts[1][k], pts[1][j]))
        tris.append((bot, pts[rings - 1][j], pts[rings - 1][k]))
    m._add(mat, tris, c, rot)


def ground(m):
    """Clamp tilted limb ends so nothing pokes under y=0."""
    for k, ts in m.tris.items():
        m.tris[k] = [tuple((v[0], max(v[1], 0.0), v[2]) for v in t) for t in ts]


def legs4(m, mat, xs, zs, top, r0, r1, hoof=None):
    for x in xs:
        for z in zs:
            limb(m, mat, (x, top, z), (x * 1.05, 0, z), r0, r1, 6)
            if hoof:
                limb(m, hoof, (x * 1.05, 0.12, z), (x * 1.05, 0, z + 0.02), r1 * 1.1, r1 * 1.1, 6)


# ---- Cretan Bull ---------------------------------------------------------------

@asset("cretan_bull", NEUTRAL, "Roaming legend: maddened Cretan Bull, charges in a straight line",
       (0.60, 0.40, 0.18), (1.0, 0.45, 0.08), 1.7, floating=False)
def cretan_bull(m, A, B):
    ell(m, A, (0, 1.9, -0.1), 0.9, 0.85, 1.55, 5, 10)            # barrel
    ell(m, A, (0, 2.25, 0.75), 0.85, 0.75, 0.75, 4, 8)            # shoulder hump (top ~3.0 m)
    ell(m, A, (0, 1.85, -1.2), 0.75, 0.7, 0.6, 4, 8)              # haunch
    for x in (-0.55, 0.55):
        limb(m, A, (x, 1.8, 0.95), (x * 1.05, 0.45, 1.0), 0.38, 0.22, 6)
        limb(m, A, (x * 1.05, 0.5, 1.0), (x * 1.05, 0.0, 1.05), 0.22, 0.27, 6)
        limb(m, A, (x, 1.7, -1.2), (x * 1.05, 0.6, -1.3), 0.4, 0.2, 6)
        limb(m, A, (x * 1.05, 0.6, -1.3), (x * 1.05, 0.0, -1.2), 0.2, 0.26, 6)
    limb(m, A, (0, 2.1, 1.3), (0, 2.3, 1.6), 0.7, 0.55, 8)       # neck
    limb(m, A, (0, 2.3, 1.55), (0, 1.8, 2.45), 0.55, 0.4, 8)      # head
    limb(m, A, (0, 1.85, 2.4), (0, 1.55, 2.95), 0.4, 0.3, 8)      # muzzle
    for s in (-1, 1):
        chain(m, B, [(s * 0.4, 2.4, 1.9), (s * 1.05, 2.55, 2.0), (s * 1.55, 3.25, 2.3), (s * 1.2, 3.6, 2.9)],
              [0.18, 0.15, 0.1, 0.0])                             # great horns
        ell(m, B, (s * 0.3, 2.15, 2.4), 0.1, 0.08, 0.1, 2, 5)     # glowing eyes
        ell(m, A, (s * 0.55, 2.35, 1.75), 0.1, 0.18, 0.28, 3, 5)  # ears
    for i in range(5):                                            # fire-ridge along spine
        z = 1.1 - i * 0.55
        limb(m, B, (0, 2.9 - 0.12 * i, z), (0, 3.4 - 0.18 * i, z - 0.2), 0.14, 0.0, 4)
    chain(m, A, [(0, 2.3, -1.7), (0, 1.6, -2.1), (0, 0.9, -2.0)], [0.12, 0.09, 0.07], 5)
    ell(m, B, (0, 0.8, -2.0), 0.14, 0.2, 0.14, 2, 5)              # smouldering tail tuft
    ell(m, B, (0, 1.5, 3.0), 0.12, 0.08, 0.08, 2, 5)              # snorting nostril glow
    ground(m)


# ---- Talos ---------------------------------------------------------------------

@asset("talos", NEUTRAL, "Roaming legend: bronze giant of Crete, ~9 m, glowing ankle bolt is the weak point",
       (0.70, 0.46, 0.20), (1.0, 0.55, 0.15), 2.2)
def talos(m, A, B):
    for s in (-1, 1):
        x = s * 1.1
        m.box(A, (x, 0, 0.35), (1.3, 0.55, 2.3))                  # foot
        limb(m, A, (x, 0.5, 0), (x, 3.5, 0), 0.75, 0.6, 8)        # shin
        ell(m, A, (x, 3.6, 0.05), 0.75, 0.6, 0.75, 3, 8)          # knee
        limb(m, A, (x, 3.6, 0), (x, 5.0, 0), 0.8, 0.95, 8)        # thigh
        m.box(A, (x, 1.2, 0.7), (0.9, 1.2, 0.18))                 # shin plate
        ell(m, A, (s * 2.6, 7.7, 0), 0.85, 0.7, 0.85, 3, 8)       # pauldron
        limb(m, A, (s * 2.6, 7.6, 0), (s * 2.9, 5.2, 0.2), 0.62, 0.55, 8)   # upper arm
        limb(m, A, (s * 2.9, 5.2, 0.2), (s * 2.9, 3.4, 0.9), 0.55, 0.5, 8)   # forearm
        ell(m, A, (s * 2.9, 3.0, 1.0), 0.6, 0.55, 0.6, 3, 8)      # fist
        for k in range(3):                                        # rivets on shin plate
            m.box(A, (x + (k - 1) * 0.28, 2.2 - 0.0, 0.82), (0.12, 0.12, 0.1))
            m.box(A, (x + (k - 1) * 0.28, 0.6, 0.82), (0.12, 0.12, 0.1))
    ell(m, B, (1.1, 0.95, 0.72), 0.32, 0.32, 0.22, 3, 8)          # glowing ankle bolt
    m.box(A, (0, 4.6, 0), (3.5, 1.1, 2.0))                        # pelvis
    m.box(A, (0, 5.5, 0), (3.2, 1.3, 1.9))                        # waist
    limb(m, A, (0, 6.0, 0), (0, 7.9, 0), 2.0, 2.4, 8, 0.65)       # chest
    for yy in (6.4, 7.0, 7.6):                                    # plate seams
        m.box(A, (0, yy, 1.45), (3.6, 0.12, 0.18))
    for xx in range(-3, 4):
        for yy in (6.4, 7.0, 7.6):
            if xx % 2 == 0:
                m.box(A, (xx * 0.5, yy + 0.2, 1.52), (0.14, 0.14, 0.1))
    limb(m, A, (0, 7.9, 0), (0, 8.3, 0.1), 0.6, 0.55, 8)          # neck
    ell(m, A, (0, 8.55, 0.1), 0.7, 0.55, 0.7, 3, 8)               # head (top ~9.1)
    m.box(A, (0, 8.9, 0.1), (0.14, 0.4, 1.0))                     # helm crest
    m.box(A, (0, 8.4, 0.62), (0.7, 0.12, 0.12))                   # brow
    for s in (-1, 1):
        ell(m, A, (s * 0.2, 8.4, 0.68), 0.12, 0.06, 0.05, 2, 5)


# ---- Nemean Lion ---------------------------------------------------------------

@asset("nemean_lion", NEUTRAL, "Roaming legend: invulnerable-hide lion of Nemea with huge mane",
       (0.78, 0.60, 0.30), (0.40, 0.22, 0.10), 1.2)
def nemean_lion(m, A, B):
    ell(m, A, (0, 1.05, -0.15), 0.5, 0.52, 1.0, 4, 10)            # body
    ell(m, A, (0, 1.0, -0.8), 0.45, 0.48, 0.5, 4, 8)              # hips
    for z in (0.45, -0.85):
        for s in (-1, 1):
            x = s * 0.33
            limb(m, A, (x, 0.9, z), (x, 0.3, z + 0.05), 0.24, 0.14, 6)
            limb(m, A, (x, 0.3, z + 0.05), (x, 0.0, z + 0.1), 0.14, 0.13, 6)
            m.box(A, (x, 0, z + 0.25), (0.2, 0.1, 0.3))           # paw
    ell(m, B, (0, 1.45, 0.7), 0.56, 0.62, 0.4, 4, 10)             # great mane, behind the face
    ell(m, B, (0, 1.05, 0.55), 0.46, 0.42, 0.45, 3, 8)            # mane under-chest
    for i in range(11):                                           # shaggy locks round the face
        a = 2 * math.pi * i / 11 + 0.2
        c, sn = math.cos(a), math.sin(a)
        limb(m, B, (c * 0.42, 1.45 + sn * 0.46, 0.85), (c * 0.82, 1.45 + sn * 0.86, 0.68), 0.17, 0.0, 4)
    ell(m, A, (0, 1.45, 1.15), 0.38, 0.38, 0.34, 4, 10)           # head, well clear of the mane
    ell(m, A, (0, 1.6, 1.34), 0.3, 0.1, 0.16, 2, 8)               # heavy brow
    limb(m, A, (0, 1.42, 1.35), (0, 1.36, 1.74), 0.21, 0.16, 6, 0.8)   # muzzle
    ell(m, B, (0, 1.45, 1.76), 0.09, 0.06, 0.05, 2, 6)            # nose
    limb(m, A, (0, 1.22, 1.3), (0, 1.02, 1.66), 0.15, 0.1, 6, 0.8)     # dropped jaw: it roars
    for s in (-1, 1):
        limb(m, A, (s * 0.26, 1.74, 1.1), (s * 0.34, 1.98, 1.06), 0.13, 0.0, 4)   # ears
        ell(m, B, (s * 0.15, 1.52, 1.46), 0.065, 0.045, 0.05, 2, 6)                # eyes
        limb(m, B, (s * 0.09, 1.28, 1.68), (s * 0.09, 1.14, 1.7), 0.035, 0.0, 4)  # fangs
    chain(m, A, [(0, 1.3, -1.2), (0, 1.1, -1.7), (0, 1.35, -2.1)], [0.1, 0.08, 0.07], 5)
    ell(m, B, (0, 1.4, -2.15), 0.14, 0.16, 0.2, 2, 6)             # tail tuft
    ground(m)


# ---- Lernaean Hydra (small) ------------------------------------------------------

@asset("lernaean_hydra_small", NEUTRAL, "Roaming legend: five-headed swamp hydra on a slime mound",
       (0.25, 0.45, 0.22), (0.85, 0.95, 0.20), 1.9)
def lernaean_hydra_small(m, A, B):
    hydra_body(m, A, B, 5)


# the same beast with heads cut off, shown as it loses health (client: Models.hydra_model)
for _heads in (4, 3, 2, 1):
    asset(f"lernaean_hydra_{_heads}", NEUTRAL, f"The Hydra with {_heads} of its heads left",
          (0.25, 0.45, 0.22), (0.85, 0.95, 0.20), 1.9)(lambda m, A, B, n=_heads: hydra_body(m, A, B, n))


def hydra_body(m, A, B, heads):
    limb(m, A, (0, 0, 0), (0, 0.9, 0), 1.8, 1.1, 10)              # mound
    ell(m, A, (0, 0.9, 0), 1.1, 0.35, 1.1, 3, 10)
    for i in range(5):
        a = 2 * math.pi * i / 5 + 0.3
        c, s = math.cos(a), math.sin(a)
        h = 2.9 if i == 0 else 2.2 + 0.2 * (i % 3)
        lean = 0.35 + 0.2 * (i % 2)
        pts = [(c * 0.4, 1.0, s * 0.4), (c * (0.7 + lean * .3), 1.7, s * (0.7 + lean * .3)),
               (c * (1.0 + lean), h - 0.5, s * (1.0 + lean)), (c * (1.15 + lean), h, s * (1.15 + lean))]
        if i > 0 and i <= 5 - heads:  # cut: the neck ends short, in a raw glowing stump
            chain(m, A, pts[:3], [0.32, 0.26, 0.24], 6)
            ell(m, B, pts[2], 0.27, 0.16, 0.27, 3, 6)
            continue
        chain(m, A, pts, [0.32, 0.26, 0.2, 0.2], 6)
        # head: wedge pointing outward and slightly down
        hp = pts[-1]
        out = (c, -0.25, s)
        tip = tuple(hp[k] + out[k] * 0.55 for k in range(3))
        ell(m, A, hp, 0.26, 0.2, 0.26, 3, 6)
        limb(m, A, hp, tip, 0.22, 0.12, 6, 0.8)
        ex = (-s, 0, c)
        for sg in (-1, 1):
            ell(m, B, (hp[0] + c * 0.18 + sg * ex[0] * 0.14, hp[1] + 0.12, hp[2] + s * 0.18 + sg * ex[2] * 0.14),
                0.06, 0.06, 0.06, 2, 4)
        limb(m, B, tip, tuple(tip[k] + out[k] * 0.3 for k in range(3)), 0.04, 0.0, 4)   # venom fang
    for i in range(6):                                            # glowing spines on the mound
        a = 2 * math.pi * i / 6 + 0.1
        limb(m, B, (math.cos(a) * 1.4, 0.4, math.sin(a) * 1.4), (math.cos(a) * 1.6, 1.0, math.sin(a) * 1.6), 0.12, 0.0, 4)


# ---- Chimera (young) -------------------------------------------------------------

@asset("chimera_young", NEUTRAL, "Roaming legend: young Chimera - lion body, goat head on the back, snake tail",
       (0.72, 0.52, 0.24), (0.75, 0.90, 0.30), 1.1)
def chimera_young(m, A, B):
    ell(m, A, (0, 1.0, 0), 0.48, 0.5, 0.95, 4, 10)
    ell(m, A, (0, 0.95, -0.7), 0.42, 0.45, 0.45, 3, 8)
    for z in (0.5, -0.75):
        for s in (-1, 1):
            x = s * 0.32
            limb(m, A, (x, 0.85, z), (x, 0.25, z + 0.05), 0.22, 0.13, 6)
            limb(m, A, (x, 0.25, z + 0.05), (x, 0.0, z + 0.1), 0.13, 0.12, 6)
            m.box(A, (x, 0, z + 0.2), (0.2, 0.1, 0.28))
    ell(m, A, (0, 1.2, 1.1), 0.3, 0.3, 0.3, 3, 8)                 # lion head
    limb(m, A, (0, 1.15, 1.25), (0, 1.1, 1.55), 0.2, 0.15, 6, 0.8)
    for s in (-1, 1):
        ell(m, B, (s * 0.1, 1.28, 1.38), 0.04, 0.04, 0.04, 2, 4)
        limb(m, A, (s * 0.2, 1.42, 1.0), (s * 0.24, 1.6, 0.98), 0.09, 0.0, 4)
    # goat head on a neck rising from the back
    limb(m, A, (0, 1.35, 0.2), (0, 1.95, 0.35), 0.22, 0.16, 6)
    ell(m, A, (0, 2.05, 0.4), 0.2, 0.22, 0.26, 3, 8)
    limb(m, A, (0, 2.0, 0.5), (0, 1.9, 0.78), 0.14, 0.1, 6, 0.8)
    limb(m, A, (0, 1.82, 0.72), (0, 1.55, 0.7), 0.05, 0.0, 4)     # beard
    for s in (-1, 1):
        chain(m, B, [(s * 0.1, 2.2, 0.3), (s * 0.28, 2.5, 0.15), (s * 0.3, 2.75, -0.1)], [0.07, 0.05, 0.0], 5)
        ell(m, B, (s * 0.14, 2.1, 0.62), 0.04, 0.04, 0.04, 2, 4)
    # snake tail
    pts = [(0, 1.1, -1.1), (0, 1.0, -1.6), (0.2, 1.4, -1.9), (0, 1.9, -1.8), (-0.2, 2.2, -1.5)]
    chain(m, A, pts, [0.14, 0.12, 0.1, 0.09, 0.08], 5)
    ell(m, A, (-0.2, 2.3, -1.4), 0.12, 0.1, 0.16, 3, 6)
    limb(m, B, (-0.2, 2.28, -1.25), (-0.2, 2.25, -1.05), 0.03, 0.0, 4)
    for s in (-1, 1):
        ell(m, B, (-0.2 + s * 0.07, 2.36, -1.34), 0.03, 0.03, 0.03, 2, 4)
    ground(m)


# ---- Cyclops wanderer ------------------------------------------------------------

@asset("cyclops_wanderer", NEUTRAL, "Roaming legend: one-eyed giant with a tree-trunk club",
       (0.62, 0.48, 0.38), (0.95, 0.85, 0.30), 1.2)
def cyclops_wanderer(m, A, B):
    for s in (-1, 1):
        x = s * 0.45
        limb(m, A, (x, 1.6, 0), (x, 0.2, 0.05), 0.4, 0.28, 7)
        m.box(A, (x, 0, 0.12), (0.5, 0.25, 0.85))                 # foot
        limb(m, A, (s * 1.0, 3.5, 0), (s * 1.05, 2.3, 0.1), 0.3, 0.26, 6)  # arms
    ell(m, A, (0, 1.9, 0), 0.8, 0.4, 0.5, 3, 8)                   # hips
    limb(m, A, (0, 2.0, 0), (0, 3.6, 0), 0.75, 1.05, 8, 0.7)      # torso
    ell(m, A, (0, 2.8, 0.2), 0.85, 0.75, 0.55, 3, 8)              # belly/chest
    m.box(B, (0, 1.4, 0), (1.1, 0.7, 0.8))                        # loincloth
    for s in (-1, 1):
        ell(m, A, (s * 1.05, 3.55, 0), 0.38, 0.35, 0.38, 3, 7)    # shoulders
    ell(m, A, (-1.05, 2.2, 0.15), 0.28, 0.26, 0.28, 3, 6)         # left hand
    # right arm raised to hold the club on the shoulder
    limb(m, A, (1.05, 3.5, 0), (1.35, 2.7, 0.5), 0.3, 0.25, 6)
    limb(m, A, (1.35, 2.7, 0.5), (1.1, 3.4, 0.9), 0.25, 0.22, 6)
    ell(m, A, (1.1, 3.5, 0.95), 0.3, 0.28, 0.3, 3, 6)
    chain(m, B, [(1.15, 2.8, 0.7), (1.1, 3.7, 1.3), (1.0, 4.4, 1.9), (0.9, 4.8, 2.3)], [0.2, 0.28, 0.4, 0.5], 7)
    limb(m, B, (0.9, 4.8, 2.3), (0.88, 5.0, 2.4), 0.5, 0.35, 7)   # club head is the highest point
    limb(m, A, (0, 3.6, 0), (0, 3.9, 0.1), 0.45, 0.4, 7)          # neck
    ell(m, A, (0, 4.15, 0.15), 0.55, 0.5, 0.52, 3, 8)             # head
    ell(m, B, (0, 4.2, 0.62), 0.24, 0.24, 0.12, 3, 8)             # the one eye
    m.box(A, (0, 4.5, 0.55), (0.7, 0.12, 0.2))                    # brow
    ell(m, A, (0, 3.95, 0.62), 0.22, 0.14, 0.14, 2, 6)            # nose
    m.box(A, (0, 3.75, 0.5), (0.45, 0.1, 0.18))                   # jaw


# ---- Erymanthian Boar ------------------------------------------------------------

@asset("giant_boar_erymanthian", NEUTRAL, "Roaming legend: Erymanthian Boar, bristled and tusked, charges",
       (0.35, 0.24, 0.16), (0.92, 0.88, 0.75), 0.95)
def giant_boar_erymanthian(m, A, B):
    ell(m, A, (0, 0.9, -0.05), 0.62, 0.6, 1.0, 4, 10)             # body
    ell(m, A, (0, 1.05, 0.5), 0.6, 0.6, 0.55, 3, 8)               # heavy shoulder (top ~1.65)
    for z in (0.55, -0.6):
        for s in (-1, 1):
            x = s * 0.38
            limb(m, A, (x, 0.7, z), (x, 0.0, z + 0.04), 0.2, 0.12, 6)
    limb(m, A, (0, 1.0, 0.95), (0, 0.85, 1.35), 0.45, 0.42, 8)    # head
    limb(m, A, (0, 0.85, 1.3), (0, 0.55, 1.95), 0.42, 0.22, 8)    # snout
    m.box(A, (0, 0.38, 1.9), (0.4, 0.3, 0.12))                    # snout disc
    for s in (-1, 1):
        chain(m, B, [(s * 0.22, 0.6, 1.6), (s * 0.4, 0.45, 1.8), (s * 0.5, 0.75, 1.95), (s * 0.45, 1.05, 1.9)],
              [0.07, 0.06, 0.05, 0.0], 5)                         # tusks
        limb(m, A, (s * 0.3, 1.45, 0.95), (s * 0.45, 1.7, 0.85), 0.14, 0.0, 4)   # ears
        ell(m, B, (s * 0.2, 1.0, 1.6), 0.04, 0.04, 0.04, 2, 4)
    for i in range(7):                                            # bristle ridge
        z = 1.0 - i * 0.28
        limb(m, B, (0, 1.4 - 0.08 * max(0, i - 2), z), (0, 1.9 - 0.1 * max(0, i - 2), z - 0.15), 0.1, 0.0, 4)
    chain(m, A, [(0, 1.0, -1.0), (0, 1.1, -1.25)], [0.06, 0.04], 4)
    ground(m)