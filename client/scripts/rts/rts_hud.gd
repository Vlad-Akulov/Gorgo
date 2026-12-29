extends CanvasLayer
# Heads-up display for the Theban view: resources, score, clock, the tooth
# field panel (sow buttons, queue), selection summary, minimap, selection box.

const MinimapScript := preload("res://scripts/rts/rts_minimap.gd")
const IconText := preload("res://scripts/icon_text.gd")
const IconButton := preload("res://scripts/ui/icon_button.gd")
const Portraits := preload("res://scripts/ui/portraits.gd")
## What a troop is for, as its pop-up says it.
const TROOP_HELP := {
	1: "Cheap, light fighter.",
	2: "Spearman: the shield stops what is thrown at its front.",
	3: "Heavy champion, soft at the back.",
	4: "Works mines, fields and building sites where you send them.",
	5: "Ranged: fights from behind the others.",
	6: "Drummer: troops near it move faster.",
	7: "Carries goods along the route you set.",
	9: "Pikeman: a very long spear, no shield wall. Costs an Arm.",
	10: "Siege machine that shoots heavy bolts.",
	12: "Throws a field that slows enemies standing in it. No shield or dodge stops it. No blow of his own.",
}
const SHOP_SYMBOLS := {11: "phalanx", 12: "guard", 13: "march", 14: "plates"}
const SHOP_HELP := {11: "Lets you raise Shieldwalls.", 12: "Lets you raise Brutes.", 13: "Your troops march faster, level by level.", 14: "Your troops take less damage, level by level."}
const DOCTRINES := [
	{"id": 1, "name": "Phalanx", "key": "Z", "what": "60 s: the hero deals 35% less damage to your units."},
	{"id": 2, "name": "Sappers", "key": "X", "what": "60 s: your units wreck Spartan Standards more than twice as fast."},
	{"id": 3, "name": "Hounds", "key": "C", "what": "60 s: your units move 30% faster."},
	{"id": 4, "name": "First Fruits", "key": "T", "what": "Lifts the Gods' bad harvest and holds it off for 60 s."},
	{"id": 5, "name": "Smugglers", "key": "R", "what": "60 s: no Corinthian markup, raised port fee or boycott on Thebes."},
]
# What the scouts see the rival doing; index = the threat, which is also the id of the doctrine that answers it.
const THREATS := ["All quiet. No rival needs answering.", "The hero is cutting your soldiers down.", "The hero has planted a Standard: it earns him Kleos.",
	"The hero is raiding your mines.", "The Gods have cursed your harvest.", "Corinth is charging you more."]
# Athens' stratagems (athens.h: 6, 7, 8), at their Library; one at a time, as the doctrines are.
const STRATAGEMS := [
	{"id": 1, "name": "Megarian Decree", "key": "Z", "symbol": "no", "silver": 8,
		"what": "60 s: Corinth's chariots and ships cannot use the port, and your sales there pay them no fee."},
	{"id": 2, "name": "Public Porters", "key": "X", "symbol": "grain", "silver": 5,
		"what": "60 s: Grain carries itself from your Farms to your Workshops (or to market), so your Traders are free."},
	{"id": 3, "name": "Arms Convoy", "key": "C", "symbol": "march", "silver": 0,
		"what": "At once: your Workshops send Thebes the Arms they lack for a doctrine, and Thebes pay your price."},
]
const DOCTRINE_S := 60
const REST_S := 25
const SOW_ATHENS := [
	{"kind": 4, "name": "Worker", "cost": 12, "key": "1"},
	{"kind": 7, "name": "Trader", "cost": 25, "key": "2"},
	{"kind": 5, "name": "Slinger", "cost": 40, "key": "3"},
	{"kind": 9, "name": "Pikeman", "cost": 70, "key": "4"},
	{"kind": 3, "name": "Champion", "cost": 0, "key": "5"},
	{"kind": 12, "name": "Priest", "cost": 80, "key": "6"},
]
const SOW := [
	{"kind": 1, "name": "Runner", "cost": 15, "key": "1"},
	{"kind": 2, "name": "Shieldwall", "cost": 30, "key": "2"},
	{"kind": 3, "name": "Brute", "cost": 60, "key": "3"},
	{"kind": 4, "name": "Worker", "cost": 12, "key": "4"},
	{"kind": 5, "name": "Slinger", "cost": 40, "key": "5"},
	{"kind": 6, "name": "Drummer", "cost": 70, "key": "6"},
	{"kind": 7, "name": "Trader", "cost": 25, "key": "7"},
	{"kind": 10, "name": "Ballista", "cost": 80, "key": "8"},
]

const SOLDIER_ORDERS := [
	["attack_move", "A", "Attack-move", "Click a spot: they march there and fight whatever they meet on the way."],
	["hold", "E", "Hold position", "They stand exactly here and strike only what comes within reach. Nothing draws them off."],
	["defend", "D", "Defend area", "Click a spot: they go there, fight anything that comes near it, never go far from it, and walk back."],
	["stop", "S", "Stop", "Drop their orders. With no order a soldier goes a few steps after a near enemy, then walks back."],
]
var view
var bronze_label: Label
var hire_button: Button
var rations_button: Button
var _minimap_frame: PanelContainer
var _refresh_in := 0.0
var _shown := ""  # the selection and order mode the panel was last drawn for
var pop_label: Label
var score_label: Label
var clock_label: Label
var banner: Label
var idle_button: Button
var order_row: HBoxContainer   # the soldiers' orders, up while any are picked
var order_buttons := {}        # "attack_move", "hold", "defend", "stop" -> IconButton
var order_label: Label         # what the picked soldiers are doing
var info_label: Label
var hint_label: Label
const HIRE_HELP := "Pay Corinth for a guard of your own (two at most). They take no room under your population cap: right click a Trader to have them walk with it."
var sow_hint: Label     # says what the panel is for, and why a button is greyed out
var shop_row: Control   # the shop buttons, shown only while a unit stands at the shop
var scoring_tile: Button  # Thebes: what earns Kleos besides hunting, and how much it has
var trade_tile: Button    # both cities: the pact between them and what is on the road
var fire_tile: Button     # Thebes and Corinth: ore waiting in the forge, and the sacred fire for it
var _fire_text := ""
var _scoring_text := ""
var _trade_text := ""
var pact_button: Button
var loan_button: Button  # Corinth's loan: shown while one is offered or owed
var _age := 0.0
var alarm_label: Label
var _alarm_time := 0.0
var toast_label: Label
var field_label: Label
var field_bar: ProgressBar
var sow_buttons := {}
var build_button: Button
var house_buttons := {}  # building kind -> button (tiered economy)
var doctrine_buttons := {}
var forge_button: Button   # Athens: Grain to the forge or to market
var policy_buttons: Array[Button] = []  # Athens: the price of Arms to Thebes
var _doctrine_seen := 0
var _doctrine_since := 0
var _resting_since := 0
var _was_resting := false
var shop_label: Label
var _shop_info := {}  # item id -> {cost, why}, as of the last refresh
var _pact_shut := ""
var _threat_seen := 0
var shop_buttons := {}
var minimap
var bottom_panel: Control  # the Theban order panel (hidden for the Gods)
var box_layer: Control
var _column: VBoxContainer  # the bottom panel's rows
var _city: VBoxContainer    # the city's orders, put away while a building is picked
var _city_row: HBoxContainer  # ...and its row of symbols, put away while soldiers are picked too
var _sends: Array[Button] = []  # Thebes' H and G send the picked units somewhere: they stay with the soldiers' orders
var _toast_time := 0.0
var _panel_bg_style: StyleBoxFlat

