"""Monsters W3 E: Colchian and heroic-age neutrals. Neutral faction, builders face +Z."""
import math

from packs.monsters_b import W, _ground, _bez, _jit, _norm, _sub, _add3, _mul
from registry import asset

NEUTRAL = "neutral"


def _ring_pts(r, y, n, a0=0.0):
    return [(r * math.cos(a0 + 2 * math.pi * i / n), y, r * math.sin(a0 + 2 * math.pi * i / n)) for i in range(n)]


# ---- Bronze automaton guard ------------------------------------------------------

@asset("bronze_automaton_guard", NEUTRAL, "Hephaestus bronze automaton with spear and riveted round shield",
       (0.60, 0.40, 0.20), (1.0, 0.62, 0.15), 0.8)
def bronze_automaton_guard(m, A, B):
    w = W(m)
    for s in (-1, 1):
        w.limb(A, (s * 0.2, 0.08, 0.0), (s * 0.22, 0.6, 0.02), 0.13, 0.11, 6)       # shin
        w.limb(A, (s * 0.22, 0.6, 0.02), (s * 0.2, 1.1, 0.0), 0.13, 0.16, 6)         # thigh
        w.obox(A, (s * 0.2, 0.0, 0.1), (s * 0.2, 0.1, 0.25), 0.22, 0.12, 0.24, 0.16)  # foot
        w.ell(B, (s * 0.22, 0.6, 0.06), 0.1, rings=2, seg=6)                          # knee joint glow
    w.obox(A, (0, 1.05, 0), (0, 1.25, 0), 0.5, 0.3)                                   # hips
    w.obox(A, (0, 1.2, 0), (0, 1.8, 0), 0.62, 0.38, 0.8, 0.46)                        # chest
    w.obox(B, (0, 1.3, 0.2), (0, 1.55, 0.22), 0.36, 0.04, 0.26, 0.04)                 # furnace grate
    for s in (-1, 1):
        w.ell(A, (s * 0.5, 1.75, 0), (0.2, 0.15, 0.2), rings=3, seg=6)                # pauldrons
        w.limb(A, (s * 0.5, 1.7, 0), (s * 0.58, 1.3, 0.1), 0.12, 0.1, 6)
    w.limb(A, (0.58, 1.3, 0.1), (0.5, 1.2, 0.5), 0.1, 0.09, 6)                         # right fore-arm
    w.limb(A, (-0.58, 1.3, 0.1), (-0.62, 1.3, 0.4), 0.1, 0.09, 6)
    w.ell(B, (0.5, 1.2, 0.55), 0.09, rings=2, seg=5)
    w.limb(A, (0, 1.8, 0), (0, 1.9, 0.02), 0.12, 0.1, 6)                              # neck
    w.ell(A, (0, 2.0, 0.03), (0.17, 0.2, 0.19), rings=3, seg=8)                       # head
    w.obox(A, (0, 2.0, 0.0), (0, 2.25, -0.05), 0.07, 0.4, 0.05, 0.3)                  # helmet crest ridge
    for s in (-1, 1):
        w.ell(B, (s * 0.08, 2.02, 0.19), (0.05, 0.03, 0.03), rings=2, seg=5)          # eyes
    # spear
    w.limb(A, (0.5, 0.0, 0.5), (0.5, 2.6, 0.5), 0.035, 0.035, 5)
    w.cone(B, (0.5, 2.45, 0.5), (0.5, 2.9, 0.5), 0.09, 5)
    # round shield on left arm
    sh = (-0.62, 1.3, 0.38)  # on the fore-arm
    w.limb(A, (sh[0], sh[1], sh[2]), (sh[0], sh[1], sh[2] + 0.1), 0.5, 0.48, 12)
    w.ell(B, (sh[0], sh[1], sh[2] + 0.12), (0.14, 0.14, 0.08), rings=2, seg=6)        # boss
    for i in range(8):
        a = i * math.pi / 4
        w.ell(B, (sh[0] + 0.4 * math.cos(a), sh[1] + 0.4 * math.sin(a), sh[2] + 0.1), 0.04, rings=2, seg=4)  # rivets
    _ground(m)


# ---- Colchian bulls (fire) -------------------------------------------------------

@asset("colchian_bulls_fire", NEUTRAL, "Bronze-hoofed fire-breathing bull of Colchis",
       (0.45, 0.30, 0.20), (1.0, 0.45, 0.08), 1.3)
