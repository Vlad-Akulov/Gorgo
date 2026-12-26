class_name ShopScreen
extends CanvasLayer
# The Spartan's trading screen (docs/features/shop-screen.md): T beside a buyer opens it, the mouse does the rest.
# At the Exchange it sells what he carries and shows upgrades and weapons as cards; at a post, the dock or a Theban
# Trader it only sells. The server still decides every sale; the match runs on behind it, so a blow closes it.

signal opened
signal closed

const Relic := preload("res://scripts/relic.gd")
const StatusIcons := preload("res://scripts/status_icons.gd")
const SHOP_REACH := 8.0      # trade.h shop_reach, spartan_market_reach
const TRADER_REACH := 6.0    # trade.h trader_reach
const MAX_GEAR := 4          # tannery.h
const SPARE_HIDES := 3
const GOODS_PAY := {"shop": 4, "post": 5, "dock": 6, "trader": 7}  # trade.h
const PELT_PAY := 15
const BAR_PAY := 40
const PLACE := {"shop": "The Corinthian Exchange", "post": "Trade post", "dock": "The dock", "trader": "Theban Trader"}
const CITY := [["Thebes", Net.FACTION_THEBES], ["Athens", Net.FACTION_ATHENS]]  # the order of the server's city_* pairs
const REFUSED := {"cannot_afford": "Not enough Drachma for that", "locked": "Not on sale yet: a later season", "out_of_reach": "Too far from the counter",
	"shop_closed": "The Exchange is shut", "not_allowed": "You cannot do that now", "invalid": "The buyer cannot take that"}

var _shade: ColorRect
var _center: CenterContainer
var _body: VBoxContainer
var _note: Label
var _place := ""     # where he can trade just now: a key of PLACE, or "" for nowhere
var _trader := 0
var _sig := ""       # what the screen was built from: it is only rebuilt when this changes
var _hp := 0
var _asked_at := -10000
var _asked_sale := false


const IconButton := preload("res://scripts/ui/icon_button.gd")


## A card's picture, drawn: the nine upgrades by item id, the weapons by 20 + base (weapon_names.gd).
class Icon extends Control:
	var kind := 0
	var tint := Color.WHITE

	func _draw() -> void:
		var s := size.x
		var p := func(x: float, y: float) -> Vector2: return Vector2(x, y) * s
		var line := func(a: Vector2, b: Vector2, w: float = 0.09) -> void: draw_line(a, b, tint, w * s, true)
		var poly := func(pts: Array) -> void: draw_colored_polygon(PackedVector2Array(pts), tint)
		match kind:
			1:  # linothorax
				poly.call([p.call(0.2, 0.15), p.call(0.38, 0.15), p.call(0.5, 0.3), p.call(0.62, 0.15), p.call(0.8, 0.15), p.call(0.78, 0.85), p.call(0.22, 0.85)])
			2:  # whetted bronze: a blade and its edge's glint
				poly.call([p.call(0.5, 0.05), p.call(0.66, 0.35), p.call(0.58, 0.7), p.call(0.42, 0.7), p.call(0.34, 0.35)])
				line.call(p.call(0.25, 0.72), p.call(0.75, 0.72))
				line.call(p.call(0.5, 0.72), p.call(0.5, 0.95), 0.12)
			3:  # leather grip
				line.call(p.call(0.3, 0.85), p.call(0.7, 0.15), 0.2)
				for i in 3:
					var at: Vector2 = p.call(0.38 + i * 0.1, 0.71 - i * 0.175)
					draw_line(at - p.call(0.12, 0.07), at + p.call(0.12, 0.07), UiKit.OUTLINE, 0.04 * s)
			4:  # greaves
				for x in [0.22, 0.56]:
					poly.call([p.call(x, 0.12), p.call(x + 0.24, 0.12), p.call(x + 0.2, 0.5), p.call(x + 0.17, 0.88), p.call(x + 0.06, 0.88), p.call(x + 0.03, 0.5)])
			5:  # salve
				line.call(p.call(0.5, 0.18), p.call(0.5, 0.82), 0.24)
				line.call(p.call(0.18, 0.5), p.call(0.82, 0.5), 0.24)
			6:  # ram shield
				draw_circle(p.call(0.5, 0.5), 0.42 * s, tint)
				draw_circle(p.call(0.5, 0.5), 0.14 * s, UiKit.OUTLINE)
			7:  # merchant's eye
				poly.call([p.call(0.05, 0.5), p.call(0.3, 0.25), p.call(0.7, 0.25), p.call(0.95, 0.5), p.call(0.7, 0.75), p.call(0.3, 0.75)])
				draw_circle(p.call(0.5, 0.5), 0.17 * s, UiKit.OUTLINE)
			8:  # hearth vow: a flame
				poly.call([p.call(0.5, 0.05), p.call(0.68, 0.38), p.call(0.8, 0.6), p.call(0.66, 0.9), p.call(0.34, 0.9), p.call(0.2, 0.6), p.call(0.36, 0.4), p.call(0.45, 0.55)])
			9:  # long cord: a coil
				for r in [0.4, 0.27, 0.14]:
					draw_arc(p.call(0.5, 0.5), r * s, r * 9.0, r * 9.0 + TAU * 0.85, 32, tint, 0.07 * s, true)
			21:  # bow
				draw_arc(p.call(0.25, 0.5), 0.45 * s, -1.2, 1.2, 24, tint, 0.09 * s, true)
				line.call(p.call(0.41, 0.09), p.call(0.41, 0.91), 0.035)
				line.call(p.call(0.2, 0.5), p.call(0.92, 0.5), 0.05)
			22:  # axe
				line.call(p.call(0.3, 0.92), p.call(0.62, 0.12))
				poly.call([p.call(0.55, 0.1), p.call(0.9, 0.18), p.call(0.82, 0.55), p.call(0.5, 0.38)])
			23:  # maul
				line.call(p.call(0.25, 0.92), p.call(0.6, 0.35))
				line.call(p.call(0.4, 0.14), p.call(0.82, 0.42), 0.3)
			24:  # sword
				line.call(p.call(0.28, 0.75), p.call(0.85, 0.15), 0.14)
				line.call(p.call(0.18, 0.55), p.call(0.48, 0.86))
				line.call(p.call(0.28, 0.75), p.call(0.14, 0.9), 0.12)
			25, 20:  # spear, javelin
				line.call(p.call(0.12, 0.9), p.call(0.72, 0.28), 0.07)
				poly.call([p.call(0.95, 0.05), p.call(0.84, 0.36), p.call(0.66, 0.34), p.call(0.64, 0.16)])