func _ready() -> void:
	layer = 10
	_panel_bg_style = UiKit.panel_style()

	# Top bar (the standard layout: purse, score, clock)
	bronze_label = _label("Silver 0", 19, Color(0.95, 0.75, 0.3))
	pop_label = _label("Pop 0/80", 22, Color(0.85, 0.9, 1))
	score_label = _label("Kleos", 20, Color(1, 1, 1))
	clock_label = _label("10:00", 22, Color(0.9, 0.9, 1))
	var purse := HBoxContainer.new()
	purse.add_theme_constant_override("separation", 24)
	purse.add_child(bronze_label)
	purse.add_child(pop_label)
	add_child(UiKit.top_bar(purse, score_label, clock_label))

	banner = _label("", 54, Color(1, 0.9, 0.5))
	banner.set_anchors_preset(Control.PRESET_CENTER_TOP)
	banner.position.y = 120
	banner.horizontal_alignment = HORIZONTAL_ALIGNMENT_CENTER
	banner.add_theme_color_override("font_outline_color", Color.BLACK)
	banner.add_theme_constant_override("outline_size", 8)
	add_child(banner)

	toast_label = _label("", 20, Color(1, 0.6, 0.5))
	toast_label.set_anchors_preset(Control.PRESET_CENTER_BOTTOM)
	toast_label.position = Vector2(-120, -275)
	toast_label.add_theme_color_override("font_outline_color", Color(0.05, 0.03, 0.08))  # readable on the pale ground
	toast_label.add_theme_constant_override("outline_size", 6)
	add_child(toast_label)

	# Attacks get their own line above the toast, so no other message can wipe the warning
	alarm_label = _label("", 22, Color(1, 0.4, 0.3))
	alarm_label.add_theme_color_override("font_outline_color", Color(0.05, 0.03, 0.08))
	alarm_label.add_theme_constant_override("outline_size", 8)
	add_child(alarm_label)


	# Top left, two symbols: what Thebes score by standing still, and the pact between the cities.
	var corner := HBoxContainer.new()
	corner.position = Vector2(10, 52)
	corner.mouse_filter = Control.MOUSE_FILTER_IGNORE
	add_child(corner)
	scoring_tile = IconButton.new("", func(): return {"title": "Standing Kleos", "body": _scoring_text})
	scoring_tile.set_symbol("kleos")
	scoring_tile.visible = false
	corner.add_child(scoring_tile)
	trade_tile = IconButton.new("", func(): return {"title": "Pact between the cities", "body": _trade_text})
	trade_tile.set_symbol("pact")
	trade_tile.visible = false
	corner.add_child(trade_tile)
	fire_tile = IconButton.new("", func(): return {"title": "Sacred fire", "body": _fire_text})
	fire_tile.set_symbol("offering")
	fire_tile.visible = false
	corner.add_child(fire_tile)
	for tile: Control in [scoring_tile, trade_tile, fire_tile]:
		tile.add_to_group("top_left")  # the status icons carry on the row (status_icons.gd)

	# Minimap, bottom left
	var mm_frame := PanelContainer.new()
	_minimap_frame = mm_frame
	mm_frame.add_theme_stylebox_override("panel", _panel_bg_style)
	mm_frame.set_anchors_preset(Control.PRESET_BOTTOM_LEFT)
	mm_frame.position = Vector2(10, -230)
	mm_frame.grow_vertical = Control.GROW_DIRECTION_BEGIN
	add_child(mm_frame)
	minimap = Control.new()
	minimap.set_script(MinimapScript)
	minimap.view = view
	mm_frame.add_child(minimap)

	# Bottom centre panel: selection + tooth field
	var panel := PanelContainer.new()
	panel.add_theme_stylebox_override("panel", _panel_bg_style)
	panel.set_anchors_preset(Control.PRESET_CENTER_BOTTOM)
	panel.grow_horizontal = Control.GROW_DIRECTION_BOTH
	panel.grow_vertical = Control.GROW_DIRECTION_BEGIN
	panel.offset_bottom = -10
	bottom_panel = panel
	add_child(panel)
	var col := VBoxContainer.new()
	col.custom_minimum_size = Vector2(430, 0)
	panel.add_child(col)
	_column = col
	var info_row := HBoxContainer.new()
	col.add_child(info_row)
	info_label = _label("Nothing selected", 18, Color.WHITE)
	info_label.size_flags_horizontal = Control.SIZE_EXPAND_FILL
	info_row.add_child(info_label)
	idle_button = Button.new()
	idle_button.focus_mode = Control.FOCUS_NONE
	idle_button.visible = false
	idle_button.pressed.connect(func(): view.select_next_idle())
	info_row.add_child(idle_button)
	order_row = HBoxContainer.new()
	order_row.alignment = BoxContainer.ALIGNMENT_CENTER
	col.add_child(order_row)
	for o in SOLDIER_ORDERS:
		var card := {"title": o[2], "key": o[1], "body": o[3]}
		var ob := IconButton.new(o[1], func(): return card)
		ob.set_picture(load("res://assets/icons_orders/%s.svg" % o[0]))
		order_row.add_child(ob)
		order_buttons[o[0]] = ob
	order_buttons["attack_move"].pressed.connect(func(): view.arm_attack())
	order_buttons["hold"].pressed.connect(func(): view.hold_position())
	order_buttons["defend"].pressed.connect(func(): view.arm_defend())
	order_buttons["stop"].pressed.connect(func(): view.command("stop", Vector2.ZERO))
	order_label = _label("", 14, Color(1, 0.95, 0.75))
	order_label.autowrap_mode = TextServer.AUTOWRAP_WORD_SMART
	order_label.horizontal_alignment = HORIZONTAL_ALIGNMENT_CENTER
	col.add_child(order_label)  # under the buttons
	order_row.visible = false
	field_label = _label("Tooth field", 16, UiKit.accent_text())
	col.add_child(field_label)
	field_bar = ProgressBar.new()
	field_bar.custom_minimum_size = Vector2(0, 12)
	field_bar.show_percentage = false
	col.add_child(field_bar)
	sow_hint = _label("", 14, Color(1, 0.9, 0.6))
	sow_hint.autowrap_mode = TextServer.AUTOWRAP_WORD_SMART
	col.add_child(sow_hint)
	var brow := HBoxContainer.new()  # the picked building's troops
	brow.alignment = BoxContainer.ALIGNMENT_CENTER
	col.add_child(brow)
	for s in (SOW_ATHENS if view.athens else SOW):
		var kind: int = s.kind
		var b := IconButton.new(s.key, troop_card.bind(kind))
		b.set_picture(Portraits.unit(kind, Models.ATHENS_PLAYER if view.athens else 0))
		b.pressed.connect(func(): view.sow(kind))
		b.visible = false  # until a building that raises them is picked
		brow.add_child(b)
		sow_buttons[kind] = b
	build_button = Button.new()
	build_button.text = "B Field"
	build_button.custom_minimum_size = Vector2(78, 46)
	build_button.pressed.connect(func(): view.start_build(2))
	brow.add_child(build_button)
	build_button.visible = false  # building lives in the builder's menu (build_menu.gd)
	for spec in ([[7, "V Farm\n100"], [8, "N Workshop\n160"]] if view.athens else [[4, "V Sawmill\n80"], [5, "N Barracks\n70 + 60w"], [6, "M Pit\n90 + 80w"]]):
		var bb := Button.new()
		bb.text = spec[1]
		bb.custom_minimum_size = Vector2(86, 46)
		var bk: int = spec[0]
		bb.pressed.connect(func(): view.start_build(bk))
		brow.add_child(bb)
		bb.visible = false
		house_buttons[bk] = bb
	# The city's orders, one row of symbols. Thebes' counter doctrines are bought with Athenian Arms.
	_city = VBoxContainer.new()  # everything the city as a whole can order
	col.add_child(_city)
	var drow := HBoxContainer.new()
	drow.alignment = BoxContainer.ALIGNMENT_CENTER
	_city.add_child(drow)
	_city_row = drow
	if view.athens:
		for spec in [[1, "Z"], [2, "X"]]:
			var act: int = spec[0]
			var pb := _order(drow, spec[1], "arms", price_card.bind(act), func(): view.arms_policy(act))
			policy_buttons.append(pb)
		forge_button = _order(drow, "Y", "workshop", forge_card, func(): view.market_policy())
	else:
		for d in DOCTRINES:
			var did: int = d.id
			doctrine_buttons[did] = _order(drow, d.key, str(d.name).to_lower(), doctrine_card.bind(did), func(): view.doctrine(did))
		_sends.append(_order(drow, "H", "arms", arms_card, func(): view.send_to_workshop()))
		rations_button = _order(drow, "J", "grain", rations_card, func(): view.rations_policy())
		var shop_order := _order(drow, "G", "exchange", func(): return {"title": "Corinthian Exchange", "key": "G", "body": "Send the selected units there; its shop opens while one stands at it."}, func(): view.send_to_shop())
		_sends.append(shop_order)
	hire_button = _order(drow, "I", "guard", hire_card, func(): view.hire_guard())
	pact_button = _order(drow, "O", "pact", pact_card, func(): view.sign_pact())
	pact_button.self_modulate = Color(1.6, 1.4, 0.6)
	pact_button.visible = false
	loan_button = _order(drow, "", "silver", loan_card, func(): view.answer_loan())
	loan_button.self_modulate = Color(1.6, 1.4, 0.6)
	loan_button.visible = false
	shop_label = _label("", 14, Color(1.0, 0.7, 0.95))
	shop_label.autowrap_mode = TextServer.AUTOWRAP_WORD_SMART
	_city.add_child(shop_label)
	var srow := HBoxContainer.new()
	_city.add_child(srow)
	srow.visible = false
	for it in ShopItems.THEBES:
		var item: int = it.id
		var sb := _order(srow, "", SHOP_SYMBOLS[item], shop_card.bind(item), func(): view.buy(item))
		shop_buttons[item] = sb
	shop_row = srow
	# The keys, along the very bottom and outside the panel, which would otherwise be as wide as the line. The Corinthians'
	# and watchers' panels draw their own.
	hint_label = UiKit.hint_line(Net.FACTION_ATHENS if view.athens else Net.FACTION_THEBES)
	add_child(hint_label)

	Net.event_received.connect(_on_hud_event)
	if view.side_panel == null:
		var menu: PanelContainer = load("res://scripts/rts/build_menu.gd").new()
		menu.view = view
		menu.z_index = 5  # above announcements: it is what the player just asked for
		menu.name = "BuildMenu"
		add_child(menu)
	if view.side_panel == null or int(view.net.me_faction) == Net.FACTION_MERCHANTS:
		var routes: PanelContainer = load("res://scripts/rts/route_panel.gd").new()
		routes.view = view
		routes.z_index = 5
		routes.name = "RoutePanel"
		add_child(routes)
		var context: PanelContainer = load("res://scripts/rts/context_menu.gd").new()
		context.name = "ContextMenu"
		context.view = view
		context.z_index = 5
		add_child(context)
	box_layer = Control.new()
	box_layer.set_anchors_preset(Control.PRESET_FULL_RECT)
	box_layer.mouse_filter = Control.MOUSE_FILTER_IGNORE
	box_layer.draw.connect(_draw_box)
	add_child(box_layer)
	for b in find_children("*", "Button", true, false):
		(b as Button).focus_mode = Control.FOCUS_NONE  # a clicked button must not eat Space and repeat itself

