class_name UiKit
extends RefCounted
# One look for every screen (menu, Spartan, Thebes, Gods, the merchants' seat when it arrives): the same palette, panel
# style, fonts, top bar (left: your purse, centre: the score, right: the clock) and bottom key-hint line.
# A new seat only adds a row to HINTS (and to HelpOverlay's tables); it never styles anything by hand.

const GOLD := Color(0.85, 0.7, 0.35)
const GOLD_TEXT := Color(0.95, 0.8, 0.4)
const PANEL_BG := Color(0.08, 0.06, 0.1, 0.85)
const TEXT := Color(0.92, 0.92, 0.95)
const MUTED := Color(0.7, 0.7, 0.8)
const WARN := Color(1.0, 0.6, 0.5)
const OUTLINE := Color(0.05, 0.03, 0.08)

const FONT_TITLE := 30
const FONT_HEAD := 20
const FONT_BODY := 16
const FONT_SMALL := 13

# Each seat has its own palette and frame (PALETTES): Sparta crimson and sharp-edged, Thebes violet, Argo sailcloth and
# sea blue, the Gods night-indigo with gold light, the Merchants olive green, the spectator slate.
# `set_seat` picks one; panel_style(), top_bar() and the theme read it, so a screen built after the seat
# is chosen is themed without styling anything by hand.

# bg: panel fill; border: frame and accent line; text: headings; button: button fill; radius/width: frame shape.
const PALETTES := {
	0: {"bg": Color(0.08, 0.06, 0.1, 0.85), "border": Color(0.85, 0.7, 0.35), "text": Color(0.95, 0.8, 0.4), "button": Color(0.16, 0.12, 0.2), "radius": 6, "width": 2},
	1: {"bg": Color(0.11, 0.04, 0.04, 0.88), "border": Color(0.8, 0.27, 0.16), "text": Color(1.0, 0.58, 0.38), "button": Color(0.24, 0.08, 0.07), "radius": 1, "width": 3},
	2: {"bg": Color(0.09, 0.05, 0.14, 0.88), "border": Color(0.68, 0.45, 0.88), "text": Color(0.87, 0.7, 1.0), "button": Color(0.19, 0.1, 0.27), "radius": 4, "width": 2},
	3: {"bg": Color(0.05, 0.09, 0.17, 0.88), "border": Color(0.92, 0.9, 0.76), "text": Color(0.98, 0.95, 0.8), "button": Color(0.09, 0.16, 0.3), "radius": 10, "width": 2},
	4: {"bg": Color(0.07, 0.05, 0.17, 0.86), "border": Color(0.98, 0.88, 0.55), "text": Color(1.0, 0.93, 0.62), "button": Color(0.15, 0.11, 0.32), "radius": 14, "width": 2},
	5: {"bg": Color(0.07, 0.11, 0.06, 0.88), "border": Color(0.58, 0.78, 0.3), "text": Color(0.82, 0.96, 0.5), "button": Color(0.12, 0.2, 0.1), "radius": 8, "width": 2},
	6: {"bg": Color(0.08, 0.09, 0.11, 0.85), "border": Color(0.62, 0.67, 0.72), "text": Color(0.86, 0.89, 0.93), "button": Color(0.15, 0.17, 0.2), "radius": 6, "width": 2},
	8: {"bg": Color(0.05, 0.08, 0.15, 0.88), "border": Color(0.35, 0.65, 0.95), "text": Color(0.72, 0.88, 1.0), "button": Color(0.08, 0.14, 0.27), "radius": 6, "width": 2},  # Athens: owl-blue
}

static var seat := 0

# Seat ids are Net.FACTION_*; 3 is the Argo pocket, 5 is the merchants.
const HINTS := {
	1: "WASD move  ·  Mouse look  ·  Click throw  ·  Space jump  ·  RMB bash  ·  E standard  ·  Q cry  ·  R arrow  ·  Tab weapon  ·  T trade  ·  ` relations  ·  Esc help",
	2: "Drag select  ·  RMB move  ·  A attack-move  ·  S stop  ·  F all  ·  B field  ·  L library  ·  1-8 sow  ·  Arrows pan  ·  Wheel zoom  ·  ` relations  ·  Esc help",
	8: "Drag select  ·  RMB move  ·  A attack-move  ·  S stop  ·  B agora  ·  L library  ·  1-5 raise  ·  Arrows pan  ·  Wheel zoom  ·  ` relations  ·  Esc help",
	3: "Click a unit, then a tile to order  ·  Esc help",
	6: "1 hero  ·  2 Thebes  ·  3 Exchange  ·  4 dock  ·  5 Athens  ·  F follow  ·  M whole map  ·  Arrows pan  ·  Wheel zoom  ·  Esc help",
	5: "1-5 prices  ·  S ship  ·  Z/X supply  ·  C chariot  ·  G/H hire  ·  V festival  ·  O raw ore  ·  L fire  ·  N/M sell bar  ·  B boycott  ·  ` relations  ·  Esc help",
}


