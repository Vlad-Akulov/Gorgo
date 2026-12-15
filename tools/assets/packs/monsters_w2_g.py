"""Monsters W2 G: Spartoi, shade of Hades, skeleton hoplite, Keres. Neutral faction.

Builders face +Z. Reuses the W drawing helper from monsters_b.
"""
import math

from packs.monsters_b import W, _ground, _jit, _lerp, _norm, _sub
from registry import asset

NEUTRAL = "neutral"


def _ragged_cone(w, mat, y0, y1, r0, r1, n, seed, depth, front=0.0):
    """Cloak shell: n-sided frustum whose hem has alternating long/short ragged tips."""
    top = [(r1 * math.cos(2 * math.pi * i / n), y1, r1 * math.sin(2 * math.pi * i / n) + front) for i in range(n)]
    tris = []
    for i in range(n):
        j = (i + 1) % n
        a0 = 2 * math.pi * i / n
        a1 = 2 * math.pi * (i + 0.5) / n
        a2 = 2 * math.pi * j / n
        d = depth * (0.5 + 0.5 * _jit(i, seed))
        p0 = (r0 * math.cos(a0), y0 + (d if i % 2 else 0.0), r0 * math.sin(a0))
        p1 = (r0 * 0.96 * math.cos(a1), y0 + depth * 0.9 + 0.1 * _jit(i, seed + 1), r0 * 0.96 * math.sin(a1))
        p2 = (r0 * math.cos(a2), y0 + (d if i % 2 == 0 else 0.0) if False else y0 + (depth * (0.5 + 0.5 * _jit(j, seed)) if j % 2 else 0.0), r0 * math.sin(a2))
        tris.append((p0, top[i], p1))
        tris.append((p1, top[i], top[j]))
        tris.append((p1, top[j], p2))
    w.put(mat, tris)


def _panel(w, mat, a, b, c, t=0.02):
    """Thin triangular prism (wing membrane)."""
    lo = [(p[0], p[1] - t, p[2]) for p in (a, b, c)]
    hi = [(p[0], p[1] + t, p[2]) for p in (a, b, c)]
    tris = [(hi[0], hi[1], hi[2]), (lo[0], lo[2], lo[1])]
    for i in range(3):
        j = (i + 1) % 3
        tris += [(lo[i], lo[j], hi[j]), (lo[i], hi[j], hi[i])]
    w.put(mat, tris)


# ---- Spartoi -------------------------------------------------------------------

@asset("spartoi_warrior", NEUTRAL, "Sown-tooth warrior half risen from the earth with spear and shield",
       (0.45, 0.33, 0.22), (0.88, 0.85, 0.74), 0.7)
def spartoi_warrior(m, A, B):
    w = W(m)
    # earth mound
    w.limb(A, (0, 0, 0), (0, 0.5, 0), 0.62, 0.3, 7)
    for i in range(4):
        a = i * 1.7 + 0.4
        w.ell(A, (0.55 * math.cos(a), 0.08, 0.55 * math.sin(a)), (0.2, 0.14, 0.18), rings=2, seg=5)
    # torso in bronze-earth armour, leaning out of the ground
    w.limb(A, (0, 0.4, 0.0), (0, 1.1, 0.12), 0.22, 0.3, 7)
    w.obox(B, (0, 0.95, 0.3), (0, 1.15, 0.3), 0.16, 0.04)  # pale chest plate
    w.limb(B, (0, 1.05, 0.12), (0, 1.2, 0.12), 0.32, 0.3, 7, caps=False)  # pale collar
    w.ell(A, (0, 1.22, 0.14), (0.4, 0.14, 0.2), rings=2, seg=7)  # shoulders
    # head with crested helm, pale bone face
    w.ell(B, (0, 1.42, 0.2), (0.14, 0.15, 0.15), rings=3, seg=6)
    w.ell(A, (0, 1.5, 0.19), (0.17, 0.12, 0.17), rings=2, seg=6)
    w.obox(A, (0, 1.58, 0.24), (0, 1.66, -0.1), 0.05, 0.1)  # crest
    w.obox(A, (0, 1.42, 0.35), (0, 1.55, 0.35), 0.04, 0.03)  # nasal guard
    # shield arm (left), round shield facing forward
    w.limb(B, (-0.34, 1.2, 0.14), (-0.5, 0.85, 0.32), 0.07, 0.06, 5)
    w.limb(B, (-0.5, 1.0, 0.45), (-0.5, 1.0, 0.52), 0.34, 0.34, 8)
    w.limb(A, (-0.5, 1.0, 0.52), (-0.5, 1.0, 0.6), 0.27, 0.12, 8)
    # spear arm (right) raised, spear tip high
    w.limb(B, (0.34, 1.2, 0.14), (0.52, 1.0, 0.36), 0.07, 0.06, 5)
    w.limb(A, (0.5, 0.55, 0.3), (0.5, 1.62, 0.4), 0.025, 0.025, 4)
    w.cone(B, (0.5, 1.6, 0.4), (0.5, 1.92, 0.4), 0.06, 4)
    # a free pale hand clawing out of the soil
    w.chain(B, [(0.45, 0.0, -0.3), (0.5, 0.3, -0.36), (0.55, 0.42, -0.4)], 0.05, 0.04, 4)
    _ground(m)


