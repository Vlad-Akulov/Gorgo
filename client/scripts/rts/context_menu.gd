extends PanelContainer
## Click the thing a trade choice belongs to (a Sawmill, a Farm, a Workshop, a Trader, the port, a guard) and its
## choices pop up beside it, in the same style as the builder's menu. Each button does what its key does; the server
## still decides. view.inspected says what was clicked (rts_view.gd).

const HIRE_COST := 120   # what a city pays for a guard (MerchantConfig in merchants.h)
const MAX_HIRED := 2

var view
var _col: VBoxContainer
var _title: Label
var _note: Label
var _buttons: Array[Button] = []
var _calls: Array[Callable] = []


func _ready() -> void:
	mouse_filter = Control.MOUSE_FILTER_STOP
	add_theme_stylebox_override("panel", UiKit.panel_style())
	_col = VBoxContainer.new()
	add_child(_col)
	_title = UiKit.label("", UiKit.FONT_BODY, UiKit.accent_text())
	_col.add_child(_title)
	_note = UiKit.label("", UiKit.FONT_SMALL, UiKit.MUTED)
	_note.autowrap_mode = TextServer.AUTOWRAP_WORD_SMART
	_note.custom_minimum_size = Vector2(300, 0)
	_col.add_child(_note)
	visible = false


func _process(_dt: float) -> void:
	var at = view.inspected_at()
	var page := {} if at == null or view.build_mode else _page(str(view.inspected.what))
	visible = not page.is_empty() and view.cam != null
	if not visible:
		return
	_title.text = page.title
	_note.text = page.note
	var rows: Array = page.rows
	while _buttons.size() < rows.size():
		var b := Button.new()
		b.alignment = HORIZONTAL_ALIGNMENT_LEFT
		b.custom_minimum_size = Vector2(300, 32)
		b.focus_mode = Control.FOCUS_NONE
		b.pressed.connect(_press.bind(_buttons.size()))
		_col.add_child(b)
		_buttons.append(b)
		_calls.append(Callable())
	for i in _buttons.size():
		var b := _buttons[i]
		b.visible = i < rows.size()
		if not b.visible:
			continue
		var row: Dictionary = rows[i]
		b.text = row.text
		b.disabled = str(row.get("why", "")) != ""
		b.tooltip_text = str(row.get("why", ""))
		b.self_modulate = Color(0.5, 1.9, 0.6) if row.get("current", false) else Color.WHITE  # the choice in force
		_calls[i] = row.call
	reset_size()
	# Beside the thing, on screen and clear of the bars.
	var spot: Vector2 = view.cam.unproject_position(at) + Vector2(48, -size.y * 0.5)
	var room := get_viewport_rect().size
	var right := room.x - 8.0
	var side: Control = view.gods_panel.get_node_or_null("SidePanel") if view.gods_panel != null else null
	if side != null:  # the Merchants' counter is drawn above us: stay left of it
		right = side.position.x - 8.0
		if spot.x + size.x > right:
			spot.x = view.cam.unproject_position(at).x - 48.0 - size.x
	position = Vector2(clampf(spot.x, 8.0, maxf(8.0, right - size.x)), clampf(spot.y, 150.0, maxf(150.0, room.y - size.y - 230.0)))


func _press(i: int) -> void:
	_calls[i].call()


func _row(text: String, call: Callable, current: bool = false, why: String = "") -> Dictionary:
	return {"text": text, "call": call, "current": current, "why": why}


func _page(what: String) -> Dictionary:
	if view.gods_panel != null:
		return _merchants(what)
	if not view.is_scarce():
		return {}
	return _athens(what) if view.athens else _thebes(what)


func _flag(name: String) -> int:
	return int(view.match_state().get(name, 0))


func _grain_row() -> Dictionary:  # Athens: where its Grain goes
	var market := _flag("market_first") == 1
	return _row("Y  Grain goes to %s (switch)" % ("market" if market else "the forge"), view.market_policy)


func _ban_row() -> Dictionary:
	var kept := _flag("grain_kept") == 1
	return _row("J  Thebes %s (switch)" % ("are kept out" if kept else "may buy Grain"), view.grain_ban)