def colchian_bulls_fire(m, A, B):
    w = W(m)
    w.ell(A, (0, 1.35, -0.1), (0.62, 0.6, 1.05), rings=4, seg=8)                     # barrel
    w.ell(A, (0, 1.55, 0.7), (0.65, 0.65, 0.55), rings=4, seg=8)                     # shoulder hump
    w.ell(A, (0, 1.3, -0.95), (0.5, 0.5, 0.45), rings=3, seg=8)                      # haunch
    for sx in (-1, 1):
        for z, fwd in ((0.65, True), (-0.9, False)):
            top = (sx * 0.38, 1.05, z)
            kn = (sx * 0.36, 0.55, z + (0.05 if fwd else -0.12))
            w.limb(A, top, kn, 0.2, 0.12, 6)
            w.limb(A, kn, (sx * 0.36, 0.2, z + (0.02 if fwd else 0.0)), 0.12, 0.1, 6)
            w.limb(B, (sx * 0.36, 0.2, z), (sx * 0.36, 0.0, z), 0.13, 0.15, 6)         # bronze hoof
    # neck and head, lowered
    w.limb(A, (0, 1.7, 0.9), (0, 1.55, 1.45), 0.42, 0.34, 7)
    w.ell(A, (0, 1.5, 1.6), (0.3, 0.32, 0.38), rings=3, seg=8)
    w.obox(A, (0, 1.45, 1.7), (0, 1.25, 2.1), 0.36, 0.34, 0.3, 0.28)                 # muzzle
    w.ell(B, (0, 1.25, 2.12), (0.2, 0.08, 0.06), rings=2, seg=6)                     # nose ring / flame
    for s in (-1, 1):
        w.chain(B, [(s * 0.25, 1.7, 1.5), (s * 0.6, 1.8, 1.55), (s * 0.78, 2.15, 1.7), (s * 0.55, 2.4, 1.85)], 0.09, 0.02, 5)  # horns
        w.ell(A, (s * 0.3, 1.65, 1.35), (0.16, 0.05, 0.1), rot=(0, 0, s * 0.6), rings=2, seg=5)  # ears
        w.ell(B, (s * 0.22, 1.6, 1.88), 0.05, rings=2, seg=5)                          # eyes
    # flame breath
    for i in range(5):
        k = i / 4
    w.cone(B, (0, 1.22, 2.2), (0.0, 1.3, 3.5), 0.16, 5)
    w.cone(B, (0.1, 1.22, 2.2), (0.35, 1.5, 3.2), 0.09, 4)
    w.cone(B, (-0.1, 1.22, 2.2), (-0.35, 1.0, 3.1), 0.09, 4)
    # tail
    w.chain(A, [(0, 1.55, -1.35), (0, 1.3, -1.8), (0.1, 0.8, -1.95)], 0.1, 0.05, 5)
    w.ell(B, (0.1, 0.65, -1.95), (0.1, 0.2, 0.1), rings=2, seg=5)
    # flame mane along the spine
    for i in range(5):
        z = 0.9 - i * 0.45
        w.cone(B, (0, 1.85 + 0.0 * i, z), (0, 2.25 - 0.04 * i, z - 0.1), 0.1, 4)
    _ground(m)


# ---- Dragon of Colchis -----------------------------------------------------------

@asset("dragon_of_colchis", NEUTRAL, "Sleepless dragon coiled round the golden-fleece oak",
       (0.20, 0.34, 0.18), (1.0, 0.78, 0.15), 3.0)
