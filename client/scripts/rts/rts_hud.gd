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
	9: "Hoplite: two side by side stop every throw.",
	10: "Siege machine that shoots heavy bolts.",
}
const DOCTRINES := [
	{"id": 1, "name": "Phalanx", "key": "Z", "what": "60 s: the hero deals 35% less damage to your units."},
	{"id": 2, "name": "Sappers", "key": "X", "what": "60 s: your units wreck Spartan Standards more than twice as fast."},
	{"id": 3, "name": "Hounds", "key": "C", "what": "60 s: your units move 30% faster."},
	{"id": 4, "name": "Hecatomb", "key": "T", "what": "Lifts the Gods' bad harvest and holds it off for 60 s."},
	{"id": 5, "name": "Smugglers", "key": "R", "what": "60 s: no Corinthian markup, raised port fee or boycott on Thebes."},
]
# What the scouts see the rival doing; index = the threat, which is also the id of the doctrine that answers it.
const THREATS := ["All quiet. No rival needs answering.", "The hero is cutting your soldiers down.", "The hero has planted a Standard: it earns him Kleos.",
	"The hero is raiding your mines.", "The Gods have cursed your harvest.", "Corinth is charging you more."]
const DOCTRINE_S := 60
const REST_S := 25
const SOW_ATHENS := [
	{"kind": 4, "name": "Worker", "cost": 12, "key": "1"},
	{"kind": 7, "name": "Trader", "cost": 25, "key": "2"},
	{"kind": 5, "name": "Slinger", "cost": 40, "key": "3"},
	{"kind": 9, "name": "Hoplite", "cost": 70, "key": "4"},
	{"kind": 3, "name": "Champion", "cost": 0, "key": "5"},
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

var view
var bronze_label: Label
var hire_button: Button
var rations_button: Button
var forge_button: Button   # Athens: Grain to the forge or to market
var _minimap_frame: PanelContainer
var _refresh_in := 0.0
var _shown := ""  # the selection and order mode the panel was last drawn for
var pop_label: Label
var score_label: Label
var clock_label: Label
var banner: Label
var idle_button: Button
var info_label: Label
var hint_label: Label
const HIRE_HELP := "Pay Corinth for a guard of your own (two at most). He takes no room under your population cap: right click a Trader to have them walk with it."
var sow_hint: Label     # says what the panel is for, and why a button is greyed out
var shop_row: Control   # the shop buttons, shown only while a unit stands at the shop
var goal_label: Label   # the objective, shown for the first minute
var scoring_label: Label  # Thebes: what earns Kleos besides hunting, and how much it has
var trade_label: Label    # both cities: the pact between them and what is on the road
var pact_button: Button
var _age := 0.0
var alarm_label: Label
var _alarm_time := 0.0
var toast_label: Label
var field_label: Label
var field_bar: ProgressBar
var sow_buttons := {}
var build_button: Button
var house_buttons := {}  # building kind -> button (tiered economy)
var doctrine_label: Label
var doctrine_buttons := {}
var policy_buttons: Array[Button] = []  # Athens: the price of Arms to Thebes
var _doctrine_seen := 0
var _doctrine_since := 0
var _resting_since := 0
var _was_resting := false
var _last_result := ""  # what the last doctrine achieved: it stays in the report until the next one
var shop_label: Label
var shop_buttons := {}
var minimap
var bottom_panel: Control  # the Theban order panel (hidden for the Gods)
var box_layer: Control
var _column: VBoxContainer  # the bottom panel's rows
var _city: VBoxContainer    # the city's orders, put away while a building is picked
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

	goal_label = _label("Sell Grain and Arms for Kleos: keep a Farm, a Trader and a Workshop working." if view.athens else "Sow Workers (4) for silver, then hunt the Spartan. Park 4+ fighters at a watch-fire to light it.", 20, Color(1, 0.95, 0.75))
	goal_label.add_theme_stylebox_override("normal", UiKit.panel_style())  # it sits over the map: give it a backing
	goal_label.set_anchors_preset(Control.PRESET_CENTER_TOP)
	goal_label.position = Vector2(-420, 56)
	goal_label.custom_minimum_size = Vector2(840, 0)
	goal_label.autowrap_mode = TextServer.AUTOWRAP_WORD_SMART
	goal_label.horizontal_alignment = HORIZONTAL_ALIGNMENT_CENTER
	goal_label.add_theme_color_override("font_outline_color", Color(0.05, 0.03, 0.08))
	goal_label.add_theme_constant_override("outline_size", 6)
	goal_label.visible = false  # until the first world says which seat and phase this is
	add_child(goal_label)

	scoring_label = _label("", 13, Color(0.95, 0.92, 1.0))
	scoring_label.add_theme_stylebox_override("normal", UiKit.panel_style(0.8))
	scoring_label.position = Vector2(10, 50)
	scoring_label.visible = false
	add_child(scoring_label)
	trade_label = _label("", 13, Color(1.0, 0.93, 0.7))
	trade_label.add_theme_stylebox_override("normal", UiKit.panel_style(0.8))
	trade_label.visible = false
	add_child(trade_label)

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
	# Thebes' counter doctrines: what the scouts report, and three answers bought with Athenian Arms.
	doctrine_label = _label("", 14, UiKit.accent_text() if view.athens else Color(1.0, 0.85, 0.5))
	_city = VBoxContainer.new()  # everything the city as a whole can order
	col.add_child(_city)
	_city.add_child(doctrine_label)
	var drow := HBoxContainer.new()
	_city.add_child(drow)
	drow.visible = not view.athens
	# Athens reads this line too: there it is the market report (_update_market).
	if view.athens:
		var prow := HBoxContainer.new()
		_city.add_child(prow)
		for spec in [[1, "Z Fair price\n%d silver" % view.arm_price(0)], [2, "X Dear\n%d silver" % view.arm_price(1)]]:
			var pb := Button.new()
			pb.text = spec[1]
			pb.custom_minimum_size = Vector2(104, 42)
			pb.tooltip_text = "What Thebes pay you for an Arm. To stop selling altogether, set them as enemy in Relations (`)."
			var act: int = spec[0]
			pb.pressed.connect(func(): view.arms_policy(act))
			prow.add_child(pb)
			policy_buttons.append(pb)
		forge_button = Button.new()
		forge_button.custom_minimum_size = Vector2(104, 42)
		forge_button.tooltip_text = "Forge first feeds your Workshop and ships what is left. Market first ships it all: silver and Kleos now, no new Arms."
		forge_button.pressed.connect(func(): view.market_policy())
		prow.add_child(forge_button)
	for d in DOCTRINES:
		var db := Button.new()
		db.text = "%s %s\n2 arms" % [d.key, d.name]
		db.tooltip_text = d.what
		db.custom_minimum_size = Vector2(96, 42)
		var did: int = d.id
		db.pressed.connect(func(): view.doctrine(did))
		drow.add_child(db)
		doctrine_buttons[did] = db
	var arms_go := Button.new()
	arms_go.text = "H Buy Arms\nsend units"
	arms_go.custom_minimum_size = Vector2(104, 42)
	arms_go.tooltip_text = "Send the selected units to Athens' workshop: it sells them an Arm while one stands there."
	arms_go.pressed.connect(func(): view.send_to_workshop())
	drow.add_child(arms_go)
	pact_button = Button.new()
	pact_button.text = "O Sign\nthe pact"
	pact_button.custom_minimum_size = Vector2(96, 42)
	pact_button.self_modulate = Color(1.6, 1.4, 0.6)
	pact_button.visible = false
	pact_button.pressed.connect(func(): view.sign_pact())
	if view.athens:
		policy_buttons[0].get_parent().add_child(pact_button)
	else:
		drow.add_child(pact_button)
	shop_label = _label("", 14, Color(1.0, 0.7, 0.95))
	shop_label.autowrap_mode = TextServer.AUTOWRAP_WORD_SMART
	_city.add_child(shop_label)
	var srow := HBoxContainer.new()
	_city.add_child(srow)
	srow.visible = false
	for it in ShopItems.THEBES:
		var sb := Button.new()
		sb.text = it.name
		sb.custom_minimum_size = Vector2(100, 36)
		sb.pressed.connect(func(): view.buy(it.id))
		srow.add_child(sb)
		shop_buttons[it.id] = sb
	rations_button = Button.new()
	rations_button.custom_minimum_size = Vector2(96, 42)
	rations_button.tooltip_text = "Your Traders buy Grain at Athenian Farms. Sell it at the port for silver, or bring it home: while fed, every Theban heals 2 health a second."
	rations_button.pressed.connect(func(): view.rations_policy())
	drow.add_child(rations_button)
	hire_button = Button.new()
	hire_button.text = "I Hire guard\n120 silver"
	hire_button.custom_minimum_size = Vector2(104, 42)
	hire_button.tooltip_text = HIRE_HELP
	hire_button.pressed.connect(func(): view.hire_guard())
	drow.add_child(hire_button)
	var go := Button.new()
	go.text = "G Shop"
	go.custom_minimum_size = Vector2(78, 46)
	go.tooltip_text = "Send the selected units to the Corinthian Exchange"
	go.pressed.connect(func(): view.send_to_shop())
	drow.add_child(go)
	go.visible = not view.athens  # the Exchange sells to Thebes and Sparta only
	shop_row = srow
	hint_label = _label(UiKit.hint_for(int(view.net.me_faction) if (view.side_panel != null or view.athens) else Net.FACTION_THEBES), UiKit.FONT_SMALL, UiKit.MUTED)
	col.add_child(hint_label)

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
	var now := "%s %d %s %s" % [view.selected.keys(), view.selected_field, view.build_mode, view.attack_armed]
	if _refresh_in <= 0.0 or now != _shown:
		_refresh_in = 0.1
		_shown = now
		_refresh()
	_make_room()


## A container grows with its rows but does not shrink back by itself: the panel goes back to what it needs.
func _shrink() -> void:
	var need := bottom_panel.get_combined_minimum_size()
	if not bottom_panel.size.is_equal_approx(need):
		bottom_panel.offset_left = 0.0
		bottom_panel.offset_right = 0.0
		bottom_panel.offset_top = -10.0
		bottom_panel.offset_bottom = -10.0


## With a unit at the Exchange the bottom panel is nearly as wide and tall as a 1280x720 window: the minimap and the
## messages move up out of its way instead of going under it.
func _make_room() -> void:
	var floor_y := get_viewport().get_visible_rect().size.y
	var top := floor_y
	if bottom_panel.visible:
		top = bottom_panel.position.y
	var covers := bottom_panel.visible and bottom_panel.position.x < _minimap_frame.position.x + _minimap_frame.size.x
	_minimap_frame.position.y = (top - 6.0 if covers else floor_y - 8.0) - _minimap_frame.size.y
	if trade_label.visible:  # the lifted minimap would lie over the pact: that moves to the other corner
		var under := trade_label.position.y + trade_label.size.y > _minimap_frame.position.y
		trade_label.position.x = get_viewport().get_visible_rect().size.x - trade_label.size.x - 10.0 if under else 10.0
		if under:
			trade_label.position.y = 50.0
		# The pop-up menus stand in the bottom right corner and may reach up to it: then it steps left of them.
		for menu_name in ["BuildMenu", "ContextMenu", "RoutePanel"]:
			var menu: Control = get_node_or_null(menu_name)
			if menu != null and menu.visible and menu.get_rect().intersects(trade_label.get_rect()):
				trade_label.position.x = menu.position.x - trade_label.size.x - 8.0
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
		_update_market(me)
	var pop: int = int(me.get("pop", 0))
	var pop_cap: int = int(me.get("pop_cap", 0))
	rations_button.visible = not view.athens and view.is_tiered()
	if not view.athens:
		hire_button.visible = view.is_scarce()
	var hire_no: String = view.hire_why()
	hire_button.disabled = hire_no != ""
	hire_button.tooltip_text = hire_no if hire_no != "" else HIRE_HELP
	rations_button.text = "J Grain\n%s" % ("to the army" if int(view.match_state().get("rations", 0)) == 1 else "to the port")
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
	var kind_names := {1: "Runner", 2: "Shieldwall", 3: "Brute", 4: "Worker", 5: "Slinger", 6: "Drummer", 7: "Trader", 9: "Hoplite", 10: "Ballista"}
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

	var field: Dictionary = view.active_field()
	var picked := _picked_field()
	field_label.visible = not picked.is_empty()
	field_bar.visible = not picked.is_empty()
	if not picked.is_empty():
		field_label.text = "%s %d/4    %s %d" % [IconText.icon("queue"), int(picked.queued), IconText.icon("health"), int(picked.hp)]
		field_bar.value = picked.progress
	goal_label.visible = view.side_panel == null and not is_instance_valid(view.intro_banner) and view.selected_builder() == null and _age < 12.0 and int(m.get("phase", 1)) != 2
	_update_scoring(m, me)
	_update_trade(m, me)
	# A picked building shows its troops and not the city's orders, so the panel stays low and the field in view.
	var troops_only := not picked.is_empty()
	_city.visible = not troops_only
	_column.custom_minimum_size.x = 0.0 if troops_only else 430.0
	var makes := _makes(picked)
	for s in (SOW_ATHENS if view.athens else SOW):
		var b = sow_buttons[s.kind]
		b.visible = s.kind in makes
		b.set_blocked(sow_why(s.kind) != "")
	# One line that always says what to do, or what is in the way.
	if view.wiped_out():  # the server only builds beside something of yours: with nothing left there is no way back
		sow_hint.text = "Your city has fallen: nothing is left to rebuild from. The match plays on."
	elif not view.athens and int(me.get("fire_left", 0)) > 0:  # it will not wait
		var burn := int(me.get("fire_left", 0))
		sow_hint.text = "Sacred fire, %d:%02d left, %d%% smelted: once the caravan is at your Pit, right click it with Workers (you need a raw ore in a mine)." % [burn / 60, burn % 60, int(me.get("fire_smelt", 0))]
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
		sow_hint.text = ""  # nothing in the way: say nothing
	sow_hint.visible = sow_hint.text != ""
	hint_label.visible = _age < 20.0 and not troops_only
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
		var b: Button = shop_buttons[it.id]
		b.visible = not (view.is_scarce() and int(it.id) <= 12)  # no blueprints in the scarce economy
		if lv >= it.cost.size():
			b.text = "%s MAX" % it.name
			b.disabled = true
			b.tooltip_text = "You have every level of this."
		elif season_now < int(it.season[lv]):
			b.text = "%s (season %d)" % [it.name, int(it.season[lv])]
			b.disabled = true
			b.tooltip_text = "The Exchange sells this from season %d." % int(it.season[lv])
		else:
			var pct := ShopItems.markup(shop, 1)
			var p := ShopItems.price(it, lv, standing, pct)
			if view.is_scarce():
				p = ShopItems.charged(maxi(1, int(it.cost[lv]) / 12), standing, pct)
			b.text = "%s\n%d %s" % [it.name, p, view.coin().to_lower()]  # named like every other price
			var why := ""
			if not bool(shop.get("open", true)):
				why = "The Exchange is shut: it was looted."
			elif int(shop.get("withheld", 0)) & 16:
				why = "Corinth is boycotting you."
			elif bronze < p:
				why = "Not enough %s: it costs %d, you have %d." % [view.coin(), p, bronze]
			b.disabled = why != ""  # (the row only shows with a unit at the Exchange)
			b.tooltip_text = why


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
	var kind := int(field.get("bk", 2))
	var makes: Array = view.MAKES.get(kind, [])
	return makes + [5] if view.athens and kind == 2 else makes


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
		return "A Hoplite needs an Arm: haul Grain from a Farm to the Workshop and wait."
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


## The pact between the two cities, and the carts on the road (docs/features/pacts.md).
func _update_trade(m: Dictionary, me: Dictionary) -> void:
	trade_label.visible = view.is_scarce() and view.side_panel == null and not goal_label.visible and not me.is_empty() and int(m.get("phase", 1)) != 2
	pact_button.visible = false
	if not trade_label.visible:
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
		pact_button.disabled = shut != ""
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
	trade_label.text = "\n".join(lines)
	trade_label.position = Vector2(10, scoring_label.position.y + scoring_label.size.y + 4 if scoring_label.visible else 50.0)
	trade_label.reset_size()
	pact_button.visible = state == 1 and not signed

## Thebes' standing Kleos (game/include/gorgo/game/trade.h, ThebanGoalsConfig).
func _update_scoring(m: Dictionary, me: Dictionary) -> void:
	scoring_label.visible = not goal_label.visible and view.side_panel == null and not view.athens and not me.is_empty() and int(m.get("phase", 1)) != 2
	if not scoring_label.visible:
		return
	var fires := 0
	for o in view._world.get("objectives", []):
		fires += int(int(o[1]) == 6 and int(o[5]) == 1)
	var shop = view._world.get("shop", null)
	var building_up: bool = shop is Dictionary and int(shop.get("season", 3)) <= 2
	var growth := int(m.get("growth", 0))
	scoring_label.text = "\n".join([
		"Standing Kleos",
		"Mines held: %d  (1 each per 60 s%s)" % [int(m.get("mines", 0)), ", after the build-up" if building_up else ""],
		"Watch-fires lit: %d  (1 each per 20 s)" % fires,
		"Built and raised: %s%s" % [str(growth / 2), ".5" if growth % 2 == 1 else ""],
		"Buildings 1 to 5, units 0.5 to 3 (Esc)",
		"Replacements pay nothing",
	])

## Athens' side of the same line: not a threat to answer but a customer to supply.
func _update_market(me: Dictionary) -> void:
	if forge_button != null:
		forge_button.visible = view.is_scarce()
		if view.athens and hire_button.get_parent() != forge_button.get_parent():
			hire_button.reparent(forge_button.get_parent())  # Athens has its own row of orders
		hire_button.visible = view.is_scarce()
		forge_button.text = "Y Grain to\n%s" % ("market" if int(view.match_state().get("market_first", 0)) == 1 else "the forge")
	var policy := clampi(int(view.match_state().get("arms_policy", 0)), 0, 2)
	for i in policy_buttons.size():
		policy_buttons[i].self_modulate = Color(0.5, 1.9, 0.6) if i == policy else Color.WHITE
	var arms := int(me.get("arms", 0))
	var sale: String = "Thebes pay %d silver and 4 Kleos for each they fetch from a Workshop." % view.arm_price(policy) if policy < 2 else "Trade with Thebes is shut: they must smuggle Arms in through the Exchange, and you earn nothing from it."
	var timber: String = "No Theban timber while you are enemies." if int(view.match_state().get("timber_refused", 0)) == 1 else "With Theban timber a Workshop gets 2 Arms from 2 Grain (your Traders fetch it)."
	doctrine_label.text = "Market: %d Arm%s ready. %s\n%s\nEvery Grain sold at the port or to Thebes is 1 Kleos." % [arms, "" if arms == 1 else "s", sale, timber]

## The scouts' report and the counter to it: what the rival is doing, which doctrine answers it, its price, and how long
## the one in force (or the rest after it) has left.
## Why another doctrine cannot be taken now: one is in force, or the scholars rest after it.
func doctrine_busy() -> String:
	var active := clampi(int(view.me().get("doctrine", 0)), 0, 5)
	if active > 0:
		return "%s is in force: one doctrine at a time." % DOCTRINES[active - 1].name
	return "Your scholars are still resting from the last doctrine."

func _update_doctrines(me: Dictionary) -> void:
	var active := clampi(int(me.get("doctrine", 0)), 0, 5)
	var resting := int(me.get("doctrine_cd", 0)) == 1
	var arms := int(me.get("arms", 0))
	var advised := clampi(int(me.get("threat", 0)), 0, 5)
	var now := Time.get_ticks_msec()
	if active != _doctrine_seen:
		_doctrine_seen = active
		_doctrine_since = now
	if active > 0:
		_last_result = ""
	if resting != _was_resting:
		_was_resting = resting
		_resting_since = now
	var policy := clampi(int(view.match_state().get("arms_policy", 0)), 0, 2)
	var price: int = view.arm_price(policy)
	var source: String = ["at Athens", "at Athens (they raised it)", "smuggled at the Exchange (you are enemies with Athens)"][policy]
	var lines: PackedStringArray = ["Scouts: " + THREATS[advised]]
	if active > 0:
		var left := maxi(0, DOCTRINE_S - int((now - _doctrine_since) / 1000.0))
		lines.append("%s holds for %d s: %s" % [DOCTRINES[active - 1].name, left, str(DOCTRINES[active - 1].what).trim_prefix("60 s: ")])
	else:
		if _last_result != "":
			lines.append(_last_result)
		if resting:
			lines.append("Your scholars rest for %d s before the next doctrine." % maxi(0, REST_S - int((now - _resting_since) / 1000.0)))
		elif advised > 0:
			var d: Dictionary = DOCTRINES[advised - 1]
			lines.append("Answer: %s (%s). %s" % [d.name, d.key, d.what])
			if arms < 2:
				lines.append("It costs 2 Arms and you have %d. Each is %d silver %s: select a unit and press H." % [arms, price, source])
			else:
				lines[lines.size() - 1] += " Costs 2 of your %d Arms." % arms
		elif _last_result == "":
			lines.append("Doctrines cost 2 Arms (%d silver each %s). You have %d." % [price, source, arms])
	doctrine_label.text = "\n".join(lines)
	# The one the scouts advise is gold; the one in force is green.
	for id in doctrine_buttons:
		var tint := Color.WHITE
		if id == active:
			tint = Color(0.5, 1.9, 0.6)
		elif active == 0 and id == advised:
			tint = Color(1.9, 1.5, 0.45)
		var button: Button = doctrine_buttons[id]
		button.self_modulate = tint
		button.text = "%s %s\n%s" % [DOCTRINES[id - 1].key, DOCTRINES[id - 1].name, "in force" if id == active else ("advised" if id == advised else "2 arms")]
		var why := ""
		if id == active:
			why = "In force now."
		elif active > 0:
			why = "Only one doctrine at a time: %s is in force." % DOCTRINES[active - 1].name
		elif resting:
			why = "Your scholars are resting from the last doctrine."
		elif arms < 2:
			why = "Needs 2 Arms, you have %d: select a unit and press H to buy from Athens." % arms
		button.disabled = why != ""
		var what: String = DOCTRINES[id - 1].what
		button.tooltip_text = what if why == "" else "%s\n%s" % [what, why]


func _on_hud_event(ev: Dictionary) -> void:
	if str(ev.get("type", "")) == "offering" and int(ev.get("b", -1)) == Net.me_player:
		view.delphi_rests_until = Time.get_ticks_msec() + 120000
	if str(ev.get("type", "")) == "doctrine_result" and int(ev.get("b", -1)) == Net.me_player:
		var id := int(ev.get("a", 0))
		_last_result = preload("res://scripts/world_events_hud.gd").doctrine_result(id, int(ev.get("value", 0)))
