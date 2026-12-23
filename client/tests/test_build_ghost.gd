## The build ghost must be green exactly where the server will accept the order (game/src/sim.cpp and athens.cpp):
## the limit counts that one kind, anything of ours anchors a new building, and nothing goes on top of another.
##   godot --headless --path client -s res://tests/test_build_ghost.gd
extends SceneTree

var failed := 0


func _initialize() -> void:
	_run.call_deferred()  # the view names the Net autoload, which is only known once the tree runs


func _check(what: String, ok: bool) -> void:
	if not ok:
		print("FAIL ", what)
		failed += 1


func _ent(group: String, kind: int, at: Vector2) -> Dictionary:
	return {"group": group, "kind": kind, "own": true, "target": Vector3(at.x, 0, at.y)}


func _run() -> void:
	var view: Node3D = load("res://scripts/rts/rts_view.gd").new()
	view._world = {"me": {"bronze": 999, "wood": 999}}
	view.ents = {1: _ent("field", 2, Vector2(0, 0)), 2: _ent("field", 2, Vector2(20, 0)),
		3: _ent("field", 5, Vector2(40, 0)), 4: _ent("field", 6, Vector2(60, 0))}
	_check("a barracks and a pit are not tooth fields: a third field is allowed", view.build_blocked(2) == "")
	view.ents[5] = _ent("field", 2, Vector2(80, 0))
	view.ents[6] = _ent("field", 2, Vector2(100, 0))
	_check("four tooth fields is the limit", view.build_blocked(2) != "")

	view.athens = true
	view.ents = {1: _ent("field", 2, Vector2(0, 0)), 2: _ent("field", 2, Vector2(20, 0)), 3: _ent("field", 8, Vector2(40, 0))}
	_check("a workshop is not an agora: a third agora is allowed", view.build_blocked(2) == "")
	view.ents[4] = _ent("field", 2, Vector2(60, 0))
	_check("three agoras is the limit", view.build_blocked(2) != "")

	view.ents = {1: _ent("sawmill", 7, Vector2(0, 0)), 2: _ent("tower", 3, Vector2(100, 0))}
	_check("a farm anchors a new building", view._near_own(Vector2(20, 0)))
	_check("so does a tower", view._near_own(Vector2(120, 0)))
	_check("nothing goes on top of a building", view._on_building(Vector2(3, 0)))
	_check("five metres off is clear", not view._on_building(Vector2(5.5, 0)))
	view.free()
	print("build ghost: %s" % ("ok" if failed == 0 else "%d failed" % failed))
	quit(0 if failed == 0 else 1)
