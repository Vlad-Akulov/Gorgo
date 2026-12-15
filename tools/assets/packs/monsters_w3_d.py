"""Monsters W3 D: Pan, maenad, lycaon, onocentaur, bonnacon, pegasus. Neutral faction.

All builders face +Z. Reuses the local-frame drawing helper W from monsters_b.
"""
import math

from packs.monsters_b import W, _ground, _norm, _sub, _add3, _mul, _bez, _jit
from registry import asset

NEUTRAL = "neutral"


def _fit(m, height):
    """Ground the mesh, then scale uniformly so its height equals `height`."""
    _ground(m)
    k = height / m.bounds()[1][1]
    for key, ts in m.tris.items():
        m.tris[key] = [tuple((v[0] * k, v[1] * k, v[2] * k) for v in t) for t in ts]


def _horse_legs(w, A, B, z_f, z_r, x, hoof_mat, thick=1.0, hoof_r=0.075):
    """Front leg straight with knee, hind leg with hock. Hooves are cones."""
    t = thick
    for s in (-1, 1):
        w.chain(A, [(s * x, 1.35, z_f), (s * x, 0.75, z_f + 0.04), (s * x, 0.12, z_f + 0.06)],
                0.15 * t, 0.06 * t, 6, ball=True)
        w.limb(hoof_mat, (s * x, 0.12, z_f + 0.06), (s * x, 0.0, z_f + 0.09), hoof_r, hoof_r * 1.25, 6)
        w.chain(A, [(s * x, 1.4, z_r), (s * x, 0.95, z_r + 0.28), (s * x, 0.52, z_r - 0.08), (s * x, 0.12, z_r - 0.02)],
                0.2 * t, 0.06 * t, 6, ball=True)
        w.limb(hoof_mat, (s * x, 0.12, z_r - 0.02), (s * x, 0.0, z_r + 0.01), hoof_r, hoof_r * 1.25, 6)


def _wing(w, A, B, s, tip_mat):
    sh = (s * 0.3, 1.82, 0.25)
    el = (s * 0.75, 2.2, 0.05)
    wr = (s * 1.25, 2.45, -0.1)
    w.chain(A, [sh, el, wr], 0.12, 0.07, 6, ball=True)
    # feather fan: long blades sweeping outward and back
    for i in range(7):
        k = i / 6
        tip = (s * (1.75 - 0.9 * k), 2.1 - 0.7 * k + 0.1 * math.sin(k * 3), -0.2 - 1.15 * k)
        base = _bez(el, wr, wr, 0.5 + 0.5 * k)
        w.obox(tip_mat if i % 2 else A, base, tip, 0.2, 0.025, 0.14, 0.02)
    for i in range(4):  # inner coverts
        k = i / 3
        tip = (s * (0.9 - 0.4 * k), 2.0 - 0.4 * k, -0.2 - 0.8 * k)
        w.obox(A, sh, tip, 0.22, 0.04, 0.16, 0.03)


# ---- Pan --------------------------------------------------------------------

@asset("pan_satyr_piper", NEUTRAL, "Pan: goat-legged god playing his pipes, horned and bearded",
       (0.42, 0.28, 0.17), (0.90, 0.72, 0.28), 0.45)
