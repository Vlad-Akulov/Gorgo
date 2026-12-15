"""Monsters W3 C: Erinys, Charon, Thanatos, Hecate, Cerberus pup, Lernaean leech. Neutral.

Builders face +Z. Reuses the W drawing helper from monsters_b.
"""
import math

from registry import asset
from packs.monsters_b import W, _ground, _jit, _lerp, _bez, _norm, _sub, _add3, _mul

NEUTRAL = "neutral"


def _arc(a, c, b, n=6):
    return [_bez(a, c, b, k / n) for k in range(n + 1)]


def _feather_wing(w, A, B, s, root, tip, n=6, spread=0.9, droop=0.0, depth=0.8):
    """Bird wing: bone arm root->tip (B) plus fan of feather blades (A). s = side sign."""
    w.limb(B, root, tip, 0.05, 0.035, 5)
    for k in range(n):
        u = 0.1 + 0.9 * k / (n - 1)
        b = _lerp(root, tip, u)
        L = depth * (1.0 - 0.45 * abs(u - 0.4))
        e = (b[0] + s * 0.18, b[1] - L * 0.85 - droop * k, b[2] - L * 0.35 * spread)
        w.obox(A, b, e, 0.2, 0.025, 0.1, 0.02)


# ---- Erinys ------------------------------------------------------------------------

@asset("erinys_fury", NEUTRAL, "Winged avenging Fury with a barbed whip and a crown of snakes, 2.2 m",
       (0.30, 0.17, 0.24), (0.92, 0.28, 0.14), 1.0)
def erinys_fury(m, A, B):
    w = W(m)
    for s in (-1, 1):  # legs, bare feet with talon toes
        w.chain(A, [(s * 0.14, 0.05, 0.05), (s * 0.15, 0.5, 0.0), (s * 0.15, 0.95, -0.02)], 0.07, 0.1, 6, ball=True)
        w.obox(A, (s * 0.14, 0.04, -0.05), (s * 0.14, 0.04, 0.28), 0.12, 0.08)
        w.cone(B, (s * 0.14, 0.05, 0.28), (s * 0.14, 0.02, 0.4), 0.04, 4)
    # tattered skirt, uneven strips
    w.limb(A, (0, 0.45, 0), (0, 1.1, 0), 0.34, 0.22, 8)
    for i in range(7):
        a = i * 2 * math.pi / 7
        w.cone(A, (0.28 * math.cos(a), 0.6, 0.28 * math.sin(a)), (0.32 * math.cos(a), 0.3 + 0.1 * _jit(i), 0.32 * math.sin(a)), 0.1, 4)
    w.ell(A, (0, 1.2, 0), (0.24, 0.22, 0.17))            # waist/chest
    w.ell(A, (0, 1.5, 0.02), (0.3, 0.26, 0.2), rot=(0.12, 0, 0))   # shoulders
    w.ell(B, (0, 1.38, 0.17), (0.2, 0.07, 0.05), rings=2, seg=6)   # red sash
    w.limb(A, (0, 1.7, 0.0), (0, 1.8, 0.04), 0.07, 0.06, 6)
    w.ell(A, (0, 1.92, 0.05), (0.14, 0.17, 0.15), rings=3, seg=8)  # head
    for s in (-1, 1):
        w.ell(B, (s * 0.06, 1.95, 0.18), (0.035, 0.025, 0.02), rings=2, seg=5)  # glowing eyes
        w.cone(B, (s * 0.1, 2.05, 0.03), (s * 0.2, 2.2, -0.02), 0.04, 4)       # little horns
    w.obox(B, (0, 1.82, 0.19), (0, 1.8, 0.2), 0.07, 0.04)                        # fanged mouth
    # snake hair
    for i in range(8):
        a = i * 2 * math.pi / 8 + 0.3
        ca, sa = math.cos(a), math.sin(a)
        p0 = (0.07 * ca, 2.05, 0.07 * sa - 0.02)
        pts = _arc(p0, (0.3 * ca, 2.3 + 0.1 * _jit(i), 0.3 * sa - 0.05), (0.38 * ca, 2.0 + 0.2 * _jit(i, 2), 0.38 * sa - 0.1), 4)
        w.chain(A, pts, 0.04, 0.025, 4)
        w.cone(B, pts[-1], _add3(pts[-1], (0.05 * ca, 0.0, 0.05 * sa + 0.07)), 0.025, 4)
    for s in (-1, 1):
        # arms: left clawed raised, right holds whip
        if s == 1:
            hand = (0.55, 1.75, 0.25)
        else:
            hand = (-0.5, 1.2, 0.4)
        w.chain(A, [(s * 0.3, 1.58, 0), (s * 0.42, 1.55, 0.1), hand], 0.065, 0.045, 6, ball=True)
        for q in (-0.03, 0, 0.03):
            w.cone(B, hand, (hand[0] + q * 2, hand[1] - 0.05, hand[2] + 0.12), 0.02, 4)
        # bat wings: bone arc (B) + membrane fan (A)
        sh = (s * 0.2, 1.55, -0.1)
        el = (s * 0.7, 2.05, -0.3)
        wr = (s * 1.05, 2.15, -0.1)
        w.limb(B, sh, el, 0.05, 0.04, 5)
        w.limb(B, el, wr, 0.04, 0.03, 5)
        tips = [(s * 1.05, 1.1, -0.3), (s * 0.85, 0.85, -0.45), (s * 0.6, 0.75, -0.5), (s * 0.3, 0.9, -0.5)]
        for t in tips:
            w.limb(B, wr if t[0] * s > 0.7 else el, t, 0.025, 0.015, 4, caps=False)
        for t0, t1 in zip([wr] + tips[:-1], tips):
            w.put(A, [(t0, t1, (s * 0.12, 1.4, -0.2)), (t0, (s * 0.12, 1.4, -0.2), t1)])
        w.put(A, [(sh, el, (s * 0.12, 1.4, -0.2)), (sh, (s * 0.12, 1.4, -0.2), el)])
        w.put(A, [(el, wr, tips[1]), (el, tips[1], wr)])
    # whip: handle then a coiled curve out on the ground in front
    w.limb(B, (0.55, 1.75, 0.25), (0.62, 1.7, 0.5), 0.03, 0.025, 5)
    pts = _arc((0.62, 1.7, 0.5), (0.95, 1.8, 1.3), (0.5, 0.06, 1.6), 7)
    pts += [(0.2, 0.05, 1.5), (0.1, 0.04, 1.15)]
    w.chain(B, pts, 0.03, 0.015, 4, caps_ends=True)
    w.cone(B, pts[-1], (0.1, 0.12, 1.0), 0.02, 4)
    _ground(m)