def dragon_of_colchis(m, A, B):
    w = W(m)
    # oak trunk and branches
    w.limb(A, (0, 0, 0), (0, 3.2, 0), 0.8, 0.55, 9)
    w.limb(A, (0, 3.0, 0), (1.3, 4.4, 0.2), 0.35, 0.18, 6)
    w.limb(A, (0, 3.0, 0), (-1.2, 4.2, -0.3), 0.32, 0.16, 6)
    w.limb(A, (0, 3.1, 0), (0.1, 4.9, -0.2), 0.3, 0.15, 6)
    for c, r in (((0.9, 4.5, 0.2), 0.9), ((-0.9, 4.3, -0.3), 0.85), ((0, 4.7, -0.1), 0.9)):
        w.ell(A, c, (r, r * 0.6, r), rings=3, seg=7)
    # golden fleece draped on the lower branch
    w.obox(B, (-0.9, 3.9, 0.5), (-0.7, 2.6, 0.78), 0.2, 0.15, 0.95, 0.3)
    w.ell(B, (-0.65, 2.55, 0.82), (0.5, 0.35, 0.22), rings=3, seg=7)
    w.ell(B, (-0.9, 3.8, 0.5), (0.4, 0.2, 0.2), rings=2, seg=6)
    # coiled body around the trunk (helix) from z-front tail to head
    pts = []
    N = 22
    for i in range(N + 1):
        t = i / N
        ang = 0.4 + t * 2 * math.pi * 2.0
        rad = 1.9 - 0.45 * t + 0.1 * math.sin(i)
        pts.append((rad * math.sin(ang), 0.55 + 1.75 * t, rad * math.cos(ang) * -1))
    # fat to thin: tail at the end of pts? make base thick, tapering to the head neck
    w.chain(A, pts, 0.62, 0.38, 7, ball=True, caps_ends=True)
    # spines along the coil
    for i in range(1, N, 2):
        p = pts[i]
        d = _norm((p[0], 0, p[2]))
        w.cone(B, (p[0] + d[0] * 0.3, p[1] + 0.3, p[2] + d[2] * 0.3), (p[0] + d[0] * 0.5, p[1] + 0.85, p[2] + d[2] * 0.5), 0.1, 4)
    # tail trailing out on the ground
    end0 = (1.9 * math.sin(0.4), 0.55, -1.9 * math.cos(0.4))
    tail = [end0, (2.7, 0.35, -1.0), (3.2, 0.25, 0.4), (2.9, 0.15, 1.5)]
    w.chain(A, [_bez(tail[0], tail[1], tail[3], k / 5) for k in range(6)], 0.6, 0.06, 7)
    # neck rising from the top of the coil, head sleeping/wary near front, mid-height
    top = pts[-1]
    neck = [top, (top[0] + 0.8, top[1] + 0.9, top[2] + 0.5), (1.6, 3.0, 1.1), (1.7, 3.1, 2.0)]
    nk = [_bez(neck[0], neck[1], (1.3, 2.9, 1.5), k / 5) for k in range(6)]
    w.chain(A, nk, 0.38, 0.3, 7, ball=True)
    hd = (1.35, 2.95, 1.9)
    w.ell(A, hd, (0.42, 0.34, 0.5), rings=3, seg=8)
    w.obox(A, (hd[0], hd[1] - 0.05, hd[2] + 0.35), (hd[0], hd[1] - 0.15, hd[2] + 1.1), 0.5, 0.36, 0.3, 0.26)
    w.obox(A, (hd[0], hd[1] - 0.3, hd[2] + 0.3), (hd[0], hd[1] - 0.4, hd[2] + 1.0), 0.4, 0.12, 0.26, 0.1)  # jaw
    for s in (-1, 1):
        w.ell(B, (hd[0] + s * 0.27, hd[1] + 0.12, hd[2] + 0.2), (0.08, 0.04, 0.1), rot=(0, 0, 0), rings=2, seg=5)  # half-lidded eyes
        w.chain(B, [(hd[0] + s * 0.2, hd[1] + 0.22, hd[2] - 0.2), (hd[0] + s * 0.4, hd[1] + 0.5, hd[2] - 0.55), (hd[0] + s * 0.45, hd[1] + 0.9, hd[2] - 0.7)], 0.1, 0.02, 5)  # horns
        w.cone(B, (hd[0] + s * 0.14, hd[1] - 0.2, hd[2] + 1.0), (hd[0] + s * 0.14, hd[1] - 0.5, hd[2] + 1.0), 0.05, 4)
    # folded wings against the coil
    for s in (-1, 1):
        w.obox(A, (s * 0.7, 2.0, 0.2), (s * 1.3, 3.0, -0.9), 0.1, 0.5, 0.05, 0.1)
    _ground(m)


# ---- Sleepless sentinel statue ---------------------------------------------------

@asset("sleepless_sentinel_statue", NEUTRAL, "Living stone caryatid warrior with glowing eye slits",
       (0.58, 0.55, 0.48), (0.35, 0.9, 0.95), 1.0)
