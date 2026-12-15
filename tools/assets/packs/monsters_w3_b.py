"""Monsters W3 B: sea folk and shore monsters. Neutral faction. Builders face +Z."""
import math

from registry import asset
from packs.monsters_b import W, _ground, _jit, _bez, _lerp, _norm, _sub, _add3, _mul, dog_head

NEUTRAL = "neutral"


def _curve(a, c, b, n=6):
    return [_bez(a, c, b, k / n) for k in range(n + 1)]


# ---- Triton warrior ---------------------------------------------------------------

@asset("triton_warrior", NEUTRAL, "Merman soldier of the sea: conch horn, trident, tail coiled on the ground",
       (0.16, 0.50, 0.56), (0.95, 0.58, 0.18), 0.8)
def triton_warrior(m, A, B):
    w = W(m, sc=0.85)
    # coiled tail: spiral on the ground behind and around the waist
    pts = []
    for k in range(15):
        t = k / 14
        a = math.pi * 0.5 + t * 2 * math.pi * 1.15
        r = 0.85 - 0.35 * t
        pts.append((r * math.cos(a) * 1.0, 0.28 - 0.1 * t + 0.0, -0.25 + r * math.sin(a) * -0.9))
    pts[0] = (0, 0.55, -0.1)
    w.chain(A, pts, 0.36, 0.06, 6, ball=True)
    # tail fin
    e, p = pts[-1], pts[-2]
    d = _norm(_sub(e, p))
    for s in (-1, 1):
        w.obox(B, e, (e[0] + d[0] * 0.3 + s * 0.35, e[1] + 0.05, e[2] + d[2] * 0.3 - 0.0), 0.05, 0.03, 0.3, 0.03, up=(1, 0, 0))
    # torso
    w.ell(A, (0, 0.8, 0), (0.3, 0.3, 0.25), rings=3, seg=8)
    w.ell(A, (0, 1.3, 0.02), (0.42, 0.42, 0.28), rings=4, seg=8)
    for s in (-1, 1):
        w.ell(B, (s * 0.17, 1.38, 0.2), (0.17, 0.12, 0.1), rot=(0.3, 0, 0), rings=2, seg=6)  # armour scales
    w.ell(B, (0, 0.98, 0.0), (0.33, 0.07, 0.27), rings=2, seg=8)  # belt
    # head
    w.limb(A, (0, 1.6, 0), (0, 1.75, 0.04), 0.14, 0.12, 6)
    w.ell(A, (0, 1.92, 0.05), (0.2, 0.23, 0.22), rings=3, seg=8)
    w.ell(A, (0, 1.76, 0.2), (0.16, 0.14, 0.12), rings=2, seg=6)  # beard / jaw
    for s in (-1, 1):
        w.ell(B, (s * 0.09, 1.96, 0.25), (0.05, 0.04, 0.03), rings=2, seg=5)
        w.cone(B, (s * 0.2, 1.95, 0.0), (s * 0.5, 2.0, -0.2), 0.05, 4)  # ear fins
        w.cone(B, (s * 0.1, 2.12, 0.0), (s * 0.18, 2.4, -0.15), 0.05, 4)  # crest spines
    w.cone(B, (0, 2.12, 0.02), (0, 2.5, -0.2), 0.06, 4)
    # right arm with trident
    w.chain(A, [(0.45, 1.5, 0), (0.62, 1.2, 0.15), (0.6, 1.1, 0.5)], 0.11, 0.08, 6, ball=True)
    w.limb(B, (0.6, 0.05, 0.5), (0.6, 2.55, 0.5), 0.035, 0.035, 5)
    for s in (-1, 0, 1):
        x = 0.6 + s * 0.15
        w.limb(B, (x, 2.5 if s else 2.5, 0.5), (x, 2.85 if s == 0 else 2.78, 0.5), 0.025, 0.0, 4)
    w.limb(B, (0.45, 2.45, 0.5), (0.75, 2.45, 0.5), 0.025, 0.025, 4)
    # left arm holds conch to the mouth
    w.chain(A, [(-0.45, 1.5, 0), (-0.55, 1.3, 0.25), (-0.2, 1.65, 0.38)], 0.11, 0.08, 6, ball=True)
    w.limb(B, (-0.2, 1.62, 0.4), (0.0, 1.8, 0.62), 0.13, 0.05, 6)
    w.cone(B, (-0.35, 1.5, 0.35), (-0.18, 1.62, 0.42), 0.14, 6)
    _ground(m)


