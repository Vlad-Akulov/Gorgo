"""Checks and fairness scoring for the Plain of Troy setting (maps/troy_proto/).

Shared by gen_troy.py (candidate search) and check_map.py (dispatch on map id), so the
generator and the checker compute identical numbers. Self-contained on purpose: it
carries its own 8-neighbour Dijkstra and does not import map_fairness.

Foot rules: terrain costs as in Crete, plus the overlay (0 none, 1 river, 2 road,
3 ford, 4 cliff or wall). Rivers (1) and cliffs/walls (4) block; roads and fords walk.
"""
import hashlib
import heapq
import math
import os

LIMIT = 0.12
GATE_ON_WALL_M = 0.5     # a gate position must lie this close to the wall polygon
SERPENT_HOME_M = 600.0
SERPENT_OFFSHORE_M = 400.0
FOOT = {0: None, 1: None, 2: 1.0, 3: 1.0, 4: 1.3, 5: 1.6, 6: 3.0}
SQ2 = math.sqrt(2)
DIRS = [(-1, -1), (0, -1), (1, -1), (-1, 0), (1, 0), (-1, 1), (0, 1), (1, 1)]


def cost_grid(terr, ov, w, h, open_fords=True, gates=()):
    """Flat list of per-tile entry costs, -1.0 where foot units cannot go."""
    g = []
    for i in range(w * h):
        c = FOOT[terr[i]]
        o = ov[i] if ov is not None else 0
        if c is None or o in (1, 4) or (o == 3 and not open_fords):
            g.append(-1.0)
        else:
            g.append(c)
    for (x, y) in gates:
        g[y * w + x] = -1.0
    return g


def dijkstra(w, h, grid, sources, parent=None):
    """Flat distance list. No corner cutting. parent (list) receives predecessor indices."""
    inf = math.inf
    dist = [inf] * (w * h)
    pq = []
    for (x, y) in sources:
        dist[y * w + x] = 0.0
        pq.append((0.0, y * w + x))
    heapq.heapify(pq)
    while pq:
        d, i = heapq.heappop(pq)
        if d > dist[i]:
            continue
        x, y = i % w, i // w
        for dx, dy in DIRS:
            nx, ny = x + dx, y + dy
            if nx < 0 or ny < 0 or nx >= w or ny >= h:
                continue
            j = ny * w + nx
            c = grid[j]
            if c < 0:
                continue
            if dx and dy and (grid[y * w + nx] < 0 or grid[ny * w + x] < 0):
                continue
            nd = d + c * (SQ2 if dx and dy else 1.0)
            if nd < dist[j]:
                dist[j] = nd
                if parent is not None:
                    parent[j] = i
                heapq.heappush(pq, (nd, j))
    return dist


def spread(vals):
    vals = list(vals)
    mx = max(vals)
    return (mx - min(vals)) / mx if mx > 0 else 0.0


def near_dist(dist, w, h, p, tm):
    """Distance at a metre position; blocked tiles (a river lair) use their best 3x3 neighbour."""
    x, y = int(p[0] / tm), int(p[1] / tm)
    best = math.inf
    for dx in (-1, 0, 1):
        for dy in (-1, 0, 1):
            nx, ny = x + dx, y + dy
            if 0 <= nx < w and 0 <= ny < h:
                best = min(best, dist[ny * w + nx])
    return best


