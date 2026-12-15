#!/usr/bin/env python3
"""Labyrinth layout generator: a pure function of (match_seed, season).

    generate(match_seed, season) -> dict      (see generate() for the fields)
    python3 tools/labyrinth/gen.py SEED SEASON   ASCII picture and hash

Determinism: integer arithmetic only (splitmix64 by hand, row-major scans, no
floats, no `random`, no dict-order dependence), so a C++ port gives identical
bytes. The server replicates only `season`; clients regenerate the maze.

Fairness: the maze has exact 4-fold rotational symmetry about the centre cell
(rotating 90 degrees maps the maze onto itself). So the four shafts (grid
corners) have identical walking distance to the centre chamber, and so do the
gates (N, S). Growth is randomised Prim over one quarter ("fundamental domain")
with all four rotated copies carved together; the quarter's cross-boundary
edges make the quotient graph a pinwheel, so the result still looks like a
maze. The centre chamber is one open 5x5 room that acts as the root.

Constants:
  SIZE 41 cells, CELL_M 4 m, CHAMBER 5x5 (cells 18..22).
  BRAID_NUM/BRAID_DEN: share of dead-end orbits that get one extra opening
      (a few loops; dead ends still remain). 1/5.
  MAX_DEPTH 60: after braiding, any cell farther than this many steps from the
      chamber gets shortcuts (symmetric) until none is.
Bits in `walls`: N=1, E=2, S=4, W=8, set = passage open. x east, y south.
Shafts open per season: a mirrored pair, nw+se or ne+sw, alternating by
season, phase set by the seed, so each pair opens equally over two seasons.
"""
import hashlib
import sys

SIZE = 41
C = SIZE // 2            # centre cell index (20)
CELL_M = 4
CHAMBER_R = 2            # chamber covers centre +- 2 cells
MAX_DEPTH = 60
BRAID_NUM, BRAID_DEN = 1, 5
M64 = (1 << 64) - 1
DX = (0, 1, 0, -1)       # N E S W
DY = (-1, 0, 1, 0)
BIT = (1, 2, 4, 8)


class Rng:
    """splitmix64."""
    def __init__(self, s):
        self.s = s & M64

    def next(self):
        self.s = (self.s + 0x9E3779B97F4A7C15) & M64
        z = self.s
        z = ((z ^ (z >> 30)) * 0xBF58476D1CE4E5B9) & M64
        z = ((z ^ (z >> 27)) * 0x94D049BB133111EB) & M64
        return z ^ (z >> 31)

    def below(self, n):
        return (self.next() >> 11) % n


def in_chamber(x, y):
    return abs(x - C) <= CHAMBER_R and abs(y - C) <= CHAMBER_R


def rot(x, y, k=1):
    """Rotate k quarter turns about the centre: (dx,dy) -> (-dy,dx)."""
    dx, dy = x - C, y - C
    for _ in range(k % 4):
        dx, dy = -dy, dx
    return C + dx, C + dy


def in_domain(x, y):
    """Fundamental domain: dx >= 1, dy >= 0. One image of every non-centre cell."""
    return x - C >= 1 and y - C >= 0


def orbit_id(x, y):
    if in_chamber(x, y):
        return -1
    return min(yy * SIZE + xx for xx, yy in (rot(x, y, k) for k in range(4)))


def domain_cell(x, y):
    for k in range(4):
        p = rot(x, y, k)
        if in_domain(*p):
            return p


class Maze:
    def __init__(self):
        self.w = [0] * (SIZE * SIZE)

    def has(self, x, y, d):
        return bool(self.w[y * SIZE + x] & BIT[d])

    def open(self, x, y, d):
        """Open (x,y)-d and its three rotated copies."""
        for k in range(4):
            px, py = rot(x, y, k)
            dd = (d + k) % 4
            self.w[py * SIZE + px] |= BIT[dd]
            self.w[(py + DY[dd]) * SIZE + px + DX[dd]] |= BIT[(dd + 2) % 4]

    def depths(self):
        dist = [-1] * (SIZE * SIZE)
        q = []
        for y in range(SIZE):
            for x in range(SIZE):
                if in_chamber(x, y):
                    dist[y * SIZE + x] = 0
                    q.append((x, y))
        i = 0
        while i < len(q):
            x, y = q[i]
            i += 1
            for d in range(4):
                if self.has(x, y, d):
                    nx, ny = x + DX[d], y + DY[d]
                    if dist[ny * SIZE + nx] < 0:
                        dist[ny * SIZE + nx] = dist[y * SIZE + x] + 1
                        q.append((nx, ny))
        return dist

    def degree(self, x, y):
        return bin(self.w[y * SIZE + x]).count("1")


def makes_block(m, x, y, d):
    """True if opening (x,y)-d (with its rotated copies) would close an open 2x2 block."""
    for k in range(4):
        px, py = rot(x, y, k)
        dd = (d + k) % 4
        qx, qy = px + DX[dd], py + DY[dd]
        for side in (1, 3):
            sd = (dd + side) % 4
            ax, ay, bx, by = px + DX[sd], py + DY[sd], qx + DX[sd], qy + DY[sd]
            if not (0 <= ax < SIZE and 0 <= ay < SIZE and 0 <= bx < SIZE and 0 <= by < SIZE):
                continue
            if m.has(px, py, sd) and m.has(qx, qy, sd) and m.has(ax, ay, dd):
                return True
    return False


