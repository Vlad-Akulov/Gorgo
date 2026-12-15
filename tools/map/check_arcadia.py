"""Checks and fairness scoring for the Arcadia setting (maps/arcadia_proto/).

Shared by gen_arcadia.py (candidate search) and check_map.py (dispatch on map id). Uses
map_fairness.dijkstra_flat read-only for the foot-path searches. Landlocked: no sea, one lake.

Foot rules as Crete/Troy: terrain costs, overlay 1 river and 4 cliff block, 2 road and 3 ford walk.
Terrain ids: 0 lake_deep, 1 lake_shallow (both sailable, not walkable), 2 shore (marsh), 3 plain,
4 forest, 5 hill, 6 mountain.
"""
import hashlib
import math
import os
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import map_fairness as mf  # noqa: E402

LIMIT = 0.12
FOOT = {0: None, 1: None, 2: 1.0, 3: 1.0, 4: 1.3, 5: 1.6, 6: 3.0}
MIN_MONSTER_M = 400


def padded_grid(terr, ov, w, h, open_fords=True):
    rows = []
    for y in range(h):
        row = []
        for x in range(w):
            i = y * w + x
            c = FOOT[terr[i]]
            o = ov[i]
            if o in (1, 4) or (o == 3 and not open_fords):
                c = None
            row.append(c)
        rows.append(row)
    return mf.pad_grid(w, h, rows)


def foot_dist(w, h, grid, tile):
    return mf.dijkstra_flat(w, h, grid, [(tile[1] + 1) * (w + 2) + tile[0] + 1])


def near_dist(dist, w, h, p, tm):
    """Distance at a metre position; blocked tiles use their best 3x3 neighbour."""
    x, y = int(p[0] / tm), int(p[1] / tm)
    best = math.inf
    for dx in (-1, 0, 1):
        for dy in (-1, 0, 1):
            nx, ny = x + dx, y + dy
            if 0 <= nx < w and 0 <= ny < h:
                best = min(best, dist[(ny + 1) * (w + 2) + nx + 1])
    return best


def fairness(m, terr, ov):
    w, h = m["size_tiles"]
    tm = m["tile_m"]
    regions = {r["id"]: r for r in m["regions"]}
    homes = m["homes"]
    fs = list(homes)
    grid = padded_grid(terr, ov, w, h)
    dist = {f: foot_dist(w, h, grid, (int(homes[f]["capital"][0] / tm), int(homes[f]["capital"][1] / tm)))
            for f in fs}
    land = [r for r in regions.values() if r["kind"] != "lake"]
    reach = all(near_dist(dist[f], w, h, r["center"], tm) < math.inf for f in fs for r in land)
    centre = [r for r in land if r["kind"] == "centre_city"][0]
    cities = [r for r in land if r["kind"] == "neutral_city"]
    lairs = [x["position"] for x in m["monsters"] if x.get("layer") == "surface"]
    nd = lambda f, p: near_dist(dist[f], w, h, p, tm)
    v = {}
    v["centre_path"] = {f: nd(f, centre["center"]) for f in fs}
    v["city_path"] = {f: min(nd(f, c["center"]) for c in cities) for f in fs}
    v["lair_path"] = {f: min(nd(f, p) for p in lairs) for f in fs}
    totals = {}
    for f in fs:
        ds = sorted((nd(f, r["center"]), r["id"]) for r in land if r["id"] != homes[f]["region"])
        totals[f] = float(sum(sum(regions[rid]["goods"].values()) for _, rid in ds[:4]))
    v["goods_nearest"] = totals
    mons = [x for x in m["monsters"] if x["tier"] in ("heroic", "legend") and "position" in x]
    v["monster_mean_m"] = {f: sum(math.hypot(x["position"][0] - homes[f]["capital"][0],
                                             x["position"][1] - homes[f]["capital"][1]) for x in mons) / len(mons)
                           for f in fs}
    v["home_area_tiles"] = {f: float(regions[homes[f]["region"]]["tiles"]) for f in fs}
    sp = {k: mf.spread(d.values()) for k, d in v.items()}
    for k in v:
        v[k] = {a: round(b, 3) for a, b in v[k].items()}
    sp = {k: round(s, 4) for k, s in sp.items()}
    score = round(sum(sp.values()), 4)
    return dict(values=v, spreads=sp, score=score, limit=LIMIT, reachable=reach,
                ok=reach and all(s <= LIMIT for s in sp.values()))


