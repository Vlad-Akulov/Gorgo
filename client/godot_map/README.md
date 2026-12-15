# Gorgo Godot map loader

One project with the main client now: `client/project.godot` (Godot 4.5); everything here is `res://godot_map/...`.

Loads both map formats described in `docs/world-map.md`:

* `maps/proto0.json` (ASCII grid rows, 64x64 @ 4 m, flat)
* `maps/crete_proto/map.json` + `terrain.bin`, `height.bin`, `region.bin`
  (192x128 @ 16 m). Each layer's size and sha256 are checked against
  `map.json`; any mismatch refuses the load (`MapData.errors`, `ok()`).

Coordinates: world metres, x east, y south from the NW corner. Godot X = x,
Z = y, Y = height. Heights are taken as metres (one byte each).

## Files

| File | Purpose |
|---|---|
| `map_data.gd` (`MapData`) | parse + validate, tile/world/Godot conversion, `terrain_type_at`, `region_at`, `height_at` (bilinear), homes, lanes, monsters, features |
| `map_mesh.gd` (`MapMesh`) | `build_terrain()` flat-coloured per-tile ArrayMesh, `build_water()`, `build_node()` |
| `map_overlay.gd` (`MapOverlay`) | region borders, home cities and harbours, sea lanes, monster slots and routes, proto0 features |
| `monsters/wander_route.gd` (`WanderRoute`) | bit-exact integer port of world/wander `Route::make/sample/start_index` (checked against C++ vectors) |
| `monsters/monsters_builder.gd` (`MonstersBuilder`) | `build(map, assets, tick)` draws roaming/stationary monsters (Minotaur skipped), `update(tick)` moves and faces them; `tests/run_monsters_tests.gd` |
| `monsters/lair_wander.gd` (`LairWander`), `lair_ground.gd` (`LairGround`) | bit-exact integer port of `world/wander/lair.cpp`: position-only mobile monsters make seeded round trips inside their tether radius on valid ground (vectors pinned against the C++ output in `tests/run_monsters_tests.gd`) |
| `MonstersBuilder.apply_server_state(id, {tick, x, y, heading, mode, flags})` | follow the server's `PackedState`; a patrol packet that agrees with the local route / lair is extrapolated exactly, chase and return along the heading. No packet for 100 ticks: the local route / lair stands in (offline fallback). Not wired to a transport yet: nothing in the repo sends wander state over the network |
| `monsters/shot_wander.gd` | headless screenshot sequence of animated roamers (`MonstersBuilder.animated`, stepped without wall clock) |
| `map_sites.gd` (`MapSites`) | `sites.json` plots and cover (sha256-checked), `plots_in_region`, `cover_in_radius`, flat-box MultiMesh drawing |
| `map_demo.tscn/.gd` | demo with orbit camera |
| `tests/run_tests.gd` | headless tests (80 checks) |
| `tests/run_sites_tests.gd`, `tests/run_archipelago_tests.gd` | sites and Archipelago tests |

Usage: `var d := MapData.load_file(path); if d.ok(): add_child(MapMesh.build_node(d)); add_child(MapOverlay.build(d))`.

## Run

```
godot --path client res://godot_map/map_demo.tscn                      # demo (1-5 or N switch map, O overlay, H height x4, G sites, [ ] storm season, K storms off, drag orbit, wheel zoom, WASD pan)
godot --path client res://godot_map/map_demo.tscn -- --map=../maps/proto0.json --shot=out.png   # render one frame to a PNG, quit
godot --headless --path client --import  # first time only
godot --headless --path client --script res://godot_map/tests/run_tests.gd     # exit code 0 = pass
```

Developed and tested against Godot 4.3-stable.

## Notes

* Prototype 0 has no heights: terrain is flat, sea level 0.5 m.
* Terrain ids for proto0 are assigned from sorted legend characters; names come from the legend.
* Layer file names in `map.json` must be plain relative names (no `..`).
* Labyrinth, roads and rivers are not data yet, so they are not drawn.

## Props (placeholder models)

