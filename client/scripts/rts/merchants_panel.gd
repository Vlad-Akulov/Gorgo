extends CanvasLayer
# The Corinthian merchants' counter: Silver, the profit Deed, a markup slider per group of goods, a boycott switch per
# group and per weapon, cargo ships to the port, guards for the shop. The server is the authority (game/src/merchants.cpp).
# Same hooks as the Gods panel: key() and consume_click() are called by the RTS view, which shows the whole map.

const GROUPS := ["Spartan upgrades", "Theban upgrades", "Weapons", "Goods to Traders", "Cities' harbour fee"]
const MIN_PCT := 50
const MAX_PCT := 200
const SHIP_COST := 80
const SHIP_PAY := 110       # MerchantConfig in merchants.h, like the two below
const SHIP_HOLD := 8
const SHIP_GOOD_PAY := 10
const GOODS_PRICE := 8      # a good to a Theban Trader at 100%, in the classic economy; 1 in the scarce one
const GUARD_COST := 70
const KNIFE_COST := 40
const CARAVAN_COST := 40
const STANDING_BIT := 0x40  # merchants.h kStandingShips: the byte of boycotts carries it
const FESTIVAL_COST := 100
const IMPORT_COST := 100
const FIRE_COST := 4  # AdamantConfig in tannery.h
const ORE_COST := 4       # AdamantConfig in tannery.h
const BAR_SALE := 10
const LOAN_SILVER := 10  # LoanConfig in athens.h, like the two below
const LOAN_OWED := 13
const LOAN_KLEOS := 3
const IconButton := preload("res://scripts/ui/icon_button.gd")
const IconText := preload("res://scripts/icon_text.gd")
const GROUP_SYMBOLS := ["plates", "march", "bow", "goods", "port"]
const WEAPON_SYMBOL := "swords"
const IMPORTS := [["Z", "Arms ship for Thebes", "4 Arms for their doctrines"], ["X", "Timber ship for Athens", "6 timber: their Workshops make double"]]

var view
var deed_label: Label
var status_label: Label
var hint_label: Label
var price_tiles := []
var _boycott: Button
var withhold_buttons := {}  # bit -> Button
var ship_button: Button
var guard_button: Button
var knife_button: Button
var caravan_button: Button
var festival_button: Button
var ore_button: Button
var fire_button: Button
var sell_buttons: Array[Button] = []
var lend_buttons: Array[Button] = []  # to Thebes, to Athens
var _sold_ms := -10000  # when a bar was last offered, and to whom
var _sold_to := ""
var import_buttons: Array[Button] = []
var _age_label: Label
var _age := 0.0
var _seen_silver := -1  # Silver at the last look, to say when money comes in
var _look := 0.0