# ---- Charon ------------------------------------------------------------------------

@asset("charon_ferryman", NEUTRAL, "Hooded ferryman of the dead poling a small skiff, 2.4 m",
       (0.22, 0.24, 0.27), (0.45, 0.95, 0.80), 1.7)
def charon_ferryman(m, A, B):
    w = W(m)
    # skiff hull: stacked tapered slabs with raised prow and stern
    L = 3.2
    for k in range(8):
        z0 = -L / 2 + L * k / 8
        z1 = z0 + L / 8
        wd = 0.55 + 0.4 * math.sin(math.pi * (k + 0.5) / 8)
        lift0 = 0.2 + 0.5 * (abs(k - 3.5) / 3.5) ** 2
        w.obox(A, (0, 0.1 + lift0 * 0.2, z0), (0, 0.1 + lift0 * 0.2, z1), wd * 2, 0.12 + 0.1 * lift0, wd * 2, 0.12 + 0.1 * lift0)
        for s in (-1, 1):
            w.obox(A, (s * wd, 0.2, z0), (s * wd, 0.2 + 0.24 + 0.4 * lift0 * 0, z1), 0.1, 0.1, 0.1, 0.1)
            w.obox(A, (s * wd * 0.95, 0.18 + 0.22 * lift0, z0), (s * wd * 0.95, 0.18 + 0.22 * lift0, z1), 0.1, 0.34, 0.1, 0.34)
        w.obox(B, (s * wd * 1.0, 0.4 + 0.22 * lift0, z0), (s * wd * 1.0, 0.4 + 0.22 * lift0, z1), 0.07, 0.07, 0.07, 0.07)  # glowing gunwale trim
    w.limb(A, (0, 0.3, 1.55), (0, 0.9, 1.9), 0.09, 0.07, 5)   # curled prow
    w.limb(A, (0, 0.3, -1.55), (0, 0.8, -1.8), 0.09, 0.07, 5)  # stern
    w.ell(B, (0, 0.95, 1.92), (0.1, 0.1, 0.1), rings=2, seg=6)  # soul-lantern
    w.limb(A, (0, 0.9, 1.9), (0, 0.82, 1.92), 0.02, 0.02, 4)
    # ferryman, standing near the stern, facing +Z
    zf = -0.4
    base = 0.28
    for s in (-1, 1):
        w.limb(A, (s * 0.14, base, zf), (s * 0.16, base + 0.9, zf), 0.11, 0.14, 6)
    w.limb(A, (0, base + 0.8, zf), (0, base + 1.5, zf + 0.06), 0.34, 0.26, 8)    # robe
    w.ell(A, (0, base + 1.5, zf + 0.08), (0.32, 0.2, 0.22), rot=(0.25, 0, 0))     # hunched shoulders
    w.cone(A, (0, base + 1.85, zf + 0.25), (0, base + 2.1, zf + 0.35), 0.22, 7)    # hood peak
    w.ell(A, (0, base + 1.72, zf + 0.28), (0.24, 0.26, 0.26), rings=3, seg=8)      # hood
    w.ell(B, (0, base + 1.7, zf + 0.42), (0.14, 0.15, 0.06), rings=2, seg=6)       # glowing face void
    w.ell(B, (0, base + 1.5, zf + 0.12), (0.4, 0.05, 0.3), rings=2, seg=8)         # glowing cowl collar
    w.limb(B, (0, base + 1.2, zf + 0.28), (0, base + 0.15, zf + 0.34), 0.07, 0.07, 4)  # sash down front
    w.ell(B, (0, base + 0.1, zf), (0.38, 0.04, 0.3), rings=2, seg=8)               # robe hem band
    w.ell(B, (0, base + 1.99, zf + 0.3), (0.06, 0.06, 0.06), rings=2, seg=5)       # hood peak gem
    for s in (-1, 1):
        w.limb(B, (s * 0.2, base + 1.55, zf + 0.35), (s * 0.24, base + 1.95, zf + 0.5), 0.035, 0.035, 4)  # hood rim
    w.ell(A, (0, base + 1.72, zf + 0.46), (0.1, 0.1, 0.03), rings=2, seg=5)        # shadow nose
    # pole planted at the starboard side, gripped by both hands
    top = (0.6, 2.38, zf + 0.45)
    foot = (0.55, 0.22, zf + 1.35)
    w.limb(A, foot, top, 0.045, 0.04, 5)
    w.limb(B, top, (0.62, 2.2, zf + 0.5), 0.07, 0.07, 5)                           # pole band (B)
    w.cone(B, (0.55, 0.3, zf + 1.35), (0.55, 0.22, zf + 1.35), 0.08, 5)
    for s, hz in ((1, 0.0), (-1, 0.3)):
        hand = _lerp(foot, top, 0.65 + 0.15 * hz)
        w.chain(A, [(s * 0.34, base + 1.55, zf + 0.05), (s * 0.4 + 0.1 * (s > 0) , base + 1.35, zf + 0.35), hand], 0.065, 0.05, 6, ball=True)
        w.ell(B, hand, 0.06, rings=2, seg=5)
    # coin purse / oar rack: crossed oars on the hull
    w.limb(A, (-0.55, 0.45, 0.4), (-0.55, 0.5, 1.6), 0.03, 0.03, 4)
    # shift so the pole tip below the hull is ignored: pole dips under y=0, so clip by raising
    _ground(m)