func _ready() -> void:
	layer = 52  # over pacts and banners, which would cover the cards; under Relations and the Esc help
	visible = false
	add_to_group(UiKit.COVER)
	_shade = ColorRect.new()
	_shade.color = Color(0, 0, 0, 0.45)
	_shade.set_anchors_and_offsets_preset(Control.PRESET_FULL_RECT)
	add_child(_shade)
	_center = CenterContainer.new()
	_center.set_anchors_preset(Control.PRESET_TOP_LEFT)
	add_child(_center)
	var panel := PanelContainer.new()
	panel.add_theme_stylebox_override("panel", UiKit.panel_style(0.96))
	_center.add_child(panel)
	_body = VBoxContainer.new()
	_body.add_theme_constant_override("separation", 8)
	panel.add_child(_body)
	Net.command_result.connect(_on_command_result)
	Net.new_match.connect(close)


func is_open() -> bool:
	return visible


func open() -> bool:
	_look()
	if _place == "":
		return false
	_sig = ""
	_note = null
	_hp = int(_hero()[6])
	visible = true
	_refresh()
	opened.emit()
	return true


func close() -> void:
	if not visible:
		return
	visible = false
	closed.emit()


func _input(event: InputEvent) -> void:
	var k := event as InputEventKey
	if not visible or k == null or not k.pressed or k.echo:
		return
	if k.keycode == KEY_ESCAPE or k.keycode == KEY_T:
		close()
		get_viewport().set_input_as_handled()
	elif k.keycode >= KEY_1 and k.keycode <= KEY_9:  # the number in an upgrade tile's corner buys it, as a click does
		var card := _body.find_child("Buy_%d" % (k.keycode - KEY_0), true, false) as IconButton
		if card != null:
			if card.disabled:
				_note.text = str(card.about.call().why)
			else:
				card.pressed.emit()
		get_viewport().set_input_as_handled()


func _unhandled_key_input(event: InputEvent) -> void:
	var k := event as InputEventKey
	if not visible and k != null and k.pressed and not k.echo and k.keycode == KEY_T and not UiKit.covered(get_tree()):
		if open():
			get_viewport().set_input_as_handled()
		else:
			_say_why_not()


