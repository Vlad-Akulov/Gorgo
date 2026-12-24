extends PanelContainer
## Click the thing a trade choice belongs to (a Sawmill, a Farm, a Workshop, a Trader, the port, a guard) and its
## choices pop up in the bottom right corner, in the same style as the builder's menu. Each button does what its key does; the server
## still decides. view.inspected says what was clicked (rts_view.gd).

const BuildMenu := preload("res://scripts/rts/build_menu.gd")
const HIRE_COST := 120   # what a city pays for a mercenary (MerchantConfig in merchants.h)
const KNIFE_COST := 70   # and for a cutthroat
const POACH_PREMIUM := 40  # on top, to take one of Corinth's own
const POACH_REACH := 15.0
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
	BuildMenu.dock(self, view)


func _press(i: int) -> void:
	_calls[i].call()


func _row(text: String, call: Callable, current: bool = false, why: String = "") -> Dictionary:
	return {"text": text, "call": call, "current": current, "why": why}


func _page(what: String) -> Dictionary:
	if view.side_panel != null:
		return _merchants(what)
	if not view.is_scarce():
		return {}
	if what == "blade":
		return _blade()
	return _athens(what) if view.athens else _thebes(what)


func _flag(name: String) -> int:
	return int(view.match_state().get(name, 0))


func _grain_row() -> Dictionary:  # Athens: where its Grain goes
	var market := _flag("market_first") == 1
	return _row("Y  Grain goes to %s (switch)" % ("market" if market else "the forge"), view.market_policy)


## Opens the relations panel: who may trade here and who is attacked.
func _relations_row(about: String) -> Dictionary:
	return _row("`  Relations: %s" % about, view.relations.open)


func _hire_row(knife := false) -> Dictionary:
	var me: Dictionary = view.me()
	var have := 0
	for id in view.ents:
		var e = view.ents[id]
		if e.own and e.group == "unit" and int(e.kind) in [8, 11]:
			have += 1
	var cost := KNIFE_COST if knife else HIRE_COST
	var why: String = view.hire_why(knife)
	var label := "Shift+I  Hire a cutthroat" if knife else "I  Hire a mercenary"
	return _row("%s (%d Silver)  %d/%d" % [label, cost, have, MAX_HIRED], view.hire_guard.bind(knife), false, why)


## One of Corinth's blades: what it costs to pay them over, or how to fight them.
func _blade() -> Dictionary:
	var id := int(view.inspected.get("id", 0))
	if not view.ents.has(id):
		return {}
	var knife := int(view.ents[id].kind) == 11
	var cost := (KNIFE_COST if knife else HIRE_COST) + POACH_PREMIUM
	var have := 0
	var near := false
	for u in view.ents:
		var e = view.ents[u]
		if e.own and e.group == "unit":
			have += 1 if int(e.kind) in [8, 11] else 0
			near = near or e.node.position.distance_to(view.ents[id].node.position) <= POACH_REACH
	var why := ""
	if view._at_war(Net.FACTION_MERCHANTS):
		why = "Corinth is your enemy: there is nothing to talk about."
	elif have >= MAX_HIRED:
		why = "Your city already keeps two hired blades."
	elif not near:
		why = "Walk one of your own up to them first."
	elif int(view.me().get("bronze", 0)) < cost:
		why = "Needs %d Silver." % cost
	return {"title": "Corinth's %s" % ("cutthroat" if knife else "mercenary"), "note": "Pay them and they are yours. Or make Corinth your enemy and your troops will fight them.",
			"rows": [_row("Pay them over (%d Silver)" % cost, view.poach.bind(id), false, why), _relations_row("Corinth")]}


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


## "Workers 2/3. ..." for the yard or mine that was clicked.
func _hands(what: String) -> String:
	var id := int(view.inspected.get("id", 0))
	if not view.ents.has(id):
		return what + "."
	return "Workers %d/%d. %s." % [view.job_hands(id), view.WORKER_ROOM, what]


## What a Craftsman holds, and who it is waiting on.
func _craftsman_note() -> String:
	var id := int(view.inspected.get("id", 0))
	if not view.ents.has(id):
		return ""
	var e = view.ents[id]
	var ore := int(e.get("stock", 0))
	var hands: int = view.job_hands(id)
	var text := "Workers %d/%d. " % [hands, view.WORKER_ROOM]
	if ore == 0:
		return text + "No raw ore: waiting on a Theban Trader or a Corinthian caravan to bring one."
	text += "%d raw ore waiting, %d%% refined." % [ore, int(e.progress)]
	if hands == 0:
		text += " Right click here with Workers to refine it."
	return text