# ---- Thanatos ----------------------------------------------------------------------

@asset("thanatos_death_winged", NEUTRAL, "Winged youth of gentle death in dark robes, torch pointing down, 2.4 m",
       (0.20, 0.20, 0.27), (0.55, 0.65, 1.0), 1.15)
def thanatos_death_winged(m, A, B):
    w = W(m)
    for s in (-1, 1):
        w.chain(A, [(s * 0.12, 0.0, 0.06), (s * 0.13, 0.4, 0.0), (s * 0.13, 0.85, 0.0)], 0.07, 0.09, 6, ball=True)
        w.obox(A, (s * 0.12, 0.0, -0.05), (s * 0.12, 0.0, 0.26), 0.11, 0.07)
    # long robe, flaring to the hem
    w.limb(A, (0, 0.0, 0), (0, 1.15, 0), 0.4, 0.21, 10)
    w.limb(A, (0, 1.15, 0), (0, 1.62, 0.02), 0.21, 0.3, 8)
    w.ell(B, (0, 1.12, 0.12), (0.23, 0.05, 0.19), rings=2, seg=8)     # sash
    w.ell(A, (0, 1.6, 0.02), (0.3, 0.14, 0.2))                         # shoulders
    w.limb(A, (0, 1.65, 0), (0, 1.76, 0.03), 0.08, 0.07, 6)
    w.ell(A, (0, 1.9, 0.05), (0.14, 0.17, 0.15), rings=3, seg=8)       # head
    for s in (-1, 1):
        w.ell(B, (s * 0.06, 1.92, 0.18), (0.03, 0.02, 0.02), rings=2, seg=5)  # pale eyes
    # hair swept back, short
    w.ell(A, (0, 1.97, -0.04), (0.16, 0.14, 0.16), rings=3, seg=8)
    # arms: right holds inverted torch, left hangs with open hand
    w.chain(A, [(0.3, 1.6, 0), (0.45, 1.35, 0.18), (0.5, 1.2, 0.45)], 0.065, 0.05, 6, ball=True)
    w.limb(A, (0.5, 1.4, 0.45), (0.5, 0.75, 0.45), 0.035, 0.03, 5)     # torch haft
    w.limb(B, (0.5, 0.75, 0.45), (0.5, 0.5, 0.45), 0.07, 0.11, 6)      # torch head
    w.cone(B, (0.5, 0.5, 0.45), (0.5, 0.12, 0.45), 0.11, 6)             # flame pointing down
    w.chain(A, [(-0.3, 1.6, 0), (-0.4, 1.3, 0.05), (-0.42, 1.0, 0.18)], 0.065, 0.05, 6, ball=True)
    # wings: tall, folded up behind and swept high
    for s in (-1, 1):
        root = (s * 0.2, 1.6, -0.12)
        tip = (s * 0.95, 2.3, -0.4)
        w.limb(A, root, tip, 0.06, 0.04, 5)
        for k in range(7):
            u = 0.15 + 0.85 * k / 6
            b = _lerp(root, tip, u)
            e = (b[0] + s * 0.25, b[1] - 1.55 + 0.12 * k, b[2] - 0.2 - 0.05 * k)
            w.obox(A, b, e, 0.22, 0.03, 0.1, 0.02)
        for k in range(3):  # accent edge feathers
            u = 0.45 + 0.25 * k
            b = _lerp(root, tip, u)
            w.obox(B, (b[0], b[1] + 0.02, b[2]), (b[0] + s * 0.2, b[1] - 0.45, b[2] - 0.05), 0.08, 0.02, 0.05, 0.015)
    _ground(m)