## T did nothing: say what is out of reach. Fallen, he has the countdown to tell him.
func _say_why_not() -> void:
	var hero := _hero()
	var shop = Net.world.get("shop", null)
	if hero.size() < 8 or (int(hero[7]) & 8) != 0 or int(hero[6]) <= 0 or not shop is Dictionary:
		return
	var at := Vector2(float(hero[1]), float(hero[2]))
	var far := int(at.distance_to(Vector2(float(shop.get("x", 0)), float(shop.get("y", 0)))))
	var why := "Nobody down here trades" if MazeView.inside(at.x) or HadesView.inside(at.x) else "Too far to trade: stand at the Exchange's stalls, %d m from here" % far
	get_node("/root/WorldEventsHud").call("answer", why)


func _process(_dt: float) -> void:
	if not visible:
		return
	_look()
	var hero := _hero()
	if _place == "" or int(Net.world.get("match", {}).get("phase", 1)) == 2 or int(hero[6]) < _hp:
		close()  # walked off, fell, the match ended, or something is hurting him
		return
	_hp = int(hero[6])
	_refresh()


func _hero() -> Array:
	return Net.local_hero()


## Where he stands: the Exchange first, then a Trader beside him, then a post or the dock.
func _look() -> void:
	_place = ""
	_trader = 0
	var hero := _hero()
	if hero.size() < 8 or (int(hero[7]) & 8) != 0 or int(hero[6]) <= 0:
		return
	var at := Vector2(float(hero[1]), float(hero[2]))
	var near := func(d: Dictionary, reach: float) -> bool: return at.distance_to(Vector2(float(d.get("x", 0)), float(d.get("y", 0)))) <= reach
	var w: Dictionary = Net.world
	var shop = w.get("shop", null)
	if shop is Dictionary and near.call(shop, SHOP_REACH):
		_place = "shop"
		return
	var best := TRADER_REACH
	for u in w.get("units", []):
		var d := at.distance_to(Vector2(float(u[1]), float(u[2])))
		if int(u[5]) == 7 and d <= best:
			best = d
			_trader = int(u[0])
	if _trader != 0:
		_place = "trader"
		return
	var post := INF
	for o in w.get("objectives", []):
		if int(o[1]) == 4:
			post = minf(post, at.distance_to(Vector2(float(o[2]), float(o[3]))))
	var port = w.get("port", null)
	var dock := at.distance_to(Vector2(float(port.get("x", 0)), float(port.get("y", 0)))) if port is Dictionary else INF
	if minf(post, dock) <= SHOP_REACH:
		_place = "post" if post <= dock else "dock"


# ---- what he can sell -------------------------------------------------------------------------------

## Drachma for `n` things at `each`, with his Merchant's eye and Hermes' blessing, and halved while the Gods' bad harvest lasts.
func _pay(n: int, each: float) -> int:
	var lv: Array = Net.world.get("me", {}).get("lv", [])
	var eye := int(lv[6]) if lv.size() > 6 else 0
	var lean := 0.5 if _takes(7) == 1 else 1.0  # gods.h harvest_income_pct
	var hermes := 1.25 if StatusIcons.favoured(3) else 1.0  # Favour::Hermes, TradeConfig::hermes_pct
	return int(n * each * (100 + 10 * eye) / 100.0 * lean * hermes)


## What a good fetches where he stands: the fair at the port doubles the dock's price.
func _goods_each() -> int:
	var each: int = GOODS_PAY[_place]
	var events: Array = Net.world.get("objectives", []).filter(func(o: Array) -> bool: return int(o[1]) == 12)
	if _place == "dock" and events.any(func(o: Array) -> bool: return int(o[5]) == 8):
		each *= 2
	if (_place == "dock" or _place == "post") and events.any(func(o: Array) -> bool: return int(o[5]) == 22 and int(o[6]) <= 60):  # the Olympic truce holds
		each *= 2
	return each


## How many the buyer would take now (the server's count, Sim::SaleRoom).
func _takes(i: int) -> int:
	var a: Array = Net.world.get("me", {}).get("takes", [])
	return int(a[i]) if a.size() > i else 0


