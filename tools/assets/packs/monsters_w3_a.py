"""Monsters W3-A: variant roaming legends (champion Minotaur, elder Lion, enraged Bull, cracked Talos).

Builders face +Z. Reuses the limb/ell/chain/ground helpers from monsters_a.
"""
import math

from registry import asset
from packs.monsters_a import limb, chain, ell, ground

NEUTRAL = "neutral"


def _flame(m, B, base, h, r=0.14, lean=(0.0, 0.0), seg=4):
    """A small flame tongue: curved two-segment spike."""
    mid = (base[0] + lean[0] * 0.4, base[1] + h * 0.55, base[2] + lean[1] * 0.4)
    tip = (base[0] + lean[0], base[1] + h, base[2] + lean[1])
    limb(m, B, base, mid, r, r * 0.65, seg)
    limb(m, B, mid, tip, r * 0.65, 0.0, seg)


# ---- Minotaur champion -------------------------------------------------------------

@asset("minotaur_champion", NEUTRAL, "Labyrinth guard: armoured Minotaur champion wielding a double axe",
       (0.34, 0.22, 0.16), (0.85, 0.62, 0.22), 1.3)
def minotaur_champion(m, A, B):
    for s in (-1, 1):
        x = s * 0.55
        # digitigrade leg: thigh forward, shin back, cannon forward, hoof
        limb(m, A, (x, 2.2, -0.05), (x * 1.1, 1.35, 0.35), 0.4, 0.3, 7)
        ell(m, A, (x * 1.1, 1.35, 0.4), 0.3, 0.3, 0.3, 3, 7)
        limb(m, A, (x * 1.1, 1.35, 0.4), (x * 1.1, 0.5, 0.05), 0.28, 0.2, 7)
        limb(m, A, (x * 1.1, 0.5, 0.05), (x * 1.1, 0.12, 0.35), 0.2, 0.22, 6)
        m.box(B, (x * 1.1, 0, 0.35), (0.42, 0.2, 0.55))                     # bronze hoof
        m.box(B, (x * 1.1, 0.75, 0.4), (0.4, 0.55, 0.14), rot=(0.2, 0, 0))  # greave
        # shoulder pauldron and arm
        ell(m, B, (s * 1.15, 3.55, 0), 0.5, 0.36, 0.5, 3, 8)
        m.box(B, (s * 1.2, 3.5, 0), (0.7, 0.1, 0.8), rot=(0, 0, s * -0.35))
        for k in range(3):
            limb(m, B, (s * (1.3 + 0.0 * k), 3.75 + 0.0, -0.2 + 0.2 * k), (s * 1.4, 4.0, -0.2 + 0.2 * k), 0.07, 0.0, 4)  # spikes
    # pelvis, belt, loincloth
    ell(m, A, (0, 2.3, 0), 0.85, 0.35, 0.5, 3, 8)
    m.box(B, (0, 2.35, 0), (1.5, 0.22, 0.95))
    m.box(A, (0, 1.35, 0.48), (0.75, 0.95, 0.1), rot=(-0.08, 0, 0))
    m.box(B, (0, 1.3, 0.55), (0.18, 0.18, 0.06), rot=(0, 0, 0.78))
    # torso (broad), breastplate
    ell(m, A, (0, 3.0, 0), 0.95, 0.8, 0.58, 4, 10)
    ell(m, B, (0, 3.1, 0.2), 0.8, 0.6, 0.5, 3, 8)
    m.box(B, (0, 2.55, 0.32), (1.4, 0.12, 0.5))
    m.box(B, (0, 2.8, 0.36), (1.3, 0.1, 0.5))
    m.box(B, (0, 3.5, -0.05), (1.05, 0.3, 0.7))
    # arms: both hands on the axe haft in front, right side
    haft_x, haft_z = 0.7, 1.15
    for s in (-1, 1):
        sh = (s * 1.15, 3.35, 0.05)
        el = (s * 1.3, 2.75, 0.45)
        hand = (haft_x - s * 0.02 + (0.05 if s < 0 else 0), 2.55 + (0.35 if s < 0 else 0), haft_z)
        limb(m, A, sh, el, 0.34, 0.28, 7)
        limb(m, A, el, hand, 0.28, 0.24, 7)
        ell(m, A, hand, 0.2, 0.2, 0.2, 2, 6)
        limb(m, B, el, tuple(el[i] * 0.55 + hand[i] * 0.45 for i in range(3)), 0.3, 0.3, 6)  # vambrace
    # neck and bull head with helm
    limb(m, A, (0, 3.55, 0.05), (0, 3.85, 0.45), 0.5, 0.42, 8)
    ell(m, A, (0, 3.85, 0.65), 0.42, 0.4, 0.48, 3, 8)
    limb(m, A, (0, 3.8, 0.8), (0, 3.62, 1.3), 0.33, 0.26, 8, 0.85)
    ell(m, A, (0, 3.6, 1.32), 0.27, 0.21, 0.2, 2, 8)
    for s in (-1, 1):
        ell(m, B, (s * 0.1, 3.58, 1.5), 0.05, 0.05, 0.04, 2, 4)                     # nostril rings
        ell(m, B, (s * 0.2, 3.97, 0.98), 0.08, 0.06, 0.06, 2, 5)                    # eyes
        limb(m, A, (s * 0.38, 3.95, 0.5), (s * 0.78, 4.0, 0.42), 0.1, 0.0, 4)       # ears
        chain(m, B, [(s * 0.34, 4.12, 0.62), (s * 0.78, 4.28, 0.58), (s * 0.95, 4.6, 0.6), (s * 0.78, 4.85, 0.7)],
              [0.12, 0.1, 0.08, 0.0])                                                # horns, banded
        m.box(B, (s * 0.2, 3.92, 0.95), (0.12, 0.12, 0.14))
    m.box(B, (0, 4.05, 0.85), (0.14, 0.35, 0.7), rot=(0.12, 0, 0))                   # helm crest
    ell(m, B, (0, 3.65, 1.36), 0.05, 0.1, 0.04, 2, 4)                                # nose ring
    # double axe (labrys) planted at the side
    limb(m, B, (haft_x, 0.0, haft_z), (haft_x, 4.1, haft_z), 0.07, 0.07, 6)
    m.box(B, (haft_x, 0, haft_z), (0.18, 0.18, 0.18))
    for s in (-1, 1):
        ell(m, B, (haft_x + s * 0.42, 3.75, haft_z), 0.5, 0.42, 0.045, 3, 8, rot=(0, 0, s * 0.25))
        m.box(B, (haft_x + s * 0.2, 3.65, haft_z), (0.3, 0.2, 0.1))
    limb(m, B, (haft_x, 4.0, haft_z), (haft_x, 4.4, haft_z), 0.09, 0.0, 5)
    limb(m, B, (haft_x, 3.1, haft_z), (haft_x, 2.9, haft_z), 0.1, 0.1, 6)
    # tail
    chain(m, A, [(0, 2.2, -0.45), (0, 1.5, -0.85), (0, 0.9, -0.75)], [0.14, 0.1, 0.08], 5)
    ell(m, B, (0, 0.8, -0.72), 0.12, 0.2, 0.12, 2, 5)
    ground(m)
    k = 0.88                                                           # bring to ~4.2 m
    for mat, ts in m.tris.items():
        m.tris[mat] = [tuple((v[0] * k, v[1] * k, v[2] * k) for v in t) for t in ts]