func _place_sends(with_soldiers: bool) -> void:
	var to := order_row if with_soldiers else _city_row
	for i in _sends.size():
		var b := _sends[i]
		if b.get_parent() == to:
			continue
		b.reparent(to, false)
		if not with_soldiers:  # back to their places: H before the grain switch, G after it
			to.move_child(b, rations_button.get_index() + i)


## Which orders the picked soldiers are under, in words, and the button lit for the one they all share.
func _update_orders() -> void:
	var ids: Array = view.picked_fighters()
	order_row.visible = not ids.is_empty()
	order_label.visible = order_row.visible
	if ids.is_empty():
		return
	var tally := {}
	for id in ids:
		var e: Dictionary = view.ents[id]
		var doing: String = ["", "holding", "defending"][int(e.get("posture", 0))]
		if doing == "":
			doing = ["guarding", "moving", "attack-moving", "fighting"][clampi(int(e.order), 0, 3)]
		tally[doing] = int(tally.get(doing, 0)) + 1
	var parts := []
	for doing in ["holding", "defending", "attack-moving", "moving", "fighting", "guarding"]:
		if tally.has(doing):
			parts.append("%d %s" % [tally[doing], doing])
	order_label.text = ", ".join(parts)
	for pair in [["hold", "holding"], ["defend", "defending"], ["attack_move", "attack-moving"]]:
		order_buttons[pair[0]].self_modulate = Color(1.9, 1.6, 0.5) if int(tally.get(pair[1], 0)) == ids.size() else Color.WHITE

func _order(row: Control, key: String, symbol: String, describe: Callable, act: Callable) -> Button:
	var b := IconButton.new(key, describe)
	b.set_symbol(symbol)
	b.pressed.connect(act)
	row.add_child(b)
	return b


func _silver_cost(amount: int) -> Array:
	return [view.coin(), amount, int(view.me().get("bronze", 0)) < amount]


## The doctrine or stratagem in force, as its id in `orders`; 0 is none.
func _in_force(me: Dictionary, orders: Array) -> int:
	return clampi(int(me.get("doctrine", 0)), 0, orders.size())


func _rest_left() -> int:
	return maxi(0, REST_S - int((Time.get_ticks_msec() - _resting_since) / 1000.0))


func stratagem_card(id: int) -> Dictionary:
	var me: Dictionary = view.me()
	var d: Dictionary = STRATAGEMS[id - 1]
	var active := _in_force(me, STRATAGEMS)
	var why := ""
	var cost := []
	if int(d.silver) > 0:
		cost = [_silver_cost(int(d.silver))]
	if id == active:
		why = "In force now, %d s left." % doctrine_left()
	elif active > 0:
		why = "One stratagem at a time: %s is in force." % STRATAGEMS[active - 1].name
	elif int(me.get("doctrine_cd", 0)) == 1:
		why = "The Assembly rests for %d s." % _rest_left()
	elif int(me.get("bronze", 0)) < int(d.silver):
		why = "Needs %d silver." % d.silver
	return {"title": d.name, "key": d.key, "cost": cost, "body": d.what, "why": why}