func _pair(key: String, i: int) -> int:
	var a: Array = Net.world.get("me", {}).get(key, [0, 0])
	return int(a[i]) if a.size() > i else 0


## The offers for pelts or bars, best paying city first: [{city, faction, n, pay, why}]. `why` is set when it cannot buy.
func _offers(kind: String) -> Array:
	var have := int(Net.world.get("me", {}).get("pelts" if kind == "pelts" else "adamant", 0))
	var out := []
	for i in CITY.size():
		var safe := _pair("city_safe", i) == 1
		var n := mini(have, _takes((1 if kind == "pelts" else 3) + i))
		var why := ""
		if n <= 0:
			if kind == "pelts" and MAX_GEAR + SPARE_HIDES - _pair("city_gear", i) - _pair("city_pelts", i) <= 0:
				why = "has all the hides it can use"
			else:
				why = "cannot pay yet"
		out.append({"city": CITY[i][0], "faction": CITY[i][1], "n": maxi(n, 0), "why": why, "safe": safe, "i": i,
			"pay": 0 if why != "" else _pay(n, (PELT_PAY if kind == "pelts" else BAR_PAY) * (1.5 if safe else 1.0))})
	# Equal pay goes to the city that is behind, so that selling everything does not feed the leader.
	var m: Dictionary = Net.world.get("match", {})
	out.sort_custom(func(a: Dictionary, b: Dictionary) -> bool:
		if a.pay != b.pay:
			return a.pay > b.pay
		return int(m.get(str(a.city).to_lower(), 0)) < int(m.get(str(b.city).to_lower(), 0)))
	return out


func _goods_command() -> Dictionary:
	var c := {"t": "cmd", "type": "sell"}
	if _place == "trader":
		c["target"] = _trader
	return c


## Everything at once: the commands, what they bring, and who gets what, in words.
func _sell_all() -> Dictionary:
	var me: Dictionary = Net.world.get("me", {})
	var cmds := []
	var pay := 0
	var words: Array[String] = []
	var goods := mini(int(me.get("goods", 0)), _takes(0))
	if goods > 0:
		cmds.append(_goods_command())
		pay += _pay(goods, _goods_each())
		words.append("%d goods" % goods)
	if _place == "shop":
		var pelts_to := -1
		for kind: String in ["pelts", "adamant"]:
			if int(me.get(kind, 0)) <= 0:
				continue
			var best: Dictionary = _offers(kind)[0]
			if best.why != "":
				continue
			var n: int = best.n
			var got: int = best.pay
			if kind == "pelts":
				pelts_to = best.i
			elif best.i == pelts_to:  # that city will have paid for the pelts first
				n = mini(int(me.get(kind, 0)), _takes(5 + best.i))
				got = _pay(n, BAR_PAY * (1.5 if best.safe else 1.0))
				if n <= 0:
					continue
			cmds.append({"t": "cmd", "type": "sell", kind: best.faction})
			pay += got
			words.append("%d %s to %s" % [n, "pelts" if kind == "pelts" else "adamantium", best.city])
	return {"cmds": cmds, "pay": pay, "words": ", ".join(words)}


# ---- the screen -------------------------------------------------------------------------------------

func _refresh() -> void:
	var me: Dictionary = Net.world.get("me", {})
	var shop: Dictionary = Net.world.get("shop", {}) if Net.world.get("shop", null) is Dictionary else {}
	var sig := str([_place, _trader, me.get("drachma"), me.get("goods"), me.get("pelts"), me.get("adamant"), me.get("lv"), me.get("arsenal"), me.get("standing"),
		me.get("reroll"), me.get("city_gear"), me.get("city_pelts"), me.get("city_safe"), me.get("takes"), _goods_each(), _pay(100, 1.0), shop.get("open"), shop.get("season"),
		shop.get("markup"), shop.get("withheld"), shop.get("till"), Net.weapon_offers, get_viewport().get_visible_rect().size])
	if sig == _sig:
		return
	_sig = sig
	var note := _note.text if _note != null else ""
	for c in _body.get_children():
		_body.remove_child(c)
		c.queue_free()

	var head := HBoxContainer.new()
	head.add_theme_constant_override("separation", 24)
	_body.add_child(head)
	var title := UiKit.label(PLACE[_place], UiKit.FONT_TITLE, UiKit.accent_text())
	title.size_flags_horizontal = Control.SIZE_EXPAND_FILL
	head.add_child(title)
	head.add_child(UiKit.label("Drachma %d" % int(me.get("drachma", 0)), UiKit.FONT_HEAD, UiKit.GOLD_TEXT))
	head.add_child(_button("Close  (T)", close))

	var cols := HBoxContainer.new()
	cols.add_theme_constant_override("separation", 16)
	_body.add_child(cols)
	cols.add_child(_selling(me, shop))
	if _place == "shop":
		cols.add_child(_buying(me, shop))
	_note = UiKit.label(note, UiKit.FONT_BODY, UiKit.WARN)
	_body.add_child(_note)

	var win := get_viewport().get_visible_rect().size
	var need := (_center.get_child(0) as Control).get_combined_minimum_size() + Vector2(16, 16)
	var f := minf(1.0, minf(win.x / need.x, win.y / need.y))
	_center.scale = Vector2(f, f)
	_center.position = Vector2.ZERO
	_center.size = win / f


