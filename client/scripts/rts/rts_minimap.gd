extends Control
const Relic := preload("res://scripts/relic.gd")
# Minimap for the Theban view: terrain picture, dots for what we can see, and
# the camera's footprint. Click or drag to move the camera; right click to send the selected units there.

var view            # the RtsView node
var map_size := Vector2(256, 256)
var terrain_tex: Texture2D

# Fog of war. `_fog_px` is one pixel per FOG_CELL_M of map; `_explored` remembers every cell we have
# ever seen (persists for the match), `_visible` is what our units see right now. The overlay
# image (alpha only) is rebuilt at ~10 Hz and drawn over the terrain: clear where visible,
# dim where explored, dark where never seen.
const FOG_CELL_M := 4.0
const FOG_HZ := 10.0
const VISION_M := 45.0
const ALPHA_VISIBLE := 0.0
const ALPHA_EXPLORED := 0.5
const ALPHA_UNSEEN := 0.88
var _fog_w := 0
var _fog_h := 0
var _explored := PackedByteArray()
var _visible := PackedByteArray()
var _fog_img: Image
var _fog_tex: ImageTexture
var _fog_clock := 0.0
var _fog_dirty := true

func _init() -> void:
	custom_minimum_size = Vector2(200, 200)
	size = Vector2(200, 200)
	mouse_filter = Control.MOUSE_FILTER_STOP

func reset_fog() -> void:
	# Call when the map (or match) changes: forget what was explored.
	_fog_w = maxi(1, int(ceil(map_size.x / FOG_CELL_M)))
	_fog_h = maxi(1, int(ceil(map_size.y / FOG_CELL_M)))
	_explored = PackedByteArray()
	_explored.resize(_fog_w * _fog_h)
	_visible = PackedByteArray()
	_visible.resize(_fog_w * _fog_h)
	_fog_img = Image.create(_fog_w, _fog_h, false, Image.FORMAT_LA8)
	_fog_tex = ImageTexture.create_from_image(_fog_img)
	_fog_dirty = true

func _update_fog(circles: PackedVector4Array) -> void:
	if _fog_img == null or _fog_w * _fog_h != _explored.size():
		reset_fog()
	# The Gods, the Merchants and spectators see the whole map on screen, so the minimap hides nothing from them.
	if view.side_panel != null:
		_visible.fill(1)
		_explored.fill(1)
	else:
		_visible.fill(0)
	for c in circles:
		var r := c.z / FOG_CELL_M
		var cx := c.x / FOG_CELL_M
		var cy := c.y / FOG_CELL_M
		var x0 := maxi(0, int(floor(cx - r)))
		var x1 := mini(_fog_w - 1, int(ceil(cx + r)))
		var y0 := maxi(0, int(floor(cy - r)))
		var y1 := mini(_fog_h - 1, int(ceil(cy + r)))
		var r2 := r * r
		for y in range(y0, y1 + 1):
			var dy := (y + 0.5) - cy
			var row := y * _fog_w
			for x in range(x0, x1 + 1):
				var dx := (x + 0.5) - cx
				if dx * dx + dy * dy <= r2:
					_visible[row + x] = 1
					_explored[row + x] = 1
	for i in _visible.size():
		var a := ALPHA_UNSEEN
		if _visible[i] == 1:
			a = ALPHA_VISIBLE
		elif _explored[i] == 1:
			a = ALPHA_EXPLORED
		_fog_img.set_pixel(i % _fog_w, i / _fog_w, Color(0.03, 0.03, 0.06, a))
	_fog_tex.update(_fog_img)
	_fog_dirty = false

func is_visible_now(world: Vector2) -> bool:
	if _visible.is_empty():
		return true
	var x := clampi(int(world.x / FOG_CELL_M), 0, _fog_w - 1)
	var y := clampi(int(world.y / FOG_CELL_M), 0, _fog_h - 1)
	return _visible[y * _fog_w + x] == 1

