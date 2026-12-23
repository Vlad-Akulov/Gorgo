extends SceneTree
# The Labyrinth's doorways follow the portals: a fresh map puts them somewhere else in the next match.


func _initialize() -> void:
	_run.call_deferred()


func _run() -> void:
	var view: Node3D = load("res://scripts/fps/maze_view.gd").new()
	root.add_child(view)
	var failed := 0
	for at in [[100.0, 50.0], [300.0, 420.0]]:
		view.build({"size": 41, "walls": "00".repeat(41 * 41), "portals": [[at[0], at[1], 4100.0, 10.0]]})
		var doors := []
		for n in view.find_children("*", "OmniLight3D", true, false):
			var p: Vector3 = (n.get_parent() as Node3D).position
			if n.get_parent().get_parent() != null and n.get_parent().get_parent().name == "Doors":
				doors.append(Vector2(p.x, p.z))
		if doors != [Vector2(at[0], at[1])]:
			print("FAIL: doorways at ", doors, " when the portal is at ", at)
			failed += 1
	print("maze doors: ", "ok" if failed == 0 else "%d failed" % failed)
	quit(failed)