## The panels that take over the screen (Esc help, Settings, Relations). While one is open the keys, clicks and camera
## behind it do nothing; the match runs on. Each joins the group and says is_open().
const COVER := "screen_cover"


static func covered(tree: SceneTree) -> bool:
	return tree.get_nodes_in_group(COVER).any(func(p: Node) -> bool: return p.is_open())


static func hint_for(faction: int) -> String:
	return str(HINTS.get(faction, "Esc help"))


static func pal() -> Dictionary:
	return PALETTES.get(seat, PALETTES[0])


static func accent() -> Color:
	return pal().border


static func accent_text() -> Color:
	return pal().text


static func panel_style(alpha: float = -1.0) -> StyleBoxFlat:
	var p := pal()
	var sb := StyleBoxFlat.new()
	var bg: Color = p.bg
	sb.bg_color = bg if alpha < 0.0 else Color(bg.r, bg.g, bg.b, alpha)
	sb.border_color = p.border
	sb.set_border_width_all(int(p.width))
	sb.set_corner_radius_all(int(p.radius))
	sb.set_content_margin_all(8)
	return sb


static func label(text: String, size: int = FONT_BODY, color: Color = TEXT) -> Label:
	var l := Label.new()
	l.text = text
	l.add_theme_font_size_override("font_size", size)
	l.add_theme_color_override("font_color", color)
	l.mouse_filter = Control.MOUSE_FILTER_IGNORE
	return l


## Text that stays readable on any ground: dark outline.
static func outlined(l: Label, outline: int = 6) -> Label:
	l.add_theme_color_override("font_outline_color", OUTLINE)
	l.add_theme_constant_override("outline_size", outline)
	return l


## The standard top bar: purse on the left, score in the middle, clock on the right. Returns the bar; add it to a
## CanvasLayer or a full-rect Control.
static func top_bar(left: Control, centre: Label, right: Label) -> PanelContainer:
	var top := PanelContainer.new()
	top.add_to_group("top_middle")  # the news stacks below it (world_events_hud.gd)
	var bar := panel_style()
	bar.border_width_bottom = int(pal().width) + 3   # a heavier accent line under the bar, in the seat's colour
	top.add_theme_stylebox_override("panel", bar)
	top.set_anchors_preset(Control.PRESET_TOP_WIDE)
	top.mouse_filter = Control.MOUSE_FILTER_IGNORE
	var row := HBoxContainer.new()
	row.add_theme_constant_override("separation", 40)
	top.add_child(row)
	if left is Label:
		left.add_theme_font_size_override("font_size", 22)
	centre.add_theme_font_size_override("font_size", 20)
	right.add_theme_font_size_override("font_size", 22)
	left.size_flags_horizontal = Control.SIZE_EXPAND_FILL
	centre.size_flags_horizontal = Control.SIZE_EXPAND_FILL
	centre.horizontal_alignment = HORIZONTAL_ALIGNMENT_CENTER
	right.size_flags_horizontal = Control.SIZE_EXPAND_FILL
	right.horizontal_alignment = HORIZONTAL_ALIGNMENT_RIGHT
	for l in [left, centre, right]:
		row.add_child(l)
	# A full purse and four scores are wider than the default 1280 window: shrink the text rather than lose the clock.
	top.minimum_size_changed.connect(_fit_bar.bind(top))
	# A lambda per bar, dropped with it: the window outlives the views, and it treats every bind of _fit_bar as the same one.
	top.tree_entered.connect(func() -> void:
		var window := top.get_viewport()
		var refit := func() -> void: _fit_bar(top)
		window.size_changed.connect(refit)
		top.tree_exiting.connect(func() -> void: window.size_changed.disconnect(refit), CONNECT_ONE_SHOT))
	return top