def mirror_similarity(terr, w, h):
    """Fraction of tiles equal under the best of: horizontal flip, vertical flip, 180 degree turn."""
    best = 0.0
    for fx, fy in ((1, 0), (0, 1), (1, 1)):
        same = 0
        for y in range(h):
            yy = h - 1 - y if fy else y
            for x in range(w):
                xx = w - 1 - x if fx else x
                same += terr[y * w + x] == terr[yy * w + xx]
        best = max(best, same / (w * h))
    return best


def check_arcadia(m, base, check):
    """check(ok, msg) is check_map's reporter."""
    w, h = m["size_tiles"]
    tm = m["tile_m"]
    data = {}
    for k, v in m["layers"].items():
        b = open(os.path.join(base, v["file"]), "rb").read()
        data[k] = b
        check(len(b) == w * h and hashlib.sha256(b).hexdigest() == v["sha256"], f"layer {k}: size and sha256 match")
    terr, reg = data["terrain"], data["region"]
    ovd = m["overlay"]
    ov = open(os.path.join(base, ovd["file"]), "rb").read()
    check(len(ov) == w * h and hashlib.sha256(ov).hexdigest() == ovd["sha256"] and set(ov) <= {0, 1, 2, 3, 4},
          "overlay.bin: size, sha256, values 0..4")
    types = {t["id"]: t for t in m["terrain_types"]}
    regions = {r["id"]: r for r in m["regions"]}
    check(set(reg) <= {r["index"] for r in m["regions"]}, "every region tile uses a defined region index")
    check(all(r["id"] in regions[n]["neighbors"] for r in regions.values() for n in r["neighbors"]),
          "region adjacency is symmetric")
    check(all(FOOT[terr[i]] is not None for i, v in enumerate(ov) if v), "overlay features lie on land")
    check(m.get("symmetry") == "none", "map declares symmetry none")
    sim = mirror_similarity(terr, w, h)
    check(sim < 0.80, f"terrain is not a mirror or half-turn of itself (best match {sim:.1%})")
    check(not any("sea" in t["name"] for t in m["terrain_types"]) and "sea_lanes" not in m,
          "landlocked: no sea terrain and no sea lanes")
    # exactly one water body (the lake), 4-connected
    water = [i for i in range(w * h) if terr[i] <= 1]
    seen, st = {water[0]}, [water[0]]
    while st:
        i = st.pop()
        x, y = i % w, i // w
        for nx, ny in ((x + 1, y), (x - 1, y), (x, y + 1), (x, y - 1)):
            j = ny * w + nx
            if 0 <= nx < w and 0 <= ny < h and terr[j] <= 1 and j not in seen:
                seen.add(j)
                st.append(j)
    check(len(seen) == len(water) and len(water) > 800, f"water is one lake ({len(water)} tiles)")

    def tile(p):
        return int(p[0] / tm), int(p[1] / tm)

    def walkable(p):
        x, y = tile(p)
        return 0 <= x < w and 0 <= y < h and FOOT[terr[y * w + x]] is not None and ov[y * w + x] not in (1, 4)

    homes = m["homes"]
    fs = list(homes)
    check(set(fs) == set(m["factions"]), "four homes, one per faction")
    for f in ("athens", "argo"):
        hx, hy = tile(homes[f]["harbor"])
        check(terr[hy * w + hx] == 2, f"{f} harbor is on the lake shore")
        check(any(terr[(hy + dy) * w + hx + dx] <= 1 for dx in range(-3, 4) for dy in range(-3, 4)
                  if 0 <= hy + dy < h and 0 <= hx + dx < w), f"{f} harbor is within 3 tiles of the lake")
    for f in ("sparta", "thebes"):
        check(homes[f]["harbor"] is None, f"{f} is a highland home (no harbor)")
    grid = padded_grid(terr, ov, w, h)
    dist = {f: foot_dist(w, h, grid, tile(homes[f]["capital"])) for f in fs}
    check(all(walkable(homes[f]["capital"]) for f in fs), "home capitals are on walkable land")
    land = [r for r in regions.values() if r["kind"] != "lake"]
    for r in land:
        check(all(near_dist(dist[f], w, h, r["center"], tm) < math.inf for f in fs),
              f"{r['id']} reachable on foot from every home (through fords)")
    # rivers are real barriers with fords; the gorge has cliffs
    centre = regions["megalopolis"]["center"]
    nofd = foot_dist(w, h, padded_grid(terr, ov, w, h, open_fords=False), tile(centre))
    need = [f for f in fs if near_dist(nofd, w, h, homes[f]["capital"], tm) == math.inf]
    check(len(need) >= 2, f"{len(need)} homes need a ford to reach Megalopolis on foot: {', '.join(need)}")
    check(len(m["fords"]) >= 3 and ov.count(3) >= 9, f"{len(m['fords'])} fords, {ov.count(3)} ford tiles")
    check(ov.count(1) >= 200 and ov.count(4) >= 20, f"rivers ({ov.count(1)} tiles) and gorge cliffs ({ov.count(4)} tiles)")
    check(all(r["tiles"] > 0 for r in m["rivers"]), "both rivers (Ladon, Alpheus) have tiles")
    # fairness
    fa = fairness(m, terr, ov)
    rec = m.get("fairness")
    check(rec is not None, "map.json records a fairness object")
    if rec:
        check(rec.get("spreads") == fa["spreads"] and abs(rec.get("score", -1) - fa["score"]) < 1e-9
              and rec.get("values") == fa["values"],
              f"recorded fairness matches a recomputation (score {fa['score']:.3f}, seed {m.get('seed')})")
    for k, sp in fa["spreads"].items():
        vals = ", ".join(f"{a}={b:g}" for a, b in fa["values"][k].items())
        check(sp <= LIMIT, f"{k} spread {sp:.1%} <= {LIMIT:.0%} ({vals})")
    # monsters
    tiers = {}
    for x in m["monsters"]:
        tiers[x["tier"]] = tiers.get(x["tier"], 0) + 1
    check(tiers.get("legend") == 1 and tiers.get("heroic") == 3 and 3 <= tiers.get("minor", 0) <= 4,
          f"monster tiers: {tiers}")
    for x in m["monsters"]:
        pts = [x["position"]] + list(x.get("route", []))
        check(all(walkable(p) for p in pts), f"{x['id']} lair and route are on walkable ground")
        dmin = min(math.hypot(p[0] - homes[f]["capital"][0], p[1] - homes[f]["capital"][1]) for p in pts for f in fs)
        check(dmin >= MIN_MONSTER_M, f"{x['id']} is at least {MIN_MONSTER_M} m from every home (nearest {dmin:.0f} m)")
        if x.get("route"):
            check(x.get("route_closed") is True and len(x["route"]) >= 4, f"{x['id']} has a closed route loop")
    # lake lanes (ferries) and rule object
    for lane in m["lake_lanes"]:
        check(lane["a"] in regions and lane["b"] in regions and lane["lake"] in regions, f"{lane['id']} joins defined regions")
        for p in (lane["waypoints"][0], lane["waypoints"][-1]):
            x, y = tile(p)
            check(terr[y * w + x] == 2, f"{lane['id']} endpoint is on the shore")
        ok = all(types[terr[tile(p)[1] * w + tile(p)[0]]]["sailable"] for p in lane["waypoints"][1:-1])
        check(ok, f"{lane['id']} offshore waypoints are on water")
    ends = {(l["a"], l["b"]) for l in m["lake_lanes"]}
    check(("home_athens", "home_argo") in ends, "a ferry lane joins the Athens and Argo homes")
    rl = m.get("rules")
    check(bool(rl) and rl.get("guess") is True and rl.get("id"), "rules object present and marked as a guess")
    for k in ("shrines", "mines"):
        check(len(m[k]) >= 2 and all(walkable(p["position"]) for p in m[k]), f"{k}: positions on walkable ground")
    for mon in m["monsters"]:
        if mon["tier"] != "minor" and "position" in mon:
            ds = [math.hypot(mon["position"][0] - homes[f]["capital"][0], mon["position"][1] - homes[f]["capital"][1]) for f in fs]
            print(f"info {mon['id']} distance from homes (m): " + ", ".join(f"{d:.0f}" for d in ds))
