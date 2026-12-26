"""Props pack: resource nodes, bridges, ruins, camp and harbour set dressing (neutral)."""
import math

from registry import *  # noqa: F401,F403
from registry import asset, STONE, WOOD, TERRA, GOLD
from mesh import _rot

PI = math.pi


def jit(seed, i):
    """Deterministic pseudo-random value in [-1, 1)."""
    x = math.sin(seed * 12.9898 + i * 78.233) * 43758.5453
    return (x - math.floor(x)) * 2 - 1


def settle(m):
    """Shift the whole mesh so its lowest point sits on y = 0."""
    lo = m.bounds()[0][1]
    for k, ts in m.tris.items():
        m.tris[k] = [tuple((v[0], v[1] - lo, v[2]) for v in t) for t in ts]


class G:
    """Rigid group: parts are placed in local space, then rotated and moved together."""

    def __init__(self, m, pos=(0, 0, 0), rot=(0, 0, 0)):
        self.m, self.pos, self.rot = m, pos, rot

    def _p(self, lp):
        r = _rot(lp, *self.rot)
        return tuple(r[i] + self.pos[i] for i in range(3))

    def box(self, mat, lp, size, y0=True):
        self.m.box(mat, self._p(lp), size, self.rot, y0)

    def cyl(self, mat, lp, r, h, seg=8, r_top=None, cap=True):
        self.m.cyl(mat, self._p(lp), r, h, seg, r_top, self.rot, cap)

    def sphere(self, mat, lp, r, rings=4, seg=8, squash=1.0):
        self.m.sphere(mat, self._p(lp), r, rings, seg, squash, self.rot)


def prism(m, mat, pos, w, h, d, rot=(0, 0, 0)):
    """Triangular prism (gable): base w wide, ridge h high, d long along z. pos = base centre."""
    a0, b0, c0 = (-w / 2, 0, -d / 2), (w / 2, 0, -d / 2), (0, h, -d / 2)
    a1, b1, c1 = (-w / 2, 0, d / 2), (w / 2, 0, d / 2), (0, h, d / 2)
    t = [(a0, b0, c0), (a1, b1, c1)]
    for p, q, r, s in [(a0, b0, b1, a1), (b0, c0, c1, b1), (c0, a0, a1, c1)]:
        t += [(p, q, r), (p, r, s)]
    m._add(mat, t, pos, rot)


def cylx(m, mat, x0, y, z, r, length, seg=8, r_top=None):
    m.cyl(mat, (x0, y, z), r, length, seg, r_top, rot=(0, 0, -PI / 2))


def cylz(m, mat, x, y, z0, r, length, seg=8, r_top=None):
    m.cyl(mat, (x, y, z0), r, length, seg, r_top, rot=(PI / 2, 0, 0))


def rock(m, mat, x, z, r, h, seed, seg=6, top=0.5):
    m.cyl(mat, (x, 0, z), r, h, seg, r * top, rot=(jit(seed, 1) * 0.12, jit(seed, 2) * PI, jit(seed, 3) * 0.12))


def arch_blocks(m, mat, cx, cy, R, a0, a1, n, thick, depth, rotx=0.0):
    """Voussoir blocks on a circle in the XY plane, from angle a0 to a1 (radians)."""
    for i in range(n):
        a = a0 + (a1 - a0) * i / max(1, n - 1)
        tan = R * abs(a1 - a0) / max(1, n - 1) * 1.02 + 0.02
        m.box(mat, (cx + R * math.cos(a), cy + R * math.sin(a), 0), (tan, thick, depth),
              rot=(0, 0, a - PI / 2), y0=False)


# ---- Resource nodes ----------------------------------------------------------

