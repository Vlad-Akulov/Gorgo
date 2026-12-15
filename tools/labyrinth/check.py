#!/usr/bin/env python3
"""Independent verifier for Labyrinth layouts (uses only gen.generate's output).

    python3 tools/labyrinth/check.py [--seeds N] [--seasons M]

Exit status is nonzero if any check fails; each failure names (seed, season).
Bits: N=1 E=2 S=4 W=8, set = open. x east, y south.
"""
import argparse
import os
import sys
from collections import deque

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import gen  # noqa: E402

D = ((0, -1, 1), (1, 0, 2), (0, 1, 4), (-1, 0, 8))
MAX_PATH = 70            # longest allowed shortest path to the chamber (steps)
DEAD_END_RANGE = (0.02, 0.30)   # share of non-chamber cells with one opening
MIN_SEASON_DIFF = 0.30


FAIR_TOL = 4  # steps; the documented fairness tolerance (gen.FAIR_TOL)


def bfs(lab, sources):
    n = lab["size"][0]
    w = lab["walls"]
    dist = [-1] * (n * n)
    q = deque()
    for (x, y) in sources:
        dist[y * n + x] = 0
        q.append((x, y))
    while q:
        x, y = q.popleft()
        for dx, dy, b in D:
            if w[y * n + x] & b:
                nx, ny = x + dx, y + dy
                if dist[ny * n + nx] < 0:
                    dist[ny * n + nx] = dist[y * n + x] + 1
                    q.append((nx, ny))
    return dist


def check_layout(lab, tag=""):
    """Return a list of failure strings for one layout."""
    errs = []

    def bad(msg):
        errs.append(f"{tag}: {msg}")
    n, n2 = lab["size"]
    w = lab["walls"]
    if n != n2 or len(w) != n * n:
        bad("size/walls length mismatch")
        return errs
    # edge consistency and boundary
    for y in range(n):
        for x in range(n):
            v = w[y * n + x]
            if v & ~15:
                bad(f"cell {x},{y} has bits outside NESW")
            for dx, dy, b in D:
                nx, ny = x + dx, y + dy
                if v & b:
                    if not (0 <= nx < n and 0 <= ny < n):
                        bad(f"cell {x},{y} opens out of the grid")
                    elif not (w[ny * n + nx] & (b << 2 if b < 4 else b >> 2)):
                        bad(f"edge {x},{y}->{nx},{ny} open on one side only")
    if errs:
        return errs
    x0, y0, x1, y1 = lab["centre"]["cells"]
    chamber = [(x, y) for y in range(y0, y1 + 1) for x in range(x0, x1 + 1)]
    inch = set(chamber)
    dist = bfs(lab, chamber)
    unreach = [(i % n, i // n) for i, d in enumerate(dist) if d < 0]
    if unreach:
        bad(f"{len(unreach)} cells cannot reach the chamber, e.g. {unreach[0]}")
        return errs
    # gates
    gd = [dist[g["cell"][1] * n + g["cell"][0]] for g in lab["gates"]]
    if max(gd) - min(gd) > FAIR_TOL:
        bad(f"gate distances to chamber differ by more than {FAIR_TOL}: {gd}")
    # shafts
    sd = [dist[s["cell"][1] * n + s["cell"][0]] for s in lab["shafts"]]
    if len(sd) != 4 or max(sd) - min(sd) > FAIR_TOL:
        bad(f"shaft distances to chamber differ by more than {FAIR_TOL}: {sd}")
    opened = [s for s in lab["shafts"] if s["open"]]
    if len(opened) != 2:
        bad(f"{len(opened)} shafts open, want 2")
    else:
        (a, b) = (opened[0]["cell"], opened[1]["cell"])
        if (a[0] + b[0], a[1] + b[1]) != (n - 1, n - 1):
            bad(f"open shafts {opened[0]['id']},{opened[1]['id']} are not a mirrored pair")
    # path bound
    mx = max(dist)
    if mx > MAX_PATH:
        bad(f"longest path to chamber is {mx} steps (> {MAX_PATH})")
    # dead ends
    cells = [(x, y) for y in range(n) for x in range(n) if (x, y) not in inch]
    dead = sum(1 for x, y in cells if bin(w[y * n + x]).count("1") == 1)
    share = dead / len(cells)
    if not DEAD_END_RANGE[0] <= share <= DEAD_END_RANGE[1]:
        bad(f"dead-end share {share:.2f} outside {DEAD_END_RANGE}")
    # open 2x2 blocks outside the chamber
    for y in range(n - 1):
        for x in range(n - 1):
            blk = [(x, y), (x + 1, y), (x, y + 1), (x + 1, y + 1)]
            if any(c in inch for c in blk):
                continue
            if (w[y * n + x] & 2 and w[y * n + x] & 4 and
                    w[y * n + x + 1] & 4 and w[(y + 1) * n + x] & 2):
                bad(f"open 2x2 block at {x},{y}")
    return errs


def diff_share(a, b):
    return sum(1 for p, q in zip(a["walls"], b["walls"]) if p != q) / len(a["walls"])


def run(seeds, seasons):
    errs = []
    prev_by_seed = {}
    for si in range(seeds):
        seed = 1 + si * 7919 + (si * si << 33)
        labs = []
        for season in range(seasons):
            lab = gen.generate(seed, season)
            errs += check_layout(lab, f"seed={seed} season={season}")
            if gen.generate(seed, season)["hash"] != lab["hash"]:
                errs.append(f"seed={seed} season={season}: not deterministic")
            labs.append(lab)
        for i in range(1, len(labs)):
            d = diff_share(labs[i - 1], labs[i])
            if d < MIN_SEASON_DIFF:
                errs.append(f"seed={seed} seasons {i-1}->{i}: only {d:.0%} of cells changed")
        prev_by_seed[seed] = labs[0]
    keys = list(prev_by_seed)
    for a, b in zip(keys, keys[1:]):
        if prev_by_seed[a]["hash"] == prev_by_seed[b]["hash"]:
            errs.append(f"seeds {a} and {b} give the same season-0 layout")
    return errs


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("--seeds", type=int, default=20)
    ap.add_argument("--seasons", type=int, default=6)
    a = ap.parse_args()
    errs = run(a.seeds, a.seasons)
    for e in errs[:50]:
        print("FAIL", e)
    if errs:
        print(f"{len(errs)} failures")
        return 1
    print(f"ok: {a.seeds} seeds x {a.seasons} seasons")
    return 0


if __name__ == "__main__":
    sys.exit(main())
