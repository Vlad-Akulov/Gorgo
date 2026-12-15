"""Monsters W2-A: siren singer, empusa, lamia. Neutral faction. Builders face +Z."""
import math

from registry import asset
from packs.monsters_b import W, _ground, _jit, _bez, _lerp

NEUTRAL = "neutral"


def _woman(w, A, B, base, lean=0.0, sc=1.0, skin=None, cloth=None, hair=None, open_mouth=False):
    skin = B if skin is None else skin
    cloth = A if cloth is None else cloth
    hair = A if hair is None else hair
    """Torso, neck, head and hair. base = hip centre. Returns head centre."""
    bx, by, bz = base
    w.ell(cloth, (bx, by + 0.18 * sc, bz), (0.24 * sc, 0.22 * sc, 0.17 * sc), rings=3, seg=8)  # hips
    w.ell(cloth, (bx, by + 0.45 * sc, bz + lean * 0.4), (0.2 * sc, 0.24 * sc, 0.15 * sc), rings=3, seg=8)  # waist
    w.ell(cloth, (bx, by + 0.72 * sc, bz + lean * 0.8), (0.27 * sc, 0.24 * sc, 0.18 * sc), rings=3, seg=8)  # chest
    for s in (-1, 1):
        w.ell(skin, (bx + s * 0.1 * sc, by + 0.76 * sc, bz + lean * 0.8 + 0.12 * sc), (0.09 * sc, 0.08 * sc, 0.08 * sc), rings=2, seg=6)
    w.limb(skin, (bx, by + 0.9 * sc, bz + lean * 0.9), (bx, by + 1.02 * sc, bz + lean * 1.1), 0.065 * sc, 0.055 * sc, 6)
    hc = (bx, by + 1.16 * sc, bz + lean * 1.25)
    w.ell(skin, hc, (0.115 * sc, 0.14 * sc, 0.12 * sc), rings=4, seg=8)
    w.ell(hair, (hc[0], hc[1] + 0.03 * sc, hc[2] - 0.03 * sc), (0.13 * sc, 0.13 * sc, 0.125 * sc), rings=3, seg=8)  # hair cap
    if open_mouth:
        w.ell(A, (hc[0], hc[1] - 0.06 * sc, hc[2] + 0.1 * sc), (0.045 * sc, 0.05 * sc, 0.03 * sc), rings=2, seg=6)
    for s in (-1, 1):
        w.ell(B if skin is not B else A, (hc[0] + s * 0.05 * sc, hc[1] + 0.01 * sc, hc[2] + 0.105 * sc), (0.025 * sc, 0.018 * sc, 0.015 * sc), rings=2, seg=5)
    return hc


# ---- Siren singer ---------------------------------------------------------------

@asset("siren_singer", NEUTRAL, "Bird-bodied woman perched on a rock, wings spread, singing sailors to ruin",
       (0.22, 0.38, 0.46), (0.93, 0.78, 0.45), 1.1)