func doctrine_card(id: int) -> Dictionary:
	var me: Dictionary = view.me()
	var d: Dictionary = DOCTRINES[id - 1]
	var active := _in_force(me, DOCTRINES)
	var arms := int(me.get("arms", 0))
	var why := ""
	if id == active:
		why = "In force now, %d s left." % doctrine_left()
	elif active > 0:
		why = "Only one doctrine at a time: %s is in force." % DOCTRINES[active - 1].name
	elif int(me.get("doctrine_cd", 0)) == 1:
		why = "Your scholars rest for %d s." % _rest_left()
	elif arms < 2:
		why = "Needs 2 Arms, you have %d: select a unit and press H to buy from Athens." % arms
	var body: String = d.what
	if clampi(int(me.get("threat", 0)), 0, 5) == id:
		body += "\nScouts advise it: %s" % THREATS[id]
	return {"title": d.name, "key": d.key, "cost": [["arm", 2, arms < 2]], "body": body, "why": why}


func doctrine_left() -> int:
	return maxi(0, DOCTRINE_S - int((Time.get_ticks_msec() - _doctrine_since) / 1000.0))


func arms_card() -> Dictionary:
	var policy := clampi(int(view.match_state().get("arms_policy", 0)), 0, 2)
	var source: String = ["Athens sells it at their Workshop.", "Athens has raised the price.", "You are enemies with Athens: it is smuggled through the Exchange."][policy]
	return {"title": "Buy Arms", "key": "H", "cost": [_silver_cost(view.arm_price(policy))], "body": "Send the selected units for an Arm. %s" % source}


func price_card(act: int) -> Dictionary:
	var policy := clampi(int(view.match_state().get("arms_policy", 0)), 0, 2)
	var body := "Thebes pay %d silver and you earn 4 Kleos for each Arm they fetch." % view.arm_price(act - 1)
	var why := "Trade with Thebes is shut: they smuggle Arms through the Exchange and you earn nothing." if policy == 2 else ""
	return {"title": "Fair price for Arms" if act == 1 else "Dear price for Arms", "key": "Z" if act == 1 else "X",
			"body": body + ("\nThis is your price now." if act - 1 == policy else "") + "\nTo stop selling, make Thebes your enemy (`).", "why": why}


func forge_card() -> Dictionary:
	var market := int(view.match_state().get("market_first", 0)) == 1
	var body := "Now: %s.\nForge first feeds your Workshop and ships what is left. Market first ships it all: silver and Kleos now, no new Arms." % ("market first" if market else "forge first")
	body += "\nEvery 4 Grain sold at the port or to Thebes are 5 Kleos."
	body += "\nNo Theban timber while you are enemies." if int(view.match_state().get("timber_refused", 0)) == 1 else "\nWith Theban timber a Workshop gets 2 Arms from 2 Grain."
	return {"title": "Where your Grain goes", "key": "Y", "body": body}


func rations_card() -> Dictionary:
	var army := int(view.match_state().get("rations", 0)) == 1
	return {"title": "Where your Grain goes", "key": "J",
			"body": "Now: %s.\nYour Traders buy Grain at Athenian Farms. Sell it at the port for silver, or bring it home: while fed, every Theban heals 2 health a second." % ("to the army" if army else "to the port")}


func hire_card() -> Dictionary:
	return {"title": "Hire a mercenary", "key": "I", "cost": [_silver_cost(12 if view.is_scarce() else 120)], "body": HIRE_HELP + "\nShift+I hires a cutthroat.", "why": view.hire_why()}


func pact_card() -> Dictionary:
	return {"title": "Sign the pact", "key": "O", "body": "Agree to the delivery between the two cities; both must sign.", "why": _pact_shut}


## This city's loan from Corinth: [state, owed, seconds left] (docs/features/loans.md).
func loan_state() -> Array:
	var loans: Array = view.match_state().get("loans", [0, 0, 0, 0, 0, 0])
	var at := 3 if view.athens else 0
	return [int(loans[at]), int(loans[at + 1]), int(loans[at + 2])]


func loan_card() -> Dictionary:
	var l := loan_state()
	var held := int(view.me().get("bronze", 0))
	var rule := "Half of every sale goes to it, and the rest is taken when time is up. Miss that, or attack a Corinthian chariot, and the debt grows by half and Corinth takes all your Silver until it is paid."
	if l[0] == 1:
		return {"title": "Borrow 10 Silver from Corinth", "body": "Pay back %d within 4 minutes. %s Ignore this to refuse (%d s)." % [l[1], rule, l[2]]}
	var why := "" if held >= l[1] else "Needs %d Silver to pay it off now, you have %d." % [l[1], held]
	if l[0] == 3:
		return {"title": "In default: %d Silver owed" % l[1], "cost": [["silver", l[1], held < l[1]]], "body": "Corinth takes every Silver you come by until it is paid.", "why": why}
	return {"title": "Pay off Corinth now", "cost": [["silver", l[1], held < l[1]]], "body": "%d s left. %s" % [l[2], rule], "why": why}


func _update_loan() -> void:
	var l := loan_state()
	loan_button.visible = view.is_scarce() and l[0] != 0
	if not loan_button.visible:
		return
	loan_button.set_badge("+10" if l[0] == 1 else "-%d" % l[1])
	loan_button.set_blocked(l[0] != 1 and int(view.me().get("bronze", 0)) < l[1])
	loan_button.self_modulate = Color(2.0, 0.6, 0.5) if l[0] == 3 else (Color(1.6, 1.4, 0.6) if l[0] == 1 else Color.WHITE)


func shop_card(id: int) -> Dictionary:
	for it in ShopItems.THEBES:
		if it.id == id:
			var info: Dictionary = _shop_info.get(id, {})
			return {"title": it.name, "cost": info.get("cost", []), "body": SHOP_HELP[id], "why": info.get("why", "")}
	return {}


func _label(text: String, size: int, color: Color) -> Label:
	var l := Label.new()
	l.text = text
	l.add_theme_font_size_override("font_size", size)
	l.add_theme_color_override("font_color", color)
	l.mouse_filter = Control.MOUSE_FILTER_IGNORE
	return l

func toast(text: String) -> void:
	toast_label.text = text
	_toast_time = 2.0

func alarm(text: String) -> void:
	alarm_label.text = text
	_alarm_time = 3.0

func _draw_box() -> void:
	if view and view.drag_active:
		var r: Rect2 = view.drag_rect()
		box_layer.draw_rect(r, Color(0.6, 1, 0.5, 0.15))
		box_layer.draw_rect(r, Color(0.6, 1, 0.5, 0.9), false, 1.5)

func _process(dt: float) -> void:
	if view == null:
		return
	box_layer.queue_redraw()
	if _toast_time > 0:
		_toast_time -= dt
		if _toast_time <= 0:
			toast_label.text = ""
	if _alarm_time > 0:
		_alarm_time -= dt
		if _alarm_time <= 0:
			alarm_label.text = ""
	_age += dt
	# The panel reads the whole town several times over (every button asks what you own), so ten times a second is
	# enough; a new selection or order mode still shows at once.
	_refresh_in -= dt
	var now := "%s %d %s %s %s" % [view.selected.keys(), view.selected_field, view.build_mode, view.attack_armed, view.defend_armed]
	if _refresh_in <= 0.0 or now != _shown:
		_refresh_in = 0.1
		_shown = now
		_refresh()
	_make_room()


