extends SceneTree
## godot --headless --path client --script tests/test_map_view.gd

func _init() -> void:
	var fails := 0
	var mv := MapView.new()
	root.add_child(mv)
	var path := ProjectSettings.globalize_path("res://").path_join("../maps/proto0.json")
	if not mv.load_map(path):
		print("FAIL: load proto0")
		quit(1)
		return
	var ws := mv.world_size()
	if ws != Vector2(256, 256):
		print("FAIL: world_size ", ws); fails += 1
	if mv.is_walkable(-5, 10) or mv.is_walkable(300, 10):
		print("FAIL: outside walkable"); fails += 1
	var start: Array = mv.starts.get("sparta", [0, 0])
	if not mv.is_walkable((start[0] + 0.5) * 4.0, (start[1] + 0.5) * 4.0):
		print("FAIL: sparta start not walkable"); fails += 1
	var h := mv.height_at(128, 128)
	if is_nan(h) or h < -5 or h > 20:
		print("FAIL: height ", h); fails += 1
	var hit = mv.ground_point_from_ray(Vector3(128, 100, 128), Vector3(0, -1, 0))
	if hit == null or absf(hit.y - mv.height_at(128, 128)) > 0.05:
		print("FAIL: ray ", hit); fails += 1
	if mv.ground_point_from_ray(Vector3(500, 100, 500), Vector3(0, 1, 0)) != null:
		print("FAIL: ray up should miss"); fails += 1
	var tex := mv.make_minimap_texture(64)
	if tex.get_width() != 64:
		print("FAIL: minimap"); fails += 1
	if not mv.has_node("Terrain") or not mv.has_node("Trees"):
		print("FAIL: nodes"); fails += 1
	if mv.get_child_count() > 8:
		print("FAIL: too many nodes ", mv.get_child_count()); fails += 1
	# bad files must fail cleanly
	var bad := MapView.new()
	if bad.load_map("/nonexistent.json"):
		print("FAIL: loaded nonexistent"); fails += 1
	print("map_view tests: ", "ok" if fails == 0 else "%d failed" % fails)
	quit(fails)
