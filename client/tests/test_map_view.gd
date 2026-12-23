extends SceneTree
## godot --headless --path client --script tests/test_map_view.gd

func _initialize() -> void:
	_run.call_deferred()  # the map names the Net autoload, which is only known once the tree runs


func _run() -> void:
	var fails := 0
	var view_script: GDScript = load("res://scripts/map_view.gd")
	var mv = view_script.new()
	root.add_child(mv)
	var path := ProjectSettings.globalize_path("res://").path_join("../maps/proto0.json")
	if not mv.load_map(path):
		print("FAIL: load proto0")
		quit(1)
		return
	var ws: Vector2 = mv.world_size()
	if ws != Vector2(512, 512):
		print("FAIL: world_size ", ws); fails += 1
	if mv.is_walkable(-5, 10) or mv.is_walkable(600, 10):
		print("FAIL: outside walkable"); fails += 1
	var start: Array = mv.starts.get("sparta", [0, 0])
	if not mv.is_walkable((start[0] + 0.5) * mv.tile_size, (start[1] + 0.5) * mv.tile_size):
		print("FAIL: sparta start not walkable"); fails += 1
	var h: float = mv.height_at(128, 128)
	if is_nan(h) or h < -5 or h > 20:
		print("FAIL: height ", h); fails += 1
	var hit = mv.ground_point_from_ray(Vector3(128, 100, 128), Vector3(0, -1, 0))
	if hit == null or absf(hit.y - mv.height_at(128, 128)) > 0.05:
		print("FAIL: ray ", hit); fails += 1
	if mv.ground_point_from_ray(Vector3(500, 100, 500), Vector3(0, 1, 0)) != null:
		print("FAIL: ray up should miss"); fails += 1
	var tex: Texture2D = mv.make_minimap_texture(64)
	if tex.get_width() != 64:
		print("FAIL: minimap"); fails += 1
	if not mv.has_node("Terrain") or not (mv.has_node("Trees") or mv.has_node("Props")):
		print("FAIL: nodes"); fails += 1
	if mv.get_child_count() > 8:
		print("FAIL: too many nodes ", mv.get_child_count()); fails += 1
	# bad files must fail cleanly
	var bad = view_script.new()
	if bad.load_map("/nonexistent.json"):
		print("FAIL: loaded nonexistent"); fails += 1
	# model props: real .glb models stand on the drawn ground; the legacy primitives are the fallback
	if mv.has_node("Props"):
		var meshes := 0
		for c in mv.get_node("Props").get_children():
			if c is MultiMeshInstance3D:
				meshes += (c as MultiMeshInstance3D).multimesh.instance_count
		if meshes < 100:
			print("FAIL: too few model props ", meshes); fails += 1
		if mv.has_node("Trees") or mv.has_node("Features"):
			print("FAIL: primitives drawn next to model props"); fails += 1
	var legacy = view_script.new()
	legacy.use_model_props = false
	root.add_child(legacy)
	var has_trees := false
	if legacy.load_map(path):
		for c in legacy.get_children():
			has_trees = has_trees or str(c.name).begins_with("Trees")
	if not has_trees or legacy.has_node("Props"):
		print("FAIL: legacy primitives path"); fails += 1
	if legacy.height_at(128, 128) != mv.height_at(128, 128):
		print("FAIL: gameplay height differs between modes"); fails += 1
	print("map_view tests: ", "ok" if fails == 0 else "%d failed" % fails)
	quit(fails)
