## Unit pictures are centred by what was drawn, and every building a city can raise has its own drawn icon.
##   godot --headless --path client -s res://tests/test_portraits.gd
extends SceneTree


func _initialize() -> void:
	_run.call_deferred()  # the scripts name the Net autoload, which is only known once the tree runs


func _run() -> void:
	var portraits: Variant = load("res://scripts/ui/portraits.gd")
	var models: Variant = load("res://scripts/models.gd")
	var menu: Variant = load("res://scripts/rts/build_menu.gd")
	var failed := 0
	# Something drawn high up in a corner comes out in the middle, as large as the picture allows.
	var shot := Image.create_empty(256, 256, false, Image.FORMAT_RGBA8)
	shot.fill_rect(Rect2i(10, 0, 40, 100), Color.WHITE)
	var used: Rect2i = portraits.centred(shot).get_used_rect()
	if absi(used.get_center().x - 64) > 2 or absi(used.get_center().y - 64) > 2 or used.size.y < 110:
		print("FAIL centred picture covers ", used)
		failed += 1
	var drawn := {}
	for city in [["SPECS_THEBES", 0], ["SPECS_ATHENS", models.ATHENS_PLAYER]]:
		for spec in menu.get_script_constant_map()[city[0]]:
			var path := "res://assets/icons_buildings/%s.svg" % models.building_model(spec.kind, city[1])[0]
			if not ResourceLoader.exists(path):
				print("FAIL no icon for %s: %s" % [spec.name, path])
				failed += 1
			drawn[path] = spec.name
	print("portraits: %d building icons, %s" % [drawn.size(), "ok" if failed == 0 else "%d failed" % failed])
	quit(0 if failed == 0 else 1)