func _button(text: String, pressed: Callable, off := false) -> Button:
	var b := Button.new()
	b.text = text
	b.disabled = off
	b.focus_mode = Control.FOCUS_NONE
	b.pressed.connect(pressed)
	return b


func _send(cmds: Array) -> void:
	_asked_at = Time.get_ticks_msec()
	_asked_sale = not cmds.is_empty() and cmds[0].type == "sell"
	if _note != null:
		_note.text = ""
	for c: Dictionary in cmds:
		Net.send_command(c)


func _selling(me: Dictionary, shop: Dictionary) -> VBoxContainer:
	var col := VBoxContainer.new()
	col.add_theme_constant_override("separation", 6)
	col.custom_minimum_size = Vector2(330, 0)
	col.add_child(UiKit.label("Sell", UiKit.FONT_HEAD, UiKit.accent_text()))
	var shut := _place == "shop" and not bool(shop.get("open", true))
	var all := _sell_all()
	var big := _button("Sell everything   +%d Drachma" % all.pay if all.cmds.size() > 0 else "Nothing to sell", func() -> void: _send(all.cmds), all.cmds.is_empty() or shut)
	big.name = "SellAll"
	big.custom_minimum_size = Vector2(330, 48)
	col.add_child(big)
	if all.words != "":
		var what := UiKit.label(all.words, UiKit.FONT_SMALL, UiKit.MUTED)
		what.autowrap_mode = TextServer.AUTOWRAP_WORD_SMART
		what.custom_minimum_size = Vector2(330, 0)
		col.add_child(what)
	var goods := int(me.get("goods", 0))
	if goods > 0:
		var n := mini(goods, _takes(0))
		var text := "%d goods: the buyer can take none now" % goods
		if n > 0:
			text = "%d goods   +%d" % [n, _pay(n, _goods_each())] if n == goods else "%d of %d goods   +%d" % [n, goods, _pay(n, _goods_each())]
		var b := _button(text, func() -> void: _send([_goods_command()]), shut or n <= 0)
		b.name = "SellGoods"
		col.add_child(b)
	if _place != "shop":
		if int(me.get("pelts", 0)) + int(me.get("adamant", 0)) > 0:
			col.add_child(UiKit.label("Pelts and adamantium sell at the Exchange", UiKit.FONT_SMALL, UiKit.MUTED))
		return col
	for kind: String in ["pelts", "adamant"]:
		var have := int(me.get(kind, 0))
		if have <= 0:
			continue
		col.add_child(UiKit.label("%d %s: %s" % [have, "pelts" if kind == "pelts" else "adamantium", "arm a city's spearmen" if kind == "pelts" else "a city's heaviest troops"], UiKit.FONT_SMALL))
		var offers := _offers(kind)
		offers.sort_custom(func(a: Dictionary, b: Dictionary) -> bool: return a.faction > b.faction)  # Athens, then Thebes: a fixed place to click
		for o: Dictionary in offers:
			var some: String = "" if o.n >= have else "   %d of %d" % [o.n, have]
			var text: String = "%s %s" % [o.city, o.why] if o.why != "" else "To %s%s   +%d%s" % [o.city, some, o.pay, "  (friend's price)" if o.safe else ""]
			var faction: int = o.faction
			var b := _button(text, func() -> void: _send([{"t": "cmd", "type": "sell", kind: faction}]), o.why != "" or shut)
			b.name = "Sell_%s_%s" % [kind, o.city]
			col.add_child(b)
	return col