def sleepless_sentinel_statue(m, A, B):
    w = W(m)
    w.obox(A, (0, 0, 0), (0, 0.18, 0), 1.5, 1.1)                                       # plinth
    for s in (-1, 1):
        w.limb(A, (s * 0.25, 0.18, 0), (s * 0.27, 1.5, 0), 0.26, 0.22, 7)             # fluted columns legs
    w.obox(A, (0, 0.8, 0.25), (0, 1.75, 0.28), 0.75, 0.12, 0.62, 0.1)                 # chiton fold front
    w.obox(A, (0, 1.4, 0), (0, 1.7, 0), 0.8, 0.5)                                      # belt
    w.obox(A, (0, 1.7, 0), (0, 2.45, 0), 0.9, 0.55, 1.15, 0.65)                        # torso
    for s in (-1, 1):
        w.ell(A, (s * 0.72, 2.4, 0), (0.28, 0.22, 0.28), rings=3, seg=6)
        w.limb(A, (s * 0.75, 2.3, 0), (s * 0.85, 1.6, 0.15), 0.19, 0.16, 6)
    w.limb(A, (-0.85, 1.6, 0.15), (-0.8, 1.35, 0.6), 0.16, 0.14, 6)
    w.limb(A, (0.85, 1.6, 0.15), (0.9, 2.0, 0.55), 0.16, 0.14, 6)
    # raised sword
    w.obox(A, (0.9, 2.0, 0.55), (0.9, 3.35, 0.55), 0.09, 0.03, 0.04, 0.02)
    w.obox(B, (0.9, 2.0, 0.55), (0.9, 2.05, 0.55), 0.4, 0.06)
    # tower shield
    w.obox(A, (-0.85, 0.95, 0.65), (-0.85, 1.9, 0.65), 0.6, 0.14, 0.7, 0.14)
    w.ell(B, (-0.85, 1.45, 0.75), (0.1, 0.1, 0.05), rings=2, seg=5)
    w.limb(A, (0, 2.45, 0), (0, 2.6, 0), 0.2, 0.18, 6)
    w.obox(A, (0, 2.6, 0), (0, 3.0, 0.02), 0.5, 0.5, 0.5, 0.5)                         # head block
    w.obox(A, (0, 2.95, -0.05), (0, 3.15, -0.05), 0.56, 0.58, 0.56, 0.58)               # helm top
    w.obox(A, (0, 3.1, -0.05), (0, 3.3, -0.4), 0.06, 0.22, 0.04, 0.18)                  # crest
    for s in (-1, 1):
        w.obox(B, (s * 0.12, 2.9, 0.25), (s * 0.12, 2.9, 0.28), 0.14, 0.05, 0.14, 0.05)   # eye slits
    w.obox(B, (0, 2.0, 0.3), (0, 2.1, 0.33), 0.18, 0.18, 0.18, 0.18)                    # chest rune
    _ground(m)


# ---- Perched phoenix -------------------------------------------------------------

@asset("phoenix_perched", NEUTRAL, "Fire bird perched on a weathered stone pillar, wings half-mantled",
       (0.50, 0.47, 0.42), (1.0, 0.45, 0.10), 0.7)
def phoenix_perched(m, A, B):
    w = W(m)
    w.limb(A, (0, 0, 0), (0, 1.3, 0), 0.5, 0.42, 8)
    w.obox(A, (0, 1.3, 0), (0, 1.4, 0), 1.0, 1.0)
    # body
    w.ell(B, (0, 1.85, 0), (0.35, 0.4, 0.55), rot=(0.5, 0, 0), rings=4, seg=8)
    w.ell(B, (0, 2.1, 0.2), (0.22, 0.3, 0.25), rings=3, seg=7)                        # chest
    w.limb(B, (0, 2.2, 0.3), (0, 2.45, 0.4), 0.14, 0.12, 6)                           # neck
    w.ell(B, (0, 2.55, 0.45), 0.16, rings=3, seg=7)                                    # head
    w.cone(B, (0, 2.52, 0.55), (0, 2.45, 0.85), 0.07, 5)                               # beak
    for s in (-1, 1):
        w.chain(B, [(s * 0.05, 2.65, 0.4), (s * 0.05, 2.9, 0.1), (s * 0.08, 3.05, -0.2)], 0.05, 0.015, 5)  # crest plumes
        w.ell(A, (s * 0.1, 2.58, 0.55), 0.035, rings=2, seg=4)                       # eyes dark
        # wings half open, flame feathers
        for j in range(5):
            f = j / 4
            base = (s * 0.3, 2.2 - 0.05 * j, -0.05 - 0.07 * j)
            tip = (s * (1.2 + 0.25 * (1 - abs(f - 0.3))), 2.5 - 0.5 * f - 0.15, -0.5 - 0.45 * f)
            w.obox(B, base, tip, 0.16, 0.04, 0.05, 0.02)
        # talons
        w.limb(B, (s * 0.15, 1.5, 0.1), (s * 0.15, 1.4, 0.3), 0.04, 0.03, 4)
    # tail streaming down behind the pillar
    for j in range(5):
        x = (j - 2) * 0.12
        w.chain(B, [(x * 0.4, 1.8, -0.4), (x * 1.5, 1.4, -0.9), (x * 3, 0.5 + 0.1 * j, -1.2 - 0.05 * j)], 0.1, 0.02, 5)
    _ground(m)