def fairness(m, terr, ov):
    w, h = m["size_tiles"]
    tm = m["tile_m"]
    regions = {r["id"]: r for r in m["regions"]}
    homes = m["homes"]
    fs = list(homes)
    grid = cost_grid(terr, ov, w, h)
    dist = {f: dijkstra(w, h, grid, [(int(homes[f]["capital"][0] / tm), int(homes[f]["capital"][1] / tm))])
            for f in fs}
    land = [r for r in regions.values() if r["kind"] not in ("sea", "island_city")]
    reach = all(near_dist(dist[f], w, h, r["center"], tm) < math.inf for f in fs for r in land)
    troy = regions["troy"]["center"]
    cities = [r for r in land if r["kind"] == "neutral_city"]
    lairs = [x["position"] for x in m["monsters"] if x.get("layer") == "surface"]
    v = {}
    v["troy_path"] = {f: near_dist(dist[f], w, h, troy, tm) for f in fs}
    v["city_path"] = {f: min(near_dist(dist[f], w, h, c["center"], tm) for c in cities) for f in fs}
    v["lair_path"] = {f: min(near_dist(dist[f], w, h, p, tm) for p in lairs) for f in fs}

    # goods of the four nearest other land regions by foot distance (own region excluded)
    totals = {}
    for f in fs:
        ds = sorted((near_dist(dist[f], w, h, r["center"], tm), r["id"]) for r in land if r["id"] != homes[f]["region"])
        totals[f] = float(sum(sum(regions[rid]["goods"].values()) for _, rid in ds[:4]))
    v["goods_nearest"] = totals
    mons = [x for x in m["monsters"] if x["tier"] in ("heroic", "legend") and "position" in x]
    v["monster_mean_m"] = {f: sum(math.hypot(x["position"][0] - homes[f]["capital"][0],
                                             x["position"][1] - homes[f]["capital"][1]) for x in mons) / len(mons)
                           for f in fs}
    v["home_area_tiles"] = {f: float(regions[homes[f]["region"]]["tiles"]) for f in fs}
    sp = {k: spread(d.values()) for k, d in v.items()}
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


