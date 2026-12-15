"""Buildings C: Argo ship interior/base set and 1.6 m-grid tactical mission terrain."""
import math

from registry import *  # noqa: F401,F403
from registry import asset, STONE, WOOD, TERRA, GOLD

PI = math.pi
TEAL = (0.12, 0.52, 0.55)
TEAL_D = (0.08, 0.36, 0.40)
OAK = (0.48, 0.33, 0.18)
RUIN = (0.64, 0.60, 0.52)
OCHRE = (0.78, 0.60, 0.30)
T = 1.6  # tile size


def jit(seed, i):
    x = math.sin(seed * 12.9898 + i * 78.233) * 43758.5453
    return (x - math.floor(x)) * 2 - 1


def settle(m):
    lo = m.bounds()[0][1]
    for k, ts in m.tris.items():
        m.tris[k] = [tuple((v[0], v[1] - lo, v[2]) for v in t) for t in ts]


def prism(m, mat, pos, w, h, d, rot=(0, 0, 0)):
    """Gable prism: base w (x), ridge h, length d (z)."""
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


def plank_deck(m, mat, w, d, y, thick=0.08, step=0.4, seed=1):
    n = int(d / step)
    for i in range(n):
        m.box(mat, (0, y, -d / 2 + (i + 0.5) * d / n), (w, thick, d / n - 0.02 + 0.01 * jit(seed, i)))


# ---------------------------------------------------------------- Argo ship

@asset("argo_deck_mast_crow_nest", "argo", "Argo mast with yard, furled sail and lookout crow's nest; deck piece, footprint 1.6 m",
       TEAL, GOLD, 1.2)
def argo_deck_mast_crow_nest(m, A, B):
    m.cyl(B, (0, 0, 0), 0.5, 0.25, 8, 0.4)  # partner block
    m.cyl(B, (0, 0.25, 0), 0.16, 5.4, 8, 0.1)  # mast (wood accent)
    cylx(m, B, -1.6, 4.2, 0, 0.07, 3.2, 6)  # yard
    m.box(A, (0, 3.5, 0), (2.8, 0.7, 0.14))  # furled sail band
    for i in range(7):
        m.box(A, (-1.2 + i * 0.4, 3.45, 0.0), (0.05, 0.8, 0.2))
    for x in (-1.5, 1.5):
        m.box(B, (x, 4.2, 0), (0.12, 0.12, 0.12))
    m.cyl(B, (0, 4.9, 0), 0.5, 0.12, 8)  # nest floor
    for i in range(8):
        a = 2 * PI * i / 8
        m.box(A, (0.48 * math.cos(a), 4.95, 0.48 * math.sin(a)), (0.1, 0.45, 0.1), rot=(0, -a, 0))
    m.cyl(A, (0, 5.4, 0), 0.5, 0.1, 8)  # rim
    m.cyl(B, (0, 5.5, 0), 0.06, 0.5, 6, 0.0)  # pennant pole tip
    m.box(A, (0.2, 5.75, 0), (0.45, 0.2, 0.03))
    for a in (0.6, 2.2, 3.8, 5.4):  # shrouds
        m.box(B, (0.25 * math.cos(a), 1.0, 0.25 * math.sin(a)), (0.03, 2.4, 0.03),
              rot=(0.0, -a, 0.0), y0=True)
    settle(m)


@asset("argo_oar_bank_segment", "argo", "Argo rowing bench pair with two oars out of the gunwale; 1.6 m deck segment (one tile)",
       TEAL, GOLD, 1.3)
