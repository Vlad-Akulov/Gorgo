class_name IntroBanner
extends CanvasLayer
# First-run banner: a short list of the top actions, shown for ~20 s and
# dismissed early by the player pressing Esc/H or clicking the close button.

var title := ""
var lines: Array = []
var duration := 20.0
var top_y := 140.0
var left_width := 0.0  # above 0: this narrow, against the left edge (for seats with a panel down the right)
var _t := 0.0
var _box: PanelContainer

static func make(t: String, l: Array, secs: float = 20.0) -> IntroBanner:
	var b := IntroBanner.new()
	b.title = t
	b.lines = l
	b.duration = secs
	return b

func _ready() -> void:
	layer = 40
	_box = PanelContainer.new()
	var sb := StyleBoxFlat.new()
	sb.bg_color = Color(0.08, 0.06, 0.1, 0.88)
	sb.border_color = Color(0.95, 0.8, 0.4)
	sb.set_border_width_all(2)
	sb.set_corner_radius_all(6)
	sb.set_content_margin_all(12)
	_box.add_theme_stylebox_override("panel", sb)
	if left_width > 0:
		_box.position.x = 12
	else:
		_box.set_anchors_preset(Control.PRESET_CENTER_TOP)
		_box.grow_horizontal = Control.GROW_DIRECTION_BOTH
	_box.position.y = top_y
	_box.mouse_filter = Control.MOUSE_FILTER_IGNORE
	add_child(_box)
	var col := VBoxContainer.new()
	col.mouse_filter = Control.MOUSE_FILTER_IGNORE
	_box.add_child(col)
	col.add_child(_l(title, 24, Color(0.95, 0.8, 0.4)))
	for i in lines.size():
		col.add_child(_l("%d.  %s" % [i + 1, lines[i]], 18, Color(0.95, 0.95, 1)))
	col.add_child(_l("Esc: full controls and help", 14, Color(0.7, 0.7, 0.8)))
	_box.minimum_size_changed.connect(_fit)
	_box.resized.connect(_fit)
	get_viewport().size_changed.connect(_fit)
	_fit()

## All of the card on screen: full size where it fits, scaled down in a smaller window.
func _fit() -> void:
	var win := get_viewport().get_visible_rect().size
	var need := _box.get_combined_minimum_size()
	if need.x <= 0 or need.y <= 0:
		return
	var f := minf(1.0, minf((win.x - 24.0) / need.x, (win.y - 24.0) / need.y))
	_box.pivot_offset = Vector2(0.0 if left_width > 0 else _box.size.x * 0.5, 0.0)
	_box.scale = Vector2(f, f)
	_box.position.y = minf(top_y, maxf(12.0, win.y - need.y * f - 12.0))

func _process(dt: float) -> void:
	_t += dt
	if _t > duration - 1.5:
		_box.modulate.a = clampf((duration - _t) / 1.5, 0.0, 1.0)
	if _t >= duration:
		queue_free()

func dismiss() -> void:
	queue_free()

func _l(text: String, size: int, color: Color) -> Label:
	var l := Label.new()
	l.text = text
	l.add_theme_font_size_override("font_size", size)
	l.add_theme_color_override("font_color", color)
	l.mouse_filter = Control.MOUSE_FILTER_IGNORE
	if left_width > 0:
		l.autowrap_mode = TextServer.AUTOWRAP_WORD_SMART
		l.custom_minimum_size = Vector2(left_width, 0)
	return l
