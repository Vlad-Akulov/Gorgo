#!/usr/bin/env python3
"""Validate assets/behavior/monsters_{a,b}.json (stdlib only).

Usage: python3 tools/assets/check_behavior.py
Exit status is non-zero on any error.
"""
import glob
import json
import os
import re
import sys

ROOT = os.path.abspath(os.path.join(os.path.dirname(__file__), "..", ".."))
FILES = ["assets/behavior/monsters_a.json", "assets/behavior/monsters_b.json", "assets/behavior/monsters_map.json"]
TIERS = ["legend", "heroic", "minor", "common"]
GAITS = {"biped", "quadruped", "serpent", "winged", "hover", "stationary",
         "multi_headed", "swimmer"}
WATER = {"none", "shore", "sea"}
ATTACKS = {"melee", "ranged", "charge", "stomp", "breath", "none"}
K_COORD_LIMIT = 1 << 22
K_MAX_SPEED_CMPS = 100000
SNAP_CM = 100  # snap_radius_cm: fixed by the converter, not a data field

errors = []


def err(where, msg):
    errors.append((where, msg))


def num(v):
    return isinstance(v, (int, float)) and not isinstance(v, bool)


def neutral_monsters(manifest):
    """Neutral manifest entities built by tools/assets/packs/monsters*.py, plus minotaur."""
    names = set()
    for p in glob.glob(os.path.join(ROOT, "tools/assets/packs/monsters*.py")):
        with open(p) as f:
            names.update(re.findall(r'@asset\(\s*"([a-z0-9_]+)"\s*,\s*NEUTRAL', f.read()))
    names.add("minotaur")
    neutral = {e["entity"] for e in manifest if e["faction"] == "neutral"}
    return names & neutral


DUPS = []


def _hook(pairs):
    d = {}
    for k, v in pairs:
        if k in d:
            DUPS.append(k)
        d[k] = v
    return d


def to_cm(x):
    return int(round(x * 100))


def convert(e):
    """Data entry -> AggroConfig (wander.h field names) + patrol speed cm/s."""
    a, s = e["aggro"], e["speed_mps"]
    cfg = {
        "aggro_radius_cm": to_cm(a["aggro_m"]),
        "leash_radius_cm": to_cm(a["leash_m"]),
        "tether_radius_cm": to_cm(a["tether_m"]),
        "reaggro_radius_cm": to_cm(a["reaggro_m"]),
        "melee_radius_cm": to_cm(a["melee_m"]),
        "snap_radius_cm": SNAP_CM,
        "chase_speed_cmps": to_cm(s["chase"]),
        "return_speed_cmps": to_cm(s["return"]),
    }
    return cfg, to_cm(s["patrol"])


def valid_cpp(a, patrol_cmps):
    """Mirror of wander.cpp valid(AggroConfig, Route); returns failed clauses."""
    checks = [
        ("aggro_radius_cm > 0", a["aggro_radius_cm"] > 0),
        ("leash_radius_cm > aggro_radius_cm", a["leash_radius_cm"] > a["aggro_radius_cm"]),
        ("tether_radius_cm > 0", a["tether_radius_cm"] > 0),
        ("reaggro_radius_cm <= aggro_radius_cm", a["reaggro_radius_cm"] <= a["aggro_radius_cm"]),
        ("melee_radius_cm < aggro_radius_cm", a["melee_radius_cm"] < a["aggro_radius_cm"]),
        ("chase_speed_cmps > 0", a["chase_speed_cmps"] > 0),
        ("chase_speed_cmps <= kMaxSpeedCmps", a["chase_speed_cmps"] <= K_MAX_SPEED_CMPS),
        ("return_speed_cmps > route speed", a["return_speed_cmps"] > patrol_cmps),
        ("return_speed_cmps <= kMaxSpeedCmps", a["return_speed_cmps"] <= K_MAX_SPEED_CMPS),
        ("leash_radius_cm <= kCoordLimit", a["leash_radius_cm"] <= K_COORD_LIMIT),
        ("tether_radius_cm <= kCoordLimit", a["tether_radius_cm"] <= K_COORD_LIMIT),
        ("snap_radius_cm > 0", a["snap_radius_cm"] > 0),
        ("patrol speed 0 < s <= kMaxSpeedCmps (Route)", 0 < patrol_cmps <= K_MAX_SPEED_CMPS),
    ]
    return [n for n, ok in checks if not ok]