## A container grows with its rows but does not shrink back by itself: the panel goes back to what it needs.
func _shrink() -> void:
	var need := bottom_panel.get_combined_minimum_size()
	var lift := -28.0 if hint_label.visible else -10.0  # (above the line of keys while that shows)
	if not bottom_panel.size.is_equal_approx(need) or bottom_panel.offset_bottom != lift:
		bottom_panel.offset_left = 0.0
		bottom_panel.offset_right = 0.0
		bottom_panel.offset_top = lift
		bottom_panel.offset_bottom = lift


## With a unit at the Exchange the bottom panel is nearly as wide and tall as a 1280x720 window: the minimap and the
## messages move up out of its way instead of going under it.
func _make_room() -> void:
	var floor_y := get_viewport().get_visible_rect().size.y
	var top := floor_y
	if bottom_panel.visible:
		top = bottom_panel.position.y
	var covers := bottom_panel.visible and bottom_panel.position.x < _minimap_frame.position.x + _minimap_frame.size.x
	_minimap_frame.position.y = (top - 6.0 if covers else floor_y - 8.0) - _minimap_frame.size.y
	toast_label.position.y = minf(floor_y - 275.0, top - 34.0)
	alarm_label.position.y = toast_label.position.y - 32.0
	_centre(toast_label)
	_centre(alarm_label)


## Centred, or left of the Gods' and Merchants' panel where the middle of the screen would put it under it.
func _centre(l: Label) -> void:
	l.size = l.get_minimum_size()
	var right := get_viewport().get_visible_rect().size.x
	var side: Control = view.side_panel.get_node_or_null("SidePanel") if view.side_panel != null else null
	var x := (right - l.size.x) * 0.5
	if side != null and side.visible and l.position.y + l.size.y > side.position.y:
		x = minf(x, side.position.x - l.size.x - 12.0)
	l.position.x = maxf(x, 8.0)


func _refresh() -> void:
	var me: Dictionary = view.me()
	var m: Dictionary = view.match_state()
	var bronze: int = int(me.get("bronze", 0))
	var income = me.get("income", null)
	if view.side_panel != null and int(view.net.me_faction) == Net.FACTION_SPECTATOR:
		bronze_label.text = "Spectating"
	elif view.side_panel != null and int(view.net.me_faction) == Net.FACTION_MERCHANTS:  # (the seat, not the world: that has not arrived yet)
		bronze_label.text = "Silver  %d" % int(me.get("silver", 0))
	else:
		bronze_label.text = "%s  %d" % [view.coin(), bronze] if income == null else "%s  %d  (+%.1f/s)" % [view.coin(), bronze, float(income)]
		if view.athens:
			bronze_label.text += "   Grain  %d   Arms  %d" % [int(me.get("grain", 0)), int(me.get("arms", 0))]
			if int(me.get("wood", 0)) > 0:
				bronze_label.text += "   Timber  %d" % int(me.get("wood", 0))
		elif view.is_tiered():
			bronze_label.text += "   Wood  %d" % int(me.get("wood", 0)) + ("   Arms  %d" % int(me.get("arms", 0)) if int(me.get("arms", 0)) > 0 else "")
			if int(view.match_state().get("fed", 0)) > 0:
				bronze_label.text += "   Fed  %d s" % int(view.match_state().get("fed", 0))
	if view.side_panel == null and int(me.get("adamant", 0)) > 0:
		bronze_label.text += "   Adamantium  %d" % int(me.get("adamant", 0))
	if view.side_panel == null:  # only what you have: the bar has to leave room for four scores and the clock
		var gear := int(me.get("gear", 0))
		if int(me.get("pelts", 0)) > 0:
			bronze_label.text += "   Pelts  %d" % int(me.get("pelts", 0))
		if gear > 0:
			bronze_label.text += "   Armour +%d" % ((gear + 1) / 2)
		if gear > 1:
			bronze_label.text += "   March +%d" % (gear / 2)
	_update_shop(me, bronze)
	if view.side_panel == null and not view.athens:
		_update_doctrines(me)
	elif view.side_panel == null:
		_clock_orders(me)
		_update_market(me)
	var pop: int = int(me.get("pop", 0))
	var pop_cap: int = int(me.get("pop_cap", 0))
	if rations_button != null:
		rations_button.visible = view.is_tiered()
		rations_button.set_badge("army" if int(view.match_state().get("rations", 0)) == 1 else "port")
	hire_button.visible = view.is_scarce()
	hire_button.set_blocked(view.hire_why() != "")
	var capped: bool = pop_cap > 0 and pop >= pop_cap
	pop_label.visible = pop_cap > 0
	pop_label.text = "Pop  %d/%d" % [pop, pop_cap]
	var pop_col := Color(0.85, 0.9, 1)
	if pop_cap > 0 and float(pop) >= 0.9 * float(pop_cap):
		pop_col = Color(1, 0.45, 0.3) if capped else Color(1, 0.8, 0.3)  # warning colour from 90%, red at the cap
	pop_label.add_theme_color_override("font_color", pop_col)
	var goal: int = int(m.get("goal", 0))
	score_label.text = UiKit.score_line(m, int(me.get("faction", 0)), goal)
	var left: int = int(m.get("left", 0))
	clock_label.text = "%d:%02d" % [left / 60, left % 60]
	match int(m.get("phase", 1)):
		0: banner.text = "Waiting for the match"
		_: banner.text = ""

	var counts = view.selection_counts()
	var total := 0
	var parts := []
	var kind_names := {1: "Runner", 2: "Shieldwall", 3: "Brute", 4: "Worker", 5: "Slinger", 6: "Drummer", 7: "Trader", 9: "Pikeman", 10: "Ballista", 12: "Priest"}
	for k in kind_names:
		if counts.get(k, 0) > 0:
			total += counts[k]
			parts.append("%d %s" % [counts[k], kind_names[k]])
	info_label.text = ("Selected: " + ", ".join(parts)) if total > 0 else ""
	var idle: Array = view.idle_hands()
	idle_button.visible = not idle.is_empty()
	idle_button.text = "Idle: %d   ( . )" % idle.size()
	var picked_idle := idle.filter(func(id): return view.selected.has(id)).size()
	if picked_idle > 0:
		info_label.text += "   (%s idle)" % ("all" if picked_idle == total else str(picked_idle))
	if view.attack_armed:
		info_label.text += "   [attack-move: click a target]"
	if view.defend_armed:
		info_label.text += "   [defend: click the spot]"
	_update_orders()

	var field: Dictionary = view.active_field()
	var picked := _picked_field()
	field_label.visible = not picked.is_empty()
	field_bar.visible = not picked.is_empty()
	if not picked.is_empty():
		field_label.text = "%s %d/4    %s %d" % [IconText.icon("queue"), int(picked.queued), IconText.icon("health"), int(picked.hp)]
		field_bar.value = picked.progress
	_update_scoring(m, me)
	_update_trade(m, me)
	_update_loan()
	_update_fire_tile()
	# A picked building shows its troops and not the city's orders, so the panel stays low and the field in view.
	var troops_only := not picked.is_empty()
	_city.visible = not troops_only
	_column.custom_minimum_size.x = 0.0 if troops_only else 430.0
	# Picked soldiers take the bar over, as a picked building does: their orders, and no city business but an offer
	# waiting for an answer.
	var soldiers := order_row.visible and not troops_only
	_city_row.visible = not soldiers or pact_button.visible or loan_button.visible
	_place_sends(soldiers and not _city_row.visible)
	var makes := _makes(picked)
	for s in (SOW_ATHENS if view.athens else SOW):
		var b = sow_buttons[s.kind]
		b.visible = s.kind in makes
		b.set_blocked(sow_why(s.kind) != "")
	# One line that always says what to do, or what is in the way.
	if view.wiped_out():  # the server only builds beside something of yours: with nothing left there is no way back
		sow_hint.text = "Your city has fallen: nothing is left to rebuild from. The match plays on."
	elif not view.athens and view.side_panel == null and int(me.get("fire_left", 0)) > 0:  # it will not wait
		var burn := int(me.get("fire_left", 0))
		sow_hint.text = "Sacred fire in your forge, %d:%02d left. Ore stored: %d, %d%% smelted. Workers on the forge do the smelting." % [burn / 60, burn % 60, int(me.get("fire_ore", 0)), int(me.get("fire_smelt", 0))]
	elif not view.athens and view.side_panel == null and fire_where(me) != "":
		sow_hint.text = "%s Ore stored: %d." % [fire_where(me), int(me.get("fire_ore", 0))]
	elif field.is_empty():
		sow_hint.text = "No %s: click a Worker to build one, or press B (%s)." % ["agora" if view.athens else "tooth field", view.price_text(view.build_price(2))]
	elif field.get("building", false):
		sow_hint.text = "%s being raised..." % view.building_name(int(field.get("bk", 2)))
	elif capped:
		sow_hint.text = ""  # the top bar turns red, and a greyed troop says why
		if view.is_scarce():  # a full city piles up silver: say what it is still good for
			var places: int = pop_cap + view.ELITE_ROOM - pop  # adamantium troops have places of their own
			var more := []
			if places > 0:
				more.append("%s still fit (%d, needs adamantium)." % ["Champions" if view.athens else "Brutes", places])
			if not view.athens:
				more.append("Spare silver buys upgrades: send a unit to the Exchange.")
			if bronze >= 80:
				more.append("P makes an offering for Kleos (%s)." % view.offering_price())
			sow_hint.text = "City full (%d/%d). %s" % [pop, pop_cap, " ".join(more)]
	else:
		sow_hint.text = _athens_next_step()  # "" when nothing is in the way: say nothing
	sow_hint.visible = sow_hint.text != "" and not soldiers
	hint_label.visible = view.side_panel == null and _age < 20.0 and not troops_only
	var tiered: bool = view.is_tiered()
	build_button.disabled = view.build_blocked(2) != ""
	build_button.text = "%s\n%s" % ["B Agora" if view.athens else "B Field", view.price_text(view.build_price(2))]
	build_button.tooltip_text = view.build_blocked(2) if build_button.disabled else "Raise another %s. Click a green spot near your units." % ("Agora (Workers, Traders, Slingers)" if view.athens else "tooth field (Runners, Workers, Traders)")
	const HOUSE_NAMES := {4: "V Sawmill", 5: "N Barracks", 6: "M Pit", 7: "V Farm", 8: "N Workshop"}
	for bk in house_buttons:
		var hb: Button = house_buttons[bk]
		hb.text = "%s\n%s" % [HOUSE_NAMES[bk], view.price_text(view.build_price(bk))]
		var blocked: String = view.build_blocked(bk)
		hb.disabled = blocked != ""
		hb.tooltip_text = blocked if blocked != "" else "Click a green spot near your units."
	if view.build_mode:
		info_label.text = "Click a green spot for the %s (Esc cancels)" % view.building_name(view.build_kind).to_lower()
	info_label.visible = info_label.text != ""
	_shrink()


