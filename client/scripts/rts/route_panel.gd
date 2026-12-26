extends PanelContainer
## Every run the selected Traders could make on this map, with what it costs and earns (docs/features/trade-routes.md).
## It docks in the bottom right like the builder's menu; clicking a row gives the same order as right clicking the first
## place and Shift + right clicking the second. The amounts are the server's scarce economy (trade.h, athens.h); change
## them here when they change there.

const BuildMenu := preload("res://scripts/rts/build_menu.gd")
const IconText := preload("res://scripts/icon_text.gd")
const IconButton := preload("res://scripts/ui/icon_button.gd")
const ROAD_POST_M := 150.0      # road silver: 1 an arrival for each of these between two posts,
const ROAD_EXCHANGE_M := 60.0   # or between a post and the Exchange
const FARM := 7
const WORKSHOP := 8
const SAWMILL := 4
const TOOTH_FIELD := 2
const CRAFTSMAN := 10
const FORGE := 11

var view
var _grid: GridContainer
var _buttons: Array[Button] = []
var _switch: Button
var _rows: Array = []


func _ready() -> void:
	mouse_filter = Control.MOUSE_FILTER_STOP
	add_theme_stylebox_override("panel", UiKit.panel_style())
	_grid = GridContainer.new()
	_grid.columns = 3
	add_child(_grid)
	_switch = IconButton.new("J", _switch_card)
	_switch.pressed.connect(func():
		if view.athens:
			view.market_policy()
		else:
			view.rations_policy())
	_grid.add_child(_switch)
	visible = false


## Where Grain goes now, as the switch says it.
func _switch_card() -> Dictionary:
	var flags: Dictionary = view.match_state()
	var to := ("market" if int(flags.get("market_first", 0)) == 1 else "the forge") if view.athens else ("the army" if int(flags.get("rations", 0)) == 1 else "the port")
	return {"title": "Grain goes to %s (switch)" % to, "key": "Y" if view.athens else "J"}


## A route's pop-up: the run, what it pays, and the rule of the road.
func _route_card(i: int) -> Dictionary:
	if i >= _rows.size():
		return {}
	var row: Dictionary = _rows[i]
	var rule := "No port fee, and double the profit on a load." if view.is_merchants() else "Road silver: 3 Traders a city. Corinth takes a cut of sales."
	return {"title": row.title, "body": "%s\n%s" % [row.pays, rule], "why": row.why}


## The picked Traders, or none while anything else is picked with them.
func _traders() -> Array:
	var ids := []
	for id in view.selected:
		if not view.ents.has(id):
			continue
		var e = view.ents[id]
		if e.group != "unit" or not e.own or int(e.kind) != 7:
			return []
		ids.append(id)
	return ids


func _process(_dt: float) -> void:
	var ids := _traders()
	var corinth: bool = view.is_merchants()  # their counter is a side panel: this docks beside it
	visible = not ids.is_empty() and (corinth or (view.side_panel == null and view.is_scarce())) and view.cam != null  # (a counter has no wood to tell the economy by)
	if not visible:
		return
	var at := Vector2.ZERO
	for id in ids:
		at += Vector2(view.ents[id].node.position.x, view.ents[id].node.position.z)
	_rows = rows(at / ids.size())
	while _buttons.size() < _rows.size():
		var b := IconButton.new("", _route_card.bind(_buttons.size()))
		b.custom_minimum_size = Vector2(104, 52)
		b.pressed.connect(_press.bind(_buttons.size()))
		_grid.add_child(b)
		_buttons.append(b)
	for i in _buttons.size():
		var b := _buttons[i]
		b.visible = i < _rows.size()
		if not b.visible:
			continue
		var row: Dictionary = _rows[i]
		b.set_symbols(row.ends[0], row.ends[1])
		b.set_badge(row.get("earns", ""))
		b.set_blocked(row.why != "")
	var flags: Dictionary = view.match_state()
	_switch.visible = not corinth
	_switch.set_key("Y" if view.athens else "J")
	if view.athens:
		_switch.set_symbol("port" if int(flags.get("market_first", 0)) == 1 else "workshop")
	else:
		_switch.set_symbol("guard" if int(flags.get("rations", 0)) == 1 else "port")
	reset_size()
	BuildMenu.dock(self, view)


static func _place(kind: String, name: String) -> String:
	return "%s %s" % [IconText.icon(kind), name]