# ---- Chrysaor, golden giant ------------------------------------------------------

@asset("chrysaor_golden_giant", NEUTRAL, "Chrysaor, giant with a golden sword, born of Medusa's blood",
       (0.30, 0.32, 0.52), (1.0, 0.78, 0.15), 1.5)
def chrysaor_golden_giant(m, A, B):
    w = W(m)
    for s in (-1, 1):
        w.limb(A, (s * 0.4, 0.2, 0.05), (s * 0.42, 1.2, 0), 0.3, 0.25, 7)
        w.limb(A, (s * 0.42, 1.2, 0), (s * 0.38, 2.1, 0.05), 0.25, 0.3, 7)
        w.obox(B, (s * 0.4, 0.0, 0.2), (s * 0.4, 0.2, 0.45), 0.45, 0.2, 0.5, 0.3)   # greaves/boots
        w.ell(B, (s * 0.42, 1.2, 0.1), 0.2, rings=2, seg=6)
    w.obox(A, (0, 1.9, 0), (0, 2.5, 0), 1.0, 0.6)                                      # kilt
    w.obox(A, (0, 2.45, 0), (0, 3.6, 0), 1.0, 0.65, 1.55, 0.85)                        # torso
    w.obox(B, (0, 2.5, 0.0), (0, 2.65, 0.0), 1.06, 0.7, 1.06, 0.7)                     # belt
    w.obox(B, (0, 2.9, 0.3), (0, 3.4, 0.38), 0.7, 0.05, 0.9, 0.06)                     # breastplate
    for s in (-1, 1):
        w.ell(B, (s * 0.95, 3.5, 0), (0.4, 0.3, 0.4), rings=3, seg=7)                  # pauldron
        w.limb(A, (s * 0.95, 3.4, 0), (s * 1.1, 2.6, 0.2), 0.27, 0.22, 7)
    w.limb(A, (-1.1, 2.6, 0.2), (-1.05, 2.3, 0.9), 0.22, 0.2, 7)                       # left arm forward
    w.limb(A, (1.1, 2.6, 0.2), (1.3, 3.2, 0.8), 0.22, 0.2, 7)                          # right arm raised
    w.ell(B, (1.3, 3.3, 0.8), 0.2, rings=2, seg=6)
    # great golden sword held up, angled forward-outward
    w.obox(B, (1.3, 3.3, 0.8), (2.0, 4.85, 1.45), 0.5, 0.09, 0.22, 0.05)
    w.obox(A, (0.95, 3.3, 0.8), (1.65, 3.3, 0.8), 0.14, 0.14, 0.14, 0.14)              # crossguard
    w.limb(A, (1.3, 3.25, 0.8), (1.3, 2.95, 0.8), 0.07, 0.06, 5)                        # grip
    # head and helm
    w.limb(A, (0, 3.6, 0), (0, 3.8, 0.02), 0.28, 0.24, 7)
    w.ell(A, (0, 4.0, 0.03), (0.34, 0.38, 0.36), rings=3, seg=8)
    w.ell(B, (0, 4.15, -0.02), (0.38, 0.28, 0.4), rings=3, seg=8)                      # helmet
    w.obox(B, (0, 4.4, -0.2), (0, 4.55, -0.6), 0.1, 0.4, 0.08, 0.3)                    # crest
    for s in (-1, 1):
        w.ell(B, (s * 0.14, 4.0, 0.34), (0.06, 0.04, 0.03), rings=2, seg=5)
    # wing buds on back
    for s in (-1, 1):
        w.obox(B, (s * 0.3, 3.3, -0.4), (s * 1.0, 4.4, -0.9), 0.2, 0.05, 0.08, 0.03)
    w.obox(A, (0, 2.4, -0.4), (0, 3.0, -0.65), 0.9, 0.05, 1.3, 0.05)                    # cloak
    _ground(m)
