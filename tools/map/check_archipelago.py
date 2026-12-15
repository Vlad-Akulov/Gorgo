"""Checks, fairness scoring and the storm schedule for the Archipelago setting (maps/archipelago_proto/).

Shared by gen_archipelago.py (candidate search) and check_map.py (dispatch on map id), so the
generator and the checker compute identical numbers. Foot rules come from check_troy (same
terrain ids, same overlay values); sea rules are here: free sailing over deep and shallow water,
8 neighbours, no corner cutting, one tile = 16 m.

Terrain ids: 0 deep_sea, 1 shallow_sea, 2 beach, 3 plain, 4 forest, 5 hill, 6 mountain.
"""
import hashlib
import heapq
import math
import os
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import check_troy as ct  # noqa: E402
import seedutil  # noqa: E402

LIMIT = 0.12
HEROIC_HOME_M = 600.0       # heroic sea monsters keep this far from every home harbor and capital
HEROIC_OFFSHORE_M = 400.0   # and this far from any land tile (as Troy)
SEASONS = ["spring", "summer", "autumn", "winter"]
SEASON_TICKS = 21600        # 6 minutes at 60 Hz, as the Troy siege timer
STORM_SEASONS = 16
LAND_PENALTY = 2.0          # monster on land: sea cost to its nearest water tile plus 2x the walk in metres
SQ2 = math.sqrt(2)


# ---------------------------------------------------------------------------------------- sea
def sea_dist(terr, w, h, sources):
    """Distance in tiles over sailable tiles (8 neighbours, no corner cutting) from tiles `sources`."""
    pw = w + 2
    ok = bytearray((w + 2) * (h + 2))
    for y in range(h):
        row = (y + 1) * pw + 1
        for x in range(w):
            if terr[y * w + x] <= 1:
                ok[row + x] = 1
    inf = math.inf
    dist = [inf] * ((w + 2) * (h + 2))
    pq = []
    for (x, y) in sources:
        i = (y + 1) * pw + x + 1
        dist[i] = 0.0
        pq.append((0.0, i))
    heapq.heapify(pq)
    nb = ((1, 1.0, 0), (-1, 1.0, 0), (pw, 1.0, 0), (-pw, 1.0, 0))
    dg = ((pw + 1, 1, pw), (pw - 1, -1, pw), (-pw + 1, 1, -pw), (-pw - 1, -1, -pw))
    while pq:
        d, i = heapq.heappop(pq)
        if d > dist[i]:
            continue
        for o, c, _ in nb:
            j = i + o
            if ok[j] and d + 1.0 < dist[j]:
                dist[j] = d + 1.0
                heapq.heappush(pq, (d + 1.0, j))
        for o, ax, ay in dg:
            j = i + o
            if ok[j] and ok[i + ax] and ok[i + ay] and d + SQ2 < dist[j]:
                dist[j] = d + SQ2
                heapq.heappush(pq, (d + SQ2, j))
    out = [inf] * (w * h)
    for y in range(h):
        out[y * w:(y + 1) * w] = dist[(y + 1) * pw + 1:(y + 1) * pw + 1 + w]
    return out


def water_nbrs(terr, w, h, x, y):
    return [(x + dx, y + dy) for dx, dy in ((1, 0), (-1, 0), (0, 1), (0, -1))
            if 0 <= x + dx < w and 0 <= y + dy < h and terr[(y + dy) * w + x + dx] <= 1]


def harbor_dist(terr, w, h, tile):
    """Sea distance map (tiles) from a harbor beach tile."""
    return sea_dist(terr, w, h, water_nbrs(terr, w, h, tile[0], tile[1]))


def monster_cost(dist, terr, w, h, p, tm):
    """Metres of sea path from a home to a monster: its own tile if on water, else the nearest water
    tile within 8 tiles plus LAND_PENALTY times the straight walk."""
    x, y = int(p[0] / tm), int(p[1] / tm)
    if terr[y * w + x] <= 1:
        return dist[y * w + x] * tm
    best = math.inf
    for dy in range(-8, 9):
        for dx in range(-8, 9):
            nx, ny = x + dx, y + dy
            if 0 <= nx < w and 0 <= ny < h and terr[ny * w + nx] <= 1 and dist[ny * w + nx] < math.inf:
                best = min(best, dist[ny * w + nx] * tm + LAND_PENALTY * math.hypot(dx, dy) * tm)
    return best