def _ore(m, A, B, seed, n_crystal):
    m.cyl(A, (0, 0, 0), 1.5, 0.8, 7, 1.0)
    for i, (x, z, r, h) in enumerate([(-0.5, 0.1, 0.85, 1.7), (0.6, -0.4, 0.7, 1.3), (0.2, 0.7, 0.65, 1.0),
                                      (-0.2, -0.7, 0.6, 1.2), (0.9, 0.5, 0.45, 0.7), (-1.0, -0.6, 0.45, 0.8)]):
        rock(m, A, x + jit(seed, i) * 0.1, z, r, h, seed + i, 6 + i % 2)
    for i in range(n_crystal):
        a = 2 * PI * i / n_crystal + jit(seed, 20 + i) * 0.4
        d = 0.5 + 0.5 * abs(jit(seed, 30 + i))
        hh = 0.35 + 0.25 * abs(jit(seed, 40 + i))
        m.box(B, (math.cos(a) * d, 0.65 + 0.7 * abs(jit(seed, 50 + i)), math.sin(a) * d), (0.2, hh, 0.2),
              rot=(jit(seed, 60 + i) * 0.7, a, jit(seed, 70 + i) * 0.7))
    for i in range(4):  # glinting nuggets at the foot
        a = i * 1.7 + seed
        m.box(B, (math.cos(a) * 1.35, 0, math.sin(a) * 1.35), (0.22, 0.16, 0.2), rot=(0.3, a, 0.2))
    settle(m)


@asset("ore_vein_bronze", "neutral", "Resource node: copper-bronze ore outcrop with glinting ore seams",
       (0.40, 0.37, 0.34), (0.84, 0.48, 0.20), 1.7)
def ore_vein_bronze(m, A, B):
    _ore(m, A, B, 3, 7)


@asset("ore_vein_silver", "neutral", "Resource node: pale rock with silver glints",
       (0.48, 0.48, 0.52), (0.88, 0.90, 0.96), 1.7)
def ore_vein_silver(m, A, B):
    _ore(m, A, B, 11, 9)


# ---- Bridges -----------------------------------------------------------------

@asset("stone_bridge_segment", "neutral", "4 m stone arch bridge segment, runs along local Z",
       STONE, (0.74, 0.62, 0.40), 2.5)
def stone_bridge_segment(m, A, B):
    for z in (-1.5, 1.5):
        m.box(A, (0, 0, z), (3.0, 1.2, 1.0))
    for i in range(7):  # arch ring across the river (opening runs along X)
        a = 0.3 + (PI - 0.6) * i / 6
        m.box(A, (0, 1.0 * math.sin(a), 1.0 * math.cos(a)), (3.0, 0.35, 0.5), rot=(PI / 2 - a, 0, 0), y0=False)
    m.box(A, (0, 1.2, 0), (3.0, 0.3, 4.0))
    for x in (-1.35, 1.35):
        m.box(A, (x, 1.5, 0), (0.3, 0.5, 4.0))
        m.box(B, (x, 2.0, 0), (0.4, 0.12, 4.1))
    for z in (-1.95, 1.95):
        for x in (-1.35, 1.35):
            m.box(B, (x, 2.0, z), (0.42, 0.3, 0.2))
    settle(m)


@asset("wooden_bridge_segment", "neutral", "4 m plank bridge segment, runs along local Z",
       WOOD, (0.30, 0.20, 0.12), 2.3)
def wooden_bridge_segment(m, A, B):
    for i in range(8):
        m.box(A, (0, 0.55, -1.75 + i * 0.5), (2.4, 0.1, 0.44 + 0.02 * jit(5, i)))
    for x in (-0.9, 0.9):
        m.box(B, (x, 0.35, 0), (0.2, 0.2, 4.0))
    for z in (-1.9, 1.9):
        for x in (-1.15, 1.15):
            m.cyl(B, (x, 0, z), 0.1, 1.3, 6)
        m.box(B, (0, 0.2, z), (2.5, 0.18, 0.18))
    for x in (-1.15, 1.15):
        cylz(m, A, x, 1.15, -2.0, 0.05, 4.0, 5)
        cylz(m, A, x, 0.8, -2.0, 0.04, 4.0, 5)
    settle(m)


# ---- Ruins and shrines -------------------------------------------------------

@asset("ruined_arch", "neutral", "Broken stone arch with fallen blocks; cover and landmark",
       (0.66, 0.63, 0.56), (0.45, 0.50, 0.32), 3.0)
