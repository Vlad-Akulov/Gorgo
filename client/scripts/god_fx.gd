extends Node3D
## What the Gods do, made visible (docs/features/god-omens.md). Every power is an omen first: clouds gather, the ground
## is marked (the inner ring grows out to the rim as time runs out), then it strikes. Shared by the shooter and the
## strategy views; it reads Net.world and Net.event_received by itself.

const OMEN_KIND := 13
const CLOUD_Y := 24.0
const SEGMENTS := 48

## power id -> [name, colour]
const POWERS := {
	1: ["LAME FOOT", Color(0.62, 0.35, 0.95)],
	2: ["BAD HARVEST", Color(0.75, 0.55, 0.2)],
	3: ["MARKET FEVER", Color(0.95, 0.75, 0.2)],
	4: ["EARTHQUAKE", Color(0.95, 0.55, 0.2)],
	5: ["A BEAST IS CALLED", Color(0.9, 0.2, 0.15)],
	6: ["STILLNESS", Color(0.7, 0.75, 0.85)],
	7: ["THE BEASTS ARE ROUSED", Color(0.9, 0.35, 0.2)],
	8: ["THE MINOTAUR WAKES", Color(0.85, 0.15, 0.1)],
	9: ["PLAGUE", Color(0.45, 0.9, 0.25)],
	10: ["THE SHRINES ARE SEALED", Color(0.6, 0.65, 0.75)],
	11: ["THUNDERBOLT", Color(0.3, 0.55, 1.0)],
	15: ["A GIANT DESCENDS", Color(1.0, 0.3, 0.2)],
	16: ["A GIANT DESCENDS", Color(1.0, 0.3, 0.2)],
	19: ["THE EARTH HEAVES", Color(0.8, 0.65, 0.45)],
	20: ["WATERS ARE COMING", Color(0.25, 0.65, 0.95)],
	21: ["THE MOUNTAIN SPLITS", Color(0.95, 0.75, 0.4)],
}

var _ground: Callable  # (x, y) -> terrain height
var _first_person := false
var _omens := {}       # row id -> {root, edge, fill, cloud, light, power, radius, pos, left}
var _marks := {}       # lingering curses: key -> mesh instance
var _bits: Array = []  # short-lived effects: {node, ttl, life, vel, grav, grow, alpha}
var _shake := 0.0
var _screen: ColorRect
var _warn: Label
var _flash_col := Color(1, 1, 1, 0)


func setup(ground: Callable, first_person: bool) -> void:
	_ground = ground
	_first_person = first_person


func _ready() -> void:
	var layer := CanvasLayer.new()
	layer.layer = 2
	add_child(layer)
	_screen = ColorRect.new()
	_screen.set_anchors_and_offsets_preset(Control.PRESET_FULL_RECT)
	_screen.mouse_filter = Control.MOUSE_FILTER_IGNORE
	_screen.color = Color(0, 0, 0, 0)
	layer.add_child(_screen)
	_warn = Label.new()
	_warn.set_anchors_preset(Control.PRESET_TOP_WIDE)
	_warn.offset_top = 130.0
	_warn.horizontal_alignment = HORIZONTAL_ALIGNMENT_CENTER
	_warn.add_theme_font_size_override("font_size", 30)
	_warn.add_theme_constant_override("outline_size", 10)
	_warn.add_theme_color_override("font_outline_color", Color(0, 0, 0))
	_warn.mouse_filter = Control.MOUSE_FILTER_IGNORE
	layer.add_child(_warn)
	Net.event_received.connect(_on_event)


func _y(x: float, z: float) -> float:
	return float(_ground.call(x, z)) if _ground.is_valid() else 0.0


func _mat(color: Color, glow := 0.0, see_through := false) -> StandardMaterial3D:
	var m := StandardMaterial3D.new()
	m.shading_mode = BaseMaterial3D.SHADING_MODE_UNSHADED
	m.albedo_color = color
	m.cull_mode = BaseMaterial3D.CULL_DISABLED
	if color.a < 1.0 or see_through:
		m.transparency = BaseMaterial3D.TRANSPARENCY_ALPHA
	if glow > 0.0:
		m.emission_enabled = true
		m.emission = color
		m.emission_energy_multiplier = glow
	return m


