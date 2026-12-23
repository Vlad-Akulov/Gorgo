class_name PocketView
extends Control
## XCOM-style top-down view of the Argo pocket: grid, walls, cover markers, AP pips, move and
## attack previews, overwatch coverage and a round clock. Driven only by a PocketFeed snapshot
## (fake today, the server later); it never decides anything, the server does.
##
## Keys: 1 move, 2 attack, 3 overwatch, Tab next unit, mouse hover previews, left click selects a unit.

const IconText := preload("res://scripts/icon_text.gd")
const CELL := 16.0
const MODES := ["move", "attack", "overwatch"]
const ENDINGS := {"won": "THE STAR IS YOURS", "wiped": "YOUR CREW IS LOST", "expired": "TIME RAN OUT: THE POCKET HAS CLOSED"}
const VIEW := 44          # cells shown per side; the pocket is 64 wide, pan with the arrow keys
const GRID_POS := Vector2(284, 8)
const TEAM := Color("2fa8a0")
const FOE := Color("d9503f")
const COL_BG := Color("14181c")
const COL_FLOOR := Color("2a3138")
const COL_OUT := Color("0d0f12")
const COL_WALL := Color("5b636b")
const COL_COVER := Color("a98d52")
const COL_MOVE := Color(0.25, 0.55, 1.0, 0.28)
const COL_FAR := Color(1.0, 1.0, 1.0, 0.04)
const COL_OVERWATCH := Color(1.0, 0.62, 0.15, 0.10)
const COL_GOLD := Color("e7c14a")
const UNIT_HP := 400.0              # an Argo unit's full health (world/pocket)
const GUARDIAN_ID := 0xF000         # intruder ids from here are the star's guardians
const PATRONS := {1: "Sparta", 2: "Thebes", 5: "the Merchants", 8: "Athens"}

var feed: PocketFeed
var selected := 0
var mode := "move"          # move | attack | overwatch
var hover := Vector2i(-1, -1)
var view_origin := Vector2i(8, 10)   # top-left cell of the window

var _help: HelpOverlay
var _intro: IntroBanner

func _ready() -> void:
	custom_minimum_size = Vector2(1280, 720)
	mouse_filter = Control.MOUSE_FILTER_STOP
	if feed == null:
		var net := get_node_or_null("/root/Net")
		if net != null and net.has_meta("pocket_real") and net.get_meta("pocket_real"):
			feed = PocketFeed.real(net)
		else:
			feed = PocketFeed.fake()
	set_process(true)
	# the same first-run card and Esc help as every other seat
	_help = HelpOverlay.make(3)
	add_child(_help)
	if not OS.get_cmdline_user_args().has("--nointro"):
		_intro = IntroBanner.make("You lead the Argo. Win the pocket: hold the star.", [
			"You move in turns. Give orders while the window is open; they run at the next turn.",
			"Keys 1, 2, 3 pick move, attack or overwatch; then click the board.",
			"Hold the star 2 turns in a row with no intruder within 3 cells.",
			"Guardians (squares) strike at your side. Q picks whom the next star is won for."])
		add_child(_intro)

var _framed := 0             # the star the window was last framed on

func _process(_delta: float) -> void:
	if _framed != maxi(1, feed.arenas) and not _snap().get("waiting", false):
		_framed = maxi(1, feed.arenas)
		_frame_units()
	queue_redraw()

## Shows the units and the objective: the window is smaller than the 64 x 64 pocket.
func _frame_units() -> void:
	var lo: Vector2i = _snap()["objective"]
	var hi := lo
	for u in _snap()["units"]:
		lo = Vector2i(mini(lo.x, u["cell"].x), mini(lo.y, u["cell"].y))
		hi = Vector2i(maxi(hi.x, u["cell"].x), maxi(hi.y, u["cell"].y))
	var mid := (lo + hi) / 2
	view_origin = Vector2i(clampi(mid.x - VIEW / 2, 0, PocketModel.GRID - VIEW), clampi(mid.y - VIEW / 2, 0, PocketModel.GRID - VIEW))

# ---- helpers -----------------------------------------------------------------------------------