func _ready() -> void:
	layer = 11
	var panel := PanelContainer.new()
	panel.add_theme_stylebox_override("panel", UiKit.panel_style())
	panel.name = "SidePanel"  # the HUD keeps its messages clear of it
	panel.add_to_group("corner_menu")  # and so does a pact offer, whose buttons must not cover the prices
	panel.set_anchors_preset(Control.PRESET_BOTTOM_RIGHT)  # the minimap keeps the bottom left, as in the Gods and Theban views
	panel.grow_horizontal = Control.GROW_DIRECTION_BEGIN
	panel.grow_vertical = Control.GROW_DIRECTION_BEGIN
	panel.offset_right = -12
	panel.offset_bottom = -28
	add_child(panel)
	add_child(UiKit.hint_line(Net.FACTION_MERCHANTS))
	var col := VBoxContainer.new()
	panel.add_child(col)
	deed_label = _label("", UiKit.FONT_SMALL, UiKit.MUTED)
	col.add_child(deed_label)
	col.add_child(_heading("Prices"))
	var prices := HBoxContainer.new()  # one column a price: what it is, its percent, and less or more
	col.add_child(prices)
	for g in range(5):
		var column := VBoxContainer.new()
		prices.add_child(column)
		var tile := IconButton.new(str(g + 1), _price_card.bind(g))
		tile.set_symbol(GROUP_SYMBOLS[g])
		tile.pressed.connect(func() -> void: _nudge(g + 1, -10 if Input.is_key_pressed(KEY_SHIFT) else 10))
		column.add_child(tile)
		price_tiles.append(tile)
		var pair := HBoxContainer.new()
		column.add_child(pair)
		for step: Array in [["-", -10], ["+", 10]]:
			var b := Button.new()
			b.text = step[0]
			b.custom_minimum_size = Vector2(32, 0)
			b.tooltip_text = "%s this price by 10%%" % ("Lower" if step[1] < 0 else "Raise")
			b.pressed.connect(_nudge.bind(g + 1, step[1]))
			pair.add_child(b)
	# Everything else the counter does, each kind of thing under its own name.
	var rows: Array[HBoxContainer] = []
	for i in 3:
		var row := HBoxContainer.new()
		row.add_theme_constant_override("separation", 8)
		col.add_child(row)
		rows.append(row)
	var shipped := _group(rows[0], "Order by ship")
	var hires := _group(rows[1], "Hire")
	var loans := _group(rows[1], "Loans")
	var sales := _group(rows[2], "Sell to cities")
	var other := _group(rows[2], "Other")
	ship_button = _tile(shipped, "S", "port", _ship)
	for i in IMPORTS.size():
		import_buttons.append(_tile(shipped, IMPORTS[i][0], "arms" if i == 0 else "wood", _import.bind(i + 1)))
	ore_button = _tile(shipped, "O", "adamant", _ore)
	fire_button = _tile(shipped, "L", "offering", _fire)
	caravan_button = _tile(hires, "C", "goods", _caravan)
	guard_button = _tile(hires, "G", "guard", _guard)
	knife_button = _tile(hires, "H", "swords", _knife)
	for i in 2:
		lend_buttons.append(_tile(loans, "", "pact", _lend.bind(i + 1)))
	for i in 2:
		sell_buttons.append(_tile(sales, ["N", "M"][i], "silver", _sell.bind(i + 1)))
	festival_button = _tile(other, "V", "kleos", _festival)
	_boycott = _tile(other, "B", "no", Callable())
	_boycott.toggle_mode = true
	_note_row(_boycott, "Boycott a good", "Refuse to sell something; it costs you sales.")
	var wrow := HFlowContainer.new()
	wrow.custom_minimum_size = Vector2(350, 0)
	wrow.visible = false
	_boycott.toggled.connect(func(on: bool) -> void: wrow.visible = on)
	col.add_child(wrow)
	for bit in [3, 4, 5, 0, 1, 2]:
		var b := _tile(wrow, "" if bit > 2 else str(bit + 1), GROUP_SYMBOLS[{3: 0, 4: 1, 5: 3}[bit]] if bit > 2 else WEAPON_SYMBOL, _toggle.bind(bit))
		b.toggle_mode = true
		withhold_buttons[bit] = b
	status_label = _label("", 14, Color(1, 0.85, 0.6))
	status_label.autowrap_mode = TextServer.AUTOWRAP_WORD_SMART  # (unwrapped, a long line widened the panel over the middle of the map)
	status_label.custom_minimum_size = Vector2(310, 0)
	col.add_child(status_label)
	hint_label = _label("Every 6 Silver of profit is a Kleos.", UiKit.FONT_SMALL, UiKit.MUTED)
	hint_label.autowrap_mode = TextServer.AUTOWRAP_WORD_SMART
	hint_label.custom_minimum_size = Vector2(310, 0)
	col.add_child(hint_label)
	_age_label = hint_label

func _tile(row: Control, key_name: String, symbol: String, act: Callable) -> Button:
	var b := IconButton.new(key_name)
	b.about = func() -> Dictionary: return b.get_meta("card", {})
	b.set_symbol(symbol)
	if act.is_valid():
		b.pressed.connect(act)
	row.add_child(b)
	return b

func _heading(text: String) -> Label:
	return _label(text, UiKit.FONT_SMALL, UiKit.accent_text())