def argo_oar_bank_segment(m, A, B):
    plank_deck(m, B, 1.6, 1.6, 0.0, 0.1, 0.4)
    for x in (-0.75, 0.75):  # gunwale
        m.box(A, (x, 0.1, 0), (0.1, 0.6, 1.6))
        m.box(B, (x, 0.7, 0), (0.16, 0.08, 1.6))
    for z in (-0.45, 0.45):  # benches
        m.box(B, (0, 0.38, z), (1.3, 0.1, 0.28))
        for x in (-0.55, 0.55):
            m.box(A, (x, 0.1, z), (0.1, 0.28, 0.24))
    for z in (-0.45, 0.45):
        for s in (-1, 1):  # oar through a port, angled out and down
            m.box(B, (s * 0.75, 0.55, z), (0.14, 0.14, 0.14))
            m.cyl(B, (s * 1.55, 0.05, z), 0.04, 1.2, 6, rot=(0, 0, s * 1.05))
            m.box(A, (s * 1.62, 0.02, z), (0.4, 0.06, 0.22), rot=(0, 0, -s * 0.55), y0=False)
    settle(m)


@asset("argo_cabin_war_room", "argo", "Argo stern cabin: war table with chart, lamps, stools; 3.2 x 3.2 m (2x2 tiles)",
       TEAL, GOLD, 2.4)
def argo_cabin_war_room(m, A, B):
    m.box(B, (0, 0, 0), (3.2, 0.1, 3.2))
    for x in (-1.55, 1.55):
        m.box(A, (x, 0.1, 0), (0.1, 2.0, 3.2))
    m.box(A, (0, 0.1, -1.55), (3.2, 2.0, 0.1))
    for z in (-1.5, 0.0, 1.5):  # open roof beams (keeps the interior visible)
        m.box(A, (0, 2.1, z), (3.2, 0.1, 0.12))
    m.box(B, (0, 0.1, 0.4), (0.8, 0.12, 0.3))
    for x in (-0.7, 0.7):  # table legs and top
        for z in (-0.4, 0.4):
            m.box(B, (x, 0.1, z), (0.12, 0.7, 0.12))
    m.box(B, (0, 0.8, 0), (1.8, 0.1, 1.1))
    m.box(A, (0, 0.9, 0), (1.6, 0.03, 0.9))  # map
    for i, (x, z) in enumerate([(-0.5, -0.2), (0.1, 0.25), (0.55, -0.15), (-0.2, 0.3)]):
        m.cyl(B, (x, 0.93, z), 0.06, 0.16, 6, 0.04)  # tokens
    for x, z in [(-1.2, 0.9), (1.2, 0.9), (0, -1.0)]:
        m.cyl(B, (x, 0.1, z), 0.22, 0.4, 7)
    m.cyl(B, (-1.4, 1.3, -1.4), 0.1, 0.25, 6, 0.06)  # lamp
    m.sphere(A, (-1.4, 1.6, -1.4), 0.1, 3, 6)
    m.cyl(B, (1.4, 1.3, -1.4), 0.1, 0.25, 6, 0.06)
    m.sphere(A, (1.4, 1.6, -1.4), 0.1, 3, 6)
    settle(m)


@asset("argo_forge_hold", "argo", "Argo lower-hold forge for upgrades: anvil, furnace, quench barrel, rack; 3.2 x 3.2 m (2x2 tiles)",
       TEAL, GOLD, 2.4)
def argo_forge_hold(m, A, B):
    m.box(A, (0, 0, 0), (3.2, 0.12, 3.2))
    m.box(A, (0, 0.12, -1.5), (3.2, 2.0, 0.2))
    for x in (-1.5, 1.5):
        m.box(A, (x, 0.12, 0), (0.2, 2.0, 3.0))
    m.box(B, (-0.7, 0.12, -1.0), (1.2, 1.1, 0.9))  # furnace
    m.box(A, (-0.7, 0.9, -1.0), (0.7, 0.4, 0.95))  # glowing mouth
    m.cyl(B, (-0.7, 1.22, -1.1), 0.25, 0.9, 8, 0.15)  # chimney
    m.cyl(B, (0.6, 0.12, 0.2), 0.22, 0.55, 8, 0.18)  # anvil stump
    m.box(A, (0.6, 0.67, 0.2), (0.55, 0.12, 0.2))
    m.box(A, (0.95, 0.72, 0.2), (0.3, 0.07, 0.1), rot=(0, 0, 0.0))
    m.box(A, (0.6, 0.79, 0.2), (0.25, 0.1, 0.15))
    m.cyl(A, (-0.9, 0.12, 0.6), 0.32, 0.7, 8, 0.38)  # quench barrel
    m.cyl(B, (-0.9, 0.82, 0.6), 0.34, 0.05, 8)
    for i in range(4):  # weapon rack on wall
        m.box(B, (1.0, 0.6 + i * 0.35, -1.38), (1.2, 0.05, 0.08))
    for i in range(3):
        m.box(A, (0.65 + i * 0.35, 0.8, -1.35), (0.07, 1.0, 0.04))
    m.box(B, (1.1, 0.12, 1.0), (0.6, 0.4, 0.5))  # ingot crate
    for i in range(3):
        m.box(A, (1.0 + 0.1 * i, 0.52, 1.0), (0.2, 0.1, 0.35))
    settle(m)


