extends SceneTree
## Presses every key and clicks every button of one seat against a live server, and checks each does what its label
## and the help page say. Run all seats with tools/test_controls.sh.
##   godot --path client --rendering-driver opengl3 -s res://tests/e2e_controls.gd -- <seat>
## Orders are read from Net.command_sent. So that no button is greyed for want of money, each world update is made
## rich after the view has taken it (the server still refuses what cannot really be paid; only the client is tested).
##
## Last, every key the seat is shown (help page, hint line, tile corners, click panels) must have been pressed by a
## check that saw it work. A new key on screen fails here until a check above presses it and looks at what it did.

const IconText := preload("res://scripts/icon_text.gd")
const SEATS := {"sparta": 1, "thebes": 2, "merchants": 5, "spectate": 6, "athens": 8, "argo": 3}

var net: Node
var view: Node
var seat := ""
var sent: Array = []
var failed: Array = []
var checks := 0
var hook := Callable()
var _tried: Array = []  # keys pressed since the last check
var _proven := {}  # key -> a check passed after it was pressed

const NAMED_KEYS := {"Space": KEY_SPACE, "Tab": KEY_TAB, "Enter": KEY_ENTER, "Esc": KEY_ESCAPE, "Shift": KEY_SHIFT, "Delete": KEY_DELETE,
	"Alt": KEY_ALT, "Ctrl": KEY_CTRL, "F8": KEY_F8, "F9": KEY_F9, "F10": KEY_F10, "`": KEY_QUOTELEFT, "\\": KEY_BACKSLASH, ".": KEY_PERIOD}
const HELP_TABLES := {"sparta": "SPARTA", "thebes": "THEBES", "athens": "ATHENS", "merchants": "MERCHANTS", "spectate": "SPECTATOR", "argo": "ARGO"}

const Models := preload("res://scripts/models.gd")


func _initialize() -> void:
	_run.call_deferred()


func _run() -> void:
	var args := OS.get_cmdline_user_args()
	seat = args[0] if args.size() > 0 else "thebes"
	root.size = Vector2i(1280, 720)
	net = root.get_node("Net")
	net.set_meta("args", {"nointro": true})
	net.set_meta("pocket_real", seat == "argo")
	net.set_meta("argo", seat == "argo")
	net.command_sent.connect(func(m: Dictionary) -> void: sent.append(m))
	net.start_real(SEATS[seat])
	var scene := "res://scenes/fps/fps_view.tscn" if seat == "sparta" else ("res://scenes/pocket/pocket_view.tscn" if seat == "argo" else "res://scenes/rts/rts_view.tscn")
	view = load(scene).instantiate()
	root.add_child(view)
	net.world_updated.connect(func() -> void:
		if hook.is_valid():
			hook.call())
	if not await until(_ready_to_test, 30.0):
		print("FAIL %s: the seat never came up" % seat)
		quit(1)
		return
	await frames(10)
	await call("_test_" + seat)
	if seat in ["thebes", "athens"]:
		view.select_all_own()
		quiet(KEY_DELETE, "Delete asks before removing units")
		press(KEY_DELETE, {"type": "disband"}, "Delete again removes the selection")
	await _every_seat()
	if view.get("side_panel") != null:  # every side panel answers what the view asks of it (a missing one is a SCRIPT ERROR)
		net.command_result.emit({"t": "cmd_result", "result": "not_allowed"})
		net.new_match.emit()
		await frames(10)
	for f in failed:
		print("FAIL %s: %s" % [seat, f])
	print("%s: %d checks, %d failed" % [seat, checks, failed.size()])
	quit(0 if failed.is_empty() else 1)


func _ready_to_test() -> bool:
	match seat:
		"argo":
			return not view._snap()["units"].is_empty()
		"sparta":
			return not net.my_hero().is_empty() and view._have_view
		"thebes", "athens":
			return view._focused_once
		"spectate":
			return net.world.has("match") and view.side_panel != null
		_:
			return net.world.has("me") and view.side_panel != null


# ---- helpers ------------------------------------------------------------------------------------

func frames(n: int) -> void:
	for i in n:
		await process_frame


func until(cond: Callable, secs: float) -> bool:
	var t0 := Time.get_ticks_msec()
	while not cond.call():
		if Time.get_ticks_msec() - t0 > secs * 1000.0:
			return false
		await process_frame
	return true


func expect(what: String, ok: bool) -> void:
	checks += 1
	if ok:
		for k in _tried:
			_proven[k] = true
	_tried.clear()
	if not ok:
		failed.append(what + ("   sent: %s" % str(sent) if not sent.is_empty() else ""))


func key(code: int, shift := false) -> void:
	_tried.append(code)
	if shift:
		_tried.append(KEY_SHIFT)
	for down in [true, false]:
		var e := InputEventKey.new()
		e.keycode = code
		e.physical_keycode = code
		e.pressed = down
		e.shift_pressed = shift
		root.push_input(e, true)


## A key the game reads by polling (Input.is_key_pressed) rather than from the event.
func hold(code: int, down: bool) -> void:
	if down:
		_tried.append(code)
	var e := InputEventKey.new()
	e.keycode = code
	e.physical_keycode = code
	e.pressed = down
	e.ctrl_pressed = code != KEY_CTRL and Input.is_key_pressed(KEY_CTRL)  # as a real keyboard says it
	Input.parse_input_event(e)
	Input.flush_buffered_events()


func mouse(pos: Vector2, button := MOUSE_BUTTON_LEFT, double := false, shift := false) -> void:
	if shift:
		_tried.append(KEY_SHIFT)
	var move := InputEventMouseMotion.new()
	move.position = pos
	move.global_position = pos
	root.push_input(move, true)
	for down in [true, false]:
		var e := InputEventMouseButton.new()
		e.button_index = button
		e.position = pos
		e.global_position = pos
		e.pressed = down
		e.double_click = double and down
		e.shift_pressed = shift
		root.push_input(e, true)


## A real click in the middle of a button: it fails if the button is hidden, greyed or under something else.
func click(b: Button, what: String) -> void:
	sent.clear()
	if b == null or not b.is_visible_in_tree() or b.disabled:
		expect("%s: button %s" % [what, "missing" if b == null else ("greyed (%s)" % b.tooltip_text if b.disabled else "hidden")], false)
		return
	mouse(b.get_global_rect().get_center())


func button(under: Node, starts: String) -> Button:
	for b in under.find_children("*", "Button", true, false):
		if (b as Button).text.strip_edges().begins_with(starts):
			return b
	return null


func sent_cmd(want: Dictionary) -> bool:
	for m in sent:
		var all := true
		for k in want:
			var got: Variant = m.get(k)
			if typeof(want[k]) in [TYPE_INT, TYPE_FLOAT]:
				all = all and got != null and is_equal_approx(float(got), float(want[k]))
			else:
				all = all and str(got) == str(want[k])
		if all:
			return true
	return false


func press(code: int, want: Dictionary, what: String, shift := false) -> void:
	sent.clear()
	key(code, shift)
	expect(what, sent_cmd(want))


func quiet(code: int, what: String) -> void:
	sent.clear()
	key(code)
	_tried.clear()  # doing nothing proves nothing about a key
	expect(what, sent.is_empty())


func toast() -> String:
	return view.hud.toast_label.text


func help_toggles(help: Node) -> void:
	key(KEY_ESCAPE)
	await frames(2)
	expect("Esc opens help", help.is_open())
	key(KEY_ESCAPE)
	await frames(2)
	expect("Esc closes help", not help.is_open())


## Enter takes a pact and \ passes it, and neither key does anything else while the offer stands.
func deals() -> void:
	var before := hook
	hook = func() -> void:
		if before.is_valid():
			before.call()
		var rows: Array = net.world.get("objectives", [])
		var terms := (1 << 5) | (5 << 10) | (10 << 20)  # a whole pact: 5 kills for 10%% more damage (deal_popup.terms)
		rows.append([99999, 9, net.me_player, terms / 100.0, 80, 0, 0])
		net.world["objectives"] = rows
	await frames(20)
	if seat == "sparta":  # (he reads a pact's words by holding Alt)
		var card: Node = view.get_children().filter(func(c: Node) -> bool: return "_words" in c)[0]
		expect("the pact's words are hidden until asked", not card._words.visible)
		hold(KEY_ALT, true)
		await frames(3)
		expect("Alt shows the pact's words", card._words.visible)
		hold(KEY_ALT, false)
		await frames(3)
	for pair in [[KEY_ENTER, 200, "Enter takes a pact"], [KEY_BACKSLASH, 201, "\\ passes a pact"]]:
		sent.clear()
		hold(pair[0], true)
		await frames(3)
		hold(pair[0], false)
		await frames(3)
		expect(pair[2], sent_cmd({"type": "power", "id": pair[1]}))
		expect(pair[2] + " and nothing else", sent.size() == 1 and not (seat != "sparta" and view.build_mode))
		if seat != "sparta":
			view.cancel_build()
	hook = before