def region_coast_dist(dist, terr, reg, w, h, ridx):
    """Smallest sea distance (tiles) from a map over the water tiles next to region ridx."""
    best = math.inf
    for y in range(h):
        for x in range(w):
            if reg[y * w + x] == ridx and terr[y * w + x] >= 2:
                for nx, ny in water_nbrs(terr, w, h, x, y):
                    best = min(best, dist[ny * w + nx])
    return best


def coast_tables(terr, reg, w, h, ridxs):
    """{region index: [water tile indices next to it]} in one pass."""
    out = {r: set() for r in ridxs}
    for y in range(h):
        for x in range(w):
            r = reg[y * w + x]
            if r in out and terr[y * w + x] >= 2:
                for nx, ny in water_nbrs(terr, w, h, x, y):
                    out[r].add(ny * w + nx)
    return {r: sorted(s) for r, s in out.items()}


def fairness(m, terr, reg, dists=None):
    w, h = m["size_tiles"]
    tm = m["tile_m"]
    regions = {r["id"]: r for r in m["regions"]}
    homes = m["homes"]
    fs = list(homes)
    isl = [r for r in m["regions"] if r["kind"] != "sea"]
    tab = coast_tables(terr, reg, w, h, {r["index"] for r in isl})
    if dists is None:
        dists = {f: harbor_dist(terr, w, h, (int(homes[f]["harbor"][0] / tm), int(homes[f]["harbor"][1] / tm))) for f in fs}
    center = [r for r in isl if r["kind"] == "legend_island"][0]
    cities = [r for r in isl if r["kind"] == "neutral_city"]

    def reach(f, r):
        return min((dists[f][i] for i in tab[r["index"]]), default=math.inf) * tm
    v = {}
    v["center_sea_m"] = {f: reach(f, center) for f in fs}
    v["city_sea_m"] = {f: min(reach(f, c) for c in cities) for f in fs}
    v["monster_sea_m"] = {f: min(monster_cost(dists[f], terr, w, h, x["position"], tm) for x in m["monsters"]) for f in fs}
    goods = {}
    for f in fs:
        own = regions[homes[f]["region"]]
        others = sorted((reach(f, r), r["id"]) for r in isl if r["id"] != own["id"])
        near = [own["id"]] + [rid for _, rid in others[:2]]
        goods[f] = float(sum(sum(regions[rid]["goods"].values()) for rid in near))
    v["goods_nearest"] = goods
    v["home_area_tiles"] = {f: float(regions[homes[f]["region"]]["tiles"]) for f in fs}
    sp = {k: ct.spread(d.values()) for k, d in v.items()}
    for k in v:
        v[k] = {a: round(b, 1) for a, b in v[k].items()}
    sp = {k: round(s, 4) for k, s in sp.items()}
    score = round(sum(sp.values()), 4)
    return dict(values=v, spreads=sp, score=score, limit=LIMIT,
                ok=all(s <= LIMIT for s in sp.values()) and all(math.isfinite(x) for d in v.values() for x in d.values()))


def mirror_similarity(terr, w, h):
    """Best of horizontal flip, vertical flip and half turn: share of tiles that are land in the
    map or in its mirror image and agree (water over water does not count, it would swamp the figure)."""
    best = 0.0
    for fx, fy in ((1, 0), (0, 1), (1, 1)):
        same = tot = 0
        for y in range(h):
            yy = h - 1 - y if fy else y
            for x in range(w):
                xx = w - 1 - x if fx else x
                a, b = terr[y * w + x], terr[yy * w + xx]
                if a > 1 or b > 1:
                    tot += 1
                    same += a == b
        best = max(best, same / max(tot, 1))
    return best


# ---------------------------------------------------------------------------------------- storms
def lanes_connected(island_ids, lanes, cut=()):
    """True when the lanes not in `cut` keep every island (and so every harbor, since the harbors of
    one island are joined by land) in one connected group."""
    cut = set(cut)
    harbor_ids = list(island_ids)
    adj = {h: [] for h in harbor_ids}
    for ln in lanes:
        if ln["id"] not in cut:
            adj[ln["a"]].append(ln["b"])
            adj[ln["b"]].append(ln["a"])
    seen = {harbor_ids[0]}
    st = [harbor_ids[0]]
    while st:
        for n in adj[st.pop()]:
            if n not in seen:
                seen.add(n)
                st.append(n)
    return len(seen) == len(harbor_ids)


