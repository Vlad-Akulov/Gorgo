extends SceneTree
## The Spartan's line at a mine agrees with the server: everyone inside its ring holds it, seen or not.
##   godot --headless --path client -s res://tests/test_mine_prompt.gd

var failed := 0


func _initialize() -> void:
	_run.call_deferred()


func _run() -> void:
	await process_frame
	var hints: Control = load("res://scripts/fps/spartan_hints.gd").new()
	var mine := [2, 100.0, 100.0, 2, 0]
	# A guard 7 m beyond the mine, 14 m from the hero's side of it: out of sight, but it still holds the mine.
	var far: String = hints.mine_line(mine, [[9, 107.0, 100.0]], 0.0)
	_check("a guard behind the mine is named: " + far, far.begins_with("Clear the 1 guard "))
	var away: String = hints.mine_line(mine, [[9, 109.0, 100.0]], 50.0)
	_check("one outside the ring is not: " + away, away.begins_with("Stripping the mine: 2.0"))
	hints.free()
	print("%d failed" % failed)
	quit(1 if failed else 0)


func _check(what: String, ok: bool) -> void:
	print("%s %s" % ["ok  " if ok else "FAIL", what])
	if not ok:
		failed += 1