## A named box of tiles, so that kinds of thing are told apart at a glance.
func _group(row: Control, title: String) -> HBoxContainer:
	var box := PanelContainer.new()
	var style := StyleBoxFlat.new()
	style.bg_color = Color(1, 1, 1, 0.05)
	style.set_corner_radius_all(6)
	style.set_content_margin_all(4)
	box.add_theme_stylebox_override("panel", style)
	row.add_child(box)
	var inner := VBoxContainer.new()
	inner.add_theme_constant_override("separation", 1)
	box.add_child(inner)
	inner.add_child(_heading(title))
	var tiles := HBoxContainer.new()
	inner.add_child(tiles)
	return tiles

## What a counter button says when hovered, and when its key is pressed while it is greyed.
func _note_row(b: Button, label: String, body: String, why: String = "") -> void:
	b.set_meta("label", "%s  %s" % [b.key_text(), label])
	b.set_meta("why", why)
	b.set_meta("card", {"title": label, "key": b.key_text(), "body": body, "why": why})
	b.set_blocked(why != "")

func _price_card(g: int) -> Dictionary:
	var body := "Your price: %d%%. Click raises it, Shift+click lowers it." % _price(g)
	if g == 3:  # the warehouse's two buyers, side by side
		body += " Thebes' Traders pay %d Silver a good, and sell it on for their own gain; a ship takes it abroad for %d. Boycott it (B) to keep it for your ships." % [maxi(1, (1 if view.is_scarce() else GOODS_PRICE) * _price(g) / 100), SHIP_GOOD_PAY]
	return {"title": GROUPS[g], "key": str(g + 1), "body": body}

func _price(g: int) -> int:
	var me: Dictionary = view.me()
	var price: Array = me.get("price", [100, 100, 100]).duplicate()
	price.append(int(me.get("goods_price", 100)))
	price.append(int(me.get("harbour_price", 100)))
	return int(price[g]) if price.size() > g else 100

func _label(t: String, size: int, c: Color) -> Label:
	var l := Label.new()
	l.text = t
	l.add_theme_font_size_override("font_size", size)
	l.add_theme_color_override("font_color", c)
	return l

func _weapon_name(slot: int) -> String:
	var offers = view.net.weapon_offers if view.net != null and "weapon_offers" in view.net else []
	if offers is Array and offers.size() > slot:
		return WeaponNames.weapon_name(int(offers[slot]))
	return "Weapon %d" % (slot + 1)