func is_explored(world: Vector2) -> bool:
	if _explored.is_empty():
		return true
	var x := clampi(int(world.x / FOG_CELL_M), 0, _fog_w - 1)
	var y := clampi(int(world.y / FOG_CELL_M), 0, _fog_h - 1)
	return _explored[y * _fog_w + x] == 1

func _to_px(world: Vector2) -> Vector2:
	return Vector2(world.x / map_size.x, world.y / map_size.y) * size

func _to_world(px: Vector2) -> Vector2:
	return Vector2(px.x / size.x, px.y / size.y) * map_size

const PICK_PX := 7.0  # how near a mine or a post an order on the map means it

func _gui_input(ev: InputEvent) -> void:
	var click: bool = ev is InputEventMouseButton and ev.pressed
	if view and click and not view.selected.is_empty() and (ev.button_index == MOUSE_BUTTON_RIGHT or (ev.button_index == MOUSE_BUTTON_LEFT and (view.attack_armed or view.defend_armed))):
		var type: String = "attack_move" if view.attack_armed and ev.button_index == MOUSE_BUTTON_LEFT else "move"
		if view.defend_armed and ev.button_index == MOUSE_BUTTON_LEFT:
			view.defend(_to_world(ev.position))
		else:
			view.issue_on_map(_to_world(ev.position), PICK_PX * map_size.x / size.x, type, ev.shift_pressed)
		view.attack_armed = false
		view.defend_armed = false
		accept_event()
		return
	var press: bool = ev is InputEventMouseButton and ev.pressed and ev.button_index == MOUSE_BUTTON_LEFT
	var drag: bool = ev is InputEventMouseMotion and (ev.button_mask & MOUSE_BUTTON_MASK_LEFT) != 0
	if (press or drag) and view:
		view.focus_on(_to_world(ev.position))
		accept_event()

## Hovering the Palladium's mark says who has it.
func _get_tooltip(at_position: Vector2) -> String:
	if view:
		for r in view.minimap_relic():
			if at_position.distance_to(_to_px(r[0])) <= 10.0:
				return Relic.line(r[2], r[1], Net.me_faction)
	return ""

func _process(dt: float) -> void:
	_fog_clock += dt
	if view and _fog_clock >= 1.0 / FOG_HZ:
		_fog_clock = 0.0
		_update_fog(view.vision_circles())
	queue_redraw()