# ---- Hecate ------------------------------------------------------------------------

@asset("hecate_torchbearer", NEUTRAL, "Triple-faced goddess of crossroads holding two torches, 2.6 m",
       (0.25, 0.14, 0.32), (1.0, 0.55, 0.15), 0.95)
def hecate_torchbearer(m, A, B):
    w = W(m)
    w.limb(A, (0, 0.0, 0), (0, 1.3, 0), 0.52, 0.26, 10)              # long gown
    for i in range(8):                                                 # hem scallops
        a = i * math.pi / 4
        w.cone(A, (0.46 * math.cos(a), 0.2, 0.46 * math.sin(a)), (0.5 * math.cos(a), 0.0, 0.5 * math.sin(a)), 0.1, 4)
    w.ell(B, (0, 1.2, 0.0), (0.3, 0.05, 0.26), rings=2, seg=8)         # belt
    w.limb(A, (0, 1.3, 0), (0, 1.82, 0), 0.26, 0.34, 8)
    w.ell(A, (0, 1.8, 0), (0.4, 0.17, 0.26))                           # shoulders
    w.limb(A, (0, 1.9, 0), (0, 2.1, 0), 0.1, 0.09, 6)                  # neck
    # three clearly separate faces around one head, 120 degrees apart
    w.ell(A, (0, 2.3, 0), (0.26, 0.2, 0.26), rings=3, seg=8)            # shared skull core
    for k in range(3):
        a = k * 2 * math.pi / 3
        dx, dz = math.sin(a), math.cos(a)        # k=0 faces +Z
        px, pz = dz, -dx                          # sideways on the face
        cx, cz = 0.3 * dx, 0.3 * dz
        w.ell(A, (cx, 2.32, cz), (0.19, 0.26, 0.19), rings=3, seg=8)  # head
        w.ell(B, (cx + 0.13 * dx, 2.3, cz + 0.13 * dz), (0.16, 0.22, 0.08), rings=2, seg=6,
              rot=(0, a, 0))                                           # glowing mask plate
        for s_ in (-1, 1):
            ex, ez = cx + 0.2 * dx + 0.08 * s_ * px, cz + 0.2 * dz + 0.08 * s_ * pz
            w.ell(A, (ex, 2.36, ez), (0.045, 0.03, 0.03), rings=2, seg=5, rot=(0, a, 0))  # dark eye sockets
        w.cone(A, (cx + 0.15 * dx, 2.28, cz + 0.15 * dz), (cx + 0.27 * dx, 2.25, cz + 0.27 * dz), 0.045, 4)  # nose
        w.ell(A, (cx - 0.02 * dx, 2.5, cz - 0.02 * dz), (0.17, 0.1, 0.17), rings=2, seg=8)  # veil cap
        w.cone(B, (cx, 2.55, cz), (cx * 1.2, 2.85, cz * 1.2), 0.06, 4)  # crown spike per face
    # arms out with torches
    for s in (-1, 1):
        sh = (s * 0.38, 1.82, 0)
        hand = (s * 0.8, 1.7, 0.4)
        w.chain(A, [sh, (s * 0.62, 1.8, 0.15), hand], 0.08, 0.06, 6, ball=True)
        w.ell(A, (s * 0.58, 1.65, 0.1), (0.14, 0.2, 0.12))   # sleeve flare
        w.limb(A, (s * 0.8, 1.45, 0.4), (s * 0.82, 2.1, 0.42), 0.04, 0.035, 5)  # torch haft
        w.limb(B, (s * 0.82, 2.1, 0.42), (s * 0.83, 2.3, 0.43), 0.06, 0.09, 6)  # cup
        w.cone(B, (s * 0.83, 2.3, 0.43), (s * 0.85, 2.62, 0.44), 0.1, 6)  # flame
    _ground(m)
    # keep flames within ~2.6: scale handled by design
    


