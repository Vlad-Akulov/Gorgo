## A bolt sent back off the Spartan's shield leaves from the shield; a tower's bolt still comes from up on the tower.
##   godot --headless --path client -s res://tests/test_return_shot.gd
extends SceneTree


func _initialize() -> void:
	_run.call_deferred()  # the view names the Net autoload, which is only known once the tree runs


func _run() -> void:
	var net := root.get_node("Net")
	net.use_fake_world("", net.FACTION_SPARTA)
	var view: Node3D = load("res://scenes/fps/fps_view.tscn").instantiate()
	root.add_child(view)
	while net.local_hero().is_empty():
		await process_frame
	var me: Array = net.local_hero()
	var here := Vector2(float(me[1]), float(me[2]))
	var failed := 0
	var id := 900001
	for c in [[here + Vector2(0.6, 0.0), float(me[3]) + 1.1, "returned"], [here + Vector2(30.0, 0.0), -1.0, "tower's"]]:
		var at: Vector2 = c[0]
		view._enemy_launch({"a": id, "x": at.x, "y": at.y}, 56, Vector2(1, 0), 40.0, 0.0)
		var y: float = (view._proj[id]["node"] as Node3D).position.y
		var want: float = c[1] if c[1] >= 0.0 else view._gy(at.x, at.y) + 6.0
		if absf(y - want) > 0.01:
			print("FAIL the %s bolt starts at %.2f, expected %.2f" % [c[2], y, want])
			failed += 1
		id += 1
	print("return shot: %s" % ("ok" if failed == 0 else "%d failed" % failed))
	quit(0 if failed == 0 else 1)