def pan(m, A, B):
    w = W(m)
    for s in (-1, 1):
        w.chain(A, [(s * 0.17, 1.12, -0.02), (s * 0.19, 0.68, 0.2), (s * 0.17, 0.34, -0.06)], 0.19, 0.075, 6, ball=True)
        w.limb(A, (s * 0.17, 0.34, -0.06), (s * 0.17, 0.05, 0.1), 0.065, 0.045, 5)
        w.obox(A, (s * 0.17, 0.05, 0.08), (s * 0.17, 0.0, 0.2), 0.1, 0.03, 0.09, 0.04)
        w.cone(A, (s * 0.17, 0.0, 0.06), (s * 0.17, 0.0, -0.03), 0.05, 4)
    w.ell(A, (0, 1.2, -0.02), (0.36, 0.22, 0.26), rings=3, seg=8)  # shaggy hips
    w.ell(A, (0, 1.5, 0.0), (0.33, 0.35, 0.22))
    w.ell(A, (0, 1.82, 0.0), (0.28, 0.14, 0.2), rings=2, seg=7)
    w.limb(A, (0, 1.85, 0.02), (0, 1.97, 0.05), 0.09, 0.08, 5)
    w.ell(A, (0, 2.08, 0.07), (0.16, 0.19, 0.17))
    w.cone(A, (0, 2.0, 0.2), (0, 2.1, 0.32), 0.05, 4)  # nose
    w.cone(A, (0, 1.97, 0.16), (0, 1.62, 0.2), 0.1, 5)  # beard
    for s in (-1, 1):
        w.ell(B, (s * 0.07, 2.12, 0.21), (0.03, 0.02, 0.02), rings=2, seg=4)
        w.cone(A, (s * 0.14, 2.12, 0.04), (s * 0.34, 2.22, -0.02), 0.05, 4)  # pointed ears
        w.chain(B, [(s * 0.1, 2.22, 0.02), (s * 0.2, 2.34, -0.05), (s * 0.3, 2.5, 0.0), (s * 0.24, 2.62, 0.1)], 0.06, 0.02, 5)
        sh = (s * 0.37, 1.7, 0.0)
        el = (s * 0.44, 1.46, 0.12)
        hd = (s * 0.1, 1.88, 0.3)
        w.chain(A, [sh, el, hd], 0.08, 0.05, 5, ball=True)
        w.ell(A, hd, 0.055, rings=2, seg=5)
    # pan pipes: gold reeds at mouth, descending length, with a binding bar
    for i in range(7):
        x = -0.15 + 0.05 * i
        ln = 0.3 - 0.035 * i
        w.limb(B, (x, 1.9, 0.33), (x, 1.9 - ln, 0.33), 0.022, 0.022, 5)
    w.obox(B, (-0.18, 1.78, 0.33), (0.18, 1.74, 0.33), 0.04, 0.05)
    w.chain(A, [(0, 1.15, -0.2), (0, 1.2, -0.32), (0, 1.3, -0.38)], 0.06, 0.02, 4)
    _fit(m, 2.1)


# ---- Maenad -------------------------------------------------------------------

@asset("maenad_frenzied", NEUTRAL, "Frenzied maenad: ivy-crowned reveller flailing a thyrsus",
       (0.62, 0.27, 0.27), (0.30, 0.65, 0.22), 0.45)
def maenad(m, A, B):
    w = W(m)
    # flaring robe, one stride forward
    w.limb(A, (0, 0.0, 0.0), (0, 1.0, -0.02), 0.5, 0.2, 6)
    w.limb(A, (0.15, 0.0, 0.3), (0.12, 0.55, 0.12), 0.14, 0.12, 4)
    w.ell(A, (0, 1.2, 0.0), (0.22, 0.28, 0.17), rings=3, seg=6)
    w.limb(A, (0, 1.4, 0.02), (0, 1.52, 0.06), 0.07, 0.06, 5)
    w.ell(A, (0, 1.62, 0.1), (0.12, 0.15, 0.13), rings=3, seg=6)
    for s in (-1, 1):
        w.ell(B, (s * 0.045, 1.64, 0.22), (0.025, 0.02, 0.015), rings=2, seg=4)
    # wild hair streaming back
    for i, a in enumerate((-0.3, 0.0, 0.3)):
        w.chain(A, [(a * 0.3, 1.74, 0.0), (a * 0.6, 1.66, -0.22), (a * 0.9, 1.45, -0.4), (a * 1.1, 1.2, -0.5)], 0.07, 0.03, 4)
    # ivy crown
    for i in range(6):
        t = 2 * math.pi * i / 6
        w.ell(B, (0.14 * math.cos(t), 1.76 + 0.02 * _jit(i), 0.1 + 0.14 * math.sin(t)), (0.05, 0.035, 0.05), rings=2, seg=4)
    # right arm up with thyrsus
    w.chain(A, [(0.2, 1.35, 0.0), (0.38, 1.6, 0.1), (0.4, 1.9, 0.22)], 0.065, 0.045, 5)
    w.limb(B, (0.3, 0.95, 0.0), (0.46, 2.35, 0.3), 0.025, 0.025, 4)
    w.ell(B, (0.46, 2.42, 0.31), (0.07, 0.11, 0.07), rings=3, seg=6)  # pinecone
    for i in range(0):
        w.ell(B, (0.46 + 0.08 * (i - 1), 2.25 - 0.05 * (i % 2), 0.31), (0.06, 0.03, 0.04), rings=2, seg=4)
    # left arm trailing ivy garland
    w.chain(A, [(-0.2, 1.35, 0.0), (-0.42, 1.2, 0.1), (-0.58, 1.3, 0.28)], 0.06, 0.045, 5)
    w.chain(B, [(-0.58, 1.3, 0.28), (-0.7, 0.95, 0.1), (-0.55, 0.6, -0.15), (-0.4, 0.3, -0.35)], 0.05, 0.03, 4)
    w.limb(B, (-0.2, 1.45, 0.02), (0.2, 1.1, 0.06), 0.035, 0.035, 4)  # ivy sash
    _fit(m, 1.9)