# ---- Cerberus pup ------------------------------------------------------------------

@asset("cerberus_pup", NEUTRAL, "Small three-headed hound pup with oversized paws and an ember mane, 0.9 m",
       (0.18, 0.13, 0.12), (1.0, 0.45, 0.12), 0.55)
def cerberus_pup(m, A, B):
    w = W(m)
    w.ell(A, (0, 0.5, -0.1), (0.26, 0.24, 0.42), rings=4, seg=8)      # body
    w.ell(A, (0, 0.55, 0.22), (0.26, 0.26, 0.22))                      # chest
    for s in (-1, 1):
        for z, big in ((0.28, 1.0), (-0.35, 0.9)):
            w.chain(A, [(s * 0.17, 0.5, z), (s * 0.19, 0.12, z + 0.04)], 0.1, 0.07, 6)
            w.ell(A, (s * 0.19, 0.08, z + 0.07), (0.1 * big, 0.08, 0.15 * big), rings=3, seg=7)  # fat paw
            for q in (-0.04, 0.04):
                w.cone(B, (s * 0.19 + q, 0.06, z + 0.2), (s * 0.19 + q, 0.02, z + 0.27), 0.022, 4)
    # tail: stubby with ember tip
    w.chain(A, [(0, 0.62, -0.5), (0, 0.72, -0.65), (0.0, 0.8, -0.7)], 0.07, 0.04, 5)
    w.cone(B, (0, 0.8, -0.68), (0, 0.9, -0.78), 0.05, 5)
    w.ell(A, (0, 0.68, 0.32), (0.13, 0.2, 0.12), rot=(0.4, 0, 0))     # shoulder hump to neck base
    # three heads on short necks: centre up front, two flanking
    heads = [((0.0, 0.88, 0.5), 0.0, 1.0), ((-0.22, 0.8, 0.44), -0.5, 0.85), ((0.22, 0.8, 0.44), 0.5, 0.85)]
    for i, (p, yaw, sc) in enumerate(heads):
        w.chain(A, [(p[0] * 0.3, 0.62, 0.28), (p[0] * 0.7, 0.72, 0.38), (p[0], p[1] - 0.05, p[2] - 0.06)], 0.1, 0.085, 6, ball=True)
        h = W(m, p, yaw, sc)
        h.ell(A, (0, 0.0, 0), (0.15, 0.13, 0.15), rings=3, seg=8)
        h.obox(A, (0, -0.02, 0.1), (0, -0.03, 0.3), 0.14, 0.1, 0.09, 0.07)       # snout
        h.obox(A, (0, -0.07, 0.1), (0, -0.1 - 0.02 * (i == 0), 0.27), 0.1, 0.03, 0.07, 0.03)  # lower jaw
        h.ell(B, (0, 0.01, 0.31), (0.035, 0.025, 0.025), rings=2, seg=5)         # nose
        for s in (-1, 1):
            h.ell(B, (s * 0.07, 0.06, 0.12), (0.032, 0.03, 0.02), rings=2, seg=5)  # glowing eyes
            h.cone(A, (s * 0.1, 0.09, -0.02), (s * 0.19, 0.0, -0.06), 0.07, 4)   # floppy ears
            h.cone(B, (s * 0.04, -0.06, 0.25), (s * 0.04, -0.12, 0.25), 0.02, 4)  # fangs
        h.cone(B, (0, 0.12, -0.02), (0, 0.19, -0.1), 0.03, 4)                    # ember tuft
    _ground(m)


