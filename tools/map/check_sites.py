#!/usr/bin/env python3
"""check_sites.py - checks for sites.json (building plots and cover; see docs/world-sites.md).

Usage: check_sites.py maps/crete_proto [maps/troy_proto ...]
check_map.py calls check_sites(m, base, check) when the map dir holds a sites.json.
Checks: stale sha256 of the layers and map.json, plots on buildable flat ground with no river / cliff / wall /
road / ford tile under them, no overlap (gap), docks on beach next to water, balanced counts per home (10 %),
Troy inside / outside the walls, cover not on water or overlay tiles, not inside 20 m of a lair, not on plots,
cover value rule, home cover fairness (15 %), and determinism (regenerate in a temp dir and compare bytes).
"""
import json
import math
import os
import sys
import tempfile

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import gen_sites as G  # noqa: E402


def check_sites(m, base, check):
    path = os.path.join(base, "sites.json")
    raw = open(path).read()
    S = json.loads(raw)
    W = G.World(base)
    check(S.get("format") == 1 and S.get("map_id") == m["id"], "sites.json: format 1 and map id match")
    stale = [k for k, v in W.src.items() if S["source_sha256"].get(k) != v]
    if S.get("map_json_sha256") != W.map_sha:
        stale.append("map.json")
    check(not stale, "sites.json is not stale (layers + map.json sha256)" + (f": stale {stale}" if stale else ""))
    check(S.get("symmetry") == "none", "sites.json declares symmetry none")
    plots, cover = S["plots"], S["cover"]
    ids = [p["id"] for p in plots] + [c["id"] for c in cover]
    check(len(ids) == len(set(ids)), f"{len(plots)} plots + {len(cover)} cover objects have unique ids")

    # ---- plots
    sizes = {"small": 12, "medium": 24, "large": 48}
    kinds = {"house", "farm", "barracks", "temple", "market", "wall_tower", "dock"}
    bad = []
    for p in plots:
        if p["size"] not in sizes or p["w"] != sizes[p["size"]] or p["kind"] not in kinds or p["yaw"] % 90:
            bad.append(p["id"] + " fields")
            continue
        hs = p["w"] // 2
        if p["x"] % 2 or p["y"] % 2:
            bad.append(p["id"] + " not on the 2 m grid")
        if p["kind"] == "dock":
            tx, ty = p["x"] // 16, p["y"] // 16
            near = any(0 <= tx + a < W.W and 0 <= ty + b < W.H and W.terr[ty + b, tx + a] <= 1
                       for a in (-1, 0, 1) for b in (-1, 0, 1))
            if W.terr[ty, tx] != 2 or not near:
                bad.append(p["id"] + " dock not on a beach next to water")
        for ty in range((p["y"] - hs) // 16, (p["y"] + hs - 1) // 16 + 1):
            for tx in range((p["x"] - hs) // 16, (p["x"] + hs - 1) // 16 + 1):
                if not (0 <= tx < W.W and 0 <= ty < W.H):
                    bad.append(p["id"] + " off map")
                elif W.ov[ty, tx] != 0:
                    bad.append(p["id"] + " on river/road/ford/cliff/wall tile")
                elif W.terr[ty, tx] not in G.ALLOWED[p["size"]]:
                    bad.append(p["id"] + " on unbuildable terrain")
                elif W.slope[ty, tx] > G.SLOPE_LIMIT[p["size"]]:
                    bad.append(p["id"] + " too steep")
        if W.region_of(p["x"], p["y"]) != p["region"]:
            bad.append(p["id"] + " region mismatch")
    check(not bad, "every plot is on flat buildable land, off river/cliff/wall/road/ford tiles, docks on beach"
          + (f" ({len(bad)} bad, e.g. {bad[0]})" if bad else ""))
    over = 0
    for i, a in enumerate(plots):
        for b in plots[i + 1:]:
            if abs(a["x"] - b["x"]) < (a["w"] + b["w"]) // 2 + G.PLOT_GAP_M and \
                    abs(a["y"] - b["y"]) < (a["w"] + b["w"]) // 2 + G.PLOT_GAP_M:
                over += 1
    check(over == 0, f"plots keep a {G.PLOT_GAP_M} m gap, no overlaps ({over} violations)")
    lair_bad = sum(1 for p in plots for (lx, ly) in W.avoid
                   if (p["x"] * 10 - lx) ** 2 + (p["y"] * 10 - ly) ** 2 < (G.LAIR_PLOT_CLEAR_M * 10) ** 2)
    check(lair_bad == 0, "no plot within 30 m of a lair")
    if W.islands:       # archipelago: every harbor has docks within 40 m, none of the islands is empty
        for h in m["harbors"]:
            near = [p for p in plots if p["kind"] == "dock" and p["region"] == h["region"] and
                    math.hypot(p["x"] - h["position"][0], p["y"] - h["position"][1]) <= G.DOCK_REACH_M + 8]
            hid = any(math.hypot(h["position"][0] - mo["position"][0], h["position"][1] - mo["position"][1]) < 60
                      for mo in m["monsters"] if "position" in mo)
            if h["region"] != "isle_center" and not hid:   # steep Crown coast / a monster at the harbor may leave none
                check(near, "harbor %s has a dock within 40 m" % h["id"])
    # balance per home (non-dock plots per size class) within 10 %
    fair = {}
    for f in m["homes"]:
        fair[f] = {k: sum(1 for p in plots if p["site"] == "home_" + f and p["kind"] != "dock" and p["size"] == k)
                   for k in sizes}
    for k in sizes:
        v = [fair[f][k] for f in fair]
        check(max(v) == 0 or min(v) >= 0.9 * max(v), f"home plots per size class balanced: {k} {dict(zip(fair, v))}")
    docks = {f: sum(1 for p in plots if p["site"] == "home_" + f and p["kind"] == "dock")
             for f in m["homes"] if m["homes"][f].get("harbor")}
    if docks:
        check(max(docks.values()) <= 1.1 * min(docks.values()), f"home docks balanced among coastal homes {docks}")
    for cls in ("neutral", "port", "siege_camp"):
        sites = [s["id"] for s in S["sites"] if s["class"] == ("troy_camp" if cls == "siege_camp" else cls)]
        if len(sites) > 1:
            for k in sizes:
                v = [sum(1 for p in plots if p["site"] == sid and p["kind"] != "dock" and p["size"] == k) for sid in sites]
                check(min(v) >= 0.9 * max(v), f"{cls} sites balanced: {k} {v}")
    check(all(any(p["site"] == s["id"] for p in plots) for s in S["sites"] if s["class"] in ("home", "centre", "neutral", "port", "troy_inner", "troy_camp")),
          "every home, centre, neutral city, port and Troy site has plots")
    poly = G.poly_dm(m)
    if poly:
        import numpy as np
        for mode, cls in (("inside", "troy_inner"), ("outside", "troy_camp")):
            ps = [p for p in plots if next(s for s in S["sites"] if s["id"] == p["site"])["class"] == cls]
            X, Y = np.array([p["x"] for p in ps]), np.array([p["y"] for p in ps])
            ok = G.poly_ok(poly, mode, X, Y, 60, 0)
            check(len(ps) > 0 and ok.all(), f"{len(ps)} Troy {cls} plots lie {mode} the walls")

    # ---- cover
    cbad = []
    cv_tab = G.COVER
    for c in cover:
        k = c["kind"]
        if k not in cv_tab or c["yaw"] % 15 or c["cover"] not in ("half", "full"):
            cbad.append(c["id"] + " fields")
            continue
        (wl, wh), (dl, dh), (hl, hh) = cv_tab[k]
        if not (wl <= round(c["w"] * 10) <= wh and dl <= round(c["d"] * 10) <= dh and hl <= round(c["h"] * 10) <= hh):
            cbad.append(c["id"] + " size out of range")
        want = "full" if (round(c["h"] * 10) >= 15 and k != "olive_clump") else "half"
        if c["cover"] != want:
            cbad.append(c["id"] + " cover value rule")
        r = math.hypot(c["w"], c["d"]) / 2
        for ty in range(int((c["y"] - r) // 16), int((c["y"] + r) // 16) + 1):
            for tx in range(int((c["x"] - r) // 16), int((c["x"] + r) // 16) + 1):
                if not (0 <= tx < W.W and 0 <= ty < W.H) or W.terr[ty, tx] <= 1 or W.ov[ty, tx] != 0:
                    cbad.append(c["id"] + " on water or river/road/ford/cliff/wall")
        if W.region_of(int(c["x"]), int(c["y"])) != c["region"]:
            cbad.append(c["id"] + " region mismatch")
    check(not cbad, "cover is on dry land off overlay tiles, sizes in range, value rule holds"
          + (f" ({len(cbad)} bad, e.g. {cbad[0]})" if cbad else ""))
    lv = min([math.hypot(c["x"] - lx / 10, c["y"] - ly / 10) for c in cover for (lx, ly) in W.avoid] or [999])
    check(lv >= 20, f"no cover within 20 m of a lair centre (nearest {lv:.1f} m, {len(W.avoid)} lair / monster points)")
    pv = 0
    for c in cover:
        r = math.hypot(c["w"], c["d"]) / 2
        for p in plots:
            hs = p["w"] / 2
            if abs(c["x"] - p["x"]) < hs + r and abs(c["y"] - p["y"]) < hs + r:
                pv += 1
    check(pv == 0, f"no cover overlaps a plot ({pv} violations)")
    # cover per home within 15 %
    cnt = {f: sum(1 for c in cover if (c["x"] - hm["capital"][0]) ** 2 + (c["y"] - hm["capital"][1]) ** 2 <= G.HOME_DISK_M ** 2)
           for f, hm in m["homes"].items()}
    check(min(cnt.values()) >= 0.85 * max(cnt.values()), f"cover within 200 m of each capital within 15%: {cnt}")
    check(cnt == S["fairness"]["cover_within_200m"], "recorded home cover counts match a recount")
    ctx = {k: sum(1 for c in cover if c["ctx"] == k) for k in G.CTX_RANK}
    check(ctx["gate"] + ctx["lair"] + ctx["ford"] + ctx["settle"] + ctx["road"] > 0, f"cover contexts {ctx}")
    rc = G.count_by_region(W, plots, cover)
    check(rc == S["counts"]["regions"], "per-region counts match a recount")

    # ---- determinism
    with tempfile.TemporaryDirectory() as td:
        doc, _ = G.generate(base)
        open(os.path.join(td, "sites.json"), "w").write(G.dumps(doc))
        again = open(os.path.join(td, "sites.json")).read()
    check(again == raw, "regenerating sites.json to a temp dir gives identical bytes (deterministic, not stale)")


def main(argv):
    fails = [0]

    def check(ok, msg):
        print(("ok   " if ok else "FAIL ") + msg)
        fails[0] += 0 if ok else 1
    for base in argv:
        print("== " + base)
        check_sites(json.load(open(os.path.join(base, "map.json"))), base, check)
    print("FAILED" if fails[0] else "all checks passed")
    return 1 if fails[0] else 0


if __name__ == "__main__":
    sys.exit(main(sys.argv[1:] or ["maps/crete_proto"]))