`props/` places the `.glb` models from `assets/manifest.json` on the map: `PropLibrary` loads glb at run time (no editor
import), `PropPlacer` decides what stands where (features, cities, temple, Minotaur, trees), `PropsBuilder` makes one
`MultiMesh` per model part, `MapScatter` reads `scatter.bin` (sha256-checked against `kinds.json`; every scatter kind maps to several models in
`PropPlacer.SCATTER_MODELS`, picked by hash).

```
var d := MapData.load_file(path); var sc := MapScatter.load_dir(map_dir)
add_child(MapMesh.build_node(d)); add_child(PropsBuilder.new().build(d, "<repo>/assets", sc))
godot --headless --path client --script res://godot_map/tests/run_props_tests.gd
```

## Labyrinth

`labyrinth/fair_labyrinth_gen.gd` (`FairLabyrinthGen`) is an exact GDScript port of the fair seasonal generator
`world/labyrinth/fair_labyrinth.cpp` (passage bits per cell; matches every hash in `fair_golden.txt`). `labyrinth/labyrinth_builder.gd`
(`LabyrinthBuilder`) draws wall segments on the closed cell edges in 4 m cells, with only the season's open shafts, from the `labyrinth_*` models as its own layer node under Knossos at y = -20 m
(`LabyrinthBuilder.origin_from_map(map, map_json_dict)` gives the NW corner).

```
godot --headless --path client --script res://godot_map/tests/run_labyrinth_tests.gd
LIBGL_ALWAYS_SOFTWARE=1 xvfb-run -a godot --path client --rendering-driver opengl3 --script res://godot_map/labyrinth/render_labyrinth.gd -- out.png [top|angle]
```

## Water, roads and flora

`props/water_roads.gd` (`WaterRoads`) loads `roads_rivers.json` + `overlay.bin` (sha256-checked, refused on mismatch).
`props/flora_placer.gd` dresses it: reeds and lily pads on rivers, stone/wooden bridges at fords, herms and cypresses
along roads, cliff faces on cliff tiles, wheat/vineyards/barley/lavender round the poleis, driftwood on beaches.
Pass the `WaterRoads` as the last argument of `PropsBuilder.build`. The sea floor is now drawn at -2 m / -8 m, below the
water plane, which removed the striping (`height_at` still returns the data height).

## One call: `MapWorld`

`map_world.gd` assembles terrain, props (scatter and flora), monsters and the Labyrinth:
`var w := MapWorld.new(); add_child(w); w.load_map(map_json, assets_dir, match_seed, season, tick)`, then `w.set_tick(tick)` each
sim tick and `w.show_labyrinth(true)` to look under Knossos. `map_demo` uses it (keys: L Labyrinth, M monsters; `--labyrinth` to start there).
Monster route speed and pause come from `assets/behavior/*.json` through `BehaviorData`. Test: `tests/run_world_tests.gd`.
The main prototype client (`client/scripts/map_view.gd`) plays proto0, which has no monsters or Labyrinth, so it is not wired.

## Archipelago and storms

`maps/archipelago_proto/map.json` loads like Crete/Troy (no labyrinth, no roads_rivers.json). `MapData` adds `harbors`, `storms`,
`season_count()`, `cut_lanes(i)` and `announced_cut_lanes(i)` (season wraps modulo the schedule; i < 0 = no storm). The overlay draws
every harbour (`Harbors`), lane polylines with waypoint dots on the water (`SeaLanes/Lane_<id>`) and hidden X markers (`LaneAlerts`).
`MapWorld.set_season(i)` hides the lanes cut in season i and shows an orange X and orange line on lanes announced as cut next
season (needs `MapWorld.add_overlay()`, which the demo uses; the static form is `MapOverlay.apply_season(overlay, data, i)`).
Sea monsters use the same `MonstersBuilder`; the model comes from the species table, else the monster's `behavior` key
(`kraken_leviathan_head`, `cetus_sea_beast`, `charybdis`, `giant_crab_karkinos`, `harpy`, `siren_rock`, all present). A species with no model
gets a magenta box and is listed in `MonstersBuilder.missing`. Inland homes (Troy: Sparta, Thebes) have no harbour (INF) and are accepted.

