#!/usr/bin/env python3
"""Sanity-check monster routes in maps/crete_proto/map.json and cross-check the
integer timeline model used by wander.cpp (independent Python implementation).

Usage: python3 -I check_routes.py [path/to/map.json]
"""
import json, math, os, sys

M = (1 << 64) - 1
TICK_HZ, SPEED_CMPS, PAUSE_TICKS = 20, 400, 400  # 4 m/s, 20 s pause at each waypoint


def splitmix64(x):
    x = (x + 0x9E3779B97F4A7C15) & M
    x = ((x ^ (x >> 30)) * 0xBF58476D1CE4E5B9) & M
    x = ((x ^ (x >> 27)) * 0x94D049BB133111EB) & M
    return x ^ (x >> 31)


def timeline(pts_cm, speed=SPEED_CMPS, hz=TICK_HZ, pause=PAUSE_TICKS):
    n = len(pts_cm)
    lens, ticks, cum = [], [], [0]
    for i in range(n):
        a, b = pts_cm[i], pts_cm[(i + 1) % n]
        d2 = (b[0] - a[0]) ** 2 + (b[1] - a[1]) ** 2
        ln = math.isqrt(d2)
        if ln * ln < d2:
            ln += 1
        t = max(1, -(-ln * hz // speed))
        lens.append(ln); ticks.append(t); cum.append(cum[-1] + t + pause)
    return lens, ticks, cum


def sample(pts_cm, seed, tick, speed=SPEED_CMPS, hz=TICK_HZ, pause=PAUSE_TICKS):
    """Independent model of Route::sample: returns (x, y, moving). Integer truncation
    toward zero for the interpolation, as in C++ (int64 division)."""
    n = len(pts_cm)
    _, ticks, cum = timeline(pts_cm, speed, hz, pause)
    cycle = cum[n]
    t = (tick % cycle + cum[splitmix64(seed) % n]) % cycle
    i = max(k for k in range(n) if cum[k] <= t)
    ins = t - cum[i]
    a, b = pts_cm[i], pts_cm[(i + 1) % n]
    if ins < ticks[i]:
        def lerp(p, q):
            num = (q - p) * ins
            return p + (abs(num) // ticks[i]) * (1 if num >= 0 else -1)
        return lerp(a[0], b[0]), lerp(a[1], b[1]), True
    return b[0], b[1], False


def print_goldens(pts):
    """Values pasted into wander_tests.cpp test_golden (talos route)."""
    lens, ticks, cum = timeline(pts)
    n = len(pts)
    print("  cycle", cum[-1], "segment ticks 0,1,2,3,7:", [ticks[k] for k in (0, 1, 2, 3, 7)])
    print("  start_index 7,1,42,12345:", [splitmix64(s) % n for s in (7, 1, 42, 12345)])
    for t in (0, 1, 1000, cum[-1], cum[-1] * 1000 + 12345, (1 << 40) + 5):
        print("  sample(seed 7, tick %d) = %s" % (t, sample(pts, 7, t)))


def main():
    here = os.path.dirname(os.path.abspath(__file__))
    path = sys.argv[1] if len(sys.argv) > 1 else os.path.join(here, "..", "..", "maps", "crete_proto", "map.json")
    with open(path) as f:
        m = json.load(f)
    w, h = m["size_m"]
    fails = []
    for mon in m["monsters"]:
        route = mon.get("route")
        if not route:
            continue
        name = mon["id"]
        if not mon.get("route_closed"):
            fails.append(f"{name}: route not closed")
        pts = [(round(x * 100), round(y * 100)) for x, y in route]
        if len(pts) < 3:
            fails.append(f"{name}: too few waypoints")
        for (x, y) in route:
            if not (0 <= x <= w and 0 <= y <= h):
                fails.append(f"{name}: waypoint {x},{y} outside map")
        n = len(pts)
        lens_m = []
        for i in range(n):
            a, b = route[i], route[(i + 1) % n]
            d = math.hypot(b[0] - a[0], b[1] - a[1])
            if d < 1.0:
                fails.append(f"{name}: segment {i} degenerate ({d:.2f} m)")
            lens_m.append(d)
        lens, ticks, cum = timeline(pts)
        for i in range(n):  # integer model agrees with float model to < 1 cm + rounding of inputs
            if abs(lens[i] / 100 - lens_m[i]) > 0.03:
                fails.append(f"{name}: segment {i} length mismatch {lens[i]/100} vs {lens_m[i]}")
        perim = sum(lens_m)
        move_min = sum(ticks) / TICK_HZ / 60
        loop_min = cum[-1] / TICK_HZ / 60
        print(f"{name}: {n} waypoints, perimeter {perim:.1f} m, segments {min(lens_m):.1f}..{max(lens_m):.1f} m")
        print(f"  at {SPEED_CMPS/100:.1f} m/s: moving {move_min:.2f} min, loop incl. {PAUSE_TICKS/TICK_HZ:.0f} s pauses {loop_min:.2f} min "
              f"(cycle {cum[-1]} ticks @ {TICK_HZ} Hz)")
        if name == "talos":
            if not (10 <= loop_min <= 90):
                fails.append(f"talos loop {loop_min:.1f} min outside sane 10..90 range")
            seed = 12345
            print(f"  golden: seed {seed} start_index {splitmix64(seed) % n}, segment ticks {ticks[:4]}..., cycle {cum[-1]}")
            print_goldens(pts)
            print(f"  talos patrol loop time: {loop_min:.1f} minutes")
    if fails:
        print("FAIL"); [print(" -", f) for f in fails]; return 1
    print("OK"); return 0


if __name__ == "__main__":
    sys.exit(main())