def ruined_arch(m, A, B):
    m.box(A, (0, 0, 0), (4.6, 0.3, 1.4))
    m.cyl(A, (-1.6, 0.3, 0), 0.4, 3.6, 8, 0.34)
    m.box(A, (-1.6, 3.9, 0), (1.0, 0.25, 1.0))
    m.cyl(A, (1.6, 0.3, 0), 0.4, 1.9, 8, 0.36)
    m.box(A, (1.6, 2.2, 0), (0.6, 0.35, 0.7), rot=(0, 0.3, 0.45))  # jagged break
    arch_blocks(m, A, 0, 4.0, 1.6, PI - 0.15, PI / 2 + 0.2, 5, 0.45, 0.9)
    arch_blocks(m, A, 0, 4.0, 1.6, 0.05, 0.4, 2, 0.45, 0.9)
    for i, (x, z, s, r) in enumerate([(0.4, 1.3, 0.7, 0.4), (-0.6, -1.2, 0.5, 1.1), (2.4, 0.9, 0.6, 0.2), (1.0, 0.9, 0.45, 0.8)]):
        m.box(A, (x, 0.3, z), (s, s * 0.7, s * 1.1), rot=(0.1, r, 0.15))
    m.cyl(A, (0.6, 0.3, -0.9), 0.3, 0.6, 8, rot=(0, 0, 1.25))  # fallen drum
    for i in range(6):  # creeping moss
        m.box(B, (-1.9 + i * 0.8 + jit(2, i) * 0.2, 0.3, 0.55), (0.45, 0.06, 0.3), rot=(0, jit(2, i), 0))
    m.box(B, (-1.6, 3.6, 0.38), (0.5, 0.25, 0.1))
    settle(m)


@asset("broken_statue", "neutral", "Toppled-headed marble statue on a plinth",
       (0.58, 0.56, 0.52), (0.88, 0.86, 0.80), 1.4)
def broken_statue(m, A, B):
    m.box(A, (0, 0, 0), (1.5, 0.5, 1.5))
    m.box(A, (0, 0.5, 0), (1.1, 0.3, 1.1))
    m.cyl(B, (0, 0.8, 0), 0.38, 1.0, 8, 0.32)  # robed legs
    m.cyl(B, (0, 1.8, 0), 0.36, 0.8, 8, 0.34)  # torso
    m.box(B, (0.0, 2.6, 0), (0.55, 0.12, 0.45), rot=(0, 0, 0.3))  # jagged neck break
    m.box(B, (-0.5, 2.2, 0), (0.18, 0.6, 0.18), rot=(0, 0, 0.9))  # raised arm stump
    m.sphere(B, (0.75, 0.4, 0.75), 0.24, squash=1.15)  # fallen head
    m.box(B, (0.55, 0, -0.6), (0.4, 0.28, 0.3), rot=(0, 0.6, 0))
    m.box(B, (-0.7, 0, 0.8), (0.3, 0.18, 0.25), rot=(0, 1.3, 0))
    m.box(A, (0.95, 0, 0.1), (0.25, 0.2, 0.3), rot=(0, 0.2, 0))
    settle(m)


@asset("altar_shrine", "neutral", "Small open sanctuary with offering fire; Favor shrine",
       (0.80, 0.77, 0.70), GOLD, 2.3)
def altar_shrine(m, A, B):
    m.box(A, (0, 0, 0), (4.2, 0.25, 4.2))
    m.box(A, (0, 0.25, 0), (3.6, 0.25, 3.6))
    for x in (-1.5, 1.5):
        for z in (-1.5, 1.5):
            m.cyl(A, (x, 0.5, z), 0.22, 2.2, 8, 0.2)
            m.box(B, (x, 0.5, z), (0.55, 0.12, 0.55))
    m.box(A, (0, 2.7, 0), (3.8, 0.25, 3.8))
    prism(m, A, (0, 2.95, 0), 4.0, 0.9, 3.9)
    m.box(A, (0, 0.5, 0), (1.2, 0.8, 0.8))  # altar block
    m.box(B, (0, 1.3, 0), (1.35, 0.1, 0.95))
    m.cyl(B, (0, 1.4, 0), 0.3, 0.2, 8, 0.4)  # brazier bowl
    m.cyl(B, (0, 1.6, 0), 0.22, 0.45, 6, 0.0)  # flame
    settle(m)


