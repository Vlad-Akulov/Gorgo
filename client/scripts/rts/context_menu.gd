extends PanelContainer
## Click the thing a trade choice belongs to (a Sawmill, a Farm, a Workshop, a Trader, the port, a guard) and its
## choices pop up in the bottom right corner, in the same style as the builder's menu. Each button does what its key does; the server
## still decides. view.inspected says what was clicked (rts_view.gd).

const Scenery := preload("res://scripts/scenery.gd")
const BuildMenu := preload("res://scripts/rts/build_menu.gd")
const IconButton := preload("res://scripts/ui/icon_button.gd")
const Holy := preload("res://scripts/holy.gd")
## The symbol of the thing clicked, on the tile that says what it is.
const PLACE_SYMBOLS := {"mine": "silver", "their_craftsman": "adamant", "sawmill": "sawmill", "home": "home", "port": "port", "their_farm": "farm",
	"their_workshop": "workshop", "exchange": "exchange", "guard": "guard", "spartan": "swords", "blade": "guard", "farm": "farm", "workshop": "workshop",
	"craftsman": "adamant", "shrine": "temple", "beacon": "offering", "stone": "comet", "their_sawmill": "sawmill", "scenery": "home", "forge": "offering", "their_forge": "offering", "library": "temple", "trader": "goods"}
const HIRE_COST := 12    # what a city pays for a mercenary (apply_scarce in economy.cpp; only that economy hires)
const KNIFE_COST := 7    # and for a cutthroat
const POACH_PREMIUM := 4   # on top, to take one of Corinth's own
const POACH_REACH := 15.0
const MAX_HIRED := 2

var view
var _grid: GridContainer
var _about_tile: Button  # what was clicked: its pop-up says what it does; its number is the hands at work there
var _buttons: Array[Button] = []
var _rows: Array = []
var _about := {}


func _ready() -> void:
	mouse_filter = Control.MOUSE_FILTER_STOP
	add_theme_stylebox_override("panel", UiKit.panel_style())
	_grid = GridContainer.new()
	_grid.columns = 4
	add_child(_grid)
	_about_tile = IconButton.new("", func() -> Dictionary: return _about)
	_about_tile.flat = true
	_grid.add_child(_about_tile)
	visible = false


func _process(_dt: float) -> void:
	var at = view.inspected_at()
	var page := {} if at == null or view.build_mode else _holy(str(view.inspected.what)) if str(view.inspected.what) in ["shrine", "beacon", "stone", "scenery"] else _page(str(view.inspected.what))
	visible = not page.is_empty() and view.cam != null
	if not visible:
		return
	_rows = page.rows
	_about = {"title": page.title, "body": page.note, "cost": page.get("cost", [])}
	_about_tile.set_symbol(page.get("symbol", PLACE_SYMBOLS.get(str(view.inspected.what), "home")))
	_about_tile.set_badge(str(page.get("count", "")))
	while _buttons.size() < _rows.size():
		var b := IconButton.new("", _card.bind(_buttons.size()))
		b.pressed.connect(_press.bind(_buttons.size()))
		_grid.add_child(b)
		_buttons.append(b)
	for i in _buttons.size():
		var b := _buttons[i]
		b.visible = i < _rows.size()
		if not b.visible:
			continue
		var row: Dictionary = _rows[i]
		b.set_key(row.key)
		b.set_symbol(row.symbol)
		b.set_badge(row.badge)
		b.set_blocked(str(row.why) != "")
		b.self_modulate = row.get("tint", Color(0.5, 1.9, 0.6) if row.current else Color.WHITE)  # the choice in force
	reset_size()
	BuildMenu.dock(self, view)


func _card(i: int) -> Dictionary:
	if i >= _rows.size():
		return {}
	var row: Dictionary = _rows[i]
	if row.has("card"):  # an order with a price and words of its own
		return row.card.call()
	return {"title": row.title, "key": row.key, "body": "This is how it stands now." if row.current else "", "why": row.why}


func _press(i: int) -> void:
	_rows[i].call.call()


