extends SceneTree
# Joins the running game as the Spartan and waits to be in the world. Run by `tools/play.ps1 -Check` (and so by CI):
#   godot --headless --path client -s res://tests/smoke_join.gd

var _updates := 0


func _initialize() -> void:
	_run.call_deferred()


func _run() -> void:
	var net := root.get_node("Net")
	net.world_updated.connect(func() -> void: _updates += 1)
	net.start_real(net.FACTION_SPARTA)
	var until := Time.get_ticks_msec() + 30000
	while _updates < 10 and Time.get_ticks_msec() < until:
		await process_frame
	var ok := _updates >= 10
	print("smoke join: %s (%d world updates)" % ["OK" if ok else "FAILED", _updates])
	quit(0 if ok else 1)