func _process(dt: float) -> void:
	if view == null:
		return
	_age += dt
	_age_label.visible = _age < 20.0
	var me: Dictionary = view.me()
	var silver := int(me.get("silver", 0))
	_look += dt
	if me.has("silver") and (_look >= 1.0 or silver < _seen_silver):  # sales, ships home and caravans were silent
		if _seen_silver >= 0 and silver > _seen_silver:
			view.hud.toast("+%d Silver came in" % (silver - _seen_silver))
		_seen_silver = silver
		_look = 0.0
	var match_d: Dictionary = view._world.get("match", {}) if view._world is Dictionary else {}
	deed_label.text = "Profit Kleos  %d / %d" % [int(me.get("kleos", 0)), int(match_d.get("goal", 180))]
	for g in range(5):
		price_tiles[g].set_badge("%d%%" % _price(g))
	var wh := int(me.get("withheld", 0))
	for bit in withhold_buttons:
		var b: Button = withhold_buttons[bit]
		b.button_pressed = (wh >> bit) & 1 == 1
		var good: String = GROUPS[0] if bit == 3 else (GROUPS[1] if bit == 4 else (GROUPS[3] if bit == 5 else _weapon_name(bit)))
		b.self_modulate = Color(2.0, 0.6, 0.5) if b.button_pressed else Color.WHITE  # (red while boycotted)
		b.set_meta("card", {"title": good, "body": "Boycotted: you do not sell it." if b.button_pressed else "Click to boycott."})
	var blockaded := false  # schema.h kObjBlockade: o[6] = 1 once it bites
	for o in view._world.get("objectives", []) if view._world is Dictionary else []:
		blockaded = blockaded or (int(o[1]) == 41 and o.size() > 6 and int(o[6]) == 1)
	var ships := int(me.get("ships", 0))
	var credit := silver < SHIP_COST and ships == 0  # never stuck: one ship may sail on credit
	var no_ship := _why("Both ships are at sea." if ships >= 2 else "", 0 if credit else SHIP_COST, silver)
	var load := mini(int(me.get("warehouse", 0)), SHIP_HOLD)  # what would go aboard if it sailed now
	var pays := SHIP_PAY + load * SHIP_GOOD_PAY - (SHIP_COST if credit else 0)
	var standing := (wh & STANDING_BIT) != 0
	_note_row(ship_button, "Send a ship on credit (pays back %d+)" % pays if credit else "Send a ship (%d Silver, pays %d+)" % [SHIP_COST, pays],
			"It takes %d of your warehouse's goods (%d Silver each, %d at most). Pays 2 more for each good the cities bring to port while it is out (up to 40). %d of 2 at sea. %s%s" % [load, SHIP_GOOD_PAY, SHIP_HOLD, ships, "Standing order ON: they sail by themselves (Shift+click or Shift+S stops it)." if standing else "Shift+click or Shift+S: keep them sailing.", " BLOCKADED: ships wait offshore until you clear the port." if blockaded else ""], no_ship if not standing else "")
	ship_button.set_badge("auto %d/2" % ships if standing else "%d/2" % ships)
	for i in IMPORTS.size():
		_note_row(import_buttons[i], "%s (%d Silver, +8 Kleos)" % [IMPORTS[i][1], IMPORT_COST], "The ship brings %s. You earn the Kleos, not the Silver." % IMPORTS[i][2],
				_why("Both ships are at sea." if ships >= 2 else "", IMPORT_COST, silver))
	var caravans := 0
	var guards := 0  # counted here: `me.guards` on the wire stops at 3, one short of the four allowed
	for u in view._world.get("units", []) if view._world is Dictionary else []:
		if int(u[8]) == int(view.net.me_player):
			caravans += 1 if int(u[5]) == 7 else 0
			guards += 1 if int(u[5]) in [8, 11] else 0
	var waiting: int = view.idle_hands().size()
	_note_row(caravan_button, "Raise a chariot (%d Silver)" % CARAVAN_COST, "%d of 3. It is very fast, and waits for a route: click it, right click a Farm or a trade post.%s" % [caravans, " %d idle now (. finds one)." % waiting if waiting > 0 else ""], _why("You have all three chariots." if caravans >= 3 else "", CARAVAN_COST, silver))
	caravan_button.set_badge("%d idle" % waiting if waiting > 0 else "%d/3" % caravans)
	_note_row(guard_button, "Hire a mercenary (%d Silver)" % GUARD_COST, "Hired blades: %d. Hire as many as you can pay for." % guards, _why("", GUARD_COST, silver))
	guard_button.set_badge(str(guards))
	_note_row(knife_button, "Hire a cutthroat (%d Silver)" % KNIFE_COST, "A blade for hire that strikes from hiding.", _why("", KNIFE_COST, silver))
	var festival := int(match_d.get("festival", 0))
	var price_now := FESTIVAL_COST + 25 * mini(int(me.get("festivals", 0)), 4)  # each costs more than the last
	_note_row(festival_button, "Festival: about %d s left" % festival if festival > 0 else "Hold a festival (%d Silver)" % price_now,
			"For 90 s whatever the cities' Traders sell at the port pays them double, and every 2 loads are a Kleos for you.", _why("The port is blockaded." if blockaded else ("A festival is on." if festival > 0 else ""), price_now, silver))
	festival_button.set_badge("%ds" % festival if festival > 0 else "")
	var bars := int(me.get("adamant", 0))
	var dock := int(me.get("ore_dock", 0))
	var due := int(me.get("ore_due", 0))
	var no_ore := "A ship is already bringing one." if due > 0 else ("Two raw ores are waiting at the dock already." if dock >= 2 else "")
	if int(me.get("craftsman_up", 0)) == 0:
		no_ore = "Athens have no Craftsman to take it yet."
	_note_row(ore_button, "Order raw adamantium (%d Silver)" % ORE_COST, "It lands at the dock in 30 s. Send a chariot to Athens' Craftsman with it.", _why(no_ore, ORE_COST, silver))
	var burning := int(me.get("fire_left", 0))
	var at_dock := int(me.get("fire_dock", 0)) != 0
	var landing := int(me.get("fire_due", 0))
	var no_fire := "A ship is already bringing one." if landing > 0 else ("A sacred fire is waiting at the dock already." if at_dock else "")
	if int(me.get("forge_up", 0)) == 0:
		no_fire = "Thebes have no cracked forge to take it yet."
	var wanted := " Thebes ask for it, with %d raw ore waiting." % int(me.get("fire_ore", 0)) if int(me.get("fire_asked", 0)) != 0 else (" Raw ore waiting in Thebes' forge: %d." % int(me.get("fire_ore", 0)))
	_note_row(fire_button, "Order the sacred fire (%d Silver)" % FIRE_COST, "It lands at the dock in 30 s. Right click Thebes' forge with a chariot to take it there." + wanted, _why(no_fire, FIRE_COST, silver))
	fire_button.set_badge("?" if int(me.get("fire_asked", 0)) != 0 else "")
	for i in 2:
		var city: String = ["Thebes", "Athens"][i]
		_note_row(sell_buttons[i], "Sell a bar to %s (%d)" % [city, BAR_SALE], "They pay %d Silver for one bar." % BAR_SALE, "You have no adamantium to sell." if bars <= 0 else "")
		sell_buttons[i].set_badge(city.left(3))
	var loans: Array = match_d.get("loans", [0, 0, 0, 0, 0, 0])
	for i in 2:
		var city: String = ["Thebes", "Athens"][i]
		var state := int(loans[i * 3])
		var owed := int(loans[i * 3 + 1])
		var left := int(loans[i * 3 + 2])
		var busy := ""
		if state == 1:
			busy = "%s have %d s to take your offer." % [city, left]
		elif state == 2:
			busy = "%s owe you %d, %d s left." % [city, owed, left]
		elif state == 3:
			busy = "%s defaulted: their Silver comes to you until %d is paid." % [city, owed]
		elif left > 0:
			busy = "You can lend to %s again in %d s." % [city, left]
		_note_row(lend_buttons[i], "Lend %s %d Silver" % [city, LOAN_SILVER], "They pay back %d within 4 minutes, out of their sales: +%d Kleos for you. Attacking your chariots while in debt defaults them. No loans in the first 2 minutes." % [LOAN_OWED, LOAN_KLEOS],
				_why(busy, LOAN_SILVER, silver))
		lend_buttons[i].get_meta("card")["cost"] = [["silver", LOAN_SILVER, silver < LOAN_SILVER]]
		lend_buttons[i].set_badge("%s %d" % [city.left(3), owed] if state >= 2 else city.left(3))
	var parts := []
	if bars > 0: parts.append("adamantium %d" % bars)
	if dock > 0: parts.append("%d raw ore at the dock" % dock)
	if due > 0: parts.append("raw ore lands in %ds" % due)
	if at_dock: parts.append("sacred fire at the dock")
	if landing > 0: parts.append("sacred fire lands in %ds" % landing)
	if burning > 0: parts.append("fire burns %d:%02d, %d%% smelted" % [burning / 60, burning % 60, int(me.get("fire_smelt", 0))])
	if ships > 0: parts.append("next ship home in %ds" % int(me.get("ship_s", 0)))
	parts.append("trips %d" % int(me.get("trips", 0)))
	parts.append("warehouse %d goods" % int(me.get("warehouse", 0)))
	status_label.text = ", ".join(parts)

