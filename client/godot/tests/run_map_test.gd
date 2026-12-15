extends SceneTree
## Headless check: godot --headless --path client/godot -s tests/run_map_test.gd
## Exits non-zero on any failure.

var failures := 0


func check(cond: bool, msg: String) -> void:
	if cond:
		print("  ok   ", msg)
	else:
		print("  FAIL ", msg)
		failures += 1


func _initialize() -> void:
	var repo := ProjectSettings.globalize_path("res://").path_join("../..").simplify_path()
	var assets := repo.path_join("assets")
	var loader := GorgoMapLoader.new()

	print("proto0")
	var p := loader.load_map(repo.path_join("maps/proto0.json"))
	check(p != null, "loads")
	if p:
		check(p.width == 64 and p.height == 64 and p.tile_m == 4.0, "64x64 tiles of 4 m")
		check(p.spawns.has("sparta") and p.spawns.has("thebes"), "both spawns")
		check(p.features.size() == 11, "11 features (got %d)" % p.features.size())
		check(not p.is_walkable(0, 0) and p.is_walkable(32, 31), "water blocked, chokepoint walkable")
		var b := GorgoMapBuilder.new()
		var n := b.build(p, assets)
		check(n.get_node("Terrain") is MeshInstance3D, "terrain mesh")
		check((n.get_node("Terrain") as MeshInstance3D).mesh.get_surface_count() == 1, "one terrain surface")
		check(b.stats["props_placed"] == b.stats["props_requested"] and b.stats["props_placed"] > 0,
			"all %d props placed" % b.stats["props_placed"])
		check(b.stats["missing_models"].is_empty(), "no missing models %s" % str(b.stats["missing_models"]))
		check(n.get_node("Spawns").get_child_count() == 2, "2 spawn markers")
		var b2 := GorgoMapBuilder.new()
		var n2 := b2.build(p, assets)
		check(GorgoPropPlacer.place(p) == GorgoPropPlacer.place(p), "placement deterministic")
		print("  stats ", b.stats)
		n.free()
		n2.free()

	print("crete")
	var c := loader.load_map(repo.path_join("maps/crete_proto/map.json"))
	check(c != null, "loads, sha256 verified")
	if c:
		check(c.verified_layers.size() == 3, "3 layers verified")
		check(c.width == 192 and c.height == 128 and c.tile_m == 16.0, "192x128 tiles of 16 m")
		check(c.world_size() == Vector2(3072, 2048), "3072 x 2048 m")
		check(c.spawns.size() == 4, "4 home capitals")
		check(c.height_at(1528.0, 1016.0) >= 0.0, "height at Knossos")
		var b := GorgoMapBuilder.new()
		var t0 := Time.get_ticks_msec()
		var n := b.build(c, assets)
		print("  build ms ", Time.get_ticks_msec() - t0)
		check(b.stats["props_placed"] == b.stats["props_requested"] and b.stats["props_placed"] > 1000,
			"%d props placed" % b.stats["props_placed"])
		check(b.stats["missing_models"].is_empty(), "no missing models %s" % str(b.stats["missing_models"]))
		print("  stats ", b.stats)
		n.free()

	print("tamper: a changed byte must be refused")
	var tmp := OS.get_cache_dir().path_join("gorgo_map_test")
	DirAccess.make_dir_recursive_absolute(tmp)
	for f in ["map.json", "terrain.bin", "height.bin", "region.bin"]:
		DirAccess.copy_absolute(repo.path_join("maps/crete_proto").path_join(f), tmp.path_join(f))
	var ok := GorgoMapLoader.new()
	check(ok.load_map(tmp.path_join("map.json")) != null, "untouched copy loads")
	var fa := FileAccess.open(tmp.path_join("height.bin"), FileAccess.READ_WRITE)
	fa.seek(100)
	var old := fa.get_8()
	fa.seek(100)
	fa.store_8((old + 1) & 255)
	fa.close()
	var bad := GorgoMapLoader.new()
	check(bad.load_map(tmp.path_join("map.json")) == null, "tampered layer refused")
	check(bad.error.contains("sha256 mismatch"), "error names the mismatch: " + bad.error)
	var fb := FileAccess.open(tmp.path_join("terrain.bin"), FileAccess.WRITE)
	fb.store_buffer(PackedByteArray([1, 2, 3]))
	fb.close()
	var bad2 := GorgoMapLoader.new()
	check(bad2.load_map(tmp.path_join("map.json")) == null, "truncated layer refused")

	print("RESULT: ", "PASS" if failures == 0 else "%d FAILED" % failures)
	quit(failures)
