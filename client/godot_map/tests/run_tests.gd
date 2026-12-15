extends SceneTree
## Headless tests. Run from client/godot_map:
##   godot --headless --path client --script res://godot_map/tests/run_tests.gd
## Exit code 0 = all passed.

var failures := 0
var checks := 0

func check(cond: bool, msg: String) -> void:
	checks += 1
	if not cond:
		failures += 1
		printerr("FAIL: " + msg)
	else:
		print("ok   : " + msg)


func _init() -> void:
	var root := ProjectSettings.globalize_path("res://").path_join("../maps").simplify_path()
	test_proto0(root.path_join("proto0.json"))
	test_crete(root.path_join("crete_proto/map.json"))
	test_tamper(root.path_join("crete_proto"))
	test_bad_inputs()
	print("\n%d checks, %d failures" % [checks, failures])
	quit(1 if failures > 0 else 0)


func test_proto0(path: String) -> void:
	var d := MapData.load_file(path)
	check(d.ok(), "proto0 loads: %s" % ", ".join(d.errors))
	if not d.ok():
		return
	check(d.format_kind == "grid", "proto0 is grid format")
	check(d.width == 64 and d.height == 64 and d.tile_m == 4.0, "proto0 64x64 @4m")
	check(d.size_m() == Vector2(256, 256), "proto0 size 256 m")
	check(d.terrain.size() == 4096 and d.region.size() == 4096, "proto0 layer sizes")
	check(d.terrain_type_at(Vector2i(0, 0))["name"] == "water", "proto0 (0,0) is water")
	check(d.terrain_type_at(Vector2i(10, 12))["name"] == "water", "proto0 lake at (10,12)")
	check(not d.is_walkable(Vector2i(0, 0)) and d.is_walkable(Vector2i(32, 5)), "proto0 walkable")
	check(d.homes.has("sparta") and d.homes.has("thebes"), "proto0 starts")
	check(d.homes["thebes"]["capital"] == Vector2(32.5, 6.5) * 4.0, "thebes start in metres (tile centre)")
	check(d.features.size() == 11, "proto0 features count 11 (got %d)" % d.features.size())
	check(d.regions.size() == 5, "proto0 5 regions")
	check(d.region_at(Vector2i(32, 31))["id"] == "c", "chokepoint tile is in region c")
	check(d.tile_height(Vector2i(5, 5)) == 0.0 and d.height_at(Vector2(100, 100)) == 0.0, "proto0 flat")
	test_coords(d)
	test_mesh_overlay(d, 64 * 64)


func test_crete(path: String) -> void:
	var d := MapData.load_file(path)
	check(d.ok(), "crete loads: %s" % ", ".join(d.errors))
	if not d.ok():
		return
	check(d.format_kind == "layers", "crete is layers format")
	check(d.width == 192 and d.height == 128 and d.tile_m == 16.0, "crete 192x128 @16m")
	check(d.size_m() == Vector2(3072, 2048), "crete size m")
	check(d.terrain.size() == 24576 and d.heights.size() == 24576 and d.region.size() == 24576, "crete layer sizes")
	check(d.regions.size() == 21, "crete 21 regions")
	check(d.homes.size() == 4, "crete 4 homes")
	check(d.sea_lanes.size() == 6, "crete 6 sea lanes (got %d)" % d.sea_lanes.size())
	check(d.monsters.size() == 9, "crete monsters (got %d)" % d.monsters.size())
	var kn := d.find_region("knossos")
	check(not kn.is_empty() and d.region_at(d.world_to_tile(kn["center"]))["id"] == "knossos", "knossos centre tile is in knossos")
	var cap: Vector2 = d.homes["sparta"]["capital"]
	check(d.is_walkable(d.world_to_tile(cap)), "sparta capital walkable")
	check(d.region_at(d.world_to_tile(cap))["id"] == "home_sparta", "sparta capital in home_sparta")
	check(d.terrain_type_at(Vector2i(0, 0))["name"] == "deep_sea", "corner is deep sea")
	check(d.height_at(cap) >= 0.0, "height_at works")
	# height_at at a tile-corner equals corner_height
	check(is_equal_approx(d.height_at(Vector2(16 * 50, 16 * 40)), d.corner_height(50, 40)), "height_at == corner_height on grid corner")
	test_coords(d)
	test_mesh_overlay(d, 192 * 128)


func test_coords(d: MapData) -> void:
	var p := Vector2(d.tile_m * 3.5, d.tile_m * 7.25)
	check(d.world_to_tile(p) == Vector2i(3, 7), "world_to_tile")
	check(d.tile_center(Vector2i(3, 7)) == Vector2(d.tile_m * 3.5, d.tile_m * 7.5), "tile_center")
	check(d.tile_to_world(Vector2i(3, 7)) == Vector2(d.tile_m * 3, d.tile_m * 7), "tile_to_world")
	check(d.world_to_tile(Vector2(-0.1, 0)).x == -1 and not d.in_bounds(d.world_to_tile(Vector2(-0.1, 0))), "negative is out of bounds")
	check(d.world_to_tile(d.size_m()) == Vector2i(d.width, d.height) and not d.in_bounds(Vector2i(d.width, d.height)), "far edge out of bounds")
	var g := d.to_godot(Vector2(10, 20), 5)
	check(g == Vector3(10, 5, 20), "to_godot X=x Z=y")
	check(d.from_godot(g) == Vector2(10, 20), "from_godot round trip")


