extends PanelContainer
## The pop-up over a hovered icon: its name and key, what it costs, what it is for, and why it is greyed out.
## It shows at once (no tooltip delay) and follows the numbers while it is open (docs/features/icon-menus.md).

const IconText := preload("res://scripts/icon_text.gd")
const WIDTH := 240

var _title: Label
var _cost: HBoxContainer
var _body: Label
var _why: Label


func _init() -> void:
	top_level = true  # placed on the screen, not by the row the button stands in
	z_index = 20
	mouse_filter = Control.MOUSE_FILTER_IGNORE
	visible = false
	add_theme_stylebox_override("panel", UiKit.panel_style(0.97))
	var col := VBoxContainer.new()
	col.mouse_filter = Control.MOUSE_FILTER_IGNORE
	add_child(col)
	_title = UiKit.label("", UiKit.FONT_BODY, UiKit.accent_text())
	col.add_child(_title)
	_cost = HBoxContainer.new()
	_cost.add_theme_constant_override("separation", 14)
	col.add_child(_cost)
	_body = _wrapped(UiKit.TEXT)
	col.add_child(_body)
	_why = _wrapped(UiKit.WARN)
	col.add_child(_why)


static func _wrapped(color: Color) -> Label:
	var l := UiKit.label("", UiKit.FONT_SMALL, color)
	l.autowrap_mode = TextServer.AUTOWRAP_WORD_SMART
	l.custom_minimum_size = Vector2(WIDTH, 0)
	return l


## info: {title, key, cost: [[icon word, amount, short of it]], body, why}; all but the title may be left out.
func fill(info: Dictionary) -> void:
	var key := str(info.get("key", ""))
	_title.text = str(info.title) + ("   [%s]" % key if key != "" else "")
	var costs: Array = info.get("cost", [])
	while _cost.get_child_count() < costs.size():
		_cost.add_child(UiKit.label("", UiKit.FONT_HEAD))
	for i in _cost.get_child_count():
		var l := _cost.get_child(i) as Label
		l.visible = i < costs.size()
		if not l.visible:
			continue
		l.text = "%s %d" % [IconText.icon(str(costs[i][0])), int(costs[i][1])]
		l.add_theme_color_override("font_color", UiKit.WARN if costs[i][2] else UiKit.TEXT)
	_cost.visible = not costs.is_empty()
	for pair in [[_body, "body"], [_why, "why"]]:
		var label: Label = pair[0]
		label.text = str(info.get(pair[1], ""))
		label.visible = label.text != ""


## Above the button, kept inside the window.
func place_over(button: Control) -> void:
	reset_size()
	var at := button.get_global_rect()
	var room := get_viewport_rect().size
	var x := clampf(at.get_center().x - size.x * 0.5, 8.0, maxf(8.0, room.x - size.x - 8.0))
	var y := at.position.y - size.y - 8.0
	if y < 48.0:  # under the top bar: below the button instead
		y = at.end.y + 8.0
	global_position = Vector2(x, y)