# ---- Nemean Lion, elder ---------------------------------------------------------------

@asset("nemean_lion_elder", NEUTRAL, "Elder Nemean Lion: scarred, grey-maned old stalker with bronze claws",
       (0.58, 0.54, 0.46), (0.78, 0.48, 0.14), 1.5)
def nemean_lion_elder(m, A, B):
    # gaunt body, pitched forward in a low stalk
    ell(m, A, (0, 1.2, -0.1), 0.5, 0.55, 1.2, 4, 10, rot=(0.12, 0, 0))
    ell(m, A, (0, 1.2, -1.0), 0.48, 0.55, 0.55, 3, 8)                  # hips
    ell(m, A, (0, 1.65, 0.45), 0.5, 0.45, 0.55, 3, 8)                  # hunched shoulder
    for i in range(5):                                                 # visible ribs and spine knobs
        z = 0.4 - i * 0.28
        for s in (-1, 1):
            limb(m, B, (s * 0.38, 1.35 - 0.02 * i, z), (s * 0.5, 1.0 - 0.02 * i, z - 0.08), 0.035, 0.03, 4)
        ell(m, A, (0, 1.78 - 0.05 * i, z), 0.09, 0.07, 0.09, 2, 5)
    # legs with bronze claws
    for z, front in ((0.55, True), (-1.0, False)):
        for s in (-1, 1):
            x = s * 0.36
            zz = z + (0.15 if s > 0 and front else 0)
            limb(m, A, (x, 1.2, z), (x, 0.4, zz + 0.05), 0.27, 0.15, 6)
            limb(m, A, (x, 0.4, zz + 0.05), (x, 0.08, zz + 0.12), 0.15, 0.14, 6)
            m.box(A, (x, 0, zz + 0.25), (0.28, 0.14, 0.4))
            for c in (-1, 0, 1):
                limb(m, B, (x + c * 0.08, 0.1, zz + 0.45), (x + c * 0.1, 0.0, zz + 0.66), 0.035, 0.0, 4)
    # shaggy grey mane built from layered shells and tufts
    ell(m, A, (0, 1.65, 0.95), 0.85, 0.85, 0.6, 4, 10)
    ell(m, A, (0, 1.2, 0.7), 0.6, 0.6, 0.5, 3, 8)
    ell(m, A, (0, 1.85, 0.5), 0.55, 0.5, 0.6, 3, 8)
    for i in range(10):
        a = 2 * math.pi * i / 10 + 0.3
        r = 0.78 + 0.1 * math.sin(i * 2.3)
        base = (math.cos(a) * r * 0.9, 1.65 + math.sin(a) * r * 0.9, 0.95)
        tip = (math.cos(a) * (r + 0.2), 1.65 + math.sin(a) * (r + 0.2), 0.6 - 0.2 * math.sin(i * 1.7))
        if 0.3 < tip[1] < 2.3:
            limb(m, A, base, tip, 0.14, 0.0, 4)
    # head, lowered
    ell(m, A, (0, 1.55, 1.55), 0.3, 0.3, 0.34, 3, 8)
    limb(m, A, (0, 1.5, 1.7), (0, 1.3, 2.1), 0.22, 0.17, 6, 0.8)
    limb(m, A, (0, 1.25, 1.75), (0, 1.1, 2.05), 0.14, 0.1, 5)          # lower jaw
    for s in (-1, 1):
        ell(m, B, (s * 0.14, 1.62, 1.82), 0.05, 0.04, 0.04, 2, 5)      # glinting eyes
        limb(m, B, (s * 0.07, 1.28, 2.05), (s * 0.07, 1.1, 2.07), 0.035, 0.0, 4)  # fangs
    limb(m, A, (-0.22, 1.82, 1.5), (-0.28, 2.0, 1.48), 0.1, 0.0, 4)   # ear
    limb(m, A, (0.22, 1.8, 1.5), (0.3, 1.9, 1.48), 0.1, 0.03, 4)      # torn ear stub
    # scars: pale gouges across face and flank
    for i in range(3):
        limb(m, B, (0.21, 1.72 - 0.05 * i, 1.72 + 0.1 * i), (0.27, 1.45 - 0.05 * i, 1.85 + 0.1 * i), 0.018, 0.018, 3)
    for i in range(3):
        m.box(B, (0.5, 1.15 + 0.12 * i, -0.4 - 0.1 * i), (0.04, 0.5, 0.05), rot=(0.4, 0, 0.0))
    # tail
    chain(m, A, [(0, 1.3, -1.45), (0, 1.0, -2.0), (0, 1.15, -2.45)], [0.1, 0.08, 0.07], 5)
    ell(m, A, (0, 1.2, -2.55), 0.13, 0.15, 0.22, 2, 6)
    ground(m)


