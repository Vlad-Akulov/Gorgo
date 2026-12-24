extends CanvasLayer
# The Corinthian merchants' counter: Silver, the profit Deed, a markup slider per group of goods, a boycott switch per
# group and per weapon, cargo ships to the port, guards for the shop. The server is the authority (game/src/merchants.cpp).
# Same hooks as the Gods panel: key() and consume_click() are called by the RTS view, which shows the whole map.

const GROUPS := ["Spartan upgrades", "Theban upgrades", "Weapons", "Goods to Traders", "Cities' harbour fee"]
const MIN_PCT := 50
const MAX_PCT := 200
const SHIP_COST := 80
const GUARD_COST := 70
const KNIFE_COST := 40
const MAX_HIRED := 4
const CARAVAN_COST := 40
const FESTIVAL_COST := 100
const IMPORT_COST := 100
const IMPORTS := [["Z", "Arms ship for Thebes", "4 Arms for their doctrines"], ["X", "Timber ship for Athens", "6 timber: their Workshops make double"]]

var view
var deed_label: Label
var status_label: Label
var hint_label: Label
var price_labels := []
var _boycott: Button
var withhold_buttons := {}  # bit -> Button
var ship_button: Button
var guard_button: Button
var knife_button: Button
var caravan_button: Button
var festival_button: Button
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
	for g in range(5):
		var row := HBoxContainer.new()
		var minus := Button.new()
		minus.text = "-"
		minus.custom_minimum_size = Vector2(30, 0)
		minus.tooltip_text = "Lower this price by 10%% (Shift+%d)" % (g + 1)
		minus.pressed.connect(_nudge.bind(g + 1, -10))
		var plus := Button.new()
		plus.text = "+"
		plus.custom_minimum_size = Vector2(30, 0)
		plus.tooltip_text = "Raise this price by 10%% (%d)" % (g + 1)
		plus.pressed.connect(_nudge.bind(g + 1, 10))
		var lab := _label("", 15, Color.WHITE)
		lab.custom_minimum_size = Vector2(230, 0)
		price_labels.append(lab)
		row.add_child(minus)
		row.add_child(plus)
		row.add_child(lab)
		col.add_child(row)
	var boycott := Button.new()
	_boycott = boycott
	boycott.text = "B  Boycott a good (costs you sales)"
	boycott.toggle_mode = true
	col.add_child(boycott)
	var wrow := HFlowContainer.new()
	wrow.custom_minimum_size = Vector2(310, 0)
	wrow.visible = false
	boycott.toggled.connect(func(on: bool) -> void: wrow.visible = on)
	col.add_child(wrow)
	for bit in [3, 4, 5, 0, 1, 2]:
		var b := Button.new()
		b.toggle_mode = true
		b.pressed.connect(_toggle.bind(bit))
		wrow.add_child(b)
		withhold_buttons[bit] = b
	ship_button = Button.new()
	ship_button.pressed.connect(_ship)
	col.add_child(ship_button)
	for i in IMPORTS.size():
		var ib := Button.new()
		ib.pressed.connect(_import.bind(i + 1))
		col.add_child(ib)
		import_buttons.append(ib)
	caravan_button = Button.new()
	caravan_button.pressed.connect(_caravan)
	col.add_child(caravan_button)
	guard_button = Button.new()
	guard_button.pressed.connect(_guard)
	col.add_child(guard_button)
	knife_button = Button.new()
	knife_button.pressed.connect(_knife)
	col.add_child(knife_button)
	festival_button = Button.new()
	festival_button.pressed.connect(_festival)
	col.add_child(festival_button)
	status_label = _label("", 14, Color(1, 0.85, 0.6))
	col.add_child(status_label)
	hint_label = _label("Every 6 Silver of profit is a Kleos.", UiKit.FONT_SMALL, UiKit.MUTED)
	hint_label.autowrap_mode = TextServer.AUTOWRAP_WORD_SMART
	hint_label.custom_minimum_size = Vector2(310, 0)
	col.add_child(hint_label)
	_age_label = hint_label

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
	var price: Array = me.get("price", [100, 100, 100])
	var goods_price := int(me.get("goods_price", 100))
	price.append(goods_price)
	price.append(int(me.get("harbour_price", 100)))
	for g in range(5):
		price_labels[g].text = "%d  %s  %d%%" % [g + 1, GROUPS[g], int(price[g]) if price.size() > g else 100]
	var wh := int(me.get("withheld", 0))
	for bit in withhold_buttons:
		var b: Button = withhold_buttons[bit]
		b.button_pressed = (wh >> bit) & 1 == 1
		b.text = (GROUPS[0] if bit == 3 else (GROUPS[1] if bit == 4 else (GROUPS[3] if bit == 5 else _weapon_name(bit))))
	var ships := int(me.get("ships", 0))
	var credit := silver < SHIP_COST and ships == 0  # never stuck: one ship may sail on credit
	ship_button.text = "S  Send a ship on credit (pays back 40+)" if credit else "S  Send a ship (%d Silver, pays 120+)  %d/2 at sea" % [SHIP_COST, ships]
	ship_button.disabled = ships >= 2 or (silver < SHIP_COST and not credit)
	ship_button.tooltip_text = _why("Both ships are at sea." if ships >= 2 else "", SHIP_COST, silver) if ship_button.disabled else "Pays 2 more for each good brought to the port while it is out (up to 40)."
	for i in IMPORTS.size():
		var ib := import_buttons[i]
		ib.text = "%s  %s (%d Silver, +8 Kleos)" % [IMPORTS[i][0], IMPORTS[i][1], IMPORT_COST]
		ib.disabled = ships >= 2 or silver < IMPORT_COST
		ib.tooltip_text = _why("Both ships are at sea." if ships >= 2 else "", IMPORT_COST, silver) if ib.disabled else "The ship brings %s. You earn the Kleos, not the Silver." % IMPORTS[i][2]
	var caravans := 0
	var guards := 0  # counted here: `me.guards` on the wire stops at 3, one short of the four allowed
	for u in view._world.get("units", []) if view._world is Dictionary else []:
		if int(u[8]) == int(view.net.me_player):
			caravans += 1 if int(u[5]) == 7 else 0
			guards += 1 if int(u[5]) in [8, 11] else 0
	caravan_button.text = "C  Raise a caravan (%d Silver)  %d/3 on the road" % [CARAVAN_COST, caravans]
	caravan_button.disabled = caravans >= 3 or silver < CARAVAN_COST
	caravan_button.tooltip_text = _why("Three caravans are already on the road." if caravans >= 3 else "", CARAVAN_COST, silver)
	var full := "You have all %d hired blades." % MAX_HIRED if guards >= MAX_HIRED else ""
	guard_button.text = "G  Hire a mercenary (%d Silver)  %d/%d" % [GUARD_COST, guards, MAX_HIRED]
	guard_button.disabled = full != "" or silver < GUARD_COST
	guard_button.tooltip_text = _why(full, GUARD_COST, silver)
	knife_button.text = "H  Hire a cutthroat (%d Silver)" % KNIFE_COST
	knife_button.disabled = full != "" or silver < KNIFE_COST
	knife_button.tooltip_text = _why(full, KNIFE_COST, silver)
	var festival := int(match_d.get("festival", 0))
	var price_now := FESTIVAL_COST + 50 * mini(int(me.get("festivals", 0)), 4)  # each costs more than the last
	festival_button.text = "V  Festival: about %d s left" % festival if festival > 0 else "V  Hold a festival (%d Silver)" % price_now
	festival_button.disabled = festival > 0 or silver < price_now
	festival_button.tooltip_text = _why("A festival is on." if festival > 0 else "", price_now, silver) if festival_button.disabled else "For 90 s the cities' Grain sells for double at the port, and every 2 brought is a Kleos for you."
	var parts := []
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

func _ship() -> void:
	_send(3, 0, 0)

func _import(what: int) -> void:
	_send(7, what, 0)

func _caravan() -> void:
	_send(5, 0, 0)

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
	var greyed: Button = {KEY_S: ship_button, KEY_C: caravan_button, KEY_G: guard_button, KEY_H: knife_button, KEY_V: festival_button, KEY_Z: import_buttons[0], KEY_X: import_buttons[1]}.get(code)
	if greyed != null and greyed.disabled:
		view.hud.toast(greyed.tooltip_text)
		return true
	if code == KEY_S:
		_ship()
		return true
	if code == KEY_Z or code == KEY_X:
		_import(1 if code == KEY_Z else 2)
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