## Arrows pan and a click on the minimap jumps, on every seat that looks down on the map.
func camera() -> void:
	view.focus_on(view.map_size * 0.5)
	await frames(3)
	var from: Vector3 = view.focus
	for pan in [[KEY_RIGHT, Vector3.RIGHT], [KEY_LEFT, Vector3.LEFT], [KEY_DOWN, Vector3.BACK], [KEY_UP, Vector3.FORWARD],
			[KEY_D, Vector3.RIGHT], [KEY_A, Vector3.LEFT], [KEY_S, Vector3.BACK], [KEY_W, Vector3.FORWARD]]:
		var ctrl: bool = pan[0] in [KEY_W, KEY_A, KEY_S, KEY_D]
		from = view.focus
		sent.clear()
		if ctrl:
			hold(KEY_CTRL, true)
		hold(pan[0], true)
		await frames(8)
		hold(pan[0], false)
		if ctrl:
			hold(KEY_CTRL, false)
		expect("%s%s pans and orders nothing" % ["Ctrl+" if ctrl else "", OS.get_keycode_string(pan[0])], (view.focus - from).dot(pan[1]) > 0.0 and sent.is_empty())
	var mm: Control = view.hud.minimap
	from = view.focus
	mouse(mm.get_global_rect().position + mm.size * Vector2(0.2, 0.8))
	expect("Minimap click jumps", view.focus.distance_to(from) > 30.0)


# ---- the strategy seats ---------------------------------------------------------------------------

func _own(kind := 0) -> Array:
	return view._own_units().filter(func(id): return kind == 0 or int(view.ents[id].kind) == kind)


func _screen(id: int) -> Vector2:
	return view.cam.unproject_position(view.ents[id].node.position + Vector3(0, 0.6, 0))


func _rich() -> void:
	var me: Dictionary = view._world.get("me", {})
	for k in ["bronze", "wood", "arms", "grain", "adamant"]:
		me[k] = 99
	me["bronze"] = 999
	me["conduct_broken"] = 0
	me["pop"] = 1
	me["pop_cap"] = 30


func _common_rts() -> void:
	var units := _own()
	sent.clear()
	key(KEY_F)
	if seat == "thebes":
		expect("F selects all your units", view.selected.size() == units.size() and not units.is_empty())
	view.select_all_own()
	press(KEY_S, {"type": "stop"}, "S stops the selection")
	sent.clear()
	mouse(Vector2(640, 260), MOUSE_BUTTON_RIGHT)
	expect("Right click moves", sent_cmd({"type": "move"}))
	sent.clear()
	mouse(Vector2(640, 260), MOUSE_BUTTON_RIGHT, false, true)
	expect("Shift + right click queues the move", sent.any(func(m): return m.get("type", "") == "move" and m.get("then", 0) == 1))
	key(KEY_A)
	expect("A arms attack-move", view.attack_armed)
	sent.clear()
	mouse(Vector2(640, 260))
	expect("A then click attack-moves", sent_cmd({"type": "attack_move"}))
	await _soldier_orders()
	view.selected.clear()
	var u: int = units[0]
	view.focus_on(Vector2(view.ents[u].node.position.x, view.ents[u].node.position.z))
	await frames(3)
	mouse(_screen(u))
	expect("Click selects a unit", view.selected.has(u))
	mouse(_screen(u), MOUSE_BUTTON_LEFT, true)
	expect("Double-click selects that kind", view.selected.size() >= 1 and view.selected.keys().all(func(i): return view.ents[i].kind == view.ents[u].kind))
	view.raid_ms = Time.get_ticks_msec()
	view.raid_at = Vector2(200, 200)
	key(KEY_SPACE)
	expect("Space looks at the raid", view.focus.distance_to(Vector3(200, view.focus.y, 200)) < 30.0)
	var z: float = view.zoom
	mouse(Vector2(640, 260), MOUSE_BUTTON_WHEEL_UP)
	expect("Wheel zooms", view.zoom < z)
	view.selected.clear()
	view.selected_field = 0
	await camera()
	await help_toggles(view.help_overlay)


## E and D, and the buttons beside them: only soldiers take these, and the panel says what each is doing.
func _soldier_orders() -> void:
	view.select_all_own()
	await frames(3)
	var stand_in := 0  # no soldiers yet: a Worker is dressed as one, to see what the keys send
	if view.picked_fighters().is_empty():
		if _own(4).is_empty():
			return  # (the merchants, say, before hiring)
		stand_in = _own(4)[0]
		view.ents[stand_in].kind = 9
		await frames(3)
	press(KEY_E, {"type": "hold"}, "E holds position")
	key(KEY_D)
	expect("D arms Defend", view.defend_armed)
	sent.clear()
	mouse(Vector2(640, 260))
	expect("D then click defends the spot", sent_cmd({"type": "defend"}))
	click(view.hud.order_buttons["hold"], "Hold button")
	expect("Hold button holds", sent_cmd({"type": "hold"}))
	if stand_in != 0:
		view.ents[stand_in].kind = 4
		return  # (the server knows it for a Worker and will not have it)
	var held := await until(func() -> bool: return view.picked_fighters().all(func(i): return int(view.ents[i].get("posture", 0)) == 1), 5.0)
	await frames(8)
	expect("the panel says they are holding", held and "holding" in view.hud.order_label.text)
	sent.clear()
	click(view.hud.order_buttons["stop"], "Stop button")
	expect("Stop button stops", sent_cmd({"type": "stop"}))


func _build_keys(keys: Array) -> void:
	for pair in keys:
		view.cancel_build()
		key(pair[0])
		expect("%s places a %s" % [OS.get_keycode_string(pair[0]), view.building_name(pair[1])], view.build_mode and view.build_kind == pair[1])
		key(KEY_ESCAPE)
		expect("Esc cancels placing", not view.build_mode)


func _builder_menu() -> void:
	var workers := _own(4)
	if workers.is_empty():
		expect("a Worker to click", false)
		return
	view.selected.clear()
	view.selected[workers[0]] = true
	await frames(5)
	click(view.hud.get_node("BuildMenu").buttons[2], "builder menu")
	expect("Builder menu button places a building", view.build_mode and view.build_kind == 2)
	view.build_valid = true
	sent.clear()
	view.confirm_build(true)
	expect("Shift placing queues the builder and keeps placing", view.build_mode and sent.any(func(m): return m.get("type", "") == "move" and m.get("then", 0) == 1))
	view.cancel_build()
	view.selected.clear()


## Every row of a Worker's build menu: the click places it, and so does the key in its corner.
func _build_menu_rows() -> void:
	var workers := _own(4)
	if workers.is_empty():
		expect("a Worker to click", false)
		return
	view.selected.clear()
	view.selected[workers[0]] = true
	await frames(5)
	var menu: Node = view.hud.get_node("BuildMenu")
	for b: Button in menu.buttons.values():
		if not b.is_visible_in_tree():
			continue
		var label: String = b.key_text()
		view.cancel_build()
		view.selected[workers[0]] = true
		b.pressed.emit()
		var kind: int = view.build_kind
		expect("build menu row %s places something" % label, view.build_mode)
		view.cancel_build()
		key(OS.find_keycode_from_string(label))
		expect("key %s places what its row places" % label, view.build_mode and view.build_kind == kind)
	view.cancel_build()
	view.selected.clear()


## A building picked and a right click on the ground: its new units gather there.
func _rally() -> void:
	view.selected.clear()
	for id in view.ents:
		var e = view.ents[id]
		if e.group == "field" and e.own and int(e.kind) == 2:
			view.selected_field = id
			view.focus_on(Vector2(e.node.position.x, e.node.position.z))
	await frames(3)
	sent.clear()
	mouse(Vector2(820, 220), MOUSE_BUTTON_RIGHT)
	expect("Right click with a building picked sets its rally point", sent_cmd({"type": "rally", "building": view.selected_field}))
	view.selected_field = 0