## Why a counter button is greyed (empty when it is not).
func _why(full: String, cost: int, silver: int) -> String:
	if full != "":
		return full
	return "Needs %d more Silver." % (cost - silver) if silver < cost else ""

func _nudge(group: int, delta: int) -> void:
	var price: Array = view.me().get("price", [100, 100, 100]).duplicate()
	price.append(int(view.me().get("goods_price", 100)))
	price.append(int(view.me().get("harbour_price", 100)))
	var cur := int(price[group - 1]) if price.size() >= group else 100
	_send(1, group, clampi(cur + delta, MIN_PCT, MAX_PCT))

func _toggle(bit: int) -> void:
	var wh := int(view.me().get("withheld", 0))
	_send(2, bit, 0 if (wh >> bit) & 1 == 1 else 1)

func _fire() -> void:
	_send(10, 0, 0)

func _ore() -> void:
	_send(8, 0, 0)

func _sell(city: int) -> void:
	_sold_ms = Time.get_ticks_msec()
	_sold_to = ["Thebes", "Athens"][city - 1]
	_send(9, city, 0)

## A sale the server turned down is the buyer's empty purse, not ours.
func sale_refused() -> String:
	return "%s cannot pay %d Silver just now" % [_sold_to, BAR_SALE] if Time.get_ticks_msec() - _sold_ms < 1000 else ""