## `text` is "KEY  what it does", as the help page names it.
func _row(symbol: String, text: String, call: Callable, current: bool = false, why: String = "", badge: String = "") -> Dictionary:
	var parts := text.split("  ", true, 1)
	return {"symbol": symbol, "key": parts[0] if parts.size() > 1 else "", "title": parts[parts.size() - 1], "call": call, "current": current, "why": why, "badge": badge}


func _page(what: String) -> Dictionary:
	if view.side_panel != null:
		return _merchants(what)
	if not view.is_scarce():
		return {}
	if what == "blade":
		return _blade()
	if what == "library":
		return _library()
	return _athens(what) if view.athens else _thebes(what)


func _flag(name: String) -> int:
	return int(view.match_state().get(name, 0))


func _grain_row() -> Dictionary:  # Athens: where its Grain goes
	var market := _flag("market_first") == 1
	return _row("port" if market else "workshop", "Y  Grain goes to %s (switch)" % ("market" if market else "the forge"), view.market_policy)


## Thebes, at a Sawmill: may this side buy our timber? Green while they may, red once refused. `act` sells, act + 1 refuses.
func _timber_row(who: String, act: int, bit: int) -> Dictionary:
	var shut := _flag("timber_barred") & bit != 0
	var row := _row("wood", "Sell timber to %s: %s (switch)" % [who, "NO" if shut else "yes"], view.timber_sales.bind(act if shut else act + 1), false, "", who.left(3))
	row["tint"] = Color(1.9, 0.6, 0.5) if shut else Color(0.5, 1.9, 0.6)
	var about := {"title": "%s %s buy your timber" % [who, "cannot" if shut else "may"], "body": "Click to %s. It covers all your Sawmills and makes nobody your enemy." % ("sell to them again" if shut else "stop selling to them")}
	row["card"] = func() -> Dictionary: return about
	return row


## Opens the relations panel: who may trade here and who is attacked.
func _relations_row(about: String) -> Dictionary:
	return _row("flag", "`  Relations: %s" % about, view.relations.open)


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
	return _row("swords" if knife else "guard", "%s (%d Silver), you have %d of %d" % [label, cost, have, MAX_HIRED], view.hire_guard.bind(knife), false, why, "%d/%d" % [have, MAX_HIRED])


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
			"rows": [_row("silver", "Pay them over (%d Silver)" % cost, view.poach.bind(id), false, why, str(cost)), _relations_row("Corinth")]}


func _offering_row() -> Dictionary:
	var me: Dictionary = view.me()
	var rest := int((view.delphi_rests_until - Time.get_ticks_msec()) / 1000.0)
	var why := ""
	if rest > 0:
		why = "Delphi is ready again in %d s." % rest
	elif int(me.get("bronze", 0)) < 25:
		why = "Needs 25 Silver, you have %d." % int(me.get("bronze", 0))
	elif not view.athens and int(me.get("arms", 0)) < 4:
		why = "Needs 4 Arms from Athens."
	var row := _row("offering", "P  Offering at Delphi: 10 Kleos", view.make_offering, false, why)
	var goods := ["wood", 3, false] if view.athens else ["arms", 4, int(me.get("arms", 0)) < 4]
	var about := {"title": "Offering at Delphi", "key": row.key, "why": why, "cost": [["silver", 25, int(me.get("bronze", 0)) < 25], goods],
		"body": "10 Kleos at once. %s Delphi then rests for two minutes." % ("The timber is taken from your Workshops." if view.athens else "The Arms come from Athens.")}
	row.card = func() -> Dictionary: return about
	return row


func _pact_rows(rows: Array) -> void:
	var b: Button = view.hud.pact_button
	if b.visible:
		rows.append(_row("pact", "O  Sign the pact between the cities", view.sign_pact, false, "Open your side of the delivery first." if b.disabled else ""))


## "Workers 2/3. ..." for the yard or mine that was clicked.
func _hands(what: String) -> String:
	var id := int(view.inspected.get("id", 0))
	if not view.ents.has(id):
		return what + "."
	var next := " Right click here with Workers." if view.job_hands(id) == 0 else ""
	return "Workers %d/%d. %s.%s" % [view.job_hands(id), view.WORKER_ROOM, what, next]