func _snap() -> Dictionary:
	return feed.snapshot()

func _model() -> PocketModel:
	return feed.model()

func visible_cell(c: Vector2i) -> bool:
	return c.x >= view_origin.x and c.y >= view_origin.y and c.x < view_origin.x + VIEW and c.y < view_origin.y + VIEW

func view_rect() -> Rect2:
	return Rect2(GRID_POS, Vector2(VIEW, VIEW) * CELL)

func cell_rect(c: Vector2i) -> Rect2:
	return Rect2(GRID_POS + Vector2(c - view_origin) * CELL, Vector2(CELL, CELL))

func cell_centre(c: Vector2i) -> Vector2:
	return GRID_POS + (Vector2(c - view_origin) + Vector2(0.5, 0.5)) * CELL

func cell_at(p: Vector2) -> Vector2i:
	var q := (p - GRID_POS) / CELL
	return Vector2i(floori(q.x), floori(q.y)) + view_origin

func selected_unit() -> Dictionary:
	for u in _snap()["units"]:
		if u["id"] == selected:
			return u
	return {}

func unit_cells(except_id := -1) -> Array:
	var out := []
	for u in _snap()["units"]:
		if u["alive"] and u["id"] != except_id:
			out.append(u["cell"])
	return out

func intruder_at(c: Vector2i) -> Dictionary:
	for e in _snap()["intruders"]:
		if e["cell"] == c:
			return e
	return {}

# ---- input -------------------------------------------------------------------------------------

func _gui_input(ev: InputEvent) -> void:
	if ev is InputEventMouseMotion:
		hover = cell_at((ev as InputEventMouseMotion).position)
	elif ev is InputEventMouseButton and (ev as InputEventMouseButton).pressed:
		var mb := ev as InputEventMouseButton
		var c := cell_at(mb.position)
		for i in MODES.size():  # the three order buttons are buttons, as on every other seat
			if mb.button_index == MOUSE_BUTTON_LEFT and _mode_rect(i).has_point(mb.position):
				mode = MODES[i]
				return
		if mb.button_index == MOUSE_BUTTON_RIGHT:
			var su := selected_unit()
			if not su.is_empty():
				feed.clear_orders(su["id"])
		elif mb.button_index == MOUSE_BUTTON_LEFT:
			for u in _snap()["units"]:
				if u["alive"] and u["cell"] == c:
					selected = u["id"]
					return
			_give_order(c)

## Adds an order for the selected unit at the clicked cell. Only the real feed sends it to the server.
func _give_order(c: Vector2i) -> void:
	var u := selected_unit()
	if u.is_empty() or not u["alive"] or not _model().in_grid(c):
		return
	match mode:
		"move":
			if _model().walkable(c):
				feed.add_order(u["id"], {"k": "move", "x": c.x, "y": c.y})
		"attack":
			var e := intruder_at(c)
			if not e.is_empty():
				feed.add_order(u["id"], {"k": "attack", "id": e["id"]})
		"overwatch":
			feed.add_order(u["id"], {"k": "overwatch"})

func _unhandled_key_input(ev: InputEvent) -> void:
	var k := ev as InputEventKey
	if k == null or not k.pressed:
		return
	if (k.keycode == KEY_ESCAPE or k.keycode == KEY_H) and not k.echo:
		if is_instance_valid(_intro):
			_intro.dismiss()
		_help.toggle()
		return
	if _help.is_open():
		return
	match k.keycode:
		KEY_LEFT: view_origin.x = clampi(view_origin.x - 4, 0, PocketModel.GRID - VIEW)
		KEY_RIGHT: view_origin.x = clampi(view_origin.x + 4, 0, PocketModel.GRID - VIEW)
		KEY_UP: view_origin.y = clampi(view_origin.y - 4, 0, PocketModel.GRID - VIEW)
		KEY_DOWN: view_origin.y = clampi(view_origin.y + 4, 0, PocketModel.GRID - VIEW)
		KEY_Q:
			if not k.echo:
				feed.cycle_patron()
		KEY_1: mode = "move"
		KEY_2: mode = "attack"
		KEY_3: mode = "overwatch"
		KEY_TAB:
			var alive := []
			for u in _snap()["units"]:
				if u["alive"]:
					alive.append(u["id"])
			if not alive.is_empty():
				selected = alive[(alive.find(selected) + 1) % alive.size()]

