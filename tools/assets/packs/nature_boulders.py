"""Ground-level rocks: pebbles, boulders, clusters, slabs, scree, menhir."""
import math

from registry import asset
from packs.nature_util import blob

GREY = (0.50, 0.49, 0.46)
WARM = (0.58, 0.54, 0.46)
DARK = (0.36, 0.35, 0.34)
RIVER = (0.60, 0.60, 0.58)
MOSS = (0.30, 0.45, 0.20)
LICHEN = (0.62, 0.64, 0.45)
N = "neutral"


@asset("rock_pebble", N, "Tiny pebble, ground clutter", GREY, DARK, 0.15)
def rock_pebble(m, A, B):
    blob(m, A, (0, 0, 0), (0.15, 0.09, 0.12), 101, seg=6, flat_base=True)
    blob(m, B, (0.1, 0, 0.12), (0.06, 0.04, 0.05), 102, seg=5, flat_base=True)


@asset("rock_small_a", N, "Small rock, ankle height", GREY, DARK, 0.35)
def rock_small_a(m, A, B):
    blob(m, A, (0, 0, 0), (0.4, 0.28, 0.32), 111, flat_base=True, jitter=0.22)


@asset("rock_small_b", N, "Small rounded rock with a dark chip", WARM, DARK, 0.35)
def rock_small_b(m, A, B):
    blob(m, A, (0, 0, 0), (0.3, 0.3, 0.35), 112, seg=8, flat_base=True, jitter=0.15)
    blob(m, B, (0.2, 0, 0.1), (0.12, 0.1, 0.12), 113, seg=5, flat_base=True)


@asset("rock_small_c", N, "Small long rock, knee height", DARK, GREY, 0.4)
def rock_small_c(m, A, B):
    blob(m, A, (0, 0, 0), (0.5, 0.35, 0.25), 114, seg=7, flat_base=True, jitter=0.25, rot=(0, 0.5, 0))
    blob(m, B, (-0.15, 0.25, 0), (0.2, 0.12, 0.15), 115, seg=5, flat_base=False)


@asset("boulder_medium_a", N, "Waist-high boulder, partial cover", GREY, DARK, 1.0)
def boulder_medium_a(m, A, B):
    blob(m, A, (0, 0, 0), (0.95, 0.9, 0.8), 121, rings=4, seg=9, flat_base=True, jitter=0.2)
    blob(m, B, (0.5, 0, 0.5), (0.35, 0.3, 0.3), 122, seg=6, flat_base=True)


@asset("boulder_medium_b", N, "Chest-high angular boulder", WARM, GREY, 0.85)
def boulder_medium_b(m, A, B):
    blob(m, A, (0, 0, 0), (0.85, 1.1, 0.75), 123, rings=4, seg=7, flat_base=True, jitter=0.28, rot=(0, 1.0, 0))
    blob(m, B, (-0.5, 0, 0.3), (0.4, 0.4, 0.35), 124, seg=6, flat_base=True)


@asset("boulder_large_a", N, "Large boulder, full cover for infantry", GREY, DARK, 1.8)
def boulder_large_a(m, A, B):
    blob(m, A, (0, 0, 0), (1.7, 1.9, 1.5), 131, rings=5, seg=10, flat_base=True, jitter=0.2)
    blob(m, B, (1.0, 0, 1.0), (0.7, 0.6, 0.6), 132, seg=7, flat_base=True)


@asset("boulder_large_b", N, "Large squat boulder, wide cover", DARK, WARM, 2.0)
def boulder_large_b(m, A, B):
    blob(m, A, (0, 0, 0), (2.1, 1.5, 1.6), 133, rings=5, seg=10, flat_base=True, jitter=0.24, rot=(0, 0.7, 0))
    blob(m, B, (-0.6, 1.0, 0.2), (0.8, 0.45, 0.7), 134, seg=7)


@asset("rock_cluster", N, "Cluster of 4 rocks", GREY, WARM, 1.3)
def rock_cluster(m, A, B):
    spec = [((0, 0), (0.7, 0.6, 0.6)), ((0.9, 0.5), (0.45, 0.4, 0.5)),
            ((-0.7, 0.6), (0.4, 0.35, 0.4)), ((0.3, -0.9), (0.5, 0.3, 0.4))]
    for i, ((x, z), r) in enumerate(spec):
        blob(m, A if i % 2 == 0 else B, (x, 0, z), r, 140 + i, seg=7, flat_base=True, jitter=0.22)


@asset("boulder_mossy", N, "Mossy boulder, moss cap", GREY, MOSS, 1.3)
def boulder_mossy(m, A, B):
    blob(m, A, (0, 0, 0), (1.3, 1.1, 1.1), 151, rings=4, seg=9, flat_base=True, jitter=0.2)
    blob(m, B, (0, 0.8, 0), (1.0, 0.65, 0.85), 152, seg=9)
    blob(m, B, (0.9, 0, 0.5), (0.3, 0.22, 0.3), 153, seg=5, flat_base=True)


@asset("rock_slab_flat", N, "Flat slab, walkable low step", WARM, LICHEN, 1.25)
def rock_slab_flat(m, A, B):
    blob(m, A, (0, 0, 0), (1.4, 0.3, 1.1), 161, rings=3, seg=9, flat_base=True, jitter=0.15, rot=(0, 0.3, 0))
    blob(m, B, (0.3, 0.2, 0.1), (0.5, 0.12, 0.4), 162, seg=6)


@asset("rock_scree", N, "Scree patch of scattered stones", DARK, GREY, 1.6)
def rock_scree(m, A, B):
    pts = [(0, 0), (0.8, 0.3), (-0.7, 0.5), (0.3, -0.8), (-0.4, -0.7), (1.2, -0.5), (-1.2, -0.1), (0.1, 1.1)]
    for i, (x, z) in enumerate(pts):
        s = 0.18 + 0.07 * (i % 4)
        blob(m, A if i % 3 else B, (x, 0, z), (s * 1.3, s, s), 170 + i, rings=2, seg=6, flat_base=True)


@asset("boulder_menhir", N, "Standing stone, tall narrow cover", WARM, MOSS, 0.65)
def boulder_menhir(m, A, B):
    blob(m, A, (0, 0, 0), (0.6, 2.4, 0.45), 181, rings=5, seg=8, flat_base=True, jitter=0.12, rot=(0, 0.4, 0))
    blob(m, B, (0.1, 0, 0.1), (0.7, 0.3, 0.55), 182, seg=7, flat_base=True)


@asset("rock_river_stone", N, "Smooth rounded river stone", RIVER, GREY, 0.8)
def rock_river_stone(m, A, B):
    blob(m, A, (0, 0, 0), (0.6, 0.38, 0.45), 191, rings=4, seg=10, flat_base=True, jitter=0.05)
    blob(m, B, (0.7, 0, 0.3), (0.25, 0.16, 0.2), 192, rings=3, seg=8, flat_base=True, jitter=0.05)