# ---- Nereid siren dancer ------------------------------------------------------------

@asset("nereid_siren_dancer", NEUTRAL, "Graceful sea nymph mid-dance on a foam crest, shell crown and flowing veils",
       (0.50, 0.82, 0.82), (0.98, 0.55, 0.62), 0.85)
def nereid_siren_dancer(m, A, B):
    w = W(m)
    # wave pedestal
    w.ell(A, (0, 0.05, 0), (0.8, 0.12, 0.8), rings=2, seg=10)
    for i in range(6):
        a = i * math.pi / 3
        w.cone(B, (0.7 * math.cos(a), 0.05, 0.7 * math.sin(a)), (0.85 * math.cos(a), 0.3, 0.85 * math.sin(a)), 0.1, 4)
    # standing leg and trailing leg
    w.chain(A, [(0.08, 0.1, 0.0), (0.08, 0.55, 0.04), (0.06, 0.95, 0.0)], 0.07, 0.1, 6, ball=True)
    w.chain(A, [(-0.08, 0.95, 0.0), (-0.12, 0.7, -0.25), (-0.1, 0.4, -0.5)], 0.1, 0.05, 6, ball=True)
    # torso with a twist
    w.ell(A, (0, 1.0, 0), (0.22, 0.14, 0.17), rings=3, seg=8)
    w.ell(A, (0, 1.32, 0.02), (0.2, 0.26, 0.15), rot=(0, 0.3, 0.1), rings=3, seg=8)
    w.ell(B, (0, 1.42, 0.1), (0.2, 0.1, 0.1), rings=2, seg=8)  # shell bandeau
    w.limb(A, (0, 1.55, 0), (0, 1.68, 0.02), 0.06, 0.05, 6)
    w.ell(A, (0.0, 1.8, 0.03), (0.12, 0.14, 0.12), rings=3, seg=8)
    for s in (-1, 1):
        w.ell(B, (s * 0.05, 1.82, 0.14), (0.025, 0.02, 0.02), rings=2, seg=5)
    # shell crown
    for i in range(5):
        a = -0.8 + i * 0.4
        h = 0.3 - 0.07 * abs(i - 2)
        w.cone(B, (0.12 * math.sin(a), 1.9, 0.12 * math.cos(a) - 0.03), (0.2 * math.sin(a), 1.9 + h, 0.2 * math.cos(a) - 0.05), 0.05, 5)
    # long hair
    w.chain(A, [(0, 1.95, -0.1), (0, 1.7, -0.25), (0.1, 1.3, -0.3), (0.3, 0.9, -0.4)], 0.1, 0.03, 5, ball=True)
    # arms: one up, one out
    w.chain(A, [(0.2, 1.45, 0), (0.38, 1.75, 0.05), (0.3, 2.1, 0.0)], 0.05, 0.035, 5, ball=True)
    w.chain(A, [(-0.2, 1.45, 0), (-0.55, 1.35, 0.1), (-0.8, 1.5, 0.3)], 0.05, 0.035, 5, ball=True)
    # veils: flowing fins from hips and the raised wrist
    for k, s in enumerate((-1, 0, 1, 2)):
        a0 = (0.0, 0.88, 0.0)
        tip = (-0.25 + s * 0.35, 0.3 + 0.1 * k, -0.6 - 0.15 * (k % 2))
        w.obox(B, a0, tip, 0.25, 0.02, 0.32, 0.015, up=(1, 0, 0))
    w.obox(B, (0.3, 2.1, 0.0), (0.0, 1.6, -0.7), 0.15, 0.02, 0.35, 0.015, up=(1, 0, 0))
    w.obox(B, (-0.8, 1.5, 0.3), (-0.9, 0.9, -0.2), 0.1, 0.02, 0.3, 0.015, up=(1, 0, 0))
    _ground(m)