# ---- Cretan Bull, enraged --------------------------------------------------------------

@asset("cretan_bull_enraged", NEUTRAL, "Enraged Cretan Bull in full charge, head down, fire streaming from horns and spine",
       (0.30, 0.17, 0.12), (1.0, 0.42, 0.06), 2.0)
def cretan_bull_enraged(m, A, B):
    ell(m, A, (0, 1.85, -0.2), 0.9, 0.85, 1.6, 5, 10, rot=(0.14, 0, 0))   # barrel pitched forward
    ell(m, A, (0, 2.3, 0.85), 0.9, 0.8, 0.8, 4, 8)                       # shoulder hump
    ell(m, A, (0, 1.9, -1.4), 0.75, 0.7, 0.6, 4, 8)                      # haunch
    # front legs: left reaching, right tucked
    limb(m, A, (-0.55, 1.7, 1.1), (-0.5, 1.0, 1.85), 0.36, 0.24, 6)
    limb(m, A, (-0.5, 1.0, 1.85), (-0.5, 0.1, 1.95), 0.24, 0.25, 6)
    m.box(B, (-0.5, 0, 2.05), (0.4, 0.16, 0.5))
    limb(m, A, (0.55, 1.7, 1.0), (0.55, 1.15, 1.7), 0.36, 0.24, 6)
    limb(m, A, (0.55, 1.15, 1.7), (0.55, 0.75, 1.15), 0.24, 0.22, 6)
    m.box(B, (0.55, 0.62, 1.1), (0.38, 0.16, 0.46), rot=(-0.7, 0, 0))
    # hind legs: left planted pushing, right fully extended behind
    limb(m, A, (-0.55, 1.8, -1.4), (-0.55, 1.0, -2.1), 0.4, 0.22, 6)
    limb(m, A, (-0.55, 1.0, -2.1), (-0.55, 0.12, -1.6), 0.22, 0.24, 6)
    m.box(B, (-0.55, 0, -1.5), (0.4, 0.16, 0.5))
    limb(m, A, (0.55, 1.8, -1.45), (0.55, 1.5, -2.45), 0.4, 0.22, 6)
    limb(m, A, (0.55, 1.5, -2.45), (0.55, 0.75, -3.15), 0.22, 0.2, 6)
    m.box(B, (0.55, 0.65, -3.2), (0.38, 0.16, 0.48), rot=(0.9, 0, 0))
    # neck sweeping down, head lowered between the forelegs
    limb(m, A, (0, 2.3, 1.4), (0, 1.8, 2.3), 0.75, 0.55, 8)
    ell(m, A, (0, 1.45, 2.65), 0.5, 0.48, 0.6, 3, 8)
    limb(m, A, (0, 1.4, 2.8), (0, 0.95, 3.4), 0.38, 0.3, 8, 0.9)
    ell(m, A, (0, 0.9, 3.45), 0.3, 0.24, 0.25, 2, 8)
    for s in (-1, 1):
        # horns sweep out and forward, tips levelled at the target
        chain(m, B, [(s * 0.4, 1.8, 2.5), (s * 1.0, 1.95, 2.7), (s * 1.4, 2.0, 3.35), (s * 1.0, 1.85, 4.05)],
              [0.18, 0.15, 0.1, 0.0])
        ell(m, B, (s * 0.3, 1.6, 3.05), 0.1, 0.08, 0.1, 2, 5)            # furious eyes
        ell(m, A, (s * 0.62, 1.75, 2.35), 0.1, 0.18, 0.28, 3, 5, rot=(0, 0, s * 0.8))
        _flame(m, B, (s * 1.0, 1.85, 4.05), 0.7, 0.1, (0.0, 0.5))        # fire at horn tips
        _flame(m, B, (s * 0.12, 0.85, 3.7), 0.4, 0.09, (0.0, 0.35))      # snorted fire
    # flame mane along the spine, streaming back
    for i in range(7):
        z = 1.3 - i * 0.55
        y = 3.0 - 0.1 * i
        _flame(m, B, (0, y, z), 0.7 - 0.04 * i, 0.16 - 0.01 * i, (0, -0.55))
    # tail whipping up and back, ending in a flame
    chain(m, A, [(0, 2.2, -1.9), (0, 2.7, -2.5), (0, 2.8, -3.2)], [0.13, 0.1, 0.07], 5)
    _flame(m, B, (0, 2.8, -3.2), 0.6, 0.16, (0, -0.4))
    # ember hooves on the planted feet
    for (x, z) in ((-0.5, 1.95), (-0.55, -1.6)):
        _flame(m, B, (x, 0.15, z - 0.3), 0.35, 0.08, (0, -0.3))
    ground(m)


