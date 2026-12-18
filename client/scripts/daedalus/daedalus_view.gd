extends Control
## Daedalus, the maze keeper: a top-down plan of the Labyrinth. Move the cursor with the arrow keys (or click a cell),
## then lay a trap there: 1 spike, 2 snare, 3 alarm; 4 wakes the Minotaur (no cell needed). Traps cost Cunning, which
## refills faster the more heroes are inside; every 15 s an intruder spends in the maze is Kleos for you.
## The server decides everything (game/src/daedalus.cpp); this view only draws the maze from the "maze" message
## (passage bits N=1 E=2 S=4 W=8, as MazeView reads them) and sends {"type":"trade","act":n,"a":cx,"b":cy}.
## Not run under Godot yet: written to match maze_view.gd and the bridge JSON by reading them.

const SHIFT := 4096.0
const CELL := 4.0
const N := 1
const E := 2
const S := 4
const W := 8
const ACTS := {KEY_1: 1, KEY_2: 2, KEY_3: 3, KEY_5: 5, KEY_6: 6}
const NAMES := {1: "Spike", 2: "Snare", 3: "Alarm"}
const COST := {1: 20, 2: 25, 3: 15, 4: 40}

var _size := 0
var _walls := PackedByteArray()
var _cursor := Vector2i(20, 20)
var _help := false
var _result := ""
var _result_t := 0.0


func _ready() -> void:
	set_process(true)
	focus_mode = Control.FOCUS_NONE
	mouse_filter = Control.MOUSE_FILTER_IGNORE  # clicks and keys come through _input, so no Control eats the arrows
	if not Net.maze.is_empty():
		_on_maze(Net.maze)
	Net.maze_received.connect(_on_maze)
	Net.command_result.connect(_on_result)


func _on_result(r: Dictionary) -> void:
	var res := str(r.get("result", ""))
	_result = "Placed." if res == "ok" else ("Not enough Cunning." if res == "cannot_afford" else "Can't do that there (a wall, a trap already here, or 10 traps out).")
	_result_t = Time.get_ticks_msec() / 1000.0


func _on_maze(m: Dictionary) -> void:
	_size = int(m.get("size", 41))
	_walls = str(m.get("walls", "")).hex_decode()


func _process(_dt: float) -> void:
	queue_redraw()


func _cell_to_screen(c: Vector2) -> Vector2:
	var side := minf(size.x, size.y - 90.0)
	return Vector2((size.x - side) / 2.0, 70.0) + c * (side / float(maxi(_size, 1)))


func _world_to_cell(x: float, y: float) -> Vector2:
	return Vector2((x - SHIFT - 0.5) / CELL, (y - 0.5) / CELL)


func _input(ev: InputEvent) -> void:
	if ev is InputEventMouseButton and ev.pressed and ev.button_index == MOUSE_BUTTON_LEFT and _size > 0:
		var side := minf(size.x, size.y - 90.0)
		var p: Vector2 = (ev.position - _cell_to_screen(Vector2.ZERO)) / (side / float(_size))
		_cursor = Vector2i(clampi(int(p.x), 0, _size - 1), clampi(int(p.y), 0, _size - 1))
	elif ev is InputEventKey and ev.pressed and not ev.echo:
		match ev.keycode:
			KEY_LEFT: _cursor.x = maxi(0, _cursor.x - 1)
			KEY_RIGHT: _cursor.x = mini(_size - 1, _cursor.x + 1)
			KEY_UP: _cursor.y = maxi(0, _cursor.y - 1)
			KEY_DOWN: _cursor.y = mini(_size - 1, _cursor.y + 1)
			KEY_4: Net.send_command({"type": "trade", "act": 4, "a": 0, "b": 0})
			KEY_H: _help = not _help
			_:
				if ACTS.has(ev.keycode):
					Net.send_command({"type": "trade", "act": ACTS[ev.keycode], "a": _cursor.x, "b": _cursor.y})


