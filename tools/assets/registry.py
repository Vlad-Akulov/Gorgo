#!/usr/bin/env python3
"""Generate Gorgo prototype placeholder models (.glb) and assets/manifest.json.

Run from anywhere:  python3 tools/assets/gen_assets.py

Format (docs/prototype.md, "Assets"): assets/models/<entity>.glb, 1 unit = 1 m,
Y up, model faces -Z, origin at ground level at the footprint centre, under 5000
triangles, at most two flat-colour materials (more only where an asset asks, with mats=). Builders below are written facing
+Z for convenience; main() turns them 180 degrees about Y before writing.

Each model has a primary colour (the faction colour, large surfaces) and an
accent colour (skin, metal, trim). Faction colours: Sparta crimson, Thebes
sickly green, Athens blue and whitewash, Argo teal, neutral stone and ochre.
These are stand-ins; keep entity names stable so scenes do not break.
"""
import math
import os

from mesh import Mesh, write_glb  # noqa: F401

ROOT = os.path.abspath(os.path.join(os.path.dirname(__file__), "..", ".."))
OUT = os.path.join(ROOT, "assets")
MAX_TRIS = 5000

STONE = (0.62, 0.59, 0.52)
WOOD = (0.45, 0.30, 0.17)
TERRA = (0.72, 0.38, 0.22)
SKIN = (0.80, 0.62, 0.48)
GOLD = (0.85, 0.68, 0.20)

ASSETS = []


def asset(name, faction, role, primary, accent, radius, prototype0=False, floating=False, mats=2):
    def deco(fn):
        ASSETS.append(dict(name=name, faction=faction, role=role, primary=primary,
                           accent=accent, radius=radius, p0=prototype0, floating=floating, mats=mats, fn=fn))
        return fn
    return deco


def humanoid(m, A, B, height, bulk=1.0, helmet=True, crest=False):
    """Blocky person. A = primary (torso, helmet), B = accent (limbs, head)."""
    s = height / 1.8
    for x in (-0.12, 0.12):
        m.box(B, (x * s, 0, 0), (0.16 * s, 0.85 * s, 0.18 * s))
    m.box(A, (0, 0.85 * s, 0), (0.5 * s * bulk, 0.6 * s, 0.28 * s))
    for x in (-0.33, 0.33):
        m.box(B, (x * s * bulk, 0.9 * s, 0), (0.12 * s, 0.5 * s, 0.12 * s))
    m.sphere(B, (0, 1.6 * s, 0), 0.14 * s)
    if helmet:
        m.sphere(A, (0, 1.64 * s, 0), 0.16 * s, squash=0.9)
        if crest:
            m.box(A, (0, 1.78 * s, -0.04 * s), (0.05 * s, 0.2 * s, 0.34 * s))




def build(a):
    m = Mesh()
    pa = m.material(a["name"] + "_primary", a["primary"])
    pb = m.material(a["name"] + "_accent", a["accent"], 0.5, 0.2)
    a["fn"](m, pa, pb)
    m.flip_front()  # builders face +Z; the format wants -Z
    return m
