extends SceneTree
## Which effects get an icon, and for whom (scripts/status_icons.gd).
##   godot --headless --path client --script tests/test_status_icons.gd

var failures := 0


func check(ok: bool, what: String) -> void:
	if not ok:
		failures += 1
		print("FAIL: ", what)


func _initialize() -> void:
	_run.call_deferred()


func _run() -> void:
	var Icons: GDScript = load("res://scripts/status_icons.gd")   # it names the Net autoload, known once the tree runs
	var ids := func(w: Dictionary, faction: int, player: int) -> Array:
		return Icons.statuses(w, faction, player).map(func(s: Dictionary) -> String: return s.id)
	var cursed := {"curses": {"lame": 5.0, "harvest": 0.0, "market": 0, "stillness": 0}, "match": {"sparta": 50, "thebes": 5, "athens": 40, "merchants": 60}}
	check(ids.call(cursed, 1, 0) == ["lame"], "lame foot shows")
	check(ids.call(cursed, 2, 1) == [], "a side far behind is spared, and shows nothing")
	check(ids.call(cursed, 6, 0) == [], "a spectator has no effects")
	# hero: [id, x, y, z, yaw, pitch, hp, flags, cooldown, owner, vx, vy, reserved]
	var hero := {"heroes": [[7, 100.0, 100.0, 0, 0, 0, 90, 0x80, 0, 0, 0, 0, 0x02]], "objectives": [[9, 30, 102.0, 101.0, 0, 0, 0]]}
	check(ids.call(hero, 1, 0) == ["stone", "plague", "fire"], "the Spartan's stone, plague and fire")
	# unit: [id, x, y, hp, heading, kind, flags, order, owner, sick, shade]
	var units := {"units": [[1, 0, 0, 9, 0, 0, 0, 0x80, 1, 1, 0], [2, 0, 0, 9, 0, 0, 0, 0, 2, 0, 0]], "objectives": [[3, 12, 0, 0, 90, 15, 12], [4, 12, 0, 0, 50, 18, 30]]}
	check(ids.call(units, 2, 1) == ["stone", "plague", "pig", "revel"], "a city's people, a pig spell and a revel: %s" % [ids.call(units, 2, 1)])
	# the Palladium's row: [id, 2, x, y, taking, state, whose]
	var carried := {"objectives": [[5, 2, 0, 0, 0, 1, 1]]}
	check(ids.call(carried, 1, 0) == ["palladium"] and ids.call(carried, 2, 1) == [], "the Spartan carrying the Palladium has its effect")
	var coming := {"objectives": [[5, 2, 0, 0, 0, 2, 2]]}
	check(ids.call(coming, 2, 1) == [], "a soldier's side has no boon until it is home")
	var home := {"objectives": [[5, 2, 0, 0, 0, 3, 8]]}
	check(ids.call(home, 8, 2) == ["palladium"] and ids.call(home, 1, 0) == [], "the city that keeps it")
	check(Icons.favour_status(2, 1, 10.0).body == "You mend.", "the Spartan has no people")
	check(Icons.favour_status(2, 2, 10.0).body == "Your people mend.", "a city does")
	print("status icons: %d failures" % failures)
	quit(1 if failures else 0)
