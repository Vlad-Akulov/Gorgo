extends CanvasLayer
# Spectating: an all-bot match, no fog, a free camera. The server sends everything public; this panel only jumps the camera.
# Same hooks as the Gods and Merchants panels (view, key(), consume_click()); it never sends a command.

var view
var _follow := false
var _label: Label
var _age := 0.0
var _hint: Label

func _ready() -> void:
	layer = 11
	var panel := PanelContainer.new()
	panel.add_theme_stylebox_override("panel", UiKit.panel_style())
	panel.set_anchors_preset(Control.PRESET_BOTTOM_RIGHT)
	panel.grow_horizontal = Control.GROW_DIRECTION_BEGIN
	panel.grow_vertical = Control.GROW_DIRECTION_BEGIN
	panel.offset_right = -12
	panel.offset_bottom = -28
	add_child(panel)
	add_child(UiKit.hint_line(Net.FACTION_SPECTATOR))
	var col := VBoxContainer.new()
	panel.add_child(col)
	for jump in [["1", "Spartan hero", 1], ["2", "Thebes base", 2], ["3", "The Exchange", 3], ["4", "The dock", 4], ["5", "Athens city", 7], ["F", "Follow the hero", 5], ["M", "Whole map", 6]]:
		var b := Button.new()
		b.text = "%s  %s" % [jump[0], jump[1]]
		b.custom_minimum_size = Vector2(220, 30)
		b.pressed.connect(_go.bind(int(jump[2])))
		col.add_child(b)
	_label = UiKit.label("", UiKit.FONT_SMALL, UiKit.MUTED)
	col.add_child(_label)
	_go.call_deferred(6)  # open on the whole map: it is big
	_hint = UiKit.label("Watching the bots play: no fog, nothing to command.", UiKit.FONT_SMALL, UiKit.MUTED)
	col.add_child(_hint)

func _hero_pos() -> Variant:
	for row in view._world.get("heroes", []):
		if (int(row[7]) & 8) == 0:
			return Vector2(float(row[1]), float(row[2]))
	return null

func _go(which: int) -> void:
	if which >= 1 and which != 5 and which != 6:
		view.zoom = minf(view.zoom, 70.0)  # from the whole map, a jump comes down close enough to see who is there
	match which:
		6:  # the whole map: pulled right back
			view.focus_on(view.map_size * 0.5)
			view.zoom = maxf(view.map_size.x, view.map_size.y) * 1.05
		1:
			var h = _hero_pos()
			if h != null:
				view.focus_on(h)
		2:
			view.focus_on(view.map_size * Vector2(0.5, 0.12))  # (the Theban start is near the top of the map)
			for b in view._world.get("buildings", []):
				if int(b[5]) == 2 and int(b[8]) != Models.ATHENS_PLAYER:  # the first Theban building found (Athens' carry the same faction)
					view.focus_on(Vector2(float(b[1]), float(b[2])))
					break
		3:
			var s = view._world.get("shop", null)
			if s is Dictionary:
				view.focus_on(Vector2(float(s.get("x", 0)), float(s.get("y", 0))))
		4:
			var p = view._world.get("port", null)
			if p is Dictionary:
				view.focus_on(Vector2(float(p.get("x", 0)), float(p.get("y", 0))))
		5:
			_follow = not _follow
		7:
			for b in view._world.get("buildings", []):
				if int(b[8]) == Models.ATHENS_PLAYER:
					view.focus_on(Vector2(float(b[1]), float(b[2])))
					break

func _process(dt: float) -> void:
	if view == null:
		return
	_age += dt
	_hint.visible = _age < 20.0
	if _follow:
		var h = _hero_pos()
		if h != null:
			view.focus_on(h)
	var m: Dictionary = view.match_state()
	_label.text = "Follow: %s" % ("on" if _follow else "off")
	if int(m.get("phase", 1)) == 2:
		_label.text += "   (match over, a new one starts soon)"

## The view asks its side panel these two, whichever seat's panel it is (see gods_panel.gd).
func refusal() -> String:
	return ""

func forget_match() -> void:  # a rematch: open on the whole map again
	_go(6)

func consume_click(_screen: Vector2) -> bool:
	return false

func key(code: int) -> bool:
	if code >= KEY_1 and code <= KEY_5:
		_go(7 if code == KEY_5 else code - KEY_0)
		return true
	if code == KEY_F:
		_go(5)
		return true
	if code == KEY_M:
		_go(6)
		return true
	return false
