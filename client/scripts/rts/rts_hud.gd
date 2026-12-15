extends CanvasLayer
# Heads-up display for the Theban view: resources, score, clock, the tooth
# field panel (sow buttons, queue), selection summary, minimap, selection box.

const MinimapScript := preload("res://scripts/rts/rts_minimap.gd")
const SOW := [
	{"kind": 1, "name": "Runner", "cost": 15, "key": "1"},
	{"kind": 2, "name": "Shieldwall", "cost": 30, "key": "2"},
	{"kind": 3, "name": "Brute", "cost": 60, "key": "3"},
]

var view
var bronze_label: Label
var pop_label: Label
var score_label: Label
var clock_label: Label
var banner: Label
var info_label: Label
var hint_label: Label
var toast_label: Label
var field_label: Label
var field_bar: ProgressBar
var sow_buttons := {}
var build_button: Button
var minimap
var box_layer: Control
var _toast_time := 0.0
var _panel_bg_style: StyleBoxFlat

func _ready() -> void:
	layer = 10
	_panel_bg_style = StyleBoxFlat.new()
	_panel_bg_style.bg_color = Color(0.08, 0.06, 0.1, 0.85)
	_panel_bg_style.border_color = Color(0.85, 0.7, 0.35)
	_panel_bg_style.set_border_width_all(2)
	_panel_bg_style.set_corner_radius_all(6)
	_panel_bg_style.set_content_margin_all(8)

	# Top bar
	var top := PanelContainer.new()
	top.add_theme_stylebox_override("panel", _panel_bg_style)
	top.set_anchors_preset(Control.PRESET_TOP_WIDE)
	top.mouse_filter = Control.MOUSE_FILTER_IGNORE
	add_child(top)
	var row := HBoxContainer.new()
	row.add_theme_constant_override("separation", 40)
	top.add_child(row)
	bronze_label = _label("Bronze 0", 22, Color(0.95, 0.75, 0.3))
	pop_label = _label("Pop 0/80", 22, Color(0.85, 0.9, 1))
	score_label = _label("Kleos", 20, Color(1, 1, 1))
	clock_label = _label("10:00", 22, Color(0.9, 0.9, 1))
	for l in [bronze_label, pop_label, score_label, clock_label]:
		row.add_child(l)
	score_label.size_flags_horizontal = Control.SIZE_EXPAND_FILL
	score_label.horizontal_alignment = HORIZONTAL_ALIGNMENT_CENTER

	banner = _label("", 54, Color(1, 0.9, 0.5))
	banner.set_anchors_preset(Control.PRESET_CENTER_TOP)
	banner.position.y = 120
	banner.horizontal_alignment = HORIZONTAL_ALIGNMENT_CENTER
	banner.add_theme_color_override("font_outline_color", Color.BLACK)
	banner.add_theme_constant_override("outline_size", 8)
	add_child(banner)

	toast_label = _label("", 20, Color(1, 0.6, 0.5))
	toast_label.set_anchors_preset(Control.PRESET_CENTER_BOTTOM)
	toast_label.position = Vector2(-120, -230)
	toast_label.add_theme_color_override("font_outline_color", Color(0.05, 0.03, 0.08))  # readable on the pale ground
	toast_label.add_theme_constant_override("outline_size", 6)
	add_child(toast_label)

	# Minimap, bottom left
	var mm_frame := PanelContainer.new()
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
	add_child(panel)
	var col := VBoxContainer.new()
	col.custom_minimum_size = Vector2(430, 0)
	panel.add_child(col)
	info_label = _label("Nothing selected", 18, Color.WHITE)
	col.add_child(info_label)
	field_label = _label("Tooth field", 16, Color(0.8, 0.7, 1.0))
	col.add_child(field_label)
	field_bar = ProgressBar.new()
	field_bar.custom_minimum_size = Vector2(0, 12)
	field_bar.show_percentage = false
	col.add_child(field_bar)
	var brow := HBoxContainer.new()
	col.add_child(brow)
	for s in SOW:
		var b := Button.new()
		b.text = "%s (%s)  %d Bronze" % [s.name, s.key, s.cost]
		b.custom_minimum_size = Vector2(135, 44)
		b.pressed.connect(func(): view.sow(s.kind))
		brow.add_child(b)
		sow_buttons[s.kind] = b
	build_button = Button.new()
	build_button.text = "Build field (B)  90"
	build_button.custom_minimum_size = Vector2(135, 44)
	build_button.pressed.connect(func(): view.start_build())
	brow.add_child(build_button)
	hint_label = _label("LMB select / drag box   RMB move   A+click attack-move   S stop   F all   arrows pan   wheel zoom", 13, Color(0.7, 0.7, 0.8))
	col.add_child(hint_label)

	box_layer = Control.new()
	box_layer.set_anchors_preset(Control.PRESET_FULL_RECT)
	box_layer.mouse_filter = Control.MOUSE_FILTER_IGNORE
	box_layer.draw.connect(_draw_box)
	add_child(box_layer)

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
	var me: Dictionary = view.me()
	var m: Dictionary = view.match_state()
	var bronze: int = int(me.get("bronze", 0))
	var income = me.get("income", null)
	bronze_label.text = "Bronze  %d" % bronze if income == null else "Bronze  %d  (+%.1f/s)" % [bronze, float(income)]
	var pop: int = int(me.get("pop", 0))
	var pop_cap: int = int(me.get("pop_cap", 0))
	var capped: bool = pop_cap > 0 and pop >= pop_cap
	pop_label.visible = pop_cap > 0
	pop_label.text = "Pop  %d/%d" % [pop, pop_cap]
	var pop_col := Color(0.85, 0.9, 1)
	if pop_cap > 0 and float(pop) >= 0.9 * float(pop_cap):
		pop_col = Color(1, 0.45, 0.3) if capped else Color(1, 0.8, 0.3)  # warning colour from 90%, red at the cap
	pop_label.add_theme_color_override("font_color", pop_col)
	var goal: int = int(m.get("goal", 0))
	score_label.text = "Kleos   Sparta %d   |   Thebes %d   (goal %d)" % [int(m.get("sparta", 0)), int(m.get("thebes", 0)), goal]
	var left: int = int(m.get("left", 0))
	clock_label.text = "%d:%02d" % [left / 60, left % 60]
	match int(m.get("phase", 1)):
		0: banner.text = "Waiting for the match"
		2:
			var w := int(m.get("winner", 0))
			banner.text = "Draw" if w == 0 else ("Thebes win" if w == 2 else "Sparta wins")
		_: banner.text = ""

	var counts = view.selection_counts()
	var total := 0
	var parts := []
	for k in [1, 2, 3]:
		if counts.get(k, 0) > 0:
			total += counts[k]
			parts.append("%d %s" % [counts[k], ["", "Runner", "Shieldwall", "Brute"][k]])
	info_label.text = ("Selected: " + ", ".join(parts)) if total > 0 else "Nothing selected"
	if view.attack_armed:
		info_label.text += "   [attack-move: click a target]"

	var field: Dictionary = view.active_field()
	field_label.visible = not field.is_empty()
	field_bar.visible = not field.is_empty()
	if not field.is_empty():
		field_label.text = "Tooth field   queued %d / 4   hp %d" % [int(field.queued), int(field.hp)]
		field_bar.value = field.progress
	if not field.is_empty() and field.get("building", false):
		field_label.text = "Tooth field being raised"
	for s in SOW:
		sow_buttons[s.kind].disabled = field.is_empty() or field.get("building", false) or bronze < s.cost or int(field.get("queued", 0)) >= 4 or capped
		sow_buttons[s.kind].tooltip_text = "Population cap reached (%d/%d)" % [pop, pop_cap] if capped else ""
	build_button.disabled = not view.can_afford_build()
	if view.build_mode:
		info_label.text = "Placing a tooth field: click a green spot, Esc cancels"
