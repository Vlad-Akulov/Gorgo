"""Labyrinth modular wall kit on a 4 m grid. Pieces are centred on the tile centre;
wall arms are 1 m thick and run to the tile edge (+-2 m). Builders face +Z, flipped later."""
import math

from registry import asset

SAND = (0.46, 0.39, 0.31)     # dark sandstone
OCHRE = (0.62, 0.26, 0.16)    # red ochre
BRONZE = (0.72, 0.47, 0.20)
BONE = (0.80, 0.76, 0.64)
DARK = (0.20, 0.15, 0.13)
H = 5.0
T = 1.0
COR = 0.3  # cornice height


def bx(m, mat, x0, x1, y0, y1, z0, z1):
    m.box(mat, ((x0 + x1) / 2, y0, (z0 + z1) / 2), (x1 - x0, y1 - y0, z1 - z0))


ARMS = {"px": (0, 2, -.5, .5), "nx": (-2, 0, -.5, .5), "pz": (-.5, .5, 0, 2), "nz": (-.5, .5, -2, 0)}


def wall_arms(m, A, B, arms, h=H):
    """Centre block plus arms; B plinth at the foot and cornice at the top."""
    bx(m, A, -.5, .5, 0, h - COR, -.5, .5)
    for a in arms:
        x0, x1, z0, z1 = ARMS[a]
        bx(m, A, x0, x1, 0, h - COR, z0, z1)
    # cornice/plinth strips slightly wider than the wall but inside the tile
    for y0, y1 in ((0, 0.35), (h - COR, h)):
        bx(m, B, -.55, .55, y0, y1, -.55, .55)
        for a in arms:
            x0, x1, z0, z1 = ARMS[a]
            if a in ("px", "nx"):
                bx(m, B, x0 if x0 < 0 else .55, x1 if x1 > 0 else -.55, y0, y1, -.55, .55)
            else:
                bx(m, B, -.55, .55, y0, y1, z0 if z0 < 0 else .55, z1 if z1 > 0 else -.55)


@asset("labyrinth_wall_corner", "neutral", "Labyrinth L corner, arms to +X and +Z", SAND, OCHRE, 2.8)
def labyrinth_wall_corner(m, A, B):
    wall_arms(m, A, B, ("px", "pz"))


@asset("labyrinth_wall_tee", "neutral", "Labyrinth T junction, arms -X +X +Z", SAND, OCHRE, 2.8)
def labyrinth_wall_tee(m, A, B):
    wall_arms(m, A, B, ("px", "nx", "pz"))


@asset("labyrinth_wall_cross", "neutral", "Labyrinth 4-way crossing", SAND, OCHRE, 2.8)
def labyrinth_wall_cross(m, A, B):
    wall_arms(m, A, B, ("px", "nx", "pz", "nz"))


@asset("labyrinth_wall_end", "neutral", "Labyrinth dead-end cap, arm to +X ending in a rounded stub", SAND, OCHRE, 2.5)
def labyrinth_wall_end(m, A, B):
    wall_arms(m, A, B, ("px",))
    m.cyl(A, (-0.5, 0, 0), 0.5, H - COR, 8)
    m.cyl(B, (-0.5, H - COR, 0), 0.6, COR, 8)
    m.cyl(B, (-0.5, 0, 0), 0.6, 0.35, 8)


@asset("labyrinth_doorway", "neutral", "Labyrinth wall with a 2 m stepped-arch doorway along X", SAND, OCHRE, 2.5)
def labyrinth_doorway(m, A, B):
    bx(m, A, -2, -1, 0, H - COR, -.5, .5)
    bx(m, A, 1, 2, 0, H - COR, -.5, .5)
    bx(m, A, -1, 1, 3.4, H - COR, -.5, .5)
    # corbelled arch: stepped ochre blocks narrowing the opening
    bx(m, B, -1, -0.7, 2.6, 3.4, -.55, .55)
    bx(m, B, 0.7, 1, 2.6, 3.4, -.55, .55)
    bx(m, B, -0.7, -0.4, 3.0, 3.4, -.55, .55)
    bx(m, B, 0.4, 0.7, 3.0, 3.4, -.55, .55)
    for y0, y1 in ((0, .35), (H - COR, H)):
        bx(m, B, -2, -1, y0, y1, -.55, .55)
        bx(m, B, 1, 2, y0, y1, -.55, .55)
    bx(m, B, -1, 1, H - COR, H, -.55, .55)


@asset("labyrinth_gate_bronze", "neutral", "Big double bronze gate, 4 m span", SAND, BRONZE, 2.5)
def labyrinth_gate_bronze(m, A, B):
    bx(m, A, -2, -1.5, 0, H - COR, -.5, .5)
    bx(m, A, 1.5, 2, 0, H - COR, -.5, .5)
    bx(m, A, -1.5, 1.5, 4.0, H - COR, -.5, .5)
    bx(m, B, -2, 2, H - COR, H, -.55, .55)
    for s in (-1, 1):
        x0, x1 = (-1.5, -0.04) if s < 0 else (0.04, 1.5)
        bx(m, B, x0, x1, 0, 4.0, -.12, .12)
        for sx in (x0 + 0.3, (x0 + x1) / 2, x1 - 0.3):
            for y in (0.7, 1.7, 2.7, 3.5):
                m.box(B, (sx, y, 0.18), (0.2, 0.2, 0.1))
                m.box(B, (sx, y, -0.18), (0.2, 0.2, 0.1))
    bx(m, B, -1.5, 1.5, 0, 0.2, -.3, .3)