def check_troy(m, base, check):
    """check(ok, msg) is check_map's reporter."""
    w, h = m["size_tiles"]
    tm = m["tile_m"]
    data = {}
    for k, v in m["layers"].items():
        b = open(os.path.join(base, v["file"]), "rb").read()
        data[k] = b
        check(len(b) == w * h and hashlib.sha256(b).hexdigest() == v["sha256"], f"layer {k}: size and sha256 match")
    terr, reg = data["terrain"], data["region"]
    types = {t["id"]: t for t in m["terrain_types"]}
    regions = {r["id"]: r for r in m["regions"]}
    check(set(reg) <= {r["index"] for r in m["regions"]}, "every region tile uses a defined region index")
    check(all(r["id"] in regions[n]["neighbors"] for r in regions.values() for n in r["neighbors"]),
          "region adjacency is symmetric")
    ov = open(os.path.join(base, "overlay.bin"), "rb").read()
    check(len(ov) == w * h and set(ov) <= {0, 1, 2, 3, 4}, "overlay.bin has one value 0..4 per tile")
    check(all(FOOT[terr[i]] is not None for i, v in enumerate(ov) if v), "overlay features lie on land")
    check(m.get("symmetry") == "none", "map declares symmetry none")
    sim = mirror_similarity(terr, w, h)
    check(sim < 0.80, f"terrain is not a mirror or half-turn of itself (best match {sim:.1%})")

    def tile(p):
        return int(p[0] / tm), int(p[1] / tm)

    def walkable(p):
        x, y = tile(p)
        return 0 <= x < w and 0 <= y < h and FOOT[terr[y * w + x]] is not None and ov[y * w + x] not in (1, 4)

    homes = m["homes"]
    fs = list(homes)
    check(set(fs) == set(m["factions"]), "four homes, one per faction")
    for f in ("athens", "argo"):
        check(regions[homes[f]["region"]]["coastal"], f"{f} home region has a coast")
        hx, hy = tile(homes[f]["harbor"])
        check(terr[hy * w + hx] == 2, f"{f} harbor is on a beach")
    grid = cost_grid(terr, ov, w, h)
    dist = {f: dijkstra(w, h, grid, [tile(homes[f]["capital"])]) for f in fs}
    check(all(walkable(homes[f]["capital"]) for f in fs), "home capitals are on walkable land")
    land = [r for r in regions.values() if r["kind"] not in ("sea", "island_city")]
    for r in land:
        check(all(near_dist(dist[f], w, h, r["center"], tm) < math.inf for f in fs),
              f"{r['id']} reachable on foot from every home (through fords and gates)")
    # rivers and walls are real barriers: with fords shut every home loses Troy; with gates shut too
    S = m["siege"]
    tc = tile(S["center"])
    gate_tiles = [tile(g["position"]) for g in S["gates"]]
    nofd = dijkstra(w, h, cost_grid(terr, ov, w, h, open_fords=False), [tc])
    need = [f for f in fs if near_dist(nofd, w, h, homes[f]["capital"], tm) == math.inf]
    check(len(need) >= 2, f"{len(need)} homes need a ford to reach Troy on foot: {', '.join(need)}")
    shut = dijkstra(w, h, cost_grid(terr, ov, w, h, gates=_gate_cells(S, tm, w)), [tile(homes[fs[0]]["capital"])])
    check(shut[tc[1] * w + tc[0]] == math.inf, "with the gates shut the walls seal Troy off from every side")
    check(ov.count(3) >= 3, f"{ov.count(3)} ford tiles (three fords of 3 columns expected)")
    # siege object
    check(len(S["gates"]) == 3, "the walls have exactly 3 gates")
    for g in S["gates"]:
        check(walkable(g["position"]), f"gate {g['id']} is on walkable land")
        check(walkable(g["approach"]), f"gate {g['id']} approach is on walkable land")
    poly = S["walls"]["polygon"]
    for g in S["gates"]:
        d, tang = _poly_dist(poly, g["position"])
        check(d <= GATE_ON_WALL_M, f"gate {g['id']} lies on the wall polygon (off by {d:.2f} m, limit {GATE_ON_WALL_M})")
        gt = tile(g["position"])
        check(ov[gt[1] * w + gt[0]] == 2, f"gate {g['id']} tile {tuple(gt)} is overlay 2 (gate)")
        cells = {tuple(c) for c in g["tiles"]}
        check(tuple(gt) in cells and all(ov[c[1] * w + c[0]] == 2 for c in cells), f"gate {g['id']} cells are all overlay 2 and include its tile")
        # the wall continues on both sides: wall tiles (4) touch the gate cells, one set ahead of the
        # gate point along the wall and one set behind it
        side = {1: 0, -1: 0}
        for (cx, cy) in cells:
            for dx, dy in DIRS:
                nx, ny = cx + dx, cy + dy
                if (nx, ny) not in cells and 0 <= nx < w and 0 <= ny < h and ov[ny * w + nx] == 4:
                    dot = ((nx + .5) * tm - g["position"][0]) * tang[0] + ((ny + .5) * tm - g["position"][1]) * tang[1]
                    side[1 if dot > 0 else -1] += 1
        for sgn in (1, -1):
            check(side[sgn] > 0, f"gate {g['id']}: a wall tile (4) flanks the gate cells along the wall ({sgn:+d})")
    check(len(poly) >= 12 and all(0 <= p[0] < w * tm and 0 <= p[1] < h * tm for p in poly), "wall polygon is inside the map")
    wall_n = sum(1 for v in ov if v == 4)
    check(wall_n == S["walls"]["tiles"], f"wall tile count matches overlay ({wall_n})")
    check(all(FOOT[terr[i]] is not None for i, v in enumerate(ov) if v == 4), "wall tiles lie on walkable land")
    check(all(regions["troy"]["index"] == reg[i] for i, v in enumerate(ov) if v == 4), "every wall tile is in the Troy region")
    t = S["timer"]
    check(t["fall_tick"] == t["season_ticks"] * t["fall_after_seasons"] > 0, "siege timer: fall_tick = season_ticks x seasons")
    check(all(0 < s < t["fall_tick"] for s in t["breach_stages_tick"]), "siege breach stages fall before the walls do")
    check(S["prize"]["kleos"] > 0 and S["prize"]["holder_rule"], "the prize and its holder rule are defined")
    check(S["region"] in regions and regions[S["region"]]["kind"] == "siege_city", "siege region is the Troy city region")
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
    check(tiers.get("legend") == 1 and 2 <= tiers.get("heroic", 0) <= 3 and 3 <= tiers.get("minor", 0) <= 4,
          f"monster tiers: {tiers}")
    for x in m["monsters"]:
        if x.get("layer") == "sea":
            check(types[terr[tile(x["position"])[1] * w + tile(x["position"])[0]]]["sailable"], f"{x['id']} lair is on water")
        elif x.get("layer") == "surface":
            xx, yy = tile(x["position"])
            check(FOOT[terr[yy * w + xx]] is not None, f"{x['id']} lair is on land")
        for p in x.get("route", []):
            check(walkable(p), f"{x['id']} route point is on walkable ground") if not walkable(p) else None
    # lanes
    for lane in m["sea_lanes"]:
        check(lane["a"] in regions and lane["b"] in regions and lane["sea"] in regions, f"{lane['id']} joins defined regions")
        for p in (lane["waypoints"][0], lane["waypoints"][-1]):
            x, y = tile(p)
            check(terr[y * w + x] == 2, f"{lane['id']} endpoint is on a beach")
        ok = all(types[terr[tile(p)[1] * w + tile(p)[0]]]["sailable"] for p in lane["waypoints"][1:-1])
        check(ok, f"{lane['id']} offshore waypoints are on water")
    keep = [(f, "capital", homes[f]["capital"]) for f in fs] + [(f, "harbor", homes[f]["harbor"]) for f in fs if homes[f].get("harbor")]
    for x in m["monsters"]:
        if x.get("species") == "sea_serpent":
            px, py = tile(x["position"])
            near = min((math.hypot(x["position"][0] - p[0], x["position"][1] - p[1]), f"{f} {k}") for f, k, p in keep)
            check(near[0] >= SERPENT_HOME_M, f"{x['id']} is {near[0]:.0f} m from the nearest home capital/harbor ({near[1]}), >= {SERPENT_HOME_M:.0f}")
            off = min((math.hypot((i + .5) * tm - x["position"][0], (j + .5) * tm - x["position"][1])
                       for j in range(max(0, py - 30), min(h, py + 31)) for i in range(max(0, px - 30), min(w, px + 31))
                       if not types[terr[j * w + i]]["sailable"]), default=30.0 * tm)
            check(terr[py * w + px] == 0 and off >= SERPENT_OFFSHORE_M,
                  f"{x['id']} is in deep water {off:.0f} m from the nearest non-sea tile, >= {SERPENT_OFFSHORE_M:.0f}")
    for mon in m["monsters"]:
        if mon["tier"] != "minor" and "position" in mon:
            ds = [math.hypot(mon["position"][0] - homes[f]["capital"][0], mon["position"][1] - homes[f]["capital"][1]) for f in fs]
            print(f"info {mon['id']} distance from homes (m): " + ", ".join(f"{d:.0f}" for d in ds))


def _gate_cells(S, tm, w):
    """Tiles that make up each gate opening (recorded in the siege object)."""
    return [tuple(c) for g in S["gates"] for c in g["tiles"]]


def _poly_dist(poly, pt):
    """(distance in metres from pt to the closed polygon, unit tangent of the nearest edge)."""
    best = None
    for k in range(len(poly)):
        ax, ay = poly[k]
        bx, by = poly[(k + 1) % len(poly)]
        dx, dy = bx - ax, by - ay
        L2 = dx * dx + dy * dy
        t = max(0.0, min(1.0, ((pt[0] - ax) * dx + (pt[1] - ay) * dy) / L2)) if L2 else 0.0
        d = math.hypot(ax + t * dx - pt[0], ay + t * dy - pt[1])
        if best is None or d < best[0]:
            L = math.sqrt(L2) or 1.0
            best = (d, (dx / L, dy / L))
    return best