@asset("argo_infirmary_bunks", "argo", "Argo infirmary: two stacked bunks, herb shelf, basin; 1.6 x 3.2 m (1x2 tiles)",
       TEAL, GOLD, 2.0)
def argo_infirmary_bunks(m, A, B):
    for z in (-1.4, 1.4):
        for x in (-0.7, 0.7):
            m.box(B, (x, 0, z), (0.1, 1.6, 0.1))
    for lvl in (0.3, 1.0):
        for z in (-0.5, 0.9):
            pass
    for b in (-0.55, 0.55):
        for lvl in (0.35, 1.05):
            m.box(B, (b * 0.0 + (0.0 if False else 0.0), lvl, 0), (0.0001 + 0.0, 0.0001, 0.0001)) if False else None
    # two bunks, each 1.4 long on z, stacked
    for z0 in (-0.75, 0.75):
        for lvl in (0.3, 0.95):
            m.box(B, (0, lvl, z0), (1.3, 0.1, 1.2))
            m.box(A, (0, lvl + 0.1, z0), (1.2, 0.12, 1.0))
            m.box(A, (0, lvl + 0.2, z0 - 0.45), (0.6, 0.1, 0.2))
        for x in (-0.65, 0.65):
            for z in (z0 - 0.58, z0 + 0.58):
                m.box(B, (x, 0, z), (0.09, 1.5, 0.09))
    m.box(B, (-0.9, 0, 0), (0.12, 1.4, 0.5))  # herb shelf column
    for i in range(3):
        m.box(B, (-0.9, 0.4 + i * 0.4, 0), (0.18, 0.04, 0.55))
        m.cyl(A, (-0.9, 0.44 + i * 0.4, -0.12), 0.07, 0.15, 6)
        m.cyl(A, (-0.9, 0.44 + i * 0.4, 0.14), 0.06, 0.12, 6)
    m.cyl(B, (0.9, 0, 0.0), 0.18, 0.6, 8, 0.25)  # basin stand
    m.cyl(A, (0.9, 0.6, 0.0), 0.28, 0.12, 8, 0.32)
    settle(m)


@asset("argo_prow_talking_beam", "argo", "Argo prow with the Dodona oak talking-beam figurehead (it speaks); gold-crowned, bow section 1.6 m wide",
       TEAL, GOLD, 2.2)