# ---- Lycaon -------------------------------------------------------------------

@asset("lycaon_werewolf", NEUTRAL, "Lycaon: wolf-headed man caught mid-lunge, claws out",
       (0.40, 0.37, 0.35), (0.98, 0.68, 0.10), 0.75)
def lycaon(m, A, B):
    w = W(m)
    # planted rear leg, striding front leg
    w.chain(A, [(0.17, 1.2, -0.45), (0.2, 0.75, -0.6), (0.2, 0.45, -0.95), (0.2, 0.1, -0.7)], 0.2, 0.07, 6, ball=True)
    w.obox(A, (0.2, 0.1, -0.72), (0.2, 0.02, -0.5), 0.13, 0.05, 0.1, 0.05)
    w.chain(A, [(-0.17, 1.2, -0.4), (-0.2, 0.85, 0.0), (-0.2, 0.55, 0.45), (-0.2, 0.1, 0.5)], 0.2, 0.07, 6, ball=True)
    w.obox(A, (-0.2, 0.1, 0.45), (-0.2, 0.02, 0.72), 0.13, 0.05, 0.1, 0.05)
    w.ell(A, (0, 1.25, -0.45), (0.33, 0.25, 0.28), rings=3, seg=8)  # pelvis
    w.ell(A, (0, 1.5, -0.05), (0.36, 0.3, 0.38), rot=(0.45, 0, 0))  # torso leaning in
    w.ell(A, (0, 1.78, 0.38), (0.5, 0.3, 0.3), rot=(0.4, 0, 0))  # hunched shoulders
    # mane / ruff of spikes
    for i in range(9):
        a = math.pi * (i / 8 - 0.5) * 1.8
        w.cone(A, (0.3 * math.sin(a), 1.9, 0.5 + 0.0 * a), (0.5 * math.sin(a), 2.05 + 0.05 * math.cos(a), 0.28), 0.07, 4)
    # head: wolf skull, snout and open jaw, thrust forward
    w.ell(A, (0, 1.9, 0.72), (0.2, 0.2, 0.24), rings=3, seg=8)
    w.obox(A, (0, 1.9, 0.82), (0, 1.84, 1.25), 0.2, 0.16, 0.1, 0.1)
    w.obox(A, (0, 1.8, 0.8), (0, 1.58, 1.14), 0.15, 0.06, 0.08, 0.04)
    w.ell(B, (0, 1.86, 1.27), (0.04, 0.035, 0.035), rings=2, seg=4)
    for s in (-1, 1):
        w.cone(A, (s * 0.12, 2.04, 0.68), (s * 0.2, 2.3, 0.58), 0.07, 4)  # ears
        w.ell(B, (s * 0.1, 1.97, 0.93), (0.04, 0.03, 0.05), rings=2, seg=4)  # burning eyes
        w.cone(B, (s * 0.06, 1.77, 1.2), (s * 0.06, 1.62, 1.18), 0.025, 4)  # upper fangs
        w.cone(B, (s * 0.05, 1.62, 1.1), (s * 0.05, 1.76, 1.1), 0.02, 4)
        # clawed arms reaching forward
        sh = (s * 0.5, 1.78, 0.34)
        el = (s * 0.52, 1.45, 0.62)
        hd = (s * 0.3, 1.5, 1.05)
        w.chain(A, [sh, el, hd], 0.12, 0.07, 6, ball=True)
        w.ell(A, hd, (0.09, 0.07, 0.1), rings=2, seg=5)
        for f in (-1, 0, 1):
            w.cone(B, (hd[0] + f * 0.04, hd[1], hd[2] + 0.07), (hd[0] + f * 0.08 + s * 0.02, hd[1] - 0.05, hd[2] + 0.28), 0.025, 4)
    w.chain(A, [(0, 1.3, -0.6), (0, 1.15, -0.95), (0, 0.85, -1.2)], 0.1, 0.03, 5)  # tail
    _fit(m, 2.25)


