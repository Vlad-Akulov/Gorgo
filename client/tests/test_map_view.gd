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
	# the Gods' fires, rivers and rocks: what is remade piece by piece must match a map made that way from scratch
	var net = root.get_node("Net")
	var cs: float = mv.tile_size
	var row := func(id: int, x: int, y: int, ch: String) -> Array:
		return [id, 14, (x + 0.5) * cs, (y + 0.5) * cs, 0, ch.unicode_at(0)]
	var chars := {}
	for ch: String in mv.legend:
		chars[str(mv.legend[ch].get("name", ""))] = ch
	var before := _ground_of(mv)
	var edits := []
	for i in 12:  # across the joins of the pieces, with water and new rock among it
		edits.append(row.call(i, 10 + i, 16, chars["water"]))
		edits.append(row.call(20 + i, 31, 26 + i, chars["mountain" if i % 2 == 0 else "grass"]))
	net.world = {"ground": edits}
	for i in 40:  # one piece is remade a frame
		await process_frame
	var after := _ground_of(mv)
	var whole = view_script.new()
	root.add_child(whole)
	whole.load_map(path)
	for i in 40:
		await process_frame
	if after == before:
		print("FAIL: ground did not change"); fails += 1
	if after != _ground_of(whole):
		print("FAIL: ground remade in pieces differs from the whole"); fails += 1
	net.world = {"ground": []}
	for i in 40:
		await process_frame
	if _ground_of(mv) != before:
		print("FAIL: ground not put back"); fails += 1
	print("map_view tests: ", "ok" if fails == 0 else "%d failed" % fails)
	quit(fails)

## Every drawn point of the ground, piece by piece.
func _ground_of(mv: Node) -> Array:
	var out := []
	for mi: MeshInstance3D in mv.get_node("Terrain").get_children():
		out.append(mi.mesh.surface_get_arrays(0)[Mesh.ARRAY_VERTEX])
	return out
