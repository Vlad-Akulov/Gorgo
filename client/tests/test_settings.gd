extends SceneTree
## Settings are saved, read back and applied, and the settings screen closes on Esc.
##   godot --headless --path client -s res://tests/test_settings.gd

var _checks := 0
var _failed := 0


func _check(ok: bool, what: String) -> void:
	_checks += 1
	if not ok:
		_failed += 1
		printerr("FAIL: ", what)


func _initialize() -> void:
	_run()


func _run() -> void:
	await process_frame
	var settings: Node = root.get_node("Settings")
	var sfx: Node = root.get_node("Sfx")
	settings.path = "user://test_settings.cfg"
	settings.volume_db = -13.0
	settings.mouse_sens = 1.75
	settings.pan_speed = 0.5
	settings.edge_scroll = false
	settings.window_size = "1600x900"
	settings.save()
	settings.volume_db = 0.0
	settings.mouse_sens = 1.0
	settings.pan_speed = 1.0
	settings.edge_scroll = true
	settings.window_size = ""
	settings.read()
	_check(settings.volume_db == -13.0 and settings.mouse_sens == 1.75 and settings.pan_speed == 0.5, "numbers come back")
	_check(not settings.edge_scroll and settings.window_size == "1600x900", "switches and window size come back")

	var f := ConfigFile.new()
	f.set_value("controls", "mouse_sens", 99.0)
	f.save(settings.path)
	settings.read()
	_check(settings.mouse_sens == 3.0, "a silly value in the file is clamped")

	# The sound keys are remembered too.
	sfx.master_db = -4.0
	var key := InputEventKey.new()
	key.keycode = KEY_F9
	key.pressed = true
	sfx._unhandled_key_input(key)
	_check(settings.volume_db == -7.0, "F9 is saved")

	var panel: Node = load("res://scripts/settings_panel.gd").open(self)
	await process_frame
	_check(panel.is_inside_tree(), "the panel opens")
	var esc := InputEventKey.new()
	esc.keycode = KEY_ESCAPE
	esc.pressed = true
	panel._input(esc)
	await process_frame
	await process_frame
	_check(not is_instance_valid(panel), "Esc closes it")

	DirAccess.remove_absolute(ProjectSettings.globalize_path(settings.path))
	var menu: Variant = load("res://scripts/main.gd")  # the address typed on the menu's Join page
	for pair in [["192.168.1.20", "192.168.1.20:7000"], [" 10.0.0.5:7100 ", "10.0.0.5:7100"], ["10.0.0", ""], ["10.0.0.5:x", ""], ["", ""]]:
		if menu.server_address(pair[0]) != pair[1]:
			print("FAIL server_address(%s) gave '%s'" % [pair[0], menu.server_address(pair[0])])
			_failed += 1
		_checks += 1
	print("test_settings: %d checks, %d failed" % [_checks, _failed])
	quit(1 if _failed > 0 else 0)
