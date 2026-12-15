"""Nature pack: oaks and other Mediterranean trees, dead wood, stumps.

primary = foliage colour (large surfaces), accent = bark/wood.
"""
import math

from registry import *  # noqa: F401,F403
from registry import asset
from packs.nature_util import blob

BARK = (0.38, 0.28, 0.18)
DEADWOOD = (0.55, 0.50, 0.44)
PI = math.pi


@asset("oak_holm", "neutral", "Large holm oak, big dark round canopy; map landmark tree",
       (0.17, 0.32, 0.17), BARK, 2.6)
def oak_holm(m, A, B):
    m.cyl(B, (0, 0, 0), 0.55, 1.6, 8, r_top=0.4)
    m.cyl(B, (0.3, 1.4, 0), 0.22, 1.6, 6, r_top=0.12, rot=(0, 0, -0.7))
    m.cyl(B, (-0.3, 1.4, 0.1), 0.2, 1.5, 6, r_top=0.12, rot=(0, 0, 0.7))
    blob(m, A, (0, 3.0, 0), (3.0, 2.0, 3.0), 11, rings=4, seg=9)
    blob(m, A, (1.7, 2.7, 0.6), (1.7, 1.2, 1.7), 12, rings=3, seg=7)
    blob(m, A, (-1.6, 2.8, -0.8), (1.7, 1.2, 1.7), 13, rings=3, seg=7)
    blob(m, A, (0.2, 4.3, -0.4), (1.7, 1.0, 1.7), 14, rings=3, seg=7)


@asset("oak_small", "neutral", "Small oak, young tree for filling out woods",
       (0.25, 0.42, 0.20), BARK, 1.1)
def oak_small(m, A, B):
    m.cyl(B, (0, 0, 0), 0.25, 1.4, 7, r_top=0.15)
    blob(m, A, (0, 2.3, 0), (1.4, 1.2, 1.4), 21, rings=4, seg=8)
    blob(m, A, (0.8, 1.9, 0.3), (0.8, 0.7, 0.8), 22, rings=3, seg=6)


@asset("oak_sapling", "neutral", "Oak sapling, thin trunk and a few leaf clumps",
       (0.35, 0.52, 0.22), BARK, 0.5)
def oak_sapling(m, A, B):
    m.cyl(B, (0, 0, 0), 0.07, 1.2, 5, r_top=0.04)
    blob(m, A, (0, 1.5, 0), (0.55, 0.5, 0.55), 31, rings=3, seg=6)
    blob(m, A, (0.25, 1.1, 0.1), (0.3, 0.28, 0.3), 32, rings=3, seg=5)


@asset("tree_plane", "neutral", "Plane tree, wide spreading crown; grows by water",
       (0.30, 0.48, 0.22), (0.62, 0.58, 0.48), 2.8)
def tree_plane(m, A, B):
    m.cyl(B, (0, 0, 0), 0.5, 3.0, 8, r_top=0.35)
    m.cyl(B, (0.2, 2.6, 0), 0.2, 2.2, 6, r_top=0.1, rot=(0, 0, -1.0))
    m.cyl(B, (-0.2, 2.6, 0), 0.2, 2.2, 6, r_top=0.1, rot=(0, 0, 1.0))
    blob(m, A, (0, 4.8, 0), (3.6, 1.7, 3.6), 41, rings=4, seg=9)
    blob(m, A, (2.2, 4.0, 0.5), (1.6, 1.0, 1.6), 42, rings=3, seg=7)
    blob(m, A, (-2.2, 4.1, -0.5), (1.6, 1.0, 1.6), 43, rings=3, seg=7)


@asset("tree_fig", "neutral", "Fig tree, low and gnarled with broad crown",
       (0.38, 0.50, 0.22), (0.55, 0.50, 0.42), 1.8)
def tree_fig(m, A, B):
    m.cyl(B, (-0.2, 0.22 * math.sin(0.25), 0), 0.22, 1.1, 6, r_top=0.15, rot=(0, 0, 0.25))
    m.cyl(B, (0.2, 0.2 * math.sin(0.3), 0.1), 0.2, 1.2, 6, r_top=0.14, rot=(0, 0, -0.3))
    blob(m, A, (0, 2.0, 0), (2.0, 1.1, 2.0), 51, rings=4, seg=8, jitter=0.25)
    blob(m, A, (1.1, 1.6, 0.4), (1.0, 0.7, 1.0), 52, rings=3, seg=6)
    m.sphere(A, (-0.8, 1.2, 0.9), 0.18, 2, 5)  # fruit-ish bump


@asset("tree_carob", "neutral", "Carob/laurel tree, dense dark rounded crown",
       (0.12, 0.28, 0.16), BARK, 1.7)
def tree_carob(m, A, B):
    m.cyl(B, (0, 0, 0), 0.32, 1.5, 7, r_top=0.22)
    blob(m, A, (0, 2.7, 0), (1.9, 1.7, 1.9), 61, rings=4, seg=8, jitter=0.12)
    blob(m, A, (0, 1.9, 0), (1.5, 0.7, 1.5), 62, rings=3, seg=8, jitter=0.1)


@asset("tree_dead", "neutral", "Dead tree, bare grey trunk and broken branches; blight or labyrinth edge",
       DEADWOOD, (0.32, 0.27, 0.22), 0.7)
def tree_dead(m, A, B):
    m.cyl(A, (0, 0, 0), 0.38, 3.4, 7, r_top=0.14)
    m.cyl(A, (0.05, 2.0, 0), 0.1, 1.7, 5, r_top=0.03, rot=(0, 0, -0.9))
    m.cyl(A, (-0.05, 2.5, 0.05), 0.09, 1.5, 5, r_top=0.03, rot=(0.3, 0, 0.8))
    m.cyl(A, (0, 3.0, 0), 0.07, 1.0, 5, r_top=0.02, rot=(-0.8, 0, 0.1))
    m.cyl(B, (0.3, 0.12, 0.1), 0.15, 0.5, 5, r_top=0.05, rot=(0, 0, -0.8))  # root flare


@asset("tree_log", "neutral", "Fallen log lying on its side; low cover dressing",
       BARK, (0.78, 0.64, 0.45), 1.5)
def tree_log(m, A, B):
    # lies along X; pos y = radius so it rests on the ground
    m.cyl(A, (1.6, 0.4, 0), 0.4, 3.2, 8, r_top=0.36, rot=(0, 0, PI / 2))
    m.cyl(B, (-1.59, 0.4, 0), 0.36, 0.02, 8, rot=(0, 0, PI / 2), cap=True)  # pale cut end
    m.cyl(A, (0.2, 0.5, 0.35), 0.08, 0.7, 5, r_top=0.03, rot=(0.9, 0, 0))  # snapped branch


@asset("oak_stump", "neutral", "Tree stump with pale cut top and root flare",
       BARK, (0.78, 0.64, 0.45), 0.6)
def tree_stump(m, A, B):
    m.cyl(A, (0, 0, 0), 0.55, 0.7, 8, r_top=0.42)
    m.cyl(B, (0, 0.7, 0), 0.4, 0.04, 8)
    for i in range(4):
        a = i * PI / 2 + 0.4
        m.cyl(A, (0.4 * math.cos(a), 0.05, 0.4 * math.sin(a)), 0.1, 0.3, 4, r_top=0.04,
              rot=(0.5 * math.sin(a), 0, -0.5 * math.cos(a)))
