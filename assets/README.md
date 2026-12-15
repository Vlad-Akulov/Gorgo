# Placeholder assets

Generated, not hand-made: run `python3 tools/assets/gen_assets.py` to rebuild every
`models/*.glb` and `manifest.json` (standard library only). Edit the builders in
that script rather than the files.

Format follows `docs/prototype.md`: 1 unit = 1 m, Y up, models face -Z, origin at
ground level at the footprint centre, under 5,000 triangles, two flat colours.
Entities with `"prototype0": true` in the manifest are the ones prototype 0 needs.
`spartan_hero` height includes the raised spear. `spartan_spear_fp` is a
first-person viewmodel, not ground-based. The rest (Athens, Argo, Minotaur,
Labyrinth, props) are extras for later maps.

## Nature pack (`tools/assets/packs/nature_*.py`)

Mediterranean map dressing, all `neutral` faction: `olive_*`, `cypress_*`, `pine_*`,
`oak_*`/`tree_*`, `shrub_*`, `grass_*`/`reeds_*`/`flower_*`/`weed_*` (under 150 tris,
meant for scattering), `rock_*`/`boulder_*`, and `cliff_*`/`formation_*`. Shared helpers
(`blob`, `blade`) live in `packs/nature_util.py`. Modular `cliff_*` pieces fill an 8x8 m
cell and rotate in 90 degree steps (see the `nature_cliffs.py` docstring). `cliff_*` wall
pieces are open-backed shells. Overlaps in purpose with `trees_a`, `foliage` and `rocks_a`
(from the head-start commit); names do not collide. Check one pack with
`python3 tools/assets/check_pack.py nature_<name> /tmp/out`. Not yet viewed in Godot.

## Viewer
`python3 tools/viewer/build.py` writes a single-file `gorgo_viewer.html` (all models embedded, three.js bundled; needs node and `npm i three esbuild` in `$VIEWER_NODE`, default /tmp/viewer). Spin, orbit, wireframe, 1.8 m person reference.

Cerberus (`packs/monsters_cerberus.py`) was added on top of the monsters in `monsters_a/b`.

Godot load check (verified on 4.3 and 4.5, all models): `godot --headless --path <any project> -s tools/assets/godot_load_check.gd`.
Single-file viewer passes 16 MB with ~390 models, so use `python3 tools/viewer/build.py --split DIR` (index.html + models.txt, serve over http).
