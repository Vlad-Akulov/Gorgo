"""Buildings A: Spartan (crimson + sandstone/bronze) and Theban (sickly green + bone) structures.

Footprints sit on a 4 m grid. Doors are 2.4 m wide, 2.4 m tall (human sized, a hoplite fits).
Builders face +Z (the registry flips them to -Z); doors/fronts are on +Z.
"""
import math

from registry import *  # noqa: F401,F403
from registry import asset

PI = math.pi
SPA_A, SPA_B = (0.62, 0.10, 0.10), (0.70, 0.60, 0.43)
THE_A, THE_B = (0.42, 0.50, 0.28), (0.80, 0.78, 0.66)


def jit(seed, i):
    x = math.sin(seed * 12.9898 + i * 78.233) * 43758.5453
    return (x - math.floor(x)) * 2 - 1


def prism(m, mat, pos, w, h, d, rot=(0, 0, 0)):
    """Gable: base w (x) wide, ridge h high, d long along z. pos = base centre."""
    a0, b0, c0 = (-w / 2, 0, -d / 2), (w / 2, 0, -d / 2), (0, h, -d / 2)
    a1, b1, c1 = (-w / 2, 0, d / 2), (w / 2, 0, d / 2), (0, h, d / 2)
    t = [(a0, b0, c0), (a1, b1, c1)]
    for p, q, r, s in [(a0, b0, b1, a1), (b0, c0, c1, b1), (c0, a0, a1, c1)]:
        t += [(p, q, r), (p, r, s)]
    m._add(mat, t, pos, rot)


def settle(m):
    lo = m.bounds()[0][1]
    for k, ts in m.tris.items():
        m.tris[k] = [tuple((v[0], v[1] - lo, v[2]) for v in t) for t in ts]


def cylz(m, mat, x, y, z0, r, length, seg=8, r_top=None):
    m.cyl(mat, (x, y, z0), r, length, seg, r_top, rot=(PI / 2, 0, 0))


def cylx(m, mat, x0, y, z, r, length, seg=8, r_top=None):
    m.cyl(mat, (x0, y, z), r, length, seg, r_top, rot=(0, 0, -PI / 2))


def shield(m, mat, x, y, z, r=0.45, seg=8, back=False):
    """Hoplite shield disc on a wall facing +Z (or -Z if back); z = wall surface."""
    if back:
        m.cyl(mat, (x, y, z), r, 0.08, seg, rot=(-PI / 2, 0, 0))
    else:
        cylz(m, mat, x, y, z, r, 0.08, seg)


def banner(m, mat, x, y, z, w=0.8, h=2.2):
    m.box(mat, (x, y, z), (w, h, 0.05))


def thorn(m, mat, x, y, z, h, r, dx, dz, t=0.4, seg=4):
    m.cyl(mat, (x, y, z), r, h, seg, 0.0, rot=(t * dz, 0, -t * dx))


def front_wall(m, mat, cx, z, length, h, th, door_x=None, dw=2.4, dh=2.4, y=0):
    """Wall along x at depth z with an optional door gap (lintel over it)."""
    if door_x is None:
        m.box(mat, (cx, y, z), (length, h, th))
        return
    l0, l1 = cx - length / 2, cx + length / 2
    d0, d1 = door_x - dw / 2, door_x + dw / 2
    if d0 > l0:
        m.box(mat, ((l0 + d0) / 2, y, z), (d0 - l0, h, th))
    if l1 > d1:
        m.box(mat, ((d1 + l1) / 2, y, z), (l1 - d1, h, th))
    m.box(mat, (door_x, y + dh, z), (dw, h - dh, th))


def rib(m, mat, x, z, R, y0=0.0, a0=0.0, a1=PI, n=7, w=0.25, d=0.3, axis="z"):
    """Bone/timber arch ring. axis 'z': arch lies in the XY plane (spans x) at depth z;
    axis 'x': lies in the ZY plane (spans z) at position x."""
    for i in range(n):
        a = a0 + (a1 - a0) * i / (n - 1)
        seg = R * abs(a1 - a0) / (n - 1) * 1.15 + 0.05
        if axis == "z":
            m.box(mat, (x + R * math.cos(a), y0 + R * math.sin(a), z), (seg, w, d), rot=(0, 0, a - PI / 2), y0=False)
        else:
            m.box(mat, (x, y0 + R * math.sin(a), z + R * math.cos(a)), (d, w, seg), rot=(a - PI / 2, 0, 0), y0=False)


# =============================== SPARTA =======================================

@asset("spartan_barracks_hall", "sparta",
       "Sparta barracks: long austere hall that trains hoplites. Footprint 3x2 tiles (12 x 8 m), door on the long front",
       SPA_A, SPA_B, 6.0)
