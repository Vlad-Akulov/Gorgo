class_name MazeMapHud
extends Control
## Ariadne's map: the whole Labyrinth in a corner of the screen while you are inside it, with the vaults, the heart,
## the Minotaur and you. Only a hero that holds the map (server: Player::maze_map, `me.maze_map`) sees it.

## A click on a map that takes orders: where to, in world metres, and whether to fight on the way.
signal ordered(world: Vector2, attack: bool)

const CELL := 4.0
const N := 1
const E := 2
const S := 4
const W := 8
const PX := 252.0
const TALL := PX + 34.0  # the map and two lines of key under it

var _size := 0
var _walls := PackedByteArray()
var _hex := ""
var _me := Vector2.ZERO
var _goals: Array = []  # [Vector2 local metres, Color]
var _beast := Vector2(-1, -1)
var _exits: Array = []
var _people: Array = []  # [Vector2 local metres, Color]: units cast down here
var only_owner := -1     # show (and open for) this player's units alone; -1 = everyone's
var takes_orders := false:
	set(on):
		takes_orders = on
		mouse_filter = Control.MOUSE_FILTER_STOP if on else Control.MOUSE_FILTER_IGNORE


func _ready() -> void:
	add_to_group("maze_map")  # other panels keep off it
	mouse_filter = Control.MOUSE_FILTER_IGNORE
	custom_minimum_size = Vector2(PX + 12, TALL)
	set_anchors_and_offsets_preset(Control.PRESET_TOP_RIGHT)
	offset_left = -PX - 24  # (offsets, not position: that is measured from the left edge and put the map off screen)
	offset_right = -12
	offset_top = 70
	offset_bottom = 70 + TALL
	visible = false


static func any_below(w: Dictionary, owner := -1) -> bool:
	for u in w.get("units", []):
		if MazeView.inside(float(u[1])) and (owner < 0 or int(u[8]) == owner):
			return true
	return false


## Called every frame: `has_map` is me.maze_map, `hero` the local hero's world x/y (Vector2.ZERO when watching only
## the units that are down there).
func update_map(has_map: bool, hero: Vector2, w: Dictionary) -> void:
	var m: Dictionary = Net.maze
	if not has_map or not (MazeView.inside(hero.x) or any_below(w, only_owner)) or m.is_empty():
		visible = false
		return
	if str(m.get("walls", "")) != _hex:  # the hallways moved
		_hex = str(m.get("walls", ""))
		_size = int(m.get("size", 41))
		_walls = _hex.hex_decode()
		_exits.clear()
		for p in m.get("portals", []):
			_exits.append(Vector2(float(p[2]) - MazeView.SHIFT, float(p[3])))
	if _walls.size() != _size * _size:
		visible = false
		return
	visible = true
	_me = hero - Vector2(MazeView.SHIFT, 0)
	_people.clear()
	for u in w.get("units", []):
		if MazeView.inside(float(u[1])) and int(u[3]) > 0 and (only_owner < 0 or int(u[8]) == only_owner):
			var side: Color = Models.ATHENS_COLOR if int(u[8]) == Models.ATHENS_PLAYER else (Models.MERCHANT_COLOR if int(u[8]) == Models.MERCHANT_PLAYER else Color(0.75, 0.5, 0.95))
			_people.append([Vector2(float(u[1]) - MazeView.SHIFT, float(u[2])), side])
	_goals.clear()
	for o in w.get("objectives", []):
		var kind := int(o[1])
		if kind in [7, 8, 15, 17, 18] and int(o[5]) == 0:
			var colour: Color = {7: Color(1, 0.85, 0.3), 8: Color(1, 0.3, 0.25), 15: Color(0.3, 1.0, 0.75), 17: Color(0.45, 0.7, 1.0), 18: Color(1.0, 0.6, 0.1)}[kind]
			_goals.append([Vector2(float(o[2]) - MazeView.SHIFT, float(o[3])), colour])
	_beast = Vector2(-1, -1)
	for mo in w.get("monsters", []):
		if int(mo[6]) == 3:
			_beast = Vector2(float(mo[1]) / 100.0 - MazeView.SHIFT, float(mo[2]) / 100.0)
	queue_redraw()


