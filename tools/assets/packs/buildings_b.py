"""Athens buildings B: civic, industrial, sacred and defensive set pieces.

Visual family (shared with core.py): whitewash walls (A), blue roofs/trim/cloth (B),
fluted-ish 6-sided columns with square capitals, blue frieze band under blue gable
roofs with a whitewash pediment, stepped stylobate bases. Footprints sit on a 4 m grid.
Builders face +Z; the registry flips them to -Z.
"""
import math

from registry import *  # noqa: F401,F403
from registry import asset, TERRA, STONE, WOOD
from mesh import _rot

PI = math.pi
WHITE = (0.93, 0.92, 0.86)
BLUE = (0.22, 0.38, 0.65)


def jit(seed, i):
    x = math.sin(seed * 12.9898 + i * 78.233) * 43758.5453
    return (x - math.floor(x)) * 2 - 1


def prism(m, mat, pos, span, length, h, along_x=False):
    """Gable prism: base `span` wide, `length` long, ridge height h; pos = base centre.
    along_x: ridge runs along X (span measured across Z)."""
    w, d = span, length
    a0, b0, c0 = (-w / 2, 0, -d / 2), (w / 2, 0, -d / 2), (0, h, -d / 2)
    a1, b1, c1 = (-w / 2, 0, d / 2), (w / 2, 0, d / 2), (0, h, d / 2)
    t = [(a0, c0, b0), (a1, b1, c1)]
    for p, q, r, s in [(a0, b0, b1, a1), (b0, c0, c1, b1), (c0, a0, a1, c1)]:
        t += [(p, q, r), (p, r, s)]
    m._add(mat, t, pos, (0, PI / 2, 0) if along_x else (0, 0, 0))


def col(m, mat, x, z, h, r=0.3, y=0.0):
    m.cyl(mat, (x, y, z), r, h, 8, r_top=r * 0.8, cap=False)
    m.box(mat, (x, y + h, z), (r * 2.7, 0.18, r * 2.7))


def row_x(m, mat, x0, x1, z, n, h, r=0.3, y=0.0):
    for i in range(n):
        col(m, mat, x0 + (x1 - x0) * i / max(1, n - 1), z, h, r, y)


def row_z(m, mat, x, z0, z1, n, h, r=0.3, y=0.0):
    for i in range(n):
        col(m, mat, x, z0 + (z1 - z0) * i / max(1, n - 1), h, r, y)


def door(m, B, x, z, w=1.2, h=2.2, y=0.0, rotz=False):
    m.box(B, (x, y, z), (w, h, 0.14))


def windows(m, B, xs, z, y, w=0.6, h=0.8):
    for x in xs:
        m.box(B, (x, y, z), (w, h, 0.12))


def gable_roof(m, B, pos, span, length, h, along_x=False):
    prism(m, B, pos, span, length, h, along_x)


def temple(m, A, B, w, d, nf, ns, hcol, r, steps=3, rear_porch=True, metopes=0):
    """Peripteral temple. Footprint w x d (x, z). Returns y of the column tops."""
    for i in range(steps):
        m.box(A, (0, i * 0.3, 0), (w - 0.9 * i, 0.3, d - 0.9 * i))
    top = steps * 0.3
    ins = 0.9 * (steps - 1) + 0.9
    px, pz = w / 2 - ins, d / 2 - ins
    row_x(m, A, -px, px, pz, nf, hcol, r, top)
    row_x(m, A, -px, px, -pz, nf, hcol, r, top)
    for i in range(1, ns - 1):
        zz = -pz + 2 * pz * i / (ns - 1)
        col(m, A, -px, zz, hcol, r, top)
        col(m, A, px, zz, hcol, r, top)
    cx, cz = px - 2.0, pz - 2.0
    m.box(A, (0, top, 0), (2 * cx, hcol, 2 * cz))
    m.box(B, (0, top, cz + 0.02), (min(2.0, cx * 0.7), min(3.2, hcol * 0.7), 0.16))
    yb = top + hcol + 0.18
    L, Wd = 2 * px + 1.0, 2 * pz + 1.0
    m.box(A, (0, yb, 0), (L, 0.35, Wd))  # architrave / ceiling slab
    m.box(B, (0, yb + 0.35, 0), (L - 0.15, 0.3, Wd - 0.15))  # blue frieze band
    m.box(A, (0, yb + 0.65, 0), (L + 0.3, 0.15, Wd + 0.3))  # cornice
    if metopes:
        for sgn in (-1, 1):
            for i in range(metopes):
                xx = -L / 2 + 0.5 + (L - 1.0) * i / (metopes - 1)
                m.box(A, (xx, yb + 0.36, sgn * (Wd / 2 - 0.02)), (0.26, 0.28, 0.14))
    ybase = yb + 0.8
    ps = L - 0.2
    ph = ps * 0.14
    prism(m, A, (0, ybase, 0), ps, Wd + 0.3, ph)
    prism(m, B, (0, ybase - 0.02, 0), ps + 0.8, Wd - 0.5, ph + 0.35)
    prism(m, B, (0, ybase + 0.01, Wd / 2 + 0.2), ps * 0.62, 0.12, ph * 0.6)  # tympanum
    prism(m, B, (0, ybase + 0.01, -Wd / 2 - 0.2), ps * 0.62, 0.12, ph * 0.6)
    for sgn in (-1, 1):  # acroteria
        m.box(B, (0, ybase + ph + 0.05, sgn * (Wd / 2 - 0.45)), (0.5, 0.8, 0.3))
    return ybase + ph + 0.35