# ---- Hippocamp ---------------------------------------------------------------------------

@asset("hippocamp", NEUTRAL, "Sea horse of Poseidon's chariot: bridled horse front, finned hooves, curling fish tail",
       (0.26, 0.52, 0.78), (0.96, 0.80, 0.28), 1.2)
def hippocamp(m, A, B):
    w = W(m, sc=0.9)
    # barrel and chest
    w.ell(A, (0, 1.2, 0.35), (0.52, 0.55, 0.68), rot=(-0.25, 0, 0), rings=4, seg=8)
    w.ell(A, (0, 1.05, -0.3), (0.42, 0.44, 0.55), rot=(-0.2, 0, 0), rings=3, seg=8)
    # neck and head
    w.chain(A, [(0, 1.4, 0.65), (0, 1.85, 0.85), (0, 2.1, 0.95)], 0.3, 0.2, 7, ball=True)
    w.ell(A, (0, 2.22, 1.0), (0.2, 0.22, 0.26), rings=3, seg=8)
    w.obox(A, (0, 2.18, 1.1), (0, 2.02, 1.52), 0.25, 0.26, 0.17, 0.17)
    w.ell(B, (0, 2.0, 1.55), (0.1, 0.07, 0.07), rings=2, seg=5)
    for s in (-1, 1):
        w.ell(B, (s * 0.15, 2.3, 1.1), (0.04, 0.04, 0.04), rings=2, seg=5)
        w.cone(A, (s * 0.1, 2.38, 0.95), (s * 0.15, 2.65, 0.88), 0.06, 4)  # ears
        w.obox(B, (s * 0.13, 2.28, 1.05), (s * 0.45, 2.2, 0.8), 0.18, 0.02, 0.1, 0.02, up=(0, 1, 0))  # gill fin
    # mane of fins
    for i in range(7):
        t = i / 6
        p = _bez((0, 2.3, 0.88), (0, 2.3, 0.6), (0, 1.5, 0.5), t)
        w.obox(B, p, (p[0], p[1] + 0.35, p[2] - 0.3), 0.03, 0.04, 0.03, 0.02, up=(1, 0, 0))
    w.cone(B, (0, 1.65, 0.1), (0, 1.95, -0.2), 0.05, 4)
    # front legs, bent mid-gallop
    for s in (-1, 1):
        zk = 0.9 if s > 0 else 0.55
        w.chain(A, [(s * 0.22, 1.2, 0.7), (s * 0.28, 0.85, zk), (s * 0.25, 0.5, zk + 0.3 * (1 if s > 0 else 0.3))], 0.15, 0.07, 6, ball=True)
        foot = (s * 0.25, 0.5, zk + 0.3 * (1 if s > 0 else 0.3))
        for q in (-0.12, 0, 0.12):  # webbed hoof fan
            w.obox(B, foot, (foot[0] + q * 2.0, foot[1] - 0.25, foot[2] + 0.28), 0.06, 0.02, 0.1, 0.02, up=(1, 0, 0))
        w.ell(B, foot, (0.1, 0.07, 0.1), rings=2, seg=6)
    # tail: fish tail curling up behind
    pts = _curve((0, 1.0, -0.7), (0, 0.2, -2.0), (0, 1.1, -2.1), 8)
    pts = [(0, p[1], p[2]) for p in pts]
    for k, p in enumerate(pts):
        pass
    w.chain(A, pts, 0.38, 0.08, 6, ball=True)
    e = pts[-1]
    for dy, dz in ((0.5, -0.4), (0.05, -0.65), (0.5, 0.25)):
        w.obox(B, e, (e[0], e[1] + dy, e[2] + dz), 0.05, 0.03, 0.4, 0.03, up=(1, 0, 0))
    for k in range(2, 7, 2):  # dorsal spines on tail
        p = pts[k]
        w.cone(B, p, (p[0], p[1] + 0.35, p[2] - 0.05), 0.05, 4)
    _ground(m)