## With a Worker picked, a right click on a job (the model, not just the ground at its foot) orders it there.
func _task_worker(group: String, kind: int, label: String) -> void:
	var workers := _own(4)
	var site := 0
	for id in view.ents:
		var e = view.ents[id]
		if e.group == group and (kind < 0 or (e.own and int(e.kind) == kind)):
			site = id
			break
	if workers.is_empty() or site == 0:
		expect("a Worker and a %s" % label, false)
		return
	var at: Vector3 = view.ents[site].node.position
	view.focus_on(Vector2(at.x, at.z))
	await frames(3)
	view.selected.clear()
	view.selected[workers[0]] = true
	sent.clear()
	mouse(view.cam.unproject_position(at + Vector3(0, 1.5, 0)), MOUSE_BUTTON_RIGHT)
	expect("Right click on the %s sends the Worker to it" % label, sent.any(func(m): return m.get("type", "") == "move" and Vector2(float(m.x), float(m.y)).distance_to(Vector2(at.x, at.z)) < 0.1))
	view.selected.clear()


## With a Trader picked, a right click on the port is its route, and Shift on a post sets the other end.
func _task_trader() -> void:
	var traders := _own(7)
	if traders.is_empty():
		view.net.send_command({"t": "cmd", "type": "sow", "building": view.field_for(7).get("id", 0), "kind": 7})
		for i in 600:
			await frames(1)
			traders = _own(7)
			if not traders.is_empty():
				break
	var port: Dictionary = view._world.get("port", {})
	if traders.is_empty() or port.is_empty():
		expect("a Trader and the port", false)
		return
	var at := Vector2(float(port.x), float(port.y))
	view.focus_on(at)
	await frames(3)
	view.selected.clear()
	view.selected[traders[0]] = true
	sent.clear()
	mouse(view.cam.unproject_position(Vector3(at.x, view._gy(at.x, at.y) + 1.0, at.y)), MOUSE_BUTTON_RIGHT)
	expect("Right click on the port sends the Trader to it", sent.any(func(m): return m.get("type", "") == "move" and not m.has("then") and Vector2(float(m.x), float(m.y)).distance_to(at) < 0.1))
	view.selected.clear()


## "." picks an idle Worker or Trader, and the button beside the selection says how many there are.
func _idle_key() -> void:
	await frames(3)
	var idle: Array = view.idle_hands()
	if idle.is_empty():
		expect("someone idle", false)
		return
	view.selected.clear()
	key(KEY_PERIOD)
	expect(". selects an idle one", view.selected.size() == 1 and idle.has(view.selected.keys()[0]))
	await frames(3)
	expect("The Idle button counts them", view.hud.idle_button.visible and view.hud.idle_button.text.begins_with("Idle: %d" % idle.size()))
	view.selected.clear()


## A right click on the minimap orders the selection to that spot, and a job near the click is taken as meant.
func _map_order() -> void:
	var workers := _own(4)
	var site: Node3D = null
	for id in view.ents:
		var en = view.ents[id]
		if en.group == ("sawmill" if view.athens else "node") and (not view.athens or (en.own and int(en.kind) == 7)):
			site = en.node
			break
	var mm: Control = view.hud.minimap
	if workers.is_empty() or site == null or mm == null:
		expect("a Worker, a job and the minimap", false)
		return
	view.selected.clear()
	view.selected[workers[0]] = true
	sent.clear()
	var at := Vector2(site.position.x, site.position.z)
	mouse(mm.global_position + mm._to_px(at) + Vector2(2, 0), MOUSE_BUTTON_RIGHT)
	expect("Right click by a job on the minimap sends the Worker to it", sent.any(func(m): return m.get("type", "") == "move" and Vector2(float(m.x), float(m.y)).distance_to(at) < 0.1))
	view.selected.clear()


## Clicking a thing opens its trade choices beside it; each row sends what its key sends.
## A picked Trader has the route panel: its grain switch, and rows that set a route.
func _route_panel(key: String, act: int) -> void:
	var traders := _own(7)
	if traders.is_empty():  # (raised first thing, while the opening purse still covers one)
		view.net.send_command({"t": "cmd", "type": "sow", "building": view.field_for(7).get("id", 0), "kind": 7})
		for i in 1800:
			await frames(1)
			traders = _own(7)
			if not traders.is_empty():
				break
	if traders.is_empty():
		expect("a Trader for the route panel", false)
		return
	view.selected.clear()
	view.inspected = {}
	view.selected[traders[0]] = true
	await frames(3)
	var panel: Control = view.hud.get_node("RoutePanel")
	expect("a picked Trader shows the route panel", panel.visible)
	sent.clear()
	click(panel._switch, "trader switch '%s'" % key)
	expect("the route panel's '%s' sends its order" % key, sent_cmd({"type": "trade", "act": act}) or sent_cmd({"type": "trade", "act": act - 1}))  # (whichever way it is not set now)
	await frames(20)
	click(panel._switch, "switch back")  # leave it as it was
	await frames(20)
	# The match is live: the Trader may have died meanwhile, taking the panel with it. Pick another, or a stand-in.
	if not panel.visible:
		traders = _own(7)
		if traders.is_empty():
			view._ensure(999998, "unit", 7, "spartan_krypteia_scout", Color.GREEN, true)
			traders = [999998]
		view.selected.clear()
		view.selected[traders[0]] = true
		panel._process(0.0)
	sent.clear()
	click(_route(panel), "trade post route row")
	expect("a route row sends both ends", sent.size() == 2 and sent_cmd({"type": "move"}) and sent[1].get("then", 0) == 1)


## One of Corinth's blades, clicked: the panel offers to pay them over. (Stood up by hand: a match may not have one in sight.)
func _blade_menu() -> void:
	var menu: Node = view.hud.get_node("ContextMenu")
	view._ensure(999999, "unit", 11, "spartan_krypteia_scout", Color.GREEN, false)
	view.inspected = {"what": "blade", "id": 999999}
	var page: Dictionary = menu._page("blade")
	expect("a Merchant blade has its panel", page.get("title", "") == "Corinth's cutthroat")
	sent.clear()
	if page.has("rows"):
		page.rows[0].call.call()
	expect("paying them over sends the offer", sent_cmd({"type": "trade", "act": 35, "a": 999999}))
	view.inspected = {}
	view.ents[999999].node.queue_free()
	view.ents.erase(999999)
	# A blade paid over is the same unit with a new owner: the view must hand it to its new side.
	var mine := _own()
	if mine.is_empty():
		return
	var world: Dictionary = view._world.duplicate(true)
	for row in world.units:
		if int(row[0]) == mine[0]:
			row[8] = Models.MERCHANT_PLAYER
	view._on_world(world)
	expect("a unit that changes side stops being ours", not view.ents[mine[0]].own)


func _click_menus(rows: Array) -> void:
	var menu: Node = view.hud.get_node("ContextMenu")
	var home := 0
	for id in view.ents:
		var e = view.ents[id]
		if e.group == "field" and e.own and int(e.kind) == 2:
			home = id
	view.focus_on(Vector2(view.ents[home].node.position.x, view.ents[home].node.position.z))
	await frames(3)
	view.selected.clear()
	mouse(view.cam.unproject_position(view.ents[home].node.position))
	await frames(3)
	expect("Clicking the %s opens its choices" % view.building_name(2), menu.visible and _symbol(menu, "I") != null)
	click(_symbol(menu, "I"), "hire row")
	expect("The hire row hires", sent_cmd({"type": "trade", "act": 33}))
	var port: Dictionary = view._world.get("port", {})
	view.focus_on(Vector2(float(port.get("x", 0)), float(port.get("y", 0))))
	await frames(3)
	var at := Vector3(float(port.get("x", 0)), 0, float(port.get("y", 0)))
	mouse(view.cam.unproject_position(at))
	await frames(3)
	expect("Clicking the port opens its choices", menu.visible and view.inspected.get("what", "") == "port")
	for row in rows:  # [the thing, how its row starts, the command]
		view.inspected = {"what": row[0], "at": view.focus, "units": []}
		await frames(3)
		click(_symbol(menu, str(row[1]).split("  ")[0]), "%s: %s" % row.slice(0, 2))
		# (a switch sends whichever way it is not set now)
		var want: Dictionary = row[2]
		if want.is_empty():  # a row that opens the relations panel
			expect("%s row '%s' opens Relations" % row.slice(0, 2), view.relations.is_open())
			view.relations.close()
			continue
		var back := want.duplicate()
		if back.get("act", 0) in [24, 28]:
			back["act"] -= 1
		expect("%s row '%s' sends its order" % row.slice(0, 2), sent_cmd(want) or sent_cmd(back))
	key(KEY_ESCAPE)
	await frames(3)
	expect("Esc closes the choices", not menu.visible)


