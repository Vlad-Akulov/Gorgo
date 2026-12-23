## The RTS view puts one side panel up for the Gods, the Merchants or a spectator, and calls the same hooks on whichever
## it is: a panel without one of them is a script error on the first refused order or the first rematch.
##   godot --headless --path client -s res://tests/test_seat_panels.gd
extends SceneTree


func _initialize() -> void:
	_run.call_deferred()  # the panels name the Net autoload, which is only known once the tree runs


func _run() -> void:
	var failed := 0
	for name in ["gods_panel", "merchants_panel", "spectator_panel"]:
		var panel: Object = load("res://scripts/rts/%s.gd" % name).new()
		for hook in ["refusal", "forget_match", "key", "consume_click"]:
			if not panel.has_method(hook):
				print("FAIL %s has no %s()" % [name, hook])
				failed += 1
		panel.free()
	print("seat panels: %s" % ("ok" if failed == 0 else "%d failed" % failed))
	quit(0 if failed == 0 else 1)