def argo_prow_talking_beam(m, A, B):
    # curved stem: stacked tilted boxes forming a rising prow facing +Z
    m.box(A, (0, 0, 0), (1.6, 0.35, 2.0))
    m.box(A, (0, 0.55, 1.05), (0.5, 1.5, 0.5), rot=(-0.5, 0, 0), y0=False)  # raked stem post
    for x in (-0.7, 0.7):
        m.box(A, (x, 0.3, 0.0), (0.12, 0.7, 1.8))
        m.box(B, (x, 1.0, 0.0), (0.16, 0.08, 1.8))
    # oak beam figurehead: bust with face, beard, crown (gold accent)
    m.cyl(B, (0, 1.3, 1.65), 0.2, 0.8, 8, 0.24)
    m.sphere(B, (0, 2.25, 1.75), 0.26, squash=1.1)
    m.box(A, (0, 1.95, 1.98), (0.32, 0.4, 0.14))  # beard
    for x in (-0.1, 0.1):
        m.box(A, (x, 2.3, 2.0), (0.07, 0.05, 0.05))  # eyes
    for i in range(5):  # gold laurel/oak leaf crown
        a = PI * (0.1 + 0.8 * i / 4)
        m.box(B, (0.3 * math.cos(a), 2.5, 1.75 + 0.3 * math.sin(a) * 0.3), (0.12, 0.2, 0.08), rot=(0, 0, a - PI / 2))
    for s in (-1, 1):  # branch arms
        m.cyl(B, (s * 0.2, 1.8, 1.65), 0.06, 0.6, 5, 0.03, rot=(0, 0, -s * 1.0))
    m.cyl(A, (0, 0, -0.9), 0.1, 1.0, 6, rot=(0, 0, 0))
    settle(m)


@asset("argo_gangplank", "argo", "Argo boarding gangplank, 3.2 m long, 1 tile wide ramp from deck down to shore; runs along Z",
       TEAL, GOLD, 1.9)
def argo_gangplank(m, A, B):
    n = 8
    L = 3.2
    ang = math.atan2(0.9, L)
    for i in range(n):
        t = (i + 0.5) / n
        z = -L / 2 + t * L
        y = 0.9 * t
        m.box(B, (0, y, z), (1.2, 0.08, L / n - 0.03), rot=(-ang, 0, 0), y0=False) if False else None
    ln = math.hypot(L, 0.9)
    m.box(B, (0, 0.45, 0), (1.2, 0.1, ln), rot=(-ang, 0, 0), y0=False)
    for i in range(9):
        t = (i + 0.5) / 9
        m.box(A, (0, 0.5 + 0.9 * (t - 0.5) + 0.0, -L / 2 + t * L), (1.0, 0.04, 0.08), rot=(-ang, 0, 0), y0=False)
    for x in (-0.6, 0.6):
        m.box(B, (x, 0.8, 0), (0.05, 0.05, ln), rot=(-ang, 0, 0), y0=False)
        for z in (-1.4, 0.0, 1.4):
            yy = 0.45 + 0.9 * z / L
            m.box(A, (x, yy, z), (0.06, 0.45, 0.06))
    m.box(B, (0, 0, -1.55), (1.3, 0.08, 0.2))
    settle(m)


@asset("argo_anchor_stone", "argo", "Argo stone anchor on a rope coil with gold bands; ship-deck prop, footprint 1.2 m",
       TEAL, GOLD, 0.9)
def argo_anchor_stone(m, A, B):
    m.cyl(B, (0, 0, 0), 0.55, 0.14, 8)  # rope coil
    m.cyl(B, (0, 0.14, 0), 0.5, 0.14, 8, 0.4)
    m.box(A, (0, 0.28, 0), (0.55, 1.0, 0.3), rot=(0, 0, 0.0))  # holed stone
    m.box(A, (0, 1.28, 0), (0.45, 0.2, 0.28))
    m.box(B, (0, 0.8, 0.0), (0.12, 0.12, 0.34))
    m.box(B, (0, 1.2, 0), (0.62, 0.06, 0.1))
    m.cyl(B, (0, 1.4, 0), 0.07, 0.3, 6, rot=(PI / 2, 0, 0))
    m.box(A, (0.5, 0.28, 0.4), (0.5, 0.1, 0.1), rot=(0, 0.6, 0))
    settle(m)


@asset("argo_supply_crates_stack", "argo", "Argo supplies: stacked crates, sacks and an amphora lashed down; footprint 1.6 m (one tile)",
       TEAL, GOLD, 1.2)