# ---- Onocentaur ---------------------------------------------------------------

@asset("onocentaur", NEUTRAL, "Onocentaur: sneering donkey-bodied centaur with a crude club",
       (0.52, 0.43, 0.34), (0.78, 0.25, 0.14), 1.0)
def onocentaur(m, A, B):
    w = W(m)
    w.ell(A, (0, 1.4, 0.0), (0.42, 0.45, 0.85))
    w.ell(A, (0, 1.45, 0.55), (0.4, 0.48, 0.4))
    w.ell(A, (0, 1.45, -0.55), (0.42, 0.46, 0.42))
    _horse_legs(w, A, B, 0.6, -0.65, 0.2, B, 1.0)
    w.chain(A, [(0, 1.55, -0.9), (0, 1.3, -1.15), (0, 0.8, -1.2)], 0.07, 0.03, 4)
    w.ell(B, (0, 0.7, -1.2), (0.06, 0.16, 0.06), rings=2, seg=5)
    # human torso rising from the chest
    w.ell(A, (0, 1.95, 0.78), (0.33, 0.4, 0.24), rot=(-0.15, 0, 0))
    w.obox(B, (0, 1.65, 0.75), (0, 1.95, 0.9), 0.55, 0.3, 0.62, 0.36)  # sash across chest
    w.limb(A, (0, 2.25, 0.84), (0, 2.34, 0.88), 0.1, 0.09, 5)
    w.ell(A, (0, 2.45, 0.92), (0.15, 0.17, 0.17))  # head
    w.obox(A, (0, 2.48, 1.0), (0, 2.4, 1.12), 0.13, 0.12, 0.1, 0.07)  # nose + muzzle, tilted up
    w.cone(A, (0, 2.4, 1.0), (0, 2.12, 1.05), 0.08, 5)  # beard
    for s in (-1, 1):
        w.cone(A, (s * 0.09, 2.58, 0.88), (s * 0.22, 2.84, 0.85), 0.07, 4)
        w.obox(B, (s * 0.05, 2.5, 1.07), (s * 0.1, 2.52, 1.08), 0.07, 0.025)  # narrow sneering eyes
        sh = (s * 0.4, 2.15, 0.8)
        if s < 0:
            w.chain(A, [sh, (s * 0.5, 1.9, 0.82), (s * 0.3, 1.75, 0.88)], 0.1, 0.06, 5, ball=True)  # hand on hip
        else:
            w.chain(A, [sh, (s * 0.5, 2.0, 1.0), (s * 0.28, 2.3, 1.05)], 0.1, 0.06, 5, ball=True)
            w.limb(A, (0.3, 2.1, 1.0), (0.5, 2.85, 0.85), 0.05, 0.12, 6)  # club on shoulder
            w.ell(A, (0.5, 2.9, 0.84), (0.12, 0.1, 0.12), rings=2, seg=6)
    w.chain(A, [(0, 1.75, 0.55), (0, 1.9, 0.5)], 0.1, 0.09, 4)
    _fit(m, 2.5)


# ---- Bonnacon -----------------------------------------------------------------

@asset("bonnacon_bull_horses_mane", NEUTRAL, "Bonnacon: bull with a horse's mane and uselessly curled horns",
       (0.40, 0.22, 0.12), (0.92, 0.80, 0.48), 0.95)