## A sow key or button either sends the order or says which building is missing.
func _sow(code: int, kind: int, what: String) -> void:
	sent.clear()
	view.hud.toast_label.text = ""
	key(code)
	var home: String = view.building_name(view.raised_at(kind))
	expect(what, sent_cmd({"type": "sow", "kind": kind}) or (view.field_for(kind).is_empty() and toast().contains(home)) or (kind == 9 and toast().contains("needs an Arm")))


func _test_thebes() -> void:
	await _route_panel("J  ", 24)
	hook = _rich
	await frames(20)
	await _common_rts()
	_build_keys([[KEY_B, 2], [KEY_V, 4], [KEY_N, 5], [KEY_M, 6], [KEY_K, 9], [KEY_U, 3], [KEY_Y, 11], [KEY_L, 12], [KEY_W, 13]])
	await _build_menu_rows()
	await _rally()
	await _map_order()
	await _idle_key()
	await _task_worker("node", -1, "mine")
	await _builder_menu()
	for s in [[KEY_1, 1, "1 sows a Runner"], [KEY_2, 2, "2 raises a Shieldwall"], [KEY_3, 3, "3 raises a Brute"], [KEY_4, 4, "4 sows a Worker"],
			[KEY_5, 5, "5 raises a Slinger"], [KEY_6, 6, "6 raises a Drummer"], [KEY_7, 7, "7 sows a Trader"]]:
		_sow(s[0], s[1], s[2])
	_own_troops([[2, "1 4 7"], [5, "2 5"], [6, "3 6 10"]])
	view.inspected = {}
	quiet(KEY_Z, "Z without the Library picked orders nothing")
	for d in [[KEY_Z, 1], [KEY_X, 2], [KEY_C, 3], [KEY_T, 4], [KEY_R, 5]]:
		view.inspected = {"what": "library", "at": view.focus}
		press(d[0], {"type": "trade", "act": d[1]}, "%s takes doctrine %d" % [OS.get_keycode_string(d[0]), d[1]])
	view.inspected = {}
	quiet(KEY_Q, "Q without the forge picked asks for nothing")
	view.inspected = {"what": "forge", "at": view.focus}
	press(KEY_Q, {"type": "trade", "act": 36}, "Q asks Corinth for the sacred fire")
	await _relations(view.relations, 8)
	press(KEY_J, {"type": "trade", "act": 24}, "J brings the Grain home")
	press(KEY_O, {"type": "trade", "act": 31}, "O signs the pact")
	press(KEY_I, {"type": "trade", "act": 33}, "I hires a guard")
	_blade_menu()
	press(KEY_P, {"type": "trade", "act": 34}, "P makes an offering")
	await _click_menus([["their_farm", "J  ", {"type": "trade", "act": 24}], ["their_workshop", "H  ", {"type": "move"}],
			["exchange", "G  ", {"type": "move"}], ["spartan", "`  Relations", {}]])
	await _timber_sales()
	view.selected.clear()
	quiet(KEY_G, "G with nothing selected only says so")
	view.select_all_own()
	press(KEY_G, {"type": "move"}, "G sends the selection to the shop")
	sent.clear()
	view.hud.toast_label.text = ""
	key(KEY_H)
	expect("H sends to Athens' workshop or says there is none", sent_cmd({"type": "move"}) or toast().contains("workshop"))
	# Escort: any city's Trader on the map will do (Athens start with one, and the cities share sight).
	var cart := 0
	for id in view.ents:
		if view.ents[id].group == "unit" and int(view.ents[id].kind) == 7:
			cart = id
	view.select_all_own()
	# The match is live: the Traders or every Theban fighter may be dead by now, so stand-ins take their place.
	if cart == 0:
		cart = 999997
		view.ents[cart] = {"group": "unit", "kind": 7, "own": false}
	if not view.selected.keys().any(func(u: int) -> bool: return view.ents.has(u) and not int(view.ents[u].kind) in [4, 7]):
		view.ents[999996] = {"group": "unit", "kind": 1, "own": true}
		view.selected[999996] = true
	sent.clear()
	expect("fighters can escort a Trader", view.escort(cart) and sent_cmd({"type": "escort", "id": cart}))
	view.ents.erase(999997)
	view.ents.erase(999996)
	view.selected.clear()
	# the buttons
	var hud: Node = view.hud
	view.selected_field = 0
	await frames(3)
	expect("No troop icons until a building is picked", not hud.sow_buttons[1].is_visible_in_tree())
	var field := 0
	for id in view.ents:
		var e = view.ents[id]
		if e.group == "field" and e.own and int(e.kind) == 2:
			field = id
	await _troop_icons(field, [[1, "Runner"], [4, "Worker"], [7, "Trader"]], "sows")
	view.selected_field = 0
	await frames(10)
	expect("No doctrine icons outside the Library", not hud.doctrine_buttons[1].is_visible_in_tree())
	view.select_all_own()
	await frames(3)
	click(_symbol(hud, "G"), "G Shop")
	expect("G Shop button moves the selection", sent_cmd({"type": "move"}))
	click(_symbol(hud, "H"), "H Buy Arms")
	# the Exchange row shows once a unit stands at it
	var first: int = _own()[0]
	hook = func() -> void:
		_rich()
		if view.ents.has(first):
			var sp: Vector2 = view.shop_pos()
			view.ents[first].target = Vector3(sp.x, 0, sp.y)
		var shop: Dictionary = view._world.get("shop", {})
		shop["season"] = 4
		shop["open"] = true
	await frames(20)
	for id in [13, 14]:
		click(hud.shop_buttons[id], "shop item %d" % id)
		expect("Exchange button buys item %d" % id, sent_cmd({"type": "buy", "item": id}))
	hook = _rich
	await deals()


## A Theban Sawmill has a switch for each side that could buy the timber.
func _timber_sales() -> void:
	var menu: Node = view.hud.get_node("ContextMenu")
	var mill := 0
	for id in view.ents:
		var e = view.ents[id]
		if e.group == "sawmill" and e.own and int(e.kind) == 4:
			mill = id
	view.focus_on(Vector2(view.ents[mill].node.position.x, view.ents[mill].node.position.z))
	view.selected.clear()
	await frames(3)
	mouse(view.cam.unproject_position(view.ents[mill].node.position))
	await frames(10)
	var rows: Array = menu._page("sawmill").rows
	for i in [[0, 39, "Athens"], [1, 41, "Corinth"]]:
		expect("the Sawmill has a switch for %s" % i[2], rows.size() > i[0] and str(rows[i[0]].title).contains(i[2]))
		click(menu._buttons[i[0]], "Sell timber to %s" % i[2])
		expect("the %s switch refuses them" % i[2], sent_cmd({"type": "trade", "act": i[1]}))
	await frames(30)
	root.get_texture().get_image().save_png("/tmp/sawmill.png")
	view.inspected = {}


