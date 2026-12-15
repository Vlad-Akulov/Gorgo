#!/usr/bin/env python3
"""Checks Gorgo maps. Usage: check_map.py maps/proto0.json maps/crete_proto/map.json

Two formats are understood: the small grid format of docs/prototype.md (has
"terrain" rows) and the full design map (has "layers"). Exit code 1 if any
check fails. Checks print one line each so a failure says what broke.
"""
import hashlib
import heapq
import json
import math
import os
import sys

fails = 0


def check(ok, msg):
    global fails
    print(("ok   " if ok else "FAIL ") + msg)
    if not ok:
        fails += 1


def dijkstra(w, h, cost, sources):
    """8-neighbour shortest path; cost(x,y) is None for blocked. Corner cutting is not allowed."""
    dist = [[math.inf] * w for _ in range(h)]
    pq = []
    for (x, y) in sources:
        dist[y][x] = 0.0
        heapq.heappush(pq, (0.0, x, y))
    while pq:
        d, x, y = heapq.heappop(pq)
        if d > dist[y][x]:
            continue
        for dx in (-1, 0, 1):
            for dy in (-1, 0, 1):
                if not dx and not dy:
                    continue
                nx, ny = x + dx, y + dy
                if not (0 <= nx < w and 0 <= ny < h):
                    continue
                c = cost(nx, ny)
                if c is None:
                    continue
                if dx and dy and (cost(x + dx, y) is None or cost(x, y + dy) is None):
                    continue
                nd = d + c * (math.sqrt(2) if dx and dy else 1.0)
                if nd < dist[ny][nx]:
                    dist[ny][nx] = nd
                    heapq.heappush(pq, (nd, nx, ny))
    return dist


def check_proto0(m):
    w, h = m["width"], m["height"]
    t, r = m["terrain"], m["regions"]
    check(m.get("format") == 1, "format is 1")
    check(1 <= w <= 256 and 1 <= h <= 256, f"size {w}x{h} within 256x256")
    check(len(t) == h and all(len(row) == w for row in t), "terrain rows are height x width")
    check(len(r) == h and all(len(row) == w for row in r), "region rows are height x width")
    leg = m["legend"]
    check(all(c in leg for row in t for c in row), "every terrain character is in the legend")
    check(all(c in m["region_info"] for row in r for c in row), "every region character is in region_info")

    def walk(x, y):
        return 1.0 if leg[t[y][x]].get("walkable") else None
    for name, (x, y) in m["starts"].items():
        check(0 <= x < w and 0 <= y < h and walk(x, y) is not None, f"start {name} {x},{y} is on walkable ground")
    names = list(m["starts"])
    d0 = dijkstra(w, h, walk, [tuple(m["starts"][names[0]])])
    for n in names[1:]:
        x, y = m["starts"][n]
        check(d0[y][x] < math.inf, f"{names[0]} can walk to {n}")
    feats = m["features"]
    bad = [f for f in feats if not (0 <= f["x"] < w and 0 <= f["y"] < h)]
    check(not bad, "all features are inside the map")
    bad = [f for f in feats if f["region"] != r[f["y"]][f["x"]]]
    check(not bad, "each feature's region matches the region grid" + (f" ({bad[0]})" if bad else ""))
    chokes = [f for f in feats if f["type"] == "chokepoint"]
    check(len(chokes) >= 1, "there is a chokepoint feature")
    if chokes and "sparta" in m["starts"] and "thebes" in m["starts"]:
        cx, cy = chokes[0]["x"], chokes[0]["y"]
        ds = {n: dijkstra(w, h, walk, [tuple(m["starts"][n])])[cy][cx] for n in ("sparta", "thebes")}
        diff = abs(ds["sparta"] - ds["thebes"]) / max(ds.values())
        check(diff <= 0.06, f"starts are about equally far from the chokepoint ({ds['sparta']:.1f} vs {ds['thebes']:.1f} tiles, {diff:.1%} apart)")
    if "thebes" in m["starts"]:
        tx, ty = m["starts"]["thebes"]
        dt = dijkstra(w, h, walk, [(tx, ty)])
        near = [f for f in feats if f["type"] == "bronze_mine" and dt[f["y"]][f["x"]] <= 20]
        check(len(near) >= 2, f"{len(near)} bronze mines within 20 tiles of the Theban start")
    # north-south mirror symmetry of terrain and regions (the fairness claim of proto0)
    if m.get("name", "").startswith("Knossos Gate"):
        sym = all(t[y] == t[h - 1 - y] for y in range(h))
        check(sym, "terrain is north-south mirror symmetric")