func _hire_row() -> Dictionary:
	var me: Dictionary = view.me()
	var have := 0
	for id in view.ents:
		var e = view.ents[id]
		if e.own and e.group == "unit" and int(e.kind) == 8:
			have += 1
	var why := ""
	if have >= MAX_HIRED:
		why = "Your city already keeps two guards."
	elif int(me.get("bronze", 0)) < HIRE_COST:
		why = "Needs %d Silver." % HIRE_COST
	return _row("I  Hire a Merchant guard (%d Silver)  %d/%d" % [HIRE_COST, have, MAX_HIRED], view.hire_guard, false, why)


func _offering_row() -> Dictionary:
	var me: Dictionary = view.me()
	var rest := int((view.delphi_rests_until - Time.get_ticks_msec()) / 1000.0)
	var why := ""
	if rest > 0:
		why = "Delphi is ready again in %d s." % rest
	elif int(me.get("bronze", 0)) < 80:
		why = "Needs 80 Silver."
	elif not view.athens and int(me.get("arms", 0)) < 4:
		why = "Needs 4 Arms from Athens."
	return _row("P  Offering at Delphi (%s): 10 Kleos" % view.offering_price(), view.make_offering, false, why)


func _pact_rows(rows: Array) -> void:
	var b: Button = view.hud.pact_button
	if b.visible:
		rows.append(_row("O  Sign the pact between the cities", view.sign_pact, false, "Open your side of the delivery first." if b.disabled else ""))


func _athens(what: String) -> Dictionary:
	var rows := []
	var note := ""
	var title := ""
	match what:
		"farm":
			title = "Farm"
			note = "Who gets the Grain your Workers grow."
			rows = [_ban_row(), _grain_row()]
			_pact_rows(rows)
		"workshop":
			title = "Workshop"
			note = "What Thebes pay for an Arm."
			var policy := clampi(_flag("arms_policy"), 0, 2)
			for i in 3:
				var label: String = ["Z  Sell at %d Silver" % view.arm_price(0), "X  Raise to %d Silver" % view.arm_price(1), "C  Refuse Thebes"][i]
				rows.append(_row(label, view.arms_policy.bind(i + 1), i == policy))
			rows.append(_grain_row())
			_pact_rows(rows)
		"home":
			title = view.building_name(2)
			rows = [_hire_row(), _offering_row()]
		"trader":
			title = "Trader"
			note = "Right-click a place with it to set its route; Shift for the other end. Fighters can escort it."
			rows = [_grain_row()]
		"port":
			title = "Port"
			note = "Every 2 Grain sold here is 1 Kleos."
			rows = [_grain_row()]
		"guard":
			title = "Guard"
			rows = [_hire_row()]
		"their_sawmill":
			title = "Theban Sawmill"
			note = "Right-click here with a Trader to buy timber while Thebes sell it: it doubles a Workshop's Arms."
		"spartan":
			return _spartan()
		_:
			return {}
	return {"title": title, "note": note, "rows": rows}


