# Godot client: map loader

`gorgo_map/` turns the shared map files into a Godot scene. It is content only (no networking), so the client
project in the prototype thread can drop it in.

```gdscript
var loader := GorgoMapLoader.new()
var map := loader.load_map("res://../../maps/crete_proto/map.json")   # null + loader.error on failure
var world: Node3D = GorgoMapBuilder.new().build(map, "<repo>/assets")  # Terrain, Water, Props, Spawns
add_child(world)
```

| File | Job |
|---|---|
| `map_loader.gd` | Parses `proto0.json` (tile characters) and `crete_proto/map.json` (byte layers). Checks every layer's sha256 and size against `map.json` and **refuses the map** on any mismatch, bad type id or bad region index. |
| `map_data.gd` | Normalised map: tiles, heights (m), regions, features, spawns, `height_at(x, z)`. Metres, x east, y south in files; X, Z in Godot. |
| `prop_placer.gd` | Decides what stands where: trees on forest, mines, sanctuaries, the chokepoint gate, cities, the Labyrinth gates, the Minotaur. Integer hashing only, so the layout is identical on every machine. |
| `prop_library.gd` | Loads `.glb` files named in `assets/manifest.json` at run time, with no editor import step. |
| `map_builder.gd` | Builds the terrain mesh (per-tile colours, corner-averaged heights), a water plane, one `MultiMesh` per model part, and `Marker3D` spawns in groups `spawn_<faction>`. |

Checks (both need Godot 4.4):

```
godot --headless --path client/godot -s tests/run_map_test.gd      # loader, sha256 tamper tests, builder
xvfb-run -a godot --path client/godot --rendering-driver opengl3 -s tests/render_map.gd -- <map.json> out.png
```

Known gaps: no rock or bush models exist yet, so mountains are bare; monsters other than the Minotaur are not drawn;
proto0 has no layer hashes (it is a single JSON file), so only structure is validated; the Labyrinth interior is not built.