func _test_athens() -> void:
	hook = _rich
	await frames(20)
	view.select_all_own()
	await _common_rts()
	_build_keys([[KEY_B, 2], [KEY_V, 7], [KEY_N, 8], [KEY_K, 9], [KEY_M, 10], [KEY_L, 12], [KEY_W, 13]])
	await _build_menu_rows()
	await _rally()
	await _map_order()
	await _idle_key()
	await _task_worker("sawmill", 7, "Farm")
	await _task_trader()
	await _builder_menu()
	for s in [[KEY_1, 4, "1 raises a Worker"], [KEY_2, 7, "2 raises a Trader"], [KEY_3, 5, "3 raises a Slinger"],
			[KEY_4, 9, "4 raises a Pikeman"], [KEY_5, 3, "5 raises a Champion"], [KEY_6, 12, "6 raises a Priest"]]:
		_sow(s[0], s[1], s[2])
	_own_troops([[2, "4 5 7 12"], [8, "3 9"]])
	for code in [KEY_T, KEY_R, KEY_H]:
		view.cancel_build()
		quiet(code, "%s orders nothing for Athens" % OS.get_keycode_string(code))
		expect("%s places nothing for Athens" % OS.get_keycode_string(code), not view.build_mode)
	for spec in [[KEY_Z, 11, "Z sells Arms at the fair price"], [KEY_X, 12, "X charges Thebes dear"]]:
		view.inspected = {"what": "workshop", "at": view.focus}
		press(spec[0], {"type": "trade", "act": spec[1]}, spec[2])
	view.inspected = {}
	for spec in [[KEY_Z, 6], [KEY_X, 7], [KEY_C, 8]]:
		view.inspected = {"what": "library", "at": view.focus}
		press(spec[0], {"type": "trade", "act": spec[1]}, "%s takes a stratagem" % OS.get_keycode_string(spec[0]))
	view.inspected = {}
	quiet(KEY_C, "C without the Library picked orders nothing")
	press(KEY_Y, {"type": "trade", "act": 28}, "Y sends the Grain to market")
	press(KEY_O, {"type": "trade", "act": 31}, "O signs the pact")
	press(KEY_I, {"type": "trade", "act": 33}, "I hires a guard")
	_blade_menu()
	press(KEY_P, {"type": "trade", "act": 34}, "P makes an offering")
	await _relations(view.relations, 2)
	await _route_panel("Y  ", 28)
	await _click_menus([["farm", "Y  ", {"type": "trade", "act": 28}],
			["workshop", "Z  ", {"type": "trade", "act": 11}], ["workshop", "X  ", {"type": "trade", "act": 12}],
			["library", "Z  ", {"type": "trade", "act": 6}], ["library", "X  ", {"type": "trade", "act": 7}],
			["spartan", "`  Relations", {}]])
	await deals()
	var agora := 0
	for id in view.ents:
		var e = view.ents[id]
		if e.group == "field" and e.own and int(e.kind) == 2:
			agora = id
	await _troop_icons(agora, [[4, "Worker"], [7, "Trader"], [5, "Slinger"], [12, "Priest"]], "raises")


## The first route row out of a trade post.
func _route(panel: Node) -> Button:
	for i in panel._rows.size():
		if str(panel._rows[i].title).begins_with("%s Trade post → " % IconText.icon("post")):
			return panel._buttons[i]
	return null


## The button under this node with this key in its corner.
func _symbol(hud: Node, key_name: String) -> Button:
	for b in hud.find_children("*", "Button", true, false):
		if b.has_method("set_symbol") and b.is_visible_in_tree() and b._key.text == key_name:
			return b
	return null


## The bottom row of a picked building: each icon raises its troop, and hovering one shows its card.
func _troop_icons(building: int, troops: Array, verb: String) -> void:
	view.selected.clear()
	view.inspected = {}
	view.selected_field = building
	await frames(10)
	for s in troops:
		var b: Button = view.hud.sow_buttons[s[0]]
		click(b, "%s icon" % s[1])
		expect("The %s icon %s it" % [s[1], verb], sent_cmd({"type": "sow", "kind": s[0]}))
		var at := InputEventMouseMotion.new()
		at.position = b.get_global_rect().get_center()
		at.global_position = at.position
		root.push_input(at, true)
		await frames(3)
		expect("Hovering the %s icon shows its card" % s[1], b.card() != null and b.card().visible and b.card().find_children("*", "Label", true, false)[0].text.begins_with(s[1]))


## Every troop building shows its own troops and no other's, and a click on one orders it from that building. The
## buildings are stand-ins put straight into the view (a real Pit costs more than a test match earns), so everything
## here happens before the next world update takes them away again.
func _own_troops(cases: Array) -> void:
	var stand_ins := {}
	var shop: Variant = view._world.get("shop", null)
	if shop is Dictionary:
		shop["season"] = 3  # past the build-up, so Slingers, Drummers and Ballistas are not locked
	for c in cases:
		var id: int = 900000 + int(c[0])
		var e: Dictionary = view._ensure(id, "field", c[0], str(Models.building_model(c[0], 0)[0]), Color.WHITE, true)
		e["stock"] = 1
		stand_ins[c[0]] = id
	for c in cases:
		view.selected.clear()
		view.selected_field = stand_ins[c[0]]
		view.hud._refresh()
		var shown: Array = view.hud.sow_buttons.keys().filter(func(k): return view.hud.sow_buttons[k].visible)
		shown.sort()
		var names := " ".join(PackedStringArray(shown.map(func(k): return str(k))))
		expect("Building %d shows troops %s, not %s" % [c[0], c[1], names], names == c[1])
		for k in shown:
			sent.clear()
			view.hud.sow_buttons[k].pressed.emit()
			var from := int(view.field_for(k).get("id", 0))
			expect("Troop %d is ordered from building %d" % [k, c[0]], view.raised_at(k) == c[0] and sent_cmd({"type": "sow", "kind": k, "building": from}) and int(view.ents[from].kind) == c[0])
			var shortcut: String = view.hud.troop_card(k).key
			sent.clear()
			key(OS.find_keycode_from_string(shortcut))
			expect("Key %s orders troop %d from building %d" % [shortcut, k, c[0]], sent_cmd({"type": "sow", "kind": k, "building": from}))
	for id in stand_ins.values():
		view.ents[id].node.queue_free()
		view.ents.erase(id)
	view.selected_field = 0
	view.hud._refresh()


## The relations panel: ` opens it, a button says what we hold toward a faction, ` closes it.
func _relations(menu: Node, other: int) -> void:
	await frames(10)  # the match state names who is playing
	sent.clear()
	key(KEY_QUOTELEFT)
	await frames(3)
	expect("` opens Relations", menu.is_open())
	for s in [2, 1, 0]:
		var b: Button = menu._rows[other].buttons[s]
		sent.clear()
		click(b, "relations %d" % s)
		expect("Relations button %d toward %d" % [s, other], sent_cmd({"type": "relation", "faction": other, "stance": s}))
	key(KEY_QUOTELEFT)
	await frames(3)
	expect("` closes Relations", not menu.is_open())


## Watchers have no town: the town's keys must do nothing at all.
func _no_town_keys(keys: Array) -> void:
	for code in keys:
		view.hud.toast_label.text = ""
		sent.clear()
		key(code)
		_tried.clear()
		expect("%s does nothing here" % OS.get_keycode_string(code), sent.is_empty() and not view.build_mode and toast() == "")
		view.cancel_build()


func _monied() -> void:
	for k in ["forge_up", "craftsman_up"]:  # (somewhere for a fire and an ore to go)
		view._world.get("me", {})[k] = 1
	var me: Dictionary = view._world.get("me", {})
	me["silver"] = 999
	me["price"] = [100, 100, 100]
	me["goods_price"] = 100
	me["harbour_price"] = 100
	me["ships"] = 0
	me["guards"] = 0
	me["withheld"] = 0
	me["adamant"] = 2
	me["ore_dock"] = 0
	me["ore_due"] = 0


