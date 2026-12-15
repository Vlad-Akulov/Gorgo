"""Pine pack: umbrella/stone, Aleppo, young, mountain, coastal, stump and log.

Primary = needles, accent = bark/wood.
"""
import math

from mesh import _rot
from registry import asset
from packs.nature_util import blob

NEEDLE = (0.22, 0.38, 0.20)
BARK = (0.42, 0.28, 0.17)


def _limb(m, mat, base, tip, r0, r1, seg=5):
    """Cylinder from base to tip (tilted branch or leaning trunk)."""
    dx, dy, dz = (tip[i] - base[i] for i in range(3))
    h = math.sqrt(dx * dx + dy * dy + dz * dz)
    rot = (math.asin(dz / h), 0, math.atan2(-dx, dy))  # x tilt then z tilt
    if base[1] == 0:  # lift so the tilted base rim just touches the ground
        low = min(_rot((r0 * math.cos(2 * math.pi * i / seg), 0, r0 * math.sin(2 * math.pi * i / seg)), *rot)[1]
                  for i in range(seg))
        base = (base[0], -low, base[2])
    m.cyl(mat, base, r0, h, seg, r_top=r1, rot=rot)


@asset("pine_stone", "neutral", "Umbrella/stone pine: tall bare trunk, flat spreading canopy", NEEDLE, BARK, 2.6)
def pine_stone(m, A, B):
    _limb(m, B, (0, 0, 0), (0.2, 5.4, 0), 0.32, 0.18, 6)
    for i, (dx, dz) in enumerate(((1.0, 0.3), (-0.8, 0.7), (-0.3, -1.0))):
        _limb(m, B, (0.2, 4.6, 0), (0.2 + dx * 1.2, 5.6, dz * 1.2), 0.1, 0.06, 4)
    blob(m, A, (0.2, 5.6, 0), (2.6, 0.7, 2.4), 11, rings=3, seg=9, jitter=0.12)
    blob(m, A, (1.4, 5.2, 0.6), (1.3, 0.5, 1.2), 12, rings=3, seg=6)
    blob(m, A, (-1.2, 5.3, -0.7), (1.4, 0.5, 1.2), 13, rings=3, seg=6)


@asset("pine_aleppo", "neutral", "Aleppo pine: irregular, open, wind-tossed crown", NEEDLE, BARK, 2.0)
def pine_aleppo(m, A, B):
    _limb(m, B, (0, 0, 0), (0.3, 2.6, 0.1), 0.28, 0.2, 6)
    _limb(m, B, (0.3, 2.6, 0.1), (-0.5, 4.4, 0.4), 0.2, 0.12, 5)
    _limb(m, B, (0.3, 2.6, 0.1), (1.2, 4.0, -0.4), 0.14, 0.09, 5)
    _limb(m, B, (-0.5, 4.4, 0.4), (0.0, 5.6, 0.0), 0.12, 0.07, 4)
    blob(m, A, (-0.5, 4.8, 0.4), (1.2, 0.8, 1.1), 21, jitter=0.25)
    blob(m, A, (1.3, 4.3, -0.4), (1.1, 0.7, 1.0), 22, jitter=0.25)
    blob(m, A, (0.0, 5.7, 0.0), (0.9, 0.6, 0.9), 23, jitter=0.25)
    blob(m, A, (-1.2, 3.8, -0.5), (0.7, 0.5, 0.7), 24, jitter=0.25, seg=6)


@asset("pine_young", "neutral", "Young pine: small conical sapling", NEEDLE, BARK, 0.8)
def pine_young(m, A, B):
    m.cyl(B, (0, 0, 0), 0.08, 0.7, 5, r_top=0.06)
    m.cyl(A, (0, 0.5, 0), 0.8, 1.0, 7, r_top=0.35)
    m.cyl(A, (0, 1.3, 0), 0.55, 0.9, 7, r_top=0.0)


@asset("pine_mountain", "neutral", "Tall mountain pine: narrow tiered spire", NEEDLE, BARK, 1.6)
def pine_mountain(m, A, B):
    m.cyl(B, (0, 0, 0), 0.3, 2.4, 6, r_top=0.15)
    for y, r, h in ((1.6, 1.6, 1.8), (3.2, 1.3, 1.8), (4.8, 1.0, 1.8), (6.2, 0.7, 1.6)):
        m.cyl(A, (0, y, 0), r, h, 8, r_top=r * 0.3)
    m.cyl(A, (0, 7.5, 0), 0.4, 1.4, 6, r_top=0.0)


@asset("pine_coastal", "neutral", "Leaning coastal pine: bent trunk, canopy swept inland", NEEDLE, BARK, 2.2)
def pine_coastal(m, A, B):
    _limb(m, B, (0, 0, 0), (0.6, 2.2, 0), 0.3, 0.22, 6)
    _limb(m, B, (0.6, 2.2, 0), (1.9, 4.3, 0.1), 0.22, 0.13, 6)
    _limb(m, B, (1.2, 3.3, 0), (2.8, 3.9, 0.5), 0.1, 0.06, 4)
    blob(m, A, (2.3, 4.6, 0.1), (1.6, 0.8, 1.2), 31, jitter=0.2)
    blob(m, A, (3.2, 4.1, 0.5), (1.0, 0.6, 0.8), 32, jitter=0.2, seg=6)
    blob(m, A, (1.2, 4.0, -0.4), (0.9, 0.5, 0.7), 33, jitter=0.2, seg=6)


@asset("pine_stump", "neutral", "Pine stump with a fallen log beside it", BARK, (0.72, 0.58, 0.38), 1.6)
def pine_stump(m, A, B):
    m.cyl(A, (0, 0, 0), 0.42, 0.6, 8, r_top=0.36, cap=False)
    m.cyl(B, (0, 0.6, 0), 0.36, 0.02, 8)
    # fallen log lying along X, resting on the ground
    m.cyl(A, (-1.9, 0.3, 1.0), 0.3, 2.8, 8, r_top=0.26, rot=(0, 0, -math.pi / 2))
    m.cyl(B, (0.9, 0.3, 1.0), 0.26, 0.02, 8, rot=(0, 0, -math.pi / 2))