func _draw_range_box(cell: Vector2i, m: PocketModel, col: Color) -> void:
	# Range is Chebyshev (a square of cells), exactly as the server measures it.
	var r := Rect2(GRID_POS + Vector2(cell - view_origin - Vector2i(m.range_cells, m.range_cells)) * CELL,
			Vector2(2 * m.range_cells + 1, 2 * m.range_cells + 1) * CELL)
	draw_rect(r.intersection(view_rect()), col, false, 1.5)

func _tag(font: Font, pos: Vector2, text: String, col: Color, fsize := 12) -> void:
	# Text on a dark plate so it stays readable over any overlay.
	var w := font.get_string_size(text, HORIZONTAL_ALIGNMENT_LEFT, -1, fsize).x
	draw_rect(Rect2(pos + Vector2(-3, -fsize), Vector2(w + 6, fsize + 6)), Color(0, 0, 0, 0.7))
	draw_string(font, pos, text, HORIZONTAL_ALIGNMENT_LEFT, -1, fsize, col)

# ---- drawing -----------------------------------------------------------------------------------

func _draw() -> void:
	var m := _model()
	var font := ThemeDB.fallback_font
	draw_rect(Rect2(Vector2.ZERO, size), COL_BG)
	_draw_ground(m)
	_draw_overwatch(m)
	_draw_move_preview(m, font)
	_draw_cover_and_walls(m)
	_draw_grid()
	_draw_objective()
	_draw_intruders(font)
	_draw_queued_orders(font)
	_draw_units(font)
	_draw_attack_preview(m, font)
	_draw_roster(font)
	_draw_clock(font)
	_draw_help(font)

## What has been ordered this round, per unit: a line through the move cells, a red line to an attack
## target, an amber ring for overwatch. Orders run at the next Argo turn.
func _draw_queued_orders(font: Font) -> void:
	if _snap().get("waiting", false):
		_tag(font, Vector2(size.x * 0.5 - 150, size.y * 0.5), "waiting for the server's pocket (--pocket-demo)", Color.WHITE, 18)
		return
	for u in _snap()["units"]:
		if not u["alive"]:
			continue
		var at: Vector2i = u["cell"]
		var pts := PackedVector2Array([cell_centre(at)])
		for o in feed.queue_of(u["id"]):
			match o["k"]:
				"move":
					at = Vector2i(int(o["x"]), int(o["y"]))
					pts.append(cell_centre(at))
					draw_circle(cell_centre(at), 3.0, Color("7fb6ff"))
				"attack":
					for e in _snap()["intruders"]:
						if e["id"] == int(o["id"]):
							draw_line(cell_centre(at), cell_centre(e["cell"]), Color(FOE, 0.8), 1.5)
				"overwatch":
					draw_arc(cell_centre(at), CELL * 0.6, 0, TAU, 20, Color("ffa726"), 2.0)
		if pts.size() > 1:
			draw_polyline(pts, Color(0.5, 0.71, 1.0, 0.7), 1.5)

func _draw_ground(m: PocketModel) -> void:
	for y in range(view_origin.y, view_origin.y + VIEW):
		for x in range(view_origin.x, view_origin.x + VIEW):
			var c := Vector2i(x, y)
			var inside := m.blocked[PocketModel.idx(c)] == 0 or _is_wall(m, c)
			draw_rect(cell_rect(c), COL_FLOOR if inside else COL_OUT)

func _is_wall(m: PocketModel, c: Vector2i) -> bool:
	# A wall is a blocked cell inside the disc; outside-disc cells are blocked too but drawn as void.
	var dx := c.x - 31.5
	var dy := c.y - 31.5
	return m.blocked[PocketModel.idx(c)] != 0 and dx * dx + dy * dy <= 32.0 * 32.0

