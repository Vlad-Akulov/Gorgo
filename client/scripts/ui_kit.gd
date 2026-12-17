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

# Seat ids are Net.FACTION_*; 3 is the Argo pocket, 5 is the merchants.
const HINTS := {
	1: "WASD move  ·  Mouse look  ·  Click throw  ·  Space jump  ·  RMB bash  ·  E standard  ·  Q cry  ·  R volley  ·  Tab weapon  ·  T sell  ·  Esc help",
	2: "Drag select  ·  RMB move  ·  A attack-move  ·  S stop  ·  F all  ·  B field  ·  1-7 sow  ·  G shop  ·  Arrows pan  ·  Wheel zoom  ·  Esc help",
	7: "WASD move  ·  Mouse look  ·  Space jump  ·  Q Veil (shimmer + ghost)  ·  Click: knife a beast  ·  Hold F at a building / Trader / shrine  ·  Esc help",
	3: "Click a unit, then a tile to order  ·  Esc help",
	4: "1-9, 0, -, = cast a power  ·  Click aims the targeted ones  ·  Arrows pan  ·  Wheel zoom  ·  Esc help",
	6: "1 hero  ·  2 Thebes  ·  3 Exchange  ·  4 dock  ·  F follow  ·  M whole map  ·  Arrows pan  ·  Wheel zoom  ·  Esc help",
	5: "S ship  ·  C caravan  ·  G guard  ·  +/- markup  ·  Esc help",
}


static func hint_for(faction: int) -> String:
	return str(HINTS.get(faction, "Esc help"))


static func panel_style(alpha: float = -1.0) -> StyleBoxFlat:
	var sb := StyleBoxFlat.new()
	sb.bg_color = PANEL_BG if alpha < 0.0 else Color(PANEL_BG.r, PANEL_BG.g, PANEL_BG.b, alpha)
	sb.border_color = GOLD
	sb.set_border_width_all(2)
	sb.set_corner_radius_all(6)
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
	top.add_theme_stylebox_override("panel", panel_style())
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
	return top


## The one-line key hint at the bottom of the screen, the same in every view.
static func hint_line(faction: int) -> Label:
	var l := label(hint_for(faction), FONT_SMALL, MUTED)
	outlined(l, 5)
	l.set_anchors_preset(Control.PRESET_CENTER_BOTTOM)
	l.grow_horizontal = Control.GROW_DIRECTION_BOTH
	l.grow_vertical = Control.GROW_DIRECTION_BEGIN
	l.offset_bottom = -4
	l.horizontal_alignment = HORIZONTAL_ALIGNMENT_CENTER
	return l


static func _button_box(bg: Color, border: Color) -> StyleBoxFlat:
	var sb := StyleBoxFlat.new()
	sb.bg_color = bg
	sb.border_color = border
	sb.set_border_width_all(2)
	sb.set_corner_radius_all(5)
	sb.set_content_margin_all(6)
	return sb


## One theme for every button, label and panel. Set once on the root window.
static func make_theme() -> Theme:
	var t := Theme.new()
	t.set_default_font_size(FONT_BODY)
	t.set_color("font_color", "Label", TEXT)
	t.set_stylebox("normal", "Button", _button_box(Color(0.16, 0.12, 0.2, 0.92), Color(0.55, 0.45, 0.25)))
	t.set_stylebox("hover", "Button", _button_box(Color(0.24, 0.18, 0.28, 0.95), GOLD))
	t.set_stylebox("pressed", "Button", _button_box(Color(0.32, 0.24, 0.12, 0.95), GOLD_TEXT))
	t.set_stylebox("disabled", "Button", _button_box(Color(0.1, 0.09, 0.12, 0.7), Color(0.3, 0.28, 0.3)))
	t.set_stylebox("focus", "Button", _button_box(Color(0, 0, 0, 0), GOLD_TEXT))
	t.set_color("font_color", "Button", TEXT)
	t.set_color("font_hover_color", "Button", Color(1, 1, 1))
	t.set_color("font_disabled_color", "Button", Color(0.5, 0.5, 0.55))
	t.set_stylebox("panel", "PanelContainer", panel_style())
	return t


static func install(root: Window) -> void:
	root.theme = make_theme()
