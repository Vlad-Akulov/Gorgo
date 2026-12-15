"""Monsters W2 F: sphinx, griffin, cetus sea beast. Neutral faction. Builders face +Z."""
import math

from packs.monsters_b import W, _ground, _bez, _jit, _lerp
from registry import asset

NEUTRAL = "neutral"


def _wing_feathers(w, A, B, root, tip, n, w0, chord, droop=0.0):
    """Row of flight feathers fanning from the arm line root->tip, trailing towards -Z."""
    for i in range(n):
        t = i / max(1, n - 1)
        a = _lerp(root, tip, 0.25 + 0.75 * t)
        L = chord * (1.0 - 0.35 * t) * (1 + 0.1 * _jit(i, 3))
        b = (a[0] + (tip[0] - root[0]) * 0.04, a[1] - droop - 0.15 * L, a[2] - L)
        w.obox(A if i % 2 == 0 else B, a, b, w0, 0.04, w0 * 0.55, 0.03, up=(1, 0, 0))


@asset("sphinx", NEUTRAL, "monster", (0.78, 0.66, 0.42), (0.18, 0.32, 0.62), 1.4)
def sphinx(m, A, B):
    w = W(m, sc=0.88)
    # seated lion: heavy haunches, sloping back, deep chest rising to an upright neck
    w.ell(A, (0, 0.85, -1.05), (0.9, 0.85, 1.05), rings=5, seg=10)
    w.ell(A, (0, 1.2, -0.2), (0.72, 0.8, 1.0), rot=(-0.3, 0, 0), rings=5, seg=10)
    w.ell(A, (0, 1.65, 0.6), (0.66, 0.85, 0.62), rot=(0.2, 0, 0), rings=5, seg=10)
    w.ell(A, (0, 1.2, 0.85), (0.5, 0.5, 0.4), rings=3, seg=8)  # belly/chest fill
    for s in (-1, 1):
        # folded hind legs: big thigh, rounded hind paw
        w.ell(A, (s * 0.8, 0.6, -0.9), (0.34, 0.6, 0.85), rings=4, seg=8)
        w.ell(A, (s * 0.78, 0.14, -0.15), (0.24, 0.16, 0.42), rings=3, seg=8)
        # forelegs: thick, slightly tapered, ending in rounded paws with toes
        w.limb(A, (s * 0.4, 1.55, 0.7), (s * 0.4, 0.3, 1.1), 0.27, 0.21, 7)
        w.ell(A, (s * 0.4, 0.2, 1.25), (0.28, 0.2, 0.42), rings=3, seg=8)
        w.ell(A, (s * 0.4, 0.5, 1.0), 0.26, rings=2, seg=6)  # wrist
        for k in (-1, 0, 1):
            w.ell(A, (s * 0.4 + k * 0.13, 0.1, 1.6), (0.1, 0.1, 0.13), rings=2, seg=6)
            w.cone(B, (s * 0.4 + k * 0.13, 0.06, 1.7), (s * 0.4 + k * 0.13, 0.03, 1.85), 0.035, 4)
    # folded wings along the flanks
    for s in (-1, 1):
        w.obox(A, (s * 0.7, 2.2, 0.35), (s * 0.95, 1.55, -1.5), 0.5, 0.16, 0.35, 0.12, up=(1, 0, 0))
        _wing_feathers(w, A, B, (s * 0.7, 2.2, 0.3), (s * 0.95, 1.9, -1.2), 5, 0.17, 1.0, 0.35)
    # tail curling round the haunch
    pts = [(0.6, 0.3, -1.9), (1.2, 0.2, -1.8), (1.45, 0.25, -1.1), (1.2, 0.2, -0.5)]
    w.chain(A, pts, 0.14, 0.1, seg=5)
    w.ell(B, (1.2, 0.3, -0.45), (0.15, 0.15, 0.2), rings=3, seg=6)
    # neck + broad collar
    w.limb(A, (0, 2.0, 0.7), (0, 2.8, 0.95), 0.32, 0.24, 8)
    w.ell(B, (0, 2.3, 0.95), (0.62, 0.16, 0.5), rings=2, seg=10)
    w.ell(A, (0, 2.3, 1.0), (0.45, 0.1, 0.4), rings=2, seg=8)
    # feminine head: oval face, soft chin, cheeks, small nose, full lips, kohl-lined eyes, brows
    w.ell(A, (0, 3.05, 1.05), (0.27, 0.34, 0.27), rings=4, seg=10)
    w.ell(A, (0, 2.83, 1.14), (0.18, 0.14, 0.15), rings=2, seg=8)  # chin
    for s in (-1, 1):
        w.ell(A, (s * 0.16, 2.97, 1.17), 0.11, rings=2, seg=6)  # cheek
        w.obox(B, (s * 0.05, 3.1, 1.3), (s * 0.2, 3.12, 1.27), 0.13, 0.04, 0.1, 0.03)  # eye + kohl
        w.obox(B, (s * 0.05, 3.2, 1.3), (s * 0.22, 3.23, 1.25), 0.13, 0.03, 0.08, 0.03)  # brow
    w.ell(A, (0, 3.0, 1.31), (0.04, 0.07, 0.05), rings=2, seg=5)  # nose
    w.ell(B, (0, 2.9, 1.27), (0.09, 0.03, 0.05), rings=2, seg=6)  # lips
    # nemes headcloth: dome over the skull, frontal band, long striped lappets, back tail
    w.ell(B, (0, 3.2, 0.9), (0.38, 0.36, 0.42), rings=4, seg=10)
    w.obox(A, (0, 3.3, 1.15), (0, 3.3, 1.3), 0.5, 0.1, 0.4, 0.1)  # forehead band
    w.obox(B, (0, 3.0, 0.62), (0, 2.05, 0.5), 0.8, 0.14, 0.6, 0.1)  # back lappet
    for s in (-1, 1):
        w.obox(B, (s * 0.34, 3.1, 1.0), (s * 0.42, 2.2, 1.3), 0.24, 0.26, 0.3, 0.2)
        for k in range(3):
            y = 2.9 - 0.25 * k
            w.obox(A, (s * (0.35 + 0.02 * k), y, 1.02 + 0.1 * k), (s * (0.37 + 0.02 * k), y - 0.06, 1.1 + 0.1 * k + 0.08), 0.26, 0.06, 0.28, 0.06)
    w.cone(B, (0, 3.5, 1.15), (0, 3.7, 1.35), 0.07, 5)  # uraeus
    w.ell(B, (0, 3.46, 1.1), (0.1, 0.08, 0.1), rings=2, seg=5)
    _ground(m)