# ---- Telchine sea demon -------------------------------------------------------------------

@asset("telchine_sea_demon", NEUTRAL, "Hunched dog-headed sea demon with flippered hands and feet, finned back, glowing eyes",
       (0.22, 0.30, 0.36), (0.96, 0.34, 0.12), 0.9)
def telchine_sea_demon(m, A, B):
    w = W(m)
    # legs (bent, wide stance) with flipper feet
    for s in (-1, 1):
        w.chain(A, [(s * 0.2, 0.9, -0.05), (s * 0.3, 0.5, 0.1), (s * 0.3, 0.1, 0.05)], 0.16, 0.08, 6, ball=True)
        foot = (s * 0.3, 0.06, 0.1)
        for q in (-1, 0, 1):
            w.obox(B, foot, (foot[0] + q * 0.17 + s * 0.05, 0.03, foot[2] + 0.5), 0.06, 0.03, 0.12, 0.03, up=(0, 0, 1))
    # hunched torso
    w.ell(A, (0, 1.0, -0.05), (0.38, 0.3, 0.3), rings=3, seg=8)
    w.ell(A, (0, 1.35, 0.1), (0.5, 0.38, 0.38), rot=(0.4, 0, 0), rings=4, seg=8)
    w.ell(A, (0, 1.55, 0.3), (0.35, 0.2, 0.28), rings=2, seg=8)
    # back fin ridge
    for i in range(6):
        t = i / 5
        p = (0, 1.7 - 0.45 * t, -0.2 - 0.25 * t)
        w.cone(B, (p[0], p[1], p[2] + 0.1 - 0.2 * 0), (p[0], p[1] + 0.35 - 0.15 * t, p[2] - 0.2), 0.07, 4)
    # arms: long, dragging, with flipper hands and claws
    for s in (-1, 1):
        pts = [(s * 0.5, 1.5, 0.15), (s * 0.7, 1.0, 0.35), (s * 0.65, 0.55, 0.6)]
        w.chain(A, pts, 0.13, 0.08, 6, ball=True)
        h = pts[-1]
        w.obox(A, h, (h[0] + s * 0.05, h[1] - 0.15, h[2] + 0.28), 0.3, 0.04, 0.4, 0.04, up=(1, 0, 0))
        for q in (-1, 0, 1):
            w.cone(B, (h[0] + q * 0.12, h[1] - 0.12, h[2] + 0.25), (h[0] + q * 0.15, h[1] - 0.25, h[2] + 0.5), 0.04, 4)
    # tail stub
    w.chain(A, [(0, 0.95, -0.25), (0, 0.7, -0.6), (0, 0.4, -0.85)], 0.14, 0.05, 5)
    # dog head, jaw open, set low on the shoulders
    dog_head(m, A, B, (0, 1.78, 0.5), (0, -0.05, 1.0), 0.36, 0.7)
    # glowing eyes (large, accent)
    for s in (-1, 1):
        w.ell(B, (s * 0.12, 1.92, 0.78), (0.05, 0.045, 0.04), rings=2, seg=6)
    _ground(m)


# ---- Karkinos --------------------------------------------------------------------------------

@asset("giant_crab_karkinos", NEUTRAL, "Karkinos, Hydra's crab ally: domed shell, two huge raised claws, eight stalking legs",
       (0.62, 0.24, 0.16), (0.95, 0.88, 0.62), 2.1)