@asset("amphora_pile", "neutral", "Stacked storage jars; cover and loot dressing",
       TERRA, (0.30, 0.18, 0.12), 1.2)
def amphora_pile(m, A, B):
    def amph(pos, rot, s=1.0):
        g = G(m, pos, rot)
        g.cyl(A, (0, 0, 0), 0.07 * s, 0.1 * s, 6)
        g.sphere(A, (0, 0.36 * s, 0), 0.27 * s, squash=1.25)
        g.cyl(A, (0, 0.62 * s, 0), 0.12 * s, 0.3 * s, 8, 0.09 * s)
        g.cyl(B, (0, 0.9 * s, 0), 0.12 * s, 0.06 * s, 8)
        for x in (-0.15 * s, 0.15 * s):
            g.box(B, (x, 0.65 * s, 0), (0.04 * s, 0.3 * s, 0.07 * s))
    for i, (x, z) in enumerate([(-0.4, -0.3), (0.35, -0.35), (0.0, 0.25), (-0.6, 0.5), (0.7, 0.3)]):
        amph((x, 0, z), (0, jit(9, i) * 3, 0))
    amph((0.0, 0.55, -0.1), (0, 0.5, 1.45), 0.95)
    amph((-0.9, 0.0, -0.2), (0.1, 0.9, 1.5), 0.9)
    settle(m)


@asset("wooden_fence_segment", "neutral", "4 m picket fence section along local X",
       WOOD, (0.28, 0.19, 0.11), 2.0)
def wooden_fence_segment(m, A, B):
    for x in (-1.9, 0, 1.9):
        m.box(B, (x, 0, 0), (0.2, 1.3, 0.2))
    for y in (0.35, 0.85):
        m.box(B, (0, y, 0.12), (4.0, 0.12, 0.08))
    for i in range(14):
        x = -1.8 + i * 3.6 / 13
        h = 1.05 + 0.08 * jit(4, i)
        m.box(A, (x, 0, -0.04), (0.18, h, 0.06))
        m.cyl(A, (x, h, -0.04), 0.09, 0.14, 4, 0.0)
    settle(m)


@asset("campfire_pit", "neutral", "Ring of stones with logs and a live fire",
       (0.58, 0.54, 0.48), (0.96, 0.52, 0.12), 1.0)
def campfire_pit(m, A, B):
    for i in range(9):
        a = 2 * PI * i / 9
        m.cyl(A, (math.cos(a) * 0.8, 0, math.sin(a) * 0.8), 0.22 + 0.04 * jit(6, i), 0.25, 6, 0.16, rot=(0, a, 0))
    for i in range(4):
        a = i * PI / 4 * 1.0 + 0.3
        g = G(m, (0, 0.2, 0), (0, a, 0))
        cylx(m, A, -0.45 * math.cos(a), 0.17 + 0.1 * (i % 2), -0.45 * math.sin(a), 0.09, 0.9, 6)
    m.cyl(B, (0, 0.1, 0), 0.4, 1.0, 6, 0.0)
    m.cyl(B, (0.2, 0.1, 0.15), 0.22, 0.7, 5, 0.0)
    m.cyl(B, (-0.22, 0.1, -0.1), 0.2, 0.6, 5, 0.0)
    settle(m)


@asset("watch_beacon", "neutral", "Hilltop signal tower with fire basket",
       WOOD, (1.0, 0.55, 0.12), 1.6)