func test_mesh_overlay(d: MapData, tiles: int) -> void:
	var mesh := MapMesh.build_terrain(d)
	check(mesh.get_surface_count() == 1, "%s terrain surface" % d.map_id)
	var arr := mesh.surface_get_arrays(0)
	check((arr[Mesh.ARRAY_VERTEX] as PackedVector3Array).size() == tiles * 4, "%s vertex count" % d.map_id)
	check((arr[Mesh.ARRAY_INDEX] as PackedInt32Array).size() == tiles * 6, "%s index count" % d.map_id)
	var aabb := mesh.get_aabb()
	check(is_equal_approx(aabb.size.x, d.size_m().x) and is_equal_approx(aabb.size.z, d.size_m().y), "%s mesh footprint equals map size" % d.map_id)
	var norms: PackedVector3Array = arr[Mesh.ARRAY_NORMAL]
	var all_up := true
	for n in norms:
		if n.y <= 0.0:
			all_up = false
	check(all_up, "%s normals face up" % d.map_id)
	# colour of tile 0 equals its terrain colour
	var cols: PackedColorArray = arr[Mesh.ARRAY_COLOR]
	check(absf(cols[0].r - d.terrain_type_at(Vector2i(0, 0))["color"].r) < 0.01 and absf(cols[0].b - d.terrain_type_at(Vector2i(0, 0))["color"].b) < 0.01, "%s tile 0 colour (8-bit quantised)" % d.map_id)
	var water := MapMesh.build_water(d)
	check(water.mesh is PlaneMesh, "%s water plane" % d.map_id)
	water.free()
	var ov := MapOverlay.build(d)
	check(ov.get_node_or_null("Borders") != null and ov.get_node_or_null("Cities") != null, "%s overlay nodes" % d.map_id)
	check(ov.get_node("Cities").get_child_count() >= d.homes.size(), "%s city markers >= homes" % d.map_id)
	check(ov.get_node("SeaLanes").get_child_count() == d.sea_lanes.size(), "%s lane count" % d.map_id)
	var segs := MapOverlay.border_segments(d)
	check(segs.size() % 2 == 0 and segs.size() > 0, "%s has border segments (%d)" % [d.map_id, segs.size() / 2])
	if d.format_kind == "layers":
		check(ov.get_node("Monsters").get_child_count() >= d.monsters.size(), "monster markers")
	else:
		check(ov.get_node("Features").get_child_count() == d.features.size(), "feature markers")
	ov.free()


func test_tamper(src_dir: String) -> void:
	# copy map into user:// and flip one byte of terrain.bin -> must refuse
	var tmp := OS.get_user_data_dir().path_join("tamper")
	DirAccess.make_dir_recursive_absolute(tmp)
	for f in ["map.json", "terrain.bin", "height.bin", "region.bin"]:
		DirAccess.copy_absolute(src_dir.path_join(f), tmp.path_join(f))
	var ok_copy := MapData.load_file(tmp.path_join("map.json"))
	check(ok_copy.ok(), "untampered copy loads")
	var b := FileAccess.get_file_as_bytes(tmp.path_join("terrain.bin"))
	b[100] = (b[100] + 1) % 256
	var fw := FileAccess.open(tmp.path_join("terrain.bin"), FileAccess.WRITE)
	fw.store_buffer(b)
	fw.close()
	var bad := MapData.load_file(tmp.path_join("map.json"))
	check(not bad.ok() and "sha256 mismatch" in bad.errors[0], "tampered terrain.bin refused (%s)" % (bad.errors[0].substr(0, 40) if not bad.ok() else ""))
	# truncated height.bin
	DirAccess.copy_absolute(src_dir.path_join("terrain.bin"), tmp.path_join("terrain.bin"))
	fw = FileAccess.open(tmp.path_join("height.bin"), FileAccess.WRITE)
	fw.store_buffer(PackedByteArray([1, 2, 3]))
	fw.close()
	var trunc := MapData.load_file(tmp.path_join("map.json"))
	check(not trunc.ok() and "expected" in trunc.errors[0], "truncated layer refused")
	for f in ["map.json", "terrain.bin", "height.bin", "region.bin"]:
		DirAccess.remove_absolute(tmp.path_join(f))
	DirAccess.remove_absolute(tmp)


func test_bad_inputs() -> void:
	var m := MapData.new()
	check(not m.load_dict({"format": 2}), "wrong format refused")
	check(not m.load_dict({"format": 1}), "unknown kind refused")
	var good := {"format": 1, "name": "t", "tile_size_m": 2, "width": 2, "height": 2,
		"terrain": ["GG", "GW"], "legend": {"G": {"name": "grass", "walkable": true}, "W": {"name": "water", "walkable": false}}}
	check(m.load_dict(good.duplicate(true)), "minimal grid ok: %s" % ", ".join(m.errors))
	var g2 := good.duplicate(true)
	g2["terrain"] = ["GG", "GX"]
	check(not m.load_dict(g2), "char not in legend refused")
	g2["terrain"] = ["GG", "G"]
	check(not m.load_dict(g2), "short row refused")
	g2["terrain"] = ["GG"]
	check(not m.load_dict(g2), "missing row refused")
	var g3 := good.duplicate(true)
	g3["starts"] = {"sparta": [9, 9]}
	check(not m.load_dict(g3), "start outside map refused")
	var g4 := good.duplicate(true)
	g4["tile_size_m"] = 0
	check(not m.load_dict(g4), "zero tile size refused")
	var l := {"format": 1, "size_tiles": [1, 1], "tile_m": 1, "layers": {"terrain": {"file": "../x.bin", "bytes_per_tile": 1, "sha256": "00"}, "height": {}, "region": {}}}
	check(not m.load_dict(l, "/tmp"), "path traversal in layer file refused")
	check(not MapData.load_file("/nonexistent/map.json").ok(), "missing file refused")
