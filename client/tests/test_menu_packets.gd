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
	net.free()
	print("menu packets: ", "ok" if failed == 0 else "%d failed" % failed)
	quit(failed)