def watch_beacon(m, A, B):
    for sx in (-1, 1):
        for sz in (-1, 1):
            m.cyl(A, (sx * 0.9, 0, sz * 0.9), 0.12, 4.2, 6, 0.09, rot=(-sz * 0.115, 0, sx * 0.115))
    for y, s in ((0.8, 0.85), (2.0, 0.72), (3.1, 0.62)):
        for sg in (-1, 1):
            m.box(A, (0, y, sg * s), (2 * s + 0.1, 0.1, 0.1), y0=False)
            m.box(A, (sg * s, y, 0), (0.1, 0.1, 2 * s + 0.1), y0=False)
    m.box(A, (0, 4.1, 0), (1.9, 0.12, 1.9))
    m.cyl(A, (0, 4.22, 0), 0.5, 0.45, 8, 0.65)  # iron fire basket
    m.cyl(B, (0, 4.6, 0), 0.5, 1.0, 7, 0.0)
    m.cyl(B, (0.2, 4.6, 0.1), 0.25, 0.8, 5, 0.0)
    for i in range(4):
        a = i * PI / 2 + 0.7
        m.box(A, (math.cos(a) * 0.82, 4.22, math.sin(a) * 0.82), (0.08, 0.5, 0.08), rot=(0, a, 0.0))
    settle(m)


@asset("milestone_hermes_herm", "neutral", "Hermes herm road marker: pillar with head and cap",
       (0.66, 0.63, 0.56), (0.80, 0.60, 0.22), 0.6)
def milestone_hermes_herm(m, A, B):
    m.box(A, (0, 0, 0), (0.8, 0.2, 0.8))
    m.cyl(A, (0, 0.2, 0), 0.34, 1.2, 4, 0.26, rot=(0, PI / 4, 0))
    for x in (-0.28, 0.28):
        m.box(A, (x, 1.0, 0.15), (0.12, 0.12, 0.18))  # arm stubs
    m.box(B, (0, 0.9, 0.24), (0.3, 0.05, 0.03))  # carved band
    m.sphere(A, (0, 1.65, 0), 0.24, squash=1.05)
    m.cyl(B, (0, 1.78, 0), 0.34, 0.04, 10)  # petasos brim
    m.cyl(B, (0, 1.82, 0), 0.2, 0.14, 8, 0.1)
    m.box(B, (0, 1.58, 0.2), (0.16, 0.05, 0.05))
    settle(m)


@asset("stone_well", "neutral", "Round stone well with windlass roof",
       (0.60, 0.58, 0.52), WOOD, 1.3)
def stone_well(m, A, B):
    n = 10
    for i in range(n):
        a = 2 * PI * i / n
        m.box(A, (math.cos(a) * 0.75, 0, math.sin(a) * 0.75), (0.55, 0.95, 0.45), rot=(0, -a + PI / 2, 0))
    m.cyl(A, (0, 0, 0), 0.62, 0.3, 10)
    for x in (-0.8, 0.8):
        m.box(B, (x, 0.9, 0), (0.12, 1.5, 0.12))
    cylx(m, B, -0.9, 1.9, 0, 0.09, 1.8, 6)
    prism(m, B, (0, 2.4, 0), 2.0, 0.7, 1.7)
    m.cyl(B, (0, 1.05, 0), 0.02, 0.8, 4)
    m.cyl(B, (0, 0.78, 0), 0.14, 0.2, 7, 0.17)  # bucket
    settle(m)


@asset("wooden_cart", "neutral", "Two-wheeled hand/ox cart with sacks",
       WOOD, (0.25, 0.18, 0.12), 1.8)
def wooden_cart(m, A, B):
    R = 0.55
    for x in (-0.75, 0.75):
        for i in range(10):
            a = 2 * PI * i / 10
            m.box(B, (x, R + R * math.sin(a), R * math.cos(a)), (0.1, 0.12, 0.38), rot=(PI / 2 - a, 0, 0), y0=False)  # end to end round the wheel
        for a in (0, PI / 4, PI / 2, 3 * PI / 4):
            m.box(A, (x, R, 0), (0.07, 0.07, 2 * R), rot=(a, 0, 0), y0=False)
        cylx(m, B, x - 0.06, R, 0, 0.1, 0.12, 6)
    cylx(m, B, -0.8, R, 0, 0.05, 1.6, 6)
    m.box(A, (0, 0.65, 0), (1.3, 0.1, 1.9))
    for sx in (-1, 1):
        m.box(A, (sx * 0.62, 0.75, 0), (0.06, 0.4, 1.9))
    for sz in (-1, 1):
        m.box(A, (0, 0.75, sz * 0.92), (1.3, 0.4, 0.06))
    for x in (-0.3, 0.3):
        cylz(m, A, x, 0.66, 0.9, 0.045, 1.5, 5)  # shafts, under the bed
    m.sphere(B, (-0.25, 1.0, -0.3), 0.28, squash=0.8)
    m.sphere(B, (0.25, 1.0, -0.4), 0.26, squash=0.8)
    m.sphere(B, (0.0, 1.0, 0.3), 0.27, squash=0.8)
    settle(m)