def check_crete(m, base):
    w, h = m["size_tiles"]
    L = m["layers"]
    data = {}
    for k, v in L.items():
        b = open(os.path.join(base, v["file"]), "rb").read()
        data[k] = b
        check(len(b) == w * h and hashlib.sha256(b).hexdigest() == v["sha256"], f"layer {k}: size and sha256 match")
    terr, hgt, reg = data["terrain"], data["height"], data["region"]
    types = {t["id"]: t for t in m["terrain_types"]}
    regions = {r["id"]: r for r in m["regions"]}
    idx = {r["index"]: r["id"] for r in m["regions"]}
    check(set(reg) <= set(idx), "every region tile uses a defined region index")
    check(all(r["id"] in regions[n]["neighbors"] for r in regions.values() for n in r["neighbors"]), "region adjacency is symmetric")

    cost_of = {0: None, 1: None, 2: 1.0, 3: 1.0, 4: 1.3, 5: 1.6, 6: 3.0}

    # optional rivers/roads overlay (tools/map/gen_water_roads.py): river (1) and cliff (4) tiles
    # block foot units; road (2) and ford/bridge (3) tiles are walkable at the terrain cost.
    ovp = os.path.join(base, "overlay.bin")
    ov = None
    if os.path.exists(ovp):
        ov = open(ovp, "rb").read()
        check(len(ov) == w * h and set(ov) <= {0, 1, 2, 3, 4}, "overlay.bin has one value 0..4 per tile")
        check(all(ov[y * w + x] == ov[y * w + (w - 1 - x)] == ov[(h - 1 - y) * w + x] for y in range(h) for x in range(w)),
              "overlay is 4-fold mirror symmetric")
        check(all(cost_of[terr[i]] is not None for i, v in enumerate(ov) if v), "overlay features lie on land")
    blocked_ov = (1, 4)

    def walk(x, y):
        if ov is not None and ov[y * w + x] in blocked_ov:
            return None
        return cost_of[terr[y * w + x]]
    # every home reaches every other home on foot
    homes = m["homes"]
    cen = {f: (int(hm["capital"][0] / m["tile_m"]), int(hm["capital"][1] / m["tile_m"])) for f, hm in homes.items()}
    dist = {f: dijkstra(w, h, walk, [cen[f]]) for f in homes}
    fs = list(homes)
    check(all(dist[fs[0]][cen[g][1]][cen[g][0]] < math.inf for g in fs[1:]), "every home reaches every other home on foot")
    # every land region reachable from every home
    land = [r for r in regions.values() if r["kind"] != "sea"]
    for r in land:
        x, y = int(r["center"][0] / m["tile_m"]), int(r["center"][1] / m["tile_m"])
        check(all(dist[f][y][x] < math.inf for f in fs), f"{r['id']} reachable on foot from every home")
        check(types[terr[y * w + x]]["walkable"], f"{r['id']} centre is walkable")
    # fairness: distance from each home to the centre and to the nearest neutral polis
    kx, ky = [int(v / m["tile_m"]) for v in regions["knossos"]["center"]]
    dk = {f: dist[f][ky][kx] for f in fs}
    if ov is not None:
        # rivers must be real barriers: with fords closed too, at least two homes lose their way to Knossos
        nofd = dijkstra(w, h, lambda x, y: None if ov[y * w + x] == 3 else walk(x, y), [(kx, ky)])
        need = [f for f in fs if nofd[cen[f][1]][cen[f][0]] == math.inf]
        check(len(need) >= 2, f"{len(need)} homes need a ford to reach Knossos on foot: {', '.join(need)}")
        if need:
            dk0 = {f: dijkstra(w, h, lambda x, y: cost_of[terr[y * w + x]], [cen[f]])[ky][kx] for f in fs}
            print("info foot distance to Knossos without the overlay: " + ", ".join(f"{f}={v:.0f}" for f, v in dk0.items()))
    spread = (max(dk.values()) - min(dk.values())) / max(dk.values())
    check(spread <= 0.05, f"homes are equally far from Knossos ({', '.join(f'{f}={v:.0f}' for f, v in dk.items())} tiles; spread {spread:.1%})")
    pol = [r for r in land if r["kind"] == "neutral_polis"]
    dp = {}
    for f in fs:
        dp[f] = min(dist[f][int(r["center"][1] / m["tile_m"])][int(r["center"][0] / m["tile_m"])] for r in pol)
    spread = (max(dp.values()) - min(dp.values())) / max(dp.values())
    check(spread <= 0.05, f"homes are equally far from their nearest neutral polis ({spread:.1%} spread)")
    # goods each faction would hold if it took every region it reaches in fewer region-hops
    # than any rival (ties split). Hops count land regions along the adjacency graph.
    def hops(src):
        d, frontier = {src: 0}, [src]
        while frontier:
            nxt = []
            for rid in frontier:
                for n in regions[rid]["neighbors"]:
                    if regions[n]["kind"] != "sea" and n not in d:
                        d[n] = d[rid] + 1
                        nxt.append(n)
            frontier = nxt
        return d
    hop = {f: hops(homes[f]["region"]) for f in fs}
    totals = {f: 0.0 for f in fs}
    for r in land:
        best = min(hop[f][r["id"]] for f in fs)
        win = [f for f in fs if hop[f][r["id"]] == best]
        for f in win:
            totals[f] += sum(r["goods"].values()) / len(win)
    spread = (max(totals.values()) - min(totals.values())) / max(totals.values())
    check(spread <= 0.05, f"goods in nearest regions are equal across factions ({', '.join(f'{f}={v:.1f}' for f, v in totals.items())}; spread {spread:.1%})")
    # monsters keep an equal distance from every home (Euclidean, metres)
    for mon in m["monsters"]:
        if mon["tier"] == "minor" or "position" not in mon:
            continue
        ds = [math.hypot(mon["position"][0] - homes[f]["capital"][0], mon["position"][1] - homes[f]["capital"][1]) for f in fs]
        spread = (max(ds) - min(ds)) / max(ds)
        if spread <= 0.05:
            check(True, f"{mon['id']} is equally far from every home ({spread:.1%} spread)")
            continue
        # off-centre monsters must have a mirror-image twin of the same tier and layer
        cx, cy = m["size_m"][0] / 2, m["size_m"][1] / 2
        twin = [o for o in m["monsters"] if o is not mon and "position" in o and o["tier"] == mon["tier"]
                and o["layer"] == mon["layer"]
                and abs((o["position"][0] - cx) + (mon["position"][0] - cx)) <= 2 * m["tile_m"]
                and abs(o["position"][1] - mon["position"][1]) <= 2 * m["tile_m"]]
        check(bool(twin), f"{mon['id']} is off-centre and has a mirror twin ({twin[0]['id'] if twin else 'none'})")
    # 4-fold mirror symmetry of the terrain classes
    # the mirror axis passes between tiles at x = CX = 96.0 and y = 64.0
    sym = all(terr[y * w + x] == terr[y * w + (w - 1 - x)] and terr[y * w + x] == terr[(h - 1 - y) * w + x]
              for y in range(h) for x in range(w))
    check(sym, "terrain is 4-fold mirror symmetric")
    # lanes join real regions and their ends are on the coast
    for lane in m["sea_lanes"]:
        check(lane["a"] in regions and lane["b"] in regions and lane["sea"] in regions, f"{lane['id']} joins defined regions")
        for p in (lane["waypoints"][0], lane["waypoints"][-1]):
            x, y = int(p[0] / m["tile_m"]), int(p[1] / m["tile_m"])
            check(terr[y * w + x] == 2, f"{lane['id']} endpoint is on a beach")
    # sail check: each lane's waypoints lie on water
    for lane in m["sea_lanes"]:
        pts = lane["waypoints"][1:-1]
        ok = all(types[terr[int(p[1] / m["tile_m"]) * w + int(p[0] / m["tile_m"])]]["sailable"] for p in pts)
        check(ok, f"{lane['id']} offshore waypoints are on water")


def main(paths):
    for p in paths:
        print(f"== {p}")
        m = json.load(open(p))
        if "terrain" in m:
            check_proto0(m)
        elif "layers" in m:
            check_crete(m, os.path.dirname(p))
        else:
            check(False, "unknown map format")
    print("FAILED" if fails else "all checks passed")
    return 1 if fails else 0


if __name__ == "__main__":
    sys.exit(main(sys.argv[1:] or [os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "..", "maps", "proto0.json")]))
