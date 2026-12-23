## What is down in the Labyrinth (far east of the map) is not drawn off the edge of the minimap.
##   godot --headless --path client -s res://tests/test_minimap_below.gd
extends SceneTree

var failed := 0


func _initialize() -> void:
	_run.call_deferred()  # the view names the Net autoload, which is only known once the tree runs


func _check(what: String, ok: bool) -> void:
	if not ok:
		print("FAIL ", what)
		failed += 1


func _ent(group: String, kind: int, own: bool, at: Vector2) -> Dictionary:
	return {"group": group, "kind": kind, "own": own, "color": Color.WHITE, "target": Vector3(at.x, 0, at.y)}


func _run() -> void:
	var view: Node3D = load("res://scripts/rts/rts_view.gd").new()
	view.map_size = Vector2(1024, 1024)
	var above := Vector2(100, 100)
	var below := Vector2(4200, 100)
	view.ents = {1: _ent("unit", 1, true, above), 2: _ent("unit", 1, true, below), 3: _ent("unit", 7, false, below),
		4: _ent("hero", 0, false, below)}
	_check("my unit below is not on the minimap", view.minimap_units(true) == [above])
	_check("nor a trader below", view.minimap_traders().is_empty())
	_check("nor the Spartan below", view.minimap_enemies().is_empty())
	view.free()
	print("minimap: ", "OK" if failed == 0 else "%d FAILED" % failed)
	quit(1 if failed else 0)