func _test_merchants() -> void:
	hook = _monied
	await frames(20)
	await _relations(view.relations, 2)
	var p: Node = view.side_panel
	for g in 5:
		press(KEY_1 + g, {"type": "trade", "act": 1, "a": g + 1, "b": 110}, "%d raises price %d" % [g + 1, g + 1])
		hold(KEY_SHIFT, true)
		press(KEY_1 + g, {"type": "trade", "act": 1, "a": g + 1, "b": 90}, "Shift+%d lowers price %d" % [g + 1, g + 1], true)
		hold(KEY_SHIFT, false)
	press(KEY_S, {"type": "trade", "act": 3}, "S sends a ship")
	hold(KEY_SHIFT, true)
	press(KEY_S, {"type": "trade", "act": 12}, "Shift+S keeps the ships sailing", true)
	press(KEY_S, {"type": "trade", "act": 12}, "Shift+S again stops it", true)
	hold(KEY_SHIFT, false)
	press(KEY_Z, {"type": "trade", "act": 7, "a": 1}, "Z sends for Arms")
	press(KEY_X, {"type": "trade", "act": 7, "a": 2}, "X sends for timber")
	press(KEY_V, {"type": "trade", "act": 6}, "V holds a festival")
	press(KEY_C, {"type": "trade", "act": 5}, "C raises a caravan")
	press(KEY_G, {"type": "trade", "act": 4}, "G hires a mercenary")
	press(KEY_H, {"type": "trade", "act": 4, "a": 1}, "H hires a cutthroat")
	press(KEY_O, {"type": "trade", "act": 8}, "O orders raw adamantium")
	press(KEY_L, {"type": "trade", "act": 10}, "L orders the sacred fire")
	press(KEY_N, {"type": "trade", "act": 9, "a": 1}, "N sells Thebes a bar")
	press(KEY_M, {"type": "trade", "act": 9, "a": 2}, "M sells Athens a bar")
	for i in p.lend_buttons.size():
		p.lend_buttons[i].disabled = false  # (no loans in the first minutes; only the click is tested)
		sent.clear()
		click(p.lend_buttons[i], "loan %d" % (i + 1))
		expect("loan button %d lends" % (i + 1), sent_cmd({"type": "trade", "act": 11, "a": i + 1}))
	view.raid_ms = Time.get_ticks_msec()
	view.raid_at = Vector2(200, 200)
	key(KEY_SPACE)
	expect("Space looks at the raid", view.focus.distance_to(Vector3(200, view.focus.y, 200)) < 30.0)
	for s in [["O  ", {"type": "trade", "act": 8}], ["L  ", {"type": "trade", "act": 10}], ["N  ", {"type": "trade", "act": 9, "a": 1}], ["M  ", {"type": "trade", "act": 9, "a": 2}]]:
		click(_symbol(p, str(s[0]).strip_edges()), s[0])
		expect("%sbutton" % s[0], sent_cmd(s[1]))
	key(KEY_B)
	expect("B opens the boycott", p._boycott.button_pressed)
	await frames(3)
	for bit in p.withhold_buttons:
		click(p.withhold_buttons[bit], "boycott %d" % bit)
		expect("boycott button %d" % bit, sent_cmd({"type": "trade", "act": 2, "a": bit}))
	key(KEY_B)
	expect("B closes it", not p._boycott.button_pressed)
	await frames(3)
	var minus := p.find_children("*", "Button", true, false).filter(func(b): return b.text == "-")
	var plus := p.find_children("*", "Button", true, false).filter(func(b): return b.text == "+")
	for g in 5:
		click(plus[g], "+")
		expect("+ button raises price %d" % (g + 1), sent_cmd({"type": "trade", "act": 1, "a": g + 1, "b": 110}))
		click(minus[g], "-")
		expect("- button lowers price %d" % (g + 1), sent_cmd({"type": "trade", "act": 1, "a": g + 1, "b": 90}))
	for s in [["S  ", 3], ["C  ", 5], ["G  ", 4]]:
		click(_symbol(p, str(s[0]).strip_edges()), s[0])
		expect("%sbutton" % s[0], sent_cmd({"type": "trade", "act": s[1]}))
	var menu: Node = view.hud.get_node("ContextMenu")
	for row in [["port", "S  ", {"type": "trade", "act": 3}], ["port", "Z  ", {"type": "trade", "act": 7, "a": 1}], ["port", "V  ", {"type": "trade", "act": 6}],
			["port", "5  ", {"type": "trade", "act": 1, "a": 5, "b": 110}], ["exchange", "C  ", {"type": "trade", "act": 5}],
			["guard", "G  ", {"type": "trade", "act": 4}]]:
		view.inspected = {"what": row[0], "at": view.focus}
		await frames(3)
		click(_symbol(menu, str(row[1]).split("  ")[0]), "%s: %s" % row.slice(0, 2))
		expect("%s row '%s' sends its order" % row.slice(0, 2), sent_cmd(row[2]))
	view.inspected = {}
	var caravans: Array = []
	for i in 3000:  # (the bot may have spent the purse before the seat was taken: a ship brings more home)
		caravans = _own(7)
		if not caravans.is_empty():
			view.selected.clear()
			view.selected[caravans[0]] = true
			await frames(3)
			if view.ents.has(caravans[0]):
				break
			caravans = []  # the bot Spartan cut it down at the counter: raise another
		if i % 40 == 0:
			view.net.send_command({"t": "cmd", "type": "trade", "act": 5, "a": 0.0, "b": 0.0})
		await frames(1)
	expect("a caravan to send", not caravans.is_empty())
	if not caravans.is_empty():
		var routes: Control = view.hud.get_node("RoutePanel")
		expect("a picked caravan shows the route panel", routes.visible)
		press(KEY_S, {"type": "stop"}, "S stops the picked caravan instead of sending a ship")
		expect("no ship goes with it", not sent_cmd({"type": "trade", "act": 3}))
		sent.clear()
		click(_route(routes), "caravan post route row")
		expect("a caravan's route row sends both ends", sent.size() == 2 and sent_cmd({"type": "move"}) and sent[1].get("then", 0) == 1)
		view.selected.clear()
		sent.clear()
		key(KEY_PERIOD)
		expect(". finds an idle chariot or says there is none", not view.selected.is_empty() or "idle" in toast())
		view.selected.clear()
	await _hired_blade()
	_no_town_keys([KEY_P, KEY_K, KEY_U, KEY_T, KEY_R, KEY_Y, KEY_J, KEY_I])
	await camera()
	await help_toggles(view.help_overlay)
	await deals()


## One of Corinth's own blades: a click picks him, a right click moves him, A then a click attack-moves.
func _hired_blade() -> void:
	var blades: Array = []
	for i in 3000:
		blades = _own(8) + _own(11)
		if not blades.is_empty():
			view.focus_on(Vector2(view.ents[blades[0]].node.position.x, view.ents[blades[0]].node.position.z))
			await frames(3)
			if view.ents.has(blades[0]):
				break
			blades = []
		if i % 40 == 0:
			view.net.send_command({"t": "cmd", "type": "trade", "act": 4, "a": 0.0, "b": 0.0})
		await frames(1)
	if blades.is_empty():
		expect("a hired blade to click", false)
		return
	view.selected.clear()
	mouse(_screen(blades[0]))
	expect("Click picks a hired blade", view.selected.has(blades[0]))
	view.inspected = {}
	view.selected.clear()
	view.selected[blades[0]] = true
	sent.clear()
	mouse(Vector2(640, 260), MOUSE_BUTTON_RIGHT)
	expect("Right click moves the blade", sent_cmd({"type": "move"}))
	var chariots := _own(7)
	if not chariots.is_empty() and view.ents.has(blades[0]):
		view.selected.clear()
		view.selected[blades[0]] = true
		view.focus_on(Vector2(view.ents[chariots[0]].node.position.x, view.ents[chariots[0]].node.position.z))
		await frames(3)
		if view.ents.has(chariots[0]) and view.ents.has(blades[0]):
			sent.clear()
			mouse(_screen(chariots[0]), MOUSE_BUTTON_RIGHT)
			expect("Right click on a chariot sends the blade with it", sent_cmd({"type": "escort"}))
			view.selected.clear()
			view.selected[blades[0]] = true
	key(KEY_A)
	sent.clear()
	mouse(Vector2(640, 260))
	expect("A then click attack-moves the blade", sent_cmd({"type": "attack_move"}))
	view.selected.clear()


func _test_spectate() -> void:
	var p: Node = view.side_panel
	await frames(20)
	for j in [[KEY_2, "2  "], [KEY_3, "3  "], [KEY_4, "4  "], [KEY_5, "5  "]]:
		key(KEY_M)
		var far: float = view.zoom
		var whole: Vector3 = view.focus
		key(j[0])
		expect("%s jumps and comes close" % j[1], view.zoom < far and view.focus.distance_to(whole) > 5.0)
		key(KEY_M)
		click(p.buttons[j[1].left(1)], j[1])
		expect("%sbutton jumps" % j[1], view.zoom < far)
	key(KEY_M)
	var far_zoom: float = view.zoom
	expect("M shows the whole map", far_zoom > 200.0)
	key(KEY_1)
	expect("1 jumps to the Spartan", view.zoom < far_zoom)
	key(KEY_F)
	expect("F follows the hero", p._follow)
	key(KEY_F)
	expect("F lets go", not p._follow)
	_no_town_keys([KEY_B, KEY_N, KEY_K, KEY_G, KEY_U, KEY_H, KEY_Z, KEY_X, KEY_C, KEY_T, KEY_R, KEY_Y, KEY_J, KEY_O, KEY_6, KEY_7])
	await camera()
	await help_toggles(view.help_overlay)
	await _spartan_eyes(p)