def _h(seed, s, k):
    return seedutil.splitmix64((seed & seedutil.M64) ^ seedutil.fnv1a64(f"storm:{s}:{k}"))


def storm_schedule(seed, lanes, island_ids):
    """Deterministic per-season list of cut lanes. Season s storm is announced one season ahead
    (announced_tick = active_from_tick - SEASON_TICKS; season 0 is announced in the lobby, tick -SEASON_TICKS).
    Rules: 2 or 3 lanes; never the lanes cut in the previous season; the rest keep every harbor connected."""
    ids = sorted(ln["id"] for ln in lanes)
    out, prev = [], set()
    for s in range(STORM_SEASONS):
        n = 2 + _h(seed, s, "n") % 2
        for attempt in range(400):
            pool = [i for i in ids if i not in prev] if attempt < 200 else ids
            pick = []
            k = 0
            while len(pick) < n:
                c = pool[_h(seed, s, f"{attempt}:{k}") % len(pool)]
                k += 1
                if c not in pick:
                    pick.append(c)
            if lanes_connected(island_ids, lanes, pick):
                break
        else:
            raise ValueError("no storm set keeps the harbors connected")
        pick.sort()
        out.append(dict(season=s, year=s // 4, name=SEASONS[s % 4], announced_tick=(s - 1) * SEASON_TICKS,
                        active_from_tick=s * SEASON_TICKS, active_to_tick=(s + 1) * SEASON_TICKS, cut=pick))
        prev = set(pick)
    return out


# ---------------------------------------------------------------------------------------- checker
def seg_clear(terr, w, h, a, b, tm, skip_a=0.0, skip_b=0.0):
    """True when the straight segment a->b (metres) stays over water, ignoring skip_* metres at the ends."""
    L = math.hypot(b[0] - a[0], b[1] - a[1])
    n = max(1, int(L / (tm * 0.5)))
    for k in range(n + 1):
        t = k / n
        if t * L < skip_a or (1 - t) * L < skip_b:
            continue
        x, y = int((a[0] + (b[0] - a[0]) * t) / tm), int((a[1] + (b[1] - a[1]) * t) / tm)
        if terr[y * w + x] > 1:
            return False
    return True


def clearance_m(terr, w, h, p, tm, rad=30):
    px, py = int(p[0] / tm), int(p[1] / tm)
    return min((math.hypot((i + .5) * tm - p[0], (j + .5) * tm - p[1])
                for j in range(max(0, py - rad), min(h, py + rad + 1)) for i in range(max(0, px - rad), min(w, px + rad + 1))
                if terr[j * w + i] > 1), default=rad * tm)