def argo_supply_crates_stack(m, A, B):
    m.box(A, (-0.35, 0, -0.3), (0.8, 0.7, 0.8), rot=(0, 0.05, 0))
    m.box(B, (-0.35, 0, -0.3), (0.84, 0.1, 0.84), rot=(0, 0.05, 0))
    m.box(A, (0.45, 0, -0.35), (0.6, 0.55, 0.6), rot=(0, -0.2, 0))
    m.box(A, (-0.2, 0.7, -0.25), (0.6, 0.5, 0.6), rot=(0, 0.3, 0))
    m.box(B, (-0.2, 1.1, -0.25), (0.64, 0.08, 0.64), rot=(0, 0.3, 0))
    m.sphere(B, (0.1, 0.25, 0.55), 0.3, squash=0.8)  # sack
    m.sphere(B, (0.65, 0.2, 0.4), 0.24, squash=0.8)
    m.cyl(A, (-0.6, 0, 0.5), 0.2, 0.7, 8, 0.12)  # amphora
    m.cyl(B, (-0.6, 0.7, 0.5), 0.07, 0.15, 6)
    m.box(B, (0.0, 0.6, 0.0), (1.3, 0.04, 0.04), rot=(0, 0.2, 0.0)) if False else None
    settle(m)


# ---------------------------------------------------------- Tactics terrain

@asset("tactics_wall_low_1x", "neutral", "Mission-grid half-cover wall, footprint 1.6 x 0.4 m (one tile edge), 0.9 m high",
       RUIN, OCHRE, 1.0)
def tactics_wall_low_1x(m, A, B):
    for i in range(4):
        m.box(A, (-0.6 + i * 0.4, 0, 0), (0.38, 0.28 + 0.02 * jit(2, i), 0.36))
        m.box(A, (-0.6 + i * 0.4 + 0.0, 0.3, 0), (0.36, 0.28, 0.34), rot=(0, 0.0, 0.0))
    for i in range(3):
        m.box(A, (-0.4 + i * 0.4, 0.6, 0), (0.38, 0.26, 0.36))
    m.box(B, (0, 0.86, 0), (1.6, 0.06, 0.42))
    m.box(A, (-0.75, 0.6, 0), (0.1, 0.26, 0.36))
    m.box(A, (0.75, 0.6, 0), (0.1, 0.26, 0.36))
    settle(m)


@asset("tactics_wall_high_1x", "neutral", "Mission-grid full-cover wall, footprint 1.6 x 0.4 m (one tile edge), 2.2 m high",
       RUIN, OCHRE, 1.0)
def tactics_wall_high_1x(m, A, B):
    m.box(A, (0, 0, 0), (1.6, 0.25, 0.46))
    for r in range(5):
        for i in range(3):
            off = 0.0 if r % 2 == 0 else 0.27
            w = 0.52
            x = -0.53 + i * 0.53 + off
            if abs(x) + w / 2 > 0.82:
                continue
            m.box(A, (x, 0.25 + r * 0.36, 0), (w - 0.02, 0.34, 0.38))
    m.box(A, (-0.7, 0.25 + 0 * 0.36, 0), (0.1, 0.1, 0.1)) if False else None
    m.box(B, (0, 2.08, 0), (1.6, 0.12, 0.46))
    m.box(B, (0, 0.2, 0.0), (1.64, 0.06, 0.5))
    settle(m)


@asset("tactics_door_frame", "neutral", "Mission-grid doorway wall piece, footprint 1.6 x 0.4 m with a 1 m opening and lintel, 2.4 m high",
       RUIN, OCHRE, 1.0)
def tactics_door_frame(m, A, B):
    for s in (-1, 1):
        m.box(A, (s * 0.65, 0, 0), (0.3, 2.0, 0.4))
    m.box(A, (0, 2.0, 0), (1.6, 0.4, 0.4))
    m.box(B, (0, 2.4, 0), (1.7, 0.1, 0.46))
    for s in (-1, 1):
        m.box(B, (s * 0.52, 0, 0), (0.08, 1.9, 0.46))
    m.box(B, (0, 0, 0), (1.0, 0.05, 0.4))
    settle(m)


