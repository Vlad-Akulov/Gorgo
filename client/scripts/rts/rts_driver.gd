extends Node
## Scripted play for screenshots and smoke tests: `-- --view=rts --script-rts --shot-prefix=/tmp/rts`.
## `--script-live` runs the economy script against a REAL server (see _live below).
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
	if args.has("script-live"):
		set_process(false)
		_live.call_deferred()
	elif args.has("script-pop"):
		set_process(false)
		_pop_live.call_deferred()
	elif args.has("script-newbie"):
		set_process(false)
		_newbie.call_deferred()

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
				# at the population cap the hotkey must refuse with a toast
				for pressed in [true, false]:
					var kev := InputEventKey.new()
					kev.keycode = KEY_3
					kev.physical_keycode = KEY_3
					kev.pressed = pressed
					Input.parse_input_event(kev)
				await get_tree().create_timer(0.4).timeout
				print("pop ", view.me().get("pop"), "/", view.me().get("pop_cap"))
				await _shot("1b_pop_cap")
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


# ---- live mode: the same UI paths against a real server + bridge ------------------------------------
# Run with: -- --view=rts --faction=2 --script-live --shot-prefix=PATH --listen-port=N --bridge-port=M
# Touches /tmp/liveO/raid_go so an external hero script (a second, Spartan bridge) starts its raid.

func _until(cond: Callable, timeout: float) -> bool:
	var t := _now()
	while _now() - t < timeout:
		if cond.call():
			return true
		await get_tree().create_timer(0.25).timeout
	return false

func _toast_logger() -> void:
	var last := ""
	while true:
		await get_tree().create_timer(0.1).timeout
		var tx: String = view.hud.toast_label.text
		if view.hud._toast_time > 0 and tx != last:
			last = tx
			print("TOAST[%.0fs] %s" % [_now(), tx])
		elif view.hud._toast_time <= 0:
			last = ""

func _mines() -> Array:
	var out := []
	for id in view.ents:
		var e = view.ents[id]
		if e.group == "node":
			out.append({"id": id, "x": e.target.x, "z": e.target.z, "owner": e.get("own_owner", -1), "prog": e.get("arc_prog", -1)})
	out.sort_custom(func(a, b): return a.id < b.id)
	return out

func _screen_of(x: float, z: float) -> Vector2:
	return view.cam.unproject_position(Vector3(x, 0.5, z))

