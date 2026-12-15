#!/usr/bin/env python3
"""Generate Gorgo prototype placeholder models (.glb) and assets/manifest.json.

Run from anywhere:  python3 tools/assets/gen_assets.py

Format (docs/prototype.md, "Assets"): assets/models/<entity>.glb, 1 unit = 1 m,
Y up, model faces -Z, origin at ground level at the footprint centre, under 5000
triangles, at most two flat-colour materials. Builders below are written facing
+Z for convenience; main() turns them 180 degrees about Y before writing.

Each model has a primary colour (the faction colour, large surfaces) and an
accent colour (skin, metal, trim). Faction colours: Sparta crimson, Thebes
sickly green, Athens blue and whitewash, Argo teal, neutral stone and ochre.
These are stand-ins; keep entity names stable so scenes do not break.
"""
import json
import math
import os
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from mesh import Mesh, write_glb  # noqa: E402

ROOT = os.path.abspath(os.path.join(os.path.dirname(__file__), "..", ".."))
OUT = os.path.join(ROOT, "assets")
MAX_TRIS = 5000

STONE = (0.62, 0.59, 0.52)
WOOD = (0.45, 0.30, 0.17)
TERRA = (0.72, 0.38, 0.22)
SKIN = (0.80, 0.62, 0.48)
GOLD = (0.85, 0.68, 0.20)

ASSETS = []


def asset(name, faction, role, primary, accent, radius, prototype0=False):
    def deco(fn):
        ASSETS.append(dict(name=name, faction=faction, role=role, primary=primary,
                           accent=accent, radius=radius, p0=prototype0, fn=fn))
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


# ---- Prototype 0 entities (names fixed by docs/prototype.md) -----------------

@asset("spartan_hero", "sparta", "Sparta FPS player body, seen by the RTS player and other Spartans",
       (0.62, 0.10, 0.10), (0.72, 0.52, 0.22), 0.5, True)
def spartan_hero(m, A, B):
    humanoid(m, A, B, 1.85, 1.15, crest=True)
    m.cyl(B, (0.5, 0, 0.2), 0.03, 2.2, 5)
    m.cyl(B, (0.5, 2.2, 0.2), 0.05, 0.25, 5, r_top=0.0)
    m.cyl(A, (-0.45, 0.55, 0.15), 0.34, 0.05, 10, rot=(math.pi / 2, 0, 0))  # shield


@asset("theban_runner", "thebes", "Cheap fast unit, dies in one hit; slim so it reads as fragile",
       (0.42, 0.50, 0.28), (0.80, 0.78, 0.66), 0.4, True)
def theban_runner(m, A, B):
    humanoid(m, A, B, 1.7, 0.85, helmet=False)
    m.box(B, (0.4, 0.9, 0.3), (0.05, 0.05, 0.7), rot=(0.4, 0, 0))  # bone blade


@asset("theban_shieldwall", "thebes", "Holds ground; the big front shield says 'flank me'",
       (0.42, 0.50, 0.28), (0.80, 0.78, 0.66), 0.6, True)
def theban_shieldwall(m, A, B):
    humanoid(m, A, B, 1.8, 1.1, helmet=True)
    m.box(B, (0, 0, 0.35), (1.1, 1.5, 0.12))  # tower shield in front
    m.box(A, (0, 0.5, 0.42), (0.4, 0.5, 0.05))


@asset("theban_brute", "thebes", "Slow armoured unit; bright back plate marks the weak spot",
       (0.42, 0.50, 0.28), (0.80, 0.78, 0.66), 0.9, True)
def theban_brute(m, A, B):
    humanoid(m, A, B, 2.7, 1.8, helmet=False)
    m.box(B, (0, 2.3, 0), (0.9, 0.35, 0.55))  # shoulder plates
    m.box(B, (0, 1.3, -0.25), (0.7, 0.9, 0.08))  # weak-spot plate on the back (+Z is front in builder; main flips)
    m.box(A, (0, 1.3, -0.2), (0.3, 0.4, 0.05))


@asset("lambda_standard", "sparta", "Building: plants on a region, holds it for Sparta",
       (0.62, 0.10, 0.10), (0.72, 0.52, 0.22), 1.2, True)
def lambda_standard(m, A, B):
    m.cyl(B, (0, 0, 0), 1.2, 0.4, 8, r_top=1.0)
    m.cyl(B, (0, 0.4, 0), 0.08, 4.2, 6)
    m.box(A, (0.0, 3.0, 0), (1.6, 1.4, 0.05))  # banner
    m.box(B, (0, 3.5, 0.05), (0.15, 0.7, 0.03), rot=(0, 0, 0.35))  # lambda stroke
    m.box(B, (0, 3.5, 0.05), (0.15, 0.7, 0.03), rot=(0, 0, -0.35))


@asset("tooth_field", "thebes", "Building: sown teeth that raise Theban units",
       (0.42, 0.50, 0.28), (0.80, 0.78, 0.66), 2.0, True)