func _buying(me: Dictionary, shop: Dictionary) -> VBoxContainer:
	var col := VBoxContainer.new()
	col.add_theme_constant_override("separation", 6)
	var open_now := bool(shop.get("open", true))
	var withheld := int(shop.get("withheld", 0))
	var season := int(shop.get("season", 1))
	var purse := int(me.get("drachma", 0))
	var standing := int(me.get("standing", 0))
	var head := "Upgrades"
	if not open_now:
		head = "The Exchange is shut: it has been looted"
	elif withheld & 8:
		head = "Upgrades: Corinth is boycotting you"
	elif standing > 0:
		head = "Upgrades   (%d%% off for you)" % standing
	col.add_child(UiKit.label(head, UiKit.FONT_HEAD, UiKit.accent_text()))
	var grid := GridContainer.new()
	grid.columns = 5
	grid.add_theme_constant_override("h_separation", 6)
	grid.add_theme_constant_override("v_separation", 6)
	col.add_child(grid)
	var lv: Array = me.get("lv", [])
	for it: Dictionary in ShopItems.SPARTAN:
		var level := int(lv[it.id - 1]) if lv.size() >= it.id else 0
		var levels: int = it.cost.size()
		var price := 0
		var status := "Fully upgraded"
		var can := false
		if level < levels:
			if season < int(it.season[level]):
				status = "On sale from season %d" % int(it.season[level])
			else:
				price = ShopItems.price(it, level, standing, ShopItems.markup(shop, 0))
				can = purse >= price and open_now and not withheld & 8
				status = "%d Drachma%s" % [price, "" if purse >= price else "   (%d short)" % (price - purse)]
		grid.add_child(_card("Buy_%d" % it.id, int(it.id), it.name, it.what, "%d/%d" % [level, levels], status, can, int(it.id), price))
	col.add_child(UiKit.label("Weapons", UiKit.FONT_HEAD, UiKit.accent_text()))
	var row := GridContainer.new()
	row.columns = 3
	row.add_theme_constant_override("h_separation", 6)
	col.add_child(row)
	var arsenal: Array = me.get("arsenal", [])
	for slot in mini(3, Net.weapon_offers.size()):
		var code := int(Net.weapon_offers[slot])
		var base := WeaponNames.base_of(code)
		var effect: String = WeaponNames.EFFECTS[WeaponNames.effect_of(code)]
		var what: String = WeaponNames.TRICK.get(base, "")
		if effect != "":
			what = str(WeaponNames.MELEE_BLURB.get(effect, WeaponNames.BLURB[effect]) if WeaponNames.MELEE[base] else WeaponNames.BLURB[effect]) + ("; " + what if what != "" else "")
		var owned := arsenal.any(func(mine: Variant) -> bool: return int(mine) == code)
		var price := ShopItems.charged(WeaponNames.PRICES[slot], 0, ShopItems.markup(shop, 2))
		var out := bool(withheld >> slot & 1)
		var status := "Owned" if owned else ("Boycotted" if out else "%d Drachma%s" % [price, "" if purse >= price else "   (%d short)" % (price - purse)])
		what = ("Melee. " if WeaponNames.MELEE[base] else "Thrown. ") + what
		row.add_child(_card("Weapon_%d" % slot, 20 + base, WeaponNames.weapon_name(code), what, "", status, not owned and not out and open_now and purse >= price, 21 + slot, 0 if owned or out else price))
	var foot := HBoxContainer.new()
	foot.add_theme_constant_override("separation", 6)
	col.add_child(foot)
	var roll := ShopItems.charged(int(me.get("reroll", 40)), 0, ShopItems.markup(shop, 2))
	var again := _button("Three other weapons   %d Drachma" % roll, func() -> void: _send([{"t": "cmd", "type": "buy", "item": 24}]), not open_now or purse < roll)  # weapons.h kRerollItem
	again.name = "Reroll"
	foot.add_child(again)
	var banners := int(me.get("standards", 0))  # bits 0-1 planted, bits 2-4 where the next one is (sim.h Banner)
	var at_hand: int = (banners >> 2) & 7
	var short := purse < 40
	var why: String = ["Three of yours stand already" if banners & 3 == 3 else "You need 40 Drachma" if short else "" if open_now else "The shop is closed", "Your Standard is on its way", "Your Standard waits at the dock", "You carry a Standard", "Your Standard lies out there"][at_hand]
	var flag := _deed("Standard", "flag", "", "40" if at_hand == 0 else "✓", {"title": "Order a Standard", "cost": [["drachma", 40, short]] if at_hand == 0 else [], "why": why,
		"body": "Lands at the dock 25 s later. Fetch it and plant it with E: 1 Kleos every 4 s while it stands. Plant up to three: with all three up only you earn Kleos. By a mine, a trade post or a town it takes from them too."},
		25, not open_now or at_hand != 0 or banners & 3 == 3 or short)  # weapons.h kStandardItem
	foot.add_child(flag)
	_relic_gifts(foot, open_now)
	if season >= 4:
		var loot := _button("Loot the till (%d)" % int(shop.get("till", 0)), func() -> void: _send([{"t": "cmd", "type": "loot"}]), not open_now or int(shop.get("till", 0)) <= 0)
		loot.name = "Loot"
		foot.add_child(loot)
	return col


