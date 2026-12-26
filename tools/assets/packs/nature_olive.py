"""Olive tree variants: young, mature, ancient, windswept, orchard, dead.

Primary colour = foliage (silvery olive green), accent = bark. Entity names are
prefixed olive_ (olive_tree lives in core.py and is left alone).
"""
import math

from registry import *  # noqa: F401,F403
from registry import asset
from packs.nature_util import blob

LEAF = (0.46, 0.54, 0.36)
LEAF_DRY = (0.55, 0.52, 0.34)
BARK = (0.40, 0.32, 0.24)
BARK_DEAD = (0.55, 0.50, 0.44)


def limb(m, mat, p0, p1, r0, r1, seg=6):
    """Tapered trunk/branch from p0 to p1 (cone frustum, tilted)."""
    if p0[1] == 0:  # vertical stub keeps the tilted base cap above the ground
        m.cyl(mat, p0, r0, 0.2, seg)
        p0 = (p0[0], 0.2, p0[2])
    dx, dy, dz = (p1[i] - p0[i] for i in range(3))
    L = math.sqrt(dx * dx + dy * dy + dz * dz)
    a = math.asin(dz / L)
    b = math.atan2(-dx, dy)
    m.cyl(mat, p0, r0, L, seg, r_top=r1, rot=(a, 0, b))
    return p1


@asset("olive_young", "neutral", "Young olive sapling, decoration/orchard filler", LEAF, BARK, 0.7)
def olive_young(m, A, B):
    limb(m, B, (0, 0, 0), (0.05, 1.6, 0.0), 0.07, 0.035, 5)
    limb(m, B, (0.03, 0.8, 0), (0.35, 1.4, 0.1), 0.03, 0.02, 4)
    limb(m, B, (0.03, 0.9, 0), (-0.3, 1.5, -0.1), 0.03, 0.02, 4)
    blob(m, A, (0.05, 1.7, 0), (0.55, 0.45, 0.55), 11, 3, 7, 0.15)
    blob(m, A, (0.4, 1.5, 0.1), (0.3, 0.25, 0.3), 12, 2, 6, 0.15)
    blob(m, A, (-0.3, 1.6, -0.1), (0.3, 0.25, 0.3), 13, 2, 6, 0.15)


@asset("olive_mature", "neutral", "Mature olive tree, rounded silvery canopy", LEAF, BARK, 1.6)
def olive_mature(m, A, B):
    limb(m, B, (0, 0, 0), (0.1, 1.2, 0.0), 0.26, 0.2, 7)
    limb(m, B, (0.1, 1.1, 0), (-0.65, 2.55, 0.2), 0.16, 0.09, 6)
    limb(m, B, (0.1, 1.1, 0), (0.75, 2.45, -0.2), 0.15, 0.09, 6)
    limb(m, B, (0.1, 1.2, 0), (0.1, 2.85, 0.5), 0.12, 0.07, 5)
    blob(m, A, (-0.7, 2.7, 0.2), (0.9, 0.6, 0.9), 21, 3, 8, 0.2)
    blob(m, A, (0.8, 2.6, -0.2), (0.9, 0.6, 0.9), 22, 3, 8, 0.2)
    blob(m, A, (0.1, 3.0, 0.5), (0.85, 0.6, 0.85), 23, 3, 7, 0.2)
    blob(m, A, (0.0, 3.2, -0.3), (0.9, 0.55, 0.9), 24, 3, 7, 0.2)


