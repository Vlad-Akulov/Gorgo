extends SceneTree
## godot --headless --path client --script res://godot_map/tests/run_sites_tests.gd
var failures := 0


func check(c: bool, msg: String) -> void:
	print("  ok   " if c else "  FAIL ", msg)
	if not c:
		failures += 1


func _json(path: String) -> Dictionary:
	return JSON.parse_string(FileAccess.get_file_as_string(path))


func _copy(src: String, dst: String) -> void:
	var f := FileAccess.open(dst, FileAccess.WRITE)
	f.store_buffer(FileAccess.get_file_as_bytes(src))
	f.close()


func _initialize() -> void:
	var repo := ProjectSettings.globalize_path("res://").path_join("..").simplify_path()
	var assets := repo.path_join("assets")
	for m in ["crete_proto", "troy_proto", "arcadia_proto", "archipelago_proto"]:
		var dir := repo.path_join("maps/" + m)
		var raw := _json(dir.path_join("sites.json"))
		print(m)
		var s := MapSites.load_dir(dir)
		check(s.ok(), "loads %s" % str(s.errors))
		check(s.plots.size() == raw["plots"].size() and s.plots.size() > 0, "plot count %d" % s.plots.size())
		check(s.cover.size() == raw["cover"].size() and s.cover.size() > 0, "cover count %d" % s.cover.size())
		check(s.sites.size() == raw["sites"].size(), "site count")
		# plots_in_region against a count straight from the JSON
		var per := {}
		for p in raw["plots"]:
			per[p["region"]] = per.get(p["region"], 0) + 1
		var good := true
		var total := 0
		for r in per:
			var got := s.plots_in_region(r).size()
			total += got
			good = good and got == per[r]
		check(good and total == raw["plots"].size(), "plots_in_region matches per-region counts (%d regions)" % per.size())
		check(s.plots_in_region("no_such_region").is_empty(), "unknown region is empty")
		# cover_in_radius vs brute force on random points
		var md := MapData.load_file(dir.path_join("map.json"))
		var size := md.size_m()
		var rng := RandomNumberGenerator.new()
		rng.seed = 12345
		var all_same := true
		var nonempty := 0
		for k in 150:
			var pos := Vector2(rng.randf_range(-50, size.x + 50), rng.randf_range(-50, size.y + 50))
			var r := rng.randf_range(0.0, 150.0) if k % 5 else rng.randf_range(150.0, 500.0)
			var want := {}
			for c in raw["cover"]:
				if Vector2(c["x"], c["y"]).distance_squared_to(pos) <= r * r:
					want[c["id"]] = true
			var have := s.cover_in_radius(pos, r)
			var ids := {}
			for c in have:
				ids[c["id"]] = true
			if ids.size() != have.size() or ids.size() != want.size():
				all_same = false
			else:
				for id in want:
					if not ids.has(id):
						all_same = false
			if not want.is_empty():
				nonempty += 1
		check(all_same, "cover_in_radius equals brute force on 150 random points (%d non-empty)" % nonempty)
		check(s.cover_in_radius(Vector2(100, 100), -1.0).is_empty(), "negative radius is empty")
		# node
		var node := s.build_node(md)
		var pm: MultiMesh = (node.get_node("Plots") as MultiMeshInstance3D).multimesh
		var cm: MultiMesh = (node.get_node("Cover") as MultiMeshInstance3D).multimesh
		check(pm.instance_count == s.plots.size() and cm.instance_count == s.cover.size(), "multimesh instance counts match")
		# (the headless server does not store instance transforms, so check the transform functions)
		var p0: Dictionary = s.plots[0]
		var t := s.plot_xform(md, p0)
		check(is_equal_approx(t.origin.x, p0["x"]) and is_equal_approx(t.origin.z, p0["y"]), "first plot placed at its x, y")
		check(is_equal_approx(t.basis.get_scale().x, float(p0["w"])) and is_equal_approx(t.basis.get_scale().y, MapSites.PLOT_THICKNESS_M), "first plot is a w x 0.6 x w slab")
		var c0: Dictionary = s.cover[0]
		var ct := s.cover_xform(md, c0)
		var ex := ct.basis * Vector3.RIGHT
		var ya := deg_to_rad(float(c0["yaw"]))
		check(is_equal_approx(ct.basis.get_scale().z, float(c0["d"])) and (ex.normalized()).is_equal_approx(Vector3(cos(ya), 0, sin(ya))), "cover length axis follows yaw clockwise from east")
		check(ct.origin.y >= float(c0["h"]) * 0.5 - 0.001, "cover rests on the ground")
		node.free()

	print("yaw convention")
	var b := Basis(Vector3.UP, -deg_to_rad(90.0))
	check((b * Vector3.RIGHT).is_equal_approx(Vector3(0, 0, 1)), "yaw 90 turns local +x to world south (+z)")

	print("sha mismatch refused")
	var src := repo.path_join("maps/crete_proto")
	var tdir := "/tmp/gorgo_sites_test"
	DirAccess.make_dir_recursive_absolute(tdir)
	for n in ["map.json", "overlay.bin"]:
		_copy(src.path_join(n), tdir.path_join(n))
	var doc := _json(src.path_join("sites.json"))
	doc["source_sha256"]["terrain"] = "0".repeat(64)
	var f := FileAccess.open(tdir.path_join("sites.json"), FileAccess.WRITE)
	f.store_string(JSON.stringify(doc))
	f.close()
	var good_copy := _json(src.path_join("sites.json"))
	var f0 := FileAccess.open(tdir.path_join("sites.json"), FileAccess.WRITE)
	f0.store_string(JSON.stringify(good_copy))
	f0.close()
	check(MapSites.load_dir(tdir).ok(), "unmodified copy in the temp folder loads (control)")
	f0 = FileAccess.open(tdir.path_join("sites.json"), FileAccess.WRITE)
	f0.store_string(JSON.stringify(doc))
	f0.close()
	var bad := MapSites.load_dir(tdir)
	check(not bad.ok() and "terrain" in bad.errors[0] and bad.plots.is_empty() and bad.cover.is_empty(), "wrong source_sha256 refused, lists empty: %s" % str(bad.errors))
	doc = _json(src.path_join("sites.json"))
	doc["map_json_sha256"] = "f".repeat(64)
	f = FileAccess.open(tdir.path_join("sites.json"), FileAccess.WRITE)
	f.store_string(JSON.stringify(doc))
	f.close()
	bad = MapSites.load_dir(tdir)
	check(not bad.ok() and "map_json_sha256" in bad.errors[0] and bad.plots.is_empty(), "wrong map_json_sha256 refused: %s" % str(bad.errors))
	# a stale map.json (edited after sites were made)
	_copy(src.path_join("sites.json"), tdir.path_join("sites.json"))
	f = FileAccess.open(tdir.path_join("map.json"), FileAccess.WRITE)
	f.store_string(FileAccess.get_file_as_string(src.path_join("map.json")) + "\n")
	f.close()
	bad = MapSites.load_dir(tdir)
	check(not bad.ok() and "map_json_sha256" in bad.errors[0], "edited map.json makes sites stale: %s" % str(bad.errors))
	var empty := OS.get_cache_dir().path_join("gorgo_sites_empty")
	DirAccess.make_dir_recursive_absolute(empty)
	if FileAccess.file_exists(empty.path_join("sites.json")):
		DirAccess.remove_absolute(empty.path_join("sites.json"))
	check(not MapSites.load_dir(empty).ok(), "no sites.json is an error, not a crash")

	print("MapWorld")
	var w := MapWorld.new()
	root.add_child(w)
	check(w.load_map(repo.path_join("maps/troy_proto/map.json"), assets), "troy loads %s" % str(w.errors))
	check(w.sites != null and w.sites_node != null and not w.sites_node.visible, "sites built, hidden by default")
	w.show_sites = true
	check(w.sites_node.visible, "show_sites shows them")
	check(w.cover_in_radius(Vector2(1000, 1000), 0.0).size() >= 0 and w.plots_in_region("none").is_empty(), "world helpers answer")
	var w2 := MapWorld.new()
	root.add_child(w2)
	check(w2.load_map(repo.path_join("maps/proto0.json"), assets) and w2.sites == null, "proto0 has no sites, loads fine")
	print("RESULT: ", "PASS" if failures == 0 else "%d FAILED" % failures)
	quit(failures)