func _draw_grid() -> void:
	var col := Color(1, 1, 1, 0.05)
	var strong := Color(1, 1, 1, 0.11)
	for i in VIEW + 1:
		var cx := strong if (view_origin.x + i) % 8 == 0 else col
		var cy := strong if (view_origin.y + i) % 8 == 0 else col
		draw_line(GRID_POS + Vector2(i * CELL, 0), GRID_POS + Vector2(i * CELL, VIEW * CELL), cx, 1.0)
		draw_line(GRID_POS + Vector2(0, i * CELL), GRID_POS + Vector2(VIEW * CELL, i * CELL), cy, 1.0)

func _draw_cover_and_walls(m: PocketModel) -> void:
	for y in range(view_origin.y, view_origin.y + VIEW):
		for x in range(view_origin.x, view_origin.x + VIEW):
			var c := Vector2i(x, y)
			if _is_wall(m, c):
				var r := cell_rect(c)
				draw_rect(r, COL_WALL)
				draw_rect(Rect2(r.position, Vector2(r.size.x, 3)), COL_WALL.lightened(0.25))
			elif m.covered(c):
				# Half-shield marker: low wall block with a notch, so it reads as "duck behind this".
				var r := cell_rect(c).grow(-1.5)
				draw_rect(Rect2(r.position + Vector2(0, r.size.y * 0.35), Vector2(r.size.x, r.size.y * 0.65)), COL_COVER)
				draw_rect(Rect2(r.position + Vector2(r.size.x * 0.15, r.size.y * 0.15), Vector2(r.size.x * 0.7, r.size.y * 0.2)), COL_COVER.darkened(0.25))

func _draw_overwatch(m: PocketModel) -> void:
	# Armed units always show their kill zone; the selected unit shows it in overwatch mode as a preview.
	for u in _snap()["units"]:
		var show: bool = u["alive"] and (u["armed"] or (mode == "overwatch" and u["id"] == selected))
		if not show:
			continue
		for c in m.sight_cells(u["cell"]):
			if visible_cell(c):
				draw_rect(cell_rect(c), COL_OVERWATCH)
		_draw_range_box(u["cell"], m, Color(1.0, 0.62, 0.15, 0.6))

func _draw_move_preview(m: PocketModel, font: Font) -> void:
	if mode != "move":
		return
	var u := selected_unit()
	if u.is_empty() or not u["alive"]:
		return
	var occupied := unit_cells(u["id"])
	var reach := m.reachable(u["cell"], u["ap"], occupied)
	for c in reach:
		if visible_cell(c):
			draw_rect(cell_rect(c), COL_MOVE)
	if m.in_grid(hover) and m.walkable(hover) and hover != u["cell"]:
		var path := m.find_path(u["cell"], hover, occupied)
		var steps := path.size()
		var pts := PackedVector2Array([cell_centre(u["cell"])])
		for i in mini(steps, u["ap"]):
			pts.append(cell_centre(path[i]))
		if pts.size() > 1:
			draw_polyline(pts, Color("7fb6ff"), 2.0)
		if steps > u["ap"]:
			# Beyond the AP: the server walks as far as the AP allow, show the rest dashed.
			var far := PackedVector2Array([cell_centre(path[u["ap"] - 1]) if u["ap"] > 0 else cell_centre(u["cell"])])
			for i in range(u["ap"], steps):
				far.append(cell_centre(path[i]))
			draw_polyline(far, Color(1, 1, 1, 0.3), 1.0)
		var label := "%d AP" % steps if steps <= u["ap"] else "%d AP (go %d)" % [steps, u["ap"]]
		if steps > 0:
			_tag(font, cell_centre(hover) + Vector2(10, -8), label, Color("cfe3ff"))

func _draw_objective() -> void:
	var c: Vector2i = _snap()["objective"]
	var p := cell_centre(c)
	draw_arc(p, CELL * 1.2, 0, TAU, 24, COL_GOLD, 2.0)
	draw_arc(p, CELL * 3.5, 0, TAU, 48, Color(COL_GOLD, 0.35), 1.0)   # contest radius (3 cells)
	var star := PackedVector2Array()
	for i in 10:
		var a := -PI / 2 + i * PI / 5
		star.append(p + Vector2(cos(a), sin(a)) * (CELL * 0.55 if i % 2 == 0 else CELL * 0.25))
	draw_colored_polygon(star, COL_GOLD)

