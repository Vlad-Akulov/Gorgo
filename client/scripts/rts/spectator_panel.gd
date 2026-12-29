extends CanvasLayer
# Spectating: an all-bot match, no fog, a free camera. The server sends everything public; this panel only jumps the camera.
# Same hooks as the Gods and Merchants panels (view, key(), consume_click()); it never sends a command.

const IconButton := preload("res://scripts/ui/icon_button.gd")
const JUMPS := [["1", "Spartan hero", "guard", 1], ["2", "Thebes base", "home", 2], ["3", "The Exchange", "exchange", 3],
	["4", "The dock", "port", 4], ["5", "Athens city", "temple", 7], ["F", "Follow the hero", "march", 5], ["M", "Whole map", "flag", 6], ["V", "Through the Spartan's eyes", "bow", 8]]

var view
var _follow := false
var buttons := {}  # key -> IconButton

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
	var grid := GridContainer.new()
	grid.columns = 4
	panel.add_child(grid)
	for jump in JUMPS:
		var b := IconButton.new(jump[0], _card.bind(jump[1]))
		b.set_symbol(jump[2])
		b.pressed.connect(_go.bind(int(jump[3])))
		grid.add_child(b)
		buttons[jump[0]] = b
	# open on the whole map (it is big), or on the hero when coming back from his eyes
	_go.call_deferred(1 if Net.get_meta("from_eyes", false) else 6)
	Net.remove_meta("from_eyes")

func _card(title: String) -> Dictionary:
	return {"title": title}

func _hero_pos() -> Variant:
	for row in view._world.get("heroes", []):
		if (int(row[7]) & 8) == 0:
			return Vector2(float(row[1]), float(row[2]))
	return null

func _go(which: int) -> void:
	if which >= 1 and which != 5 and which != 6 and which != 8:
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
		8:
			if not view._world.get("heroes", []).is_empty():
				get_tree().change_scene_to_file.call_deferred("res://scenes/fps/fps_view.tscn")
		7:
			for b in view._world.get("buildings", []):
				if int(b[8]) == Models.ATHENS_PLAYER:
					view.focus_on(Vector2(float(b[1]), float(b[2])))
					break

func _process(_dt: float) -> void:
	if view == null:
		return
	if _follow:
		var h = _hero_pos()
		if h != null:
			view.focus_on(h)
	buttons["F"].self_modulate = Color(0.5, 1.9, 0.6) if _follow else Color.WHITE  # lit while it follows

## The view asks its side panel these two, whichever seat's panel it is.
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
	if code == KEY_V:
		_go(8)
		return true
	if code == KEY_F:
		_go(5)
		return true
	if code == KEY_M:
		_go(6)
		return true
	return false