func _part(mesh: Mesh, color: Color, pos: Vector3, glow := 0.0, parent: Node3D = null, see_through := false) -> MeshInstance3D:
	var mi := MeshInstance3D.new()
	mi.mesh = mesh
	mi.material_override = _mat(color, glow, see_through)
	mi.cast_shadow = GeometryInstance3D.SHADOW_CASTING_SETTING_OFF
	mi.position = pos
	(parent if parent != null else self).add_child(mi)
	return mi


## A flat band between radii r0 and r1 that lies on the terrain (the mesh is in world coordinates).
func _band(mesh: ArrayMesh, at: Vector2, r0: float, r1: float, lift: float) -> void:
	var verts := PackedVector3Array()
	for i in SEGMENTS + 1:
		var dir := Vector2.from_angle(TAU * i / SEGMENTS)
		for r in [r0, r1]:
			var p: Vector2 = at + dir * r
			verts.append(Vector3(p.x, _y(p.x, p.y) + lift, p.y))
	var arrays := []
	arrays.resize(Mesh.ARRAY_MAX)
	arrays[Mesh.ARRAY_VERTEX] = verts
	mesh.clear_surfaces()
	mesh.add_surface_from_arrays(Mesh.PRIMITIVE_TRIANGLE_STRIP, arrays)


func _sphere(radius: float, segments := 10) -> SphereMesh:
	var s := SphereMesh.new()
	s.radius = radius
	s.height = radius * 2.0
	s.radial_segments = segments
	s.rings = segments / 2
	return s


func _cloud(at: Vector2, spread: float, color: Color) -> Node3D:
	var root := Node3D.new()
	root.position = Vector3(at.x, _y(at.x, at.y) + CLOUD_Y, at.y)
	add_child(root)
	var rng := RandomNumberGenerator.new()
	rng.seed = int(at.x * 31.0 + at.y * 17.0) + 1
	for i in 16:
		var off := Vector3(rng.randf_range(-1, 1), rng.randf_range(-0.15, 0.15), rng.randf_range(-1, 1)) * spread
		var shade := color.darkened(rng.randf_range(0.65, 0.85))
		shade.a = 0.8 if _first_person else 0.22  # the strategy camera has to see through it
		var puff := _part(_sphere(spread * rng.randf_range(0.35, 0.6)), shade, off, 0.0, root)
		puff.scale.y = 0.45
	return root


func _new_omen(power: int, radius: float, at: Vector2) -> Dictionary:
	var color: Color = POWERS.get(power, ["", Color.WHITE])[1]
	var o := {"power": power, "radius": radius, "pos": at, "left": 1.0, "shown": 1.0}
	o["cloud"] = _cloud(at, clampf(radius, 9.0, 18.0), color)
	var light := OmniLight3D.new()
	light.light_color = color
	light.omni_range = 45.0
	light.light_energy = 0.0
	(o["cloud"] as Node3D).add_child(light)
	o["light"] = light
	if radius > 0.0:
		o["edge"] = _part(ArrayMesh.new(), Color(color, 0.95), Vector3.ZERO, 2.0)
		o["fill"] = _part(ArrayMesh.new(), Color(color, 0.45), Vector3.ZERO, 0.8)
		var curtain := CylinderMesh.new()  # a wall of light on the rim, readable from far off and from inside
		curtain.top_radius = radius
		curtain.bottom_radius = radius
		curtain.height = 1.0
		curtain.cap_top = false
		curtain.cap_bottom = false
		curtain.radial_segments = SEGMENTS
		o["curtain"] = _part(curtain, Color(color, 0.24), Vector3.ZERO, 1.0)
		var beam := CylinderMesh.new()  # a thread of light from the cloud to the middle of the mark
		beam.top_radius = 0.22
		beam.bottom_radius = 0.22
		beam.height = CLOUD_Y
		o["beam"] = _part(beam, Color(color.lightened(0.5), 0.8), Vector3.ZERO, 3.0)
	return o