static func _nearest(spots: Array, at: Vector2) -> Variant:
	var best = null
	for p: Vector2 in spots:
		if best == null or p.distance_squared_to(at) < best.distance_squared_to(at):
			best = p
	return best


## Positions of our or the other city's buildings of one kind.
func _built(kind: int, own: bool) -> Array:
	var out := []
	for id in view.ents:
		var e = view.ents[id]
		if e.group in ["field", "sawmill"] and int(e.kind) == kind and e.own == own and not e.get("building", false) \
				and not (view.is_merchants() and view._at_war(view._side_of(e))):
			out.append(Vector2(e.node.position.x, e.node.position.z))
	return out


## The pair that pays most (then is nearest to the Trader): a post and, from `others`, the other end.
static func _best_road(posts: Array, others: Array, step: float, at: Vector2) -> Array:
	var best := []
	var best_pay := -1
	var best_d := 1e18
	for a: Vector2 in posts:
		for b: Vector2 in others:
			if a == b:
				continue
			var pay := int(a.distance_to(b) / step)
			var d := at.distance_to(a)
			if pay > best_pay or (pay == best_pay and d < best_d):
				best = [a, b]
				best_pay = pay
				best_d = d
	return best


## The two places in a title ("<symbol> name → <symbol> name"), and which way the run goes.
static func _ends(title: String) -> Array:
	var arrow := "↔" if "↔" in title else "→"
	var sides := title.split(" %s " % arrow)
	return [sides[0].left(1), arrow + sides[1].left(1)]


static func _row(title: String, pays: String, a: Variant, b: Variant, why: String = "") -> Dictionary:
	if why == "" and (a == null or b == null):
		why = "Nothing to run it between yet."
	return {"title": title, "ends": _ends(title), "pays": pays, "a": a, "b": b, "why": why}


## Each row: what it says, and the two places (the first is where the load comes from).
func rows(at: Vector2) -> Array:
	var world: Dictionary = view._world
	var posts := []
	for o in world.get("objectives", []):
		if int(o[1]) == 4:
			posts.append(Vector2(float(o[2]), float(o[3])))
	var port = null
	var shop = null
	if world.get("port", null) is Dictionary:
		port = Vector2(float(world.port.x), float(world.port.y))
	if world.get("shop", null) is Dictionary:
		shop = Vector2(float(world.shop.x), float(world.shop.y))
	var post = _nearest(posts, at)
	var p := _place("post", "Trade post")
	var dock := _place("port", "Port")
	var market := _place("exchange", "Exchange")
	if view.is_merchants():
		return [
			_row("%s → %s" % [_place("farm", "Athenian Farm"), dock], "grain: pay 1 silver each, get 3 silver", _nearest(_built(FARM, false), at), port),
			_row("%s → %s" % [_place("sawmill", "Theban Sawmill"), dock], "timber: pay 1 silver a wood, get 3 silver", _nearest(_built(SAWMILL, false), at), port, _refused(2)),
			_row("%s → %s" % [p, dock], "goods: pay 1 silver each, get 3 silver", post, port),
			_row("%s → %s" % [market, dock], "goods the Spartan sold you, get 3 silver", shop, port),
			_ore_row(dock, port, at),
			_fire_row(dock, port, at),
		]
	var out := [_row("%s → %s" % [p, dock], "goods: pay 1 silver each, get 2 silver", post, port)]
	var road := _best_road(posts, posts, ROAD_POST_M, at)
	var pay := int((road[0] as Vector2).distance_to(road[1]) / ROAD_POST_M) if road else 0
	out.append(_row("%s ↔ %s" % [p, p], "free +%d silver each arrival; goods still trade" % pay, road[0] if road else null, road[1] if road else null,
			"These posts are too close to pay." if road and pay <= 0 else ""))
	if pay > 0:
		out[out.size() - 1]["earns"] = "+%d" % pay
	road = _best_road(posts, [shop] if shop != null else [], ROAD_EXCHANGE_M, at)
	pay = int((road[0] as Vector2).distance_to(road[1]) / ROAD_EXCHANGE_M) if road else 0
	out.append(_row("%s ↔ %s" % [p, market], "free +%d silver each arrival; the Spartan crosses it" % pay, road[0] if road else null, road[1] if road else null))
	if pay > 0:
		out[out.size() - 1]["earns"] = "+%d" % pay
	out.append(_row("%s → %s" % [market, dock], "goods the Spartan sold: pay 1 silver, get 2 silver", shop, port))
	var war := "Shut: the two cities are at war." if _at_war() else ""
	if view.athens:
		var farm = _nearest(_built(FARM, true), at)
		out.append(_row("%s → %s" % [_place("farm", "Your Farm"), dock], "free grain, get 2.5 silver each; 4 grain are 5 kleos", farm, port))
		out.append(_row("%s → %s" % [_place("farm", "Your Farm"), _place("workshop", "Workshop")], "2 grain make 1 Arm (2 with timber)", farm, _nearest(_built(WORKSHOP, true), at)))
		out.append(_row("%s → %s" % [_place("sawmill", "Theban Sawmill"), _place("workshop", "Workshop")], "pay 1 silver a wood; doubles the Arms",
				_nearest(_built(SAWMILL, false), at), _nearest(_built(WORKSHOP, true), at), war if war != "" else _refused(1)))
	else:
		var farm = _nearest(_built(FARM, false), at)
		out.append(_row("%s → %s" % [_place("farm", "Athenian Farm"), dock], "grain: pay 1 silver each, get 2 silver", farm, port, war))
		out.append(_row("%s → %s" % [_place("farm", "Athenian Farm"), _place("home", "Your army")], "pay 1 silver a grain; it heals your units", farm, _nearest(_built(TOOTH_FIELD, true), at), war))
		var mine = null
		for id in view.ents:
			if view.ents[id].group == "node" and view.ents[id].get("ore", false):
				mine = Vector2(view.ents[id].node.position.x, view.ents[id].node.position.z)
		var shops := _built(WORKSHOP, false)
		out.append(_row("%s → %s" % [_place("sawmill", "Your Sawmill"), _place("workshop", "Athenian Workshop")], "your spare wood: Athens pay 1 silver each",
				_nearest(_built(SAWMILL, true), at), _nearest(shops, at), war if war != "" else ("Athens have no Workshop yet." if shops.is_empty() else "")))
		if mine != null or not _built(CRAFTSMAN, false).is_empty():  # nothing to say before there is either
			out.append(_ore_row("Your mines", mine, at))
	return out