## V looks through the hero's eyes and V comes back; nothing is sent from in there.
func _spartan_eyes(p: Node) -> void:
	current_scene = view  # the views swap by changing scene, as in the game
	var sent := [0]
	var count := func(_m: Dictionary) -> void: sent[0] += 1
	net.command_sent.connect(count)
	for by_button in [false, true]:
		var how := "the eye button" if by_button else "V"
		if by_button:
			click(view.side_panel.buttons["V"], "V  ")
		else:
			key(KEY_V)
		var seen: bool = await until(func() -> bool: return current_scene != null and current_scene.get("_watching") == true and current_scene._have_view, 30.0)
		expect("%s shows the Spartan's eyes" % how, seen)
		if not seen:
			break
		view = current_scene
		await frames(30)
		var hero: Array = net.my_hero()
		expect("the camera stands at his head", not hero.is_empty() and view._camera.position.distance_to(Vector3(float(hero[1]), float(hero[3]) + 1.6, float(hero[2]))) < 4.0)
		expect("a watcher does not take the mouse", Input.mouse_mode == Input.MOUSE_MODE_VISIBLE)
		key(KEY_ESCAPE)
		expect("Esc opens the watcher's help", view._help.is_open())
		key(KEY_ESCAPE)
		key(KEY_V)
		var back: bool = await until(func() -> bool: return current_scene != null and current_scene.get("side_panel") != null, 30.0)
		expect("V goes back to the free camera", back)
		view = current_scene
		await frames(20)
		expect("the map opens on the hero", view.zoom <= 70.0)
	net.command_sent.disconnect(count)
	expect("watching sends no orders", sent[0] == 0)
	current_scene = null  # or a later change of scene would free the view these checks are on


# ---- the Spartan ----------------------------------------------------------------------------------

var carried := 1


func _at_the_shop() -> void:
	var shop: Variant = net.world.get("shop", null)
	if not (shop is Dictionary):
		return
	shop["open"] = true
	for h in net.world.get("heroes", []):
		if int(h[9]) == net.me_player:
			h[1] = shop.get("x", 0)
			h[2] = shop.get("y", 0)
	net.world.erase("local")
	var me: Dictionary = net.world.get("me", {})
	me["goods"] = 3
	me["drachma"] = 2000
	me["takes"] = [99, 9, 9, 9, 9, 9, 9, 0]  # what the buyers will take (Sim::sale_room)
	me["city_gear"] = [0, 0]
	me["city_pelts"] = [0, 0]
	shop["season"] = 4
	net.world.get("shop", {})["withheld"] = 0
	me["pelts"] = carried
	me["adamant"] = carried


func _test_sparta() -> void:
	var at: Array = net.my_hero()
	var mid: Vector2 = view._map_view.world_size() * 0.5
	var off := absf(angle_difference(view._yaw, atan2(mid.y - float(at[2]), mid.x - float(at[1]))))
	expect("he starts facing into the map, not out past its edge", off < 0.2)
	hold(KEY_T, true)
	await frames(2)
	hold(KEY_T, false)
	var news := get_root().get_node("WorldEventsHud")
	var told: Array = [str(news._cue.text)] + news._cue_queue.map(func(q: Array) -> String: return str(q[0]))
	expect("T out of reach says why: %s" % str(told), told.any(func(t: String) -> bool: return t.begins_with("Too far to trade")))
	await _relations(view._relations, 2)
	Input.mouse_mode = Input.MOUSE_MODE_CAPTURED
	var moves := {KEY_W: ["my", 127], KEY_S: ["my", -127], KEY_D: ["mx", 127], KEY_A: ["mx", -127]}
	var bits := {KEY_SPACE: view.BTN_JUMP, KEY_SHIFT: view.BTN_BASH, KEY_E: view.BTN_PLANT, KEY_F: view.BTN_USE, 
		KEY_TAB: view.BTN_NEXT}
	for code in moves:
		hold(code, true)
		expect("%s moves" % OS.get_keycode_string(code), view._read_input()[moves[code][0]] == moves[code][1])
		hold(code, false)
	for turn in [KEY_LEFT, KEY_RIGHT, KEY_UP, KEY_DOWN]:
		var was := Vector2(view._yaw, view._pitch)
		hold(turn, true)
		await frames(8)
		hold(turn, false)
		expect("%s turns the view" % OS.get_keycode_string(turn), Vector2(view._yaw, view._pitch).distance_to(was) > 0.01)
	hold(KEY_R, true)
	expect("R sends nothing to the server", view._read_input()["b"] == 0)
	await frames(20)
	expect("R raises Apollo's arrow", view._arrow.raised())
	hold(KEY_R, false)
	await frames(20)
	expect("letting go lowers it", not view._arrow.raised())
	for code in bits:
		hold(code, true)
		expect("%s does its action" % OS.get_keycode_string(code), view._read_input()["b"] == bits[code])
		hold(code, false)
	for m in [[MOUSE_BUTTON_LEFT, view.BTN_FIRE, "Left click throws"], [MOUSE_BUTTON_RIGHT, view.BTN_BASH, "Right click bashes"]]:
		var e := InputEventMouseButton.new()
		e.button_index = m[0]
		e.pressed = true
		Input.parse_input_event(e)
		Input.flush_buffered_events()
		expect(m[2], view._read_input()["b"] == m[1])
		e = e.duplicate()
		e.pressed = false
		Input.parse_input_event(e)
		Input.flush_buffered_events()
	var icon: Control = view._bash_icon
	expect("the bash icon is on the screen", icon.is_visible_in_tree() and view.get_viewport().get_visible_rect().encloses(icon.get_global_rect()))
	icon.set_left(1.25)
	expect("it shows the bash recharging", not icon.ready_to_bash())
	icon.set_left(0.0)
	expect("and ready again", icon.ready_to_bash())
	hook = _at_the_shop
	await frames(20)
	var shop: Variant = view._shop
	key(KEY_T)
	expect("T opens the trading screen and frees the mouse", shop.is_open() and Input.mouse_mode == Input.MOUSE_MODE_VISIBLE)
	hold(KEY_W, true)
	expect("the hero stands still while trading", view._read_input()["my"] == 0)
	hold(KEY_W, false)
	await frames(3)
	expect("the trading screen fits the window", view.get_viewport().get_visible_rect().encloses(shop._center.get_child(0).get_global_rect()))
	for want in [["SellAll", {"type": "sell"}], ["SellGoods", {"type": "sell"}], ["Sell_pelts_Athens", {"type": "sell", "pelts": net.FACTION_ATHENS}],
			["Sell_adamant_Thebes", {"type": "sell", "adamant": net.FACTION_THEBES}], ["Buy_1", {"type": "buy", "item": 1}],
			["Weapon_2", {"type": "buy", "item": 23}], ["Reroll", {"type": "buy", "item": 24}], ["Standard", {"type": "buy", "item": 25}]]:
		var found: Array = shop.find_children(want[0], "Button", true, false)
		sent.clear()
		if found.size() == 1 and not found[0].disabled:
			mouse(found[0].get_global_rect().get_center())
		expect("clicking %s" % want[0], sent_cmd(want[1]))
	for n in range(1, 10):  # the number on each upgrade tile
		press(KEY_0 + n, {"type": "buy", "item": n}, "%d buys the upgrade on tile %d" % [n, n])
	key(KEY_ESCAPE)
	expect("Esc shuts the trading screen, not the help", not shop.is_open() and not view._help.is_open())
	expect("and takes the mouse back", Input.mouse_mode == Input.MOUSE_MODE_CAPTURED)
	hook = func() -> void: (net.world.get("me", {}) as Dictionary)["hero_alive"] = 0
	await frames(20)
	for i in 4:
		press(KEY_1 + i, {"type": "buy", "item": 31 + i}, "fallen, %d picks a place to stand up" % (i + 1))
	hook = Callable()
	await frames(20)
	await deals()
	# posts, watch-fires and the Labyrinth's doors stand on the ground, hill or no hill
	var standing: Array = view._post_marks.values()
	standing.append_array(view._maze._doors.get_children().filter(func(c: Node3D) -> bool: return c.position.x < 2048.0))
	var sunk := standing.filter(func(n: Node3D) -> bool: return absf(n.position.y - view._gy(n.position.x, n.position.z)) > 0.1)
	expect("%d posts, fires and doors stand on the ground (%d do not)" % [standing.size(), sunk.size()], not standing.is_empty() and sunk.is_empty())
	await help_toggles(view._help)