func _drop_omen(o: Dictionary) -> void:
	for k in ["cloud", "edge", "fill", "curtain", "beam"]:
		if o.has(k):
			(o[k] as Node).queue_free()


func _viewer() -> Vector3:
	var cam := get_viewport().get_camera_3d()
	return cam.global_position if cam != null else Vector3.ZERO


func _process(dt: float) -> void:
	var w: Dictionary = Net.world
	var seen := {}
	for row in w.get("objectives", []):
		if int(row[1]) != OMEN_KIND:
			continue
		var id := int(row[0])
		var at := Vector2(float(row[2]), float(row[3]))
		if not _omens.has(id):
			_omens[id] = _new_omen(int(row[5]), float(row[6]), at)
		var o: Dictionary = _omens[id]
		o["pos"] = at
		o["left"] = float(row[4]) / 100.0
		seen[id] = true
	for id in _omens.keys():
		if not seen.has(id):
			_drop_omen(_omens[id])
			_omens.erase(id)
	var t := Time.get_ticks_msec() / 1000.0
	var dark := 0.0
	var warn := ""
	var warn_col := Color.WHITE
	var view := _viewer()
	for id in _omens:
		var o: Dictionary = _omens[id]
		o["shown"] = move_toward(float(o["shown"]), float(o["left"]), dt * 0.8)
		var done := 1.0 - float(o["shown"])
		var at: Vector2 = o["pos"]
		var r: float = o["radius"]
		var cloud := o["cloud"] as Node3D
		cloud.position = Vector3(at.x, _y(at.x, at.y) + CLOUD_Y, at.y)
		cloud.scale = Vector3.ONE * (0.25 + 0.75 * ease(done, 0.5))
		cloud.rotation.y += dt * (0.4 + done * 2.0)
		(o["light"] as OmniLight3D).light_energy = done * 6.0 * (1.0 if sin(t * 37.0) + sin(t * 23.0) > 0.7 else 0.15)
		if r > 0.0:
			var pulse := 0.5 + 0.5 * sin(t * (6.0 + done * 18.0))
			_band((o["edge"] as MeshInstance3D).mesh, at, r - 0.35 - 0.3 * pulse, r, 0.3)
			_band((o["fill"] as MeshInstance3D).mesh, at, 0.0, maxf(r * done, 0.1), 0.22)
			var beam := o["beam"] as MeshInstance3D
			beam.position = Vector3(at.x, _y(at.x, at.y) + CLOUD_Y * 0.5, at.y)
			beam.scale = Vector3(0.3 + done * pulse * 2.5, 1.0, 0.3 + done * pulse * 2.5)
			var wall := o["curtain"] as MeshInstance3D
			var high := 2.0 + 9.0 * done
			wall.scale = Vector3(1.0, high, 1.0)
			wall.position = Vector3(at.x, _y(at.x, at.y) + high * 0.5, at.y)
		var near := Vector2(view.x, view.z).distance_to(at)
		if _first_person:
			if o.has("curtain"):  # from inside it must not wash out the way out: thin the wall right down
				((o["curtain"] as MeshInstance3D).material_override as StandardMaterial3D).albedo_color.a = 0.08 if near < r else 0.24
			if o.has("beam"):  # standing right under the aim point the beam would fill the whole screen
				(o["beam"] as Node3D).visible = near > 1.5
			dark = maxf(dark, done * 0.35 * clampf(1.5 - near / 60.0, 0.0, 1.0))
			if r > 0.0 and near <= r + 2.0 and int(o["power"]) in [4, 11, 15, 16, 19, 20]:
				warn = "%s ABOVE YOU: GET OUT OF THE CIRCLE" % POWERS[int(o["power"])][0]
				warn_col = Color(1.0, 0.85, 0.35) if pulse_on(t) else Color(1.0, 0.35, 0.25)
			elif warn == "" and r == 0.0:
				warn = "%s..." % POWERS.get(int(o["power"]), ["THE GODS STIR"])[0]
				warn_col = POWERS.get(int(o["power"]), ["", Color.WHITE])[1]
	_warn.text = warn
	_warn.add_theme_color_override("font_color", warn_col)
	_flash_col.a = maxf(0.0, _flash_col.a - dt * 2.2)
	_screen.color = _flash_col if _flash_col.a > dark else Color(0.02, 0.02, 0.07, dark)
	_update_marks(w, t)
	_update_bits(dt)
	var cam := get_viewport().get_camera_3d()
	if cam != null:
		_shake = maxf(0.0, _shake - dt * 1.4)
		var k := _shake * _shake * (0.35 if _first_person else 1.2)
		cam.h_offset = randf_range(-k, k)
		cam.v_offset = randf_range(-k, k)