func _thebes(what: String) -> Dictionary:
	var rows := []
	var note := ""
	var title := ""
	var timber := _row("Y  Timber is %s (switch)" % ("kept at home" if _flag("timber_refused") == 1 else "for sale to Athens"), view.timber_policy)
	var rations := _row("J  Grain goes to %s (switch)" % ("the army" if _flag("rations") == 1 else "the port"), view.rations_policy)
	match what:
		"sawmill":
			title = "Sawmill"
			note = "Athenian Traders buy your wood here."
			rows = [timber]
			_pact_rows(rows)
		"home":
			title = view.building_name(2)
			rows = [_hire_row(), _offering_row()]
		"trader":
			title = "Trader"
			note = "Right-click a place with it to set its route; Shift for the other end. Fighters can escort it."
			rows = [rations]
		"port":
			title = "Port"
			note = "Where your Traders sell Grain."
			rows = [rations]
		"their_farm":
			title = "Athenian Farm"
			note = "Athens have shut their Farms to you." if _flag("grain_kept") == 1 else "Your Traders buy Grain here."
			rows = [rations]
			_pact_rows(rows)
		"their_workshop":
			title = "Athenian Workshop"
			var refused := _flag("arms_policy") == 2
			note = "Athens refuse you: Arms are smuggled through the Exchange." if refused else "An Arm costs %d Silver here." % view.arm_price(clampi(_flag("arms_policy"), 0, 1))
			rows = [_row("H  Send a unit for Arms", _send_unit.bind(view.send_to_workshop), false, "" if _runner() != 0 else "You have no fighter to send.")]
			_pact_rows(rows)
		"exchange":
			title = "Corinthian Exchange"
			note = "The shop opens while a unit of yours stands here."
			rows = [_row("G  Send a unit", _send_unit.bind(view.send_to_shop), false, "" if _runner() != 0 else "You have no fighter to send.")]
		"guard":
			title = "Guard"
			rows = [_hire_row()]
		"spartan":
			return _spartan()
		_:
			return {}
	return {"title": title, "note": note, "rows": rows}


func _spartan() -> Dictionary:
	var me: Dictionary = view.me()
	var on := int(me.get("conduct", 0)) == 1
	var why := "Broken: wait before offering again." if int(me.get("conduct_broken", 0)) == 1 else ""
	return {"title": "The Spartan", "note": "Safe passage: your city holds its blows while he carries goods to sell.",
		"rows": [_row("U  Safe passage is %s (switch)" % ("offered" if on else "off"), view.safe_passage, on, why)]}


## The unit an errand goes to: what was selected at the click, else the fighter nearest the place.
func _runner() -> int:
	for id in view.inspected.get("units", []):
		if view.ents.has(id):
			return id
	var at = view.inspected_at()
	var best := 0
	var best_d := 1e18
	for id in view.ents:
		var e = view.ents[id]
		if e.own and e.group == "unit" and not int(e.kind) in [4, 7]:
			var d: float = e.node.position.distance_squared_to(at)
			if d < best_d:
				best = id
				best_d = d
	return best


func _send_unit(order: Callable) -> void:
	var ids: Array = view.inspected.get("units", []).filter(func(id): return view.ents.has(id))
	if ids.is_empty() and _runner() != 0:
		ids = [_runner()]
	view.selected.clear()
	for id in ids:
		view.selected[id] = true
	view.inspected = {}
	order.call()


## The Merchants: each counter button, reachable from the thing it is about (the same buttons as their side panel).
func _merchants(what: String) -> Dictionary:
	var panel = view.gods_panel
	if not (panel is CanvasLayer and "festival_button" in panel):
		return {}
	var mirror := func(b: Button) -> Dictionary:
		return _row(b.text, func(): b.pressed.emit(), false, b.tooltip_text if b.disabled else "")
	var title := ""
	var note := ""
	var rows := []
	match what:
		"port":
			title = "Port"
			var pct := int(view.me().get("harbour_price", 100))
			note = "The cities pay a harbour fee here: now %d%%." % pct
			rows = [mirror.call(panel.ship_button), mirror.call(panel.import_buttons[0]), mirror.call(panel.import_buttons[1]), mirror.call(panel.festival_button),
				_row("5  Raise the harbour fee", panel._nudge.bind(5, 10), false, "The fee is at its highest." if pct >= panel.MAX_PCT else ""),
				_row("Shift+5  Lower the harbour fee", panel._nudge.bind(5, -10), false, "The fee is at its lowest." if pct <= panel.MIN_PCT else "")]
		"trader":
			title = "Caravan"
			note = "Right-click the road to send it; it trades on its own."
			rows = [mirror.call(panel.caravan_button)]
		"guard":
			title = "Guard"
			rows = [mirror.call(panel.guard_button)]
		"exchange":
			title = "Your counter"
			rows = [mirror.call(panel.caravan_button), mirror.call(panel.guard_button), mirror.call(panel.festival_button)]
		_:
			return {}
	return {"title": title, "note": note, "rows": rows}