func _draw_intruders(_font: Font) -> void:  # the Spartan and Thebans who wander in; the server does not say which
	for e in _snap()["intruders"]:
		var p := cell_centre(e["cell"])
		var r := CELL * 0.48
		if int(e["id"]) >= GUARDIAN_ID:
			draw_rect(Rect2(p - Vector2(r, r) * 0.8, Vector2(r, r) * 1.6), FOE.darkened(0.25))
			draw_rect(Rect2(p - Vector2(r, r) * 0.8, Vector2(r, r) * 1.6), Color(COL_GOLD, 0.8), false, 1.0)
		else:
			draw_colored_polygon(PackedVector2Array([p + Vector2(0, -r), p + Vector2(r, 0), p + Vector2(0, r), p + Vector2(-r, 0)]), FOE)
		if e["loud"]:
			draw_arc(p, CELL * 0.95, 0, TAU, 24, Color(FOE, 0.7), 1.0)

func _draw_units(font: Font) -> void:
	for u in _snap()["units"]:
		var p := cell_centre(u["cell"])
		if not u["alive"]:
			draw_line(p + Vector2(-4, -4), p + Vector2(4, 4), Color(1, 1, 1, 0.35), 2.0)
			draw_line(p + Vector2(-4, 4), p + Vector2(4, -4), Color(1, 1, 1, 0.35), 2.0)
			continue
		draw_circle(p, CELL * 0.42, TEAM)
		if u["id"] == selected:
			draw_arc(p, CELL * 0.72, 0, TAU, 24, Color.WHITE, 2.0)
		if u["armed"]:
			draw_colored_polygon(PackedVector2Array([p + Vector2(-4, -CELL * 0.95), p + Vector2(4, -CELL * 0.95), p + Vector2(0, -CELL * 0.5)]), Color("ffa726"))
		# AP pips above, HP bar below.
		var pips := _pips(u["ap"])
		for i in pips:
			var on: bool = i < u["ap"]
			draw_rect(Rect2(p + Vector2(-9 + i * 19.2 / pips, -CELL * 0.95 - 5), Vector2(14.4 / pips, 2.4)), Color("9be8ff") if on else Color(1, 1, 1, 0.12))
		draw_rect(Rect2(p + Vector2(-6, CELL * 0.5), Vector2(12, 2)), Color(0, 0, 0, 0.6))
		draw_rect(Rect2(p + Vector2(-6, CELL * 0.5), Vector2(12.0 * clampf(u["hp"] / UNIT_HP, 0, 1), 2)), Color("6fd16f") if u["hp"] > 160 else Color("e0a030"))
		draw_string(font, p + Vector2(-3, 4), str(u["id"] + 1), HORIZONTAL_ALIGNMENT_LEFT, -1, 9, Color(0, 0.1, 0.1))

func _draw_attack_preview(m: PocketModel, font: Font) -> void:
	var u := selected_unit()
	if u.is_empty() or not u["alive"] or mode == "move":
		return
	var overwatch := mode == "overwatch"
	if overwatch:
		var ap_ok: bool = u["ap"] >= m.overwatch_ap
		_tag(font, GRID_POS + Vector2(8, VIEW * CELL - 10), "Overwatch: %d AP, first mover in the zone gets a reaction shot (%d%%, 0.3 s delay)%s" %
				[m.overwatch_ap, m.overwatch_hit_pct, "" if ap_ok else "  - not enough AP"], Color("ffd9a0"))
		return
	# Attack: preview every visible intruder; the hovered one gets the full readout.
	for e in _snap()["intruders"]:
		var pv := m.attack_preview(u["cell"], e["cell"], u["ap"], false)
		var col := Color("6fe36f") if pv["ok"] else Color(1, 1, 1, 0.18)
		var a := cell_centre(u["cell"])
		var b := cell_centre(e["cell"])
		if pv["ok"] or hover == e["cell"]:
			draw_line(a, b, col, 2.0 if pv["ok"] else 1.0)
		if hover == e["cell"]:
			var text := "%d%%%s" % [pv["hit_pct"], "  (cover -%d)" % m.cover_hit_penalty_pct if pv["cover"] else ""] if pv["ok"] else str(pv["reason"])
			_tag(font, b + Vector2(12, -10), text, col, 13)
	_draw_range_box(u["cell"], m, Color(1, 1, 1, 0.3))