static func pulse_on(t: float) -> bool:
	return fmod(t, 0.3) < 0.15


# ---- curses that are still running --------------------------------------------------------------------------------

func _mark(key: String, at: Vector2, radius: float, color: Color, seen: Dictionary) -> void:
	if not _marks.has(key):
		_marks[key] = _part(ArrayMesh.new(), Color(color, 0.6), Vector3.ZERO, 1.0)
	_band((_marks[key] as MeshInstance3D).mesh, at, radius * 0.8, radius, 0.18)
	seen[key] = true


func _update_marks(w: Dictionary, t: float) -> void:
	var seen := {}
	var curses: Dictionary = w.get("curses", {})
	var beat := 1.0 + 0.12 * sin(t * 4.0)
	if float(curses.get("lame", 0.0)) > 0.0:
		for h in w.get("heroes", []):
			_mark("lame%d" % int(h[0]), Vector2(float(h[1]), float(h[2])), 1.3 * beat, POWERS[1][1], seen)
	if float(curses.get("market", 0.0)) > 0.0 and w.has("shop"):
		_mark("market", Vector2(float(w["shop"]["x"]), float(w["shop"]["y"])), 7.0 * beat, POWERS[3][1], seen)
	var still := float(curses.get("stillness", 0.0)) > 0.0
	var blight := float(curses.get("harvest", 0.0)) > 0.0
	if still or blight:
		for b in w.get("buildings", []):
			if int(b[5]) != Net.FACTION_THEBES:
				continue
			var at := Vector2(float(b[1]), float(b[2]))
			if still and int(b[4]) == 2:  # tooth fields
				_mark("still%d" % int(b[0]), at, 4.0, POWERS[6][1], seen)
			if blight:
				_mark("harvest%d" % int(b[0]), at, 3.2 * beat, POWERS[2][1], seen)
	for k in _marks.keys():
		if not seen.has(k):
			(_marks[k] as Node).queue_free()
			_marks.erase(k)


# ---- the strike ---------------------------------------------------------------------------------------------------

func _bit(node: Node3D, life: float, vel := Vector3.ZERO, grav := 0.0, grow := 0.0) -> void:
	var alpha := 1.0
	if node is MeshInstance3D:
		var m := (node as MeshInstance3D).material_override as StandardMaterial3D
		m.transparency = BaseMaterial3D.TRANSPARENCY_ALPHA
		alpha = m.albedo_color.a
	_bits.append({"node": node, "ttl": life, "life": life, "vel": vel, "grav": grav, "grow": grow, "alpha": alpha})


func _update_bits(dt: float) -> void:
	for i in range(_bits.size() - 1, -1, -1):
		var b: Dictionary = _bits[i]
		var node := b["node"] as Node3D
		b["ttl"] = float(b["ttl"]) - dt
		if float(b["ttl"]) <= 0.0:
			node.queue_free()
			_bits.remove_at(i)
			continue
		var vel: Vector3 = b["vel"]
		vel.y -= float(b["grav"]) * dt
		b["vel"] = vel
		node.position += vel * dt
		if float(b["grow"]) != 0.0:
			node.scale += Vector3.ONE * float(b["grow"]) * dt
		var left := float(b["ttl"]) / float(b["life"])
		if node is MeshInstance3D:
			((node as MeshInstance3D).material_override as StandardMaterial3D).albedo_color.a = float(b["alpha"]) * minf(1.0, left * 1.5)
		elif node is OmniLight3D:
			(node as OmniLight3D).light_energy = 14.0 * left * left


