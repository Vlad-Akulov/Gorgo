#!/usr/bin/env python3
"""Procedurally generates the Archipelago design map (maps/archipelago_proto/).

Usage: gen_archipelago.py [outdir] [--seed N] [--candidates N] [--jobs N]

Fourth setting after Crete, Troy and Arcadia. Same file format (map.json plus terrain/height/region
layers of one byte per tile, plus overlay.bin: 0 none, 1 river, 2 road, 3 ford, 4 cliff), and new
`harbors`, `sea_lanes` and `storms` objects.

Geography (x east, y south): eleven islands in open sea. A big central island (the Kraken's Crown,
with a deep bay that holds the great legend), four medium home islands in the corners, four small
neutral city islands and two shrine islets. No two islands touch, so there is no foot route between
them: foot distance matters inside an island, sea distance between islands. Ships follow sea lanes
(a graph of harbors over a buoy lattice of safe water); each season's storm cuts 2 to 3 lanes, announced
one season ahead, and never splits the network.

No mirror symmetry. Fairness is by seed search (like gen_troy.py): each candidate seed jitters the
island layout and the faction-to-corner assignment, places monsters, and is scored by
check_archipelago.fairness; the best candidate within the 12% limits wins. Integer hashing only, so the
output does not depend on --jobs.
"""
import hashlib
import heapq
import json
import math
import multiprocessing
import os
import struct
import sys
import time
import zlib

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import seedutil  # noqa: E402
import check_troy as ct  # noqa: E402
import check_archipelago as ca  # noqa: E402
from gen_troy import hash2, fbm, TERRAIN, DEEP, SHALLOW, BEACH, PLAIN, FOREST, HILL, MOUNTAIN, FACTIONS, GOODS  # noqa: E402

SEED = 1
W, H = 192, 128
TILE_M = 16
HOME_NAME = {"sparta": "Lakonian Landing", "thebes": "Cadmean Roads", "athens": "Piraeus Isle", "argo": "Argive Strand"}
CITY_NAMES = ["Delos", "Naxos", "Paros", "Melos"]   # one per home, in faction order
SHRINE_NAMES = ["Samothrace", "Kythera"]
LATTICE = 6
SEA_NAMES = [("sea_west", "Western Sea"), ("sea_mid", "Kraken Sea"), ("sea_east", "Eastern Sea")]