## Scales the bar's labels down (to no less than 70%) until they fit the window, and back up when there is room.
static func _fit_bar(top: PanelContainer) -> void:
	if not top.is_inside_tree():
		return
	var need := top.get_theme_stylebox("panel").get_minimum_size().x
	var labels: Array = top.find_children("*", "Label", true, false)
	for l: Label in labels:
		if not l.has_meta("base_size"):
			l.set_meta("base_size", l.get_theme_font_size("font_size"))
		if l.visible:
			need += l.get_theme_font("font").get_string_size(l.atr(l.text), HORIZONTAL_ALIGNMENT_LEFT, -1, l.get_meta("base_size")).x
	for row: HBoxContainer in top.find_children("*", "HBoxContainer", true, false):
		need += row.get_theme_constant("separation") * (row.get_child_count() - 1)
	var factor := clampf((top.get_viewport_rect().size.x - 4.0) / need, 0.7, 1.0)
	for l: Label in labels:
		var fitted := int(float(l.get_meta("base_size")) * factor)
		if l.get_theme_font_size("font_size") != fitted:
			l.add_theme_font_size_override("font_size", fitted)


## The one-line key hint at the bottom of the screen, the same in every view.
static func hint_line(faction: int) -> Label:
	var l := label(hint_for(faction), FONT_SMALL, MUTED)
	outlined(l, 5)
	l.set_anchors_preset(Control.PRESET_CENTER_BOTTOM)
	l.grow_horizontal = Control.GROW_DIRECTION_BOTH
	l.grow_vertical = Control.GROW_DIRECTION_BEGIN
	l.offset_bottom = -4
	if faction != Net.FACTION_SPARTA:  # between the minimap in one corner and the Relations button in the other
		l.offset_left = 71.0
		l.offset_right = 71.0
	l.horizontal_alignment = HORIZONTAL_ALIGNMENT_CENTER
	return l


static func _button_box(bg: Color, border: Color, radius: int = 5) -> StyleBoxFlat:
	var sb := StyleBoxFlat.new()
	sb.bg_color = bg
	sb.border_color = border
	sb.set_border_width_all(2)
	sb.set_corner_radius_all(mini(radius, 8))
	sb.set_content_margin_all(6)
	return sb


## One theme for every button, label and panel. Set once on the root window.
static func make_theme() -> Theme:
	var p := pal()
	var btn: Color = p.button
	var edge: Color = p.border
	var t := Theme.new()
	t.set_default_font_size(FONT_BODY)
	t.set_color("font_color", "Label", TEXT)
	t.set_stylebox("normal", "Button", _button_box(Color(btn.r, btn.g, btn.b, 0.92), edge.darkened(0.35), int(p.radius)))
	t.set_stylebox("hover", "Button", _button_box(btn.lightened(0.18), edge, int(p.radius)))
	t.set_stylebox("pressed", "Button", _button_box(btn.lightened(0.35), p.text, int(p.radius)))
	t.set_stylebox("disabled", "Button", _button_box(Color(0.1, 0.09, 0.12, 0.7), Color(0.3, 0.28, 0.3), int(p.radius)))
	t.set_stylebox("focus", "Button", _button_box(Color(0, 0, 0, 0), p.text, int(p.radius)))
	t.set_color("font_color", "Button", TEXT)
	t.set_color("font_hover_color", "Button", Color(1, 1, 1))
	t.set_color("font_disabled_color", "Button", Color(0.5, 0.5, 0.55))
	t.set_stylebox("panel", "PanelContainer", panel_style())
	return t


static func install(root: Window) -> void:
	root.theme = make_theme()


## Pick the seat's look. Screens built afterwards (and every button, through the window theme) use it.
static func set_seat(root: Window, faction: int) -> void:
	seat = faction if PALETTES.has(faction) else 0
	root.theme = make_theme()


## The race, the same words in every seat. Athens and the Merchants can win too, so their scores show once they have
## any (and always for whoever sits there).
static func score_line(m: Dictionary, faction: int, goal: int) -> String:
	var parts := []
	for side in [["Sparta", "sparta", Net.FACTION_SPARTA], ["Thebes", "thebes", Net.FACTION_THEBES], ["Athens", "athens", Net.FACTION_ATHENS], ["Corinth", "merchants", Net.FACTION_MERCHANTS]]:
		var score := int(m.get(side[1], 0))
		var half: String = ".5" if side[1] == "thebes" and int(m.get("growth", 0)) % 2 == 1 else ""  # Thebes score in halves
		if score > 0 or faction == side[2] or side[1] == "sparta" or side[1] == "thebes":
			parts.append("%s %d%s%s" % [side[0], score, half, " (you)" if faction == side[2] else ""])
	return "  |  ".join(parts) + ("   to %d" % goal if goal > 0 else "")