@asset("griffin", NEUTRAL, "monster", (0.58, 0.40, 0.22), (0.92, 0.76, 0.18), 1.3)
def griffin(m, A, B):
    w = W(m, sc=0.88)
    # lion barrel and muscled hindquarters
    w.ell(A, (0, 1.1, -0.8), (0.52, 0.55, 0.8), rings=5, seg=10)
    w.ell(A, (0, 1.2, 0.0), (0.46, 0.5, 0.75), rings=5, seg=10)
    w.ell(A, (0, 0.9, -0.1), (0.4, 0.3, 0.6), rings=3, seg=8)  # belly tuck
    for s in (-1, 1):
        w.ell(A, (s * 0.42, 1.0, -0.95), (0.3, 0.55, 0.52), rot=(0.3, 0, 0), rings=4, seg=8)  # thigh
        w.limb(A, (s * 0.42, 0.75, -1.05), (s * 0.34, 0.4, -1.35), 0.2, 0.12, 6)  # hock back
        w.limb(A, (s * 0.34, 0.4, -1.35), (s * 0.32, 0.1, -0.95), 0.12, 0.1, 6)
        w.ell(A, (s * 0.32, 0.09, -0.8), (0.14, 0.09, 0.24), rings=2, seg=6)  # paw
        for k in (-1, 0, 1):
            w.cone(B, (s * 0.32 + k * 0.06, 0.07, -0.58), (s * 0.32 + k * 0.07, 0.02, -0.42), 0.03, 4)
    # eagle chest, feathered forelegs with talons
    w.ell(B, (0, 1.4, 0.55), (0.45, 0.55, 0.5), rot=(0.3, 0, 0), rings=4, seg=8)
    for s in (-1, 1):
        w.limb(B, (s * 0.24, 1.25, 0.6), (s * 0.24, 0.25, 0.85), 0.17, 0.1, 6)
        w.ell(B, (s * 0.24, 0.8, 0.68), (0.2, 0.25, 0.14), rings=2, seg=6)  # feather leggings
        w.ell(A, (s * 0.24, 0.12, 0.95), (0.16, 0.1, 0.2), rings=2, seg=6)  # foot
        for k in (-1, 0, 1):
            w.limb(A, (s * 0.24 + k * 0.08, 0.1, 1.1), (s * 0.24 + k * 0.09, 0.14, 1.32), 0.045, 0.03, 4)
            w.cone(B, (s * 0.24 + k * 0.09, 0.14, 1.3), (s * 0.24 + k * 0.1, 0.0, 1.5), 0.04, 4)  # talon
    # neck, feathered ruff, big eagle head
    w.limb(A, (0, 1.55, 0.5), (0, 2.35, 0.95), 0.3, 0.24, 8)
    for i in range(10):
        a = 2 * math.pi * i / 10
        c = (0.26 * math.cos(a), 2.05 + 0.04 * math.sin(a), 0.78 + 0.22 * math.sin(a))
        e = (0.5 * math.cos(a), 1.55, 0.7 + 0.5 * math.sin(a) - 0.05)
        w.obox(B if i % 2 else A, c, e, 0.17, 0.05, 0.12, 0.04, up=(0, 1, 0))
    w.ell(A, (0, 2.6, 1.0), (0.3, 0.3, 0.36), rings=4, seg=10)  # head
    w.ell(A, (0, 2.5, 1.2), (0.22, 0.2, 0.2), rings=3, seg=8)
    w.ell(B, (0, 2.6, 1.28), (0.17, 0.16, 0.3), rings=3, seg=8)  # beak base
    w.limb(B, (0, 2.55, 1.35), (0, 2.38, 1.82), 0.13, 0.04, 6)  # hooked upper beak
    w.cone(B, (0, 2.42, 1.75), (0, 2.18, 1.82), 0.06, 4)  # hook
    w.obox(B, (0, 2.42, 1.4), (0, 2.36, 1.65), 0.12, 0.05, 0.09, 0.04)  # lower beak
    for s in (-1, 1):
        w.ell(B, (s * 0.17, 2.7, 1.15), (0.06, 0.05, 0.07), rings=2, seg=5)  # eyes
        w.obox(A, (s * 0.1, 2.8, 1.2), (s * 0.24, 2.73, 1.1), 0.12, 0.05, 0.08, 0.04)  # brow
        w.cone(B, (s * 0.14, 2.85, 0.9), (s * 0.2, 3.3, 0.6), 0.07, 4)  # head crest
    # lion tail
    w.chain(A, [(0, 1.15, -1.5), (0, 1.3, -2.0), (0, 1.0, -2.4)], 0.09, 0.06, seg=5)
    w.ell(B, (0, 0.9, -2.5), (0.12, 0.12, 0.22), rings=3, seg=6)
    # wings half-spread
    for s in (-1, 1):
        root = (s * 0.35, 1.7, 0.1)
        elbow = (s * 1.3, 2.3, -0.2)
        tip = (s * 2.1, 2.2, -0.5)
        w.limb(B, root, elbow, 0.12, 0.09, 5)
        w.limb(B, elbow, tip, 0.09, 0.05, 5)
        w.obox(A, (s * 0.4, 1.8, 0.0), (s * 1.9, 2.2, -0.5), 0.5, 0.06, 0.3, 0.05, up=(0, 0, 1))
        for i in range(6):
            t = i / 5
            a = _lerp(root, tip, 0.15 + 0.85 * t)
            a = (a[0], a[1] + 0.35 * math.sin(math.pi * min(1, 0.15 + 0.85 * t)) * 0.4, a[2])
            L = 0.95 - 0.35 * t + 0.1 * _jit(i)
            b = (a[0] + s * 0.12, a[1] - 0.15, a[2] - L)
            w.obox(A if i % 2 else B, a, b, 0.2, 0.04, 0.11, 0.03, up=(1, 0, 0))
    _ground(m)