def bonnacon(m, A, B):
    w = W(m)
    w.ell(A, (0, 1.05, -0.1), (0.5, 0.5, 0.95))
    w.ell(A, (0, 1.2, 0.5), (0.5, 0.5, 0.45))
    w.ell(A, (0, 1.2, -0.65), (0.46, 0.45, 0.4))
    for s in (-1, 1):
        w.chain(A, [(s * 0.28, 1.1, 0.6), (s * 0.3, 0.55, 0.65), (s * 0.3, 0.1, 0.66)], 0.2, 0.08, 6, ball=True)
        w.obox(A, (s * 0.3, 0.1, 0.62), (s * 0.3, 0.0, 0.75), 0.15, 0.06, 0.13, 0.1)
        w.chain(A, [(s * 0.28, 1.2, -0.65), (s * 0.3, 0.7, -0.5), (s * 0.3, 0.45, -0.75), (s * 0.3, 0.1, -0.7)], 0.2, 0.08, 6, ball=True)
        w.obox(A, (s * 0.3, 0.1, -0.74), (s * 0.3, 0.0, -0.62), 0.15, 0.06, 0.13, 0.1)
    # neck and long horse-like head, carried low
    w.chain(A, [(0, 1.25, 0.6), (0, 1.3, 1.0), (0, 1.1, 1.3)], 0.42, 0.28, 7, ball=True)
    w.ell(A, (0, 1.05, 1.42), (0.22, 0.26, 0.3), rot=(0.3, 0, 0))
    w.obox(A, (0, 1.02, 1.5), (0, 0.72, 1.85), 0.3, 0.26, 0.2, 0.17)
    w.ell(B, (0, 0.72, 1.87), (0.12, 0.07, 0.05), rings=2, seg=5)  # nostrils
    for s in (-1, 1):
        w.ell(B, (s * 0.15, 1.17, 1.55), (0.035, 0.03, 0.04), rings=2, seg=4)
        w.cone(A, (s * 0.17, 1.28, 1.32), (s * 0.45, 1.3, 1.22), 0.06, 4)  # ears
        # curled horns: out, up, then back inward in a spiral
        w.chain(B, [(s * 0.2, 1.28, 1.38), (s * 0.5, 1.35, 1.38), (s * 0.68, 1.62, 1.28), (s * 0.55, 1.88, 1.2),
                    (s * 0.33, 1.9, 1.3), (s * 0.28, 1.72, 1.4)], 0.08, 0.02, 5, ball=True)
    # horse mane: tufts down the crest, flopping to the left
    for i in range(10):
        k = i / 9
        base = (0, 1.5 - 0.05 * math.sin(k * 3), 1.3 - 1.1 * k)
        base = (0, 1.45 + 0.12 * k, 1.35 - 1.0 * k)
        tip = (0.2 + 0.1 * _jit(i), base[1] - 0.18, base[2] - 0.15)
        w.limb(B, (0, base[1] + 0.08, base[2]), tip, 0.09, 0.025, 4)
    w.chain(A, [(0, 1.4, -1.0), (0.05, 1.0, -1.15), (0.05, 0.55, -1.1)], 0.07, 0.04, 4)
    w.ell(B, (0.05, 0.4, -1.1), (0.08, 0.2, 0.08), rings=2, seg=5)
    _fit(m, 2.0)


# ---- Pegasus ------------------------------------------------------------------

@asset("pegasus", NEUTRAL, "Pegasus: winged white horse standing with wings half open",
       (0.93, 0.93, 0.96), (0.92, 0.70, 0.22), 1.0)
def pegasus(m, A, B):
    w = W(m)
    w.ell(A, (0, 1.4, 0.0), (0.36, 0.4, 0.85))
    w.ell(A, (0, 1.48, 0.55), (0.36, 0.46, 0.4))
    w.ell(A, (0, 1.45, -0.55), (0.4, 0.43, 0.42))
    _horse_legs(w, A, B, 0.6, -0.65, 0.19, B, 0.9)
    # arched neck and head
    w.chain(A, [(0, 1.65, 0.8), (0, 2.0, 1.0), (0, 2.28, 1.12)], 0.26, 0.16, 7, ball=True)
    w.ell(A, (0, 2.35, 1.2), (0.13, 0.17, 0.2), rot=(0.5, 0, 0))
    w.obox(A, (0, 2.3, 1.28), (0, 2.02, 1.55), 0.2, 0.2, 0.13, 0.12)
    for s in (-1, 1):
        w.ell(B, (s * 0.11, 2.4, 1.28), (0.03, 0.03, 0.035), rings=2, seg=4)
        w.cone(A, (s * 0.07, 2.5, 1.1), (s * 0.1, 2.72, 1.06), 0.045, 4)
    # gold mane and tail
    for i in range(7):
        k = i / 6
        p = (0, 2.4 - 0.7 * k, 1.05 - 0.2 * k)
        w.limb(B, p, (0.0, p[1] - 0.25, p[2] - 0.2), 0.07, 0.02, 4)
    w.chain(B, [(0, 1.7, -0.9), (0, 1.5, -1.25), (0, 0.9, -1.35), (0, 0.45, -1.2)], 0.1, 0.04, 5)
    for s in (-1, 1):
        _wing(w, A, B, s, B)
    _fit(m, 2.5)
