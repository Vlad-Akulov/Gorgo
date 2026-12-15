#!/usr/bin/env python3
"""Labyrinth layout generator: a pure function of (match_seed, season).

    generate(match_seed, season) -> dict      (see generate() for the fields)
    python3 tools/labyrinth/gen.py SEED SEASON   ASCII picture and hash

Determinism: integer arithmetic only (splitmix64 by hand, row-major scans, no
floats, no `random`, no dict-order dependence), so a C++ port gives identical
bytes. The server replicates only `season`; clients regenerate the maze.

Fairness (by generation, not by symmetry): the maze is an ordinary asymmetric
randomised-Prim maze rooted at the chamber, braided a little, depth-capped. A
repair pass then adds single shortcuts on the far members until the four shafts
are within FAIR_TOL steps of each other (and under SHAFT_CAP), and the two gates
likewise (GATE_CAP). Repair can stall in a local minimum, so generate() retries
up to ATTEMPTS sub-seeds and keeps the first that is fair (else the fairest).

Constants:
  SIZE 41 cells, CELL_M 4 m, CHAMBER 5x5 (cells 18..22).
  BRAID_NUM/BRAID_DEN: share of dead ends that get one extra opening (1/5).
  MAX_DEPTH 60: any cell farther than this from the chamber gets shortcuts.
  FAIR_TOL 4: max step spread among shafts, and among gates.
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
FAIR_TOL = 4             # max spread (steps) between the shafts, and between the gates
SHAFT_CAP, GATE_CAP = 60, 36
REPAIR_LIMIT = 600
ATTEMPTS = 8             # sub-seeds tried when the repair cannot reach FAIR_TOL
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


class Maze:
    def __init__(self):
        self.w = [0] * (SIZE * SIZE)

    def has(self, x, y, d):
        return bool(self.w[y * SIZE + x] & BIT[d])

    def open(self, x, y, d):
        self.w[y * SIZE + x] |= BIT[d]
        self.w[(y + DY[d]) * SIZE + x + DX[d]] |= BIT[(d + 2) % 4]

    def depths(self, sources=None):
        """Walking distance in steps from the chamber (or from `sources`)."""
        dist = [-1] * (SIZE * SIZE)
        q = []
        if sources is None:
            sources = [(x, y) for y in range(SIZE) for x in range(SIZE) if in_chamber(x, y)]
        for x, y in sources:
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


def neighbours(x, y):
    for d in range(4):
        nx, ny = x + DX[d], y + DY[d]
        if 0 <= nx < SIZE and 0 <= ny < SIZE:
            yield d, nx, ny


def makes_block(m, x, y, d):
    """True if opening (x,y)-d would close an open 2x2 block."""
    qx, qy = x + DX[d], y + DY[d]
    for side in (1, 3):
        sd = (d + side) % 4
        ax, ay, bx, by = x + DX[sd], y + DY[sd], qx + DX[sd], qy + DY[sd]
        if not (0 <= ax < SIZE and 0 <= ay < SIZE and 0 <= bx < SIZE and 0 <= by < SIZE):
            continue
        if m.has(x, y, sd) and m.has(qx, qy, sd) and m.has(ax, ay, d):
            return True
    return False


def fairness_groups():
    last = SIZE - 1
    shafts = [(0, 0), (last, 0), (last, last), (0, last)]
    gates = [(C, 0), (C, last)]
    return [(shafts, SHAFT_CAP), (gates, GATE_CAP)]


def spread(m):
    """Worst spread (steps from the chamber) over the shaft group and the gate group."""
    dist = m.depths()
    worst = 0
    for cells, _ in fairness_groups():
        ds = [dist[y * SIZE + x] for x, y in cells]
        worst = max(worst, max(ds) - min(ds))
    return worst


def repair(m):
    """Shorten the too-far members of each group until the spread is <= FAIR_TOL.

    A shortcut is one new opening (p -> q) on the far target's side; its effect
    on the target is dist_target[p] + 1 + depth[q], computed exactly from two
    BFS runs. Chooses, deterministically, the one that lands closest to the
    group's limit without dropping below the group's shortest member.
    """
    for _ in range(REPAIR_LIMIT):
        dist = m.depths()
        moved = False
        for cells, cap in fairness_groups():
            ds = [dist[y * SIZE + x] for x, y in cells]
            lo = min(ds)
            limit = min(cap, lo + FAIR_TOL) if lo <= cap else cap
            far = max(range(len(cells)), key=lambda i: (ds[i], -i))
            if ds[far] <= limit:
                continue
            tx, ty = cells[far]
            dt = m.depths([(tx, ty)])
            floor_d = min(lo, limit)
            best = None
            for y in range(SIZE):
                for x in range(SIZE):
                    for d, nx, ny in neighbours(x, y):
                        if d > 1 or m.has(x, y, d):
                            continue
                        for (px, py, qx, qy) in ((x, y, nx, ny), (nx, ny, x, y)):
                            nd = dt[py * SIZE + px] + 1 + dist[qy * SIZE + qx]
                            if nd >= ds[far]:
                                continue
                            key = (0 if nd >= floor_d else 1, abs(nd - limit), y, x, d)
                            if best is None or key < best[0]:
                                if not makes_block(m, x, y, d):
                                    best = (key, x, y, d)
            if best is None:
                continue
            m.open(best[1], best[2], best[3])
            moved = True
            break
        if not moved:
            break


def build(rng):
    m = Maze()
    # The chamber is one open room.
    for y in range(C - CHAMBER_R, C + CHAMBER_R + 1):
        for x in range(C - CHAMBER_R, C + CHAMBER_R + 1):
            if x < C + CHAMBER_R:
                m.open(x, y, 1)
            if y < C + CHAMBER_R:
                m.open(x, y, 2)
    # Randomised Prim from the chamber over the whole grid (no symmetry).
    seen = [in_chamber(x, y) for y in range(SIZE) for x in range(SIZE)]
    frontier = []

    def visit(x, y):
        for d, nx, ny in neighbours(x, y):
            if not seen[ny * SIZE + nx]:
                frontier.append((x, y, d))

    for y in range(SIZE):
        for x in range(SIZE):
            if in_chamber(x, y):
                visit(x, y)
    while frontier:
        i = rng.below(len(frontier))
        frontier[i], frontier[-1] = frontier[-1], frontier[i]
        x, y, d = frontier.pop()
        nx, ny = x + DX[d], y + DY[d]
        if seen[ny * SIZE + nx]:
            continue
        seen[ny * SIZE + nx] = True
        m.open(x, y, d)
        visit(nx, ny)
    # Braid: some dead ends get one extra opening (a loop).
    for y in range(SIZE):
        for x in range(SIZE):
            if not in_chamber(x, y) and m.degree(x, y) == 1 and rng.below(BRAID_DEN) < BRAID_NUM:
                cand = [d for d, nx, ny in neighbours(x, y)
                        if not m.has(x, y, d) and not in_chamber(nx, ny) and not makes_block(m, x, y, d)]
                if cand:
                    m.open(x, y, cand[rng.below(len(cand))])
    # Cap the walking depth with shortcuts.
    for _ in range(4000):
        dist = m.depths()
        worst = None
        for y in range(SIZE):
            for x in range(SIZE):
                if dist[y * SIZE + x] > MAX_DEPTH and (worst is None or dist[y * SIZE + x] > dist[worst[1] * SIZE + worst[0]]):
                    worst = (x, y)
        if worst is None:
            break
        x, y = worst
        best = None
        for d, nx, ny in neighbours(x, y):
            if not m.has(x, y, d) and not in_chamber(nx, ny) and not makes_block(m, x, y, d):
                if best is None or dist[ny * SIZE + nx] < best[0]:
                    best = (dist[ny * SIZE + nx], d)
        if best is None:
            break
        m.open(x, y, best[1])
    repair(m)
    return m


def generate(match_seed, season):
    seed = Rng(Rng((match_seed & M64) ^ 0xA5A5A5A5C0FFEE11).next() ^ Rng(season + 0x1000193).next()).next()
    m = None
    for attempt in range(ATTEMPTS):      # rejection sampling: a repair can stall in a local minimum
        cand = build(Rng(seed + attempt * 0x9E3779B97F4A7C15))
        if m is None or spread(cand) < spread(m):
            m = cand
        if spread(m) <= FAIR_TOL:
            break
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
