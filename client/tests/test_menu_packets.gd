extends SceneTree
# Packets still arriving for the seat just left must not fill the menu's (or the next screen's) world.


func _initialize() -> void:
	var net: Node = load("res://scripts/net.gd").new()
	var failed := 0
	net.in_menu = true
	net._handle({"t": "welcome", "player": 0, "faction": 1})
	net._handle({"t": "world", "tick": 5, "units": []})
	if not net.world.is_empty() or net.me_player == 0 or net.me_faction == 1:
		print("FAIL: the menu kept the left seat: ", net.me_player, " ", net.world)
		failed += 1
	net.in_menu = false
	net._handle({"t": "world", "tick": 6, "units": []})
	if int(net.world.get("tick", 0)) != 6:
		print("FAIL: a seated client lost its world")
		failed += 1
	# a small window shrinks the screens to fit; a normal or large one is left alone
	for c in [[Vector2(1280, 720), 1.0], [Vector2(1920, 1080), 1.0], [Vector2(800, 600), 0.625], [Vector2(1280, 540), 0.75]]:
		if not is_equal_approx(net.ui_scale(c[0]), c[1]):
			print("FAIL: ui_scale ", c[0], " = ", net.ui_scale(c[0]))
			failed += 1
	# a picked Menu size is given as far as it fits
	for c in [[Vector2(2560, 1440), 1.5, 1.5], [Vector2(2560, 1440), 2.0, 2.0], [Vector2(1366, 768), 1.5, 768.0 / 720.0], [Vector2(800, 600), 2.0, 0.625]]:
		if not is_equal_approx(net.ui_scale(c[0], c[1]), c[2]):
			print("FAIL: ui_scale ", c[0], " asked ", c[1], " = ", net.ui_scale(c[0], c[1]))
			failed += 1
	net.free()
	print("menu packets: ", "ok" if failed == 0 else "%d failed" % failed)
	quit(failed)
