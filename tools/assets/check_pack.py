#!/usr/bin/env python3
"""Build and check ONE pack without touching assets/ (safe to run in parallel).

    python3 tools/assets/check_pack.py units_a /tmp/out_units_a

Writes the pack's .glb files and contact.png (needs trimesh, numpy, matplotlib)
into the output directory. Exits non-zero if any format rule is broken.
"""
import importlib
import os
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from registry import ASSETS, MAX_TRIS, build, write_glb  # noqa: E402


def main():
    pack, out = sys.argv[1], sys.argv[2]
    core = importlib.import_module("packs.core")
    mod = importlib.import_module("packs." + pack)
    import json
    from registry import OUT
    core_names = {a["name"] for a in ASSETS if a["fn"].__module__ == core.__name__}
    with open(os.path.join(OUT, "manifest.json")) as f:  # names already taken by merged packs
        core_names |= {r["entity"] for r in json.load(f)}
    mine = [a for a in ASSETS if a["fn"].__module__ == mod.__name__]
    core_names -= {a["name"] for a in mine}  # re-running your own pack is fine
    if not mine:
        sys.exit("no assets registered by packs." + pack)
    os.makedirs(out, exist_ok=True)
    bad, seen = 0, set()
    for a in mine:
        problems = []
        if a["name"] in core_names or a["name"] in seen:
            problems.append("duplicate name")
        seen.add(a["name"])
        m = build(a)
        lo, hi = m.bounds()
        if len(m.tris) > a["mats"]:
            problems.append(f"{len(m.tris)} materials")
        if m.tri_count() >= MAX_TRIS:
            problems.append("too many triangles")
        if not a.get("floating") and abs(lo[1]) > 1e-6:
            problems.append(f"min y {lo[1]:.3f}, must be 0")
        write_glb(m, os.path.join(out, a["name"] + ".glb"), a["name"])
        print(f'{"FAIL" if problems else "ok  "} {a["name"]}: {m.tri_count()} tris, {hi[1]:.2f} m high {problems or ""}')
        bad += bool(problems)
    contact_sheet(out, [a["name"] for a in mine])
    sys.exit(1 if bad else 0)


def contact_sheet(out, names):
    import matplotlib
    matplotlib.use("Agg")
    import matplotlib.pyplot as plt
    import numpy as np
    import trimesh
    from mpl_toolkits.mplot3d.art3d import Poly3DCollection
    cols = 6
    rows = (len(names) + cols - 1) // cols
    fig = plt.figure(figsize=(cols * 3.4, rows * 3.4))
    for i, n in enumerate(names):
        sc = trimesh.load(os.path.join(out, n + ".glb"))
        ax = fig.add_subplot(rows, cols, i + 1, projection="3d")
        for g in sc.geometry.values():
            col = np.array(g.visual.material.baseColorFactor[:3], dtype=float)
            col = col / 255 if col.max() > 1 else col
            tri = g.vertices[g.faces][:, :, [0, 2, 1]]
            sh = 0.45 + 0.55 * np.clip(g.face_normals @ np.array([0.3, 0.5, 0.8]), 0, 1)
            ax.add_collection3d(Poly3DCollection(tri, facecolors=[np.clip(col * s, 0, 1) for s in sh]))
        b = sc.bounds
        c = b.mean(0)
        r = (b[1] - b[0]).max() / 2
        ax.set_xlim(c[0] - r, c[0] + r)
        ax.set_ylim(c[2] - r, c[2] + r)
        ax.set_zlim(b[0][1], b[0][1] + 2 * r)
        ax.view_init(22, -50)
        ax.set_axis_off()
        ax.set_title(n, fontsize=8)
    fig.savefig(os.path.join(out, "contact.png"), dpi=60)


if __name__ == "__main__":
    main()