@asset("cetus_sea_beast", NEUTRAL, "monster", (0.16, 0.38, 0.42), (0.95, 0.78, 0.35), 5.5)
def cetus(m, A, B):
    w = W(m, sc=0.75)
    # long low body half sunk in the shallows
    w.ell(A, (0, 0.5, -0.5), (1.9, 0.5, 5.8), rings=4, seg=12)
    # three humps arching along the back (y rises then falls), z from tail to head
    humps = [(-4.2, 1.5, 1.6), (-1.6, 1.9, 1.9), (1.0, 1.6, 1.8)]
    for z, h, r in humps:
        w.ell(A, (0, h * 0.55, z), (r * 0.95, h * 0.9, 1.35), rings=4, seg=10)
        w.cone(B, (0, h * 1.35, z + 0.2), (0, h * 1.35 + 0.9, z - 0.7), 0.3, 4)  # dorsal spike
        for s in (-1, 1):
            w.cone(B, (s * 0.2, h * 1.2, z - 0.5), (s * 0.4, h * 1.2 + 0.5, z - 1.1), 0.18, 4)
    # tail tapering with fluke
    w.chain(A, [(0, 0.6, -5), (0, 0.9, -6.5), (0, 1.5, -7.5)], 1.0, 0.35, seg=8)
    for s in (-1, 1):
        w.obox(B, (0, 1.5, -7.4), (s * 1.9, 1.9, -8.6), 0.7, 0.14, 1.3, 0.1, up=(0, 1, 0))
    # swept pectoral fins at the shoulders
    for s in (-1, 1):
        w.obox(B, (s * 1.7, 1.0, 3.0), (s * 3.3, 0.35, 2.1), 1.0, 0.14, 0.4, 0.1, up=(0, 1, 0))
        w.obox(B, (s * 1.6, 1.2, -1.0), (s * 2.9, 0.4, -2.4), 0.8, 0.12, 0.3, 0.08, up=(0, 1, 0))
    # rising neck to head at the +Z end
    neck = [(0, 1.6, 3.0), (0, 2.6, 4.4), (0, 3.2, 5.4)]
    w.chain(A, neck, 1.3, 0.95, seg=9, ball=True)
    # head: huge upper jaw and lowered lower jaw
    w.ell(A, (0, 3.2, 5.9), (1.0, 0.8, 1.0), rings=4, seg=10)
    w.obox(A, (0, 3.35, 6.0), (0, 3.05, 8.1), 1.9, 0.8, 1.3, 0.5)  # upper jaw
    w.obox(A, (0, 2.3, 6.2), (0, 1.5, 8.0), 1.6, 0.4, 1.0, 0.3)   # lower jaw hanging
    for s in (-1, 1):
        for k in range(4):
            z = 6.6 + 0.45 * k
            w.cone(B, (s * (0.55 - 0.08 * k), 2.95, z), (s * (0.55 - 0.08 * k), 2.35, z + 0.05), 0.11, 4)  # upper fangs
            w.cone(B, (s * (0.5 - 0.07 * k), 1.85, z + 0.1), (s * (0.5 - 0.07 * k), 2.45, z + 0.1), 0.1, 4)  # lower teeth
        w.ell(B, (s * 0.95, 3.6, 6.1), (0.14, 0.17, 0.2), rings=3, seg=6)  # eyes
        w.cone(B, (s * 0.8, 3.8, 5.3), (s * 1.9, 4.3, 4.4), 0.2, 4)  # head frill
    w.cone(B, (0, 3.9, 5.5), (0, 4.9, 4.7), 0.3, 4)  # crest
    _ground(m)