def giant_crab_karkinos(m, A, B):
    w = W(m)
    w.ell(A, (0, 0.9, 0), (1.15, 0.55, 0.85), rings=4, seg=10)
    w.ell(A, (0, 1.2, -0.05), (0.8, 0.3, 0.6), rings=3, seg=8)
    for i in range(5):  # shell spikes
        a = -0.6 + i * 0.3
        w.cone(B, (0.95 * math.sin(a * 1.6), 1.25, -0.5 + 0.6 * math.cos(a)), (1.0 * math.sin(a * 1.6), 1.55, -0.6 + 0.6 * math.cos(a)), 0.09, 4)
    # eye stalks
    for s in (-1, 1):
        w.limb(A, (s * 0.25, 1.35, 0.6), (s * 0.3, 1.65, 0.75), 0.05, 0.04, 5)
        w.ell(B, (s * 0.3, 1.7, 0.78), 0.1, rings=3, seg=6)
    # mouth parts
    w.obox(B, (0, 0.85, 0.75), (0, 0.65, 0.9), 0.4, 0.1, 0.3, 0.1)
    # legs: three pairs stalking out, plus a rear pair
    for s in (-1, 1):
        for i, (zz, spread) in enumerate(((0.45, 1.6), (0.0, 1.9), (-0.4, 1.8), (-0.7, 1.4))):
            ang = 0.15 * i
            k = (s * 0.9, 0.95, zz * 0.8)
            e = (s * (1.2 + spread * 0.5), 0.9 + 0.1 * (i % 2), zz * 1.5 + 0.2)
            f = (s * (1.4 + spread * 0.65), 0.0, zz * 1.7 + 0.35)
            w.chain(A, [k, e, f], 0.1, 0.045, 5, ball=True)
            w.cone(B, f, (f[0] + s * 0.05, -0.02, f[2] + 0.12), 0.05, 4)
    # great claws, raised and open
    for s in (-1, 1):
        sh = (s * 0.85, 1.0, 0.55)
        el = (s * 1.5, 1.0, 1.0)
        wr = (s * 1.75, 1.3, 1.6)
        w.chain(A, [sh, el, wr], 0.3, 0.28, 6, ball=True)
        # palm
        w.ell(A, (wr[0] + s * 0.05, wr[1] + 0.05, wr[2] + 0.3), (0.5, 0.42, 0.62), rings=3, seg=8)
        # fixed finger and moving finger, jagged inside
        w.obox(A, (wr[0] + s * 0.2, wr[1] - 0.05, wr[2] + 0.5), (wr[0] + s * 0.05, wr[1] + 0.05, wr[2] + 1.35), 0.5, 0.4, 0.1, 0.08)
        w.obox(A, (wr[0] - s * 0.1, wr[1] + 0.2, wr[2] + 0.5), (wr[0] + s * 0.05, wr[1] + 0.55, wr[2] + 1.3), 0.44, 0.34, 0.1, 0.08)
        for j in range(3):
            u = 0.3 + 0.25 * j
            p = (wr[0] + s * 0.1 - s * 0.03 * j, wr[1] + 0.12, wr[2] + 0.5 + 0.8 * u)
            w.cone(B, p, (p[0] - s * 0.12, p[1] + 0.14, p[2] + 0.02), 0.05, 4)
        w.cone(B, (wr[0] + s * 0.05, wr[1] + 0.05, wr[2] + 1.3), (wr[0] + s * 0.02, wr[1] + 0.1, wr[2] + 1.65), 0.07, 4)
        w.cone(B, (wr[0] + s * 0.05, wr[1] + 0.55, wr[2] + 1.25), (wr[0] + s * 0.03, wr[1] + 0.45, wr[2] + 1.6), 0.06, 4)
    _ground(m)


# ---- Kraken leviathan head ---------------------------------------------------------------------