def check_entry(w, name, e, terrains, region_ids, man):
    def need(d, key, where):
        if not isinstance(d, dict) or key not in d:
            err(w, f"{name}: missing {where}{key}")
            return None
        return d[key]

    if not isinstance(e, dict):
        err(w, f"{name}: entry is not an object")
        return False
    ok = True
    tier = need(e, "tier", "")
    if tier not in TIERS:
        err(w, f"{name}: bad tier {tier!r}"); ok = False
    gait = need(e, "gait", "")
    if gait not in GAITS:
        err(w, f"{name}: bad gait {gait!r}"); ok = False

    h = need(e, "habitat", "")
    if isinstance(h, dict):
        t = h.get("terrain")
        if not isinstance(t, list) or not t:
            err(w, f"{name}: habitat.terrain must be non-empty list"); ok = False
        else:
            for x in t:
                if x not in terrains:
                    err(w, f"{name}: unknown terrain {x!r} (valid: {sorted(terrains)})"); ok = False
        r = h.get("regions")
        if not isinstance(r, list) or not r:
            err(w, f"{name}: habitat.regions must be non-empty list"); ok = False
        else:
            for x in r:
                if not isinstance(x, str) or not (x == "labyrinth" or any(i.startswith(x) for i in region_ids)):
                    err(w, f"{name}: region prefix {x!r} matches no region id"); ok = False
        if h.get("water") not in WATER:
            err(w, f"{name}: habitat.water {h.get('water')!r} not in {sorted(WATER)}"); ok = False
        if not isinstance(h.get("nocturnal"), bool):
            err(w, f"{name}: habitat.nocturnal must be bool"); ok = False
    elif h is not None or "habitat" in e:
        err(w, f"{name}: habitat not an object"); ok = False

    g = need(e, "group", "")
    if isinstance(g, dict):
        mn, mx = g.get("min"), g.get("max")
        if not (isinstance(mn, int) and isinstance(mx, int) and not isinstance(mn, bool)
                and not isinstance(mx, bool) and 1 <= mn <= mx):
            err(w, f"{name}: group min/max must be ints with 1 <= min <= max"); ok = False
        if not isinstance(g.get("flock"), bool):
            err(w, f"{name}: group.flock must be bool"); ok = False

    sp = need(e, "speed_mps", "")
    ag = need(e, "aggro", "")
    # A monster with patrol 0 is anchored (a fixed hazard or a perch): it has no Route, so
    # chase may be 0; everything else needs positive speeds.
    anchored = isinstance(sp, dict) and sp.get("patrol") == 0
    spd_ok = isinstance(sp, dict) and all(num(sp.get(k)) and (sp[k] >= 0 if anchored and k != "return" else sp[k] > 0)
                                          for k in ("patrol", "chase", "return"))
    ag_ok = isinstance(ag, dict) and all(num(ag.get(k)) for k in
                                         ("aggro_m", "leash_m", "tether_m", "reaggro_m", "melee_m"))
    if not spd_ok:
        err(w, f"{name}: speed_mps needs positive numbers patrol/chase/return (patrol and chase may be 0 only when patrol is 0: anchored)"); ok = False
    if not ag_ok:
        err(w, f"{name}: aggro needs numeric aggro_m/leash_m/tether_m/reaggro_m/melee_m"); ok = False
    ps = e.get("pause_s")
    if not (isinstance(ps, list) and len(ps) == 2 and all(num(x) and x >= 0 for x in ps) and ps[0] <= ps[1]) \
            and not (num(ps) and ps >= 0):
        err(w, f"{name}: pause_s must be >=0 number or [min,max] with min<=max (got {ps!r})"); ok = False

    at = need(e, "attack", "")
    if isinstance(at, dict):
        if at.get("kind") not in ATTACKS:
            err(w, f"{name}: attack.kind {at.get('kind')!r} not in {sorted(ATTACKS)}"); ok = False
        for k in ("range_m", "windup_s", "cooldown_s", "damage"):
            v = at.get(k)
            if not num(v) or v < 0:
                err(w, f"{name}: attack.{k} must be number >= 0"); ok = False
        if at.get("kind") not in (None, "none") and num(at.get("damage")) and at["damage"] <= 0:
            err(w, f"{name}: attack.damage must be > 0 unless kind is none"); ok = False
    hp = e.get("health")
    if not num(hp) or hp <= 0:
        err(w, f"{name}: health must be > 0"); ok = False
    if not isinstance(e.get("notes"), str):
        err(w, f"{name}: notes must be string"); ok = False

    if spd_ok:
        if not sp["return"] > sp["patrol"]:
            err(w, f"{name}: speed return ({sp['return']}) must be > patrol ({sp['patrol']})"); ok = False
        if not sp["chase"] >= sp["patrol"]:
            err(w, f"{name}: speed chase ({sp['chase']}) must be >= patrol ({sp['patrol']})"); ok = False
    if ag_ok:
        if not all(ag[k] > 0 for k in ("aggro_m", "leash_m", "tether_m", "melee_m")) or ag["reaggro_m"] < 0:
            err(w, f"{name}: aggro values must be positive (reaggro >= 0)"); ok = False
        if not ag["leash_m"] > ag["aggro_m"]:
            err(w, f"{name}: leash_m ({ag['leash_m']}) must be > aggro_m ({ag['aggro_m']})"); ok = False
        if not ag["reaggro_m"] <= ag["aggro_m"]:
            err(w, f"{name}: reaggro_m ({ag['reaggro_m']}) must be <= aggro_m ({ag['aggro_m']})"); ok = False
        if not ag["melee_m"] < ag["aggro_m"]:
            err(w, f"{name}: melee_m ({ag['melee_m']}) must be < aggro_m ({ag['aggro_m']})"); ok = False
        if not ag["tether_m"] >= ag["leash_m"]:
            err(w, f"{name}: tether_m ({ag['tether_m']}) must be >= leash_m ({ag['leash_m']})"); ok = False
        m = man.get(name)
        if m:
            r = m["radius_m"]
            lo, hi = r + 0.25, r + 3.0
            if not lo - 1e-9 <= ag["melee_m"] <= hi + 1e-9:
                err(w, f"{name}: melee_m {ag['melee_m']} outside radius_m {r} + [0.25, 3] = [{lo:.2f}, {hi:.2f}]"); ok = False
    if ok and not anchored:  # anchored monsters have no Route/Agent: the server treats them as zones
        cfg, patrol = convert(e)
        for clause in valid_cpp(cfg, patrol):
            err(w, f"{name}: C++ valid(AggroConfig, Route) fails: {clause} ({cfg}, patrol_cmps={patrol})"); ok = False
    return ok


