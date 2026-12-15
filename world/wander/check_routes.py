#!/usr/bin/env python3
"""Sanity-check monster routes in maps/crete_proto/map.json and cross-check the
integer timeline model used by wander.cpp (independent Python implementation).

Also checks the per-monster `seed` field of every maps/*/map.json (canonical
decimal u64) and the effective route seed splitmix64(base ^ match_seed) used by
wander.cpp effective_route_seed().

Usage: python3 -I check_routes.py [path/to/map.json ...]   (default: all maps/*/map.json)
"""
import glob, json, math, os, re, sys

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


MATCH_SEEDS = (0, 1, 0xDEADBEEFCAFEF00D)
# Known answers (also in wander_tests.cpp test_seeds), independent of this file's splitmix64.
KNOWN_EFFECTIVE = {  # (base seed, match seed) -> effective seed
    (10068515067245865239, 0): 9768554983242368267,
    (10068515067245865239, 1): 17468528862071450936,
    (10068515067245865239, 0xDEADBEEFCAFEF00D): 14349321108921733384,
    (12312590129566531529, 0): 4047119577194751077,
    (12312590129566531529, 1): 13859456100931161585,
    (12312590129566531529, 0xDEADBEEFCAFEF00D): 14364048470981542494,
}
CANON_U64 = re.compile(r"(0|[1-9][0-9]*)\Z")


def parse_seed(v):
    """Canonical decimal u64 string -> int, else None (mirrors wander.cpp parse_seed)."""
    if not isinstance(v, str) or not v.isascii() or not CANON_U64.match(v):
        return None
    n = int(v)
    return n if n <= M else None


def effective_seed(base, match_seed):
    return splitmix64(base ^ match_seed)


def print_goldens(pts):
    """Values pasted into wander_tests.cpp test_golden (talos route)."""
    lens, ticks, cum = timeline(pts)
    n = len(pts)
    print("  cycle", cum[-1], "segment ticks 0,1,2,3,7:", [ticks[k] for k in (0, 1, 2, 3, 7)])
    print("  start_index 7,1,42,12345:", [splitmix64(s) % n for s in (7, 1, 42, 12345)])
    for t in (0, 1, 1000, cum[-1], cum[-1] * 1000 + 12345, (1 << 40) + 5):
        print("  sample(seed 7, tick %d) = %s" % (t, sample(pts, 7, t)))


def check_map(path):
    with open(path) as f:
        m = json.load(f)
    w, h = m["size_m"]
    fails = []
    print(f"== {path}")
    for mon in m["monsters"]:
        route = mon.get("route")
        if not route:
            continue
        name = mon["id"]
        base = parse_seed(mon.get("seed"))
        if base is None:
            fails.append(f"{name}: seed {mon.get('seed')!r} missing or not a canonical decimal u64")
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
        if base is not None and len(pts) >= 2:
            for ms in MATCH_SEEDS:
                eff = effective_seed(base, ms)
                want = splitmix64(eff) % n
                got = sample(pts, eff, 0)[:2]
                # sample at tick 0 sits at the start waypoint (or on its segment)
                t0 = cum[want]
                i0 = max(k for k in range(n) if cum[k] <= t0 % cum[n])
                if i0 != want or got != pts[want]:
                    fails.append(f"{name}: match_seed {ms:#x}: sample start != waypoint {want}")
                if (base, ms) in KNOWN_EFFECTIVE and KNOWN_EFFECTIVE[(base, ms)] != eff:
                    fails.append(f"{name}: effective seed mismatch for match_seed {ms:#x}")
                print(f"  match_seed {ms:#x}: effective {eff} start_index {want}")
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
    return fails


def main():
    here = os.path.dirname(os.path.abspath(__file__))
    paths = sys.argv[1:] or sorted(glob.glob(os.path.join(here, "..", "..", "maps", "*", "map.json")))
    if not paths:
        print("FAIL\n - no map.json found"); return 1
    fails = []
    for p in paths:
        fails += check_map(p)
    if fails:
        print("FAIL"); [print(" -", f) for f in fails]; return 1
    print("OK"); return 0


if __name__ == "__main__":
    sys.exit(main())
