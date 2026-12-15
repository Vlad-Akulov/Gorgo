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

## Neutral monsters (`packs/monsters_a..f.py`)
Wandering monsters for the shared map: cretan_bull, talos, scylla, charybdis,
harpy, stymphalian_bird (flock members, cheap), nemean_lion, hydra, cyclops,
chimera, satyr_raider (pack unit), gorgon, cerberus, erymanthian_boar. All
`faction: neutral`. `radius_m` is the ground footprint used for collision; limbs,
wings and horns may reach past it (harpy wings ~3 m, talos arms ~3 m).
Preview sheets (not committed): `python3`-rendered under project screens/monsters.