func _live() -> void:
	_toast_logger()
	view.net.event_received.connect(_on_live_event)
	DirAccess.make_dir_recursive_absolute("/tmp/liveO")
	if FileAccess.file_exists("/tmp/liveO/raid_go"):
		DirAccess.remove_absolute("/tmp/liveO/raid_go")
	if not await _until(func(): return view.own_fields().size() > 0 and not view.me().is_empty() and not _mines().is_empty(), 60.0):
		print("LIVE FAIL: no world from the server")
		get_tree().quit()
		return
	await get_tree().create_timer(1.0).timeout
	var me0: Dictionary = view.me()
	print("LIVE start: bronze ", me0.get("bronze"), " income ", me0.get("income"), " fields ", view.own_fields().size(), " mines ", _mines())
	await _shot("1_start")

	# 2. sow through the real buttons
	for k in [1, 1, 2]:
		_click(view.hud.sow_buttons[k].get_global_rect().get_center(), MOUSE_BUTTON_LEFT)
		await get_tree().create_timer(0.5).timeout
	print("LIVE queued after 3 clicks: ", view.active_field())
	await _shot("2_sown_queued")
	var got: bool = await _until(func(): return view._own_units().size() >= 3, 40.0)
	print("LIVE units out: ", view._own_units().size(), " ok=", got)

	# 3. box select + real right-click move
	var sz := get_viewport().get_visible_rect().size
	_mouse_to(Vector2(sz.x * 0.1, sz.y * 0.1))
	await get_tree().process_frame
	await get_tree().process_frame
	var hov = get_viewport().gui_get_hovered_control()
	print("LIVE control under the drag start: ", hov, " ", hov.get_global_rect() if hov else "none")
	_drag(Vector2(sz.x * 0.1, sz.y * 0.1), Vector2(sz.x * 0.9, sz.y * 0.85))
	await get_tree().process_frame
	await get_tree().process_frame
	print("LIVE selected ", view.selected.size(), " drag rect ", Rect2(Vector2(sz.x * 0.1, sz.y * 0.1), Vector2(sz.x * 0.8, sz.y * 0.75)))
	for id in view._own_units():
		print("   unit ", id, " screen ", view.cam.unproject_position(view.ents[id].node.position + Vector3(0, 0.8, 0)), " world ", view.ents[id].node.position)
	var before := {}
	for id in view.selected:
		before[id] = view.ents[id].target
	_click(Vector2(sz.x * 0.62, sz.y * 0.6), MOUSE_BUTTON_RIGHT)
	await get_tree().create_timer(6.0).timeout
	var moved := 0
	for id in before:
		if view.ents.has(id) and view.ents[id].target.distance_to(before[id]) > 3.0:
			moved += 1
	print("LIVE move: ", moved, " of ", before.size(), " units moved")
	await _shot("3_marching")

	# 4. start the Spartan raid, then build a field with B + click
	var f := FileAccess.open("/tmp/liveO/raid_go", FileAccess.WRITE)
	f.store_string("go")
	f.close()
	var fields: Array = view.own_fields()
	var base: Vector3 = view.ents[fields[0]].target
	view.focus_on(Vector2(base.x, base.z + 10.0))
	view.zoom = 40.0
	await get_tree().create_timer(1.0).timeout
	var key := InputEventKey.new()
	key.keycode = KEY_B
	key.pressed = true
	Input.parse_input_event(key)
	await get_tree().create_timer(0.3).timeout
	var spot := Vector2(sz.x * 0.62, sz.y * 0.42)
	_mouse_to(spot)
	await get_tree().create_timer(1.2).timeout
	print("LIVE build placing: valid=", view.build_valid, " bronze=", view.me().get("bronze"), " fields=", view.own_fields().size())
	await _shot("4_build_placing")
	_click(spot, MOUSE_BUTTON_LEFT)
	var built: bool = await _until(func(): return view.own_fields().size() >= 3, 12.0)
	await get_tree().create_timer(1.0).timeout
	print("LIVE build accepted by server: ", built, " fields=", view.own_fields().size(), " bronze=", view.me().get("bronze"))
	for id in view.own_fields():
		print("   field ", id, " building=", view.ents[id].get("building"), " progress=", view.ents[id].progress)
	await _shot("5_field_rising")

	# 5. a far build must be refused: client-side (red ghost) and by the server (toast)
	Input.parse_input_event(key)
	await get_tree().create_timer(0.3).timeout
	view.zoom = 110.0
	await get_tree().create_timer(0.5).timeout
	_mouse_to(Vector2(sz.x * 0.95, sz.y * 0.15))
	await get_tree().create_timer(1.2).timeout
	print("LIVE far build ghost valid=", view.build_valid)
	view.cancel_build()
	view._build_pending = true
	view.net.send_command({"t": "cmd", "type": "build", "x": 20.0, "y": 240.0})
	await _until(func(): return view.hud._toast_time > 0, 4.0)  # shoot while the toast is still up
	await _shot("6_far_build_refused")

	# 6. the new field finishes rising and can sow
	view.zoom = 40.0
	view.focus_on(Vector2(base.x, base.z + 10.0))
	var newest := 0
	for id in view.own_fields():
		if id != fields[0] and not fields.has(id):
			newest = id
	print("LIVE new field id ", newest)
	var done: bool = await _until(func(): return view.ents.has(newest) and not view.ents[newest].get("building", true), 20.0)
	print("LIVE new field finished rising: ", done)
	if view.ents.has(newest):
		_click(_screen_of(view.ents[newest].target.x, view.ents[newest].target.z), MOUSE_BUTTON_LEFT)
		await get_tree().create_timer(0.5).timeout
		print("LIVE selected field ", view.selected_field, " active ", view.active_field(), " runner button disabled=", view.hud.sow_buttons[1].disabled)
		_click(view.hud.sow_buttons[1].get_global_rect().get_center(), MOUSE_BUTTON_LEFT)
		await get_tree().create_timer(1.0).timeout
		print("LIVE sow from new field queued=", view.ents[newest].queued)
	await _shot("7_new_field_sowing")

	# 7. send the whole group at the nearest unowned mine to claim it
	var target := {}
	var bestd := 1e9
	for m in _mines():
		if m.owner == 0:
			var d: float = Vector2(m.x, m.z).distance_to(Vector2(base.x, base.z))
			if d < bestd:
				bestd = d
				target = m
	view.select_all_own()
	print("LIVE claim target ", target, " selected ", view.selected.size())
	if not target.is_empty():
		view.command("move", Vector2(target.x, target.z))
		view.focus_on(Vector2(target.x, target.z))
		view.zoom = 45.0
		var arc: bool = await _until(func(): return _mine_prog(target.id) > 0, 60.0)
		print("LIVE claim arc seen: ", arc, " mine ", _mine_state(target.id))
		await get_tree().create_timer(0.5).timeout
		await _shot("8_claiming_arc")
		var claimed: bool = await _until(func(): return _mine_owner(target.id) == 2, 30.0)
		print("LIVE mine claimed: ", claimed, " income now ", view.me().get("income"))
		await get_tree().create_timer(0.8).timeout
		await _shot("9_claimed")

	# 8. the hero strips one of ours
	print("LIVE waiting for a raid (strips so far ", strips, "); we own ", _owned_count(), " mines")
	var stripped: bool = await _until(func(): return strips > 0, 90.0)
	print("LIVE hero raid stripped a mine: ", stripped, " mines ", _mines(), " income ", view.me().get("income"))
	await get_tree().create_timer(0.8).timeout
	await _shot("10_raided")
	view.zoom = 130.0
	view.focus_on(Vector2(view.map_size.x * 0.5, view.map_size.y * 0.35))
	await get_tree().create_timer(2.0).timeout
	await _shot("11_overview")
	print("LIVE DONE")
	get_tree().quit()