@asset("tactics_window_wall", "neutral", "Mission-grid wall with a sill-height window, footprint 1.6 x 0.4 m; half cover plus a firing slot, 2.2 m high",
       RUIN, OCHRE, 1.0)
def tactics_window_wall(m, A, B):
    m.box(A, (0, 0, 0), (1.6, 0.9, 0.4))  # below sill
    for s in (-1, 1):
        m.box(A, (s * 0.6, 0.9, 0), (0.4, 1.0, 0.4))
    m.box(A, (0, 1.9, 0), (1.6, 0.3, 0.4))
    m.box(B, (0, 0.9, 0), (0.9, 0.06, 0.5))  # sill
    m.box(B, (0, 2.2, 0), (1.6, 0.1, 0.46))
    for x in (-0.15, 0.15):
        m.box(B, (x, 0.96, 0), (0.05, 0.94, 0.05))
    settle(m)


@asset("tactics_hut_small", "neutral", "Mission-grid village hut, footprint 4.8 x 4.8 m (3x3 tiles), door facing +Z, thatched roof",
       (0.80, 0.72, 0.55), (0.58, 0.45, 0.20), 3.4)
def tactics_hut_small(m, A, B):
    W = 4.8
    h = 0.12
    m.box(A, (0, 0, 0), (W, h, W))
    t = 0.3
    m.box(A, (0, h, -W / 2 + t / 2), (W, 2.3, t))
    for s in (-1, 1):
        m.box(A, (s * (W / 2 - t / 2), h, 0), (t, 2.3, W - 2 * t))
    for s in (-1, 1):  # front wall pieces beside door (1.6 m opening)
        m.box(A, (s * 1.6, h, W / 2 - t / 2), (1.6, 2.3, t))
    m.box(A, (0, 1.9, W / 2 - t / 2), (1.6, 0.52, t))
    m.box(B, (0, h, W / 2 - t / 2), (0.1, 1.9, 0.05)) if False else None
    for s in (-1, 1):  # door posts
        m.box(B, (s * 0.85, h, W / 2), (0.14, 1.9, 0.4))
    m.box(B, (0, 2.0, W / 2), (1.8, 0.14, 0.4))
    prism(m, B, (0, 2.42, 0), 5.9, 1.9, 5.6)  # thatched roof
    m.box(B, (0, 4.28, 0), (0.15, 0.15, 5.7))
    m.box(A, (-1.7, 1.0, W / 2 + 0.05), (0.04, 0.0001, 0.0001)) if False else None
    m.box(B, (-W / 2 + 0.2, 1.2, 1.1), (0.14, 0.5, 0.6))  # shuttered window
    settle(m)


@asset("tactics_ruin_corner", "neutral", "Mission-grid ruined wall corner, footprint 3.2 x 3.2 m (2x2 tiles), broken at varying heights",
       RUIN, (0.42, 0.50, 0.30), 2.4)
def tactics_ruin_corner(m, A, B):
    m.box(A, (0, 0, 0), (3.2, 0.15, 3.2))
    # two wall arms meeting at (-1.4, -1.4) corner
    for k in range(8):
        hgt = 2.4 - 0.18 * k - 0.15 * abs(jit(4, k)) * k
        m.box(A, (-1.4 + 0.4 * k, 0.15, -1.4), (0.4 - 0.02, max(0.5, hgt), 0.4))
        if k:
            hg2 = 2.2 - 0.2 * k - 0.15 * abs(jit(5, k)) * k
            m.box(A, (-1.4, 0.15, -1.4 + 0.4 * k), (0.4, max(0.5, hg2), 0.4 - 0.02))
    for i, (x, z, r) in enumerate([(0.6, 0.6, 0.3), (1.0, -0.4, 1.1), (-0.5, 1.0, 0.7), (0.0, 0.2, 2.0)]):
        m.box(A, (x, 0.15, z), (0.45, 0.3, 0.4), rot=(0.1, r, 0.1))
    m.cyl(A, (1.0, 0.15, 1.0), 0.25, 0.6, 8, rot=(0, 0, 1.4))  # fallen drum
    for i in range(5):  # weeds
        m.box(B, (-1.2 + i * 0.5 + 0.1 * jit(3, i), 0.15, -1.1 + 0.2 * jit(6, i)), (0.2, 0.2 + 0.1 * (i % 2), 0.18), rot=(0, jit(3, i), 0.1))
    settle(m)