def spartan_barracks_hall(m, A, B):
    m.box(B, (0, 0, 0), (12, 0.4, 8))  # plinth
    hw, hd = 5.6, 3.6
    front_wall(m, B, 0, hd, 2 * hw, 3.6, 0.5, door_x=0.0, y=0.4)
    m.box(B, (0, 0.4, -hd), (2 * hw, 3.6, 0.5))
    for s in (-1, 1):
        m.box(B, (s * hw, 0.4, 0), (0.5, 3.6, 2 * hd))
    m.box(A, (0, 4.0, 0), (11.6, 0.3, 7.6))  # flat ceiling band in colour
    prism(m, A, (0, 4.3, 0), 8.6, 1.5, 11.8, rot=(0, PI / 2, 0))  # low gable roof, ridge along x
    for x in (-3.8, -1.9, 1.9, 3.8):  # shields in a row above wall
        shield(m, A, x, 2.9, hd + 0.25)
    for x in (-5.0, 5.0):
        banner(m, A, x, 1.2, hd + 0.27, 0.9, 2.4)
    for x in (-2.6, 2.6):  # step columns by door
        m.box(B, (x, 0.4, hd + 0.5), (0.4, 3.0, 0.4))
    m.box(B, (0, 0, hd + 0.8), (3.4, 0.4, 0.8))  # entry step
    for x in (-3.5, 0, 3.5):
        m.box(B, (x, 4.3, -2.0), (0.4, 1.0, 0.4))  # roof vents


@asset("spartan_armory", "sparta",
       "Sparta armory: walled store with weapon racks, shield rows and spear stack. Footprint 2x2 tiles (8 x 8 m)",
       SPA_A, SPA_B, 4.0)
def spartan_armory(m, A, B):
    m.box(B, (0, 0, 0), (8, 0.3, 8))
    front_wall(m, B, 0, 3.0, 7.0, 3.2, 0.5, door_x=-1.0, y=0.3)
    m.box(B, (0, 0.3, -3.0), (7.0, 3.2, 0.5))
    for s in (-1, 1):
        m.box(B, (s * 3.25, 0.3, 0), (0.5, 3.2, 5.5))
    m.box(A, (0, 3.5, 0), (7.6, 0.4, 7.0))
    prism(m, A, (0, 3.9, 0), 7.0, 1.0, 7.6, rot=(0, PI / 2, 0))
    for i in range(5):  # shield rack on the front
        shield(m, A, -2.7 + i * 0.9 + (1.0 if i > 1 else 0), 2.3, 3.25, 0.4, 8)
    for x in (-2.8, 2.8):
        m.box(B, (x, 0.3, 3.4), (0.35, 3.5, 0.35))
        banner(m, A, x, 1.2, 3.5, 0.3, 2.0)
    for i in range(5):  # leaning spear stack outside
        m.cyl(B, (2.2 + i * 0.12, 0.3, 3.6), 0.04, 3.2, 5, rot=(-0.12, 0, -0.1 + i * 0.05))
    m.box(B, (2.6, 0.3, 3.7), (1.2, 0.5, 0.5))  # crate
    m.box(A, (2.6, 0.8, 3.7), (1.3, 0.1, 0.55))


@asset("spartan_agoge_training_yard", "sparta",
       "Sparta Agoge: open sand training yard with palisade, dummies and a shaded stand. Footprint 3x3 tiles (12 x 12 m), wide gate in front",
       SPA_A, SPA_B, 6.0)