# ---- Talos, cracked ---------------------------------------------------------------------

@asset("talos_cracked", NEUTRAL, "Damaged Talos: left arm torn off, cracked bronze plating leaking glowing ichor",
       (0.46, 0.38, 0.22), (1.0, 0.78, 0.18), 2.3)
def talos_cracked(m, A, B):
    for s in (-1, 1):
        x = s * 1.1
        m.box(A, (x, 0, 0.35), (1.3, 0.55, 2.3))
        limb(m, A, (x, 0.5, 0), (x, 3.5, 0), 0.75, 0.6, 8)
        ell(m, A, (x, 3.6, 0.05), 0.75, 0.6, 0.75, 3, 8)
        limb(m, A, (x, 3.6, 0), (x, 5.0, 0), 0.8, 0.95, 8)
        m.box(A, (x, 1.2, 0.7), (0.9, 1.2, 0.18))
    # cracks: glowing ichor seams in the shin, knee and thigh
    for i in range(4):
        m.box(B, (1.1 + 0.05 * (i % 2), 0.9 + 0.55 * i, 0.82), (0.07, 0.5, 0.06), rot=(0, 0, 0.5 * (-1) ** i))
    m.box(B, (-1.1, 3.0, 0.62), (0.08, 0.7, 0.08), rot=(0, 0, 0.3))
    m.box(B, (-1.0, 4.1, 0.72), (0.08, 0.6, 0.08), rot=(0, 0, -0.4))
    ell(m, B, (-1.1, 3.6, 0.78), 0.3, 0.14, 0.12, 2, 6)                # exposed knee core
    # missing plate on the left shin reveals ichor channel
    m.box(B, (-1.1, 1.3, 0.62), (0.22, 1.0, 0.1))
    # pelvis, waist, chest
    m.box(A, (0, 4.6, 0), (3.5, 1.1, 2.0))
    m.box(A, (0, 5.5, 0), (3.2, 1.3, 1.9), rot=(0, 0, 0.04))
    limb(m, A, (0, 6.0, 0), (0.1, 7.9, 0.1), 2.0, 2.3, 8, 0.65)
    for yy in (6.4, 7.0):
        m.box(A, (0, yy, 1.45), (3.6, 0.12, 0.18))
    # chest breach: a split and a glowing wound
    ell(m, B, (-0.4, 7.0, 1.25), 0.55, 0.9, 0.2, 3, 8, rot=(0, 0, 0.2))
    for i in range(5):
        m.box(B, (-0.4 + 0.35 * math.sin(i * 1.7), 6.3 + 0.35 * i, 1.5), (0.07, 0.5, 0.06), rot=(0, 0, 0.7 * math.sin(i * 2.1)))
    m.box(A, (0.55, 7.55, 1.45), (0.9, 0.15, 0.2), rot=(0, 0, 0.4))   # peeled plate lip
    # right arm intact, hanging heavy
    s = 1
    ell(m, A, (s * 2.6, 7.7, 0), 0.85, 0.7, 0.85, 3, 8)
    limb(m, A, (s * 2.6, 7.6, 0), (s * 2.9, 5.2, 0.2), 0.62, 0.55, 8)
    limb(m, A, (s * 2.9, 5.2, 0.2), (s * 2.9, 3.4, 0.9), 0.55, 0.5, 8)
    ell(m, A, (s * 2.9, 3.0, 1.0), 0.6, 0.55, 0.6, 3, 8)
    m.box(B, (2.9, 6.4, 0.55), (0.07, 0.8, 0.06), rot=(0.2, 0, 0.3))
    # left arm: ragged stump, ichor pouring down
    ell(m, A, (-2.6, 7.7, 0), 0.85, 0.7, 0.85, 3, 8)
    limb(m, A, (-2.6, 7.6, 0), (-2.75, 6.7, 0.1), 0.62, 0.5, 8)
    ell(m, B, (-2.78, 6.65, 0.1), 0.42, 0.2, 0.42, 2, 8)
    for j, a in enumerate((0.3, 1.9, 3.6, 5.2)):                      # jagged torn rim
        limb(m, A, (-2.78 + 0.35 * math.cos(a), 6.7, 0.1 + 0.35 * math.sin(a)),
             (-2.78 + 0.3 * math.cos(a), 7.1 + 0.15 * (j % 2), 0.1 + 0.3 * math.sin(a)), 0.1, 0.0, 4)
    chain(m, B, [(-2.78, 6.6, 0.1), (-2.8, 4.8, 0.25), (-2.8, 2.6, 0.3), (-2.8, 0.3, 0.3)], [0.12, 0.09, 0.07, 0.06], 5)
    ell(m, B, (-2.8, 0.0, 0.3), 0.8, 0.12, 0.8, 2, 8)                 # ichor puddle (clamped to ground)
    # neck and head, dented and tilted
    limb(m, A, (0, 7.9, 0), (0.1, 8.3, 0.15), 0.6, 0.55, 8)
    ell(m, A, (0.15, 8.55, 0.2), 0.7, 0.55, 0.7, 3, 8, rot=(0, 0, -0.18))
    m.box(A, (0.2, 8.9, 0.2), (0.14, 0.4, 1.0), rot=(0, 0, -0.18))
    m.box(A, (0.15, 8.4, 0.72), (0.7, 0.12, 0.12), rot=(0, 0, -0.18))
    ell(m, B, (-0.08, 8.45, 0.78), 0.14, 0.07, 0.05, 2, 5)           # one eye glows
    m.box(B, (0.3, 8.75, 0.7), (0.07, 0.5, 0.06), rot=(0, 0, 0.4))   # crack across face
    ell(m, A, (0.4, 8.45, 0.8), 0.1, 0.1, 0.05, 2, 5)                # dead eye
    # ankle bolt, leaking
    ell(m, B, (1.1, 0.95, 0.72), 0.32, 0.32, 0.22, 3, 8)
    # rubble at foot
    for (x, z, sz) in ((-2.2, 1.4, 0.35), (2.0, -1.5, 0.3), (-1.6, -1.6, 0.25)):
        m.box(A, (x, 0, z), (sz * 1.6, sz, sz * 1.2), rot=(0, 0.5, 0))
    ground(m)