@asset("tactics_crate_stack_tall", "neutral", "Mission-grid full-cover crate tower, footprint 1.6 x 1.6 m (one tile), 2.1 m high",
       WOOD, (0.30, 0.20, 0.12), 1.2)
def tactics_crate_stack_tall(m, A, B):
    for x in (-0.4, 0.4):
        for z in (-0.4, 0.4):
            m.box(A, (x, 0, z), (0.76, 0.76, 0.76), rot=(0, 0.04 * jit(7, int(x * 5 + z * 3)), 0))
    for x, z in [(-0.4, 0), (0.4, 0.2)]:
        m.box(A, (x, 0.76, z), (0.76, 0.7, 0.76), rot=(0, 0.08, 0))
    m.box(A, (0, 1.46, -0.1), (0.9, 0.62, 0.9), rot=(0, -0.1, 0))
    for y in (0.0, 0.76, 1.46):
        m.box(B, (0, y, -0.4), (1.62, 0.07, 0.07)) if y == 0.0 else None
    for x in (-0.4, 0.4):
        m.box(B, (x, 0.0, 0.0), (0.06, 0.76, 1.64))
    m.box(B, (0, 2.08, -0.1), (0.94, 0.04, 0.94), rot=(0, -0.1, 0))
    settle(m)


@asset("tactics_barrel_cluster", "neutral", "Mission-grid half-cover barrels, footprint 1.6 x 1.6 m (one tile), 1.1 m high",
       WOOD, (0.25, 0.22, 0.20), 1.1)
def tactics_barrel_cluster(m, A, B):
    for x, z, h in [(-0.4, -0.35, 1.0), (0.4, -0.3, 1.0), (0.0, 0.4, 0.95), (-0.55, 0.45, 0.85)]:
        m.cyl(A, (x, 0, z), 0.3, h * 0.5, 10, 0.37)
        m.cyl(A, (x, h * 0.5, z), 0.37, h * 0.5, 10, 0.3)
        for y in (0.12, h - 0.2):
            m.cyl(B, (x, y, z), 0.37 - (0.0 if abs(y - h / 2) < 0.1 else 0.05), 0.06, 10)
    m.cyl(A, (0.55, 0, 0.55), 0.28, 0.8, 8, 0.25, rot=(0, 0, 0))
    m.cyl(B, (0.55, 0.78, 0.55), 0.22, 0.04, 8)
    settle(m)


@asset("tactics_beach_landing_marker", "neutral", "Mission-grid beach landing marker: planted flag on a sand-ringed pole; footprint 1.6 m (one tile)",
       (0.85, 0.20, 0.18), (0.88, 0.80, 0.55), 0.9)
def tactics_beach_landing_marker(m, A, B):
    m.cyl(B, (0, 0, 0), 0.7, 0.14, 12, 0.45)  # sand mound
    m.cyl(B, (0, 0.14, 0), 0.07, 2.6, 6, 0.05)
    m.box(A, (0.45, 1.9, 0), (0.85, 0.55, 0.04))
    m.box(A, (0.95, 2.0, 0), (0.3, 0.35, 0.03), rot=(0, 0, 0.0))
    m.sphere(B, (0, 2.8, 0), 0.1, 3, 6)
    for i in range(4):
        a = i * PI / 2 + 0.4
        m.box(B, (0.55 * math.cos(a), 0.08, 0.55 * math.sin(a)), (0.3, 0.2, 0.2), rot=(0, a, 0.1))
    settle(m)


@asset("tactics_elevated_platform_2x2", "neutral", "Mission-grid raised platform, footprint 3.2 x 3.2 m (2x2 tiles), top at 0.8 m (one level)",
       RUIN, OCHRE, 2.4)