# ---- Lernaean swamp leech ----------------------------------------------------------

@asset("lernaean_swamp_leech", NEUTRAL, "Giant ridged swamp leech arching its body, ring mouth of teeth, 3 m long",
       (0.26, 0.30, 0.17), (0.90, 0.72, 0.25), 1.6)
def lernaean_swamp_leech(m, A, B):
    w = W(m)
    N = 12
    L = 3.0
    pts = []
    for k in range(N + 1):
        t = k / N
        z = -L / 2 + L * t
        y = 0.22 + 0.62 * math.sin(math.pi * t) ** 0.8 + 0.08 * math.sin(3 * math.pi * t)
        x = 0.12 * math.sin(2 * math.pi * t)
        pts.append((x, y, z))
    def rad(t):
        return 0.14 + 0.34 * math.sin(math.pi * min(1, t * 1.05 + 0.02)) ** 0.7
    for k in range(N):
        t0, t1 = k / N, (k + 1) / N
        w.limb(A, pts[k], pts[k + 1], rad(t0), rad(t1), 8, caps=(k == 0))
        w.ell(A, pts[k + 1], (rad(t1) * 1.12, rad(t1) * 1.05, rad(t1) * 1.12), rings=3, seg=8)
        if k % 2 == 0:   # accent stripe ridge along the back
            c = pts[k + 1]
            w.obox(B, (c[0], c[1] + rad(t1) * 1.0, c[2] - 0.12), (c[0], c[1] + rad(t1) * 1.04, c[2] + 0.12), 0.12, 0.05, 0.12, 0.05)
    # tail sucker, flat disc planted on the ground
    w.ell(A, (pts[0][0], 0.16, pts[0][2] - 0.05), (0.3, 0.16, 0.3), rings=3, seg=8)
    # head end: sucker mouth ring facing forward, slightly raised
    h = pts[-1]
    hp = (h[0], 0.5, h[2] + 0.18)
    w.limb(A, h, hp, 0.2, 0.3, 8)
    for i in range(10):
        a = i * 2 * math.pi / 10
        ca, sa = math.cos(a), math.sin(a)
        w.cone(B, (hp[0] + 0.26 * ca, hp[1] + 0.26 * sa, hp[2] + 0.05), (hp[0] + 0.12 * ca, hp[1] + 0.12 * sa, hp[2] + 0.2), 0.05, 4)
    w.ell(A, (hp[0], hp[1], hp[2] + 0.06), (0.14, 0.14, 0.08), rings=2, seg=6)
    # small eye spots
    for s in (-1, 1):
        w.ell(B, (hp[0] + s * 0.2, hp[1] + 0.2, hp[2] - 0.1), 0.04, rings=2, seg=5)
    _ground(m)