func _draw_roster(font: Font) -> void:
	var y := 20.0
	draw_string(font, Vector2(14, y), "ARGO", HORIZONTAL_ALIGNMENT_LEFT, -1, 16, TEAM)
	y += 12
	for u in _snap()["units"]:
		var r := Rect2(Vector2(10, y), Vector2(262, 50))
		draw_rect(r, Color(1, 1, 1, 0.08 if u["id"] == selected else 0.03))
		if u["id"] == selected:
			draw_rect(Rect2(r.position, Vector2(3, r.size.y)), TEAM)
		var dead: bool = not u["alive"]
		draw_string(font, r.position + Vector2(12, 20), "Unit %d%s" % [u["id"] + 1, "  (down)" if dead else ""], HORIZONTAL_ALIGNMENT_LEFT, -1, 14, Color(1, 1, 1, 0.35 if dead else 0.95))
		if not dead:
			var pips := _pips(u["ap"])
			for i in pips:
				draw_rect(Rect2(r.position + Vector2(12 + i * 84.0 / pips, 28), Vector2(60.0 / pips, 10)), Color("9be8ff") if i < u["ap"] else Color(1, 1, 1, 0.12))
			draw_string(font, r.position + Vector2(104, 37), "AP %d" % u["ap"], HORIZONTAL_ALIGNMENT_LEFT, -1, 11, Color("9be8ff"))
			draw_rect(Rect2(r.position + Vector2(160, 30), Vector2(90, 6)), Color(0, 0, 0, 0.5))
			draw_rect(Rect2(r.position + Vector2(160, 30), Vector2(90.0 * clampf(u["hp"] / UNIT_HP, 0, 1), 6)), Color("6fd16f") if u["hp"] > 160 else Color("e0a030"))
			if u["armed"]:
				draw_string(font, r.position + Vector2(190, 18), "OVERWATCH", HORIZONTAL_ALIGNMENT_LEFT, -1, 10, Color("ffa726"))
		y += 56
	# Legend for the markers.
	y += 10
	var items := [["wall", COL_WALL], ["cover (-25% to hit)", COL_COVER], ["overwatch zone", COL_OVERWATCH.lightened(0.2)], ["can reach this turn", Color("5f8fe0")], ["intruder (real time)", FOE], ["guardian (square)", FOE.darkened(0.25)]]
	for it in items:
		draw_rect(Rect2(Vector2(14, y - 9), Vector2(10, 10)), it[1])
		draw_string(font, Vector2(32, y), it[0], HORIZONTAL_ALIGNMENT_LEFT, -1, 11, Color(1, 1, 1, 0.8))
		y += 17