var strips := 0
var claims := 0

func _on_live_event(ev) -> void:
	if ev is Dictionary and str(ev.get("type", "")) == "mine_changed":
		print("LIVE event mine_changed ", ev)
		if int(ev.get("b", 0)) == 2:
			claims += 1
		else:
			strips += 1

func _owned_count() -> int:
	var n := 0
	for m in _mines():
		if m.owner == 2:
			n += 1
	return n

func _mine_prog(id: int) -> int:
	return int(view.ents[id].get("arc_prog", -1)) if view.ents.has(id) else -1

func _mine_owner(id: int) -> int:
	return int(view.ents[id].get("own_owner", -1)) if view.ents.has(id) else -1

func _mine_state(id: int) -> String:
	return "owner=%d prog=%d" % [_mine_owner(id), _mine_prog(id)]


# ---- live population-cap check: sow with the real buttons until the server refuses ----------------
# Run with: -- --view=rts --faction=2 --script-pop --shot-prefix=PATH --listen-port=N --bridge-port=M
# against a server whose cap is small (a scratch build) or with plenty of Bronze.

func _pop_live() -> void:
	_toast_logger()
	if not await _until(func(): return view.own_fields().size() > 0 and not view.me().is_empty(), 60.0):
		print("POP FAIL: no world from the server")
		get_tree().quit()
		return
	await get_tree().create_timer(1.0).timeout
	var me0: Dictionary = view.me()
	print("POP start: pop ", me0.get("pop"), "/", me0.get("pop_cap"), " bronze ", me0.get("bronze"), " hud '", view.hud.pop_label.text, "'")
	await _shot("1_start")
	var results: Array = []
	view.net.command_result.connect(func(r): results.append(str(r.get("result", r))))
	var seen_disabled := false
	var tracked := 0
	var mismatches := 0
	for i in 80:
		var kind := 1
		_click(view.hud.sow_buttons[kind].get_global_rect().get_center(), MOUSE_BUTTON_LEFT)
		await get_tree().create_timer(0.6).timeout
		var me: Dictionary = view.me()
		var want := "Pop  %d/%d" % [int(me.get("pop", 0)), int(me.get("pop_cap", 0))]
		var ok: bool = view.hud.pop_label.text == want
		if not ok:
			mismatches += 1
		tracked += 1
		var dis: bool = int(me.get("pop_cap", 0)) > 0 and int(me.get("pop", 0)) >= int(me.get("pop_cap", 0)) and view.hud.sow_buttons[1].disabled
		print("POP click %d: server pop %s/%s hud '%s' (%s) runner button disabled=%s bronze=%s" % [i, me.get("pop"), me.get("pop_cap"), view.hud.pop_label.text, "match" if ok else "MISMATCH", dis, me.get("bronze")])
		if dis and not seen_disabled:
			seen_disabled = true
			await _shot("2_cap_reached")
		if seen_disabled:
			break
	# the hotkey still sends nothing and shows the toast at the cap; also force a raw sow to see the server refuse
	for pressed in [true, false]:
		var kev := InputEventKey.new()
		kev.keycode = KEY_1
		kev.physical_keycode = KEY_1
		kev.pressed = pressed
		Input.parse_input_event(kev)
	await get_tree().create_timer(0.4).timeout
	await _shot("3_hotkey_toast")
	var field: int = view.own_fields()[0]
	view.net.send_command({"t": "cmd", "type": "sow", "building": field, "kind": 1})
	await get_tree().create_timer(1.0).timeout
	print("POP raw sow results: ", results)
	await _shot("4_server_refusal")
	# units die or finish: the cap frees up again and the buttons come back
	var freed: bool = await _until(func(): return int(view.me().get("pop", 0)) < int(view.me().get("pop_cap", 0)) and not view.hud.sow_buttons[1].disabled, 90.0)
	print("POP buttons re-enabled after units died/finished: ", freed, " pop ", view.me().get("pop"), "/", view.me().get("pop_cap"))
	await _shot("5_after")
	print("POP SUMMARY clicks=%d mismatches=%d saw_disabled=%s refusal_seen=%s" % [tracked, mismatches, seen_disabled, results.has("population_cap")])
	get_tree().quit()