func _segment(a: Vector3, b: Vector3, width: float, color: Color, life: float) -> void:
	var box := BoxMesh.new()
	box.size = Vector3(width, width, a.distance_to(b) + width * 0.5)
	var mi := _part(box, color, (a + b) * 0.5, 4.0)
	var dir := (b - a).normalized()
	mi.look_at_from_position(mi.position, b, Vector3.RIGHT if absf(dir.y) > 0.99 else Vector3.UP)
	_bit(mi, life)


func _bolt(at: Vector2, height: float, thick: float, life: float) -> void:
	var ground := Vector3(at.x, _y(at.x, at.y), at.y)
	var prev := ground + Vector3(randf_range(-9, 9), height, randf_range(-9, 9))
	var top := prev
	var steps := 11
	for i in range(1, steps + 1):
		var f := float(i) / steps
		var next := top.lerp(ground, f)
		if i < steps:
			next += Vector3(randf_range(-3, 3), randf_range(-1, 1), randf_range(-3, 3))
		_segment(prev, next, thick, Color(0.97, 0.98, 1.0), life)
		_segment(prev, next, thick * 3.5, Color(0.45, 0.65, 1.0, 0.3), life * 1.4)
		if i % 3 == 0 and i < steps:
			var tip := next + Vector3(randf_range(-7, 7), randf_range(-8, -3), randf_range(-7, 7))
			_segment(next, tip, thick * 0.4, Color(0.8, 0.9, 1.0), life * 0.7)
		prev = next


func _shock(at: Vector2, radius: float, color: Color, life: float) -> void:
	var ring := TorusMesh.new()
	ring.inner_radius = 0.9
	ring.outer_radius = 1.0
	var mi := _part(ring, color, Vector3(at.x, _y(at.x, at.y) + 0.5, at.y), 1.5)
	mi.scale = Vector3(1, 1, 1)
	_bit(mi, life, Vector3.ZERO, 0.0, radius / life)


func _scatter(at: Vector2, radius: float, count: int, color: Color, size: float, up: float, grav: float, life: float) -> void:
	for i in count:
		var p := at + Vector2.from_angle(randf() * TAU) * sqrt(randf()) * radius
		var mi := _part(_sphere(size * randf_range(0.5, 1.3), 6), color, Vector3(p.x, _y(p.x, p.y) + 0.3, p.y))
		_bit(mi, life * randf_range(0.6, 1.0), Vector3(randf_range(-2, 2), up * randf_range(0.4, 1.2), randf_range(-2, 2)), grav)


func _light(at: Vector2, color: Color, life: float) -> void:
	var l := OmniLight3D.new()
	l.light_color = color
	l.omni_range = 60.0
	l.position = Vector3(at.x, _y(at.x, at.y) + 6.0, at.y)
	add_child(l)
	_bit(l, life)


func _scorch(at: Vector2, radius: float, color: Color, life: float) -> void:
	var mesh := ArrayMesh.new()
	_band(mesh, at, 0.0, radius, 0.14)
	_bit(_part(mesh, color, Vector3.ZERO), life)


func _jolt(at: Vector2, strength: float, reach: float) -> float:
	var view := _viewer()
	var near := clampf(1.0 - Vector2(view.x, view.z).distance_to(at) / reach, 0.0, 1.0)
	_shake = maxf(_shake, strength * near)
	return near


func _thunder(at: Vector2, radius: float) -> void:
	_bolt(at, 70.0, 1.0, 0.8)
	for i in 4:  # forks that hit around the rim
		_bolt(at + Vector2.from_angle(TAU * (i + randf()) / 4.0) * radius * 0.7, 50.0, 0.4, 0.55)
	var flash := _part(_sphere(1.0, 16), Color(0.85, 0.92, 1.0, 0.75), Vector3(at.x, _y(at.x, at.y), at.y), 3.0)
	_bit(flash, 0.4, Vector3.ZERO, 0.0, radius / 0.4)
	_light(at, Color(0.75, 0.85, 1.0), 0.8)
	_shock(at, radius * 1.3, Color(0.85, 0.92, 1.0, 0.9), 0.6)
	_scorch(at, radius, Color(0.03, 0.025, 0.02, 0.75), 9.0)
	_scatter(at, radius * 0.7, 36, Color(0.9, 0.93, 1.0), 0.18, 11.0, 18.0, 1.3)
	_scatter(at, radius * 0.7, 22, Color(0.3, 0.29, 0.29, 0.3), 0.7, 2.5, -0.5, 3.5)  # smoke
	var near := _jolt(at, 1.0, 90.0)
	_flash_col = Color(0.92, 0.95, 1.0, 0.7 * near)