func _draw() -> void:
	draw_rect(Rect2(Vector2.ZERO, size), Color(0.07, 0.06, 0.05))
	var me: Dictionary = Net.world.get("me", {})
	var match_d: Dictionary = Net.world.get("match", {})
	var f := ThemeDB.fallback_font
	draw_string(f, Vector2(16, 28), "DAEDALUS, THE MAZE KEEPER   Cunning %d   Kleos %d / %d" % [int(me.get("bronze", 0)), int(me.get("kleos", 0)), int(match_d.get("goal", 180))], HORIZONTAL_ALIGNMENT_LEFT, -1, 22, Color(0.95, 0.85, 0.5))
	draw_string(f, Vector2(16, 52), "Arrows / click: pick a cell.  1 Spike (20)  2 Snare (25)  3 Alarm (15)  5 Lure (30)  6 Echo (20)  4 Wake the Minotaur (40).  H: help", HORIZONTAL_ALIGNMENT_LEFT, -1, 16, Color(0.8, 0.8, 0.8))
	if _result != "" and Time.get_ticks_msec() / 1000.0 - _result_t < 3.0:
		draw_string(f, Vector2(size.x - 560, 28), _result, HORIZONTAL_ALIGNMENT_LEFT, -1, 20, Color(1, 0.9, 0.4))
	if _size == 0:
		draw_string(f, Vector2(16, 90), "Waiting for the maze...", HORIZONTAL_ALIGNMENT_LEFT, -1, 20, Color.WHITE)
		return
	var cs := _cell_to_screen(Vector2(1, 0)).x - _cell_to_screen(Vector2.ZERO).x
	for cy in _size:
		for cx in _size:
			var bits := int(_walls[cy * _size + cx]) if cy * _size + cx < _walls.size() else 0
			var o := _cell_to_screen(Vector2(cx, cy))
			draw_rect(Rect2(o, Vector2(cs, cs)), Color(0.16, 0.14, 0.11))
			var wc := Color(0.75, 0.65, 0.45)
			if bits & N == 0: draw_line(o, o + Vector2(cs, 0), wc, 1.5)
			if bits & S == 0: draw_line(o + Vector2(0, cs), o + Vector2(cs, cs), wc, 1.5)
			if bits & W == 0: draw_line(o, o + Vector2(0, cs), wc, 1.5)
			if bits & E == 0: draw_line(o + Vector2(cs, 0), o + Vector2(cs, cs), wc, 1.5)
	for o in Net.world.get("objectives", []):
		var kind := int(o[1])
		if o[2] < SHIFT:
			continue
		var c := _world_to_cell(float(o[2]), float(o[3])).floor()  # the server puts a trap at a cell's centre, so snap to that cell
		var p := _cell_to_screen(c)
		if kind == 12:  # a trap of mine: reserved0 = 1 spike, 2 snare, 3 alarm
			draw_rect(Rect2(p, Vector2(cs, cs)), Color(0.9, 0.3, 0.2, 0.8))
			draw_string(f, p + Vector2(1, cs - 1), "SPA"[int(o[5]) - 1] if int(o[5]) >= 1 and int(o[5]) <= 3 else "?", HORIZONTAL_ALIGNMENT_LEFT, -1, int(cs), Color.WHITE)
		elif kind == 13:  # my echo: the Minotaur goes to look at the noise
			draw_arc(p + Vector2(cs, cs) / 2.0, cs * (0.5 + 0.5 * (1.0 - float(o[4]) / 100.0)), 0.0, TAU, 20, Color(0.4, 0.9, 1.0), 2.0)
		elif kind == 7 and int(o[6]) == 1:  # my lure: looks like a Thread Shard to the Spartan
			draw_circle(p + Vector2(cs, cs) / 2.0, cs * 0.45, Color(1.0, 0.45, 0.2))
			draw_string(f, p + Vector2(1, cs - 1), "L", HORIZONTAL_ALIGNMENT_LEFT, -1, int(cs), Color.WHITE)
		elif kind == 7 or kind == 8:
			draw_circle(p + Vector2(cs, cs) / 2.0, cs * 0.45, Color(0.4, 0.8, 1.0))
	for h in Net.world.get("heroes", []):
		if float(h[1]) < SHIFT:
			continue
		var hp := _cell_to_screen(_world_to_cell(float(h[1]), float(h[2])))  # already a fractional cell position
		draw_circle(hp, cs * 0.7, Color(0.3, 1.0, 0.4))
	var cp := _cell_to_screen(Vector2(_cursor))
	draw_rect(Rect2(cp, Vector2(cs, cs)), Color(1, 1, 0.3), false, 2.5)
	if _help:
		draw_rect(Rect2(60, 90, size.x - 120, 150), Color(0, 0, 0, 0.85))
		draw_string(f, Vector2(80, 125), "Heroes (green) who enter the Labyrinth earn you Cunning and Kleos for every second inside.", HORIZONTAL_ALIGNMENT_LEFT, -1, 18, Color.WHITE)
		draw_string(f, Vector2(80, 155), "A trap fires once when a hero comes within about 1.5 m: spike hurts, snare holds for 3 s, alarm makes them loud to the Minotaur.", HORIZONTAL_ALIGNMENT_LEFT, -1, 16, Color.WHITE)
		draw_string(f, Vector2(80, 185), "A Lure (5) is a fake Thread Shard everyone sees: whoever takes it is speared, snared and made loud at once, and you earn 4 Kleos. An Echo (6) is a phantom noise: the Minotaur goes to look, wasting its time, and every catch it makes pays you 2 Kleos. Only 10 traps at a time, one per cell. Only you can see them. You win by reaching the Kleos goal ahead of the others.", HORIZONTAL_ALIGNMENT_LEFT, -1, 16, Color.WHITE)
