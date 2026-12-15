extends SceneTree
## godot --headless --path client/godot_map --script res://tests/run_props_tests.gd
var failures := 0


func check(c: bool, msg: String) -> void:
	print("  ok   " if c else "  FAIL ", msg)
	if not c:
		failures += 1


func _initialize() -> void:
	var repo := ProjectSettings.globalize_path("res://").path_join("../..").simplify_path()
	var assets := repo.path_join("assets")
	print("proto0 props")
	var p := MapData.load_file(repo.path_join("maps/proto0.json"))
	var pb := PropsBuilder.new()
	var pn := pb.build(p, assets)
	check(pb.stats["props_placed"] > 0 and pb.stats["props_placed"] == pb.stats["props_requested"], "%d props placed" % pb.stats["props_placed"])
	check(pb.stats["missing_models"].is_empty(), "no missing models")
	check(PropPlacer.place(p) == PropPlacer.place(p), "deterministic")
	pn.free()
	print("crete props")
	var dir := repo.path_join("maps/crete_proto")
	var c := MapData.load_file(dir.path_join("map.json"))
	var sc := MapScatter.load_dir(dir)
	check(sc.ok(), "scatter verified: %s" % ", ".join(sc.errors))
	var kinds_doc: Variant = JSON.parse_string(FileAccess.get_file_as_string(dir.path_join("kinds.json")))
	var want: int = int(kinds_doc["records"]) if kinds_doc is Dictionary and kinds_doc.has("records") else -1
	check(want > 0 and sc.records.size() == want, "%d scatter records match kinds.json" % sc.records.size())
	var wr := WaterRoads.load_dir(dir, c)
	check(wr.ok(), "overlay verified: %s" % ", ".join(wr.errors))
	var cb := PropsBuilder.new()
	var cn := cb.build(c, assets, sc, wr)
	check(cb.stats["props_placed"] > 90000 and cb.stats["props_placed"] == cb.stats["props_requested"], "%d props placed" % cb.stats["props_placed"])
	check(cb.stats["missing_models"].is_empty(), "no missing models %s" % str(cb.stats["missing_models"]))
	print("  stats ", cb.stats)
	check(cb.stats["kinds"] >= 45, "%d different models used" % cb.stats["kinds"])
	cn.free()
	var flora := FloraPlacer.place(c, wr)
	var kinds := {}
	for f in flora:
		kinds[f["entity"]] = true
	for need in ["reeds_a", "lily_pads", "stone_bridge_segment", "milestone_hermes_herm", "cypress_slim", "cliff_face_straight", "wheat_field_patch", "driftwood_beach"]:
		check(kinds.has(need), "flora includes " + need)
	check(FloraPlacer.place(c, wr) == flora, "flora deterministic")
	print("tampered overlay refused")
	var otmp := OS.get_cache_dir().path_join("gorgo_overlay_test")
	DirAccess.make_dir_recursive_absolute(otmp)
	for f in ["roads_rivers.json", "overlay.bin"]:
		DirAccess.copy_absolute(dir.path_join(f), otmp.path_join(f))
	var ob := FileAccess.open(otmp.path_join("overlay.bin"), FileAccess.READ_WRITE)
	ob.seek(5)
	ob.store_8(3)
	ob.close()
	check(not WaterRoads.load_dir(otmp, c).ok(), "tampered overlay refused")
	print("tampered scatter refused")
	var tmp := OS.get_cache_dir().path_join("gorgo_scatter_test")
	DirAccess.make_dir_recursive_absolute(tmp)
	for f in ["kinds.json", "scatter.bin"]:
		DirAccess.copy_absolute(dir.path_join(f), tmp.path_join(f))
	check(MapScatter.load_dir(tmp).ok(), "untouched copy loads")
	var fa := FileAccess.open(tmp.path_join("scatter.bin"), FileAccess.READ_WRITE)
	fa.seek(200)
	var old := fa.get_8()
	fa.seek(200)
	fa.store_8((old + 1) & 255)
	fa.close()
	var bad := MapScatter.load_dir(tmp)
	check(not bad.ok() and bad.records.is_empty() and "sha256 mismatch" in bad.errors[0], "refused: " + str(bad.errors))
	print("RESULT: ", "PASS" if failures == 0 else "%d FAILED" % failures)
	quit(failures)
