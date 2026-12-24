#!/usr/bin/env python3
"""Generate Gorgo prototype placeholder models (.glb) and assets/manifest.json.

Run from anywhere:  python3 tools/assets/gen_assets.py

Assets live in tools/assets/packs/*.py (one module per theme) and register
themselves with registry.asset. See registry.py for the format rules, which
come from docs/prototype.md ("Assets").
"""
import importlib
import json
import os
import pkgutil
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import packs  # noqa: E402
from registry import ASSETS, MAX_TRIS, OUT, build, write_glb  # noqa: E402

for _m in sorted(pkgutil.iter_modules(packs.__path__), key=lambda m: m.name):
    importlib.import_module("packs." + _m.name)


def main():
    os.makedirs(os.path.join(OUT, "models"), exist_ok=True)
    seen, rows = set(), []
    for a in ASSETS:
        assert a["name"] not in seen, "duplicate asset " + a["name"]
        seen.add(a["name"])
        m = build(a)
        assert len(m.tris) <= a["mats"], a["name"]
        assert m.tri_count() < MAX_TRIS, a["name"]
        lo, hi = m.bounds()
        assert a.get("floating") or abs(lo[1]) < 1e-6, f"{a['name']} must sit on the ground (min y = {lo[1]})"
        write_glb(m, os.path.join(OUT, "models", a["name"] + ".glb"), a["name"])
        rows.append(dict(entity=a["name"], file=f"models/{a['name']}.glb", height_m=round(hi[1], 2),
                         radius_m=a["radius"], faction=a["faction"], prototype0=a["p0"],
                         triangles=m.tri_count(), role=a["role"]))
        print(f'{a["name"]}: {m.tri_count()} tris, {hi[1]:.2f} m')
    with open(os.path.join(OUT, "manifest.json"), "w") as f:
        f.write("[\n" + ",\n".join(json.dumps(r) for r in rows) + "\n]\n")


if __name__ == "__main__":
    main()
