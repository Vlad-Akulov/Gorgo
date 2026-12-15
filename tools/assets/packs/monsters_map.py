"""Map monsters: wolf pack wolf and the river god Xanthus. Neutral faction."""
import math

from registry import asset
from packs.monsters_b import W, _ground, _jit, _bez

NEUTRAL = "neutral"


@asset("wolf_pack_wolf", NEUTRAL, "Grey wolf in a snarling stalk, head low, hackles up; placed in packs of 3-5",
       (0.46, 0.46, 0.48), (0.95, 0.75, 0.2), 1.0)
def wolf_pack_wolf(m, A, B):
    w = W(m, sc=0.88)
    # body: deep chest, tucked waist, hips
    w.ell(A, (0, 0.78, 0.28), (0.24, 0.3, 0.36), rings=3, seg=6)   # chest/shoulders
    w.ell(A, (0, 0.72, -0.12), (0.2, 0.24, 0.32), rings=3, seg=6)  # waist
    w.ell(A, (0, 0.72, -0.4), (0.22, 0.26, 0.26), rings=3, seg=6)  # hips
    # hackles ridge
    w.obox(A, (0, 1.02, 0.45), (0, 1.0, -0.2), 0.12, 0.1, 0.08, 0.08)
    # neck lowered forward
    w.limb(A, (0, 0.82, 0.45), (0, 0.72, 0.78), 0.19, 0.15, 5)
    # head
    w.ell(A, (0, 0.7, 0.88), (0.15, 0.14, 0.17), rings=3, seg=6)
    w.obox(A, (0, 0.67, 0.95), (0, 0.63, 1.2), 0.17, 0.14, 0.1, 0.09)  # muzzle
    w.obox(A, (0, 0.57, 0.97), (0, 0.5, 1.17), 0.12, 0.05, 0.08, 0.04)  # lower jaw open
    w.ell(B, (0, 0.65, 1.21), (0.05, 0.035, 0.035), rings=2, seg=5)  # nose
    for s in (-1, 1):
        w.cone(A, (s * 0.09, 0.8, 0.82), (s * 0.12, 1.0, 0.74), 0.07, 4)  # ears
        w.ell(B, (s * 0.09, 0.74, 1.0), (0.025, 0.02, 0.04), rings=2, seg=5)  # eyes
        w.cone(B, (s * 0.04, 0.6, 1.12), (s * 0.04, 0.52, 1.1), 0.02, 4)  # fangs
        w.cone(B, (s * 0.045, 0.55, 1.12), (s * 0.045, 0.62, 1.1), 0.018, 4)
        # front legs (straight, braced)
        w.chain(A, [(s * 0.16, 0.7, 0.4), (s * 0.17, 0.4, 0.46), (s * 0.15, 0.06, 0.5)], 0.075, 0.045, 5)
        w.obox(A, (s * 0.15, 0.06, 0.5), (s * 0.15, 0.0, 0.58), 0.1, 0.06, 0.1, 0.03)
        for k in (-1, 0, 1):
            w.cone(B, (s * 0.15 + k * 0.03, 0.02, 0.6), (s * 0.15 + k * 0.03, 0.0, 0.67), 0.012, 3)
        # hind legs (bent hock)
        w.chain(A, [(s * 0.17, 0.72, -0.4), (s * 0.19, 0.42, -0.3), (s * 0.15, 0.3, -0.52), (s * 0.15, 0.05, -0.5)], 0.09, 0.04, 5)
        w.obox(A, (s * 0.15, 0.05, -0.5), (s * 0.15, 0.0, -0.4), 0.09, 0.05, 0.09, 0.03)
    # tail low, drooping
    pts = [_bez((0, 0.78, -0.6), (0, 0.8, -0.85), (0, 0.4, -1.0), t / 4) for t in range(5)]
    w.chain(A, pts, 0.07, 0.03, 5)
    _ground(m)


@asset("river_god_xanthus", NEUTRAL, "Colossal river-god of the Scamander: bearded giant rising from a flood of wave slabs, reed staff raised, antlered reed crown",
       (0.15, 0.5, 0.52), (0.88, 0.9, 0.72), 3.0)