def spartan_agoge_training_yard(m, A, B):
    m.box(B, (0, 0, 0), (12, 0.15, 12))  # sand floor
    for i in range(12):  # fence posts all around, front gate 4 m gap
        t = -5.5 + i
        for (x, z) in [(t, -5.7), (-5.7, t), (5.7, t)] + ([(t, 5.7)] if abs(t) > 2.2 else []):
            m.box(A, (x, 0.15, z), (0.3, 1.8 + 0.15 * (i % 2), 0.3))
    m.box(B, (0, 0.9, -5.7), (11.6, 0.15, 0.2))
    for s in (-1, 1):
        m.box(B, (s * 5.7, 0.9, 0), (0.2, 0.15, 11.6))
        m.box(B, (s * 3.9, 0.9, 5.7), (3.4, 0.15, 0.2))
    for s in (-1, 1):  # gate posts with banners
        m.box(B, (s * 2.1, 0.15, 5.7), (0.5, 3.4, 0.5))
        banner(m, A, s * 2.1, 1.2, 5.99, 0.6, 2.0)
    m.box(B, (0, 3.4, 5.7), (4.7, 0.3, 0.5))
    for i, (x, z) in enumerate([(-3, -1), (-1, -3), (1.5, -1), (3, -3), (-3, 2)]):  # dummies
        m.cyl(B, (x, 0.15, z), 0.08, 1.6, 5)
        m.box(A, (x, 1.0, z), (0.9, 0.12, 0.12))
        m.sphere(A, (x, 1.7, z), 0.22, 3, 6)
        shield(m, A, x + 0.0, 0.6, z + 0.1, 0.3, 6)
    # spectator / instructor stand
    for x in (-4.6, -1.8):
        m.cyl(B, (x, 0.15, -4.8), 0.14, 2.6, 5)
        m.cyl(B, (x, 0.15, -3.6), 0.14, 2.6, 5)
    m.box(A, (-3.2, 2.75, -4.2), (3.8, 0.2, 2.0))
    m.box(B, (-3.2, 0.15, -4.2), (3.0, 0.5, 1.4))
    for x in (2.5, 4.0):  # weapon racks
        m.box(B, (x, 0.15, -4.8), (1.2, 1.2, 0.2))
        for k in range(3):
            m.cyl(A, (x - 0.4 + k * 0.4, 0.4, -4.6), 0.03, 1.3, 4, rot=(0.2, 0, 0))


@asset("spartan_gerousia_council_house", "sparta",
       "Sparta Gerousia: columned council house of the elders, flat crimson roof. Footprint 3x2 tiles (12 x 8 m), door on the long front",
       SPA_A, SPA_B, 6.0)
def spartan_gerousia_council_house(m, A, B):
    m.box(B, (0, 0, 0), (12, 0.3, 8))
    m.box(B, (0, 0.3, 0), (11.2, 0.3, 7.2))
    front_wall(m, B, 0, 0.5, 10.0, 4.4, 0.6, door_x=0.0, dw=2.6, dh=2.6, y=0.6)  # cella front, door
    m.box(B, (0, 0.6, -2.8), (10.0, 4.4, 0.6))
    for s in (-1, 1):
        m.box(B, (s * 4.7, 0.6, -1.1), (0.6, 4.4, 3.6))
    for x in (-4.8, -3.0, -1.2, 1.2, 3.0, 4.8):  # portico columns, 2.4 m centre gap
        m.cyl(B, (x, 0.6, 3.1), 0.35, 4.4, 8, r_top=0.3)
    m.box(B, (0, 5.0, 0.6), (11.4, 0.5, 6.4))  # entablature
    m.box(A, (0, 5.5, 0), (11.8, 0.5, 7.6))  # crimson flat roof
    m.box(A, (0, 6.0, -0.5), (9.0, 0.6, 5.0))
    for x in (-2.1, 2.1):
        banner(m, A, x, 1.6, 3.55, 0.8, 3.0)
    shield(m, A, 0, 5.2, 3.45, 0.55, 8)
    for x in (-2.0, 2.0):
        shield(m, A, x, 5.2, 3.45, 0.35, 8)
    m.box(B, (0, 0.3, 3.9), (5.0, 0.3, 0.8))  # steps


@asset("spartan_helot_farm_hut", "sparta",
       "Sparta helot farm: small thatched hut with crop rows and a grain stack. Footprint 2x2 tiles (8 x 8 m)",
       SPA_A, (0.60, 0.48, 0.28), 4.0)
def spartan_helot_farm_hut(m, A, B):
    m.box(B, (0, 0, 0), (8, 0.1, 8))
    for i in range(4):  # crop rows (red-brown soil mounds)
        m.box(A, (-3.0 + i * 0.7, 0.1, 0.5), (0.4, 0.3, 6.0))
    front_wall(m, B, 2.0, 1.0, 4.0, 2.4, 0.3, door_x=2.0, dw=1.4, dh=2.2, y=0.1)
    m.box(B, (2.0, 0.1, -1.0), (4.0, 2.4, 0.3))
    for s in (-1, 1):
        m.box(B, (2.0 + s * 1.85, 0.1, 0), (0.3, 2.4, 2.0))
    prism(m, A, (2.0, 2.5, 0), 4.8, 1.6, 2.8, rot=(0, 0, 0))  # thatch roof
    for i in range(3):  # grain stack
        m.cyl(B, (-2.8 + (i % 2) * 0.5, 0.1, 3.0 - i * 0.2), 0.55, 0.9, 6, 0.4)
    m.cyl(A, (-1.5, 0.1, 3.2), 0.3, 0.7, 6, 0.22)  # bucket


