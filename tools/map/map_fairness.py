"""Fairness scoring shared by gen_crete.py (candidate search) and check_map.py (staleness check).

Pure functions of the map document (regions, homes, monsters) and the terrain layer, so
the generator and the checker compute identical numbers.
"""
import heapq
import math

LIMIT = 0.12
FOOT_COST = {0: None, 1: None, 2: 1.0, 3: 1.0, 4: 1.3, 5: 1.6, 6: 3.0}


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


def spread(vals):
    vals = list(vals)
    mx = max(vals)
    return (mx - min(vals)) / mx if mx > 0 else 0.0


def fairness(m, terr):
    """Return dict(values=..., spreads=..., score=..., ok=..., reachable=...)."""
    w, h = m["size_tiles"]
    tm = m["tile_m"]
    regions = {r["id"]: r for r in m["regions"]}
    homes = m["homes"]
    fs = list(homes)
    land = [r for r in regions.values() if r["kind"] != "sea"]

    def tile(p):
        return int(p[0] / tm), int(p[1] / tm)
    grid = [[FOOT_COST[terr[y * w + x]] for x in range(w)] for y in range(h)]
    cen = {f: tile(homes[f]["capital"]) for f in fs}
    dist = {f: dijkstra(w, h, lambda x, y: grid[y][x], [cen[f]]) for f in fs}

    reach = all(dist[fs[0]][cen[g][1]][cen[g][0]] < math.inf for g in fs[1:])
    for r in land:
        x, y = tile(r["center"])
        if not all(dist[f][y][x] < math.inf for f in fs):
            reach = False

    def at(f, rid):
        x, y = tile(regions[rid]["center"])
        return dist[f][y][x]
    mtn = [r["id"] for r in land if r["kind"] == "mountain"]
    pol = [r["id"] for r in land if r["kind"] == "neutral_polis"]
    v = {}
    v["knossos_path"] = {f: at(f, "knossos") for f in fs}
    v["polis_path"] = {f: min(at(f, p) for p in pol) for f in fs}
    v["mountain_path"] = {f: min(at(f, p) for p in mtn) for f in fs}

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
        best = min(hop[f].get(r["id"], 99) for f in fs)
        win = [f for f in fs if hop[f].get(r["id"], 99) == best]
        for f in win:
            totals[f] += sum(r["goods"].values()) / len(win)
    v["goods_nearest"] = totals
    # distance (m, straight line) from each home to every heroic/legend monster with a fixed position;
    # the figure compared is each home's mean over those monsters
    mons = [x for x in m["monsters"] if x["tier"] in ("heroic", "legend") and "position" in x]
    v["monster_mean_m"] = {f: sum(math.hypot(x["position"][0] - homes[f]["capital"][0],
                                             x["position"][1] - homes[f]["capital"][1]) for x in mons) / len(mons)
                           for f in fs}
    v["home_area_tiles"] = {f: float(regions[homes[f]["region"]]["tiles"]) for f in fs}
    v["polis_area_tiles"] = {p: float(regions[p]["tiles"]) for p in pol}
    sp = {k: spread(d.values()) for k, d in v.items()}
    for k in v:
        v[k] = {a: round(b, 3) for a, b in v[k].items()}
    sp = {k: round(s, 4) for k, s in sp.items()}
    score = round(sum(sp.values()), 4)
    return dict(values=v, spreads=sp, score=score, limit=LIMIT, reachable=reach,
                ok=reach and all(s <= LIMIT for s in sp.values()))
