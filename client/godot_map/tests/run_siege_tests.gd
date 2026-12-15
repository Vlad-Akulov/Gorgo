extends SceneTree
## godot --headless --path client --script res://godot_map/tests/run_siege_tests.gd
var failures := 0


func check(c: bool, msg: String) -> void:
	print("  ok   " if c else "  FAIL ", msg)
	if not c:
		failures += 1


## Independent expectation from the raw JSON numbers.
func expect(raw: Dictionary, tick: int) -> Dictionary:
	var tm: Dictionary = raw["siege"]["timer"]
	var fall := int(tm["fall_tick"])
	var stages: Array = tm["breach_stages_tick"]
	var t := maxi(tick, 0)
	var n := 0
	for s in stages:
		if t >= int(s):
			n += 1
	var sec := int(floor(float(t) / float(tm["season_ticks"])))
	if t >= fall:
		return {"phase": "fallen", "stage": 3, "integ": 0.0, "ttf": 0, "season": sec % tm["seasons"].size()}
	return {"phase": "sieged" if n == 0 else "breaching", "stage": n, "integ": 1.0 - 0.25 * n, "ttf": fall - t,
		"season": sec % tm["seasons"].size()}


## Gate `i` of the raw siege dict moved `dist` metres perpendicular to its wall edge (off the polygon).
func _off_wall(s: Dictionary, i: int, dist: float) -> Array:
	var poly: Array = s["walls"]["polygon"]
	var p := Vector2(float(s["gates"][i]["position"][0]), float(s["gates"][i]["position"][1]))
	var best := 1e18
	var nrm := Vector2.ZERO
	for k in poly.size():
		var a := Vector2(float(poly[k][0]), float(poly[k][1]))
		var b := Vector2(float(poly[(k + 1) % poly.size()][0]), float(poly[(k + 1) % poly.size()][1]))
		var q := Geometry2D.get_closest_point_to_segment(p, a, b)
		if p.distance_to(q) < best:
			best = p.distance_to(q)
			var e := (b - a).normalized()
			nrm = Vector2(-e.y, e.x)
	var out := p + nrm * dist
	return [out.x, out.y]