# Run with: -- --view=rts --faction=2 --script-newbie --shot-prefix=PATH --listen-port=N --bridge-port=M
# What a first-time player sees and can do, against a real server: no knowledge of the UI, just the
# first things anyone tries (look around, click the sow buttons, press the number keys).
func _newbie() -> void:
	_toast_logger()
	if not await _until(func(): return not view.me().is_empty(), 60.0):
		print("NEWBIE FAIL: no world from the server")
		get_tree().quit()
		return
	await get_tree().create_timer(2.0).timeout
	print("NEWBIE start: bronze ", view.me().get("bronze"), " fields ", view.own_fields().size(), " units ", view.ents.values().filter(func(e): return e.group == "unit").size(), " field panel visible ", view.hud.field_label.visible)
	await _shot("1_first_look")
	for kind in [1, 2, 3]:
		var b: Button = view.hud.sow_buttons[kind]
		print("NEWBIE button ", kind, " disabled=", b.disabled, " tooltip='", b.tooltip_text, "'")
	_click(view.hud.sow_buttons[1].get_global_rect().get_center(), MOUSE_BUTTON_LEFT)
	await get_tree().create_timer(1.5).timeout
	await _shot("2_clicked_runner")
	_click(view.hud.sow_buttons[3].get_global_rect().get_center(), MOUSE_BUTTON_LEFT)
	await get_tree().create_timer(1.5).timeout
	await _shot("3_clicked_brute")
	get_tree().quit()