## While he carries the Palladium: hand it to a city, which pays him for it and has its boon from then on.
func _relic_gifts(row: Control, open_now: bool) -> void:
	if not Net.world.get("objectives", []).any(func(o: Array) -> bool: return int(o[1]) == Relic.KIND and int(o[5]) == Relic.HERO):
		return
	for side: int in [Relic.THEBES, Relic.ATHENS, Relic.CORINTH]:
		var city: String = Relic.SIDES[side]
		row.add_child(_deed("Relic%s" % city, {Relic.THEBES: "pop", Relic.ATHENS: "temple", Relic.CORINTH: "silver"}[side], city, "+60",
			{"title": "Give the Palladium to %s" % city, "why": "" if open_now else "The shop is closed",
			"body": "Costs you the Palladium. You are paid 60 Drachma and 5 Kleos. From then on %s. While you keep it: %s." % [Relic.BOONS[side], Relic.BOONS[Relic.SPARTA]]},
			40 + side, not open_now))  # weapons.h kRelicGiftBase


## A deed at the counter that is not a piece of gear: one of the game's symbols, its price (or pay) in the corner.
func _deed(node: String, symbol: String, corner: String, badge: String, about: Dictionary, item: int, off: bool) -> IconButton:
	var b := IconButton.new("", func() -> Dictionary: return about)
	b.pressed.connect(func() -> void: _send([{"t": "cmd", "type": "buy", "item": item}]))
	b.name = node
	b.set_symbol(symbol)
	b.set_level(corner)
	b.set_badge(badge)
	b.set_blocked(off)
	return b


## One thing for sale: a square with its drawing, its level and its price. Hovering says the rest.
func _card(node: String, icon: int, title: String, what: String, corner: String, status: String, can: bool, item: int, price: int) -> Button:
	var key := str(item) if item <= 9 else ""
	var about := {"title": title, "body": what, "why": "" if can else status}
	if price > 0:
		about["cost"] = [["drachma", price, not can and "short" in status]]
	var b := IconButton.new(key, func() -> Dictionary: return about)
	b.pressed.connect(func() -> void: _send([{"t": "cmd", "type": "buy", "item": item}]))
	b.name = node
	b.custom_minimum_size = Vector2(86, 86)
	var picture := Icon.new()
	picture.kind = icon
	picture.tint = UiKit.accent_text() if can else UiKit.MUTED.darkened(0.3)
	picture.set_anchors_and_offsets_preset(Control.PRESET_CENTER, Control.PRESET_MODE_MINSIZE)
	picture.custom_minimum_size = Vector2(44, 44)
	picture.offset_left = -22
	picture.offset_top = -24
	picture.offset_right = 22
	picture.offset_bottom = 20
	picture.mouse_filter = Control.MOUSE_FILTER_IGNORE
	b.add_child(picture)
	b.set_level(corner)
	b.set_badge(str(price) if price > 0 else ("✓" if status in ["Owned", "Fully upgraded"] else "✗"))
	b.disabled = not can
	return b


func _on_command_result(r: Dictionary) -> void:
	if visible and _note != null and Time.get_ticks_msec() - _asked_at < 1500:
		var res := str(r.get("result", "ok"))
		if res != "ok":
			_note.text = "The buyer cannot pay for that" if _asked_sale and res == "cannot_afford" else REFUSED.get(res, "")