func _gui_input(event: InputEvent) -> void:
	if not takes_orders or _size == 0 or not (event is InputEventMouseButton) or not event.pressed:
		return
	if not event.button_index in [MOUSE_BUTTON_LEFT, MOUSE_BUTTON_RIGHT]:
		return
	accept_event()
	var local: Vector2 = (event.position - Vector2(6, 6)) / (PX / (float(_size) * CELL))
	var side := float(_size) * CELL
	if local.x >= 0.0 and local.y >= 0.0 and local.x < side and local.y < side:
		ordered.emit(local + Vector2(MazeView.SHIFT, 0), event.button_index == MOUSE_BUTTON_RIGHT)


## The sides of a cell to draw as open although they are walled: the four short walls of a room whose walls wind round
## its middle (rooms.cpp, Shape::Pinwheel). Drawn as lines, with the room's outline, they read as a swastika. The walls
## still stand; only this map leaves them out.
func _left_out(i: int, j: int) -> int:
	if not MazeView.in_room(i, j):
		return 0
	@warning_ignore("integer_division")
	var x := 2 + 6 * clampi((i + 1) / 6, 0, 6)
	@warning_ignore("integer_division")
	var y := 2 + 6 * clampi((j + 1) / 6, 0, 6)
	if x == y and x == 20:  # the chamber has none
		return 0
	# each wall: the cell on its west or north side, and the side of that cell it closes
	var walls := [[x - 1, y - 1, E], [x + 1, y - 1, S], [x, y + 1, E], [x - 1, y, S]]
	for w in walls:
		if int(_walls[w[1] * _size + w[0]]) & w[2]:
			return 0  # not that kind of room
	var out := 0
	for w in walls:
		if i == w[0] and j == w[1]:
			out |= w[2]
		if w[2] == E and i == w[0] + 1 and j == w[1]:
			out |= W
		if w[2] == S and i == w[0] and j == w[1] + 1:
			out |= N
	return out


func _draw() -> void:
	if _size == 0:
		return
	var k := PX / (float(_size) * CELL)
	var o := Vector2(6, 6)
	draw_rect(Rect2(Vector2.ZERO, size), Color(0.04, 0.03, 0.02, 0.8))
	var wc := Color(0.85, 0.7, 0.45)
	for j in _size:
		for i in _size:
			var b := int(_walls[j * _size + i]) & 15
			var p := o + Vector2(i, j) * CELL * k
			var c := CELL * k
			if b == 0:
				continue  # solid rock
			b |= _left_out(i, j)
			if (b & N) == 0:
				draw_line(p, p + Vector2(c, 0), wc, 1.0)
			if (b & W) == 0:
				draw_line(p, p + Vector2(0, c), wc, 1.0)
			if (b & S) == 0:
				draw_line(p + Vector2(0, c), p + Vector2(c, c), wc, 1.0)
			if (b & E) == 0:
				draw_line(p + Vector2(c, 0), p + Vector2(c, c), wc, 1.0)
	for e in _exits:
		draw_circle(o + e * k, 3.0, Color(0.5, 0.9, 1.0))
	for g in _goals:
		draw_circle(o + g[0] * k, 4.0, g[1])
	if _beast.x >= 0.0:
		draw_circle(o + _beast * k, 4.0, Color(1.0, 0.15, 0.1))
	for q in _people:
		draw_rect(Rect2(o + q[0] * k - Vector2(2.5, 2.5), Vector2(5, 5)), q[1])
	if _me.x >= 0.0:
		draw_circle(o + _me * k, 4.0, Color(0.3, 1.0, 0.4))
	var key := "Click to send your lost units (right-click: fight). orange: treasure" if takes_orders else "Ariadne's map. gold: shard, red: heart, green: exit, blue: shrine"
	draw_multiline_string(ThemeDB.fallback_font, o + Vector2(0, PX + 12), key, HORIZONTAL_ALIGNMENT_LEFT, PX, 10, -1, Color(0.9, 0.85, 0.7))