class Gen:
    def __init__(self, seed):
        self.seed = seed

    def jit(self, tag, amp):
        t = sum((i + 1) * ord(c) for i, c in enumerate(tag))
        return (hash2(t, t * 7 + 3, self.seed + 9001) * 2 - 1) * amp

    def pick(self, cands, tag):
        return max(cands, key=lambda c: (hash2(c[0], c[1], self.seed + sum(map(ord, tag))), c))

    # ------------------------------------------------------------------ layout and terrain
    @staticmethod
    def ray(rx, ry, ux, uy):
        """Distance from an ellipse centre to its edge along the unit vector (ux, uy)."""
        return 1.0 / math.sqrt((ux / rx) ** 2 + (uy / ry) ** 2)

    def layout(self, scale=None, hgap=None, cgap=None):
        """Islands. The central island sits in the middle; each home sits the same gap from its coast along a
        jittered diagonal, with its own neutral city a fixed gap further along the shore; shrine islets sit in
        the west and east channels. Constructed to be fair, jittered to be irregular."""
        S, jit = self.seed, self.jit
        scale = scale or {}
        hgap, cgap = hgap or {}, cgap or {}
        cx, cy = 96 + jit("ccx", 2), 64 + jit("ccy", 2)
        crx, cry = 18.5 + jit("crx", 1.0), 13.5 + jit("cry", 0.8)
        isl = [dict(id="isle_center", name="Kraken's Crown", kind="legend_island", cx=cx, cy=cy, rx=crx, ry=cry,
                    goods=dict(grain=2, bronze=4, silver=3, favor=3))]
        angles = [210.0, 330.0, 150.0, 30.0]
        perm = sorted(range(4), key=lambda i: (hash2(i, 5, S + 301), i))
        order = sorted(range(4), key=lambda i: (hash2(i, 6, S + 311), i))
        cgoods = [dict(grain=3, bronze=0, silver=1, favor=1), dict(grain=2, bronze=1, silver=2, favor=0),
                  dict(grain=1, bronze=2, silver=1, favor=1), dict(grain=2, bronze=1, silver=0, favor=2)]
        for k, f in enumerate(FACTIONS):
            slot = perm[k]
            th = math.radians(angles[slot] + jit("ha" + f, 5.0))
            ux, uy = math.cos(th), math.sin(th)
            sc = scale.get(f, 1.0)
            hrx, hry = (11.5 + jit("hrx" + f, 0.8)) * sc, (9.5 + jit("hry" + f, 0.6)) * sc
            gap = 46.0 + jit("hg" + f, 1.5) + hgap.get(f, 0.0)
            rho = self.ray(crx, cry, ux, uy) + gap + self.ray(hrx, hry, ux, uy)
            hx, hy = cx + rho * ux, cy + rho * uy
            isl.append(dict(id=f"home_{f}", name=HOME_NAME[f], kind="home", faction=f, cx=hx, cy=hy, rx=hrx, ry=hry,
                            goods=dict(grain=3, bronze=1, silver=1, favor=0)))
            # the home's own neutral city: a fixed gap along the shore, towards the map's middle line
            sx = -1.0 if hx > 96 else 1.0
            vx, vy = sx, (0.25 if hy < 64 else -0.25)
            vl = math.hypot(vx, vy)
            vx, vy = vx / vl, vy / vl
            rcx, rcy = 6.0 + jit("crx" + f, 0.6), 4.8 + jit("cry" + f, 0.5)
            g2 = 22.0 + jit("cg" + f, 1.5) + cgap.get(f, 0.0)
            r2 = self.ray(hrx, hry, vx, vy) + g2 + self.ray(rcx, rcy, vx, vy)
            isl.append(dict(id=CITY_NAMES[k].lower(), name=CITY_NAMES[k], kind="neutral_city", cx=hx + r2 * vx, cy=hy + r2 * vy,
                            rx=rcx, ry=rcy, goods=cgoods[order[k]], home_of=f))
        for k, x in enumerate((48.0, 144.0)):
            isl.append(dict(id=SHRINE_NAMES[k].lower(), name=SHRINE_NAMES[k], kind="shrine", cx=x + jit("p1%d" % k, 4), cy=64 + jit("p2%d" % k, 5),
                            rx=3.6 + jit("srx%d" % k, 0.4), ry=3.0 + jit("sry%d" % k, 0.4), goods=dict(grain=0, bronze=0, silver=1, favor=4)))
        for k, d in enumerate(isl):
            d["idx"] = k
            R = 1.4 * max(d["rx"], d["ry"])
            if d["cx"] - R < 1 or d["cx"] + R > W - 1 or d["cy"] - R < 1 or d["cy"] + R > H - 1:
                if d["kind"] != "neutral_city" or d["cx"] - d["rx"] < 2 or d["cx"] + d["rx"] > W - 2 or d["cy"] - d["ry"] < 2 or d["cy"] + d["ry"] > H - 2:
                    raise ValueError("island leaves the map")
        for a in isl:
            for b in isl:
                if a["idx"] < b["idx"]:
                    need = 1.4 * max(a["rx"], a["ry"]) + 1.4 * max(b["rx"], b["ry"]) + 5
                    if math.hypot(a["cx"] - b["cx"], a["cy"] - b["cy"]) < need * 0.82:
                        raise ValueError("islands too close")
        self.isl = isl

    def build_terrain(self):
        S = self.seed
        isl = self.isl
        n = W * H
        owner = [-1] * n
        c0 = isl[0]
        # bay on the central island: lagoon with a channel to the open sea
        bd = [(1, 0), (-1, 0), (0, 1), (0, -1)][int(hash2(1, 9, S + 331) * 4) % 4]
        ext = c0["rx"] * abs(bd[0]) + c0["ry"] * abs(bd[1])
        p0 = (c0["cx"] + bd[0] * 0.42 * ext, c0["cy"] + bd[1] * 0.42 * ext)
        p1 = (c0["cx"] + bd[0] * 1.5 * ext, c0["cy"] + bd[1] * 1.5 * ext)
        self.bay = p0

        def in_bay(fx, fy):
            if math.hypot(fx - p0[0], fy - p0[1]) < 5.4:
                return True
            dx, dy = p1[0] - p0[0], p1[1] - p0[1]
            t = max(0.0, min(1.0, ((fx - p0[0]) * dx + (fy - p0[1]) * dy) / (dx * dx + dy * dy)))
            return math.hypot(fx - (p0[0] + t * dx), fy - (p0[1] + t * dy)) < 3.0
        for d in isl:
            k = d["idx"]
            R = 1.6
            for y in range(max(0, int(d["cy"] - d["ry"] * R) - 1), min(H, int(d["cy"] + d["ry"] * R) + 2)):
                for x in range(max(0, int(d["cx"] - d["rx"] * R) - 1), min(W, int(d["cx"] + d["rx"] * R) + 2)):
                    fx, fy = x + .5, y + .5
                    e = math.hypot((fx - d["cx"]) / d["rx"], (fy - d["cy"]) / d["ry"])
                    nz = fbm(fx * 0.11, fy * 0.11, S + 20 + k * 7) * 2 - 1
                    if e < 1 + 0.32 * nz and not (k == 0 and in_bay(fx, fy)):
                        if owner[y * W + x] >= 0:
                            raise ValueError("islands overlap")
                        owner[y * W + x] = k
        for k in range(len(isl)):          # keep the largest 4-connected piece of each island
            seen, comps = set(), []
            for s in range(n):
                if owner[s] == k and s not in seen:
                    st, cur = [s], [s]
                    seen.add(s)
                    while st:
                        i = st.pop()
                        x, y = i % W, i // W
                        for nx, ny in ((x + 1, y), (x - 1, y), (x, y + 1), (x, y - 1)):
                            if 0 <= nx < W and 0 <= ny < H:
                                j = ny * W + nx
                                if owner[j] == k and j not in seen:
                                    seen.add(j)
                                    st.append(j)
                                    cur.append(j)
                    comps.append(cur)
            comps.sort(key=lambda c: (-len(c), c[0]))
            for c in comps[1:]:
                for i in c:
                    owner[i] = -1
            if not comps or len(comps[0]) < (250 if isl[k]["kind"] == "home" else 12):
                raise ValueError("island too small")
        self.owner = owner
        land = [o >= 0 for o in owner]
        self.land = land
        # chamfer distance to land, for shallow/deep and for the buoy lattice
        inf = 1e9
        ld = [0.0 if land[i] else inf for i in range(n)]
        for y in range(H):
            for x in range(W):
                i = y * W + x
                v = ld[i]
                if x > 0: v = min(v, ld[i - 1] + 1)
                if y > 0:
                    v = min(v, ld[i - W] + 1)
                    if x > 0: v = min(v, ld[i - W - 1] + ca.SQ2)
                    if x < W - 1: v = min(v, ld[i - W + 1] + ca.SQ2)
                ld[i] = v
        for y in range(H - 1, -1, -1):
            for x in range(W - 1, -1, -1):
                i = y * W + x
                v = ld[i]
                if x < W - 1: v = min(v, ld[i + 1] + 1)
                if y < H - 1:
                    v = min(v, ld[i + W] + 1)
                    if x < W - 1: v = min(v, ld[i + W + 1] + ca.SQ2)
                    if x > 0: v = min(v, ld[i + W - 1] + ca.SQ2)
                ld[i] = v
        self.ld = ld
        terr, hgt = bytearray(n), bytearray(n)
        pk = [(c0["cx"] - bd[0] * 0.35 * ext + (-bd[1]) * 0.25 * c0["rx"], c0["cy"] - bd[1] * 0.35 * ext + bd[0] * 0.25 * c0["ry"]),
              (c0["cx"] - bd[1] * 0.45 * c0["rx"], c0["cy"] + bd[0] * 0.45 * c0["ry"])]
        self.peaks = pk
        for y in range(H):
            for x in range(W):
                i = y * W + x
                fx, fy = x + .5, y + .5
                if not land[i]:
                    terr[i] = SHALLOW if ld[i] <= 3.0 else DEEP
                    continue
                k = owner[i]
                coast = any(not (0 <= nx < W and 0 <= ny < H and land[ny * W + nx]) for nx, ny in ((x + 1, y), (x - 1, y), (x, y + 1), (x, y - 1)))
                nz = fbm(fx * 0.1, fy * 0.1, S + 1)
                hh = 5 + 22 * max(0.0, nz - 0.35)
                if k == 0:
                    hh += 60 * max(0.0, nz - 0.35)
                    for (px, py), amp in zip(pk, (170, 150)):
                        hh += amp * math.exp(-(((fx - px) / 4.5) ** 2 + ((fy - py) / 4.5) ** 2))
                if coast:
                    terr[i], hgt[i] = BEACH, min(int(hh), 3)
                    continue
                if hh > 120:
                    t = MOUNTAIN
                elif hh > 48:
                    t = HILL
                elif hash2(int(fx * 0.35), int(fy * 0.35), S + 3) > 0.5 and fbm(fx * 0.2, fy * 0.2, S + 5) > 0.5:
                    t = FOREST
                else:
                    t = PLAIN
                terr[i], hgt[i] = t, int(min(255, hh))
        self.terr, self.hgt = terr, hgt
        self.ov = bytearray(n)

    # ------------------------------------------------------------------ harbors, capitals, roads
    def depth_from_sea(self):
        """4-connected tile depth of land tiles from the nearest coast tile."""
        from collections import deque
        n = W * H
        dep = [-1] * n
        q = deque()
        for i in range(n):
            if self.terr[i] == BEACH:
                dep[i] = 0
                q.append(i)
        while q:
            i = q.popleft()
            x, y = i % W, i // W
            for nx, ny in ((x + 1, y), (x - 1, y), (x, y + 1), (x, y - 1)):
                if 0 <= nx < W and 0 <= ny < H and self.land[ny * W + nx] and dep[ny * W + nx] < 0:
                    dep[ny * W + nx] = dep[i] + 1
                    q.append(ny * W + nx)
        return dep

    def place(self):
        S, isl, terr = self.seed, self.isl, self.terr
        owner = self.owner
        self.harbors = []
        c0 = isl[0]

        def beaches(k):
            return [(i % W, i // W) for i in range(W * H) if owner[i] == k and terr[i] == BEACH
                    and ca.water_nbrs(terr, W, H, i % W, i // W) and math.hypot(i % W + .5 - self.bay[0], i // W + .5 - self.bay[1]) > 10]
        for d in isl:
            k = d["idx"]
            if d["kind"] == "home":
                toward = [isl[0]]
            elif d["kind"] == "legend_island":
                toward = [o for o in isl if o["kind"] == "home"]
            else:
                toward = sorted((o for o in isl if o is not d), key=lambda o: (math.hypot(o["cx"] - d["cx"], o["cy"] - d["cy"]), o["idx"]))[:2]
            bs = beaches(k)
            if not bs:
                raise ValueError("island without a usable beach")
            for j, t in enumerate(toward):
                ux, uy = t["cx"] - d["cx"], t["cy"] - d["cy"]
                ul = math.hypot(ux, uy)
                best = None
                for (x, y) in bs:
                    if any(math.hypot(x - hb["tile"][0], y - hb["tile"][1]) < 7 for hb in self.harbors if hb["region"] == d["id"]):
                        continue
                    vx, vy = x + .5 - d["cx"], y + .5 - d["cy"]
                    key = ((vx * ux + vy * uy) / (math.hypot(vx, vy) * ul + 1e-9), -y, -x)
                    if best is None or key > best[0]:
                        best = (key, (x, y))
                if best is None:
                    continue
                hid = f"harbor_{d['id']}" + ("" if d["kind"] == "home" else f"_{j}")
                self.harbors.append(dict(id=hid, region=d["id"], tile=best[1], toward=t["id"]))
        dep = self.depth_from_sea()
        self.depth = dep
        for d in isl:
            k = d["idx"]
            cand = [(i % W, i // W) for i in range(W * H) if owner[i] == k and terr[i] in (PLAIN, FOREST) and dep[i] >= 2]
            if not cand:
                raise ValueError("no capital tile")
            if d["kind"] == "home":
                hb = [h for h in self.harbors if h["region"] == d["id"]][0]
                ux, uy = d["cx"] - (hb["tile"][0] + .5), d["cy"] - (hb["tile"][1] + .5)
                ul = math.hypot(ux, uy)
                tx, ty = hb["tile"][0] + .5 + 7 * ux / ul, hb["tile"][1] + .5 + 7 * uy / ul
            else:
                tx, ty = d["cx"], d["cy"]
            d["hub"] = min(cand, key=lambda p: (round(math.hypot(p[0] + .5 - tx, p[1] + .5 - ty), 6), p[1], p[0]))
        # roads: foot A* from every hub to its harbors
        grid = ct.cost_grid(terr, self.ov, W, H)
        for d in isl:
            parent = [-1] * (W * H)
            hx, hy = d["hub"]
            ct.dijkstra(W, H, grid, [(hx, hy)], parent)
            for hb in self.harbors:
                if hb["region"] != d["id"]:
                    continue
                i = hb["tile"][1] * W + hb["tile"][0]
                if parent[i] == -1 and (hb["tile"] != d["hub"]):
                    raise ValueError("harbor unreachable on foot")
                while i != -1 and i != hy * W + hx:
                    if self.ov[i] == 0:
                        self.ov[i] = 2
                    i = parent[i]

    # ------------------------------------------------------------------ regions
    def render_regions(self):
        n = len(self.isl)
        region = bytearray(W * H)
        for i in range(W * H):
            if self.owner[i] >= 0:
                region[i] = self.owner[i]
            else:
                x = i % W
                region[i] = n + (0 if x < 64 else 1 if x < 128 else 2)
        self.region = region
        self.region_ids = [d["id"] for d in self.isl] + [s[0] for s in SEA_NAMES]
        self.ridx = {r: i for i, r in enumerate(self.region_ids)}

    # ------------------------------------------------------------------ lanes: buoy lattice graph
    def sea_ok(self, x, y):
        return 0 <= x < W and 0 <= y < H and self.terr[int(y) * W + int(x)] <= SHALLOW

    def los(self, a, b, skip=0.0):
        L = math.hypot(b[0] - a[0], b[1] - a[1])
        n = max(1, int(L * 2))
        for k in range(n + 1):
            t = k / n
            if t * L < skip:
                continue
            if not self.sea_ok(a[0] + (b[0] - a[0]) * t, a[1] + (b[1] - a[1]) * t):
                return False
        return True

    def graph(self):
        """Buoy lattice over safe water (nodes 0..nb-1) plus one node per harbor, joined by clear lines of sight."""
        nodes, key = [], {}
        for j in range(H // LATTICE):
            for i in range(W // LATTICE):
                x, y = LATTICE * i + LATTICE // 2, LATTICE * j + LATTICE // 2
                if self.terr[y * W + x] <= SHALLOW and self.ld[y * W + x] >= 2.5:
                    key[(i, j)] = len(nodes)
                    nodes.append((x + .5, y + .5, self.ld[y * W + x]))
        nb = len(nodes)
        adj = [[] for _ in range(nb)]
        for (i, j), a in key.items():
            for di, dj in ((1, 0), (0, 1), (1, 1), (1, -1)):
                b = key.get((i + di, j + dj))
                if b is not None and self.los(nodes[a][:2], nodes[b][:2]):
                    L = math.hypot(nodes[a][0] - nodes[b][0], nodes[a][1] - nodes[b][1])
                    c = L * (1 + 10.0 * math.exp(-min(nodes[a][2], nodes[b][2]) / 8.0))
                    adj[a].append((b, c))
                    adj[b].append((a, c))
        hn = {}
        for hb in self.harbors:
            p = (hb["tile"][0] + .5, hb["tile"][1] + .5)
            near = sorted(((math.hypot(p[0] - nodes[b][0], p[1] - nodes[b][1]), b) for b in range(nb)
                           if math.hypot(p[0] - nodes[b][0], p[1] - nodes[b][1]) < 18 and self.los(p, nodes[b][:2], 1.2)))[:3]
            if not near:
                raise ValueError("harbor sees no buoy")
            hn[hb["id"]] = len(nodes)
            nodes.append((p[0], p[1], 0.0))
            adj.append([])
            for d, b in near:
                adj[hn[hb["id"]]].append((b, d))
                adj[b].append((hn[hb["id"]], d))
        self.nodes, self.adj, self.hn, self.nb = nodes, adj, hn, nb

    def dijk(self, s):
        dist, prev = {s: 0.0}, {}
        pq = [(0.0, s)]
        while pq:
            dd, u = heapq.heappop(pq)
            if dd > dist[u]:
                continue
            if u >= self.nb and u != s:     # a harbor is an end of a lane, never a stop on one
                continue
            for v, c in self.adj[u]:
                if dd + c < dist.get(v, math.inf):
                    dist[v] = dd + c
                    prev[v] = u
                    heapq.heappush(pq, (dd + c, v))
        return dist, prev

    @staticmethod
    def unwind(prev, s, t):
        pth = [t]
        while pth[-1] != s:
            pth.append(prev[pth[-1]])
        return pth[::-1]

    def lanes(self):
        nodes, hn = self.nodes, self.hn
        hreg = {h["id"]: h["region"] for h in self.harbors}
        maps = {hb["id"]: self.dijk(hn[hb["id"]]) for hb in self.harbors}
        paths = {}
        for hb in self.harbors:
            dist, prev = maps[hb["id"]]
            for ob in self.harbors:
                t = hn[ob["id"]]
                if ob["region"] != hb["region"] and t in dist:
                    paths[(hb["id"], ob["id"])] = (dist[t], self.unwind(prev, hn[hb["id"]], t))
        cand = []
        for hb in self.harbors:
            taken = set()
            for c, b in sorted((v[0], b) for (a, b), v in paths.items() if a == hb["id"]):
                if hreg[b] in taken:
                    continue
                taken.add(hreg[b])
                cand.append((c, tuple(sorted((hb["id"], b)))))
                if len(taken) == 3:
                    break
        pairs_used = set()
        routes = []
        for c, (a, b) in sorted(set(cand)):
            ip = tuple(sorted((hreg[a], hreg[b])))
            if ip in pairs_used:
                continue
            pairs_used.add(ip)
            routes.append((a, b, paths[(a, b)][1] if (a, b) in paths else paths[(b, a)][1][::-1]))
        # every heroic monster guards a strait: a lane passes through its spot
        for g in self.heroic_nodes:
            if any(g in pth for _, _, pth in routes):
                continue
            best = None
            for a in self.harbors:
                for b in self.harbors:
                    if a["id"] < b["id"] and a["region"] != b["region"]:
                        da, db = maps[a["id"]][0].get(g), maps[b["id"]][0].get(g)
                        if da is None or db is None:
                            continue
                        k = (da + db, a["id"], b["id"])
                        if best is None or k < best:
                            best = k
            if best is None:
                raise ValueError("strait unreachable")
            _, a, b = best
            pa = self.unwind(maps[a][1], hn[a], g)
            pb = self.unwind(maps[b][1], hn[b], g)
            routes.append((a, b, pa + pb[::-1][1:]))
        lanes = []
        for a, b, pth in routes:
            wp = [[round(nodes[u][0] * TILE_M, 1), round(nodes[u][1] * TILE_M, 1)] for u in pth]
            ln = sum(math.hypot(wp[j + 1][0] - wp[j][0], wp[j + 1][1] - wp[j][1]) for j in range(len(wp) - 1))
            mid = nodes[pth[len(pth) // 2]]
            lanes.append(dict(id=f"lane_{len(lanes)}", a=hreg[a], b=hreg[b], harbor_a=a, harbor_b=b,
                              sea=self.region_ids[len(self.isl) + (0 if mid[0] < 64 else 1 if mid[0] < 128 else 2)],
                              length_m=round(ln), waypoints=wp))
        hids = sorted(d["id"] for d in self.isl)
        if not ca.lanes_connected(hids, lanes):
            raise ValueError("lane network not connected")
        deg = {h: 0 for h in hids}
        for l in lanes:
            deg[l["a"]] += 1
            deg[l["b"]] += 1
        if min(deg.values()) < 3:
            raise ValueError("an island has fewer than three lanes")
        self.lane_list = lanes

    # ------------------------------------------------------------------ monsters
    def snap_walk(self, x, y, rad=4):
        best = None
        for dy in range(-rad, rad + 1):
            for dx in range(-rad, rad + 1):
                nx, ny = int(x) + dx, int(y) + dy
                if 0 <= nx < W and 0 <= ny < H and self.terr[ny * W + nx] >= BEACH and self.ov[ny * W + nx] in (0, 2, 3):
                    d = (dx * dx + dy * dy, ny, nx)
                    if best is None or d < best:
                        best = d
        return (best[2], best[1]) if best else None

    def monsters(self, homes_dist):
        S = self.seed
        tm_ = lambda p: [round((p[0] + 0.5) * TILE_M, 1), round((p[1] + 0.5) * TILE_M, 1)]
        isl, terr = self.isl, self.terr
        fs = FACTIONS
        sea_of = lambda p: self.region_ids[len(isl) + (0 if p[0] < 64 else 1 if p[0] < 128 else 2)]
        mons = []
        # legend: the Kraken in the deep bay of the central island
        bx, by = int(self.bay[0]), int(self.bay[1])
        if terr[by * W + bx] != DEEP:
            raise ValueError("bay not deep")
        mons.append(dict(id="kraken_crown", tier="legend", species="kraken", behavior="kraken_leviathan_head", home=sea_of((bx, by)),
                         position=tm_((bx, by)), layer="sea", reward=["kraken_ink", "kleos_big", "lane_mastery"],
                         note="The great legend, coiled in the deep bay of the Kraken's Crown. Whoever fells it holds the central island's harbors."))
        fixed = []
        cities = [d for d in isl if d["kind"] == "neutral_city"]
        hubs = {d["id"]: d for d in isl}
        kinds = sorted(range(4), key=lambda i: (hash2(i, 8, S + 351), i))
        pools = []
        for k, cd in enumerate(cities):
            kind = kinds[k]
            hf = cd["home_of"]
            inland = [(i % W, i // W) for i in range(W * H) if self.owner[i] == cd["idx"] and self.depth[i] == 1 and self.ov[i] == 0]
            if kind == 1:
                pool = [(i % W, i // W) for i in range(W * H) if terr[i] == SHALLOW and any(
                    0 <= i % W + dx < W and 0 <= i // W + dy < H and self.owner[(i // W + dy) * W + i % W + dx] == cd["idx"]
                    for dx, dy in ((1, 0), (-1, 0), (0, 1), (0, -1)))]
            else:
                pool = inland
            if not pool:
                raise ValueError("no berth for a minor monster")
            costs = {q: ca.monster_cost(homes_dist[hf], terr, W, H, tm_(q), TILE_M) for q in pool}
            pools.append((cd, kind, costs))
        # one minor monster per city, at the same sea cost from its own home's harbor
        T = max(min(c.values()) for _, _, c in pools)
        for cd, kind, costs in pools:
            lp = min(costs, key=lambda q: (round(abs(costs[q] - T), 3), q[1], q[0]))
            if kind == 0:
                fixed.append(dict(id="harpies_roost", tier="minor", species="harpy_flock", behavior="harpy_flock_roost", home=cd["id"],
                                  position=tm_(lp), layer="surface", reward=["favor_small"], note=f"Harpy roost on the shore of {cd['name']}."))
            elif kind == 1:
                fixed.append(dict(id="sirens_rock", tier="minor", species="siren", behavior="siren_rock", home=cd["id"], position=tm_(lp), layer="sea",
                                  reward=["favor_small"], note=f"Singing rock off {cd['name']}; lures careless ships."))
            elif kind == 2:
                fixed.append(dict(id="crabs_strand", tier="minor", species="giant_crab", behavior="giant_crab_karkinos", home=cd["id"],
                                  position=tm_(lp), layer="surface", reward=["favor_small"], note=f"Karkinos' brood on the shore of {cd['name']}."))
            else:
                route = []
                for j in range(6):
                    a = 0.4 + 2 * math.pi * j / 6
                    q = self.snap_walk(lp[0] + 3.0 * math.cos(a), lp[1] + 2.5 * math.sin(a), 3)
                    if q is None:
                        raise ValueError("no harpy route")
                    route.append(q)
                if len(set(route)) < 4:
                    raise ValueError("degenerate harpy route")
                fixed.append(dict(id="harpies_roam", tier="minor", species="harpy", behavior="harpy", home=cd["id"], position=tm_(lp),
                                  layer="surface", route=[tm_(q) for q in route], route_closed=True, start_index="seeded",
                                  seed=seedutil.monster_seed(S, "harpies_roam"), reward=["favor_small"],
                                  note=f"Harpies circling {cd['name']}."))
        # heroics: open-water lattice nodes, 600 m from every home harbor and capital and 400 m from any land
        keep = [(((h["tile"][0] + .5) * TILE_M, (h["tile"][1] + .5) * TILE_M)) for h in self.harbors if h["id"].startswith("harbor_home_")]
        keep += [(((d["hub"][0] + .5) * TILE_M), ((d["hub"][1] + .5) * TILE_M)) for d in isl if d["kind"] == "home"]
        cands = []
        for u in range(self.nb):
            x, y = int(self.nodes[u][0]), int(self.nodes[u][1])
            if terr[y * W + x] != DEEP or self.ld[y * W + x] < HEROIC_TILES or not (8 < x < W - 8 and 8 < y < H - 8):
                continue
            p = [(x + .5) * TILE_M, (y + .5) * TILE_M]
            if min(math.hypot(p[0] - k[0], p[1] - k[1]) for k in keep) < ca.HEROIC_HOME_M:
                continue
            if ca.clearance_m(terr, W, H, p, TILE_M) < ca.HEROIC_OFFSHORE_M:
                continue
            cands.append(u)
        if len(cands) < 2:
            raise ValueError("no strait for the heroic monsters")
        base = {f: min([ca.monster_cost(homes_dist[f], terr, W, H, m["position"], TILE_M) for m in mons + fixed]) for f in fs}
        pos = {u: (int(self.nodes[u][0]), int(self.nodes[u][1])) for u in cands}
        cd_ = {u: {f: homes_dist[f][pos[u][1] * W + pos[u][0]] * TILE_M for f in fs} for u in cands}
        best = None
        import itertools
        for size in (3, 2):
            for combo in itertools.combinations(cands, size):
                if any(math.hypot(pos[a][0] - pos[b][0], pos[a][1] - pos[b][1]) < 22 for a, b in itertools.combinations(combo, 2)):
                    continue
                vals = [min([base[f]] + [cd_[c][f] for c in combo]) for f in fs]
                key = (round((max(vals) - min(vals)) / max(vals), 4), combo)
                if best is None or key < best:
                    best = key
            if best:
                break
        if best is None:
            raise ValueError("heroic monsters do not fit")
        self.heroic_nodes = list(best[1])
        spec = [("cetus_a", "sea_serpent", "cetus_sea_beast", "Sea serpent guarding a strait."),
                ("charybdis", "whirlpool", "charybdis", "Whirlpool in the channel; ships steer wide or are drawn in."),
                ("cetus_b", "sea_serpent", "cetus_sea_beast", "Second serpent on another strait.")]
        for (mid, sp_, beh, note), u in zip(spec, self.heroic_nodes):
            c = pos[u]
            mons.append(dict(id=mid, tier="heroic", species=sp_, behavior=beh, home=sea_of(c), position=tm_(c), layer="sea",
                             reward=["lane_open", "kleos_medium"], note=note))
        return mons + fixed

    # ------------------------------------------------------------------ document
    def measure(self):
        """Per home: tiles of sea path from its harbor to the central island and to its own city."""
        ids = {d["id"]: d["idx"] for d in self.isl}
        tabs = ca.coast_tables(self.terr, self.owner, W, H, set(ids.values()))
        out = {}
        for d in self.isl:
            if d["kind"] != "home":
                continue
            hb = [h for h in self.harbors if h["id"] == f"harbor_{d['id']}"][0]
            dist = ca.harbor_dist(self.terr, W, H, hb["tile"])
            city = [o for o in self.isl if o.get("home_of") == d["faction"]][0]
            out[d["faction"]] = (min(dist[i] for i in tabs[0]), min(dist[i] for i in tabs[city["idx"]]))
        return out

    def build(self):
        scale, hgap, cgap = {}, {}, {}
        for it in range(4):          # equalise home areas and the sea distances to the centre and to each home's own city
            self.layout(scale, hgap, cgap)
            self.build_terrain()
            self.place()
            ar = {d["faction"]: sum(1 for o in self.owner if o == d["idx"]) for d in self.isl if d["kind"] == "home"}
            ms = self.measure()
            mean = sum(ar.values()) / 4
            mc = sum(v[0] for v in ms.values()) / 4
            mk = sum(v[1] for v in ms.values()) / 4
            for f in FACTIONS:
                scale[f] = scale.get(f, 1.0) * (mean / ar[f]) ** 0.5
                hgap[f] = hgap.get(f, 0.0) + 0.9 * (mc - ms[f][0])
                cgap[f] = cgap.get(f, 0.0) + 0.9 * (mk - ms[f][1]) - 0.9 * (mc - ms[f][0])
        self.layout(scale, hgap, cgap)
        self.build_terrain()
        self.place()
        self.render_regions()
        self.graph()
        return self.document()

    def document(self):
        S, terr, region, ov = self.seed, self.terr, self.region, self.ov
        isl, rids, ridx = self.isl, self.region_ids, self.ridx
        tile_m = lambda t: [round(t[0] * TILE_M, 1), round(t[1] * TILE_M, 1)]
        stats = {rid: dict(tiles=0, sx=0.0, sy=0.0) for rid in rids}
        adj = {rid: set() for rid in rids}
        for y in range(H):
            for x in range(W):
                rid = rids[region[y * W + x]]
                s = stats[rid]
                s["tiles"] += 1; s["sx"] += x + 0.5; s["sy"] += y + 0.5
                for dx, dy in ((1, 0), (0, 1)):
                    nx, ny = x + dx, y + dy
                    if nx < W and ny < H:
                        o = rids[region[ny * W + nx]]
                        if o != rid:
                            adj[rid].add(o); adj[o].add(rid)
        regions = []
        for d in isl:
            s = stats[d["id"]]
            e = dict(id=d["id"], index=ridx[d["id"]], name=d["name"], kind=d["kind"], center=tile_m((d["hub"][0] + .5, d["hub"][1] + .5)),
                     tiles=s["tiles"], coastal=True, neighbors=sorted(adj[d["id"]]), goods=d["goods"])
            if "faction" in d:
                e["faction"] = d["faction"]
            regions.append(e)
        for sid, name in SEA_NAMES:
            s = stats[sid]
            regions.append(dict(id=sid, index=ridx[sid], name=name, kind="sea", center=tile_m((s["sx"] / s["tiles"], s["sy"] / s["tiles"])),
                                tiles=s["tiles"], coastal=True, neighbors=sorted(adj[sid]), goods=dict(grain=0, bronze=0, silver=0, favor=0)))
        by_id = {r["id"]: r for r in regions}
        harbors = [dict(id=h["id"], region=h["region"], position=tile_m((h["tile"][0] + .5, h["tile"][1] + .5)), faces=h["toward"]) for h in self.harbors]
        hb = {h["region"]: h for h in harbors if h["id"].count("_") == 2}   # home harbors have no suffix
        homes = {}
        for f in FACTIONS:
            h = [x for x in harbors if x["id"] == f"harbor_home_{f}"][0]
            homes[f] = dict(region=f"home_{f}", capital=by_id[f"home_{f}"]["center"], spawn_radius_m=40, harbor=h["position"], harbor_id=h["id"],
                            fleet=dict(ships=2, ferry=True, guess=True),
                            note="capital is where the city-builder/RTS core sits; harbor is where the fleet starts; every home is on an island")
        dists = {f: ca.harbor_dist(terr, W, H, (int(homes[f]["harbor"][0] / TILE_M), int(homes[f]["harbor"][1] / TILE_M))) for f in FACTIONS}
        mons = self.monsters(dists)
        self.lanes()
        lanes = self.lane_list
        hids = sorted(d["id"] for d in isl)
        sched = ca.storm_schedule(S, lanes, hids)
        storms = dict(tick_hz=60, season_ticks=ca.SEASON_TICKS, seasons=ca.SEASONS, cut_min=2, cut_max=3, announce_ahead_seasons=1,
                      guess=True, schedule=sched,
                      note="GUESS: a season is 6 minutes (Troy siege timer). schedule[s] cuts lanes during season s; it is announced at "
                           "announced_tick = active_from_tick - season_ticks (season 0 in the lobby, tick -21600). Derived from the map seed: "
                           "splitmix64(seed ^ fnv1a64('storm:<season>:<try>:<k>')) picks lanes, skipping lanes cut last season, retrying until "
                           "the remaining lanes connect every harbor.")
        layers = {}
        for name, data in (("terrain", terr), ("height", self.hgt), ("region", region)):
            layers[name] = dict(file=f"{name}.bin", bytes_per_tile=1, sha256=hashlib.sha256(data).hexdigest())
        doc = dict(
            format=1, id="archipelago_proto", name="Archipelago (prototype)", seed=S, symmetry="none",
            size_tiles=[W, H], tile_m=TILE_M, size_m=[W * TILE_M, H * TILE_M],
            axes="x east, y south, metres from north-west corner; height in metres",
            layers=layers,
            overlay=dict(file="overlay.bin", bytes_per_tile=1, sha256=hashlib.sha256(ov).hexdigest(),
                         values={"0": "none", "1": "river", "2": "road", "3": "ford", "4": "cliff"}),
            terrain_types=[dict(id=i, name=n, walkable=w, buildable=b, sailable=s) for i, (n, w, b, s) in enumerate(TERRAIN)],
            factions=FACTIONS, goods=GOODS, regions=regions, homes=homes, harbors=harbors, sea_lanes=lanes,
            storms=storms, monsters=mons, hazards=[],
            islands=[dict(region=d["id"], kind=d["kind"], tiles=by_id[d["id"]]["tiles"], foot_connected_to_other_islands=False) for d in isl])
        self.dists = dists
        return doc


HEROIC_TILES = 25.0   # chamfer pre-filter; the exact 400 m clearance is checked afterwards


# ---------------------------------------------------------------------- search
def evaluate(seed):
    g = Gen(seed)
    try:
        doc = g.build()
        f = ca.fairness(doc, g.terr, g.region, g.dists)
    except ValueError as e:
        return dict(seed=seed, score=None, ok=False, note=str(e))
    return dict(seed=seed, score=f["score"], ok=f["ok"], spreads=f["spreads"])


def search(seed, n, jobs):
    seeds = list(range(seed, seed + n))
    if jobs <= 1:
        res = [evaluate(s) for s in seeds]
    else:
        with multiprocessing.Pool(jobs) as pool:
            res = list(pool.imap_unordered(evaluate, seeds, chunksize=4))
    res.sort(key=lambda t: t["seed"])
    return res


def print_table(table, chosen):
    keys = ["center_sea_m", "city_sea_m", "monster_sea_m", "goods_nearest", "home_area_tiles"]
    print("seed  score   ok  " + " ".join(k[:9].rjust(9) for k in keys))
    for t in sorted(table, key=lambda t: (t["score"] is None, t["score"] or 0))[:16]:
        sp = t.get("spreads")
        cells = " ".join(f"{sp[k]:9.1%}" for k in keys) if sp else t.get("note", "")
        print(f"{t['seed']:4d} {t['score'] if t['score'] is not None else float('nan'):6.3f}  "
              f"{'Y' if t['ok'] else 'n'}{'*' if t['seed'] == chosen else ' '} {cells}")
    notes = {}
    for t in table:
        if t["score"] is None:
            notes[t["note"]] = notes.get(t["note"], 0) + 1
    if notes:
        print("failed builds: " + "; ".join(f"{k} x{v}" for k, v in sorted(notes.items())))


PALETTE = {DEEP: (20, 52, 96), SHALLOW: (52, 110, 150), BEACH: (222, 205, 150), PLAIN: (120, 160, 80),
           FOREST: (62, 112, 62), HILL: (150, 140, 90), MOUNTAIN: (130, 126, 122)}


def write_preview(path, terr, hgt, region, ov, doc, scale=5):
    w, h = W * scale, H * scale
    px = bytearray(w * h * 3)

    def put(x, y, c):
        if 0 <= x < w and 0 <= y < h:
            o = (y * w + x) * 3
            px[o:o + 3] = bytes(c)
    for y in range(H):
        for x in range(W):
            i = y * W + x
            c = PALETTE[terr[i]]
            if terr[i] >= BEACH:
                sh = 1.0 + (hgt[i] - 60) / 600.0
                c = tuple(max(0, min(255, int(v * sh))) for v in c)
            if ov[i] == 2:
                c = (150, 110, 70)
            for dy in range(scale):
                for dx in range(scale):
                    put(x * scale + dx, y * scale + dy, c)
    col = {"sparta": (210, 40, 40), "thebes": (150, 60, 200), "athens": (240, 240, 250), "argo": (240, 180, 30)}

    def dot(mx, my, c, r=4):
        for dy in range(-r, r + 1):
            for dx in range(-r, r + 1):
                put(int(mx / TILE_M * scale) + dx, int(my / TILE_M * scale) + dy, c)
    for ln in doc["sea_lanes"]:
        for a, b in zip(ln["waypoints"], ln["waypoints"][1:]):
            n = int(max(abs(b[0] - a[0]), abs(b[1] - a[1])) / TILE_M * scale) + 1
            for k in range(0, n, 3):
                dot(a[0] + (b[0] - a[0]) * k / n, a[1] + (b[1] - a[1]) * k / n, (200, 215, 235), 0)
    for hb in doc["harbors"]:
        dot(*hb["position"], (40, 40, 40), 2)
    for fac, hm in doc["homes"].items():
        dot(*hm["capital"], col[fac], 6)
    for r in doc["regions"]:
        if r["kind"] in ("neutral_city", "shrine"):
            dot(*r["center"], (255, 255, 255), 3)
    for m in doc["monsters"]:
        dot(*m["position"], {"legend": (255, 40, 200), "heroic": (255, 90, 0), "minor": (0, 0, 0)}[m["tier"]], 3 if m["tier"] != "legend" else 5)
    raw = b"".join(b"\x00" + bytes(px[y * w * 3:(y + 1) * w * 3]) for y in range(h))

    def chunk(t, d):
        c = struct.pack(">I", len(d)) + t + d
        return c + struct.pack(">I", zlib.crc32(t + d) & 0xFFFFFFFF)
    with open(path, "wb") as f:
        f.write(b"\x89PNG\r\n\x1a\n" + chunk(b"IHDR", struct.pack(">IIBBBBB", w, h, 8, 2, 0, 0, 0))
                + chunk(b"IDAT", zlib.compress(raw, 9)) + chunk(b"IEND", b""))


def main(outdir, seed, n, jobs):
    t0 = time.time()
    table = search(seed, n, jobs)
    ok = [t for t in table if t["ok"]]
    if not ok:
        print_table(table, None)
        sys.exit("no candidate passed the hard limits; widen --candidates")
    best = min(ok, key=lambda t: (t["score"], t["seed"]))
    g = Gen(best["seed"])
    doc = g.build()
    f = ca.fairness(doc, g.terr, g.region, g.dists)
    print_table(table, best["seed"])
    top = sorted(ok, key=lambda t: (t["score"], t["seed"]))[:8]
    doc["fairness"] = dict(
        limit=f["limit"], score=f["score"], spreads=f["spreads"], values=f["values"],
        search=dict(first_seed=seed, candidates=n, passed=len(ok), built=sum(t["score"] is not None for t in table),
                    top=[dict(seed=t["seed"], score=t["score"]) for t in top]))
    for name, data in (("terrain", g.terr), ("height", g.hgt), ("region", g.region), ("overlay", g.ov)):
        with open(os.path.join(outdir, f"{name}.bin"), "wb") as fh:
            fh.write(data)
    with open(os.path.join(outdir, "map.json"), "w") as fh:
        json.dump(doc, fh, indent=1)
        fh.write("\n")
    write_preview(os.path.join(outdir, "preview.png"), g.terr, g.hgt, g.region, g.ov, doc)
    print(f"chosen seed {doc['seed']} score {f['score']}  ({time.time() - t0:.0f}s, {jobs} jobs)")


if __name__ == "__main__":
    args = sys.argv[1:]
    seed, n, out, jobs = SEED, 64, None, min(os.cpu_count() or 1, 8)
    while args:
        a = args.pop(0)
        if a == "--seed":
            seed = int(args.pop(0))
        elif a == "--candidates":
            n = int(args.pop(0))
        elif a == "--jobs":
            jobs = int(args.pop(0))
        else:
            out = a
    out = out or os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "..", "maps", "archipelago_proto")
    os.makedirs(out, exist_ok=True)
    main(out, seed, n, jobs)