@asset("spartan_watch_post", "sparta",
       "Sparta wooden watch tower with ladder and red banner; lookout. Footprint 1x1 tile (4 m), 9 m tall",
       (0.62, 0.10, 0.10), (0.50, 0.34, 0.20), 2.0)
def spartan_watch_post(m, A, B):
    for sx in (-1, 1):
        for sz in (-1, 1):  # splayed legs
            m.cyl(B, (sx * 1.5, 0, sz * 1.5), 0.2, 6.6, 5, 0.14, rot=(sz * -0.13, 0, sx * 0.13))
    for y in (2.0, 4.2):
        for s in (-1, 1):
            m.box(B, (0, y, s * 1.2), (2.9 - y * 0.12, 0.14, 0.12))
            m.box(B, (s * 1.2, y, 0), (0.12, 0.14, 2.9 - y * 0.12))
        m.box(B, (0, y, 0), (3.0, 0.1, 0.1), rot=(0, PI / 4, 0))
        m.box(B, (0, y, 0), (3.0, 0.1, 0.1), rot=(0, -PI / 4, 0))
    m.box(B, (0, 6.6, 0), (3.6, 0.25, 3.6))  # platform
    for s in (-1, 1):  # rails
        m.box(A, (0, 6.85, s * 1.7), (3.6, 0.9, 0.12))
        m.box(A, (s * 1.7, 6.85, 0), (0.12, 0.9, 3.6))
    for sx in (-1, 1):
        for sz in (-1, 1):
            m.cyl(B, (sx * 1.6, 6.85, sz * 1.6), 0.08, 2.0, 4)
    prism(m, A, (0, 8.85, 0), 4.2, 1.1, 4.2)  # roof
    for x in (-0.6, 0.6):  # ladder
        m.box(B, (x, 0, 2.0), (0.08, 6.6, 0.08), rot=(-0.25, 0, 0))
    for i in range(12):
        m.box(B, (0, 0.4 + i * 0.5, 2.0 - i * 0.12), (1.2, 0.06, 0.06))
    banner(m, A, 0, 7.4, 1.78, 1.4, 1.2)
    settle(m)


@asset("spartan_gate_thermopylae_wall", "sparta",
       "Sparta wall with gate gap (Thermopylae pass). Footprint 3x1 tiles (12 x 4 m); 4 m wide open passage in centre, walkway above",
       SPA_B, SPA_A, 6.0)
def spartan_gate_thermopylae_wall(m, A, B):
    for s in (-1, 1):
        m.box(A, (s * 4.25, 0, 0), (3.5, 4.2, 3.0))  # wall stubs
        m.box(A, (s * 4.25, 4.2, 0), (3.5, 0.3, 3.4))
        for i in range(4):  # merlons
            m.box(A, (s * (2.8 + i * 1.0 + 0.5) - s * 0.0, 4.5, 1.4), (0.6, 0.6, 0.4))
        m.box(A, (s * 2.4, 0, 0), (1.0, 5.6, 3.4))  # gate piers
        m.box(A, (s * 2.4, 5.6, 0), (1.4, 0.3, 3.8))
        shield(m, B, s * 4.25, 2.8, 1.5, 0.6, 8)
        shield(m, B, s * 5.3, 2.2, 1.5, 0.45, 8)
        banner(m, B, s * 3.3, 1.2, 1.55, 0.7, 2.2)
    m.box(A, (0, 4.4, 0), (4.0, 0.6, 3.0))  # walkway bridge over the gap
    m.box(B, (0, 5.0, 1.4), (4.0, 0.15, 0.2))
    for x in (-1.5, 0, 1.5):
        m.box(A, (x, 5.0, 1.4), (0.5, 0.5, 0.4))
    for s in (-1, 1):
        m.cyl(A, (s * 2.4, 5.9, 0), 0.0001 + 0.12, 2.4, 5)


@asset("spartan_apothetae_cliff_altar", "sparta",
       "Sparta Apothetae: grim cliff-edge altar where weak infants were cast down. Footprint 2x2 tiles (8 x 8 m)",
       (0.62, 0.10, 0.10), (0.55, 0.50, 0.44), 4.0)
