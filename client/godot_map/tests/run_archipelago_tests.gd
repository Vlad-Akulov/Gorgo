extends SceneTree
## godot --headless --path client --script res://godot_map/tests/run_archipelago_tests.gd
var failures := 0


func check(c: bool, msg: String) -> void:
	print("  ok   " if c else "  FAIL ", msg)
	if not c:
		failures += 1


func _initialize() -> void:
	var repo := ProjectSettings.globalize_path("res://").path_join("..").simplify_path()
	var assets := repo.path_join("assets")
	var path := repo.path_join("maps/archipelago_proto/map.json")
	var raw: Dictionary = JSON.parse_string(FileAccess.get_file_as_string(path))
	var d := MapData.load_file(path)
	print("MapData")
	check(d.ok(), "loads %s" % str(d.errors))
	check(d.width == 192 and d.height == 128 and d.tile_m == 16.0, "192x128 at 16 m")
	check(d.sea_lanes.size() == raw["sea_lanes"].size() and d.sea_lanes.size() == 27, "27 lanes")
	check(d.harbors.size() == raw["harbors"].size() and d.harbors.size() > 0, "harbors %d" % d.harbors.size())
	check(d.monsters.size() == raw["monsters"].size(), "monsters %d" % d.monsters.size())
	check(d.season_count() == 16, "16 storm seasons")
	var kinds := {}
	for r in d.regions:
		kinds[r["kind"]] = true
	check(kinds.has("legend_island") and kinds.has("sea") and kinds.has("shrine"), "region kinds from the map")
	var have := {}
	for i in d.terrain.size():
		have[d.terrain[i]] = true
	check(have.has(0) and have.has(1) and have.has(2) and have.has(3), "deep, shallow, beach and plain tiles present")
	check(d.terrain_type_at(Vector2i(0, 0)).get("name", "") in ["deep_sea", "shallow_sea"], "map corner is sea")
	# first lane waypoints are harbour tiles (beach/shore) and the rest water
	var water_ok := true
	for l in d.sea_lanes:
		var wps: Array = l["waypoints"]
		for i in range(1, wps.size() - 1):
			water_ok = water_ok and d.is_sea_id(d.terrain_id_at(d.world_to_tile(wps[i])))
	check(water_ok, "interior lane waypoints lie on sea tiles")
	check(raw.get("labyrinth") == null and d.format_kind == MapData.FORMAT_LAYERS, "no labyrinth section")

	print("sha refusal")
	var tdir := "/tmp/gorgo_archi_test"
	DirAccess.make_dir_recursive_absolute(tdir)
	for n in ["map.json", "terrain.bin", "height.bin", "region.bin"]:
		var f := FileAccess.open(tdir.path_join(n), FileAccess.WRITE)
		f.store_buffer(FileAccess.get_file_as_bytes(path.get_base_dir().path_join(n)))
		f.close()
	var bytes := FileAccess.get_file_as_bytes(tdir.path_join("height.bin"))
	bytes[100] = (bytes[100] + 1) % 256
	var f2 := FileAccess.open(tdir.path_join("height.bin"), FileAccess.WRITE)
	f2.store_buffer(bytes)
	f2.close()
	var bad := MapData.load_file(tdir.path_join("map.json"))
	check(not bad.ok() and "sha256" in bad.errors[0], "tampered height.bin refused: %s" % str(bad.errors))

	print("set_season against the JSON")
	var sched: Array = raw["storms"]["schedule"]
	var w := MapWorld.new()
	root.add_child(w)
	check(w.load_map(path, assets), "world loads %s" % str(w.errors))
	var ov := w.add_overlay()
	var lanes := ov.get_node("SeaLanes")
	var all_ok := true
	var shown_counts := PackedInt32Array()
	for season in range(-1, 18):
		w.set_season(season)
		# independent expectation from the raw JSON
		var cut := {}
		var ann := {}
		if season >= 0:
			for id in sched[season % sched.size()]["cut"]:
				cut[id] = true
			for id in sched[(season + 1) % sched.size()]["cut"]:
				ann[id] = true
		var shown := 0
		for l in raw["sea_lanes"]:
			var id: String = l["id"]
			var lane := lanes.get_node("Lane_" + id) as Node3D
			var marker := ov.get_node("LaneAlerts").get_node("Announce_" + id) as Node3D
			if lane.visible != (not cut.has(id)):
				all_ok = false
				print("    lane ", id, " visible=", lane.visible, " season ", season)
			if marker.visible != (ann.has(id) and not cut.has(id)):
				all_ok = false
				print("    marker ", id, " visible=", marker.visible, " season ", season)
			if lane.visible:
				shown += 1
		if season >= 0 and shown != raw["sea_lanes"].size() - cut.size():
			all_ok = false
		if season >= 0 and (cut.size() < 2 or cut.size() > 3):
			all_ok = false
	check(all_ok, "seasons -1..17: hidden lanes and announce markers equal the schedule (wraps at 16)")
	w.set_season(-1)
	var n_vis := 0
	for l in raw["sea_lanes"]:
		if (lanes.get_node("Lane_" + l["id"]) as Node3D).visible:
			n_vis += 1
	check(n_vis == 27, "season -1 shows all 27 lanes")
	check(ov.get_node_or_null("Harbors") != null and ov.get_node("Harbors").get_child_count() == raw["harbors"].size(), "one harbour marker per harbour")
	check(ov.get_node("Monsters").get_child_count() >= raw["monsters"].size(), "monster slots drawn")

	print("monsters")
	check(w.monsters != null and w.monsters.entries.size() == raw["monsters"].size(), "all %d monsters drawn" % raw["monsters"].size())
	check(w.monsters.missing.is_empty(), "no species without a model: %s" % str(w.monsters.missing))
	for id in ["kraken_crown", "cetus_a", "charybdis", "sirens_rock"]:
		var e: Dictionary = w.monsters.entries.get(id, {})
		check(not e.is_empty() and e["layer"] == "sea", "%s drawn on the sea layer" % id)
	w.set_tick(1234)
	var kn: Node3D = w.monsters.entries["kraken_crown"]["node"]
	check(is_equal_approx(kn.position.y, d.sea_level_m), "sea monster sits at sea level")
	var roam: Dictionary = w.monsters.entries["harpies_roam"]
	check(roam["route"] != null, "harpies_roam follows its route")
	check(w.labyrinth_node == null, "no labyrinth")
	check(w.sites != null and w.sites.plots.size() > 0, "sites file loaded")
	print("RESULT: ", "PASS" if failures == 0 else "%d FAILED" % failures)
	quit(failures)