@asset("olive_ancient", "neutral", "Ancient gnarled olive with twisted split trunk, sacred grove landmark", LEAF, BARK, 2.4)
def olive_ancient(m, A, B):
    # fat gnarled base with buttress lumps
    blob(m, B, (0, 0, 0), (0.95, 0.7, 0.85), 31, 3, 8, 0.2, flat_base=True)
    blob(m, B, (0.7, 0, 0.3), (0.45, 0.4, 0.35), 32, 2, 6, 0.2, flat_base=True)
    blob(m, B, (-0.6, 0, -0.4), (0.4, 0.35, 0.4), 33, 2, 6, 0.2, flat_base=True)
    # two split, twisting trunks
    p = limb(m, B, (-0.3, 0.5, 0), (-0.6, 1.3, 0.3), 0.4, 0.3, 7)
    p = limb(m, B, p, (-0.2, 2.1, 0.5), 0.3, 0.24, 7)
    p = limb(m, B, p, (-0.95, 3.35, 0.2), 0.24, 0.14, 6)
    q = limb(m, B, (0.3, 0.5, 0), (0.7, 1.4, -0.3), 0.38, 0.28, 7)
    q = limb(m, B, q, (0.2, 2.2, -0.5), 0.28, 0.22, 7)
    q = limb(m, B, q, (1.15, 3.45, -0.2), 0.22, 0.12, 6)
    limb(m, B, (-0.2, 2.1, 0.5), (0.4, 3.7, 0.8), 0.14, 0.08, 5)
    blob(m, A, (-1.0, 3.4, 0.2), (1.1, 0.65, 1.0), 34, 3, 8, 0.22)
    blob(m, A, (1.2, 3.5, -0.2), (1.1, 0.65, 1.0), 35, 3, 8, 0.22)
    blob(m, A, (0.4, 3.9, 0.8), (1.0, 0.6, 0.9), 36, 3, 7, 0.22)
    blob(m, A, (0.1, 4.1, -0.5), (1.0, 0.55, 0.9), 37, 3, 7, 0.22)


@asset("olive_windswept", "neutral", "Coastal olive bent by wind, canopy swept to +X", LEAF, BARK, 1.6)
def olive_windswept(m, A, B):
    p = limb(m, B, (0, 0, 0), (0.4, 0.9, 0), 0.24, 0.2, 7)
    p = limb(m, B, p, (1.1, 1.6, 0.1), 0.2, 0.14, 6)
    p = limb(m, B, p, (2.2, 2.38, 0.0), 0.14, 0.07, 6)
    limb(m, B, (0.9, 1.5, 0), (1.4, 2.5, 0.4), 0.08, 0.05, 5)
    blob(m, A, (1.5, 2.6, 0.3), (0.9, 0.4, 0.6), 41, 3, 8, 0.2)
    blob(m, A, (2.3, 2.4, 0.0), (0.8, 0.35, 0.55), 42, 3, 7, 0.2)
    blob(m, A, (0.8, 2.3, -0.2), (0.6, 0.3, 0.5), 43, 2, 7, 0.2)


@asset("olive_orchard", "athens", "Orchard-row olive, compact pruned vase shape sized to tile in rows", LEAF, BARK, 1.1)
def olive_orchard(m, A, B):
    limb(m, B, (0, 0, 0), (0, 0.9, 0), 0.18, 0.15, 6)
    for i in range(4):
        a = i * math.pi / 2 + 0.4
        limb(m, B, (0, 0.8, 0), (0.45 * math.cos(a), 1.7, 0.45 * math.sin(a)), 0.09, 0.06, 5)
    blob(m, A, (0, 2.1, 0), (0.95, 0.65, 0.95), 51, 3, 8, 0.12)
    blob(m, A, (0, 2.6, 0), (0.55, 0.35, 0.55), 52, 2, 6, 0.12)


@asset("olive_dead", "neutral", "Dead bare olive, gnarled trunk and a few leafless limbs", BARK_DEAD, BARK_DEAD, 1.4)
def olive_dead(m, A, B):
    blob(m, B, (0, 0, 0), (0.6, 0.5, 0.55), 61, 3, 7, 0.2, flat_base=True)
    p = limb(m, B, (-0.1, 0.3, 0), (-0.3, 1.2, 0.2), 0.3, 0.22, 6)
    p = limb(m, B, p, (-0.8, 2.0, 0.1), 0.22, 0.12, 5)
    limb(m, B, p, (-1.3, 2.6, 0.4), 0.1, 0.04, 4)
    limb(m, B, p, (-0.6, 2.9, -0.2), 0.08, 0.03, 4)
    q = limb(m, B, (0.1, 0.3, 0), (0.5, 1.4, -0.2), 0.25, 0.16, 6)
    q = limb(m, B, q, (1.0, 2.2, 0.1), 0.16, 0.08, 5)
    limb(m, B, q, (1.5, 2.6, -0.3), 0.07, 0.03, 4)
    limb(m, B, q, (0.9, 3.0, 0.4), 0.06, 0.03, 4)
    limb(m, B, (-0.3, 1.2, 0.2), (0.0, 2.4, 0.6), 0.1, 0.04, 4)