def spartan_apothetae_cliff_altar(m, A, B):
    m.cyl(B, (-1.5, 0, -1.5), 3.8, 2.4, 7, 2.6)  # cliff mass at the back
    m.cyl(B, (1.6, 0, -2.4), 2.6, 3.4, 6, 1.4)
    m.cyl(B, (-3.0, 0, 1.0), 1.4, 1.4, 6, 0.9)
    m.box(B, (1.5, 0, 1.0), (4.6, 0.5, 4.6))  # ledge
    m.box(B, (1.5, 0.5, 1.0), (3.4, 0.6, 3.4))
    m.box(A, (1.5, 1.1, 1.0), (2.2, 1.0, 1.0))  # altar block with cloth
    m.box(B, (1.5, 2.1, 1.0), (2.5, 0.2, 1.2))
    for s in (-1, 1):  # bronze braziers
        m.cyl(B, (1.5 + s * 1.7, 1.1, 2.2), 0.15, 1.0, 5)
        m.cyl(A, (1.5 + s * 1.7, 2.1, 2.2), 0.35, 0.5, 6, 0.1)
    m.box(A, (1.5, 0.0, 3.4), (1.4, 0.2, 1.5))  # path in
    for x in (3.2, 3.9):  # spears marking the edge
        m.cyl(B, (x, 0, 3.2), 0.05, 2.6, 4)
        m.box(A, (x + 0.2, 1.8, 3.2), (0.4, 0.4, 0.04))
    shield(m, A, 0.0, 1.2, 3.55, 0.35, 6)


@asset("spartan_respawn_shrine_of_ares", "sparta",
       "Sparta respawn shrine of Ares: round pillared shrine with spear, shield and flame. Footprint 2x2 tiles (8 x 8 m)",
       SPA_A, SPA_B, 4.0)
def spartan_respawn_shrine_of_ares(m, A, B):
    m.cyl(B, (0, 0, 0), 4.0, 0.3, 16, 3.8)
    m.cyl(B, (0, 0.3, 0), 3.4, 0.3, 16)
    for i in range(6):
        a = 2 * PI * i / 6
        m.cyl(B, (3.0 * math.cos(a), 0.6, 3.0 * math.sin(a)), 0.3, 3.6, 8, 0.26)
    m.cyl(A, (0, 4.2, 0), 3.6, 0.5, 12, 3.3)  # entablature ring
    m.cyl(A, (0, 4.7, 0), 3.3, 1.4, 12, 0.0)  # conical crimson roof
    m.cyl(B, (0, 0.6, 0), 1.0, 0.8, 8, 0.8)  # dais
    m.cyl(B, (0, 1.4, 0), 0.05, 2.4, 5)  # spear
    m.cyl(B, (0, 3.8, 0), 0.16, 0.4, 4, 0.0)
    m.cyl(A, (0.0, 1.4, 0.9), 0.5, 0.08, 8, rot=(PI / 2 - 0.3, 0, 0))
    m.cyl(A, (0, 3.0, 0), 0.3, 0.9, 5, 0.0)  # flame
    m.cyl(B, (0, 1.4 + 1.2, 0), 0.2, 0.1, 5)
    # steps / entry (gap in the ring at +Z, ring columns avoid the front)
    m.box(B, (0, 0, 3.9), (2.4, 0.2, 0.9))


# =============================== THEBES =======================================

@asset("theban_cadmea_citadel_core", "thebes",
       "Theban command citadel (Cadmea): bone-and-root keep with four towers, tusk gate and thorn crown. Footprint 4x4 tiles (16 x 16 m)",
       THE_A, THE_B, 8.0)
def theban_cadmea_citadel_core(m, A, B):
    m.cyl(A, (0, 0, 0), 8.0, 0.8, 12, 7.0)  # mound
    m.box(A, (0, 0.8, 0), (10, 5.0, 10))  # keep body
    m.box(B, (0, 5.8, 0), (10.6, 0.4, 10.6))
    m.box(A, (0, 6.2, 0), (7, 3.0, 7))
    m.cyl(B, (0, 9.2, 0), 3.9, 1.2, 8, 0.0)  # bone dome roof
    m.cyl(B, (0, 10.4, 0), 0.2, 3.0, 5, 0.0)
    for sx in (-1, 1):
        for sz in (-1, 1):
            x, z = sx * 6.2, sz * 6.2
            m.cyl(A, (x, 0.4, z), 1.5, 7.0, 7, 1.4)  # towers
            m.cyl(B, (x, 7.4, z), 1.9, 0.4, 7)
            m.cyl(B, (x, 7.8, z), 1.5, 2.2, 7, 0.0)
            for k in range(4):
                a = k * PI / 2 + PI / 4
                thorn(m, B, x + 1.4 * math.cos(a), 6.0, z + 1.4 * math.sin(a), 1.4, 0.18, math.cos(a), math.sin(a), 0.6)
    # tusk-framed gate (2.6 m wide, 3.2 m tall) on +Z face
    for s in (-1, 1):
        m.box(B, (s * 1.6, 0.8, 5.1), (0.5, 3.6, 0.4))
        m.cyl(B, (s * 1.6, 4.4, 5.1), 0.25, 1.4, 5, 0.0, rot=(0.0, 0, -s * 0.5))
    m.box(B, (0, 4.4, 5.1), (3.7, 0.4, 0.4))
    rib(m, B, 0, 5.3, 2.4, y0=1.0, n=8, w=0.3, d=0.35)
    for x in (-3.8, 3.8):  # ribs wrapping the keep front
        rib(m, B, x, 5.15, 1.3, y0=0.8, n=6, w=0.25, d=0.3)
    for i in range(10):  # crown thorns around the roof edge
        a = 2 * PI * i / 10
        thorn(m, B, 5.0 * math.cos(a), 5.9, 5.0 * math.sin(a), 1.5, 0.2, math.cos(a), math.sin(a), 0.4)
    for x in (-3.2, 3.2):  # banner skin
        m.box(A, (x, 1.6, 5.2), (0.9, 2.6, 0.06))
    m.box(B, (0, 0.5, 6.8), (3.0, 0.3, 2.4))  # ramp


