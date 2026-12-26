## Curses ring what they actually hold back (both cities' buildings), ore comes down with a mountain split under it, and a whisper rings again after a rematch
## has handed its row id out a second time.
##   godot --headless --path client -s res://tests/test_curse_marks.gd
extends SceneTree


func _initialize() -> void:
	_run.call_deferred()  # the scripts name the Net autoload, which is only known once the tree runs


func _run() -> void:
	var failed := 0
	var net := root.get_node("Net")

	var fx: Node3D = load("res://scripts/god_fx.gd").new()
	fx.setup(func(_x: float, _y: float) -> float: return 0.0, false)
	root.add_child(fx)
	var buildings := [[1, 10.0, 10.0, 100, 2, net.FACTION_THEBES], [2, 30.0, 10.0, 100, 2, net.FACTION_ATHENS]]
	for curse in ["harvest", "stillness"]:
		fx._update_marks({"curses": {curse: 5.0}, "buildings": buildings}, 0.0)
		var prefix: String = "harvest" if curse == "harvest" else "still"
		for id in [1, 2]:
			if not fx._marks.has(prefix + str(id)):
				print("FAIL no %s ring on building %d" % [curse, id])
				failed += 1

	# The ore of a split mountain is heard of before the ground is cut: it must come down with it.
	var ground := [13.0]
	var split: Node3D = load("res://scripts/god_fx.gd").new()
	split.setup(func(_x: float, _y: float) -> float: return ground[0], false)
	root.add_child(split)
	var ore := {"objectives": [[9, split.LODE_KIND, 5.0, 5.0, 100, 0, 0]]}
	split._update_lodes(ore, 0.0)
	ground[0] = 0.0
	split._update_lodes(ore, 0.1)
	if (split._lodes[9] as Node3D).position.y != 0.0:
		print("FAIL the ore hangs at height %s over the cut pass" % (split._lodes[9] as Node3D).position.y)
		failed += 1

	var cue: CanvasLayer = load("res://scripts/whisper_cue.gd").new()
	root.add_child(cue)
	var here := Node3D.new()
	root.add_child(here)
	var whisper := {"objectives": [[7, 11, 3.0, 4.0, 100, 0, 0]]}
	var rung := 0
	for world in [whisper, whisper, {"objectives": []}, whisper]:
		var before := here.get_child_count()
		cue.listen(world, null, here)
		rung += here.get_child_count() - before
	if rung != 2:
		print("FAIL a whisper rang %d times, expected 2" % rung)
		failed += 1

	print("curse marks: %s" % ("ok" if failed == 0 else "%d failed" % failed))
	quit(0 if failed == 0 else 1)
