extends Node
## Scripted play for screenshots and smoke tests: `-- --view=rts --script-rts --shot-prefix=/tmp/rts`.
## Sows units through the real UI function, selects with a real mouse drag, orders a move with a
## real right click, and saves a screenshot at each step. Runs on wall-clock time (software
## rendering is slow). Everything goes through the same paths a player's input uses.

var view
var t0 := 0.0
var step := 0
var prefix := "/tmp/rts"
var log_lines := PackedStringArray()

func _ready() -> void:
	var args: Dictionary = Net.get_meta("args")
	prefix = str(args.get("shot-prefix", prefix))
	t0 = Time.get_ticks_msec() / 1000.0

func _now() -> float:
	return Time.get_ticks_msec() / 1000.0 - t0

func _shot(name: String) -> void:
	await RenderingServer.frame_post_draw
	var img := get_viewport().get_texture().get_image()
	var path := "%s_%s.png" % [prefix, name]
	img.save_png(path)
	print("shot ", path, " units=", view.ents.values().filter(func(e): return e.group == "unit").size())

func _click(pos: Vector2, button: int) -> void:
	for pressed in [true, false]:
		var ev := InputEventMouseButton.new()
		ev.position = pos
		ev.global_position = pos
		ev.button_index = button
		ev.pressed = pressed
		Input.parse_input_event(ev)

func _drag(a: Vector2, b: Vector2) -> void:
	var ev := InputEventMouseButton.new()
	ev.position = a; ev.global_position = a; ev.button_index = MOUSE_BUTTON_LEFT; ev.pressed = true
	Input.parse_input_event(ev)
	var mv := InputEventMouseMotion.new()
	mv.position = b; mv.global_position = b
	Input.parse_input_event(mv)
	var up := InputEventMouseButton.new()
	up.position = b; up.global_position = b; up.button_index = MOUSE_BUTTON_LEFT; up.pressed = false
	Input.parse_input_event(up)

func _process(_dt: float) -> void:
	var t := _now()
	match step:
		0:
			if t > 6.0 and not view.ents.is_empty() and view.active_field().size() > 0:
				print("bronze ", view.me().get("bronze"), " fields ", view.active_field())
				step = 1
				# press the real buttons: Runner x2, Shieldwall, Brute
				for k in [1, 1, 2, 3]:
					_click(view.hud.sow_buttons[k].get_global_rect().get_center(), MOUSE_BUTTON_LEFT)
					await get_tree().create_timer(0.4).timeout
				await _shot("1_sown_queued")
				t0 = Time.get_ticks_msec() / 1000.0
		1:
			if t > 16.0:
				step = 2
				await _shot("2_units_out")
				t0 = Time.get_ticks_msec() / 1000.0
		2:
			# box-select everything on screen with a real drag
			var sz := get_viewport().get_visible_rect().size
			_drag(Vector2(sz.x * 0.15, sz.y * 0.15), Vector2(sz.x * 0.85, sz.y * 0.8))
			print("selected ", view.selected.size())
			step = 3
			t0 = Time.get_ticks_msec() / 1000.0
		3:
			if t > 1.0:
				step = 4
				await _shot("3_selected")
				# right-click a point south of the base: should send a move to the server
				var sz := get_viewport().get_visible_rect().size
				_click(Vector2(sz.x * 0.62, sz.y * 0.55), MOUSE_BUTTON_RIGHT)
				t0 = Time.get_ticks_msec() / 1000.0
		4:
			if t > 14.0:
				step = 5
				await _shot("4_marching")
				t0 = Time.get_ticks_msec() / 1000.0
		5:
			if t > 6.0:
				var c := Vector2.ZERO
				var n := 0
				for id in view.selected:
					if view.ents.has(id):
						c += Vector2(view.ents[id].target.x, view.ents[id].target.z)
						n += 1
				if n > 0:
					view.focus_on(c / float(n))
				view.zoom = 22.0
				step = 6
				t0 = Time.get_ticks_msec() / 1000.0
		6:
			if t > 2.0:
				step = 7
				await _shot("5_closeup")
				await _build_demo()
				view.zoom = 130.0
				view.focus_on(Vector2(view.map_size.x * 0.5, view.map_size.y * 0.3))
				await get_tree().create_timer(2.0).timeout
				await _shot("6_fog_zoomed_out")
				get_tree().quit()

func _mouse_to(pos: Vector2) -> void:
	var mv := InputEventMouseMotion.new()
	mv.position = pos
	mv.global_position = pos
	Input.parse_input_event(mv)

## Economy UI: place a new tooth field with the real input path (B, move, click) and watch it rise.
func _build_demo() -> void:
	var fields: Array = view.own_fields()
	if fields.is_empty():
		return
	var base: Vector3 = view.ents[fields[0]].target
	view.focus_on(Vector2(base.x, base.z + 10.0))
	view.zoom = 40.0
	await get_tree().create_timer(1.0).timeout
	var sz := get_viewport().get_visible_rect().size
	var key := InputEventKey.new()
	key.keycode = KEY_B
	key.pressed = true
	Input.parse_input_event(key)
	await get_tree().create_timer(0.3).timeout
	_mouse_to(Vector2(sz.x * 0.62, sz.y * 0.42))
	await get_tree().create_timer(1.2).timeout
	print("build valid ", view.build_valid, " mode ", view.build_mode)
	await _shot("7_build_placing")
	_click(Vector2(sz.x * 0.62, sz.y * 0.42), MOUSE_BUTTON_LEFT)
	await get_tree().create_timer(4.0).timeout
	await _shot("8_field_rising")
	# also place somewhere too far: must be refused as invalid (red ghost)
	key.pressed = true
	Input.parse_input_event(key)
	await get_tree().create_timer(0.3).timeout
	view.zoom = 110.0
	await get_tree().create_timer(0.5).timeout
	_mouse_to(Vector2(sz.x * 0.95, sz.y * 0.15))
	await get_tree().create_timer(1.2).timeout
	print("far build valid ", view.build_valid)
	await _shot("9_build_too_far")
	view.cancel_build()