# ---- Shade of Hades ------------------------------------------------------------

@asset("shade_of_hades", NEUTRAL, "Hooded wraith in a ragged cloak with glowing eyes, drifting just above the dead earth",
       (0.16, 0.17, 0.24), (0.55, 0.95, 1.0), 0.75)
def shade_of_hades(m, A, B):
    w = W(m)
    _ragged_cone(w, A, 0.0, 1.55, 0.72, 0.28, 10, 3, 0.35)
    _ragged_cone(w, A, 0.05, 1.7, 0.6, 0.24, 8, 9, 0.5, front=0.02)  # inner layer
    # hood
    w.ell(A, (0, 1.88, -0.02), (0.3, 0.34, 0.32), rings=3, seg=8)
    w.cone(A, (0, 2.0, -0.18), (0, 2.2, -0.42), 0.15, 5)  # pointed hood tip
    w.ell(A, (0, 1.65, 0.0), (0.34, 0.12, 0.3), rings=2, seg=8)  # shoulders
    # dark hollow face and glowing eyes
    w.ell(B, (-0.09, 1.88, 0.27), (0.05, 0.03, 0.03), rings=2, seg=5)
    w.ell(B, (0.09, 1.88, 0.27), (0.05, 0.03, 0.03), rings=2, seg=5)
    # reaching sleeves with skeletal fingers
    for s in (-1, 1):
        pts = [(s * 0.3, 1.6, 0.05), (s * 0.45, 1.35, 0.4), (s * 0.4, 1.3, 0.8)]
        w.chain(A, pts, 0.14, 0.09, 5)
        for k in (-1, 0, 1):
            w.cone(B, (s * 0.4 + k * 0.05, 1.3, 0.8), (s * 0.4 + k * 0.08, 1.2, 1.0), 0.025, 3)
    # lantern-like soul glow at chest
    w.ell(B, (0, 1.3, 0.3), (0.1, 0.1, 0.1), rings=2, seg=6)
    _ground(m)


# ---- Skeleton hoplite ----------------------------------------------------------

@asset("skeleton_hoplite", NEUTRAL, "Undead bone warrior in a bronze Corinthian helmet with round shield and spear",
       (0.86, 0.83, 0.72), (0.72, 0.5, 0.2), 0.6)
def skeleton_hoplite(m, A, B):
    w = W(m)
    # legs and feet
    for s in (-1, 1):
        w.chain(A, [(s * 0.13, 0.0, 0.08), (s * 0.13, 0.45, 0.02), (s * 0.12, 0.9, 0.0)], 0.045, 0.05, 4)
        w.obox(A, (s * 0.13, 0.03, 0.0), (s * 0.13, 0.03, 0.2), 0.08, 0.06)
    # pelvis, spine, ribcage
    w.obox(A, (0, 0.92, 0), (0, 0.98, 0), 0.3, 0.14, 0.26, 0.14)
    w.limb(A, (0, 0.95, 0), (0, 1.35, 0.03), 0.04, 0.04, 4)
    for k in range(3):
        y = 1.05 + 0.12 * k
        w.ell(A, (0, y, 0.03), (0.17 - 0.01 * k, 0.025, 0.11), rings=2, seg=6)
    w.obox(A, (0, 1.38, 0.0), (0, 1.38, 0.0), 0.44, 0.14, 0.44, 0.14)  # shoulder girdle
    # skull
    w.ell(A, (0, 1.58, 0.04), (0.11, 0.12, 0.12), rings=3, seg=6)
    w.obox(A, (0, 1.47, 0.08), (0, 1.47, 0.14), 0.08, 0.05)  # jaw
    # bronze helmet with crest and eye slit glow
    w.ell(B, (0, 1.64, 0.02), (0.15, 0.14, 0.16), rings=3, seg=7)
    w.obox(B, (-0.13, 1.5, 0.05), (-0.13, 1.64, 0.05), 0.03, 0.12)
    w.obox(B, (0.13, 1.5, 0.05), (0.13, 1.64, 0.05), 0.03, 0.12)
    w.obox(B, (0, 1.76, 0.1), (0, 1.84, -0.2), 0.04, 0.12)  # crest
    # shield arm
    w.chain(A, [(-0.24, 1.35, 0), (-0.32, 1.12, 0.12), (-0.32, 1.1, 0.3)], 0.03, 0.03, 4)
    w.limb(B, (-0.38, 1.12, 0.3), (-0.38, 1.12, 0.38), 0.33, 0.33, 9)
    w.limb(A, (-0.38, 1.12, 0.38), (-0.38, 1.12, 0.45), 0.2, 0.06, 8)
    # spear arm
    w.chain(A, [(0.24, 1.35, 0), (0.34, 1.2, 0.1), (0.34, 1.2, 0.3)], 0.03, 0.03, 4)
    w.limb(A, (0.34, 0.1, 0.25), (0.34, 1.65, 0.3), 0.022, 0.022, 4)
    w.cone(B, (0.34, 1.65, 0.3), (0.34, 1.92, 0.3), 0.05, 4)
    # bronze belt
    w.limb(B, (0, 0.96, 0), (0, 1.02, 0), 0.16, 0.16, 6, caps=False)
    _ground(m)