func sale_full() -> String:
	return "%s already holds 2 bars" % _sold_to if Time.get_ticks_msec() - _sold_ms < 1000 else ""

func _lend(city: int) -> void:
	_send(11, city, 0)

## S or a click sends one ship; with Shift it starts or stops the standing order.
func _ship() -> void:
	_send(12 if Input.is_key_pressed(KEY_SHIFT) else 3, 0, 0)

func _import(what: int) -> void:
	_send(7, what, 0)

func _caravan() -> void:
	_send(5, 0, 0)
	view.hud.toast("The chariot waits at your Exchange: click it (or press .) and right click a Farm or a trade post")

func _guard() -> void:
	_send(4, 0, 0)

func _knife() -> void:
	_send(4, 1, 0)

func _festival() -> void:
	_send(6, 0, 0)

func _send(act: int, a: float, b: float) -> void:
	if view.net == null:
		return
	view.net.send_command({"t": "cmd", "type": "trade", "act": act, "a": a, "b": b})

## The view asks its side panel these two, whichever seat's panel it is.
func refusal() -> String:
	return ""  # nothing to add to the view's own words

func forget_match() -> void:  # a rematch: the new purse is not money that "came in"
	_seen_silver = -1
	_boycott.button_pressed = false

func consume_click(_screen: Vector2) -> bool:
	return false

func key(code: int) -> bool:
	if code >= KEY_1 and code <= KEY_5:  # the number beside a price raises it, with Shift it lowers it
		_nudge(code - KEY_0, -10 if Input.is_key_pressed(KEY_SHIFT) else 10)
		return true
	if code == KEY_B:
		_boycott.button_pressed = not _boycott.button_pressed
		return true
	if code == KEY_S and not view.selected.is_empty():  # with units picked S stops them, as it does for the cities
		return false
	if code == KEY_S and Input.is_key_pressed(KEY_SHIFT):  # (the order can be given with no berth free)
		_ship()
		return true
	var greyed: Button = {KEY_S: ship_button, KEY_C: caravan_button, KEY_G: guard_button, KEY_H: knife_button, KEY_V: festival_button, KEY_Z: import_buttons[0], KEY_X: import_buttons[1], KEY_O: ore_button, KEY_L: fire_button, KEY_N: sell_buttons[0], KEY_M: sell_buttons[1]}.get(code)
	if greyed != null and greyed.disabled:
		view.hud.toast(str(greyed.get_meta("why", "")))
		return true
	if code == KEY_S:
		_ship()
		return true
	if code == KEY_V:
		_festival()
		return true
	if code == KEY_Z or code == KEY_X:
		_import(1 if code == KEY_Z else 2)
		return true
	if code == KEY_L:
		_fire()
		return true
	if code == KEY_O:
		_ore()
		return true
	if code == KEY_N or code == KEY_M:
		_sell(1 if code == KEY_N else 2)
		return true
	if code == KEY_C:
		_caravan()
		return true
	if code == KEY_G:
		_guard()
		return true
	if code == KEY_H:
		_knife()
		return true
	return false