def river_god_xanthus(m, A, B):
    w = W(m, sc=0.9)
    # flood base: stacked wave slabs, widest at bottom, with crests
    layers = [(3.35, 0.0, 0.5), (2.9, 0.45, 0.45), (2.4, 0.85, 0.45), (1.9, 1.25, 0.4)]
    for i, (r, y, h) in enumerate(layers):
        w.limb(A, (0.1 * _jit(i), y, 0), (0.1 * _jit(i), y + h, 0), r, r * 0.88, 10)
        for j in range(5):  # foam crest lumps
            a = j * 2*math.pi / 5 + i * 0.5
            w.ell(B, (r * 0.93 * math.cos(a), y + h, r * 0.93 * math.sin(a)),
                  (0.38, 0.14, 0.3), rot=(0, -a, 0), rings=2, seg=6)
    # surging wave fronts
    for s in (-1, 1):
        w.chain(A, [(s * 1.8, 0.4, 1.6), (s * 2.2, 1.2, 1.2), (s * 2.0, 2.0, 0.6)], 0.5, 0.2, 6, ball=True)
    w.chain(A, [(0, 0.5, 2.5), (0, 1.1, 2.4), (0, 1.8, 2.0)], 0.5, 0.2, 6, ball=True)
    # torso rising from the flood
    w.limb(A, (0, 1.5, 0), (0, 2.8, 0), 1.1, 1.35, 8)
    w.limb(A, (0, 2.8, 0), (0, 4.0, 0), 1.35, 1.5, 8)       # chest
    w.ell(A, (0, 4.0, 0.1), (1.7, 0.7, 1.0), rings=3, seg=8)  # shoulders
    w.ell(B, (0, 3.5, 0.8), (0.9, 0.4, 0.35), rings=2, seg=8)  # foam drape/sash
    # neck and head
    w.limb(A, (0, 4.5, 0.1), (0, 4.9, 0.2), 0.5, 0.45, 7)
    w.ell(A, (0, 5.3, 0.3), (0.62, 0.7, 0.62), rings=4, seg=8)
    # beard (flowing, foam-pale)
    w.chain(B, [(0, 5.0, 0.8), (0, 4.4, 1.0), (0, 3.7, 0.95)], 0.38, 0.14, 6)
    w.obox(B, (0, 5.15, 0.8), (0, 4.7, 0.95), 0.9, 0.3, 0.6, 0.3)
    w.obox(B, (0, 5.45, 0.9), (0, 5.45, 0.95), 0.7, 0.1, 0.7, 0.1)  # brow ridge/moustache
    for s in (-1, 1):
        w.ell(B, (s * 0.22, 5.55, 0.88), (0.1, 0.06, 0.05), rings=2, seg=5)  # glowing eyes
        # crown: antlers of reed and gold
        w.chain(B, [(s * 0.35, 5.9, 0.2), (s * 0.7, 6.4, 0.2), (s * 0.9, 6.9, 0.2)], 0.1, 0.05, 5)
        w.cone(B, (s * 0.7, 6.4, 0.2), (s * 1.3, 6.9, 0.2), 0.07, 4)
        w.cone(B, (s * 0.9, 6.9, 0.2), (s * 1.0, 7.4, 0.2), 0.06, 4)
        w.cone(B, (s * 0.3, 6.0, 0.3), (s * 0.35, 6.9, 0.3), 0.05, 4)  # reeds
        # arms raised: upper arm out, forearm up, hand on staff
        w.chain(A, [(s * 1.6, 4.0, 0.1), (s * 2.3, 4.2, 0.6), (s * 1.7, 5.3, 1.1)], 0.52, 0.38, 6, ball=True)
        w.ell(A, (s * 1.7, 5.5, 1.1), (0.34, 0.3, 0.3), rings=3, seg=6)  # fist
    # reed staff held across both fists
    w.limb(B, (0, 5.6, 1.1), (0, 5.4, 1.1), 0.05, 0.05, 4)
    w.limb(B, (-1.7, 5.5, 1.1), (1.7, 5.5, 1.1), 0.1, 0.1, 5)
    for s in (-1, 1):
        w.limb(B, (s * 1.7, 5.5, 1.1), (s * 2.0, 6.0, 1.1), 0.1, 0.05, 5)
        w.cone(B, (s * 2.0, 6.0, 1.1), (s * 2.1, 6.5, 1.1), 0.1, 5)
    # water spilling from arms
    for s in (-1, 1):
        w.chain(A, [(s * 2.3, 4.1, 0.6), (s * 2.5, 3.0, 0.8), (s * 2.5, 1.9, 1.0)], 0.2, 0.12, 5)
    _ground(m)