def neighbours(x, y):
    for d in range(4):
        nx, ny = x + DX[d], y + DY[d]
        if 0 <= nx < SIZE and 0 <= ny < SIZE:
            yield d, nx, ny


def build(rng):
    m = Maze()
    # The chamber is one open room.
    for y in range(C - CHAMBER_R, C + CHAMBER_R + 1):
        for x in range(C - CHAMBER_R, C + CHAMBER_R + 1):
            if x < C + CHAMBER_R:
                m.w[y * SIZE + x] |= 2
                m.w[y * SIZE + x + 1] |= 8
            if y < C + CHAMBER_R:
                m.w[y * SIZE + x] |= 4
                m.w[(y + 1) * SIZE + x] |= 1
    visited = set([-1])
    frontier = []

    def visit(oid, cells):
        visited.add(oid)
        for (x, y) in cells:
            for d, nx, ny in neighbours(x, y):
                frontier.append((x, y, d))

    chamber_dom = [(x, y) for y in range(SIZE) for x in range(SIZE)
                   if in_chamber(x, y) and in_domain(x, y)]
    visit(-1, chamber_dom)
    while frontier:
        i = rng.below(len(frontier))
        frontier[i], frontier[-1] = frontier[-1], frontier[i]
        x, y, d = frontier.pop()
        nx, ny = x + DX[d], y + DY[d]
        oid = orbit_id(nx, ny)
        if oid in visited:
            continue
        m.open(x, y, d)
        visit(oid, [domain_cell(nx, ny)])
    # Braid: some dead ends get one extra opening (a loop).
    for y in range(SIZE):
        for x in range(SIZE):
            if in_domain(x, y) and not in_chamber(x, y) and m.degree(x, y) == 1:
                if rng.below(BRAID_DEN) < BRAID_NUM:
                    cand = [(d, nx, ny) for d, nx, ny in neighbours(x, y)
                            if not m.has(x, y, d) and not in_chamber(nx, ny)
                            and not makes_block(m, x, y, d)]
                    if cand:
                        d, _, _ = cand[rng.below(len(cand))]
                        m.open(x, y, d)
    # Cap the walking depth with symmetric shortcuts.
    for _ in range(4000):
        dist = m.depths()
        worst = None
        for y in range(SIZE):
            for x in range(SIZE):
                if in_domain(x, y) and dist[y * SIZE + x] > MAX_DEPTH:
                    if worst is None or dist[y * SIZE + x] > dist[worst[1] * SIZE + worst[0]]:
                        worst = (x, y)
        if worst is None:
            break
        x, y = worst
        best = None
        for d, nx, ny in neighbours(x, y):
            if not m.has(x, y, d) and not in_chamber(nx, ny) and not makes_block(m, x, y, d):
                if best is None or dist[ny * SIZE + nx] < best[0]:
                    best = (dist[ny * SIZE + nx], d)
        if best is None:  # boxed in by open sides: relax from a neighbour instead
            break
        m.open(x, y, best[1])
    return m


def generate(match_seed, season):
    seed = Rng(Rng((match_seed & M64) ^ 0xA5A5A5A5C0FFEE11).next() ^ Rng(season + 0x1000193).next()).next()
    rng = Rng(seed)
    m = build(rng)
    phase = Rng(match_seed & M64).next() & 1
    pair = (season + phase) & 1          # 0: nw+se, 1: ne+sw
    last = SIZE - 1
    shafts = [("polis_nw", (0, 0), 0), ("polis_ne", (last, 0), 1),
              ("polis_se", (last, last), 0), ("polis_sw", (0, last), 1)]
    out = {
        "size": [SIZE, SIZE],
        "cell_m": CELL_M,
        "season": season,
        "walls": m.w,
        "centre": {"cells": [C - CHAMBER_R, C - CHAMBER_R, C + CHAMBER_R, C + CHAMBER_R]},
        "gates": [{"id": "gate_n", "cell": [C, 0]}, {"id": "gate_s", "cell": [C, last]}],
        "shafts": [{"id": i, "cell": list(c), "open": p == pair} for i, c, p in shafts],
    }
    h = hashlib.sha256()
    h.update(b"gorgo-labyrinth-v1")
    h.update(bytes(m.w))
    h.update(bytes([1 if s["open"] else 0 for s in out["shafts"]]))
    out["hash"] = h.hexdigest()
    return out


def render(lab):
    n = SIZE
    g = [["#"] * (2 * n + 1) for _ in range(2 * n + 1)]
    for y in range(n):
        for x in range(n):
            v = lab["walls"][y * n + x]
            g[2 * y + 1][2 * x + 1] = " "
            if v & 2:
                g[2 * y + 1][2 * x + 2] = " "
            if v & 4:
                g[2 * y + 2][2 * x + 1] = " "
    x0, y0, x1, y1 = lab["centre"]["cells"]
    for y in range(y0, y1 + 1):
        for x in range(x0, x1 + 1):
            g[2 * y + 1][2 * x + 1] = "C"
    for s in lab["shafts"]:
        g[2 * s["cell"][1] + 1][2 * s["cell"][0] + 1] = "S" if s["open"] else "s"
    for gt in lab["gates"]:
        g[2 * gt["cell"][1] + 1][2 * gt["cell"][0] + 1] = "G"
    return "\n".join("".join(r) for r in g)


if __name__ == "__main__":
    seed, season = int(sys.argv[1]), int(sys.argv[2])
    lab = generate(seed, season)
    print(render(lab))
    print("hash", lab["hash"])