## Sites (plots and cover)

`MapSites.load_dir(map_dir)` reads `sites.json` after checking its `source_sha256` (terrain, height, region against map.json; overlay
against the overlay.bin file) and `map_json_sha256` (against map.json). A mismatch gives `errors`, empty lists, no crash; `MapWorld` then
loads the map without sites and appends the reason to `MapWorld.errors`. `MapWorld.show_sites = true` draws plots as flat 0.6 m slabs
(small yellow, medium orange, large red) and cover as boxes (half green, full purple), one `MultiMeshInstance3D` each (3,700 cover, 350 plots
tested). Queries (also on `MapWorld`): `plots_in_region(region_id)` and `cover_in_radius(Vector2 pos_m, r)` (cover centre within r; a 64 m
grid index). `plot_xform` / `cover_xform` give the box transforms (yaw clockwise from east, as in the schema).

```
godot --headless --path client/godot_map --script res://tests/run_sites_tests.gd
godot --headless --path client/godot_map --script res://tests/run_archipelago_tests.gd
xvfb-run -a godot --path client/godot_map --rendering-driver opengl3 -- --map=../../maps/troy_proto/map.json --sites --nooverlay --cam=1848,920,330 --shot=/tmp/shots/troy.png
```

## Troy siege (walls, gates, breach stages)

`MapData.siege` is the typed `siege` object (polygon, gates, tick timer, prize); it is validated on load (polygon >= 3 distinct points
inside the map, gates within 0.5 m of the wall polygon, strictly increasing breach ticks, `fall_tick` after the last stage and equal to
`fall_after_seasons * season_ticks`). The generator puts each gate exactly on a polygon edge (`MapData.SIEGE_GATE_TOLERANCE_M`, 0.5 m); gate nodes are placed at the gate position without snapping.
`MapData.siege_state(tick)` gives `{phase: sieged|breaching|fallen, breach_stage 0..3, wall_integrity (1, .75, .5, .25, fallen 0), season, season_number, ticks_to_fall}` from the timer ticks only.
`map_siege.gd` (`MapSiege`) draws it: a wall ribbon on the terrain (height from the map, `height_m` 12 for Troy, 4 m if absent; 3 m thick), 8-sided towers at every corner and at least every 48 m,
gate openings (half of `width_tiles * tile_m`) with two posts, a lintel while the wall stands and a gold marker pole, a palladion at the city centre and a billboard label (phase, wall percent, season, countdown).
Breach stages lower a 25 / 50 / 75 percent section of the wall around the first gate (Scaean, the "weakest") to rubble; fallen lowers all of it. Siege camps are `troy_camp` plots drawn by `MapSites` (G).
`MapWorld.add_siege(tick)` builds it, `set_siege_tick(tick)` updates (redraws only when the stage changes). Demo: key T cycles tick 0 / 50 / 75 / 90 percent / fall, `--tick=N` starts at tick N.
Test: `tests/run_siege_tests.gd` (headless prints harmless dummy-renderer `mesh_get_surface_count` errors when the node rebuilds meshes).

```
xvfb-run -a godot --path client --rendering-driver opengl3 res://godot_map/map_demo.tscn -- --map=../maps/troy_proto/map.json --nooverlay --tick=48600 --cam=1848,920,420,0.5,-0.75 --shot=/tmp/troy_75.png
```

## Following the server live

`MonstersBuilder.apply_world_message(world, tick_hz)` takes the bridge's `world` JSON (`monsters` rows) and feeds `apply_server_state`; call `set_match_seed` with the welcome seed first. `monsters/live_wander.gd` is a standalone client that does this over UDP; `game/tools/live_wander.sh` starts server, bridge and client together. Grid maps use no lair ground mask (matching the server).

`monsters/attack_fx.gd` (`AttackFx`) draws the monsters' special attacks from the bridge's `fx` rows with placeholder meshes (ball, fan, disc, strip); `live_wander.gd` uses it. `game/tools/live_wander.sh` runs against `arena_monsters_hostile.json`, where the near chimaera hunts the hero from the start.