func _athens(what: String) -> Dictionary:
	var rows := []
	var note := ""
	var title := ""
	match what:
		"farm":
			title = "Farm"
			note = _hands("Workers here grow Grain") + " Who gets it:"
			rows = [_relations_row("Thebes"), _grain_row()]
			_pact_rows(rows)
		"workshop":
			title = "Workshop"
			note = "What Thebes pay for an Arm."
			var policy := clampi(_flag("arms_policy"), 0, 2)
			for i in 2:
				var label: String = ["Z  Sell at %d Silver" % view.arm_price(0), "X  Raise to %d Silver" % view.arm_price(1)][i]
				rows.append(_row(label, view.arms_policy.bind(i + 1), i == policy))
			rows.append(_grain_row())
			rows.append(_relations_row("Thebes"))
			_pact_rows(rows)
		"craftsman":
			title = "Craftsman"
			note = _craftsman_note()
		"home":
			title = view.building_name(2)
			rows = [_hire_row(), _offering_row()]
		"port":
			title = "Port"
			note = "Every 4 Grain sold here are 5 Kleos."
			rows = [_grain_row()]
		"guard":
			title = "Guard"
			rows = [_hire_row()]
		"their_sawmill":
			title = "Theban Sawmill"
			note = "Right-click here with a Trader to buy timber while you are at peace: it doubles a Workshop's Arms."
			rows = [_relations_row("Thebes")]
		"spartan":
			return _spartan()
		_:
			return {}
	return {"title": title, "note": note, "rows": rows}


func _thebes(what: String) -> Dictionary:
	var rows := []
	var note := ""
	var title := ""
	var rations := _row("J  Grain goes to %s (switch)" % ("the army" if _flag("rations") == 1 else "the port"), view.rations_policy)
	match what:
		"mine":
			title = "Mine"
			note = _hands("Workers here add silver")
			var here = view.ents.get(int(view.inspected.get("id", 0)), null)
			if here != null and here.get("ore", false):
				note += " Raw adamantium lies here: right click it with a Trader to carry it to Athens' Craftsman."
		"their_craftsman":
			title = "Athenian Craftsman"
			note = "Right click it with a Trader: they carry each raw ore from your mines here, at half speed. Athens' Workers refine it, and each city gets a bar of adamantium."
			rows = [_relations_row("Athens")]
		"sawmill":
			title = "Sawmill"
			note = _hands("Workers here cut wood") + " Athenian Traders buy your wood here."
			rows = [_relations_row("Athens")]
			_pact_rows(rows)
		"home":
			title = view.building_name(2)
			rows = [_hire_row(), _offering_row()]
		"port":
			title = "Port"
			note = "Where your Traders sell Grain."
			rows = [rations]
		"their_farm":
			title = "Athenian Farm"
			note = "Shut to you: you are enemies." if _flag("grain_kept") == 1 else "Your Traders buy Grain here."
			rows = [rations, _relations_row("Athens")]
			_pact_rows(rows)
		"their_workshop":
			title = "Athenian Workshop"
			var refused := _flag("arms_policy") == 2
			note = "You are enemies: Arms are smuggled through the Exchange." if refused else "An Arm costs %d Silver here." % view.arm_price(clampi(_flag("arms_policy"), 0, 1))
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
	return {"title": "The Spartan", "note": "Friendly: your people let him by and pay half again for what he brings.",
		"rows": [_relations_row("Sparta")]}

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
	var panel = view.side_panel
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
			rows = [mirror.call(panel.ship_button), mirror.call(panel.import_buttons[0]), mirror.call(panel.import_buttons[1]), mirror.call(panel.festival_button), mirror.call(panel.ore_button), mirror.call(panel.fire_button),
				_row("5  Raise the harbour fee", panel._nudge.bind(5, 10), false, "The fee is at its highest." if pct >= panel.MAX_PCT else ""),
				_row("Shift+5  Lower the harbour fee", panel._nudge.bind(5, -10), false, "The fee is at its lowest." if pct <= panel.MIN_PCT else "")]
		"trader":
			title = "Caravan"
			note = "Right click a Farm, Sawmill, post or the Exchange to send it."
			rows = [mirror.call(panel.caravan_button)]
		"guard":
			title = "Hired blades"
			rows = [mirror.call(panel.guard_button), mirror.call(panel.knife_button)]
		"their_craftsman":
			title = "Athenian Craftsman"
			note = "Right click it with a caravan: they carry each raw ore from the dock here, at half speed. Athens' Workers refine it, and you and Athens each get a bar."
			rows = [mirror.call(panel.ore_button)]
		"their_pit":
			title = "Theban Pit"
			note = "Right click it with a caravan: they take each sacred fire from the dock here. Theban Workers smelt one of their own ores over it, and your bar comes home with the caravan."
			rows = [mirror.call(panel.fire_button)]
		"exchange":
			title = "Your counter"
			rows = [mirror.call(panel.caravan_button), mirror.call(panel.guard_button), mirror.call(panel.knife_button), mirror.call(panel.festival_button)]
		_:
			return {}
	return {"title": title, "note": note, "rows": rows}