@asset("market_stall", "neutral", "Cloth-roofed trading stall with goods",
       (0.74, 0.34, 0.24), (0.50, 0.34, 0.20), 1.8)
def market_stall(m, A, B):
    for x in (-1.4, 1.4):
        m.cyl(B, (x, 0, -0.9), 0.07, 2.6, 6)
        m.cyl(B, (x, 0, 0.9), 0.07, 1.9, 6)
    for i in range(4):
        m.box(A, (-1.2 + i * 0.8, 2.15, 0.05), (0.78, 0.05, 2.4), rot=(0.3, 0, 0), y0=False) if i % 2 == 0 else \
            m.box(B, (-1.2 + i * 0.8, 2.15, 0.05), (0.78, 0.05, 2.4), rot=(0.3, 0, 0), y0=False)
    m.box(A, (0, 1.65, 1.2), (3.2, 0.3, 0.05))  # fringe
    m.box(B, (0, 0.8, 0.9), (3.0, 0.1, 0.9))
    m.box(B, (0, 0, 0.9), (2.8, 0.8, 0.8))
    for i, x in enumerate((-1.0, -0.3, 0.4, 1.0)):
        m.sphere(A, (x, 0.98, 0.9 + 0.1 * jit(8, i)), 0.15, 3, 6)
    m.box(B, (-1.1, 0, -0.5), (0.6, 0.5, 0.5))
    m.box(B, (1.0, 0, -0.5), (0.6, 0.7, 0.5), rot=(0, 0.2, 0))
    m.cyl(A, (0.1, 0, -0.5), 0.3, 0.5, 8)
    settle(m)


@asset("tent_camp", "neutral", "Pair of canvas tents with bedroll",
       (0.82, 0.76, 0.60), (0.40, 0.28, 0.16), 2.6)
def tent_camp(m, A, B):
    prism(m, A, (-0.7, 0, 0), 2.6, 1.8, 3.2)
    cylz(m, B, -0.7, 1.8, -1.7, 0.04, 3.4, 5)
    for z in (-1.7, 1.7):
        m.cyl(B, (-0.7, 0, z), 0.05, 2.0, 5)
    prism(m, A, (1.7, 0, 1.6), 1.7, 1.2, 2.0, rot=(0, 0.6, 0))
    m.box(B, (-0.7, 0, 1.62), (0.6, 1.2, 0.05))  # door flap shadow
    for i in range(3):
        a = i * 2.1 + 0.4
        m.cyl(B, (-0.7 + math.cos(a) * 2.0, 0, math.sin(a) * 2.2), 0.04, 0.35, 4)
    cylx(m, B, 0.9, 0.12, -1.5, 0.14, 1.0, 6)  # bedroll
    settle(m)


@asset("pier_dock_segment", "neutral", "4 m timber pier on piles, runs along local Z",
       WOOD, (0.55, 0.50, 0.40), 2.4)
def pier_dock_segment(m, A, B):
    for i in range(8):
        m.box(A, (0, 0.95, -1.75 + i * 0.5), (2.4, 0.1, 0.44))
    for x in (-1.0, 1.0):
        m.box(A, (x, 0.8, 0), (0.18, 0.15, 4.0))
        for z in (-1.8, 0, 1.8):
            m.cyl(B, (x, 0, z), 0.13, 1.5, 6, 0.12)
    for z in (-1.4, 1.4):
        m.cyl(B, (1.0, 1.05, z), 0.1, 0.35, 6, 0.08)  # bollards
    m.cyl(B, (-0.7, 1.05, 0.9), 0.3, 0.12, 8, 0.28)  # rope coil
    m.cyl(B, (-0.7, 1.17, 0.9), 0.2, 0.06, 8)
    settle(m)