## The number on the tile: hands at work where hands are counted.
func _count(what: String) -> String:
	var id := int(view.inspected.get("id", 0))
	return "%d/%d" % [view.job_hands(id), view.WORKER_ROOM] if what in ["farm", "mine", "sawmill", "craftsman", "forge"] and view.ents.has(id) else ""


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
		return text + "No raw ore: waiting on a Theban Trader or a Corinthian chariot to bring one."
	text += "%d raw ore waiting, %d%% refined." % [ore, int(e.progress)]
	if hands == 0:
		text += " Right click here with Workers to refine it."
	return text


## Q on the forge: the wish Corinth see. It stands until they order a fire, and can be taken back.
func _ask_fire_row() -> Dictionary:
	var me: Dictionary = view.me()
	var asked := int(me.get("fire_asked", 0)) != 0
	var coming := false
	for k in ["fire_left", "fire_dock", "fire_due", "fire_road"]:
		coming = coming or int(me.get(k, 0)) > 0
	var text := "Q  Take back your asking" if asked else "Q  Ask Corinth for the sacred fire"
	return _row("offering", text, view.ask_fire, asked, "One is on its way or burning already." if coming and not asked else "", "?" if asked else "")


## What the forge holds and how long its fire has, or who is bringing one.
func _forge_note() -> String:
	var id := int(view.inspected.get("id", 0))
	if not view.ents.has(id):
		return ""
	var e = view.ents[id]
	var me: Dictionary = view.me()
	var ore := int(e.get("stock", 0))
	var text := "Raw ore stored: %d. " % ore
	if int(me.get("fire_asked", 0)) != 0:
		text += "You have asked Corinth for the fire. "
	var left := int(me.get("fire_left", 0))
	if left > 0:
		text += "The sacred fire burns for %d:%02d more" % [left / 60, left % 60]
		text += ", this ore %d%% smelted." % int(e.progress) if ore > 0 else ": nothing stored to smelt."
	elif int(me.get("fire_road", 0)) > 0:
		text += "Corinth's chariot is bringing the sacred fire."
	elif int(me.get("fire_due", 0)) > 0 or int(me.get("fire_dock", 0)) > 0:
		text += "Corinth has bought the sacred fire; it is not on its way here yet."
	else:
		text += "No fire: Q asks Corinth for it. Right click here with a Trader: they fetch each ore from your mines."
	if ore > 0 and view.job_hands(id) == 0:
		text += " Right click here with Workers to smelt."
	return "Workers %d/%d. " % [view.job_hands(id), view.WORKER_ROOM] + text


## The Library: what only the city as a whole can order. Thebes' doctrines, Athens' price of Arms and their Grain.
func _library() -> Dictionary:
	var rows := []
	var me: Dictionary = view.me()
	var hud = view.hud
	if view.athens:
		var held := clampi(int(me.get("doctrine", 0)), 0, 2)
		for d: Dictionary in hud.STRATAGEMS:
			var id: int = d.id
			var badge := "%ds" % hud.doctrine_left() if id == held else str(d.silver if int(d.silver) > 0 else "")
			var row := _row(d.symbol, "%s  %s" % [d.key, d.name], view.stratagem.bind(id), id == held, str(hud.stratagem_card(id).why), badge)
			row["card"] = hud.stratagem_card.bind(id)
			rows.append(row)
		return {"title": "Library", "note": "Stratagems, one at a time; each holds for 60 s, then the Assembly rests.", "rows": rows}
	var active := clampi(int(me.get("doctrine", 0)), 0, 5)
	var advised := clampi(int(me.get("threat", 0)), 0, 5)
	for d: Dictionary in hud.DOCTRINES:
		var id: int = d.id
		var why: String = str(hud.doctrine_card(id).why)
		var row := _row(str(d.name).to_lower(), "%s  %s" % [d.key, d.name], view.doctrine.bind(id), id == active, why, "%ds" % hud.doctrine_left() if id == active else "2")
		row["card"] = hud.doctrine_card.bind(id)
		if active == 0 and id == advised:
			row["tint"] = Color(1.9, 1.5, 0.45)  # the Scouts' advice
		rows.append(row)
	return {"title": "Library", "note": "A doctrine costs 2 Arms and holds for 60 s. The one the Scouts advise glows gold.", "rows": rows}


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
			note = "A Trader brings Farm Grain: 2 make an Arm, and each Pikeman (4) takes one. What Thebes pay:"
			var policy := clampi(_flag("arms_policy"), 0, 2)
			for act in [1, 2]:
				var price := _row("arms", "%s  Arms" % ("Z" if act == 1 else "X"), view.arms_policy.bind(act), act - 1 == policy, "", str(view.arm_price(act - 1)))
				price["card"] = view.hud.price_card.bind(act)
				rows.append(price)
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
			note = "Thebes will not sell you timber." if _flag("timber_barred") & 1 else "Right-click here with a Trader to buy timber while you are at peace: it doubles a Workshop's Arms."
			rows = [_relations_row("Thebes")]
		"spartan":
			return _spartan()
		_:
			return {}
	return {"title": title, "note": note, "rows": rows, "count": _count(what)}