def main():
    with open(os.path.join(ROOT, "assets/manifest.json")) as f:
        manifest = json.load(f)
    man = {e["entity"]: e for e in manifest}
    maps = {}
    for mpath in sorted(glob.glob(os.path.join(ROOT, "maps/*/map.json"))):
        with open(mpath) as f:
            maps[os.path.basename(os.path.dirname(mpath))] = json.load(f)
    mp = maps["crete_proto"]
    terrains = {t["name"] for t in mp["terrain_types"]}
    region_ids = [r["id"] for m in maps.values() for r in m["regions"]]
    expected = neutral_monsters(manifest)

    data, owner = {}, {}
    for rel in FILES:
        p = os.path.join(ROOT, rel)
        if not os.path.exists(p):
            err(rel, "file missing"); continue
        try:
            with open(p) as f:
                d = json.load(f, object_pairs_hook=_hook)
        except Exception as ex:
            err(rel, f"invalid JSON: {ex}"); continue
        for k in DUPS:
            err(rel, f"{k}: duplicate key within file (any nesting level)")
        DUPS.clear()
        if not isinstance(d, dict):
            err(rel, "top level must be an object"); continue
        for k, v in d.items():
            if k in owner and owner[k] != rel:
                err(rel, f"{k}: duplicate across files (also in {owner[k]})")
            owner.setdefault(k, rel)
            data[k] = (rel, v)

    for k, (rel, v) in sorted(data.items()):
        if k not in man:
            err(rel, f"{k}: not in assets/manifest.json")
        elif man[k]["faction"] != "neutral":
            err(rel, f"{k}: manifest faction is {man[k]['faction']!r}, expected neutral")
        check_entry(rel, k, v, terrains, region_ids, man)
    for k in sorted(expected - set(data)):
        err("coverage", f"{k}: neutral monster model has no behavior entry")

    # every map monster names its behaviour entry explicitly (no guessing from species)
    for mname, m in maps.items():
        for mon in m["monsters"]:
            tag = f"maps/{mname}: monster {mon['id']}"
            b = mon.get("behavior")
            if not isinstance(b, str):
                err("maps", f"{tag}: missing 'behavior' field"); continue
            if b not in data:
                err("maps", f"{tag}: behavior {b!r} has no entry in assets/behavior"); continue
            e = data[b][1]
            anchored = isinstance(e, dict) and isinstance(e.get("speed_mps"), dict) and e["speed_mps"].get("patrol") == 0
            if "route" in mon and anchored:
                err("maps", f"{tag}: has a route but behavior {b!r} is anchored (patrol speed 0)")
            if "route" not in mon and "position" not in mon:
                err("maps", f"{tag}: needs a route or a position")

    # per-tier summary
    rows = {t: [] for t in TIERS}
    for k, (rel, v) in data.items():
        if isinstance(v, dict) and v.get("tier") in rows:
            rows[v["tier"]].append(v)
    print(f"entries: {len(data)}   expected neutral monster models: {len(expected)}")
    hdr = f"{'tier':8} {'n':>3} {'patrol m/s':>13} {'chase m/s':>13} {'aggro m':>13} {'leash m':>13} {'health':>15}"
    print(hdr); print("-" * len(hdr))

    def rng(vals):
        vals = [x for x in vals if num(x)]
        return f"{min(vals):g}-{max(vals):g}" if vals else "-"
    for t in TIERS:
        r = rows[t]
        def g(a, b):
            return [x.get(a, {}).get(b) if isinstance(x.get(a), dict) else None for x in r]
        print(f"{t:8} {len(r):>3} {rng(g('speed_mps','patrol')):>13} {rng(g('speed_mps','chase')):>13} "
              f"{rng(g('aggro','aggro_m')):>13} {rng(g('aggro','leash_m')):>13} {rng([x.get('health') for x in r]):>15}")

    by_file = {}
    for w, m in errors:
        by_file.setdefault(w, []).append(m)
    if errors:
        print(f"\n{len(errors)} ERROR(S)")
        for w, ms in by_file.items():
            print(f"\n[{w}] {len(ms)}")
            for m in ms:
                print("  - " + m)
        return 1
    print("\nOK")
    return 0


if __name__ == "__main__":
    sys.exit(main())
