"""Labyrinth floor and dressing props (neutral): tiles, traps, altars, relics."""
import math

from registry import *  # noqa: F401,F403
from registry import asset

SAND = (0.50, 0.42, 0.32)
OCHRE = (0.66, 0.30, 0.18)
BRONZE = (0.70, 0.48, 0.22)
BONE = (0.84, 0.80, 0.68)
DARK = (0.36, 0.30, 0.25)
PI = math.pi


def ground(m):
    """Shift the whole mesh so its lowest point rests on y=0."""
    lo = m.bounds()[0][1]
    for k, ts in m.tris.items():
        m.tris[k] = [tuple((v[0], v[1] - lo, v[2]) for v in t) for t in ts]


def meander(m, B, x0, z0, x1, z1, y, t=0.12, h=0.02):
    """Greek-key style border: a frame with hooks, raised h above y."""
    m.box(B, (0, y, z0), (x1 - x0, h, t))
    m.box(B, (0, y, z1), (x1 - x0, h, t))
    m.box(B, (x0, y, 0), (t, h, z1 - z0))
    m.box(B, (x1, y, 0), (t, h, z1 - z0))
    n = 8
    for i in range(n):
        x = x0 + (x1 - x0) * (i + 0.5) / n
        for z, d in ((z0, 1), (z1, -1)):
            m.box(B, (x, y, z + d * 0.2), (t, h, 0.3))
            m.box(B, (x + 0.12, y, z + d * 0.35), (0.25, h, t))


@asset("labyrinth_floor_tile", "neutral", "Labyrinth floor tile, 4x4 m grid cell, faint meander inset",
       SAND, (0.34, 0.27, 0.20), 2.8)
def labyrinth_floor_tile(m, A, B):
    m.box(A, (0, 0, 0), (4, 0.2, 4))
    meander(m, B, -1.7, -1.7, 1.7, 1.7, 0.2)


@asset("labyrinth_floor_spiral", "neutral", "Labyrinth floor tile with raised labrys and spiral ring",
       SAND, BRONZE, 2.8)
def labyrinth_floor_spiral(m, A, B):
    m.box(A, (0, 0, 0), (4, 0.2, 4))
    m.cyl(B, (0, 0.2, 0), 1.6, 0.08, 16, r_top=1.5)
    m.cyl(A, (0, 0.28, 0), 1.3, 0.05, 16)
    m.cyl(B, (0, 0.33, 0), 1.0, 0.05, 16)
    m.cyl(A, (0, 0.38, 0), 0.8, 0.05, 16)
    m.box(B, (0, 0.43, 0), (0.18, 0.08, 1.5))
    for s in (-1, 1):
        m.box(B, (0, 0.43, 0.6 * s), (0.9, 0.08, 0.18), rot=(0, 0.5 * s, 0))
        m.box(B, (0, 0.43, 0.75 * s), (0.5, 0.08, 0.5), rot=(0, 0.8, 0))
    m.cyl(B, (0, 0.43, 0), 0.2, 0.08, 8)


@asset("labrys_double_axe_statue", "neutral", "Double-axe (labrys) statue on a plinth",
       SAND, BRONZE, 0.8)
def labrys_double_axe_statue(m, A, B):
    m.box(A, (0, 0, 0), (1.2, 0.3, 1.2))
    m.box(A, (0, 0.3, 0), (0.9, 0.5, 0.9))
    m.cyl(B, (0, 0.8, 0), 0.07, 2.0, 6)
    for s in (-1, 1):
        m.box(B, (s * 0.35, 2.3, 0), (0.7, 0.08, 0.08), y0=False, rot=(0, 0, 0))
        # crescent blade approximated by tilted boxes
        m.box(B, (s * 0.7, 2.3, 0), (0.12, 0.8, 0.1), y0=False, rot=(0, 0, s * 0.25))
        m.box(B, (s * 0.62, 2.3, 0), (0.28, 0.5, 0.1), y0=False)
    m.sphere(B, (0, 2.3, 0), 0.12)
    m.cyl(B, (0, 2.8, 0), 0.06, 0.25, 6, r_top=0.0)


@asset("labyrinth_torch_sconce", "neutral", "Wall torch on a short post, warm light source marker",
       DARK, BRONZE, 0.4)
def labyrinth_torch_sconce(m, A, B):
    m.cyl(A, (0, 0, 0), 0.3, 0.12, 8)
    m.cyl(A, (0, 0.12, 0), 0.07, 1.1, 6)
    m.cyl(B, (0, 1.2, 0), 0.1, 0.18, 8, r_top=0.18)
    m.cyl(B, (0, 1.38, 0), 0.14, 0.34, 6, r_top=0.0)
    m.cyl(B, (0, 1.2, 0), 0.2, 0.04, 8)


@asset("labyrinth_bone_pile", "neutral", "Pile of bones and a skull, dressing",
       BONE, DARK, 0.9)