## Athens score only by trade, and nothing on the map says how to start it: one line until each step has been taken.
func _athens_next_step() -> String:
	if not view.athens or view.side_panel != null or not view.is_scarce():
		return ""
	if view.count_own(7) == 0:
		return "Athens score by selling Grain. Build a Farm (V, %s) and put Workers on it: a mine only holds 3." % view.price_text(view.build_price(7))
	var tended: bool = view.ents.keys().any(func(id): return view.ents[id].own and view.ents[id].group == "sawmill" and int(view.ents[id].kind) == 7 and view.job_hands(id) > 0)
	if not tended:
		return "Right click your Farm with Workers: they grow the Grain that Athens score by selling."
	var carts: Array = view._own_units().filter(func(id): return int(view.ents[id].kind) == 7)
	if carts.is_empty():
		return "Raise a Trader (2): only a Trader turns your Farm's Grain into silver and Kleos."
	if carts.all(func(id): return view.ents[id].get("idle", false)):
		return "Right click your Farm with a Trader to start selling its Grain."
	if view.count_own(8) == 0:
		return "Thebes buy Arms from you: a Workshop (N, %s) makes them out of Grain." % view.price_text(view.build_price(8))
	return ""


func _update_shop(me: Dictionary, bronze: int) -> void:
	var shop = view._world.get("shop", null)
	if view.athens or not (shop is Dictionary):
		shop_label.text = ""
		shop_label.visible = false
		shop_row.visible = false
		return
	var season := int(shop.get("season", 1))
	var near: bool = view.unit_near_shop()
	shop_row.visible = near
	shop_label.visible = near
	var off := int(me.get("standing", 0))
	var head := "Exchange (season %d%s)" % [season, ", %d%% off" % off if off > 0 else ""]
	if not bool(shop.get("open", true)):
		head = "The Exchange is shut (looted)."
	shop_label.text = head
	var season_now := season
	var standing := int(me.get("standing", 0))
	for it in ShopItems.THEBES:
		var lv := int(me.get(it.lvl, 0))
		var b = shop_buttons[it.id]
		b.visible = not (view.is_scarce() and int(it.id) <= 12)  # no blueprints in the scarce economy
		var cost := []
		var why := ""
		if lv >= it.cost.size():
			why = "You have every level of this."
		elif season_now < int(it.season[lv]):
			why = "The Exchange sells this from season %d." % int(it.season[lv])
		else:
			var pct := ShopItems.markup(shop, 1)
			var p := ShopItems.price(it, lv, standing, pct)
			if view.is_scarce():
				p = ShopItems.charged(maxi(1, int(it.cost[lv]) / 12), standing, pct)
			cost = [[view.coin(), p, bronze < p]]
			if not bool(shop.get("open", true)):
				why = "The Exchange is shut: it was looted."
			elif int(shop.get("withheld", 0)) & 16:
				why = "Corinth is boycotting you."
			elif bronze < p:
				why = "Not enough %s: it costs %d, you have %d." % [view.coin(), p, bronze]
		_shop_info[int(it.id)] = {"cost": cost, "why": why}
		b.set_badge("%d/%d" % [lv, it.cost.size()] if it.cost.size() > 1 else "")
		b.set_blocked(why != "")  # (the row only shows with a unit at the Exchange)


## The building the player clicked, if it is one of theirs.
func _picked_field() -> Dictionary:
	var e: Dictionary = view.ents.get(view.selected_field, {})
	return e if not e.is_empty() and e.group == "field" and e.own else {}