def siren_singer(m, A, B):
    w = W(m, sc=0.8)
    # perch rock
    w.limb(A, (0, 0, 0), (0, 0.28, 0), 0.62, 0.42, 7)
    w.ell(A, (0.25, 0.12, 0.15), (0.35, 0.2, 0.3), rot=(0.1, 0.5, 0.1), rings=3, seg=6)
    w.ell(A, (-0.35, 0.1, -0.1), (0.3, 0.17, 0.28), rot=(0, 0.2, 0.1), rings=3, seg=6)
    # legs and talons
    for s in (-1, 1):
        w.chain(B, [(s * 0.14, 0.9, 0.0), (s * 0.15, 0.62, 0.1), (s * 0.15, 0.45, 0.02), (s * 0.15, 0.34, 0.14)], 0.045, 0.03, 5)
        for k in (-1, 0, 1):
            w.cone(B, (s * 0.15, 0.36, 0.14), (s * 0.15 + k * 0.07, 0.3, 0.34), 0.025, 4)
        w.cone(B, (s * 0.15, 0.36, 0.14), (s * 0.15, 0.3, -0.04), 0.025, 4)
    # bird body, tilted forward-up
    w.ell(A, (0, 0.95, -0.12), (0.3, 0.3, 0.5), rot=(-0.5, 0, 0), rings=4, seg=9)
    w.ell(A, (0, 0.72, 0.05), (0.2, 0.17, 0.3), rot=(-0.4, 0, 0), rings=3, seg=8)  # belly
    # tail feathers fanning down and back
    for i in range(7):
        a = (i - 3) * 0.2
        w.limb(A, (0, 0.78, -0.45), (math.sin(a) * 0.55, 0.38 - 0.03 * abs(i - 3), -0.85 - 0.05 * (3 - abs(i - 3))), 0.07, 0.015, 4)
    for i in (-2, 0, 2):
        w.cone(B, (0.0, 0.78, -0.45), (i * 0.1, 0.45, -0.95), 0.025, 4)
    # woman torso rising from the chest
    hc = _woman(w, A, B, (0, 1.05, 0.22), lean=0.1, sc=1.0, skin=B, cloth=A, hair=A, open_mouth=True)
    # long hair trailing back
    w.chain(A, [(0.0, hc[1] + 0.1, hc[2] - 0.1), (0, hc[1] - 0.1, hc[2] - 0.22), (0, hc[1] - 0.45, hc[2] - 0.27), (0, hc[1] - 0.75, hc[2] - 0.2)], 0.09, 0.03, 5, ball=True)
    # feather crest
    for k in (-1, 0, 1):
        w.cone(B, (k * 0.04, hc[1] + 0.12, hc[2] - 0.02), (k * 0.1, hc[1] + 0.34, hc[2] - 0.12), 0.03, 4)
    # spread wings
    for s in (-1, 1):
        sh = (s * 0.3, 1.45, 0.05)
        el = (s * 0.8, 1.7, -0.05)
        wr = (s * 1.25, 1.55, -0.15)
        w.chain(A, [sh, el, wr], 0.09, 0.05, 5, ball=True)
        for i in range(8):  # primary feathers fan
            t = i / 7
            tip = (s * (1.3 + 0.35 * (1 - abs(t - 0.4))), 1.55 - 1.0 * t, -0.2 - 0.5 * t)
            w.limb(A if i % 2 else A, _lerp(el, wr, 0.4 + 0.6 * t), tip, 0.075, 0.02, 4)
        for i in range(4):  # coverts
            w.ell(A, (s * (0.45 + 0.2 * i), 1.6 - 0.08 * i, -0.07), (0.18, 0.06, 0.2), rot=(0, 0, s * -0.1), rings=2, seg=6)
        w.cone(B, wr, (s * 1.55, 1.7, -0.2), 0.04, 4)  # wing claw
        for i in range(3):  # gold-tipped feathers
            w.cone(B, (s * (1.45 + 0.05 * i), 1.45 - 0.3 * i, -0.3 - 0.2 * i), (s * (1.65 + 0.05 * i), 1.35 - 0.33 * i, -0.4 - 0.25 * i), 0.04, 4)
    # arms: raised in song
    for s in (-1, 1):
        w.chain(B, [(s * 0.25, 1.75, 0.3), (s * 0.4, 1.82, 0.5), (s * 0.45, 2.0, 0.6)], 0.045, 0.035, 5, ball=True)
    _ground(m)


# ---- Empusa ---------------------------------------------------------------------

@asset("empusa", NEUTRAL, "Flame-haired vampiric spirit with a donkey leg and a bronze leg; feeds on the living",
       (0.42, 0.30, 0.50), (1.0, 0.50, 0.08), 0.45)