func _thebes(what: String) -> Dictionary:
	var rows := []
	var note := ""
	var title := ""
	var rations := _row("guard" if _flag("rations") == 1 else "port", "J  Grain goes to %s (switch)" % ("the army" if _flag("rations") == 1 else "the port"), view.rations_policy)
	match what:
		"mine":
			title = "Mine"
			note = _hands("Workers here add silver")
			var here = view.ents.get(int(view.inspected.get("id", 0)), null)
			if here != null and here.get("ore", false):
				note += " Raw adamantium lies here: right click it with a Trader to carry it to your forge (or Athens' Craftsman)."
		"forge":
			title = "Cracked forge"
			note = _forge_note()
			rows = [_ask_fire_row()]
		"their_craftsman":
			title = "Athenian Craftsman"
			note = "Right click it with a Trader: they carry each raw ore from your mines here, at half speed. Athens' Workers refine it, and each city gets a bar of adamantium."
			rows = [_relations_row("Athens")]
		"sawmill":
			title = "Sawmill"
			note = _hands("Workers here cut wood") + " Athenian Traders buy your wood here, or right click with your own Trader to carry it to them."
			rows = []
			for buyer in [[Net.FACTION_ATHENS, "Athens", 38, 1], [Net.FACTION_MERCHANTS, "Corinth", 40, 2]]:
				if RelationsMenu.stance_of(view.match_state(), Net.FACTION_THEBES, buyer[0]) >= 0:
					rows.append(_timber_row(buyer[1], buyer[2], buyer[3]))
			rows.append(_relations_row("Athens"))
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
			note = "You are enemies: Arms are smuggled through the Exchange." if refused else "An Arm costs %d Silver here. A Trader sent here brings your spare wood to sell." % view.arm_price(clampi(_flag("arms_policy"), 0, 1))
			rows = [_row("arms", "H  Send a unit for Arms", _send_unit.bind(view.send_to_workshop), false, "" if _runner() != 0 else "You have no fighter to send.")]
			_pact_rows(rows)
		"exchange":
			title = "Corinthian Exchange"
			note = "The shop opens while a unit of yours stands here."
			rows = [_row("exchange", "G  Send a unit", _send_unit.bind(view.send_to_shop), false, "" if _runner() != 0 else "You have no fighter to send.")]
		"guard":
			title = "Guard"
			rows = [_hire_row()]
		"spartan":
			return _spartan()
		_:
			return {}
	return {"title": title, "note": note, "rows": rows, "count": _count(what)}