@asset("labyrinth_wall_cracked", "neutral", "Straight wall, cracked and crumbled at the top, rubble at the foot", SAND, OCHRE, 2.2)
def labyrinth_wall_cracked(m, A, B):
    bx(m, A, -2, -0.4, 0, H, -.5, .5)
    bx(m, A, -0.4, 0.6, 0, 3.6, -.5, .5)   # broken section
    bx(m, A, 0.6, 2, 0, 4.4, -.5, .5)
    bx(m, B, -0.45, -0.35, 0, H + 0.0, -.52, .52)  # crack seams
    bx(m, B, 0.55, 0.65, 0, 4.4, -.52, .52)
    bx(m, B, -0.1, 0.1, 1.2, 3.6, -.52, .52)
    for i, (x, z, s, r) in enumerate([(0.2, 0.9, .5, .4), (-0.6, 0.8, .35, 1.1), (1.0, -0.9, .45, .7), (0.0, -0.8, .3, .2), (1.3, 0.8, .3, 1.5)]):
        m.box(A, (x, 0, z), (s, s * 0.8, s), rot=(0, r, 0))


@asset("labyrinth_wall_murals", "neutral", "Straight wall with a painted ochre frieze and meander blocks", SAND, OCHRE, 2.2)
def labyrinth_wall_murals(m, A, B):
    bx(m, A, -2, 2, 0, H, -.5, .5)
    for sgn in (-1, 1):
        z = sgn * .58
        bx(m, B, -2, 2, 2.6, 2.75, min(z, 0), max(z, 0) if abs(z) > .5 else z)
        bx(m, B, -2, 2, 3.65, 3.8, min(z, 0), max(z, 0))
        for i in range(8):
            bx(m, B, -1.9 + i * 0.5, -1.65 + i * 0.5, 2.9, 3.5, min(z, 0), max(z, 0))


@asset("labyrinth_wall_low", "neutral", "Low 1.2 m cover wall, straight along X", SAND, OCHRE, 2.2)
def labyrinth_wall_low(m, A, B):
    bx(m, A, -2, 2, 0, 1.0, -.5, .5)
    bx(m, B, -2, 2, 1.0, 1.2, -.58, .58)


@asset("labyrinth_pillar_cretan", "neutral", "Minoan column, wider at the top, dark capital", OCHRE, DARK, 1.0)
def labyrinth_pillar_cretan(m, A, B):
    m.cyl(B, (0, 0, 0), 0.5, 0.2, 12)
    m.cyl(A, (0, 0.2, 0), 0.3, 3.6, 12, r_top=0.5)
    m.cyl(B, (0, 3.8, 0), 0.5, 0.3, 12, r_top=0.75)
    m.box(B, (0, 4.1, 0), (1.6, 0.3, 1.6))


def vault(m, mat, x0, x1, r_in, r_out, cy, n=8):
    for i in range(n):
        a0, a1 = math.pi * i / n, math.pi * (i + 1) / n
        pts = [(r_in * math.cos(a0), cy + r_in * math.sin(a0)), (r_out * math.cos(a0), cy + r_out * math.sin(a0)),
               (r_out * math.cos(a1), cy + r_out * math.sin(a1)), (r_in * math.cos(a1), cy + r_in * math.sin(a1))]
        v = [(x, y, z) for (z, y) in pts for x in (x0, x1)]  # 8 verts: index = 2*k + (0|1)
        quads = [(0, 2, 4, 6), (1, 3, 5, 7)] + [(2 * k, 2 * ((k + 1) % 4), 2 * ((k + 1) % 4) + 1, 2 * k + 1) for k in range(4)]
        tris = []
        for a, b, c, d in quads:
            tris += [(v[a], v[b], v[c]), (v[a], v[c], v[d])]
        m._add(mat, tris, (0, 0, 0), (0, 0, 0))


@asset("labyrinth_arch_corridor", "neutral", "Vaulted corridor piece along X: side walls and barrel vault, 2 m clear", SAND, OCHRE, 2.8)
def labyrinth_arch_corridor(m, A, B):
    for s in (-1, 1):
        z0, z1 = (1, 2) if s > 0 else (-2, -1)
        bx(m, A, -2, 2, 0, 3.0, z0, z1)
        bx(m, B, -2, 2, 0, 0.3, z0, z1)
    vault(m, A, -2, 2, 1.0, 2.0, 3.0)
    for x in (-2, 1.8):
        vault(m, B, x, x + 0.2, 1.0, 1.15, 3.0)  # ochre ribs on the arch rim


@asset("labyrinth_stairs_down", "neutral", "4x4 tile: staircase descending toward +X into a dark pit (floor-sunken look)", SAND, OCHRE, 2.8)
def labyrinth_stairs_down(m, A, B):
    n = 8
    for i in range(n):
        x0 = -2 + i * 0.4
        bx(m, A, x0, x0 + 0.4, 0, 0.9 - 0.1 * i, -1.5, 1.5)
    bx(m, A, 1.2, 2, 0, 0.1, -1.5, 1.5)
    for z0, z1 in ((-2, -1.5), (1.5, 2)):
        bx(m, B, -2, 2, 0, 1.0, z0, z1)
    bx(m, B, -2, -1.6, 0.9, 1.1, -1.5, 1.5)