def check_archipelago(m, base, check):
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
    check(all(r["id"] in regions[n]["neighbors"] for r in regions.values() for n in r["neighbors"]), "region adjacency is symmetric")
    ov = open(os.path.join(base, "overlay.bin"), "rb").read()
    check(len(ov) == w * h and hashlib.sha256(ov).hexdigest() == m["overlay"]["sha256"] and set(ov) <= {0, 1, 2, 3, 4},
          "overlay.bin has one value 0..4 per tile and matches its hash")
    check(all(ct.FOOT[terr[i]] is not None for i, v in enumerate(ov) if v), "overlay features lie on land")
    check(m.get("symmetry") == "none", "map declares symmetry none")
    sim = mirror_similarity(terr, w, h)
    check(sim < 0.50, f"land is not a mirror or half-turn of itself (best match {sim:.1%} of land tiles)")

    def tile(p):
        return int(p[0] / tm), int(p[1] / tm)

    def at(p):
        x, y = tile(p)
        return terr[y * w + x]

    def walkable(p):
        x, y = tile(p)
        return 0 <= x < w and 0 <= y < h and ct.FOOT[terr[y * w + x]] is not None and ov[y * w + x] not in (1, 4)

    homes = m["homes"]
    fs = list(homes)
    islands = [r for r in m["regions"] if r["kind"] != "sea"]
    check(set(fs) == set(m["factions"]) and len(fs) == 4, "four homes, one per faction")
    check(9 <= len(islands) <= 12, f"{len(islands)} islands (9 to 12 expected)")
    kinds = [r["kind"] for r in islands]
    check(kinds.count("legend_island") == 1 and kinds.count("home") == 4 and kinds.count("neutral_city") >= 3,
          "one central island, four homes, at least three neutral city islands")
    # harbors
    harbors = {hb["id"]: hb for hb in m["harbors"]}
    for hb in harbors.values():
        x, y = tile(hb["position"])
        check(terr[y * w + x] == 2 and water_nbrs(terr, w, h, x, y) and reg[y * w + x] == regions[hb["region"]]["index"],
              f"{hb['id']} is on a beach of its island next to sailable water")
    for f in fs:
        check(homes[f]["harbor_id"] in harbors and homes[f]["harbor"] == harbors[homes[f]["harbor_id"]]["position"]
              and harbors[homes[f]["harbor_id"]]["region"] == homes[f]["region"], f"{f} home has a harbor on its own island")
        check(walkable(homes[f]["capital"]) and reg[tile(homes[f]["capital"])[1] * w + tile(homes[f]["capital"])[0]] == regions[homes[f]["region"]]["index"],
              f"{f} capital is on walkable land of its island")
        check(homes[f]["fleet"]["ships"] >= 1, f"{f} has a starting fleet")
    # foot connectivity: one component per island, none across
    grid = ct.cost_grid(terr, ov, w, h)
    comp = [-1] * (w * h)
    ncomp = 0
    for s in range(w * h):
        if grid[s] >= 0 and comp[s] < 0:
            comp[s] = ncomp
            st = [s]
            while st:
                i = st.pop()
                x, y = i % w, i // w
                for dx, dy in ct.DIRS:
                    nx, ny = x + dx, y + dy
                    if 0 <= nx < w and 0 <= ny < h:
                        j = ny * w + nx
                        if grid[j] >= 0 and comp[j] < 0 and not (dx and dy and (grid[y * w + nx] < 0 or grid[ny * w + x] < 0)):
                            comp[j] = ncomp
                            st.append(j)
            ncomp += 1
    owner = {}
    for i in range(w * h):
        if comp[i] >= 0:
            owner.setdefault(comp[i], set()).add(reg[i])
    check(all(len(v) == 1 for v in owner.values()), "no foot connection between islands (every walkable component lies in one region)")
    cpr = {}
    for c, v in owner.items():
        cpr.setdefault(next(iter(v)), []).append(c)
    check(all(len(cpr.get(r["index"], [])) == 1 for r in islands), "every island is one foot-connected area")
    for f in fs:
        hx, hy = tile(homes[f]["harbor"])
        cx, cy = tile(homes[f]["capital"])
        d = ct.dijkstra(w, h, grid, [(cx, cy)])
        check(d[hy * w + hx] < math.inf, f"{f} capital reaches its harbor on foot ({d[hy * w + hx]:.0f} cost)")
    for r in islands:
        d = ct.dijkstra(w, h, grid, [tile(r["center"])])
        check(all(d[i] < math.inf for i in range(w * h) if comp[i] >= 0 and reg[i] == r["index"] and comp[i] == comp[tile(r["center"])[1] * w + tile(r["center"])[0]]),
              f"{r['id']} centre reaches its island on foot")
    # lanes
    lanes = m["sea_lanes"]
    ids = [ln["id"] for ln in lanes]
    check(len(set(ids)) == len(ids), "lane ids are unique")
    for ln in lanes:
        check(ln["a"] in regions and ln["b"] in regions and ln["sea"] in regions and ln["harbor_a"] in harbors and ln["harbor_b"] in harbors,
              f"{ln['id']} joins defined islands, harbors and sea")
        wp = ln["waypoints"]
        check(tuple(wp[0]) == tuple(harbors[ln["harbor_a"]]["position"]) and tuple(wp[-1]) == tuple(harbors[ln["harbor_b"]]["position"])
              and at(wp[0]) == 2 and at(wp[-1]) == 2, f"{ln['id']} endpoints are its harbors on beaches")
        check(all(types[at(p)]["sailable"] for p in wp[1:-1]), f"{ln['id']} offshore waypoints are on water")
        okseg = all(seg_clear(terr, w, h, a, b, tm, 24 if k == 0 else 0, 24 if k == len(wp) - 2 else 0) for k, (a, b) in enumerate(zip(wp, wp[1:])))
        check(okseg, f"{ln['id']} never crosses land")
    hids = sorted({hb["region"] for hb in harbors.values()})
    check(len(hids) == len(islands), "every island has a harbor")
    check(lanes_connected(hids, lanes), "the lane network connects every island and so every harbor")
    check(all(any(hb in (ln["harbor_a"], ln["harbor_b"]) for ln in lanes) for hb in harbors), "every harbor has a lane")
    # storms
    st = m["storms"]
    sch = st["schedule"]
    check(len(sch) == STORM_SEASONS and [e["season"] for e in sch] == list(range(STORM_SEASONS)), "storm schedule covers seasons 0..15")
    check(st["season_ticks"] == SEASON_TICKS and 2 <= st["cut_min"] <= st["cut_max"] <= 3, "storm timer and cut range as documented")
    check(all(2 <= len(e["cut"]) <= 3 and len(set(e["cut"])) == len(e["cut"]) and set(e["cut"]) <= set(ids) for e in sch), "each season cuts 2 to 3 distinct lanes")
    check(all(e["announced_tick"] == e["active_from_tick"] - SEASON_TICKS for e in sch), "each storm is announced one season ahead")
    check(all(lanes_connected(hids, lanes, e["cut"]) for e in sch), "in every season the remaining lanes keep every island and harbor connected")
    check(all(not set(a["cut"]) & set(b["cut"]) for a, b in zip(sch, sch[1:])), "no lane is cut in two seasons in a row")
    check(sch == storm_schedule(m["seed"], lanes, hids), "storm schedule equals its deterministic recomputation from the map seed")
    # fairness
    fa = fairness(m, terr, reg)
    rec = m.get("fairness")
    check(rec is not None, "map.json records a fairness object")
    if rec:
        check(rec.get("spreads") == fa["spreads"] and abs(rec.get("score", -1) - fa["score"]) < 1e-9 and rec.get("values") == fa["values"],
              f"recorded fairness matches a recomputation (score {fa['score']:.3f}, seed {m.get('seed')})")
    for k, sp in fa["spreads"].items():
        vals = ", ".join(f"{a}={b:g}" for a, b in fa["values"][k].items())
        check(sp <= LIMIT, f"{k} spread {sp:.1%} <= {LIMIT:.0%} ({vals})")
    # monsters
    tiers = {}
    for x in m["monsters"]:
        tiers[x["tier"]] = tiers.get(x["tier"], 0) + 1
    check(tiers.get("legend") == 1 and 2 <= tiers.get("heroic", 0) <= 3 and 3 <= tiers.get("minor", 0) <= 4, f"monster tiers: {tiers}")
    keep = [(f"{hb['id']}", hb["position"]) for hb in harbors.values() if hb["id"].startswith("harbor_home_")] + [(f"{f} capital", homes[f]["capital"]) for f in fs]
    for x in m["monsters"]:
        if x.get("layer") == "sea":
            check(types[at(x["position"])]["sailable"], f"{x['id']} lair is on water")
        else:
            check(ct.FOOT[at(x["position"])] is not None, f"{x['id']} lair is on land")
        for p in x.get("route", []):
            if x.get("layer") != "sea":
                check(walkable(p), f"{x['id']} route point is on walkable ground") if not walkable(p) else None
        if x["tier"] == "heroic":
            near = min((math.hypot(x["position"][0] - p[0], x["position"][1] - p[1]), n) for n, p in keep)
            check(near[0] >= HEROIC_HOME_M, f"{x['id']} is {near[0]:.0f} m from the nearest harbor/capital ({near[1]}), >= {HEROIC_HOME_M:.0f}")
            off = clearance_m(terr, w, h, x["position"], tm)
            check(at(x["position"]) == 0 and off >= HEROIC_OFFSHORE_M, f"{x['id']} is in deep water {off:.0f} m from the nearest land, >= {HEROIC_OFFSHORE_M:.0f}")
            dl = min(_seg_dist(x["position"], a, b) for ln in lanes for a, b in zip(ln["waypoints"], ln["waypoints"][1:]))
            check(dl <= tm, f"{x['id']} sits on a sea lane ({dl:.0f} m from its centreline)")
        if x["tier"] != "minor":
            ds = [math.hypot(x["position"][0] - homes[f]["capital"][0], x["position"][1] - homes[f]["capital"][1]) for f in fs]
            print(f"info {x['id']} distance from homes (m): " + ", ".join(f"{d:.0f}" for d in ds))


def _seg_dist(p, a, b):
    ax, ay, bx, by = a[0], a[1], b[0], b[1]
    dx, dy = bx - ax, by - ay
    L2 = dx * dx + dy * dy
    t = 0.0 if L2 == 0 else max(0.0, min(1.0, ((p[0] - ax) * dx + (p[1] - ay) * dy) / L2))
    return math.hypot(p[0] - (ax + t * dx), p[1] - (ay + t * dy))