# ---- Keres ---------------------------------------------------------------------

@asset("keres_death_spirit", NEUTRAL, "Hunched winged blood-drinking death spirit with long claws",
       (0.30, 0.10, 0.14), (0.85, 0.12, 0.10), 1.0)
def keres_death_spirit(m, A, B):
    w = W(m)
    # legs, digitigrade, planted
    for s in (-1, 1):
        w.chain(A, [(s * 0.18, 0.0, 0.2), (s * 0.2, 0.3, -0.05), (s * 0.18, 0.6, 0.1), (s * 0.17, 0.85, -0.1)], 0.04, 0.1, 5)
        for k in (-1, 0, 1):
            w.cone(B, (s * 0.18 + k * 0.04, 0.03, 0.22), (s * 0.18 + k * 0.07, 0.0, 0.42), 0.02, 3)
    # hunched torso, tilted forward
    w.limb(A, (0, 0.85, -0.12), (0, 1.35, 0.15), 0.26, 0.3, 7)
    w.ell(A, (0, 1.4, 0.15), (0.33, 0.22, 0.25), rings=3, seg=7)  # shoulders / hump
    w.ell(A, (0, 1.55, -0.2), (0.2, 0.25, 0.2), rings=2, seg=6)  # hump
    # head slung low
    w.ell(A, (0, 1.38, 0.5), (0.15, 0.16, 0.17), rings=3, seg=7)
    w.obox(A, (0, 1.3, 0.55), (0, 1.22, 0.72), 0.12, 0.07, 0.08, 0.04)  # jaw
    for s in (-1, 1):
        w.ell(B, (s * 0.07, 1.42, 0.62), (0.04, 0.025, 0.03), rings=2, seg=5)  # eyes
        w.cone(B, (s * 0.05, 1.27, 0.7), (s * 0.05, 1.12, 0.7), 0.02, 3)  # fangs
        w.cone(A, (s * 0.1, 1.5, 0.45), (s * 0.2, 1.72, 0.3), 0.05, 4)  # ear horns
    # long arms with claws trailing forward
    for s in (-1, 1):
        w.chain(A, [(s * 0.36, 1.4, 0.15), (s * 0.5, 1.05, 0.5), (s * 0.42, 0.75, 0.85)], 0.09, 0.05, 5)
        for k in (-1, 0, 1):
            w.cone(B, (s * 0.42 + k * 0.04, 0.75, 0.85), (s * 0.42 + k * 0.05, 0.5, 1.0), 0.025, 3)
    # bat-like wings: spars with membrane fingers
    for s in (-1, 1):
        sh = (s * 0.25, 1.55, -0.2)
        el = (s * 0.9, 1.95, -0.4)
        wr = (s * 1.55, 1.7, -0.5)
        w.chain(A, [sh, el, wr], 0.07, 0.04, 5)
        tips = [(s * 1.95, 0.7, -0.55), (s * 1.5, 0.45, -0.5), (s * 0.95, 0.5, -0.4)]
        root = (s * 0.2, 1.0, -0.2)
        for t in tips:
            w.limb(B, wr, t, 0.025, 0.01, 3, caps=False)
        for i, t in enumerate(tips):
            nxt = tips[i + 1] if i + 1 < len(tips) else root
            _panel(w, A, wr, t, nxt)
        _panel(w, A, sh, wr, root)
    # tail
    w.chain(A, [(0, 0.9, -0.2), (0, 0.6, -0.6), (0, 0.25, -0.9)], 0.07, 0.02, 4)
    _ground(m)