# ---- Houses -------------------------------------------------------------------

@asset("athenian_house_large", "athens", "Large two-storey house with a balcony, footprint 8x8 m (2x2 tiles)",
       WHITE, BLUE, 4.0)
def house_large(m, A, B):
    m.box(A, (0, 0, 0), (7.4, 0.3, 7.4))
    m.box(A, (0, 0.3, -0.4), (7.0, 3.0, 6.2))  # ground floor
    m.box(A, (0, 3.3, -0.4), (6.4, 2.8, 5.6))  # upper floor
    m.box(B, (0, 3.3, 2.5), (7.2, 0.18, 2.4))  # balcony / porch roof band
    for x in (-3.2, 3.2):
        col(m, A, x, 3.3, 2.82, 0.22, 0.3)
    door(m, B, 0, 2.72, 1.3, 2.3, 0.3)
    windows(m, B, (-2.2, 2.2), 2.72, 1.0, 0.8, 1.0)
    windows(m, B, (-2.0, 0, 2.0), 2.42, 4.0, 0.7, 1.0)
    for sx in (-1, 1):
        m.box(B, (sx * 3.25, 4.0, -0.4), (0.1, 1.0, 0.8))  # side windows
    prism(m, B, (0, 6.1, -0.4), 6.8, 6.4, 1.7, along_x=True)
    m.box(A, (2.0, 6.1, -2.2), (0.6, 1.9, 0.6))  # chimney


@asset("athenian_house_row", "athens", "Terraced row of three houses sharing party walls, footprint 12x4 m (3x1 tiles)",
       WHITE, BLUE, 6.0)
def house_row(m, A, B):
    hs = (3.2, 4.0, 3.4)
    for i, h in enumerate(hs):
        x = (i - 1) * 4.0
        m.box(A, (x, 0, 0), (3.9, h, 3.9))
        prism(m, B, (x, h, 0), 4.3, 4.3, 1.1)
        prism(m, A, (x, h, 0.0), 3.9, 4.45, 0.9)
        door(m, B, x - 0.8, 1.96, 1.0, 2.0)
        windows(m, B, (x + 0.8,), 1.96, 1.2, 0.8, 0.9)
        if h > 3.8:
            windows(m, B, (x,), 1.96, 2.6, 0.8, 0.8)
        m.box(A, (x + 1.2, h + 0.5, -1.2), (0.5, 1.2, 0.5))
    m.box(B, (0, 0, 2.0), (12, 0.12, 0.2))  # shared threshold step


# ---- Industry -----------------------------------------------------------------

@asset("athenian_workshop_forge", "athens", "Bronze forge with tall chimney and open lean-to, footprint 8x8 m (2x2 tiles)",
       WHITE, TERRA, 4.0)
def forge(m, A, B):
    m.box(A, (0, 0, 0), (7.6, 0.25, 7.6))
    m.box(A, (-1.0, 0.25, -0.8), (5.0, 3.2, 5.0))
    prism(m, B, (-1.0, 3.45, -0.8), 5.6, 5.8, 1.6, along_x=True)
    m.box(A, (-3.0, 0.25, -2.4), (1.1, 6.6, 1.1))  # chimney
    m.box(B, (-3.0, 6.85, -2.4), (1.4, 0.3, 1.4))
    m.box(A, (2.2, 0.25, -0.8), (3.0, 0.2, 5.0))
    for z in (-2.6, 1.0):  # lean-to posts
        m.box(A, (3.5, 0.25, z), (0.3, 2.6, 0.3))
    m.box(B, (2.2, 2.85, -0.8), (3.4, 0.2, 5.4))  # lean-to roof
    m.box(B, (2.6, 0.25, -1.6), (0.9, 0.7, 0.6))  # anvil
    m.box(B, (2.6, 0.95, -1.6), (1.3, 0.2, 0.5))
    m.box(A, (1.4, 0.25, 0.4), (1.0, 0.8, 1.0))
    m.sphere(B, (1.4, 1.1, 0.4), 0.45, 3, 6, 0.6)  # charcoal heap
    door(m, B, -1.0, 1.74, 1.6, 2.4, 0.25)
    windows(m, B, (-2.5,), 1.74, 1.6, 0.7, 0.7)
    for i in range(4):
        m.box(B, (-3.2 + i * 0.5, 0.25, 3.0), (0.3, 0.3, 0.9), rot=(0, 0.3 * jit(3, i), 0))  # billets