def labyrinth_bone_pile(m, A, B):
    m.sphere(A, (0, 0.18, 0), 0.5, squash=0.35)
    for i, (x, z, r) in enumerate([(-0.4, 0.2, 0.4), (0.3, -0.3, 1.2), (0.1, 0.4, 2.3), (-0.2, -0.4, 0.9),
                                   (0.5, 0.2, 1.9), (-0.5, -0.1, 2.8)]):
        m.box(A, (x, 0.2 + 0.05 * i, z), (0.7, 0.08, 0.08), rot=(0.2 * i, r, 0.15 * i))
        m.sphere(A, (x + math.cos(r) * 0.35, 0.22 + 0.05 * i, z - math.sin(r) * 0.35), 0.06)
    m.sphere(A, (0.1, 0.45, 0.05), 0.18, squash=0.9)
    m.box(B, (0.03, 0.46, 0.2), (0.06, 0.06, 0.04), y0=False)
    m.box(B, (0.2, 0.46, 0.2), (0.06, 0.06, 0.04), y0=False)
    m.box(A, (0.1, 0.3, 0.12), (0.1, 0.1, 0.1))
    ground(m)


@asset("labyrinth_trap_pressure_plate", "neutral", "Pressure plate trap, 2x2 m, with spike heads",
       SAND, BRONZE, 1.5)
def labyrinth_trap_pressure_plate(m, A, B):
    m.box(A, (0, 0, 0), (2, 0.08, 2))
    m.box(B, (0, 0.08, 0), (1.5, 0.05, 1.5))
    for x in (-0.5, 0, 0.5):
        for z in (-0.5, 0, 0.5):
            m.cyl(B, (x, 0.13, z), 0.12, 0.5, 4, r_top=0.0)
    m.box(A, (0, 0.08, 0), (1.9, 0.03, 0.1))
    m.box(A, (0, 0.08, 0), (0.1, 0.03, 1.9))


@asset("labyrinth_spike_trap_raised", "neutral", "Spike trap with spikes extended",
       DARK, BRONZE, 1.5)
def labyrinth_spike_trap_raised(m, A, B):
    m.box(A, (0, 0, 0), (2, 0.12, 2))
    for i in range(4):
        for j in range(4):
            x, z = -0.75 + 0.5 * i, -0.75 + 0.5 * j
            m.cyl(B, (x, 0.12, z), 0.09, 0.9 - 0.1 * ((i + j) % 2), 4, r_top=0.0)
    m.box(A, (0, 0.12, 1.0), (2, 0.06, 0.05))


@asset("labyrinth_thread_spool", "neutral", "Ariadne's thread spool, floor marker",
       OCHRE, BRONZE, 0.4)
def labyrinth_thread_spool(m, A, B):
    m.cyl(B, (0, 0, 0), 0.3, 0.06, 10)
    m.cyl(A, (0, 0.06, 0), 0.24, 0.3, 10)
    m.cyl(B, (0, 0.36, 0), 0.3, 0.06, 10)
    m.box(A, (0.3, 0.02, 0.3), (0.5, 0.03, 0.05), rot=(0, 0.8, 0))
    m.box(A, (0.55, 0.02, 0.55), (0.4, 0.03, 0.05), rot=(0, 0.2, 0))
    m.box(B, (0, 0.42, 0), (0.05, 0.12, 0.05))


@asset("labyrinth_minotaur_throne_altar", "neutral", "8x8 m stepped dais, 1 m high, horned seat at the back",
       SAND, OCHRE, 6.0)
def labyrinth_minotaur_throne_altar(m, A, B):
    m.box(A, (0, 0, 0), (8, 0.34, 8))
    m.box(A, (0, 0.34, 0), (6.8, 0.33, 6.8))
    m.box(A, (0, 0.67, 0), (5.6, 0.33, 5.6))
    m.box(B, (0, 0.67, 1.6), (0.5, 0.012 + 0.33, 2.4), y0=True)
    for x in (-2.4, 2.4):
        for z in (-2.4, 2.4):
            m.cyl(B, (x, 1.0, z), 0.25, 0.6, 8)
            m.cyl(A, (x, 1.6, z), 0.3, 0.15, 8)
    # throne at the back (-Z in builder space)
    m.box(A, (0, 1.0, -1.5), (1.6, 0.6, 1.2))
    m.box(A, (0, 1.6, -1.9), (1.6, 1.6, 0.4))
    for s in (-1, 1):
        m.box(B, (s * 0.9, 1.0, -1.5), (0.2, 0.9, 1.2))
        m.box(B, (s * 0.6, 3.1, -1.9), (0.3, 0.5, 0.3), rot=(0, 0, s * 0.4))
        m.box(B, (s * 0.9, 3.5, -1.9), (0.2, 0.5, 0.2), rot=(0, 0, -s * 0.5))


@asset("labyrinth_sarcophagus_of_fallen", "neutral", "Stone sarcophagus of a fallen hero",
       SAND, BRONZE, 1.4)
def labyrinth_sarcophagus_of_fallen(m, A, B):
    m.box(A, (0, 0, 0), (1.2, 0.2, 2.4))
    m.box(A, (0, 0.2, 0), (1.0, 0.6, 2.2))
    m.box(B, (0, 0.8, 0), (1.1, 0.15, 2.3))
    m.box(A, (0, 0.95, 0.0), (0.7, 0.18, 1.7))
    m.sphere(A, (0, 1.05, 0.7), 0.2, squash=0.8)
    m.box(B, (0, 0.5, 1.12), (0.4, 0.3, 0.05))


