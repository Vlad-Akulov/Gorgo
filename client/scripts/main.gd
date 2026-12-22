extends Control
## Start screen. Command line (after `--`):
##   --fake             play a synthetic world, no server
##   --view=fps|rts|gods|merchants|spectate  skip the menu
##   --faction=1|2|4|5|8  seat to ask for (1 Sparta, 2 Thebes, 4 the Gods, 5 the Merchants, 8 Athens; --view=gods picks 4)
##   --shot=PATH        (fps view) save a screenshot after a moment and quit
##   --script-input     (fps view) drive the hero with scripted input, for screenshots

const FPS_SCENE := "res://scenes/fps/fps_view.tscn"
const RTS_SCENE := "res://scenes/rts/rts_view.tscn"
const POCKET_SCENE := "res://scenes/pocket/pocket_view.tscn"  # --view=pocket: the Argo pocket of a server started with --pocket-demo

var _args := {}


func _ready() -> void:
	for a in OS.get_cmdline_user_args():
		var kv := a.lstrip("-").split("=", true, 1)
		_args[kv[0]] = kv[1] if kv.size() > 1 else "1"
	Net.set_meta("args", _args)
	if _args.has("view"):
		_start(str(_args["view"]), _args.has("fake"))
		return
	_build_menu()


# One card per seat: [palette seat id for its colours, title, blurb, view to start, offline demo?]. Adding a seat is one row.
const MENU_SEATS := [
	[1, "Sparta: the hero", "First person. Strip Theban mines, plant Standards, earn Kleos.", "fps", false],
	[2, "Thebes: the Sown Men", "Strategy. Hold the mines, sow units, hunt the hero.", "rts", false],
	[4, "The Gods", "Earn Devotion from Thebes' followers and Spartan deeds; curse both sides. If time runs out, you win.", "gods", false],
	[5, "The Merchants", "Set prices, boycott, ship cargo, buy the Spartan's goods and resell them. Win on profit.", "merchants", false],
	[8, "Athens: the City League", "Strategy. Farm grain, haul it to the workshop, forge Arms, sell to Thebes and the port. Win on trade.", "athens", false],
	[6, "Spectate", "No seat: the bots play and you see everything, with a free camera.", "spectate", false],
	[0, "Demo: Sparta, no server", "Try the Spartan offline against a scripted world.", "fps", true],
]

var _grid: GridContainer


## The menu always fits the window: a title, a scrolling grid of seat cards (two columns, one when the window is
## narrow) and a footer that stays on screen.
func _build_menu() -> void:
	var bg := ColorRect.new()
	bg.color = Color(0.05, 0.04, 0.08)
	bg.set_anchors_preset(Control.PRESET_FULL_RECT)
	add_child(bg)
	var margin := MarginContainer.new()
	margin.set_anchors_preset(Control.PRESET_FULL_RECT)
	for side in ["left", "right", "top", "bottom"]:
		margin.add_theme_constant_override("margin_" + side, 14)
	add_child(margin)
	var root := VBoxContainer.new()
	root.add_theme_constant_override("separation", 4)
	margin.add_child(root)
	var title := UiKit.label("GORGO", 40, UiKit.accent_text())
	title.horizontal_alignment = HORIZONTAL_ALIGNMENT_CENTER
	root.add_child(title)
	var sub := UiKit.label("one world, many ways to play it", UiKit.FONT_BODY, UiKit.MUTED)
	sub.horizontal_alignment = HORIZONTAL_ALIGNMENT_CENTER
	root.add_child(sub)
	var scroll := ScrollContainer.new()
	scroll.size_flags_vertical = Control.SIZE_EXPAND_FILL
	scroll.horizontal_scroll_mode = ScrollContainer.SCROLL_MODE_DISABLED
	root.add_child(scroll)
	_grid = GridContainer.new()
	_grid.size_flags_horizontal = Control.SIZE_EXPAND_FILL
	_grid.add_theme_constant_override("h_separation", 14)
	_grid.add_theme_constant_override("v_separation", 8)
	scroll.add_child(_grid)
	for row in MENU_SEATS:
		_grid.add_child(_card(int(row[0]), str(row[1]), str(row[2]), str(row[3]), bool(row[4])))
	var foot := HBoxContainer.new()
	foot.add_theme_constant_override("separation", 20)
	root.add_child(foot)
	var hint := UiKit.label("Esc opens the help for your seat once you are in a match.", UiKit.FONT_SMALL, UiKit.MUTED)
	hint.size_flags_horizontal = Control.SIZE_EXPAND_FILL
	foot.add_child(hint)
	var quit := Button.new()
	quit.text = "Quit"
	quit.custom_minimum_size = Vector2(120, 36)
	quit.pressed.connect(func() -> void: get_tree().quit())
	foot.add_child(quit)
	get_viewport().size_changed.connect(_fit_columns)
	_fit_columns()