## The fire run, likewise one order, onto the Theban forge.
func _fire_row(from: String, source: Variant, at: Vector2) -> Dictionary:
	var forge = _nearest(_built(FORGE, false), at)
	var row := _row("%s → Theban forge" % from, "the sacred fire: a bar each for every ore smelted, and yours must be carried home", forge, forge, "Thebes have no forge yet." if forge == null else "")
	row["one"] = true
	return row


## The ore run is one order, onto the Craftsman: the Trader finds the ore itself and waits when there is none.
func _ore_row(from: String, source: Variant, at: Vector2) -> Dictionary:
	var shop = _nearest(_built(CRAFTSMAN, false), at)
	var why := "Athens have no Craftsman yet." if shop == null else ""
	if why == "" and not view.is_merchants() and _at_war():
		why = "Shut: the two cities are at war."
	var pays := "raw ore you paid for: a bar for you, one for Athens"
	if not view.is_merchants():
		pays = "a bar of adamantium for each city" if source != null else "a bar for each city; none dug up yet, so it waits"
	var row := _row("%s → Athenian Craftsman" % from, pays, shop, shop, why)
	row["one"] = true
	return row


## Why timber cannot be bought: Thebes refuse this side (bit 1 Athens, 2 Corinth).
func _refused(bit: int) -> String:
	return "Thebes will not sell you timber." if int(view.match_state().get("timber_barred", 0)) & bit != 0 else ""


func _at_war() -> bool:
	return view._at_war(2 if view.athens else 8)  # (schema.h: Thebes 2, Athens 8)


func _press(i: int) -> void:
	if i >= _rows.size() or _rows[i].why != "":
		return
	var row: Dictionary = _rows[i]
	var ids := _traders().slice(0, 64)
	if row.get("one", false):
		view.net.send_command({"t": "cmd", "type": "move", "units": ids, "x": row.b.x, "y": row.b.y})
		view.hud.toast("Route set: %s" % row.title)
		return
	# Feeding a forge must name it second; for the rest, naming the source second sends the Trader there first.
	var first: Vector2 = row.b
	var second: Vector2 = row.a
	if view.athens and "Farm" in row.title and "Workshop" in row.title:
		first = row.a
		second = row.b
	view.net.send_command({"t": "cmd", "type": "move", "units": ids, "x": first.x, "y": first.y})
	view.net.send_command({"t": "cmd", "type": "move", "units": ids, "x": second.x, "y": second.y, "then": 1})
	view.hud.toast("Route set: %s" % row.title)
