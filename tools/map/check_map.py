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

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from map_fairness import dijkstra, fairness, LIMIT, FOOT_COST  # noqa: E402

fails = 0


def check(ok, msg):
    global fails
    print(("ok   " if ok else "FAIL ") + msg)
    if not ok:
        fails += 1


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
        check(diff <= 0.12, f"starts are about equally far from the chokepoint ({ds['sparta']:.1f} vs {ds['thebes']:.1f} tiles, {diff:.1%} apart)")
    if "thebes" in m["starts"]:
        tx, ty = m["starts"]["thebes"]
        dt = dijkstra(w, h, walk, [(tx, ty)])
        near = [f for f in feats if f["type"] == "bronze_mine" and dt[f["y"]][f["x"]] <= 20]
        check(len(near) >= 2, f"{len(near)} bronze mines within 20 tiles of the Theban start")
    if "sparta" in m["starts"]:
        sx, sy = m["starts"]["sparta"]
        dsp = dijkstra(w, h, walk, [(sx, sy)])
        near_s = [f for f in feats if f["type"] == "bronze_mine" and dsp[f["y"]][f["x"]] <= 20]
        check(len(near_s) >= 2, f"{len(near_s)} bronze mines within 20 tiles of the Spartan start")
        # mines balance: the two nearest mines of each start are about equally far
        if "thebes" in m["starts"]:
            def two(d):
                v = sorted(d[f["y"]][f["x"]] for f in feats if f["type"] == "bronze_mine")[:2]
                return sum(v)
            a, b = two(dt), two(dsp)
            check(abs(a - b) / max(a, b) <= 0.15, f"two nearest mines are about equally far ({a:.1f} vs {b:.1f} tiles total)")
    # the ridge is impassable except the pass: closing the chokepoint row splits the starts
    if chokes and len(m["starts"]) >= 2:
        cy = chokes[0]["y"]
        sx, sy = m["starts"]["thebes"]
        ox, oy = m["starts"]["sparta"]
        dn = dijkstra(w, h, lambda x, y: None if y == cy else walk(x, y), [(sx, sy)])
        row = [x for x in range(w) if walk(x, cy)]
        check(dn[oy][ox] == math.inf and row == list(range(row[0], row[-1] + 1)) and chokes[0]["x"] in row,
              "the chokepoint is the only land route between the halves (one pass through the ridge)")
    # open area and cover per half (north = y < h/2 is Thebes, south is Sparta)
    area, cover = [0, 0], [0, 0]
    for y in range(h):
        for x in range(w):
            c = t[y][x]
            if leg[c].get("walkable"):
                area[y >= h // 2] += 1
            if leg[c].get("cover"):
                cover[y >= h // 2] += 1
    if max(area):
        sp = abs(area[0] - area[1]) / max(area)
        check(sp <= 0.10, f"walkable area per half within 10% ({area[0]} vs {area[1]} tiles, {sp:.1%} apart)")
    if max(cover):
        sp = abs(cover[0] - cover[1]) / max(cover)
        check(sp <= 0.20, f"cover (forest) per half within 20% ({cover[0]} vs {cover[1]} tiles, {sp:.1%} apart)")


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
    kx, ky = [int(v / m["tile_m"]) for v in regions["knossos"]["center"]]
    if ov is not None:
        # rivers must be real barriers: with fords closed too, at least two homes lose their way to Knossos
        nofd = dijkstra(w, h, lambda x, y: None if ov[y * w + x] == 3 else walk(x, y), [(kx, ky)])
        need = [f for f in fs if nofd[cen[f][1]][cen[f][0]] == math.inf]
        check(len(need) >= 2, f"{len(need)} homes need a ford to reach Knossos on foot: {', '.join(need)}")
    check(m.get("symmetry") == "none", "map declares symmetry none")
    # fairness: recompute from the base layers and compare with the recorded object
    fa = fairness(m, terr)
    rec = m.get("fairness")
    check(rec is not None, "map.json records a fairness object")
    if rec:
        check(rec.get("spreads") == fa["spreads"] and abs(rec.get("score", -1) - fa["score"]) < 1e-9
              and rec.get("values") == fa["values"],
              f"recorded fairness matches a recomputation (score {fa['score']:.3f}, seed {m.get('seed')})")
    for k, sp in fa["spreads"].items():
        vals = ", ".join(f"{a}={b:g}" for a, b in fa["values"][k].items())
        check(sp <= LIMIT, f"{k} spread {sp:.1%} <= {LIMIT:.0%} ({vals})")
    # distance from each home to each heroic/legend monster position, for the record
    for mon in m["monsters"]:
        if mon["tier"] != "minor" and "position" in mon:
            ds = [math.hypot(mon["position"][0] - homes[f]["capital"][0], mon["position"][1] - homes[f]["capital"][1]) for f in fs]
            print(f"info {mon['id']} distance from homes (m): " + ", ".join(f"{d:.0f}" for d in ds))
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


def check_monster_seeds(m):
    """Every monster with a route carries a decimal-string u64 base seed == splitmix64(map seed ^ fnv1a64(id))."""
    import seedutil
    if "seed" not in m:
        return  # proto0 has no routes
    for mo in m.get("monsters", []):
        if len(mo.get("route", [])) < 2:
            continue
        sd = mo.get("seed")
        ok = isinstance(sd, str) and sd.isdigit() and int(sd) < 1 << 64 and sd == str(int(sd))
        check(ok, f"monster {mo['id']}: seed is a canonical decimal-string u64")
        check(ok and sd == seedutil.monster_seed(m["seed"], mo["id"]),
              f"monster {mo['id']}: seed == splitmix64(map seed {m['seed']} ^ fnv1a64(id))")


def main(paths):
    for p in paths:
        print(f"== {p}")
        m = json.load(open(p))
        if "terrain" in m:
            check_proto0(m)
        elif m.get("id", "").startswith("troy"):
            import check_troy
            check_troy.check_troy(m, os.path.dirname(p), check)
        elif m.get("id", "").startswith("arcadia"):
            import check_arcadia
            check_arcadia.check_arcadia(m, os.path.dirname(p), check)
        elif m.get("id", "").startswith("archipelago"):
            import check_archipelago
            check_archipelago.check_archipelago(m, os.path.dirname(p), check)
        elif "layers" in m:
            check_crete(m, os.path.dirname(p))
        else:
            check(False, "unknown map format")
        check_monster_seeds(m)
        if os.path.exists(os.path.join(os.path.dirname(p), "sites.json")):
            from check_sites import check_sites
            check_sites(m, os.path.dirname(p), check)
    print("FAILED" if fails else "all checks passed")
    return 1 if fails else 0


if __name__ == "__main__":
    sys.exit(main(sys.argv[1:] or [os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "..", "maps", "proto0.json")]))
