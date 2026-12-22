class_name MazeMapHud
extends Control
## Ariadne's map: the whole Labyrinth in a corner of the screen while you are inside it, with the vaults, the heart,
## the Minotaur and you. Only a hero that holds the map (server: Player::maze_map, `me.maze_map`) sees it.

const CELL := 4.0
const N := 1
const E := 2
const S := 4
const W := 8
const PX := 252.0

var _size := 0
var _walls := PackedByteArray()
var _hex := ""
var _me := Vector2.ZERO
var _goals: Array = []  # [Vector2 local metres, Color]
var _beast := Vector2(-1, -1)
var _exits: Array = []


func _ready() -> void:
	mouse_filter = Control.MOUSE_FILTER_IGNORE
	custom_minimum_size = Vector2(PX + 12, PX + 12)
	set_anchors_and_offsets_preset(Control.PRESET_TOP_RIGHT)
	position = Vector2(-PX - 24, 70)
	size = Vector2(PX + 12, PX + 12)
	visible = false


## Called every frame: `has_map` is me.maze_map, `hero` the local hero's world x/y.
func update_map(has_map: bool, hero: Vector2, w: Dictionary) -> void:
	var m: Dictionary = Net.maze
	if not has_map or not MazeView.inside(hero.x) or m.is_empty():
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
	draw_circle(o + _me * k, 4.0, Color(0.3, 1.0, 0.4))
	draw_string(ThemeDB.fallback_font, o + Vector2(2, size.y - 8), "Ariadne's map   gold: shard   red: heart   green: exit   blue: shrine", HORIZONTAL_ALIGNMENT_LEFT, -1, 10, Color(0.9, 0.85, 0.7))