@asset("labyrinth_horn_relic_plinth", "neutral", "Plinth with a curved bull horn relic",
       SAND, BONE, 0.7)
def labyrinth_horn_relic_plinth(m, A, B):
    m.box(A, (0, 0, 0), (1.0, 0.2, 1.0))
    m.cyl(A, (0, 0.2, 0), 0.32, 1.0, 8, r_top=0.26)
    m.box(A, (0, 1.2, 0), (0.8, 0.12, 0.8))
    # horn: chain of tapered segments
    px, py = -0.3, 1.32
    for i in range(4):
        ang = 0.5 + 0.35 * i
        r0 = 0.1 - 0.02 * i
        m.cyl(B, (px, py, 0), r0, 0.28, 6, r_top=r0 - 0.02, rot=(0, 0, -ang))
        px += 0.28 * math.sin(ang)
        py += 0.28 * math.cos(ang)


@asset("labyrinth_brazier_large", "neutral", "Large bronze brazier with coals",
       DARK, BRONZE, 1.0)
def labyrinth_brazier_large(m, A, B):
    for k in range(3):
        a = 2 * PI * k / 3
        m.cyl(B, (0.45 * math.cos(a), 0, 0.45 * math.sin(a)), 0.07, 0.8, 5)
    m.cyl(B, (0, 0.8, 0), 0.4, 0.5, 10, r_top=0.8)
    m.cyl(A, (0, 1.28, 0), 0.7, 0.04, 10)
    m.sphere(A, (0, 1.3, 0), 0.6, squash=0.5)
    m.cyl(B, (0, 1.3, 0), 0.4, 0.7, 6, r_top=0.0)


@asset("labyrinth_rubble_pile", "neutral", "Collapsed masonry rubble pile",
       SAND, DARK, 1.6)
def labyrinth_rubble_pile(m, A, B):
    m.cyl(A, (0, 0, 0), 1.4, 0.5, 8, r_top=0.7)
    for i, (x, z, s) in enumerate([(-0.8, 0.6, 0.5), (0.7, -0.5, 0.6), (0.2, 0.9, 0.4), (-0.3, -0.8, 0.5),
                                   (1.0, 0.5, 0.35), (0, 0.1, 0.7)]):
        m.box(A if i % 2 else B, (x, 0.35 if i == 5 else 0.1, z), (s, s * 0.8, s * 1.1), rot=(0.3 * i, 0.7 * i, 0.2 * i))
    ground(m)


@asset("labyrinth_skeleton_adventurer", "neutral", "Seated skeleton of a dead adventurer slumped against a wall",
       BONE, OCHRE, 0.8)
def labyrinth_skeleton_adventurer(m, A, B):
    m.box(B, (0, 0, 0.2), (0.6, 0.02, 0.8))  # scrap of cloak
    m.box(A, (0, 0.2, -0.1), (0.4, 0.5, 0.2), rot=(-0.15, 0, 0))  # ribcage
    m.box(B, (0, 0.2, -0.05), (0.42, 0.08, 0.22))
    m.box(A, (0, 0.12, 0.05), (0.3, 0.12, 0.25))  # pelvis
    for x in (-0.12, 0.12):
        m.box(A, (x, 0.12, 0.3), (0.1, 0.1, 0.5))  # thighs
        m.box(A, (x * 1.3, 0, 0.7), (0.09, 0.1, 0.5), rot=(0.2, 0, 0))  # shins
        m.box(A, (x * 2.4, 0.2, 0.0), (0.08, 0.08, 0.5), rot=(0.9, 0, 0))  # arms
    m.sphere(A, (0.05, 0.85, 0.0), 0.15, squash=0.9, rot=(0, 0, 0.3))
    m.box(B, (0.05, 0.84, 0.12), (0.1, 0.04, 0.04), y0=False)
    m.box(B, (0.5, 0, 0.3), (0.06, 0.05, 0.9), rot=(0, 0.2, 0))
    ground(m)


@asset("labyrinth_well_of_echoes", "neutral", "Ancient round well with arched frame",
       SAND, OCHRE, 1.4)
def labyrinth_well_of_echoes(m, A, B):
    seg = 10
    for i in range(seg):
        a = 2 * PI * (i + 0.5) / seg
        m.box(A, (1.0 * math.cos(a), 0, 1.0 * math.sin(a)), (0.6, 0.9, 0.5), rot=(0, -a + PI / 2, 0))
    m.cyl(B, (0, 0.05, 0), 0.7, 0.1, 10)
    for s in (-1, 1):
        m.box(A, (s * 1.0, 0.9, 0), (0.2, 1.4, 0.2))
    m.box(B, (0, 2.3, 0), (2.4, 0.2, 0.3))
    m.cyl(A, (0, 2.0, 0), 0.06, 0.3, 6, r_top=0.06)
    m.cyl(B, (0, 1.5, 0), 0.14, 0.35, 6, r_top=0.1)
