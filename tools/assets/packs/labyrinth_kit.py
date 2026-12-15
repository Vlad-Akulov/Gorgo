"""Labyrinth kit: modular pieces on a 4 m cell grid.

Conventions (final, after the registry's 180-degree flip): north is -Z, east is
+X, south is +Z, west is -X. Side bitmask: N=1, E=2, S=4, W=8. For wall pieces
the mask says which sides of the cell the wall runs out to (wall continues
into the neighbouring cell, flush at the cell edge); the other sides are open
passage. Walls are 1 m thick, centred on the cell centre line, 5 m tall.
Builders are written facing +Z, so a final-space direction (dx, dz) is
built at (-dx, -dz).
"""
from registry import asset

CELL = 4.0
WALL_H = 4.8   # stone; the 0.2 m cap brings the piece to 5.0 m
CAP_H = 0.2
T = 1.0        # wall thickness
STONE = (0.62, 0.58, 0.50)
OCHRE = (0.78, 0.56, 0.24)

N, E, S, W = 1, 2, 4, 8
_DIR = {N: (0, -1), E: (1, 0), S: (0, 1), W: (-1, 0)}


def _walls(m, A, B, mask, h=WALL_H, cap=True):
    """Centre post plus one arm per set side, each arm reaching the cell edge."""
    half = CELL / 2
    arm = half - T / 2
    parts = [(0.0, 0.0, T, T)]  # (cx, cz, sx, sz) in final space
    for bit, (dx, dz) in _DIR.items():
        if mask & bit:
            c = (T / 2 + arm / 2)
            if dx:
                parts.append((dx * c, 0.0, arm, T))
            else:
                parts.append((0.0, dz * c, T, arm))
    for cx, cz, sx, sz in parts:
        m.box(A, (-cx, 0, -cz), (sx, h, sz))
        if cap:
            m.box(B, (-cx, h, -cz), (sx + 0.1, CAP_H, sz + 0.1))


def _piece(name, mask, role):
    @asset(name, "neutral", f"{role} Wall arms (mask {mask}: " + "".join(
        c for b, c in ((N, "N"), (E, "E"), (S, "S"), (W, "W")) if mask & b) + "); other sides open.",
        STONE, OCHRE, 2.0)
    def _f(m, A, B, mask=mask):
        _walls(m, A, B, mask)
    return _f


_piece("labyrinth_kit_wall", E | W, "Straight wall, one cell, blocks sight and movement.")
_piece("labyrinth_kit_corner", N | E, "Corner.")
_piece("labyrinth_kit_end", W, "Dead-end cap, wall comes in from one side only.")
_piece("labyrinth_kit_tjunction", N | E | W, "T junction, open to the south.")
_piece("labyrinth_kit_cross", N | E | S | W, "Four-way wall junction.")


@asset("labyrinth_kit_pillar", "neutral", "Free-standing pillar, no wall arms (mask 0); decoration or doorway post.",
       STONE, OCHRE, 0.6)
def labyrinth_kit_pillar(m, A, B):
    m.cyl(A, (0, 0, 0), 0.5, WALL_H, 8)
    m.cyl(B, (0, WALL_H, 0), 0.65, CAP_H, 8)
    m.cyl(B, (0, 0, 0), 0.65, 0.3, 8)


@asset("labyrinth_kit_door", "neutral",
       "Gate in an E-W wall, 2.4 m opening, walkable (wall arms E+W, mask 10). Lintel at 3.2 m.",
       STONE, OCHRE, 2.0)
def labyrinth_kit_door(m, A, B):
    open_w, lintel = 2.4, 3.2
    side = (CELL - open_w) / 2
    for sx in (-1, 1):
        cx = sx * (open_w / 2 + side / 2)
        m.box(A, (cx, 0, 0), (side, WALL_H, T))
        m.box(B, (cx, WALL_H, 0), (side + 0.1, CAP_H, T + 0.1))
        m.box(B, (sx * (open_w / 2 + 0.05), 0, 0), (0.1, lintel, T + 0.2))  # door jamb trim
    m.box(A, (0, lintel, 0), (open_w, WALL_H - lintel, T))
    m.box(B, (0, WALL_H, 0), (open_w, CAP_H, T + 0.1))


@asset("labyrinth_kit_floor", "neutral", "Floor slab for one cell (4x4 m, 0.2 m thick). Open on all sides.",
       (0.45, 0.41, 0.35), OCHRE, 2.0)
def labyrinth_kit_floor(m, A, B):
    m.box(A, (0, 0, 0), (CELL, 0.2, CELL))
    m.box(B, (0, 0.2, 0), (CELL - 0.4, 0.02, CELL - 0.4))


@asset("labyrinth_kit_chamber_floor", "neutral",
       "Centre chamber floor, 5x5 cells (20x20 m) with a raised dais for the Minotaur. Open on all sides.",
       (0.45, 0.41, 0.35), OCHRE, 14.0)
def labyrinth_kit_chamber_floor(m, A, B):
    m.box(A, (0, 0, 0), (20, 0.2, 20))
    m.box(B, (0, 0.2, 0), (16, 0.04, 16))
    m.cyl(A, (0, 0.2, 0), 4.0, 0.5, 16, r_top=3.4)
    m.cyl(B, (0, 0.7, 0), 3.0, 0.05, 16)


@asset("labyrinth_kit_shaft", "neutral",
       "Shaft opening for one cell: stone rim around a 2x2 m hole with a 5 m ladder up. Open on all sides.",
       STONE, OCHRE, 2.0)
def labyrinth_kit_shaft(m, A, B):
    h, rim = 2.0, 1.0
    m.box(A, (0, 0, -(h / 2 + rim / 2)), (CELL, 0.4, rim))
    m.box(A, (0, 0, (h / 2 + rim / 2)), (CELL, 0.4, rim))
    for sx in (-1, 1):
        m.box(A, (sx * (h / 2 + rim / 2), 0, 0), (rim, 0.4, h))
    for sx in (-0.3, 0.3):
        m.box(B, (sx, 0.4, -0.9), (0.06, 5.0, 0.06))
    for i in range(10):
        m.box(B, (0, 0.8 + i * 0.45, -0.9), (0.6, 0.05, 0.05))


@asset("labyrinth_kit_torch", "neutral", "Wall torch prop, 1.2 m tall, stands on the floor; glowing flame.",
       (0.40, 0.27, 0.15), (1.0, 0.65, 0.15), 0.2)
def labyrinth_kit_torch(m, A, B):
    m.cyl(A, (0, 0, 0), 0.08, 1.0, 6)
    m.cyl(A, (0, 1.0, 0), 0.14, 0.12, 6)
    m.sphere(B, (0, 1.2, 0), 0.14, 3, 6, squash=1.4)