func _draw_clock(font: Font) -> void:
	var s := _snap()
	var turn: bool = s["phase"] == "turn"
	var x := GRID_POS.x + VIEW * CELL + 14
	var w := size.x - x - 12
	draw_string(font, Vector2(x, 24), "ROUND %d" % (s["round"] + 1), HORIZONTAL_ALIGNMENT_LEFT, -1, 16, Color.WHITE)
	draw_string(font, Vector2(x, 48), "ARGO TURN" if turn else "OPEN WINDOW", HORIZONTAL_ALIGNMENT_LEFT, -1, 15, Color("ffb74d") if turn else Color("9be8ff"))
	var frac := 1.0 - float(s["ticks_left"]) / float(s["phase_ticks"])
	draw_rect(Rect2(Vector2(x, 58), Vector2(w, 8)), Color(1, 1, 1, 0.1))
	draw_rect(Rect2(Vector2(x, 58), Vector2(w * frac, 8)), Color("ffb74d") if turn else Color("9be8ff"))
	draw_string(font, Vector2(x, 84), "%.1f s left" % (s["ticks_left"] / 20.0), HORIZONTAL_ALIGNMENT_LEFT, -1, 12, Color(1, 1, 1, 0.75))
	var note := "Orders run now. Intruders are slowed to half." if turn else "Plan your orders. The world runs at full speed."
	draw_multiline_string(font, Vector2(x, 104), note, HORIZONTAL_ALIGNMENT_LEFT, w, 11, 2, Color(1, 1, 1, 0.6))
	draw_string(font, Vector2(x, 160), "OBJECTIVE", HORIZONTAL_ALIGNMENT_LEFT, -1, 12, COL_GOLD)
	draw_string(font, Vector2(x, 178), "Hold the star 2 turns in a row,", HORIZONTAL_ALIGNMENT_LEFT, int(w), 11, Color(1, 1, 1, 0.65))
	draw_string(font, Vector2(x, 192), "no intruder within 3 cells.", HORIZONTAL_ALIGNMENT_LEFT, int(w), 11, Color(1, 1, 1, 0.65))
	for i in 2:
		draw_circle(Vector2(x + 8 + i * 22, 212), 7, COL_GOLD if i < s["turns_held"] else Color(1, 1, 1, 0.12))
	if s["status"] != "open":
		draw_multiline_string(font, Vector2(x, 260), str(ENDINGS.get(s["status"], s["status"])), HORIZONTAL_ALIGNMENT_LEFT, w, 18, 3, Color("ff7a6a") if s["status"] != "won" else Color("6fe36f"))
		draw_multiline_string(font, Vector2(x, 340), "Another star rises soon.", HORIZONTAL_ALIGNMENT_LEFT, w, 12, 2, Color(1, 1, 1, 0.65))
	draw_string(font, Vector2(x, 400), "SAILING FOR", HORIZONTAL_ALIGNMENT_LEFT, -1, 12, COL_GOLD)
	draw_string(font, Vector2(x, 420), str(PATRONS.get(feed.patron, "")).capitalize() if feed.patron != 5 else "The Merchants", HORIZONTAL_ALIGNMENT_LEFT, int(w), 15, Color.WHITE)
	draw_multiline_string(font, Vector2(x, 440), IconText.mark("A star won is Kleos for them. Their people never block it."), HORIZONTAL_ALIGNMENT_LEFT, w, 11, 3, Color(1, 1, 1, 0.65))
	draw_multiline_string(font, Vector2(x, 494), "Q  Next star: %s" % PATRONS.get(feed.next_patron, ""), HORIZONTAL_ALIGNMENT_LEFT, w, 12, 2, Color(1, 1, 1, 0.85))

func _draw_help(font: Font) -> void:
	var labels := {"move": "1  Move", "attack": "2  Attack", "overwatch": "3  Overwatch"}
	for i in MODES.size():
		var k: String = MODES[i]
		var on: bool = mode == k
		var r := _mode_rect(i)
		draw_rect(r, Color(1, 1, 1, 0.14 if on else 0.05))
		if on:
			draw_rect(r, TEAM, false, 1.5)
		draw_string(font, r.position + Vector2(10, 19), labels[k], HORIZONTAL_ALIGNMENT_LEFT, -1, 13, Color.WHITE if on else Color(1, 1, 1, 0.7))
	var foot := _mode_rect(MODES.size())
	draw_multiline_string(font, foot.position + Vector2(0, 14), "Tab: next unit   Right click: clear orders   Esc: help", HORIZONTAL_ALIGNMENT_LEFT, foot.size.x, 11, 2, Color(1, 1, 1, 0.5))

func _mode_rect(i: int) -> Rect2:
	var x := GRID_POS.x + VIEW * CELL + 14
	return Rect2(Vector2(x, 560.0 + 34.0 * i), Vector2(size.x - x - 12, 28))

## One pip per action point, six at least so an empty row still reads as a row.
func _pips(ap: int) -> int:
	return clampi(ap, 6, 12)