@asset("theban_bone_forge", "thebes",
       "Theban bone forge: ribcage-roofed smithy with chimney and glowing anvil. Footprint 2x2 tiles (8 x 8 m)",
       THE_A, THE_B, 4.0)
def theban_bone_forge(m, A, B):
    m.cyl(A, (0, 0, 0), 4.0, 0.25, 8)
    front_wall(m, A, 0, -2.4, 6.0, 3.0, 0.6, y=0.25)
    for s in (-1, 1):
        m.box(A, (s * 2.7, 0.25, 0.3), (0.6, 3.0, 5.4))
    for z in (-2.0, -0.7, 0.6, 1.9):  # rib roof
        rib(m, B, 0.0, z, 2.8, y0=2.9, a0=0.0, a1=PI, n=6, w=0.22, d=0.25, axis="z")
    m.cyl(A, (-2.2, 0.25, -2.0), 0.9, 6.0, 7, 0.55)  # chimney
    m.cyl(B, (-2.2, 6.2, -2.0), 0.7, 0.4, 7, 0.4)
    m.box(B, (0.6, 0.25, 1.3), (1.1, 0.7, 0.6))  # anvil
    m.box(B, (0.6, 0.95, 1.3), (1.5, 0.25, 0.5))
    m.box(B, (-1.3, 0.25, 0.3), (1.2, 0.8, 1.0))  # furnace
    thorn(m, B, 2.9, 0.25, 3.6, 1.8, 0.12, 0.3, 0.8, 0.2)
    for i in range(3):  # bone stock outside
        m.cyl(B, (2.4 + i * 0.35, 0.25, 3.5), 0.1, 1.4, 5, rot=(0, 0, -PI / 2 + 0.1 * i))
    m.box(B, (-2.9, 0.25, 3.2), (0.9, 0.9, 0.9), rot=(0, 0.4, 0))  # skull crate


@asset("theban_serpent_pit_barracks", "thebes",
       "Theban barracks: walled earth pit coiled with a stone serpent; fang gate. Footprint 3x3 tiles (12 x 12 m)",
       THE_A, THE_B, 6.0)
def theban_serpent_pit_barracks(m, A, B):
    m.cyl(A, (0, 0, 0), 6.0, 0.2, 16)  # floor
    n = 18
    for i in range(n):  # earth berm built from lumps; gap (4 m) at +Z for the door
        a = 2 * PI * i / n
        if abs(a - PI / 2) < 0.45:
            continue
        m.cyl(A, (5.0 * math.cos(a), 0, 5.0 * math.sin(a)), 1.25, 1.5 + 0.4 * abs(jit(4, i)), 6, 0.8)
        if i % 2 == 0:
            thorn(m, B, 5.4 * math.cos(a), 1.4, 5.4 * math.sin(a), 1.9, 0.24, math.cos(a), math.sin(a), 0.35, 5)
    m.cyl(B, (0, 0.2, 0), 3.0, 0.05, 12)  # pale dust floor
    for ring, (R, y, r, cnt) in enumerate([(2.6, 0.2, 0.7, 11), (1.9, 1.2, 0.75, 9), (1.2, 2.4, 0.75, 7)]):
        for i in range(cnt):  # coiled serpent body
            a = 2 * PI * i / cnt + ring * 0.7
            m.sphere(B if i % 3 == 0 else A, (R * math.cos(a), y + r, R * math.sin(a)), r, 3, 6)
    m.cyl(A, (0, 2.4, 0), 0.7, 3.2, 6, 0.5)  # neck
    m.sphere(A, (0, 6.0, 0.3), 1.1, 3, 7, squash=0.8)  # head
    m.box(B, (0, 5.7, 1.3), (0.9, 0.3, 1.0))
    for s in (-1, 1):
        thorn(m, B, s * 0.4, 5.5, 1.8, 0.9, 0.1, 0, 0, 0.0)  # fangs
        m.sphere(B, (s * 0.6, 6.3, 1.0), 0.18, 2, 4)
    for s in (-1, 1):  # fang gate posts
        thorn(m, B, s * 2.4, 0, 5.4, 3.6, 0.45, 0, 1, 0.0, 5)
    rib(m, B, 0, 5.4, 2.4, y0=1.2, a0=0.4, a1=PI - 0.4, n=6, w=0.2, d=0.3)