func _draw() -> void:
	draw_rect(Rect2(Vector2.ZERO, size), Color(0.05, 0.05, 0.07))
	if terrain_tex:
		draw_texture_rect(terrain_tex, Rect2(Vector2.ZERO, size), false)
	if view == null:
		return
	if _fog_tex:
		draw_texture_rect(_fog_tex, Rect2(Vector2.ZERO, size), false)
	for n in view.minimap_nodes():
		if is_explored(n):
			draw_circle(_to_px(n), 2.5, Color(0.95, 0.8, 0.2))
	for f in view.minimap_fires():  # all lit: go and put one out (or keep them)
		var at := _to_px(f)
		var beat := fmod(Time.get_ticks_msec() / 800.0, 1.0)
		draw_colored_polygon(PackedVector2Array([at + Vector2(0, -8), at + Vector2(5, 1), at + Vector2(0, 6), at + Vector2(-5, 1)]), Color(1.0, 0.45, 0.05))
		draw_circle(at + Vector2(0, 1), 2.2, Color(1.0, 0.95, 0.5))
		draw_arc(at, 7.0 + 8.0 * beat, 0.0, TAU, 24, Color(1.0, 0.5, 0.1, 1.0 - beat), 2.0)
	for o in view.minimap_ore():  # raw adamantium waiting: a blue diamond that beats, fog or not once the mine is known
		if not is_explored(o):
			continue
		var at := _to_px(o)
		var beat := fmod(Time.get_ticks_msec() / 1000.0, 1.0)
		var gem := PackedVector2Array([at + Vector2(0, -6), at + Vector2(5, 0), at + Vector2(0, 6), at + Vector2(-5, 0)])
		draw_colored_polygon(gem, Color(0.3, 0.65, 1.0))
		gem.append(gem[0])
		draw_polyline(gem, Color.WHITE, 1.2)
		draw_arc(at, 6.0 + 5.0 * beat, 0.0, TAU, 20, Color(0.45, 0.75, 1.0, 1.0 - beat), 1.5)
	for f in view.minimap_fields():
		draw_rect(Rect2(_to_px(f) - Vector2(3, 3), Vector2(6, 6)), Color(0.75, 0.45, 1.0))
	for u in view.minimap_units(true):
		draw_circle(_to_px(u), 1.8, Color(0.7, 0.95, 0.5))
	for u in view.minimap_others():  # for those who watch: everyone else's people and buildings, in their city's colour
		if u[2]:
			draw_rect(Rect2(_to_px(u[0]) - Vector2(3, 3), Vector2(6, 6)), u[1])
		else:
			draw_circle(_to_px(u[0]), 1.8, u[1])
	for t in view.minimap_traders():  # traders and caravans: amber diamonds
		var tp := _to_px(t)
		draw_colored_polygon(PackedVector2Array([tp + Vector2(0, -3.5), tp + Vector2(3.5, 0), tp + Vector2(0, 3.5), tp + Vector2(-3.5, 0)]), Color(1.0, 0.7, 0.2))
	for gpos in view.minimap_gates():  # the Labyrinth gates: a red door always on the map
		draw_rect(Rect2(_to_px(gpos) - Vector2(4, 4), Vector2(8, 8)), Color(0.9, 0.2, 0.15))
		draw_rect(Rect2(_to_px(gpos) - Vector2(4, 4), Vector2(8, 8)), Color(1, 0.9, 0.8), false, 1.0)
	var home: Array = view.minimap_way_home()  # the one way up from the Labyrinth: a wreath, lit while prizes are on the way
	if not home.is_empty():
		WayHome.draw_icon(self, _to_px(home[0]), 7.0, home[1])
	for c in view.minimap_camp():  # the Spartan's camp, fog or not: a red tent with his lambda
		var at := _to_px(c)
		var tent := PackedVector2Array([at + Vector2(0, -9), at + Vector2(8, 6), at + Vector2(-8, 6)])
		draw_colored_polygon(tent, Color(0.75, 0.1, 0.13))
		tent.append(tent[0])
		draw_polyline(tent, Color.WHITE, 1.4)
		draw_polyline(PackedVector2Array([at + Vector2(-3, 4), at + Vector2(0, -3), at + Vector2(3, 4)]), Color.WHITE, 1.6)
	for s in view.minimap_stars():  # the Argo's star, fog or not
		var p := _to_px(s)
		draw_line(p + Vector2(-5, 0), p + Vector2(5, 0), Color(1.0, 0.85, 0.3), 2.0)
		draw_line(p + Vector2(0, -5), p + Vector2(0, 5), Color(1.0, 0.85, 0.3), 2.0)
	for u in view.minimap_carriers():  # adamantium on the road, ours or anyone's we can see
		var at := _to_px(u)
		draw_arc(at, 5.0, 0.0, TAU, 16, Color(0.35, 0.7, 1.0), 2.0)
	var cell := _to_px(Vector2(8, 8)) - _to_px(Vector2.ZERO)  # one map tile
	for f in view.minimap_flood():  # where the rivers are about to run, fog or not
		draw_rect(Rect2(_to_px(f) - cell * 0.5, cell), Color(0.25, 0.6, 1.0, 0.45 + 0.35 * sin(Time.get_ticks_msec() / 150.0)))
	for blaze in view.minimap_blaze():
		draw_rect(Rect2(_to_px(blaze) - Vector2.ONE * 2.0, Vector2.ONE * 4.0), Color(1.0, 0.5, 0.05))
	for site in view.minimap_works():  # a great work under way: our own is a white square that beats
		var side := 7.0 + 3.0 * fmod(Time.get_ticks_msec() / 900.0, 1.0) if site[1] else 6.0
		var shade := Color.WHITE if site[1] else Color(0.6, 0.6, 0.6, 0.7)
		draw_rect(Rect2(_to_px(site[0]) - Vector2.ONE * side * 0.5, Vector2.ONE * side), shade, false, 2.0 if site[1] else 1.0)
	for ev in view.minimap_events():  # a world event: a pulsing star in its colour, as in its banner
		var at := _to_px(ev[0])
		var beat := fmod(Time.get_ticks_msec() / 1200.0, 1.0)
		var star := PackedVector2Array()
		for i in 8:
			star.append(at + Vector2.from_angle(TAU * i / 8.0 - PI / 2.0) * (7.0 if i % 2 == 0 else 2.8))
		draw_colored_polygon(star, WorldEventsHud.COLORS.get(ev[1], Color.WHITE))
		star.append(star[0])
		draw_polyline(star, Color(0.05, 0.05, 0.08), 1.2)
		draw_arc(at, 7.0 + 4.0 * beat, 0.0, TAU, 20, Color(WorldEventsHud.COLORS.get(ev[1], Color.WHITE), 1.0 - beat), 1.5)
	for drop in view.minimap_relic_drop():  # where our soldier has to take the Palladium: a beating ring
		var at := _to_px(drop)
		var beat := fmod(Time.get_ticks_msec() / 900.0, 1.0)
		draw_circle(at, 2.5, Relic.DROP_COLOR)
		draw_arc(at, 6.0, 0.0, TAU, 20, Relic.DROP_COLOR, 2.0)
		draw_arc(at, 6.0 + 7.0 * beat, 0.0, TAU, 24, Color(Relic.DROP_COLOR, 1.0 - beat), 1.5)
	for r in view.minimap_relic():  # the Palladium: a little statue's plinth and orb, ringed in its holder's colour
		var at := _to_px(r[0])
		var ring: Color = UiKit.PALETTES[r[1]].border if UiKit.PALETTES.has(r[1]) and r[1] != 0 else Color(0.75, 0.95, 1.0)
		draw_circle(at, 8.0, Color(0.05, 0.05, 0.08, 0.85))
		draw_arc(at, 8.0, 0.0, TAU, 24, ring, 2.5)
		draw_rect(Rect2(at + Vector2(-2, -1), Vector2(4, 6)), Color(0.95, 0.8, 0.3))
		draw_circle(at + Vector2(0, -3), 2.8, Color(0.4, 0.9, 1.0))
		if r[3] > 0:  # someone is taking it
			var beat := fmod(Time.get_ticks_msec() / 600.0, 1.0)
			draw_arc(at, 9.0 + 9.0 * beat, 0.0, TAU, 24, Color(1.0, 0.2, 0.1, 1.0 - beat), 2.5)
	for e in view.minimap_enemies():
		if not is_visible_now(e):
			continue  # last-known positions are not shown: the enemy is only on the map while we see it
		draw_circle(_to_px(e), 3.0, Color(1.0, 0.25, 0.2))
	if view.sighting_hidden:  # where the hero was last spotted
		var at := _to_px(view.sighting)
		draw_arc(at, 4.5, 0.0, TAU, 14, Color(1.0, 0.3, 0.22), 1.5)
		draw_string(get_theme_default_font(), at + Vector2(-3, 4), "?", HORIZONTAL_ALIGNMENT_LEFT, -1, 11, Color(1.0, 0.75, 0.65))
	var since: int = Time.get_ticks_msec() - view.raid_ms
	if since < 6000:  # where we are being hit
		draw_arc(_to_px(view.raid_at), 5.0 + 6.0 * fmod(since / 700.0, 1.0), 0.0, TAU, 20, Color(1.0, 0.2, 0.15), 2.0)
	var poly: PackedVector2Array = view.camera_footprint()
	if poly.size() == 4:
		var px := PackedVector2Array()
		for p in poly:
			px.append(_to_px(p))
		px.append(px[0])
		draw_polyline(px, Color(1, 1, 1, 0.9), 1.5)
	draw_rect(Rect2(Vector2.ZERO, size), UiKit.accent(), false, 2.0)