def tooth_field(m, A, B):
    m.cyl(A, (0, 0, 0), 2.4, 0.2, 10)
    for i, (x, z) in enumerate([(-1.2, -0.8), (0.0, 1.3), (1.2, -0.6), (-0.4, -0.1), (0.7, 0.5), (-1.4, 0.9)]):
        m.cyl(B, (x, 0.2, z), 0.4, 1.6 + 0.3 * (i % 3), 5, r_top=0.0)


@asset("bronze_mine", "neutral", "Neutral resource node; contested by both players",
       (0.45, 0.42, 0.38), (0.80, 0.50, 0.22), 2.2, True)
def bronze_mine(m, A, B):
    m.cyl(A, (0, 0, 0), 2.4, 2.2, 7, r_top=0.8)
    m.box(B, (0.6, 1.8, 0.3), (0.5, 0.5, 0.5), rot=(0.3, 0.5, 0.2))  # ore chunks
    m.box(B, (-0.5, 1.9, -0.4), (0.4, 0.4, 0.4), rot=(0.1, 0.9, 0.4))
    m.box(B, (0, 0, 2.4), (1.2, 1.6, 0.6))  # entrance


# ---- Extras for later factions and maps (not replicated yet) -----------------

@asset("spartan_spear_fp", "sparta", "First-person viewmodel: spear at origin pointing -Z",
       (0.45, 0.30, 0.17), (0.72, 0.52, 0.22), 0.1)
def spartan_spear_fp(m, A, B):
    m.cyl(A, (0, 0, -0.6), 0.025, 2.2, 6, rot=(math.pi / 2, 0, 0))
    m.cyl(B, (0, 0, 1.6), 0.045, 0.3, 6, r_top=0.0, rot=(math.pi / 2, 0, 0))


@asset("athenian_house", "athens", "Housing, 2x2 tiles", (0.93, 0.92, 0.86), TERRA, 2.0)
def athenian_house(m, A, B):
    m.box(A, (0, 0, 0), (4, 2.4, 4))
    m.cyl(B, (0, 2.4, 0), 3.2, 1.1, 4, r_top=0.0, rot=(0, math.pi / 4, 0))


@asset("granary", "athens", "Stores Grain, 3x3 tiles", (0.78, 0.68, 0.45), TERRA, 3.0)
def granary(m, A, B):
    m.cyl(A, (0, 0, 0), 2.6, 3.0, 10)
    m.cyl(B, (0, 3.0, 0), 3.0, 1.8, 10, r_top=0.0)


@asset("agora_market", "athens", "Trade hub for Silver/Favor, 4x4 tiles", (0.93, 0.92, 0.86), (0.22, 0.38, 0.65), 4.0)
def agora_market(m, A, B):
    m.box(A, (0, 0, 0), (8, 0.3, 8))
    for x in (-3, 3):
        for z in (-3, 3):
            m.cyl(A, (x, 0.3, z), 0.25, 3.0, 8)
    m.box(B, (0, 3.3, 0), (7.4, 0.2, 7.4))


@asset("city_wall", "athens", "Wall segment, one tile long, snaps end to end", (0.93, 0.92, 0.86), STONE, 2.0)
def city_wall(m, A, B):
    m.box(A, (0, 0, 0), (4, 3.5, 1))
    for x in (-1.5, -0.5, 0.5, 1.5):
        m.box(A, (x, 3.5, 0), (0.7, 0.5, 1))


@asset("watch_tower", "athens", "Tower with archers, 2x2 tiles", (0.93, 0.92, 0.86), (0.22, 0.38, 0.65), 1.4)
def watch_tower(m, A, B):
    m.box(A, (0, 0, 0), (2.2, 6, 2.2))
    m.box(A, (0, 6, 0), (2.8, 0.6, 2.8))
    m.cyl(B, (0, 6.6, 0), 1.6, 1.4, 4, r_top=0.0, rot=(0, math.pi / 4, 0))


@asset("olive_tree", "athens", "Resource node, Oil and Favor", (0.40, 0.50, 0.30), WOOD, 1.4)
def olive_tree(m, A, B):
    m.cyl(B, (0, 0, 0), 0.25, 1.8, 6, r_top=0.15)
    m.sphere(A, (0, 2.6, 0), 1.4, 3, 7, squash=0.7)


@asset("argonaut", "argo", "Tactics unit, one grid tile", (0.12, 0.50, 0.52), GOLD, 0.4)
def argonaut(m, A, B):
    humanoid(m, A, B, 1.8, 1.0)
    m.box(B, (0.4, 0.8, 0.2), (0.07, 0.07, 0.9))