func _quake(at: Vector2, radius: float) -> void:
	for i in 3:
		_shock(at, radius, Color(0.8, 0.6, 0.35, 0.9), 0.5 + 0.3 * i)
	for i in 11:  # cracks running out from the centre
		var dir := Vector2.from_angle(TAU * i / 11.0 + randf_range(-0.2, 0.2))
		var prev := at
		for s in range(1, 6):
			var next := at + dir * radius * s / 5.0 + dir.orthogonal() * randf_range(-1.2, 1.2)
			_segment(Vector3(prev.x, _y(prev.x, prev.y) + 0.2, prev.y), Vector3(next.x, _y(next.x, next.y) + 0.2, next.y), 0.45 - s * 0.05, Color(0.07, 0.04, 0.02), 7.0)
			prev = next
	_scatter(at, radius, 50, Color(0.42, 0.34, 0.25), 0.45, 9.0, 20.0, 1.4)
	_scatter(at, radius, 30, Color(0.65, 0.55, 0.42, 0.45), 1.6, 1.8, -0.2, 2.8)  # dust
	_jolt(at, 1.3, 80.0)


func _stomp(at: Vector2, radius: float) -> void:
	_shock(at, radius, Color(0.85, 0.6, 0.4, 0.85), 0.45)
	_scatter(at, radius, 12, Color(0.6, 0.5, 0.38, 0.5), 0.9, 3.0, 2.0, 1.2)
	_jolt(at, 0.6, 50.0)


func _descend(at: Vector2, radius: float, color: Color) -> void:
	var r := maxf(radius, 1.5)
	if radius > 0.0:
		var column := CylinderMesh.new()
		column.top_radius = minf(r, 6.0) * 0.25
		column.bottom_radius = minf(r, 6.0) * 0.5
		column.height = CLOUD_Y
		_bit(_part(column, Color(color, 0.4), Vector3(at.x, _y(at.x, at.y) + CLOUD_Y * 0.5, at.y), 2.0), 1.1)
		_shock(at, r, Color(color, 0.85), 0.8)
		_scatter(at, r, 45, color, 0.22, 4.0, -1.0, 2.2)
		_light(at, color, 0.9)
	var view := _viewer()
	if radius <= 0.0 or Vector2(view.x, view.z).distance_to(at) <= r:
		_flash_col = Color(color, 0.3)


func _on_event(ev: Dictionary) -> void:
	if str(ev.get("type", "")) != "god_power":
		return
	var power := int(ev.get("a", 0))
	var value := int(ev.get("value", 0))
	var at := Vector2(float(ev.get("x", 0)), float(ev.get("y", 0)))
	if power == 12:
		if value == 1:  # a Daimon comes down
			_descend(at, 2.5, Color(1.0, 0.85, 0.35))
		return
	if value != 2 or not POWERS.has(power):
		return  # the cast itself is shown by the omen row
	var radius := {4: 14.0, 5: 4.0, 11: 8.0, 15: 4.5, 16: 4.5}.get(power, 0.0) as float
	for o in _omens.values():
		if int(o["power"]) == power:
			radius = o["radius"]
	match power:
		11: _thunder(at, radius)
		4: _quake(at, radius)
		15, 16: _stomp(at, radius)
		19, 21: _quake(at, maxf(radius, 6.0))
		_:
			if radius <= 0.0 and power in [1, 2, 3, 6, 9]:
				radius = 6.0
			_descend(at, radius, POWERS[power][1])
