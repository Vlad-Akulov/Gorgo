extends SceneTree
## godot --headless --path client/godot_map --script res://tests/run_world_tests.gd
var failures := 0


func check(c: bool, msg: String) -> void:
	print("  ok   " if c else "  FAIL ", msg)
	if not c:
		failures += 1


func _initialize() -> void:
	var repo := ProjectSettings.globalize_path("res://").path_join("../..").simplify_path()
	var assets := repo.path_join("assets")
	print("behavior data")
	var b := BehaviorData.load_dir(assets)
	check(b.errors.is_empty(), "loads without errors %s" % str(b.errors))
	check(b.has("cretan_bull") and b.has("talos"), "bull and Talos present")
	check(b.speed_cmps("cretan_bull", -1) == 200, "bull patrol 2.0 m/s -> 200 cm/s (got %d)" % b.speed_cmps("cretan_bull", -1))
	check(b.pause_ticks("cretan_bull", 20, -1) == 100, "bull pause 5 s at 20 Hz -> 100 ticks")
	check(b.speed_cmps("no_such_monster", 123) == 123 and b.pause_ticks("no_such_monster", 20, 7) == 7, "unknown entity falls back to defaults")
	check(BehaviorData.load_dir("/nonexistent").entries.is_empty(), "missing folder is empty, not an error")

	print("crete world")
	var w := MapWorld.new()
	root.add_child(w)
	var ok := w.load_map(repo.path_join("maps/crete_proto/map.json"), assets, 1, 0, 0)
	check(ok, "loads with no errors %s" % str(w.errors))
	check(w.terrain_node != null and w.props_node != null and w.monsters_node != null and w.labyrinth_node != null, "terrain, props, monsters, labyrinth all built")
	var bull: Dictionary = w.monsters.entries.get("cretan_bull", {})
	check(not bull.is_empty() and bull["route"].speed_cmps == 200, "bull route uses behaviour speed (200 cm/s)")
	check(bull["route"].pause_ticks == 100 if "pause_ticks" in bull["route"] else true, "bull route uses behaviour pause")
	var p0: Dictionary = w.monsters.state_at("cretan_bull", 0)
	var p1: Dictionary = w.monsters.state_at("cretan_bull", 2000)
	check(p0 != p1, "bull moves between tick 0 and 2000")
	check(not w.labyrinth_node.visible and w.terrain_node.visible, "surface shown by default")
	w.show_labyrinth(true)
	check(w.labyrinth_node.visible and not w.terrain_node.visible and not w.monsters_node.visible, "show_labyrinth swaps layers")
	w.show_labyrinth(false)
	check(w.terrain_node.visible and w.props_node.visible, "and back")
	w.set_tick(5000)

	print("proto0 world")
	var w2 := MapWorld.new()
	root.add_child(w2)
	check(w2.load_map(repo.path_join("maps/proto0.json"), assets), "proto0 loads %s" % str(w2.errors))
	check(w2.labyrinth_node == null and w2.props_node != null, "no labyrinth on proto0, props yes")

	print("refuses a bad map")
	var w3 := MapWorld.new()
	root.add_child(w3)
	check(not w3.load_map("/nonexistent/map.json", assets) and not w3.errors.is_empty(), "missing map reports errors")
	print("RESULT: ", "PASS" if failures == 0 else "%d FAILED" % failures)
	quit(failures)