@asset("theban_ossuary_storehouse", "thebes",
       "Theban ossuary storehouse: long bone-piled vault for supplies, rib-frame roof. Footprint 2x3 tiles (8 x 12 m, long axis along Z), door on front (+Z) end",
       THE_A, THE_B, 6.0)
def theban_ossuary_storehouse(m, A, B):
    m.box(A, (0, 0, 0), (7.4, 0.3, 11.6))
    for s in (-1, 1):
        m.box(A, (s * 3.0, 0.3, 0), (0.7, 2.8, 10.0))
    front_wall(m, A, 0, 5.2, 6.7, 3.4, 0.7, door_x=0.0, y=0.3)
    m.box(A, (0, 0.3, -5.2), (6.7, 3.4, 0.7))
    for z in range(-4, 5, 2):  # rib frames
        rib(m, B, 0.0, z, 3.4, y0=2.5, a0=0.0, a1=PI, n=7, w=0.25, d=0.3)
    m.box(B, (0, 5.9, 0), (0.3, 0.3, 10.6))  # spine
    for i in range(7):  # skull heap by door
        m.sphere(B, (2.0 + 0.45 * (i % 3) + 0.3 * (i // 3), 0.3 + 0.35 * (i // 3), 6.3 - 0.35 * (i % 3)), 0.32, 3, 6)
    for i in range(5):
        m.sphere(B, (-2.2 + 0.45 * (i % 3), 0.3 + 0.35 * (i // 3), 6.0), 0.32, 3, 6)
    m.box(B, (0, 0, 6.0), (2.6, 0.2, 1.0))
    for s in (-1, 1):
        thorn(m, B, s * 1.7, 3.7, 5.35, 1.0, 0.15, s, 0.5, 0.3)
    settle(m)


@asset("theban_war_totem", "thebes",
       "Theban war totem: skull-stacked pole that rallies troops, 6 m tall. Footprint 1x1 tile (4 m)",
       THE_A, THE_B, 2.0)
def theban_war_totem(m, A, B):
    m.cyl(B, (0, 0, 0), 1.7, 0.35, 8, 1.2)
    m.cyl(A, (0, 0.35, 0), 0.4, 5.0, 6, 0.28)
    for i in range(4):
        y = 0.9 + i * 1.1
        m.sphere(B, (0, y + 0.3, 0.0), 0.42, 3, 7, squash=0.9)
        thorn(m, B, 0.4 * math.cos(i * 1.6), y + 0.35, 0.4 * math.sin(i * 1.6), 0.9, 0.1, math.cos(i * 1.6), math.sin(i * 1.6), 0.9)
        thorn(m, B, -0.4 * math.cos(i * 1.6), y + 0.35, -0.4 * math.sin(i * 1.6), 0.9, 0.1, -math.cos(i * 1.6), -math.sin(i * 1.6), 0.9)
    for s in (-1, 1):  # antler crown
        thorn(m, B, s * 0.15, 5.3, 0, 1.2, 0.1, s, 0, 0.7)
    m.cyl(B, (0, 5.3, 0), 0.07, 0.9, 4, 0.0)
    m.box(A, (0, 3.5, 0.5), (1.2, 1.4, 0.06))  # hide banner
    for i in range(6):
        a = 2 * PI * i / 6
        thorn(m, B, 1.4 * math.cos(a), 0.3, 1.4 * math.sin(a), 0.8, 0.14, math.cos(a), math.sin(a), 0.3)


@asset("theban_root_wall_segment", "thebes",
       "Theban root wall: gnarled root barrier, snaps end to end; 4 m long, 1.5 m thick (1 tile wide x 4 m), 3.5 m high",
       THE_A, THE_B, 2.0)
def theban_root_wall_segment(m, A, B):
    m.box(A, (0, 0, 0), (4.0, 1.4, 0.8))
    for i in range(6):  # big roots arching over
        x = -1.7 + i * 0.68
        m.cyl(A, (x, 0.0, 0.25 * jit(1, i)), 0.42, 3.0 + 0.6 * abs(jit(2, i)), 6, 0.15,
              rot=(0.12 * jit(3, i), 0, 0.18 * jit(4, i)))
    for i in range(4):  # side roots into ground
        s = -1 if i % 2 else 1
        m.cyl(A, (-1.6 + i * 1.0, 0.0, s * 0.7), 0.3, 1.6, 5, 0.12, rot=(s * 0.9, 0, 0))
    for i in range(5):  # bone spikes along top
        thorn(m, B, -1.7 + i * 0.85, 3.0 + 0.2 * (i % 2), 0.1 * jit(5, i), 1.0, 0.14, 0.0, 0.3, 0.1)
    for i in range(3):
        thorn(m, B, -1.2 + i * 1.2, 1.2, 0.65, 1.2, 0.12, 0.0, 1.0, 0.8)
    settle(m)


@asset("theban_spawn_pit_small", "thebes",
       "Theban small spawn pit: ring of earth and bone around a dark hole where soldiers rise. Footprint 2x2 tiles (8 x 8 m)",
       THE_A, THE_B, 4.0)
def theban_spawn_pit_small(m, A, B):
    n = 14
    for i in range(n):  # earthen rim built from lumps, hole stays open and walkable-in
        a = 2 * PI * i / n
        m.cyl(A, (3.0 * math.cos(a), 0, 3.0 * math.sin(a)), 1.0, 0.7 + 0.2 * abs(jit(7, i)), 6, 0.6)
    m.cyl(A, (0, 0, 0), 4.0, 0.15, 14)  # floor skirt
    m.cyl(B, (0, 0.15, 0), 1.6, 0.05, 10)  # pale bone-dust circle
    for i in range(8):  # ribs reaching out of the pit
        a = 2 * PI * i / 8 + 0.3
        thorn(m, B, 2.0 * math.cos(a), 0.7, 2.0 * math.sin(a), 2.4 + 0.5 * jit(9, i), 0.15,
              -math.cos(a), -math.sin(a), 0.6, 5)
    for i in range(6):
        a = 2 * PI * i / 6 + 0.6
        m.sphere(B, (3.6 * math.cos(a), 0.15, 3.6 * math.sin(a)), 0.3, 3, 6)
    for i in range(5):
        a = 2 * PI * i / 5 + 0.1
        thorn(m, B, 3.3 * math.cos(a), 0.8, 3.3 * math.sin(a), 1.6, 0.18, math.cos(a), math.sin(a), 0.2)
    settle(m)


@asset("theban_dragon_spring_well", "thebes",
       "Theban Dragon Spring: the sacred well Cadmus found, ringed in bone with a dragon-skull spout. Footprint 2x2 tiles (8 x 8 m)",
       (0.35, 0.55, 0.30), THE_B, 4.0)
def theban_dragon_spring_well(m, A, B):
    m.cyl(B, (0, 0, 0), 3.8, 0.3, 14, 3.5)  # base
    m.cyl(B, (0, 0.3, 0), 2.2, 0.9, 12)  # well ring
    m.cyl(A, (0, 1.0, 0), 1.8, 0.1, 12)  # green spring water
    for i in range(5):  # tusk/rib arch over the well
        rib(m, B, 0, 0, 2.2, y0=1.2, a0=0.0, a1=PI, n=7, w=0.2, d=0.25) if i == 0 else None
    for z in (-1.0, 1.0):
        rib(m, B, 0, z * 0.0 + 0.0, 2.0, y0=1.2, a0=0.2, a1=PI - 0.2, n=6, w=0.2, d=0.25, axis="x") if z > 0 else None
    # dragon skull spout at the front
    m.box(B, (0, 0.3, 2.9), (1.4, 0.9, 1.5))  # snout
    m.sphere(B, (0, 1.4, 2.4), 0.7, 3, 7)
    m.box(B, (0, 0.3, 3.7), (0.9, 0.6, 0.8))
    for s in (-1, 1):
        thorn(m, B, s * 0.55, 1.7, 2.3, 1.2, 0.12, s * 0.6, -1.0, 0.8)
        thorn(m, B, s * 0.4, 0.3, 3.9, 0.5, 0.08, 0, 1, 0.0)
    for i in range(7):  # spiked stones around
        a = 2 * PI * i / 7 + 0.3
        if abs(a - PI / 2) < 0.5:
            continue
        thorn(m, B, 3.4 * math.cos(a), 0.3, 3.4 * math.sin(a), 1.8, 0.28, math.cos(a), math.sin(a), 0.2, 5)
        m.sphere(A, (3.4 * math.cos(a + 0.4), 0.3, 3.4 * math.sin(a + 0.4)), 0.4, 3, 6, squash=0.6)