def empusa(m, A, B):
    w = W(m, sc=0.66)
    # donkey leg (left): thigh, hock back, slim cannon, hoof
    w.chain(A, [(-0.15, 1.05, 0), (-0.17, 0.72, 0.1), (-0.17, 0.42, -0.05), (-0.17, 0.12, 0.03)], 0.11, 0.045, 6, ball=True)
    w.limb(A, (-0.17, 0.12, 0.03), (-0.17, 0.0, 0.08), 0.06, 0.08, 6)
    w.ell(A, (-0.17, 0.4, -0.1), (0.08, 0.08, 0.07), rings=2, seg=6)
    # bronze leg (right): armoured greave and sandal
    w.chain(B, [(0.15, 1.05, 0), (0.17, 0.65, 0.05), (0.17, 0.25, 0.02)], 0.1, 0.065, 7, ball=True)
    w.ell(B, (0.17, 0.62, 0.1), (0.1, 0.1, 0.09), rings=2, seg=7)  # knee plate
    w.obox(B, (0.17, 0.08, -0.02), (0.17, 0.02, 0.2), 0.15, 0.06, 0.16, 0.04)  # foot
    # tattered robe, hips up
    w.limb(A, (0, 0.95, 0), (0, 1.25, 0), 0.32, 0.25, 8)
    for i in range(7):
        a = i * 2 * math.pi / 7
        w.cone(A, (0.25 * math.cos(a), 1.0, 0.25 * math.sin(a)), (0.3 * math.cos(a), 0.62 - 0.12 * (i % 2), 0.3 * math.sin(a)), 0.1, 4)
    hc = _woman(w, A, B, (0, 1.12, 0.0), lean=0.1, sc=1.25, skin=A, cloth=A, hair=B, open_mouth=True)
    # fangs and glowing eyes already via B
    for s in (-1, 1):
        w.cone(B, (s * 0.03, hc[1] - 0.12, hc[2] + 0.13), (s * 0.03, hc[1] - 0.22, hc[2] + 0.13), 0.015, 4)
    # flame hair: tongues rising
    for i in range(9):
        a = i * 2 * math.pi / 9
        r = 0.1 + 0.03 * _jit(i)
        base = (r * math.cos(a), hc[1] + 0.1, hc[2] + r * math.sin(a) * 0.9)
        h = 0.5 + 0.2 * _jit(i, 2)
        tip = (1.5 * r * math.cos(a) + 0.04 * _jit(i, 3), hc[1] + 0.1 + h, hc[2] + 1.3 * r * math.sin(a) * 0.9)
        w.cone(B, base, tip, 0.065, 4)
    w.cone(B, (0, hc[1] + 0.12, hc[2]), (0, hc[1] + 0.85, hc[2] - 0.03), 0.09, 5)
    for k in range(5):
        a = k * 1.3
        w.cone(B, (0.1 * math.cos(a), hc[1] - 0.05, hc[2] - 0.1), (0.14 * math.cos(a), hc[1] - 0.5 - 0.1 * k, hc[2] - 0.22 - 0.03 * k), 0.06, 4)
    # arms reaching forward, clawed
    for s in (-1, 1):
        sh = (s * 0.3, 1.12 + 1.25 * 0.88, 0.1)
        el = (s * 0.4, sh[1] - 0.3, 0.3)
        hd = (s * 0.3, sh[1] - 0.25, 0.65)
        w.chain(A, [sh, el, hd], 0.055, 0.035, 5, ball=True)
        for k in (-1, 0, 1):
            w.cone(B, hd, (hd[0] + k * 0.04, hd[1] - 0.04, hd[2] + 0.22), 0.02, 3)
    _ground(m)


# ---- Lamia ----------------------------------------------------------------------

@asset("lamia", NEUTRAL, "Child-eating serpent queen: clawed woman torso rising from a coiled snake body",
       (0.20, 0.34, 0.22), (0.82, 0.12, 0.16), 1.1)