## Shrines, watch-fires and riddle stones: what they are to the seat looking.
func _holy(what: String) -> Dictionary:
	var me: int = 4 if view.is_merchants() else (3 if view.athens else 2)
	var title := ""
	var note := ""
	var cost: Array = []
	var symbol: String = PLACE_SYMBOLS[what]
	match what:
		"shrine":
			var god := int(view.inspected.get("god", 0))
			title = "Shrine of %s" % Holy.god(god)
			symbol = ["swords", "guard", "health", "march", "bow"][clampi(god, 0, 4)]  # Holy.GODS, by what each gives
			cost = [[{2: "wood", 3: "grain", 4: "silver"}[me], {2: 3, 3: 4, 4: 6}[me], false]]
			note = "Right click it with a Trader to offer %s. You get 1 Kleos, and for a minute %s. The Spartan claims it by standing here." % [Holy.OFFERINGS[me], Holy.gift(god)]
		"scenery":
			var kind := int(view.inspected.get("kind", 0))
			title = Scenery.TITLES[kind]
			note = Scenery.what(kind, me)
			symbol = ["home", "flag", "offering", "guard", "goods", "goods", "offering"][clampi(kind, 0, 6)]  # village, tower, temple ruin, gate, mouth
		"beacon":
			title = "Watch-fire"
			note = "Four of your fighters light it: silver and Kleos, and monsters leave your people by it alone. With all three lit only you earn Kleos." if me == 2 else "Stand a fighter here to put it out (%s). With all three lit only Thebes earn Kleos." % ("2 more Kleos, sung in Athens" if me == 3 else "you sell the ash for 8 Silver")
		"stone":
			var n := int(view.inspected.get("order", 1))
			title = "Riddle stone %d" % n
			note = "Walk one of yours onto stones 1, 2, 3 in turn. Anyone may light the next, and whoever lights the third wins %s." % Holy.answer(int(view.inspected.get("answer", 0)))
			if int(view.inspected.get("answer", 0)) == 0:
				note += " For you: %s." % Holy.HOARDS[me]
	return {"title": title, "note": note, "rows": [], "cost": cost, "symbol": symbol}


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
	var mirror := func(symbol: String, b: Button) -> Dictionary:
		return _row(symbol, str(b.get_meta("label", "")), func(): b.pressed.emit(), false, str(b.get_meta("why", "")))
	var title := ""
	var note := ""
	var rows := []
	match what:
		"their_sawmill":
			title = "Theban Sawmill"
			note = "Thebes will not sell you timber." if _flag("timber_barred") & 2 else "Right click it with a chariot: they buy timber here and sell it at the port."
		"port":
			title = "Port"
			var pct := int(view.me().get("harbour_price", 100))
			note = "The cities pay a harbour fee here: now %d%%." % pct
			rows = [mirror.call("port", panel.ship_button), mirror.call("arms", panel.import_buttons[0]), mirror.call("wood", panel.import_buttons[1]), mirror.call("kleos", panel.festival_button), mirror.call("adamant", panel.ore_button), mirror.call("offering", panel.fire_button),
				_row("port", "5  Raise the harbour fee", panel._nudge.bind(5, 10), false, "The fee is at its highest." if pct >= panel.MAX_PCT else "", "+"),
				_row("port", "Shift+5  Lower the harbour fee", panel._nudge.bind(5, -10), false, "The fee is at its lowest." if pct <= panel.MIN_PCT else "", "-")]
		"trader":
			title = "Chariot"
			note = "Right click a Farm, Sawmill, post or the Exchange to send it."
			rows = [mirror.call("goods", panel.caravan_button)]
		"guard":
			title = "Hired blades"
			rows = [mirror.call("guard", panel.guard_button), mirror.call("swords", panel.knife_button)]
		"their_craftsman":
			title = "Athenian Craftsman"
			note = "Right click it with a chariot: they carry each raw ore from the dock here, at half speed. Athens' Workers refine it, and you and Athens each get a bar."
			rows = [mirror.call("adamant", panel.ore_button)]
		"their_forge":
			title = "Theban forge"
			note = "Right click it with a chariot: they take each sacred fire from the dock here. Theban Workers smelt their stored ore over it, and your bars come home with the chariot when it goes out."
			rows = [mirror.call("offering", panel.fire_button)]
		"exchange":
			title = "Your counter"
			rows = [mirror.call("goods", panel.caravan_button), mirror.call("guard", panel.guard_button), mirror.call("swords", panel.knife_button), mirror.call("kleos", panel.festival_button)]
		_:
			return {}
	return {"title": title, "note": note, "rows": rows, "count": _count(what)}