# ---- the Argo ---------------------------------------------------------------------------------------

func _test_argo() -> void:
	for m in [[KEY_2, "attack"], [KEY_3, "overwatch"], [KEY_1, "move"]]:
		key(m[0])
		expect("%s picks %s" % [OS.get_keycode_string(m[0]), m[1]], view.mode == m[1])
	for i in 3:
		view.mode = "move" if i != 0 else "attack"
		mouse(view._mode_rect(i).get_center())
		expect("order button %d picks %s" % [i + 1, view.MODES[i]], view.mode == view.MODES[i])
	var was: int = view.selected
	key(KEY_TAB)
	expect("Tab picks the next unit", view.selected != was)
	var o: Vector2i = view.view_origin
	key(KEY_RIGHT)
	key(KEY_DOWN)
	expect("Arrows pan the board", view.view_origin != o)
	key(KEY_LEFT)
	key(KEY_UP)
	view.mode = "overwatch"
	var unit: Dictionary = view.selected_unit()
	sent.clear()
	mouse(view.cell_centre(unit["cell"] + Vector2i(3, 0)))
	expect("Click orders the selected unit", sent_cmd({"t": "pocket_orders", "unit": unit["id"]}))
	sent.clear()
	mouse(view.cell_centre(unit["cell"]), MOUSE_BUTTON_RIGHT)
	expect("Right click clears its orders", sent_cmd({"t": "pocket_orders", "unit": unit["id"], "orders": []}))
	var patron: int = view.feed.next_patron
	sent.clear()
	key(KEY_Q)
	expect("Q picks whom the next star is won for", view.feed.next_patron != patron and sent_cmd({"t": "pocket_orders", "unit": 4}))
	await help_toggles(view._help)
	key(KEY_H)
	expect("H also opens help", view._help.is_open())
	key(KEY_H)


# ---- on every seat --------------------------------------------------------------------------------

func _help_node() -> Node:
	return view._help if seat in ["sparta", "argo"] else view.help_overlay


func _named(under: Node, text: String) -> Button:
	for b in under.find_children("*", "Button", true, false):
		if b.text.begins_with(text) and b.is_visible_in_tree():
			return b
	return null


func _click_named(under: Node, text: String) -> void:
	var b := _named(under, text)
	if b == null:
		expect("a '%s' button" % text, false)
	else:
		click(b, text)


func _every_seat() -> void:
	var sfx: Node = root.get_node("Sfx")
	var on: bool = sfx.enabled
	key(KEY_F8)
	expect("F8 mutes", sfx.enabled != on)
	key(KEY_F8)
	var db: float = sfx.master_db
	key(KEY_F9)
	expect("F9 is quieter", sfx.master_db < db)
	key(KEY_F10)
	expect("F10 is louder", is_equal_approx(sfx.master_db, db))
	# Buttons that say or show a key, or carry words, do something when pressed.
	for b: BaseButton in root.find_children("*", "BaseButton", true, false):
		var words: String = b.text if b is Button else ""
		if b.has_method("key_text") and b.key_text() != "Alt" and not b.key_text().ends_with(" s"):
			words += b.key_text()
		if words != "" and not b is OptionButton and b.pressed.get_connections().is_empty() and b.toggled.get_connections().is_empty():
			expect("the button '%s' is wired to something" % words, false)
	var relations: Node = view.get("_relations") if seat == "sparta" else view.get("relations")
	if relations != null and seat != "sparta":  # (his mouse is captured: the key is his way in)
		click(relations._opener, "the Relations button")
		expect("the Relations button opens Relations", relations.is_open())
		await frames(3)
		_click_named(relations, "Close")
		expect("its Close button closes it", not relations.is_open())
	# The help page's own buttons; Quit last, it leaves the match.
	var help := _help_node()
	if help.is_open():
		help.close()
	key(KEY_ESCAPE)
	await frames(2)
	if not help.is_open():  # (Esc first cleared a selection)
		key(KEY_ESCAPE)
		await frames(2)
	_click_named(help, "Trading")
	await frames(2)
	expect("the Trading tab shows the routes", help.find_children("*", "Label", true, false).any(func(l: Label) -> bool: return l.text.begins_with("Trader routes") and l.is_visible_in_tree()))
	_click_named(help, "Controls")
	await frames(2)
	_click_named(help, "Settings")
	await frames(3)
	var done := _named(root, "Done")
	expect("Settings opens", done != null)
	key(KEY_ESCAPE)
	await frames(3)
	expect("Esc closes Settings", _named(root, "Done") == null and help.is_open())
	_click_named(help, "Settings")
	await frames(3)
	_click_named(root, "Done")
	await frames(3)
	expect("Done closes Settings", _named(root, "Done") == null and help.is_open())
	_click_named(help, "Resume")
	await frames(2)
	expect("Resume closes the help", not help.is_open())
	await _shown_keys_work()
	help.open()
	await frames(2)
	_click_named(help, "Quit to menu")
	await frames(5)
	expect("Quit to menu leaves the match", current_scene != null and current_scene.scene_file_path == "res://scenes/main.tscn")


## The keys named in a piece of screen text such as "Arrows / Ctrl+WASD / edge" or "1-4 while fallen".
func _keys_in(text: String) -> Array:
	var out := []
	for w: String in text.replace("(left of 1)", "").replace(" - ", "-").replace("/", " ").replace("+", " ").replace(",", " ").replace("(", " ").replace(")", " ").split(" ", false):
		if w == "Arrows":
			out.append_array([KEY_LEFT, KEY_RIGHT, KEY_UP, KEY_DOWN])
		elif w == "WASD":
			out.append_array([KEY_W, KEY_A, KEY_S, KEY_D])
		elif NAMED_KEYS.has(w):
			out.append(NAMED_KEYS[w])
		elif w.length() == 1 and ((w >= "A" and w <= "Z") or (w >= "0" and w <= "9")):
			out.append(w.unicode_at(0))
		elif w.length() == 3 and w[1] == "-" and w[0].is_valid_int() and w[2].is_valid_int():
			for n in range(int(w[0]), int(w[2]) + 1):
				out.append(KEY_0 + n)
	return out


## Every key the seat is shown, with where it is shown.
func _shown_keys() -> Dictionary:
	var shown := {}
	var note := func(text: String, where: String) -> void:
		if text.ends_with(" s") and text.left(-2).is_valid_int():  # seconds left on an icon, not a key
			return
		for k in _keys_in(text):
			shown[k] = where
	var table: Dictionary = load("res://scripts/help_overlay.gd").get(HELP_TABLES[seat])
	for row in table.controls:
		note.call(row[0], "the help page's '%s'" % row[0])
	note.call("F8 / F9 / F10", "the help page")
	var faction: int = {"sparta": 1, "thebes": 2, "athens": 8, "merchants": 5, "spectate": 6, "argo": 3}[seat]
	for part: String in str(load("res://scripts/ui_kit.gd").HINTS[faction]).split("·", false):
		note.call(part.strip_edges().get_slice(" ", 0), "the hint line's '%s'" % part.strip_edges())
	for b in root.find_children("*", "Button", true, false):
		# (Corinth's and the watcher's screens carry the cities' tiles too, never shown to them)
		if b.has_method("key_text") and (b.is_visible_in_tree() or not seat in ["merchants", "spectate"]):
			note.call(b.key_text(), "a tile's corner")
	var menu: Node = view.hud.get_node_or_null("ContextMenu") if seat in ["thebes", "athens", "merchants"] else null
	if menu != null:
		for what in ["home", "farm", "mine", "sawmill", "workshop", "craftsman", "forge", "library", "port", "exchange", "trader", "guard",
				"their_farm", "their_workshop", "their_sawmill", "their_craftsman", "their_forge", "spartan"]:
			view.inspected = {"what": what, "at": view.focus, "units": []}
			for row in menu._page(what).get("rows", []):
				note.call(row.key, "the %s panel" % what)
		view.inspected = {}
	return shown


func _shown_keys_work() -> void:
	var shown: Dictionary = _shown_keys()
	for k in shown:
		expect("the key %s is on screen (%s) but no check saw it do anything" % [OS.get_keycode_string(k), shown[k]], _proven.has(k))