def tactics_elevated_platform_2x2(m, A, B):
    m.box(A, (0, 0, 0), (3.2, 0.7, 3.2))
    m.box(B, (0, 0.7, 0), (3.2, 0.1, 3.2))
    for i in range(4):  # block seams
        m.box(B, (-1.2 + i * 0.8, 0.8, 0), (0.03, 0.01, 3.0)) if False else None
    for x in (-1.6, 1.6):
        for z in (-1.6, 1.6):
            m.box(A, (x * 0.95, 0.0, z * 0.95), (0.4, 0.75, 0.4))
    m.box(A, (0, 0.0, 1.62), (3.2, 0.3, 0.06))
    m.box(B, (0, 0.3, 1.62), (3.2, 0.06, 0.08))
    settle(m)


@asset("tactics_ladder_up", "neutral", "Mission-grid ladder, one level (0.8 m rise) with a top landing; footprint 0.8 x 0.4 m, climb toward -Z wall side",
       WOOD, (0.30, 0.20, 0.12), 0.7)
def tactics_ladder_up(m, A, B):
    for x in (-0.3, 0.3):
        m.box(A, (x, 0, 0), (0.08, 1.35, 0.08), rot=(0.12, 0, 0))
    for i in range(6):
        m.box(B, (0, 0.15 + i * 0.2, 0.0), (0.56, 0.05, 0.06), rot=(0, 0, 0), y0=False)
    m.box(A, (0, 0.78, -0.15), (0.8, 0.04, 0.3)) if False else None
    for x in (-0.3, 0.3):
        m.box(B, (x, 0.0, 0.0), (0.12, 0.04, 0.2))
    m.box(B, (0, 1.2, -0.12), (0.7, 0.06, 0.12))
    settle(m)


@asset("tactics_smoke_jar_prop", "neutral", "Mission-grid smoke jar: clay jar with a puff of smoke, concealment marker; footprint 0.8 m",
       TERRA, (0.62, 0.62, 0.64), 0.6)
def tactics_smoke_jar_prop(m, A, B):
    m.cyl(A, (0, 0, 0), 0.22, 0.3, 8, 0.32)
    m.cyl(A, (0, 0.3, 0), 0.32, 0.3, 8, 0.2)
    m.cyl(A, (0, 0.6, 0), 0.2, 0.12, 8, 0.12)
    m.sphere(B, (0, 0.9, 0), 0.3, 3, 7)
    m.sphere(B, (0.15, 1.2, 0.05), 0.24, 3, 7)
    m.sphere(B, (-0.1, 1.45, 0), 0.18, 3, 7)
    m.sphere(B, (0.05, 1.65, 0.0), 0.12, 3, 6)
    settle(m)


@asset("tactics_extraction_point_beacon", "neutral", "Mission-grid extraction beacon: gold-ringed pedestal with a signal flame; footprint 1.6 m (one tile)",
       (0.62, 0.59, 0.52), GOLD, 1.0)
def tactics_extraction_point_beacon(m, A, B):
    m.cyl(A, (0, 0, 0), 0.75, 0.12, 12)
    m.cyl(B, (0, 0.12, 0), 0.65, 0.04, 12)
    m.cyl(A, (0, 0.16, 0), 0.3, 0.8, 8, 0.2)
    m.cyl(B, (0, 0.96, 0), 0.4, 0.12, 8, 0.45)
    for i in range(4):
        a = i * PI / 2 + PI / 4
        m.box(B, (0.2 * math.cos(a), 1.08, 0.2 * math.sin(a)), (0.05, 0.4, 0.05), rot=(0.25 * math.sin(a), 0, -0.25 * math.cos(a)))
    m.cyl(B, (0, 1.08, 0), 0.14, 1.0, 6, 0.0)
    for i in range(4):
        a = i * PI / 2
        m.box(A, (0.62 * math.cos(a), 0.12, 0.62 * math.sin(a)), (0.1, 0.35, 0.1))
    settle(m)