@asset("athenian_pottery_kiln", "athens", "Domed ceramic kiln with drying shed and amphorae for export, footprint 8x8 m (2x2 tiles)",
       WHITE, TERRA, 4.0)
def kiln(m, A, B):
    m.box(A, (0, 0, 0), (7.6, 0.25, 7.6))
    m.cyl(A, (-1.4, 0.25, -1.4), 2.3, 1.8, 9, r_top=2.0)
    m.sphere(A, (-1.4, 2.05, -1.4), 2.0, 4, 9, squash=0.85)
    m.cyl(B, (-1.4, 3.5, -1.4), 0.5, 1.8, 6, r_top=0.35)  # flue
    m.box(B, (-1.4, 0.25, 0.85), (1.2, 1.2, 0.2))  # firing door
    for a in range(3):
        m.box(A, (-2.9 + a * 1.5, 0.25, 0.75), (0.5, 0.5, 0.4))  # fuel logs
    for x in (1.4, 3.2):  # drying shed
        for z in (0.4, 3.2):
            m.box(A, (x, 0.25, z), (0.25, 2.4, 0.25))
    m.box(B, (2.3, 2.65, 1.8), (2.6, 0.2, 3.4))
    for i in range(6):  # amphorae
        x, z = 1.7 + 0.7 * (i % 3), 1.0 + 1.2 * (i // 3)
        m.sphere(B, (x, 0.65, z), 0.3, 3, 6, 1.3)
        m.cyl(B, (x, 0.9, z), 0.12, 0.35, 5, r_top=0.15)
        m.cyl(B, (x, 0.25, z), 0.12, 0.2, 5)
    for i in range(4):  # crated export stack
        m.box(A, (2.6 + 0.6 * (i % 2), 0.25 + 0.5 * (i // 2), -2.6), (0.55, 0.5, 0.55))


@asset("athenian_silver_mine_lavrion", "athens", "Laurion silver mine head: terraced hillside, timber portal, windlass over shaft, washing basins, footprint 12x12 m (3x3 tiles)",
       WHITE, BLUE, 6.0)
def silver_mine(m, A, B):
    m.box(A, (0, 0, 0), (11.6, 0.25, 11.6))
    m.cyl(A, (-1.5, 0.25, -2.6), 4.4, 1.5, 8, r_top=3.6)  # terraced hill
    m.cyl(A, (-1.5, 1.75, -2.6), 3.4, 1.4, 8, r_top=2.5)
    m.cyl(A, (-1.5, 3.15, -2.6), 2.3, 1.1, 8, r_top=1.4)
    for sx in (-1, 1):  # timber portal
        m.box(B, (-1.5 + sx * 1.2, 0.25, 1.5), (0.4, 2.6, 0.5))
    m.box(B, (-1.5, 2.85, 1.5), (3.2, 0.4, 0.6))
    m.box(B, (-1.5, 0.25, 1.35), (2.0, 2.4, 0.2))  # dark mouth
    for i in range(4):  # ore pile (silver-blue)
        m.box(B, (-2.4 + 0.55 * i, 0.25, 3.3 + 0.2 * (i % 2)), (0.55, 0.4 + 0.15 * (i % 3), 0.5),
              rot=(0.2, jit(9, i), 0.1))
    m.box(A, (-0.1, 0.45, 3.4), (1.1, 0.5, 0.8))  # ore cart
    for x in (-0.5, 0.3):
        m.cyl(B, (x, 0.5, 2.95), 0.25, 0.1, 6, rot=(PI / 2, 0, 0), )
    m.box(B, (-1.5, 0.25, 4.6), (0.15, 0.12, 2.6))  # rails
    # windlass over the shaft (east side)
    m.box(A, (3.5, 0.25, -1.5), (2.2, 0.6, 2.2))
    for sz in (-1, 1):
        for sx in (-1, 1):
            m.box(A, (3.5 + sx * 0.8, 0.85, -1.5 + sz * 1.0), (0.22, 3.6, 0.22), rot=(sz * 0.0, 0, -sx * 0.25))
    m.box(A, (3.5, 4.3, -1.5), (0.22, 0.22, 2.4))
    m.cyl(B, (3.5, 3.6, -0.5 - 1.0), 0.35, 1.8, 6, rot=(PI / 2, 0, 0))  # rope drum
    m.box(B, (3.5, 0.85, -1.5), (0.06, 3.0, 0.06))  # rope
    m.box(B, (3.5, 0.85, -1.5), (0.5, 0.35, 0.5))  # bucket
    # washing basins (stepped)
    for i in range(3):
        m.box(A, (4.2, 0.25 + 0.2 * (2 - i), 2.6 + 1.5 * i), (2.6, 0.5, 1.3))
        m.box(B, (4.2, 0.75 + 0.2 * (2 - i), 2.6 + 1.5 * i), (2.2, 0.06, 0.9))
    m.box(A, (-4.6, 0.25, 3.0), (2.0, 2.0, 2.4))  # overseer hut
    prism(m, B, (-4.6, 2.25, 3.0), 2.8, 2.9, 0.9, along_x=True)


@asset("athenian_olive_press_house", "athens", "Olive oil press house with millstone and amphorae, footprint 8x8 m (2x2 tiles)",
       WHITE, BLUE, 4.0)
def olive_press(m, A, B):
    m.box(A, (0, 0, 0), (7.6, 0.25, 7.6))
    m.box(A, (0, 0.25, -1.0), (6.4, 3.0, 4.6))
    prism(m, B, (0, 3.25, -1.0), 5.4, 7.0, 1.7, along_x=True)
    door(m, B, -1.6, 1.32, 1.4, 2.3, 0.25)
    windows(m, B, (1.2, 2.4), 1.32, 1.6, 0.6, 0.8)
    m.cyl(A, (1.6, 0.25, 2.8), 1.0, 0.35, 8)  # press bed
    m.cyl(B, (1.6 - 0.2, 1.0, 2.8), 0.7, 0.4, 8, rot=(0, 0, PI / 2))  # millstone on edge
    m.box(B, (1.6, 0.6, 2.8), (2.2, 0.15, 0.2), rot=(0, 0.3, 0))
    m.cyl(A, (1.6, 0.25, 2.8), 0.12, 1.6, 5)
    for i in range(5):
        x, z = -3.0 + 0.7 * (i % 3), 2.5 + 0.9 * (i // 3)
        m.sphere(B, (x, 0.7, z), 0.3, 3, 6, 1.3)
        m.cyl(B, (x, 0.95, z), 0.12, 0.3, 5, r_top=0.15)
        m.cyl(B, (x, 0.25, z), 0.12, 0.2, 5)


# ---- Colonnades & landmarks -----------------------------------------------------

@asset("athenian_stoa", "athens", "Long colonnaded stoa with inner colonnade, footprint 20x8 m (5x2 tiles)",
       WHITE, BLUE, 10.0)
def stoa(m, A, B):
    m.box(A, (0, 0, 0), (20, 0.3, 8))
    m.box(A, (0, 0.3, 0), (19.2, 0.3, 7.2))
    y = 0.6
    row_x(m, A, -9.0, 9.0, 3.0, 11, 4.0, 0.3, y)
    row_x(m, A, -9.0, 9.0, 0.2, 7, 4.8, 0.28, y)
    m.box(A, (0, y, -3.2), (19.0, 5.0, 0.6))  # back wall
    for sx in (-1, 1):
        m.box(A, (sx * 9.4, y, -1.0), (0.5, 4.4, 4.4))  # end walls
    m.box(A, (0, y + 4.18, 3.0), (19.4, 0.4, 0.8))  # front architrave
    m.box(B, (0, y + 4.58, 3.0), (19.3, 0.35, 0.7))  # frieze
    m.box(A, (0, y + 4.98, 0.2), (19.4, 0.4, 0.8))  # inner beam
    prism(m, B, (0, y + 5.0, 0.0), 8.6, 20.2, 1.5, along_x=True)
    for i in range(10):  # triglyph blocks on the front frieze
        m.box(A, (-8.1 + 1.8 * i, y + 4.6, 3.36), (0.3, 0.3, 0.06))


@asset("athenian_parthenon_wonder", "athens", "Landmark wonder: great Doric temple with 8 columns on the front and big sculpted pediment, footprint 32x16 m (8x4 tiles)",
       WHITE, BLUE, 16.0)
def parthenon(m, A, B):
    yb = temple(m, A, B, 32, 16, 8, 9, 7.2, 0.62, steps=3, metopes=14)
    top = 0.9
    for sx in (-1, 1):  # inner porch columns (6 each end)
        for i in range(6):
            col(m, A, -3.75 + 1.5 * i, sx * 5.4, 5.2, 0.4, top)
    m.box(B, (0, 0.9, 7.6), (6.0, 0.3, 0.8))  # grand stair accent


@asset("athenian_theatre_dionysus", "athens", "Semicircular stepped theatre with orchestra and stage building, footprint 24x16 m (6x4 tiles)",
       WHITE, BLUE, 12.0)
def theatre(m, A, B):
    cz = 4.5
    m.box(B, (0, 0, cz + 0.8), (10.8, 0.2, 1.6))
    m.cyl(B, (0, 0, cz), 5.4, 0.2, 14, cap=True)
    for t in range(5):
        r = 6.0 + 1.3 * t
        k = int(PI * r / 1.15) + 1
        for i in range(k):
            phi = PI * (i + 0.5) / k
            ln = PI * r / k * 1.12
            m.box(B if t == 2 else A, (r * math.cos(phi), 0, cz - r * math.sin(phi)), (ln, 0.5 + 0.45 * t, 1.38),
                  rot=(0, PI / 2 - phi, 0))
    m.box(A, (0, 0, cz + 3.2), (14.0, 3.4, 2.0))  # skene
    m.box(B, (0, 3.4, cz + 3.2), (14.6, 0.3, 2.6))
    for i in range(5):
        m.box(B, (-4 + 2 * i, 0.3, cz + 4.22), (1.0, 2.4, 0.1))  # painted scenery panels
    for sx in (-1, 1):
        m.box(A, (sx * 8.3, 0, cz + 3.2), (2.4, 2.2, 2.0))  # paraskenia wings
        m.box(B, (sx * 8.3, 2.2, cz + 3.2), (2.8, 0.25, 2.4))


@asset("athenian_gymnasium", "athens", "Gymnasium: peristyle courtyard with covered walks and bath hall, footprint 16x12 m (4x3 tiles)",
       WHITE, BLUE, 8.0)
def gymnasium(m, A, B):
    m.box(A, (0, 0, 0), (16, 0.3, 12))
    y = 0.3
    row_x(m, A, -7.0, 7.0, 5.0, 8, 3.0, 0.25, y)
    for sx in (-1, 1):
        row_z(m, A, sx * 7.0, 3.0, -1.0, 3, 3.0, 0.25, y)
    m.box(A, (0, y + 3.18, 5.0), (14.8, 0.3, 1.2))
    m.box(B, (0, y + 3.48, 5.0), (14.8, 0.25, 1.4))
    for sx in (-1, 1):
        m.box(A, (sx * 7.0, y + 3.18, 0.5), (1.2, 0.3, 8.4))
        m.box(B, (sx * 7.0, y + 3.48, 0.5), (1.4, 0.25, 8.4))
    m.box(A, (0, y, -3.6), (15.0, 4.0, 4.0))  # rear hall
    prism(m, B, (0, y + 4.0, -3.6), 4.8, 15.6, 1.8, along_x=True)
    door(m, B, -3.0, -1.58, 1.4, 2.4, y)
    door(m, B, 3.0, -1.58, 1.4, 2.4, y)
    windows(m, B, (0,), -1.58, y + 1.4, 1.4, 1.0)
    m.cyl(A, (5.2, y, 1.4), 1.2, 0.35, 8)  # bathing basin
    m.cyl(B, (5.2, y + 0.3, 1.4), 0.95, 0.1, 8)
    for x in (-5.0, -3.4, -1.8):  # practice posts
        m.cyl(B, (x, y, 1.2), 0.15, 1.2, 5)


@asset("athenian_library_academy", "athens", "Library and Academy: tall reading hall with portico and flanking wings, footprint 12x12 m (3x3 tiles)",
       WHITE, BLUE, 6.0)
def library(m, A, B):
    m.box(A, (0, 0, 0), (12, 0.3, 12))
    m.box(A, (0, 0.3, 0), (11.2, 0.3, 11.2))
    y = 0.6
    m.box(A, (0, y, -1.0), (6.4, 5.2, 8.0))  # tall hall
    prism(m, B, (0, y + 5.2, -1.0), 7.0, 8.8, 2.2)
    row_x(m, A, -2.4, 2.4, 4.4, 4, 4.4, 0.3, y)
    m.box(A, (0, y + 4.58, 4.4), (6.4, 0.3, 1.0))
    m.box(B, (0, y + 4.88, 4.4), (6.4, 0.25, 0.9))
    prism(m, A, (0, y + 5.13, 4.4), 6.2, 1.1, 1.1)
    prism(m, B, (0, y + 5.13, 4.45), 3.8, 1.2, 0.6)
    door(m, B, 0, 3.02, 1.6, 2.8, y)
    for sx in (-1, 1):  # wings
        m.box(A, (sx * 4.3, y, -0.5), (2.6, 3.0, 8.0))
        m.box(B, (sx * 4.3, y + 3.0, -0.5), (3.2, 0.3, 8.6))
        for z in (-3.0, -0.5, 2.0):
            m.box(B, (sx * 5.62, y + 1.2, z), (0.12, 1.1, 0.7))
    m.cyl(B, (0, y + 7.4, -1.0), 0.35, 0.9, 6)  # scroll finial
    m.sphere(B, (0, y + 8.5, -1.0), 0.4, 3, 6)
    for i in range(3):  # clerestory windows on hall side
        m.box(B, (-3.22, y + 3.2, -3.4 + 2.4 * i), (0.08, 1.4, 1.0))
        m.box(B, (3.22, y + 3.2, -3.4 + 2.4 * i), (0.08, 1.4, 1.0))


@asset("athenian_prytaneion_town_hall", "athens", "Prytaneion town hall: portico hall with domed tholos and eternal hearth flame, footprint 12x12 m (3x3 tiles)",
       WHITE, BLUE, 6.0)
def prytaneion(m, A, B):
    m.box(A, (0, 0, 0), (12, 0.3, 12))
    m.box(A, (0, 0.3, 0), (11.2, 0.3, 11.2))
    y = 0.6
    m.box(A, (0, y, 1.8), (10.4, 3.6, 5.2))  # front hall
    prism(m, B, (0, y + 3.6, 1.8), 11.0, 5.8, 1.8)
    prism(m, A, (0, y + 3.6, 4.7), 10.0, 0.5, 1.5)
    row_x(m, A, -4.5, 4.5, 4.7, 6, 3.6, 0.28, y)
    m.box(B, (0, y + 3.78, 4.7), (10.0, 0.3, 0.9))
    door(m, B, 0, 4.4, 1.6, 2.6, y)
    m.cyl(A, (0, y, -2.8), 3.4, 4.6, 10, r_top=3.2)  # tholos
    m.cyl(B, (0, y + 4.6, -2.8), 3.6, 0.4, 10)
    m.sphere(B, (0, y + 5.0, -2.8), 3.1, 4, 10, squash=0.7)
    m.cyl(A, (0, y + 7.1, -2.8), 0.4, 0.8, 6)
    m.cyl(B, (0, y + 7.9, -2.8), 0.5, 1.0, 6, r_top=0.0)  # eternal flame
    for i in range(5):
        a = -0.7 + 1.4 * i / 4


# ---- Harbour ------------------------------------------------------------------

@asset("athenian_shipyard", "athens", "Shipyard slip with half-built trireme hull on stocks, footprint 12x20 m (3x5 tiles)",
       WHITE, BLUE, 10.0)
def shipyard(m, A, B):
    m.box(A, (0, 0, 0), (12, 0.3, 20))
    m.box(A, (0, 0.3, 1.0), (6.0, 0.5, 17.0))  # raised launch slip toward the water (+Z)
    for z in range(-7, 9, 2):
        m.box(B, (0, 0.8, z), (6.0, 0.08, 0.3))  # greased runners
    for z in (-5, -1, 3):
        m.box(A, (0, 0.8, z), (1.8, 0.5, 0.5))  # cradle blocks
    m.box(B, (0, 1.3, -0.5), (0.4, 0.35, 13.0))  # keel
    m.box(B, (0, 1.3, -7.5), (0.3, 2.4, 0.4), rot=(-0.35, 0, 0))  # stern post
    m.box(B, (0, 1.3, 6.5), (0.3, 2.6, 0.4), rot=(0.55, 0, 0))  # stem post
    th = 0.9
    for i in range(11):  # ribs
        z = -6.0 + 1.1 * i
        s = math.sin(PI * (i + 0.8) / 12.6) ** 0.6
        ln = 2.3 * s
        for sx in (-1, 1):
            m.box(B, (sx * math.sin(th) * ln / 2, 1.65 + math.cos(th) * ln / 2, z), (0.18, ln, 0.18),
                  rot=(0, 0, -sx * th), y0=False)
    for k in range(5):  # strakes on one side only (half built)
        t = 0.5 + 0.4 * k
        m.box(B, (math.sin(th) * t, 1.65 + math.cos(th) * t, -3.2), (0.09, 0.44, 6.4), rot=(0, 0, -th), y0=False)
    for x in (-3.4, 3.4):  # scaffolds
        for z in (-6, 0, 6):
            m.box(A, (x, 0.3, z), (0.25, 4.0, 0.25))
        m.box(A, (x, 2.8, 0), (0.25, 0.2, 12.0))
    m.box(A, (-4.3, 0.3, -8.5), (2.8, 2.8, 3.0))  # tool shed
    m.box(B, (-4.3, 3.1, -8.5), (3.4, 0.2, 3.6))
    for i in range(4):  # timber stack
        m.box(A, (4.3, 0.3 + 0.35 * i, -8.5), (2.0, 0.3, 1.6))


@asset("athenian_harbor_dock_long", "athens", "Long stone-and-timber pier with bollards, crates and a hoist, footprint 4x20 m (1x5 tiles)",
       WHITE, BLUE, 10.0)
def dock(m, A, B):
    m.box(A, (0, 0, 0), (3.4, 0.9, 19.6))
    for z in range(-9, 10, 2):
        m.box(B, (0, 0.9, z), (3.0, 0.06, 0.35))  # plank seams
    for sx in (-1, 1):
        m.box(A, (sx * 1.8, 0, 0), (0.4, 1.3, 20))  # edge curbs
        for z in range(-9, 10, 3):
            m.cyl(A, (sx * 1.8, 1.3, z), 0.2, 0.45, 6)  # bollards
    for z in (-6, 0, 6):
        m.box(B, (0, 0.3, z), (3.9, 0.4, 0.6))  # cross piles
    m.box(B, (-0.8, 0.9, 7.5), (1.0, 0.9, 1.0))  # crates
    m.box(B, (-0.8, 1.8, 7.5), (0.8, 0.7, 0.8))
    m.box(B, (0.7, 0.9, 3.6), (0.9, 0.7, 0.9))
    m.sphere(B, (0.6, 1.3, -2.0), 0.35, 3, 6, 1.3)  # amphorae
    m.sphere(B, (-0.3, 1.3, -2.4), 0.35, 3, 6, 1.3)
    m.cyl(A, (0.5, 0.9, -7.0), 0.18, 3.6, 6)  # hoist mast + jib
    m.box(A, (0.5, 4.3, -6.1), (0.15, 0.15, 2.2))
    m.box(B, (0.5, 3.0, -5.2), (0.05, 1.3, 0.05))


# ---- Defences -------------------------------------------------------------------

@asset("athenian_city_gate", "athens", "Arched city gate in the wall line, 4 m wide, footprint 4x4 m (1x1 tile)",
       WHITE, BLUE, 2.0)
def gate(m, A, B):
    for sx in (-1, 1):
        m.box(A, (sx * 1.5, 0, 0), (1.0, 3.7, 3.4))
    R, cy, n = 1.15, 2.4, 11
    for i in range(n):
        a = 0.03 + (PI - 0.06) * i / (n - 1)
        m.box(B, (R * math.cos(a), cy + R * math.sin(a), 0), (0.36, 0.34, 3.6), rot=(0, 0, a - PI / 2), y0=False)
    m.box(A, (0, 3.6, 0), (4.0, 0.9, 3.4))
    for x in (-1.5, -0.5, 0.5, 1.5):
        m.box(A, (x, 4.5, 1.4), (0.7, 0.5, 0.6))
        m.box(A, (x, 4.5, -1.4), (0.7, 0.5, 0.6))
    m.box(B, (0, 4.5, 0), (4.0, 0.12, 2.2))
    for sx in (-1, 1):
        m.box(B, (sx * 1.5, 2.4, 1.72), (0.4, 0.8, 0.08))  # banner slits


@asset("athenian_wall_corner_tower", "athens", "Round corner tower where two walls meet, footprint 4x4 m (1x1 tile)",
       WHITE, BLUE, 2.0)
def corner_tower(m, A, B):
    m.cyl(A, (0, 0, 0), 1.9, 5.5, 10, r_top=1.7)
    m.cyl(A, (0, 5.5, 0), 2.1, 0.6, 10)
    for i in range(10):
        a = 2 * PI * i / 10
        m.box(A, (1.95 * math.cos(a), 6.1, 1.95 * math.sin(a)), (0.6, 0.55, 0.5), rot=(0, -a + PI / 2, 0))
    m.cyl(B, (0, 6.1, 0), 1.6, 1.8, 10, r_top=0.0)
    m.box(B, (0, 7.9, 0), (0.1, 0.6, 0.1))
    m.box(B, (0.45, 8.15, 0), (0.8, 0.35, 0.05))  # pennant
    m.box(A, (1.4, 0, 0.0), (1.2, 3.5, 1.0))  # wall stubs (corner runs +X and +Z)
    m.box(A, (0.0, 0, 1.4), (1.0, 3.5, 1.2))
    m.box(B, (-0.5, 3.4, 1.82), (0.25, 0.9, 0.1))
    m.box(B, (1.82, 3.4, -0.5), (0.1, 0.9, 0.25))


@asset("athenian_barracks_stone", "athens", "Stone barracks with shield-hung facade and weapon rack, footprint 12x8 m (3x2 tiles)",
       WHITE, BLUE, 6.0)
def barracks(m, A, B):
    m.box(A, (0, 0, 0), (12, 0.25, 8))
    m.box(A, (0, 0.25, -0.4), (11.0, 3.6, 6.0))
    prism(m, B, (0, 3.85, -0.4), 7.0, 11.8, 1.9, along_x=True)
    for i in range(5):
        m.cyl(B, (-4.4 + 2.2 * i, 2.6, 2.62), 0.45, 0.1, 8, rot=(PI / 2, 0, 0))  # round shields
    m.box(B, (0, 0.25, 2.65), (2.4, 2.4, 0.16))  # big gate
    for sx in (-1, 1):
        col(m, A, sx * 1.6, 3.2, 2.9, 0.2, 0.25)
    m.box(A, (0, 3.15, 3.2), (3.9, 0.2, 0.7))
    m.box(B, (0, 3.35, 3.2), (4.0, 0.2, 0.8))
    for x in (-4.5, 4.5):
        windows(m, B, (x,), 2.62, 1.8, 0.5, 0.7)
    m.box(A, (5.0, 0.25, 3.2), (1.8, 0.3, 0.6))  # weapon rack
    for i in range(4):
        m.cyl(B, (4.3 + 0.45 * i, 0.55, 3.2), 0.04, 2.0, 4)
    m.box(A, (-5.5, 0.25, 3.0), (0.8, 0.8, 0.8))  # drill block
    for sx in (-1, 1):
        m.box(A, (sx * 5.1, 4.2, -2.6), (0.6, 1.1, 0.6))  # roof vents


@asset("athenian_temple_small_athena", "athens", "Small tetrastyle temple of Athena Nike with owl finial, footprint 8x12 m (2x3 tiles)",
       WHITE, BLUE, 6.0)
def temple_athena(m, A, B):
    top = temple(m, A, B, 8, 12, 4, 5, 3.8, 0.34, steps=3)
    m.box(B, (0, top - 0.3, 0), (0.25, 0.6, 0.25))  # owl finial on the ridge
    m.sphere(B, (0, top + 0.2, 0), 0.3, 3, 6)


@asset("athenian_fountain_plaza", "athens", "Plaza fountain with tiered basin and corner column urns, footprint 8x8 m (2x2 tiles)",
       WHITE, BLUE, 4.0)
def fountain(m, A, B):
    m.box(A, (0, 0, 0), (8, 0.2, 8))
    m.cyl(A, (0, 0.2, 0), 3.0, 0.8, 8, r_top=2.8)
    m.cyl(B, (0, 0.95, 0), 2.5, 0.12, 8)  # water
    m.cyl(A, (0, 1.0, 0), 0.7, 1.2, 8, r_top=0.5)
    m.cyl(A, (0, 2.2, 0), 1.4, 0.3, 8, r_top=1.1)
    m.cyl(B, (0, 2.4, 0), 1.1, 0.1, 8)
    m.cyl(A, (0, 2.5, 0), 0.25, 1.0, 6, r_top=0.15)
    m.sphere(B, (0, 3.7, 0), 0.4, 3, 6)
    for sx in (-1, 1):
        for sz in (-1, 1):
            col(m, A, sx * 3.6, sz * 3.6, 2.2, 0.2, 0.2)
            m.sphere(B, (sx * 3.6, 2.9, sz * 3.6), 0.35, 3, 6, 0.8)
    for sx, sz, ry in ((0, 1, 0), (0, -1, 0), (1, 0, PI / 2), (-1, 0, PI / 2)):
        m.box(B, (sx * 3.55, 0.2, sz * 3.55), (1.8, 0.4, 0.45), rot=(0, ry, 0))  # benches


@asset("athenian_aqueduct_segment", "athens", "Stone aqueduct segment, one arch with open water channel, runs along local Z, footprint 4x4 m (1x1 tile)",
       WHITE, BLUE, 2.0)
def aqueduct(m, A, B):
    for sz in (-1, 1):
        m.box(A, (0, 0, sz * 1.75), (2.6, 0.5, 0.5))  # pier footings
        m.box(A, (0, 0.5, sz * 1.75), (2.2, 5.3, 0.5))  # half-piers (neighbour adds the other half)
    R, cy, n = 1.7, 4.1, 11
    for i in range(n):
        a = 0.03 + (PI - 0.06) * i / (n - 1)
        m.box(A, (0, cy + R * math.sin(a), R * math.cos(a)), (2.2, 0.4, 0.62), rot=(PI / 2 - a, 0, 0), y0=False)
    m.box(A, (0, 5.8, 0), (2.6, 0.5, 4.0))  # channel bed
    for sx in (-1, 1):
        m.box(A, (sx * 1.1, 6.3, 0), (0.4, 0.7, 4.0))
        m.box(B, (sx * 1.1, 7.0, 0), (0.5, 0.1, 4.05))  # blue coping
    m.box(B, (0, 6.3, 0), (1.8, 0.1, 4.0))  # water