## The troops the picked building raises: what the bottom row shows.
func _makes(field: Dictionary) -> Array:
	if field.is_empty() or field.get("building", false):
		return []
	if not view.is_tiered():
		return SOW.map(func(s): return s.kind)
	var kind := int(field.kind)
	var makes: Array = view.MAKES.get(kind, [])
	return makes + [5, 12] if view.athens and kind == 2 else makes


## A troop's pop-up: name, key, price and why not now.
func troop_card(kind: int) -> Dictionary:
	var me: Dictionary = view.me()
	var price: Array = view.unit_price(kind)
	var cost := [[view.coin(), price[0], int(me.get("bronze", 0)) < price[0]]]
	if int(price[1]) > 0:
		cost.append(["wood", price[1], int(me.get("wood", 0)) < price[1] and int(me.get("arms", 0)) == 0])
	if price.size() > 2:
		cost.append(["adamant", price[2], int(me.get("adamant", 0)) < price[2]])
	if view.athens and kind == 9:
		cost.append(["arm", 1, int(_picked_field().get("stock", 0)) <= 0])
	var body: String = "Heavy champion of the Workshop." if view.athens and kind == 3 else TROOP_HELP[kind]
	var info := {"cost": cost, "body": body, "why": sow_why(kind)}
	for s in (SOW_ATHENS if view.athens else SOW):
		if s.kind == kind:
			info.title = s.name
			info.key = s.key
	return info


## Troops that are not available yet: Shieldwalls and Brutes need their drill in the build-up (the shop sells them),
## Slingers and Drummers arrive when the build-up ends (season 3).
## Why this troop cannot be ordered now, "" if it can. The button's tooltip and the key's message say the same.
func sow_why(kind: int) -> String:
	var me: Dictionary = view.me()
	var season := int((view._world.get("shop", {}) as Dictionary).get("season", 3)) if view._world.get("shop", null) is Dictionary else 3
	var name := ""
	for s in (SOW_ATHENS if view.athens else SOW):
		if s.kind == kind:
			name = s.name
	var field: Dictionary = view.field_for(kind) if view.is_tiered() else view.active_field()
	var price: Array = view.unit_price(kind)
	if field.is_empty():
		if not view.is_tiered():
			return "You have no tooth field. Press B to build one."
		var home: int = view.raised_at(kind)
		if view.raising(home):
			return "The %s is still being built." % view.building_name(home)
		return "%s is raised at the %s: build one (%s). Click a Worker to build." % [name, view.building_name(home), {2: "B", 5: "N", 6: "M", 8: "N"}[home]]
	if not view.is_tiered() and field.get("building", false):
		return "This tooth field is still being raised."
	if _locked(kind, me, season):
		return "%s: %s" % [name, _locked_why(kind)]
	if int(field.get("queued", 0)) >= 4:
		return "That building's queue is full (4)."
	if kind == 9 and int(field.get("stock", 0)) <= 0:
		return "A Pikeman needs an Arm: haul Grain from a Farm to the Workshop and wait."
	if not view.has_room(kind):
		return "Population cap reached (%d/%d)." % [int(me.get("pop", 0)), int(me.get("pop_cap", 0))]
	if int(me.get("bronze", 0)) < price[0]:
		return "Not enough %s: %s costs %d, you have %d." % [view.coin(), name, price[0], int(me.get("bronze", 0))]
	if price.size() > 2 and int(me.get("adamant", 0)) < price[2]:
		return "%s needs adamantium: the Spartan brings it out of the Labyrinth and sells it." % name
	if int(price[1]) > int(me.get("wood", 0)) and int(me.get("arms", 0)) == 0:
		return "Not enough wood: %s needs %d (build a sawmill)." % [name, price[1]]
	return ""


func _locked(kind: int, me: Dictionary, season: int) -> bool:
	if view.athens:
		return false
	if view.is_tiered():
		return kind in [5, 6, 10] if season <= 2 else false
	if season > 2:
		return false
	match kind:
		2: return int(me.get("shield_drill", 0)) == 0
		3: return int(me.get("brute_drill", 0)) == 0
		5, 6, 10: return true
	return false


func _locked_why(kind: int) -> String:
	return "arrives when the build-up ends (season 3)." if kind >= 5 else "buy its drill at the Corinthian Exchange (G sends a unit there)."


## Where a fire that has been paid for is and what it is waiting on, in Thebes' words. "" when none is on its way.
func fire_where(me: Dictionary) -> String:
	if int(me.get("fire_road", 0)) > 0:
		return "A Corinth chariot is carrying the sacred fire to your forge."
	var due := int(me.get("fire_due", 0))
	var dock := int(me.get("fire_dock", 0)) > 0
	if due <= 0 and not dock:
		return ""
	var where := "The sacred fire is still at sea, %d s from the dock." % due if due > 0 else "The sacred fire is waiting at the dock, not at your forge yet."
	var m: Dictionary = view.match_state()
	if RelationsMenu.stance_of(m, Net.FACTION_THEBES, Net.FACTION_MERCHANTS) == 2 or RelationsMenu.stance_of(m, Net.FACTION_MERCHANTS, Net.FACTION_THEBES) == 2:
		return where + " You and Corinth are enemies, so no chariot will bring it until you are not."
	if int(me.get("carts_up", 0)) == 0:
		return where + " Corinth has no chariot to fetch it."
	if int(me.get("fire_cart", 0)) == 0:
		return where + " No Corinth chariot has been sent for it."
	return where + (" A Corinth chariot will fetch it." if due > 0 else " A Corinth chariot is on its way to pick it up.")


## The pact between the two cities, and the carts on the road (docs/features/pacts.md).
## One square for the fire: its picture says where things stand and its number is the ore waiting or the time left.
func _update_fire_tile() -> void:
	var me: Dictionary = view.me()
	var corinth: bool = view.side_panel != null
	var ore := int(me.get("fire_ore", 0))
	var left := int(me.get("fire_left", 0))
	var asked := int(me.get("fire_asked", 0)) != 0
	var due := int(me.get("fire_due", 0))
	var dock := int(me.get("fire_dock", 0)) != 0
	var road := int(me.get("fire_road", 0)) != 0
	var burning := left > 0
	var on_the_way := burning or due > 0 or dock or road
	fire_tile.visible = not view.athens and not me.is_empty() and (ore > 0 or asked or on_the_way)
	if not fire_tile.visible:
		return
	var symbol := "adamant"
	var badge := str(ore)
	var tint := Color.WHITE
	var state := ""
	if burning:
		symbol = "offering"
		badge = "%d:%02d" % [left / 60, left % 60]
		tint = Color(1.8, 1.1, 0.5)
		state = "It burns in the forge for %s more; %d%% of this ore is smelted." % [badge, int(me.get("fire_smelt", 0))]
	elif road:
		symbol = "goods"
		state = "A chariot is carrying it to the forge."
	elif dock:
		symbol = "port"
		state = "It waits at the dock. Right click the forge with a chariot." if corinth else fire_where(me)
	elif due > 0:
		symbol = "port"
		badge = "%d s" % due
		state = "A ship lands it at the dock in %d s." % due if corinth else fire_where(me)
	elif asked:
		symbol = "offering"
		badge = "%d ?" % ore
		tint = Color(1.6, 1.4, 0.6)
		state = "Thebes ask for it. Press L at your shop to order one." if corinth else "You have asked Corinth for it."
	else:
		state = "No fire. Order one with L at your shop." if corinth else "No fire: click the forge and press Q to ask Corinth."
	fire_tile.set_symbol(symbol)
	fire_tile.set_badge(badge)
	fire_tile.self_modulate = tint
	_fire_text = "Raw ore waiting in %s forge: %d. %s" % ["Thebes'" if corinth else "your", ore, state]