func _fit_columns() -> void:
	if _grid != null:
		_grid.columns = 2 if get_viewport().get_visible_rect().size.x >= 860.0 else 1


## A seat card in that seat's own colours: name, blurb, a Play button.
func _card(seat: int, title: String, blurb: String, view: String, fake: bool) -> Control:
	var pal: Dictionary = UiKit.PALETTES.get(seat, UiKit.PALETTES[0])
	var card := PanelContainer.new()
	card.size_flags_horizontal = Control.SIZE_EXPAND_FILL
	card.custom_minimum_size = Vector2(380, 0)
	var sb := StyleBoxFlat.new()
	sb.bg_color = pal.bg
	sb.border_color = pal.border
	sb.set_border_width_all(int(pal.width))
	sb.set_corner_radius_all(int(pal.radius))
	sb.set_content_margin_all(8)
	card.add_theme_stylebox_override("panel", sb)
	var col := VBoxContainer.new()
	col.add_theme_constant_override("separation", 3)
	card.add_child(col)
	col.add_child(UiKit.label(title, UiKit.FONT_HEAD, pal.text))
	var desc := UiKit.label(blurb, UiKit.FONT_SMALL, UiKit.MUTED)
	desc.autowrap_mode = TextServer.AUTOWRAP_WORD_SMART
	desc.size_flags_vertical = Control.SIZE_EXPAND_FILL
	desc.custom_minimum_size = Vector2(0, 32)
	col.add_child(desc)
	var b := Button.new()
	b.text = "Play"
	b.custom_minimum_size = Vector2(0, 30)
	var btn: Color = pal.button
	b.add_theme_stylebox_override("normal", UiKit._button_box(btn, (pal.border as Color).darkened(0.3), int(pal.radius)))
	b.add_theme_stylebox_override("hover", UiKit._button_box(btn.lightened(0.2), pal.border, int(pal.radius)))
	b.add_theme_stylebox_override("pressed", UiKit._button_box(btn.lightened(0.35), pal.text, int(pal.radius)))
	b.pressed.connect(func() -> void: _start(view, fake))
	col.add_child(b)
	return card


func _seat(parent: Control, text: String, blurb: String, cb: Callable) -> void:
	_button(parent, text, cb)
	if cb.is_null():
		(parent.get_child(parent.get_child_count() - 1) as Button).disabled = true
	_desc(parent, blurb)


func _desc(parent: Control, text: String) -> void:
	var l := Label.new()
	l.text = text
	l.add_theme_font_size_override("font_size", UiKit.FONT_SMALL)
	l.add_theme_color_override("font_color", UiKit.MUTED)
	l.horizontal_alignment = HORIZONTAL_ALIGNMENT_CENTER
	l.autowrap_mode = TextServer.AUTOWRAP_WORD_SMART
	parent.add_child(l)


func _note(parent: Control, text: String) -> void:
	var l := Label.new()
	l.text = text
	l.add_theme_font_size_override("font_size", 13)
	l.add_theme_color_override("font_color", Color(0.75, 0.75, 0.85))
	l.autowrap_mode = TextServer.AUTOWRAP_WORD_SMART
	l.horizontal_alignment = HORIZONTAL_ALIGNMENT_CENTER
	parent.add_child(l)


func _button(parent: Control, text: String, cb: Callable) -> void:
	var b := Button.new()
	b.text = text
	b.custom_minimum_size = Vector2(0, 48)
	if not cb.is_null():
		b.pressed.connect(cb)
	parent.add_child(b)


func _start(view: String, fake: bool) -> void:
	var scene := FPS_SCENE if view == "fps" else (POCKET_SCENE if view == "pocket" else RTS_SCENE)
	var faction := Net.FACTION_SPARTA if view == "fps" or view == "pocket" else Net.FACTION_THEBES
	if view == "gods":
		faction = Net.FACTION_GODS  # the Gods use the strategy camera with their own panel
	if view == "merchants":
		faction = Net.FACTION_MERCHANTS
	if view == "spectate":
		faction = Net.FACTION_SPECTATOR
	if view == "athens":
		faction = Net.FACTION_ATHENS
	if _args.has("faction"):
		faction = int(_args["faction"])
	if not ResourceLoader.exists(scene):
		push_warning("%s is not available yet" % scene)
		return
	Net.set_meta("pocket_real", view == "pocket" and not fake)
	Net.set_meta("argo", view == "pocket")  # it joins as Sparta does, but is not the Spartan
	if fake:
		Net.use_fake_world(str(_args.get("replay", "")), faction)
	else:
		Net.start_real(faction)
	if view == "pocket":
		UiKit.set_seat(get_tree().root, 3)   # the Argo seat has its own look
	get_tree().change_scene_to_file.call_deferred(scene)