@asset("lighthouse_small", "neutral", "Small harbour lighthouse with banded tower",
       (0.90, 0.88, 0.82), (0.78, 0.30, 0.22), 2.5)
def lighthouse_small(m, A, B):
    m.cyl(A, (0, 0, 0), 2.4, 0.6, 12, 2.1)
    m.cyl(A, (0, 0.6, 0), 1.8, 3.0, 12, 1.5)
    m.cyl(B, (0, 3.6, 0), 1.5, 1.6, 12, 1.35)
    m.cyl(A, (0, 5.2, 0), 1.35, 2.6, 12, 1.15)
    m.cyl(B, (0, 7.8, 0), 1.15, 1.2, 12, 1.0)
    m.cyl(A, (0, 9.0, 0), 1.7, 0.25, 12)  # gallery
    for i in range(8):
        a = 2 * PI * i / 8
        m.box(B, (math.cos(a) * 1.55, 9.25, math.sin(a) * 1.55), (0.08, 0.6, 0.08))
    m.cyl(B, (0, 9.25, 0), 0.9, 1.3, 8, 0.85)  # lantern room
    m.sphere(A, (0, 9.9, 0), 0.4, 3, 6)
    m.cyl(B, (0, 10.55, 0), 1.2, 0.8, 8, 0.0)  # roof
    m.box(B, (0, 0.6, 1.7), (0.7, 1.2, 0.3))  # door
    settle(m)


@asset("ship_wreck", "neutral", "Beached trireme wreck: bare ribs and torn sail",
       (0.40, 0.31, 0.22), (0.80, 0.75, 0.60), 4.0)
def ship_wreck(m, A, B):
    m.box(A, (0, 0, 0), (0.3, 0.3, 7.0))
    m.box(A, (0, 0.2, 3.7), (0.2, 0.9, 0.3), rot=(-0.5, 0, 0))  # prow post
    for i in range(9):
        z = -3.2 + i * 0.8
        if i in (2, 6):
            continue
        hh = 0.6 + 1.6 * math.sqrt(max(0.0, 1 - (z / 3.9) ** 2)) * (0.75 if i % 3 else 1.0)
        for sx in (-1, 1):
            if i == 7 and sx == 1:
                hh *= 0.4
            m.box(A, (sx * 0.1, 0.1, z), (0.14, hh, 0.16), rot=(0, 0, -sx * 0.62))
    for sx in (-1, 1):  # surviving planks
        for k, (y, off) in enumerate(((0.35, 0.55), (0.75, 0.9))):
            m.box(A, (sx * off, y, -1.0 - 0.6 * k), (0.07, 0.17, 3.0 - k), rot=(0, 0, -sx * 0.55))
    m.cyl(A, (0.1, 0.2, -0.4), 0.11, 2.4, 6, 0.08, rot=(0.05, 0, 0.2))  # broken mast
    m.cyl(A, (-1.1, 0.12, 1.3), 0.09, 2.6, 6, rot=(PI / 2 - 0.1, 0.3, 0))  # fallen yard
    m.box(B, (0.5, 1.4, -0.4), (0.04, 1.3, 0.9), rot=(0.1, 0.2, 0.2), y0=False)
    m.box(B, (-0.9, 0.28, 1.0), (0.9, 0.04, 1.4), rot=(0, 0.4, 0.05))  # sail on sand
    settle(m)


@asset("harbor_crane", "neutral", "Wooden treadwheel crane for loading ships",
       WOOD, (0.30, 0.28, 0.26), 2.8)