func _update_trade(m: Dictionary, me: Dictionary) -> void:
	trade_tile.visible = view.is_scarce() and view.side_panel == null and not me.is_empty() and int(m.get("phase", 1)) != 2
	pact_button.visible = false
	if not trade_tile.visible:
		return
	var bits := int(m.get("pact", 0))
	var state := bits & 3
	var timber := (bits & 4) != 0
	var left := int(m.get("pact_left", 0))
	var signed: bool = (bits & (16 if view.athens else 8)) != 0
	var grain := int(m.get("pact_grain", 0)) == 1
	var need := 6 if timber or grain else 3
	var thing := "timber" if timber else ("Grain" if grain else "Arms")
	var lines: PackedStringArray = []  # three short lines: the panel sits between the score and the minimap
	if state == 0:
		lines.append("Next pact between the cities in %d s" % left)
	elif state == 1:
		lines.append("PACT (%d s): %s" % [left, "Athens buy 6 timber" if timber else ("Thebes buy 6 Grain" if grain else "Thebes fetch 3 Arms")])
		var streak := int(m.get("pact_streak", 0))
		var offer := "+%d Kleos each%s. O signs." % [4 + 3 * streak, " (%d met in a row)" % streak if streak > 0 else ", stalling costs"]
		var shut: String = ""  # a city cannot sign with its side of the delivery closed
		if int(m.get("arms_policy", 0)) == 2:  # (the server says 2 while either city holds the other an enemy)
			shut = "No pacts between enemies (` Relations)."
		if signed:
			offer = "Signed. Waiting for %s." % ("Thebes" if view.athens else "Athens")
		elif shut != "":
			offer = shut
		lines.append(offer)
		_pact_shut = shut
		pact_button.set_blocked(shut != "")
	else:
		lines.append("PACT: %d/%d %s, %d s left" % [int(m.get("pact_done", 0)), need, thing, left])
		if grain:
			lines.append("Keep it standing on your Farms." if view.athens else "Traders buy it at the Farms.")
		elif timber:
			lines.append("Traders buy it at a Sawmill." if view.athens else "Stay at peace, hold wood.")
		else:
			lines.append("Forge them: feed the Workshop." if view.athens else "Send a unit to the Workshop (H).")
	var carts := int(m.get("carts", 0))
	lines.append("Loaded carts: Thebes %d, Athens %d" % [carts & 15, carts >> 4])
	_trade_text = "\n".join(lines)
	# The number on the tile: seconds to the next offer or to sign, then how much of it is delivered.
	trade_tile.set_badge("%d/%d" % [int(m.get("pact_done", 0)), need] if state > 1 else "%d s" % left)
	trade_tile.self_modulate = Color(1.6, 1.4, 0.6) if state == 1 and not signed else Color.WHITE
	pact_button.visible = state == 1 and not signed

## Thebes' standing Kleos (game/include/gorgo/game/trade.h, ThebanGoalsConfig).
func _update_scoring(m: Dictionary, me: Dictionary) -> void:
	scoring_tile.visible = view.side_panel == null and not view.athens and not me.is_empty() and int(m.get("phase", 1)) != 2
	if not scoring_tile.visible:
		return
	var fires := 0
	for o in view._world.get("objectives", []):
		fires += int(int(o[1]) == 6 and int(o[5]) == 1)
	var growth := int(m.get("growth", 0))
	scoring_tile.set_badge("%s%s" % [str(growth / 2), ".5" if growth % 2 == 1 else ""])
	_scoring_text = "\n".join([
		"Mines held: %d  (1 each per 60 s)" % int(m.get("mines", 0)),
		"Watch-fires lit: %d  (1 each per 20 s)" % fires,
		"Built and raised: %s%s" % [str(growth / 2), ".5" if growth % 2 == 1 else ""],
		"Buildings 1 to 5, units 0.5 to 3 (Esc)",
		"Replacements pay nothing",
	])

## Athens' side of the row: where its Grain goes, and (without the scarce economy, which has no Library) what it
## charges Thebes.
func _update_market(_me: Dictionary) -> void:
	forge_button.visible = view.is_scarce()
	forge_button.set_symbol("port" if int(view.match_state().get("market_first", 0)) == 1 else "workshop")
	var policy := clampi(int(view.match_state().get("arms_policy", 0)), 0, 2)
	for i in policy_buttons.size():
		policy_buttons[i].visible = not view.is_scarce()  # (scarce: these are at the Library)
		policy_buttons[i].self_modulate = Color(0.5, 1.9, 0.6) if i == policy else Color.WHITE
		policy_buttons[i].set_badge(str(view.arm_price(i)))

## Why another doctrine cannot be taken now: one is in force, or the scholars rest after it.
func doctrine_busy() -> String:
	if view.athens:
		var held := _in_force(view.me(), STRATAGEMS)
		return "%s is in force: one stratagem at a time." % STRATAGEMS[held - 1].name if held > 0 else "The Assembly is still resting from the last stratagem."
	var active := _in_force(view.me(), DOCTRINES)
	if active > 0:
		return "%s is in force: one doctrine at a time." % DOCTRINES[active - 1].name
	return "Your scholars are still resting from the last doctrine."

## When the order in force began and when the rest after it did, for their countdowns.
func _clock_orders(me: Dictionary) -> void:
	var active := _in_force(me, DOCTRINES)
	var resting := int(me.get("doctrine_cd", 0)) == 1
	var now := Time.get_ticks_msec()
	if active != _doctrine_seen:
		_doctrine_seen = active
		_doctrine_since = now
	if resting != _was_resting:
		_was_resting = resting
		_resting_since = now


## The advised doctrine glows gold and the one in force green, with its seconds; a new threat is said once.
func _update_doctrines(me: Dictionary) -> void:
	_clock_orders(me)
	var active := _in_force(me, DOCTRINES)
	var resting := int(me.get("doctrine_cd", 0)) == 1
	var advised := clampi(int(me.get("threat", 0)), 0, 5)
	if advised != _threat_seen:
		_threat_seen = advised
		if advised > 0 and active == 0:
			toast("Scouts: %s" % THREATS[advised])
	for id in doctrine_buttons:
		var button = doctrine_buttons[id]
		button.self_modulate = Color(0.5, 1.9, 0.6) if id == active else (Color(1.9, 1.5, 0.45) if active == 0 and id == advised else Color.WHITE)
		button.visible = not view.is_scarce()  # (scarce: doctrines are taken at the Library)
		button.set_badge("%ds" % doctrine_left() if id == active else "")
		button.set_blocked(active > 0 and id != active or resting or int(me.get("arms", 0)) < 2)


func _on_hud_event(ev: Dictionary) -> void:
	if str(ev.get("type", "")) == "offering" and int(ev.get("b", -1)) == Net.me_player:
		view.delphi_rests_until = Time.get_ticks_msec() + 120000
	if str(ev.get("type", "")) == "doctrine_result" and int(ev.get("b", -1)) == Net.me_player:
		var id := int(ev.get("a", 0))
		toast(preload("res://scripts/world_events_hud.gd").doctrine_result(id, int(ev.get("value", 0))))