def lamia(m, A, B):
    w = W(m, sc=0.72)
    # spiral coil: tail tip outside, rising to the waist at centre
    N = 44
    pts = []
    for i in range(N + 1):
        t = i / N
        ang = 0.5 + 2 * math.pi * 2.3 * t
        R = 1.45 * (1 - t) ** 0.8 + 0.2
        rad = 0.07 + 0.34 * t ** 0.7
        y = rad * 1.0 + 0.55 * max(0, t - 0.2) ** 1.0 * 1.5 + (0.12 if (i % 2) else 0.0) * 0
        pts.append((R * math.cos(ang), y, R * math.sin(ang)))
    # make coil rise gradually, stacked loops
    rads = [0.07 + 0.34 * (i / N) ** 0.7 for i in range(N + 1)]
    for i in range(N):
        w.limb(A, pts[i], pts[i + 1], rads[i], rads[i + 1], 6, caps=(i == 0))
        if i:
            w.ell(A, pts[i], rads[i] * 1.04, rings=2, seg=6)
    # belly stripes along the coil
    for i in range(6, N, 4):
        w.ell(B, (pts[i][0], pts[i][1] + rads[i] * 0.8, pts[i][2]), (rads[i] * 0.55, rads[i] * 0.3, rads[i] * 0.55), rings=2, seg=5)
    # rising body: from last coil point up to the waist
    last = pts[-1]
    waist = (0, 1.28, 0.0)
    rise = [_bez(last, (last[0] * 0.3, last[1] + 0.1, last[2] * 0.3), waist, k / 6) for k in range(7)]
    w.chain(A, rise, 0.37, 0.3, 7, ball=True, caps_ends=False)
    for k in range(1, 6, 2):  # scale ridges
        w.ell(B, (rise[k][0], rise[k][1] + 0.3, rise[k][2]), (0.06, 0.04, 0.06), rings=2, seg=4)
    # torso (skin shares the serpent colour; crimson hair, claws and eyes)
    hc = _woman(w, A, B, (0, 1.28, 0.0), lean=0.15, sc=1.4, skin=A, cloth=A, hair=B, open_mouth=True)
    # fangs
    for s in (-1, 1):
        w.cone(B, (s * 0.04, hc[1] - 0.1, hc[2] + 0.17), (s * 0.04, hc[1] - 0.25, hc[2] + 0.17), 0.02, 4)
    # crown of spikes
    for k in range(5):
        a = (k - 2) * 0.45
        w.cone(B, (0.14 * math.sin(a), hc[1] + 0.18, hc[2] - 0.02 + 0.1 * math.cos(a) - 0.06), (0.22 * math.sin(a), hc[1] + 0.5, hc[2] - 0.05), 0.045, 4)
    # snake-like hair locks
    for s in (-1, 1):
        for k in range(3):
            w.chain(B, [(s * 0.16, hc[1] + 0.05 - 0.1 * k, hc[2] - 0.08), (s * (0.3 + 0.08 * k), hc[1] - 0.15 - 0.15 * k, hc[2] - 0.2),
                        (s * (0.34 + 0.1 * k), hc[1] - 0.5 - 0.15 * k, hc[2] - 0.22)], 0.05, 0.02, 4)
    # arms: reaching, with long claws
    for s in (-1, 1):
        sh = (s * 0.42, 2.0, 0.18)
        el = (s * 0.6, 1.65, 0.4)
        hd = (s * 0.45, 1.5, 0.82)
        w.chain(A, [sh, el, hd], 0.085, 0.05, 6, ball=True)
        w.ell(A, hd, (0.06, 0.05, 0.08), rings=2, seg=5)
        for k in (-1, 0, 1):
            w.cone(B, (hd[0] + k * 0.03, hd[1], hd[2] + 0.04), (hd[0] + k * 0.06, hd[1] - 0.1, hd[2] + 0.32), 0.022, 4)
    _ground(m)