func _initialize() -> void:
	var repo := ProjectSettings.globalize_path("res://").path_join("..").simplify_path()
	var path := repo.path_join("maps/troy_proto/map.json")
	var raw: Dictionary = JSON.parse_string(FileAccess.get_file_as_string(path))
	var rs: Dictionary = raw["siege"]
	var d := MapData.load_file(path)
	check(d.ok(), "troy loads with siege validation %s" % str(d.errors))
	check(d.has_siege(), "has_siege")
	check(d.siege["polygon"].size() == rs["walls"]["polygon"].size() and d.siege["polygon"].size() >= 3, "polygon points %d" % d.siege["polygon"].size())
	check(d.siege["gates"].size() == rs["gates"].size() and d.siege["gates"].size() == 3, "gates %d" % d.siege["gates"].size())
	var on_wall := true
	for g in d.siege["gates"]:
		var nd: float = MapData.ring_nearest(d.siege["polygon"], g["position"])["dist"]
		on_wall = on_wall and nd <= MapData.SIEGE_GATE_TOLERANCE_M
	check(on_wall, "every gate lies on the wall polygon within %.1f m" % MapData.SIEGE_GATE_TOLERANCE_M)
	check(d.siege["breach_ticks"] == [32400, 48600, 58320] and d.siege["fall_tick"] == 64800, "timer ticks")
	check(is_equal_approx(d.siege["wall_height_m"], float(rs["walls"]["height_m"])), "wall height from map")
	for m in ["crete_proto", "arcadia_proto", "archipelago_proto"]:
		var o := MapData.load_file(repo.path_join("maps/" + m + "/map.json"))
		check(o.ok() and not o.has_siege() and o.siege_state(5).is_empty(), "%s has no siege, state empty" % m)

	# siege_state at boundaries
	var tm: Dictionary = rs["timer"]
	var stg: Array = tm["breach_stages_tick"]
	var fall := int(tm["fall_tick"])
	var ticks: Array[int] = [-5, 0, 1, int(tm["season_ticks"]) - 1, int(tm["season_ticks"]), fall - 1, fall, fall + 1, fall * 3]
	for s in stg:
		ticks.append_array([int(s) - 1, int(s), int(s) + 1])
	var all_ok := true
	for t in ticks:
		var got := d.siege_state(t)
		var want := expect(raw, t)
		var good: bool = got["phase"] == want["phase"] and got["breach_stage"] == want["stage"] \
			and is_equal_approx(got["wall_integrity"], want["integ"]) and got["ticks_to_fall"] == want["ttf"] and got["season"] == want["season"]
		if not good:
			print("    mismatch tick %d: %s vs %s" % [t, str(got), str(want)])
		all_ok = all_ok and good
	check(all_ok, "siege_state matches independent expectation at %d boundary ticks" % ticks.size())
	check(d.siege_state(0)["phase"] == "sieged" and d.siege_state(fall - 1)["phase"] == "breaching" and d.siege_state(fall)["phase"] == "fallen", "phases at 0, fall-1, fall")
	check(d.siege_state(int(stg[0]) - 1)["breach_stage"] == 0 and d.siege_state(int(stg[0]))["breach_stage"] == 1, "stage 1 flips exactly at its tick")

	# validation refuses broken sieges
	var bad := [
		["polygon too short", func(s): s["walls"]["polygon"] = s["walls"]["polygon"].slice(0, 2)],
		["gate far from wall", func(s): s["gates"][0]["position"] = [100.0, 100.0]],
		["gate 5 m off the wall", func(s): s["gates"][0]["position"] = _off_wall(s, 0, 5.0)],
		["fall before breach", func(s): s["timer"]["fall_tick"] = 50000],
		["stages unordered", func(s): s["timer"]["breach_stages_tick"] = [48600, 32400, 58320]],
		["stages count", func(s): s["timer"]["breach_stages_tick"] = [32400, 48600]],
		["duplicate gate id", func(s): s["gates"][1]["id"] = s["gates"][0]["id"]],
		["wall outside map", func(s): s["walls"]["polygon"][0] = [99999.0, 5.0]],
	]
	var base_dir := path.get_base_dir()
	for b in bad:
		var copy: Dictionary = JSON.parse_string(FileAccess.get_file_as_string(path))
		b[1].call(copy["siege"])
		var m := MapData.new()
		var okk := m.load_dict(copy, base_dir)
		check(not okk and str(m.errors).contains("siege"), "rejects: %s" % b[0])
	var closed: Dictionary = JSON.parse_string(FileAccess.get_file_as_string(path))
	closed["siege"]["walls"]["polygon"].append(closed["siege"]["walls"]["polygon"][0])
	var mc := MapData.new()
	check(mc.load_dict(closed, base_dir) and mc.siege["polygon"].size() == d.siege["polygon"].size(), "explicitly closed ring is accepted and stored open")

	# geometry
	var lay := MapSiege.layout(d)
	var sums: Array[float] = []
	var verts: Array[int] = []
	for key in 5:
		var w := MapSiege.build_wall(d, lay, key)
		sums.append(MapSiege.height_sum(d, lay, key))
		verts.append(w["vertices"])
		check(w["vertices"] > 0 and (w["mesh"] as ArrayMesh).get_surface_count() == 1, "stage key %d: wall vertices %d, height sum %.0f m" % [key, w["vertices"], sums[key]])
	var mono := true
	for k in range(1, 5):
		mono = mono and sums[k] < sums[k - 1]
	check(mono, "sum of wall heights strictly decreases over stages 0,1,2,3,fallen %s" % str(sums))
	check(sums[4] < 0.2 * sums[0], "fallen wall is rubble (<20%% of full): %.0f of %.0f" % [sums[4], sums[0]])

	# the node
	var root := MapSiege.build_node(d, 0)
	check(root.get_node_or_null("Wall") != null and root.get_node_or_null("Towers") != null and root.get_node_or_null("Palladion") != null and root.get_node_or_null("Label") != null, "wall, towers, palladion, label exist")
	check(int(root.get_meta("wall_vertices")) > 0 and int(root.get_meta("tower_count")) >= d.siege["polygon"].size() - 6, "tower count %d" % int(root.get_meta("tower_count")))
	var gates_ok := true
	for g in d.siege["gates"]:
		var gn := root.get_node_or_null("Gate_" + g["id"]) as Node3D
		if gn == null:
			gates_ok = false
			continue
		var p2 := Vector2(gn.position.x, gn.position.z)
		gates_ok = gates_ok and p2.distance_to(g["position"]) < 0.01 \
			and gn.get_node_or_null("Posts") != null and gn.get_node_or_null("Marker") != null
	check(gates_ok, "a gate node with posts and marker at each exact gate position")
	var pal := root.get_node("Palladion") as Node3D
	check(Vector2(pal.position.x, pal.position.z).distance_to(d.siege["center"]) < 0.01, "palladion at the city centre")
	check((root.get_node("Label") as Label3D).text.contains("SIEGED"), "label at tick 0: " + (root.get_node("Label") as Label3D).text.replace("\n", " | "))
	var prev_sum := INF
	for t in [0, int(stg[0]), int(stg[1]), int(stg[2]), fall]:
		MapSiege.apply(root, d, t)
		var hs := MapSiege.height_sum(d, lay, MapSiege.stage_key(d.siege_state(t)))
		check(hs < prev_sum and int(root.get_meta("wall_vertices")) > 0, "node at tick %d: key %d height sum %.0f" % [t, int(root.get_meta("stage_key")), hs])
		prev_sum = hs
	check((root.get_node("Label") as Label3D).text.contains("FALLEN"), "label when fallen")
	var gates_after := 0
	for ch in root.get_children():
		if ch.name.begins_with("Gate_"):
			gates_after += 1
	check(gates_after == 3, "gates rebuilt, not duplicated (%d)" % gates_after)
	root.free()

	# MapWorld
	var w := MapWorld.new()
	root_add(w)
	w.load_map(path, "", 1, 0, 0)
	check(w.add_siege() != null, "MapWorld.add_siege builds")
	w.set_siege_tick(fall)
	check(int(w.siege_node.get_meta("stage_key")) == 4, "MapWorld.set_siege_tick(fall) -> fallen look")
	var wc := MapWorld.new()
	root_add(wc)
	wc.load_map(repo.path_join("maps/crete_proto/map.json"), "", 1, 0, 0)
	check(wc.add_siege() == null and wc.siege_node == null, "no siege node on Crete")
	print("siege tests: %d failures" % failures)
	quit(1 if failures > 0 else 0)


func root_add(n: Node) -> void:
	get_root().add_child(n)