@asset("kraken_leviathan_head", NEUTRAL, "Colossal sea serpent head rearing from a rocky shore, jaws gaping, finned crest",
       (0.13, 0.36, 0.34), (0.98, 0.78, 0.18), 3.8)
def kraken_leviathan_head(m, A, B):
    w = W(m)
    # rocky shore base
    w.limb(A, (0, 0, -0.5), (0, 1.3, -0.5), 3.4, 2.4, 9)
    for i in range(8):
        a = i * 0.8 + 0.3
        r = 3.1 + 0.4 * _jit(i)
        w.ell(A, (r * math.cos(a), 0.5, r * math.sin(a) - 0.5), (0.9 + 0.3 * _jit(i, 2), 0.7, 0.9), rot=(0.2, a, 0.1), rings=3, seg=6)
    for i in range(5):
        a = i * 1.3 + 0.2
        w.cone(A, (1.8 * math.cos(a), 1.2, 1.8 * math.sin(a) - 0.5), (2.0 * math.cos(a), 2.4 + 0.3 * i % 3, 2.0 * math.sin(a) - 0.5), 0.5, 5)
    # neck: S-curve rising from the rocks
    neck = _curve((0, 1.0, -1.2), (0, 5.5, -2.8), (0, 5.8, 0.2), 9)
    w.chain(A, neck, 1.5, 1.0, 8, ball=True)
    # belly scutes (accent) and dorsal fins
    for k in range(1, 9):
        p = neck[k]
        r = 1.5 + (1.0 - 1.5) * k / 9
        w.cone(B, (p[0], p[1] + r * 0.6, p[2] - r * 0.7), (p[0], p[1] + r * 0.6 + 0.9, p[2] - r * 0.7 - 0.6), 0.28, 4)
    # head, pitched forward and down
    hp = (0, 6.0, 0.5)
    h = W(m, hp, 0.0, 1.0, pitch=-0.35)
    h.ell(A, (0, 0, 0), (1.1, 0.95, 1.5), rings=4, seg=10)               # skull
    h.obox(A, (0, 0.1, 0.8), (0, 0.0, 3.2), 1.7, 1.0, 1.1, 0.7)          # upper jaw
    h.obox(A, (0, -0.7, 0.5), (0, -1.5, 3.0), 1.4, 0.5, 0.9, 0.3)        # lower jaw, gaping
    for s in (-1, 1):
        h.ell(B, (s * 0.85, 0.35, 1.0), (0.22, 0.2, 0.28), rings=3, seg=6)   # eyes
        h.cone(B, (s * 0.5, 0.8, 0.0), (s * 1.3, 1.9, -1.2), 0.22, 5)         # horns
        h.cone(B, (s * 0.9, 0.0, -0.2), (s * 1.9, -0.3, -1.1), 0.2, 5)       # cheek spines
        h.ell(B, (s * 0.2, 0.35, 3.15), (0.1, 0.1, 0.08), rings=2, seg=5)     # nostrils
        for j in range(5):  # teeth, upper and lower
            z = 1.0 + 0.5 * j
            h.cone(B, (s * (0.65 - 0.06 * j), -0.35, z), (s * (0.65 - 0.06 * j), -1.05, z + 0.05), 0.11, 4)
            h.cone(B, (s * (0.55 - 0.05 * j), -0.9, z - 0.1), (s * (0.55 - 0.05 * j), -0.25, z - 0.05), 0.1, 4)
        h.cone(B, (s * 0.5, -0.6, 2.5), (s * 0.5, -2.1, 2.8), 0.15, 4)       # great fangs
    h.cone(B, (0, 0.9, -0.3), (0, 2.0, -1.5), 0.3, 5)
    h.cone(B, (0, 0.7, 0.6), (0, 1.5, 0.2), 0.2, 5)
    h.obox(B, (0, -0.55, 1.5), (0, -0.55, 3.0), 0.8, 0.06, 0.4, 0.05)       # glowing tongue
    _ground(m)