@asset("argo_ship", "argo", "The Argo vessel: mission hub and sea-map piece", (0.45, 0.30, 0.17), (0.12, 0.50, 0.52), 3.0)
def argo_ship(m, A, B):
    m.box(A, (0, 0, 0), (4, 1.6, 14))
    m.cyl(A, (0, 0.8, 7.0), 0.8, 2.0, 4, r_top=0.3, rot=(math.pi / 2, math.pi / 4, 0))  # prow
    m.cyl(A, (0, 0.8, -7.0), 0.8, 1.4, 4, r_top=0.3, rot=(-math.pi / 2, math.pi / 4, 0))  # stern
    m.cyl(A, (0, 1.6, -1), 0.15, 7, 6)
    m.box(B, (0, 4.0, 0.2), (0.15, 3.8, 5), y0=False)


@asset("cover_low", "argo", "Half cover, one tile; same shape for any faction", STONE, STONE, 0.8)
def cover_low(m, A, B):
    m.box(A, (0, 0, 0), (1.6, 0.9, 0.8))


@asset("cover_full", "argo", "Full cover pillar, one tile", STONE, STONE, 0.6)
def cover_full(m, A, B):
    m.cyl(A, (0, 0, 0), 0.6, 2.4, 8)


@asset("minotaur", "neutral", "Legendary monster, Labyrinth boss; bigger than any faction unit",
       (0.30, 0.20, 0.15), (0.88, 0.85, 0.72), 1.2)
def minotaur(m, A, B):
    humanoid(m, A, B, 3.6, 2.3, helmet=False)
    for sx in (-1, 1):
        m.cyl(B, (0.35 * sx, 3.2, 0), 0.08, 0.9, 5, r_top=0.02, rot=(0, 0, -0.7 * sx))
    m.box(A, (0, 3.0, 0.3), (0.4, 0.4, 0.6))
    m.box(B, (0.9, 1.0, 0.3), (0.12, 2.6, 0.12))
    m.box(B, (0.9, 2.9, 0.3), (0.12, 0.7, 1.2))


@asset("labyrinth_wall", "neutral", "Labyrinth wall segment, one tile, blocks sight and movement",
       (0.50, 0.46, 0.40), (0.50, 0.46, 0.40), 2.0)
def labyrinth_wall(m, A, B):
    m.box(A, (0, 0, 0), (4, 5, 1))


@asset("relic_pedestal", "neutral", "Relic pickup for Deed win conditions; glowing gold", STONE, (1.0, 0.82, 0.25), 0.5)
def relic_pedestal(m, A, B):
    m.cyl(A, (0, 0, 0), 0.5, 1.0, 6, r_top=0.4)
    m.sphere(B, (0, 1.3, 0), 0.28, 3, 6)


@asset("greek_temple", "neutral", "Landmark and capture point", (0.93, 0.92, 0.86), TERRA, 9.0)
def greek_temple(m, A, B):
    m.box(A, (0, 0, 0), (10, 0.6, 18))
    for x in (-4, 4):
        for i in range(6):
            m.cyl(A, (x, 0.6, -7.5 + i * 3), 0.45, 4.4, 8)
    m.box(A, (0, 5.0, 0), (9.6, 0.6, 17.6))
    m.cyl(B, (0, 5.6, 0), 5.4, 1.4, 4, r_top=0.0, rot=(0, math.pi / 4, 0))


@asset("column_ruin", "neutral", "Cover/dressing prop for any map", STONE, STONE, 0.5)
def column_ruin(m, A, B):
    m.cyl(A, (0, 0, 0), 0.5, 3.0, 8, r_top=0.42)


def build(a):
    m = Mesh()
    pa = m.material(a["name"] + "_primary", a["primary"])
    pb = m.material(a["name"] + "_accent", a["accent"], 0.5, 0.2)
    a["fn"](m, pa, pb)
    m.flip_front()  # builders face +Z; the format wants -Z
    return m


def main():
    os.makedirs(os.path.join(OUT, "models"), exist_ok=True)
    rows = []
    for a in ASSETS:
        m = build(a)
        assert len(m.tris) <= 2, a["name"]
        assert m.tri_count() < MAX_TRIS, a["name"]
        lo, hi = m.bounds()
        assert a["name"] == "spartan_spear_fp" or abs(lo[1]) < 1e-6, f"{a['name']} must sit on the ground (min y = {lo[1]})"
        write_glb(m, os.path.join(OUT, "models", a["name"] + ".glb"), a["name"])
        rows.append(dict(entity=a["name"], file=f"models/{a['name']}.glb", height_m=round(hi[1], 2),
                         radius_m=a["radius"], faction=a["faction"], prototype0=a["p0"],
                         triangles=m.tri_count(), role=a["role"]))
        print(f'{a["name"]}: {m.tri_count()} tris, {hi[1]:.2f} m')
    with open(os.path.join(OUT, "manifest.json"), "w") as f:
        f.write("[\n" + ",\n".join(json.dumps(r) for r in rows) + "\n]\n")


if __name__ == "__main__":
    main()