def harbor_crane(m, A, B):
    m.box(B, (0, 0, 0), (2.6, 0.3, 2.2))
    for sz in (-1, 1):
        m.box(A, (-0.3, 0.3, sz * 0.7), (0.2, 3.8, 0.2), rot=(0, 0, 0.1))
        m.box(A, (0.3, 0.3, sz * 0.7), (0.2, 3.8, 0.2), rot=(0, 0, -0.1))
    m.cyl(A, (0, 4.1, -0.9), 0.1, 1.8, 6, rot=(PI / 2, 0, 0))  # axle
    m.box(A, (0, 3.9, 0), (3.5, 0.2, 0.22), rot=(0, 0, 0.55), y0=False)  # boom, rising to +x
    tip = (3.5 / 2 * math.cos(0.55) + 0, 3.9 + 3.5 / 2 * math.sin(0.55))
    m.cyl(B, (tip[0], 1.9, 0), 0.02, tip[1] - 1.9, 4)  # rope
    m.box(B, (tip[0], 1.5, 0), (0.5, 0.4, 0.5))  # hook crate
    for z in (-1.0, 1.0):  # treadwheel (axis Z) beside the mast
        for i in range(10):
            a = 2 * PI * i / 10
            m.box(A, (-1.6 + math.cos(a) * 0.95, 1.2 + math.sin(a) * 0.95, z), (0.4, 0.1, 0.12), rot=(0, 0, a + PI / 2), y0=False)
        m.box(A, (-1.6, 1.2, z), (1.9, 0.08, 0.1), y0=False)
        m.box(A, (-1.6, 1.2, z), (0.08, 1.9, 0.1), y0=False)
    cylz(m, B, -1.6, 1.2, -1.0, 0.07, 2.0, 5)
    settle(m)


@asset("olive_press", "neutral", "Stone millstone basin with timber lever press",
       (0.62, 0.59, 0.52), (0.48, 0.32, 0.18), 2.4)
def olive_press(m, A, B):
    m.cyl(A, (-0.8, 0, 0), 1.3, 0.35, 12, 1.2)
    m.cyl(B, (-0.8, 0.35, 0), 0.08, 1.3, 6)  # central post
    for sx in (-1, 1):
        m.box(B, (1.7 + sx * 0.45, 0, -0.7), (0.15, 2.0, 0.15))
    m.box(B, (1.7, 0.1, -0.7), (1.1, 0.2, 0.3))
    m.box(B, (1.0, 1.7, -0.7), (3.2, 0.18, 0.25), rot=(0, 0, 0.06), y0=False)  # lever beam
    m.cyl(A, (2.55, 0.3, -0.7), 0.4, 0.7, 7, 0.35)  # counterweight stone
    for i, (x, z) in enumerate(((1.0, 1.1), (1.8, 0.9))):
        m.cyl(B, (x, 0, z), 0.3, 0.45, 8, 0.24)  # baskets
    # millstone: a vertical disc resting on the basin, driven by a beam on the post
    cylz(m, A, -0.8, 0.85, 0.2, 0.5, 0.28, 12)
    cylx(m, B, -1.7, 0.85, 0.34, 0.06, 1.8, 5)
    settle(m)


@asset("standing_stone_circle_piece", "neutral", "Trilithon from a standing-stone circle, one fallen stone",
       (0.50, 0.50, 0.47), (0.35, 0.50, 0.30), 2.2)
def standing_stone_circle_piece(m, A, B):
    m.box(A, (0, 0, 0), (4.0, 0.15, 1.6))
    for x in (-1.1, 1.1):
        m.box(A, (x, 0.15, 0), (0.8 + 0.1 * jit(1, int(x * 3)), 2.8, 0.7), rot=(0, 0.06 * x, 0.03 * x))
        m.box(B, (x, 0.15, 0.36), (0.5, 0.2, 0.05))  # lichen
    m.box(A, (0, 2.95, 0), (3.2, 0.55, 0.75), rot=(0, 0.04, 0.02))
    m.box(B, (0.3, 3.5, 0.0), (0.9, 0.06, 0.5))
    m.box(A, (1.6, 0.15, 1.6), (0.7, 0.6, 1.9), rot=(0, 0.5, 0))  # fallen stone
    m.box(B, (1.7, 0.75, 1.6), (0.4, 0.05, 0.9), rot=(0, 0.5, 0))
    m.box(A, (-1.9, 0.15, 1.2), (0.55, 1.1, 0.5), rot=(0, 0.2, 0.05))
    settle(m)
