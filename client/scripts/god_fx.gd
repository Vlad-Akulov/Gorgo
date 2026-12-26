extends Node3D
## What the Gods do, made visible (docs/features/god-omens.md). Every power is an omen first: clouds gather, the ground
## is marked (the inner ring grows out to the rim as time runs out), then it strikes. Shared by the shooter and the
## strategy views; it reads Net.world and Net.event_received by itself.

const OMEN_KIND := 13
const CLOUD_Y := 24.0
const SEGMENTS := 48
const WORKING := [2, 5, 6, 7, 8]  # buildings Stillness holds: tooth field, barracks, pit, farm, workshop
const SHIP_KIND := 21  # a merchant ship out on the water
const LODE_KIND := 19  # ore laid bare by a cleaved pass

## power id -> [name, colour]
const POWERS := {
	1: ["HEPHAESTUS' LAME FOOT", Color(0.62, 0.35, 0.95)],
	2: ["DEMETER'S BAD HARVEST", Color(0.75, 0.55, 0.2)],
	3: ["HERMES' MARKET FEVER", Color(0.95, 0.75, 0.2)],
	4: ["POSEIDON'S EARTHQUAKE", Color(0.95, 0.55, 0.2)],
	5: ["ARTEMIS CALLS A BEAST", Color(0.9, 0.2, 0.15)],
	6: ["THE STILLNESS OF HYPNOS", Color(0.7, 0.75, 0.85)],
	7: ["PAN ROUSES THE BEASTS", Color(0.9, 0.35, 0.2)],
	8: ["POSEIDON'S BULL WAKES", Color(0.85, 0.15, 0.1)],
	10: ["THE PLYNTERIA CLOSES THE SHRINES", Color(0.6, 0.65, 0.75)],
	11: ["ZEUS' THUNDERBOLT", Color(0.3, 0.55, 1.0)],
	15: ["GAIA LOOSES TYPHON", Color(1.0, 0.3, 0.2)],
	16: ["GAIA LOOSES TYPHON", Color(1.0, 0.3, 0.2)],
	19: ["GAIA HEAVES THE EARTH", Color(0.8, 0.65, 0.45)],
	20: ["ACHELOUS LOOSES A RIVER", Color(0.25, 0.65, 0.95)],
	21: ["POSEIDON SPLITS THE MOUNTAIN", Color(0.95, 0.75, 0.4)],
	22: ["HECATE TURNS THE LABYRINTH", Color(0.75, 0.6, 0.9)],
	23: ["HADES OPENS THE GROUND", Color(0.55, 0.3, 0.75)],
}

var _ground: Callable  # (x, y) -> terrain height
var _first_person := false
const SiteProps := preload("res://scripts/site_props.gd")
var _sites := {}       # row id -> what marks a world event's place to hold
var _omens := {}       # row id -> {root, edge, fill, cloud, light, power, radius, pos, left}
var _marks := {}       # lingering curses: key -> mesh instance
var _flat_rings := {}  # inner radius over outer -> one ring of radius 1, shared by every mark on level ground
var _giants := {}      # row id -> [where it last trod, seconds till it may again]
var _lodes := {}       # row id -> the ore lying in a cleaved pass
var _ships := {}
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


## An Athenian priest's slowing field (kind 42): a violet haze lying on the ground, darker at its edge, with motes
## turning slowly up out of it.
const SLOW_KIND := 42
const SLOW_COL := Color(0.62, 0.35, 0.95)  # as the Gods' Lame foot
const SLOW_MOTES := 14
var _slows := {}  # row id -> node
var _mote_mesh: SphereMesh


func _draw_slow_fields(w: Dictionary) -> void:
	var live := {}
	var t := Time.get_ticks_msec() / 1000.0
	for row in w.get("objectives", []):
		if int(row[1]) != SLOW_KIND:
			continue
		var id := int(row[0])
		var at := Vector2(float(row[2]), float(row[3]))
		var radius := float(row[5])
		live[id] = true
		if not _slows.has(id):
			var root := Node3D.new()
			add_child(root)
			for band in [[0.0, 0.24, 0.12], [0.86, 0.26, 0.16]]:  # inner radius (of the whole), alpha, lift
				var mesh := ArrayMesh.new()
				_band(mesh, at, radius * float(band[0]), radius, float(band[2]))
				_part(mesh, Color(SLOW_COL, float(band[1])), Vector3.ZERO, 0.6, root, true)
			if _mote_mesh == null:
				_mote_mesh = SphereMesh.new()
				_mote_mesh.radius = 0.11
				_mote_mesh.height = 0.22
				_mote_mesh.radial_segments = 6
				_mote_mesh.rings = 3
			for i in SLOW_MOTES:
				_part(_mote_mesh, Color(SLOW_COL.lightened(0.35), 0.85), _ground_at(at), 1.6, root, true)
			_slows[id] = root
		var parts := (_slows[id] as Node3D).get_children()
		for i in SLOW_MOTES:
			var rise := fmod(t * 0.3 + i * 0.37 + id * 0.13, 1.0)
			var p := at + Vector2.from_angle(i * 2.4 + t * 0.7) * radius * (0.25 + 0.65 * fmod(i * 0.618, 1.0))
			(parts[2 + i] as Node3D).position = _ground_at(p, 0.2 + rise * 1.8)
			(parts[2 + i] as Node3D).scale = Vector3.ONE * (1.0 - rise * 0.7)
	for id in _slows.keys():
		if not live.has(id):
			(_slows[id] as Node).queue_free()
			_slows.erase(id)


## Ground the wildfire has alight (kind 30): a glow on the earth, thin tongues of flame leaping and smoke rising.
const FIRE_KIND := 30
const FIRE_TONGUES := 11
var _fires := {}  # row id -> node
var _flame_mesh: CylinderMesh
var _puff_mesh: SphereMesh


func _draw_fires(w: Dictionary) -> void:
	var live := {}
	var t := Time.get_ticks_msec() / 1000.0
	for row in w.get("objectives", []):
		if int(row[1]) != FIRE_KIND:
			continue
		var id := int(row[0])
		live[id] = true
		if not _fires.has(id):
			_fires[id] = _build_fire(Vector2(float(row[2]), float(row[3])), id)
		var parts := (_fires[id] as Node3D).get_children()
		for i in parts.size():
			var part := parts[i] as MeshInstance3D
			var foot: Vector3 = part.get_meta("foot", Vector3.ZERO)
			if part.mesh == _flame_mesh:  # each tongue leaps to its own beat
				var tall: float = part.get_meta("tall") * (0.7 + 0.35 * sin(t * 9.0 + i * 2.1 + id) + 0.15 * sin(t * 23.0 + i))
				part.scale.y = tall
				part.position = foot + Vector3(0.12 * sin(t * 6.0 + i), tall * 0.5, 0)
			elif part.mesh == _puff_mesh:  # smoke climbs, swells and starts again
				var rise := fmod(t * 0.35 + i * 0.37 + id * 0.13, 1.0)
				part.position = foot + Vector3(rise * 1.5, 1.5 + rise * 7.0, 0)
				part.scale = Vector3.ONE * (0.4 + rise * 1.3) * (1.0 - rise * rise * 0.6)
	for id in _fires.keys():
		if not live.has(id):
			(_fires[id] as Node).queue_free()
			_fires.erase(id)


func _build_fire(at: Vector2, id: int) -> Node3D:
	var root := Node3D.new()
	add_child(root)
	if _flame_mesh == null:
		_flame_mesh = CylinderMesh.new()
		_flame_mesh.top_radius = 0.0
		_flame_mesh.bottom_radius = 0.38
		_flame_mesh.height = 1.0
		_flame_mesh.radial_segments = 5
		_flame_mesh.rings = 1
		_puff_mesh = SphereMesh.new()
		_puff_mesh.radius = 0.8
		_puff_mesh.height = 1.6
		_puff_mesh.radial_segments = 7
		_puff_mesh.rings = 4
	var rng := RandomNumberGenerator.new()
	rng.seed = id
	var glow := ArrayMesh.new()
	_band(glow, at, 0.0, 3.8, 0.12)
	_part(glow, Color(1.0, 0.3, 0.02, 0.45), Vector3.ZERO, 1.2, root, true)
	for n in FIRE_TONGUES:
		var p := at + Vector2(rng.randf_range(-3.3, 3.3), rng.randf_range(-3.3, 3.3))
		var tall := rng.randf_range(1.5, 3.4)
		var fat := rng.randf_range(1.0, 1.9)
		for layer in 2:  # red outside, a yellow heart just before it
			var q := p + Vector2(0.0, 0.12 * layer)
			var col := Color(1.0, 0.28, 0.02, 0.8) if layer == 0 else Color(1.0, 0.82, 0.2, 0.9)
			var tongue := _part(_flame_mesh, col, _ground_at(q), 1.8, root, true)
			var size := 1.0 if layer == 0 else 0.55
			tongue.scale = Vector3(fat * size, tall * size, fat * size)
			tongue.set_meta("tall", tall * size)
			tongue.set_meta("foot", _ground_at(q))
	for n in 4:
		var p := at + Vector2(rng.randf_range(-2.5, 2.5), rng.randf_range(-2.5, 2.5))
		var puff := _part(_puff_mesh, Color(0.3, 0.27, 0.25, 0.18), _ground_at(p, 2.0), 0.0, root, true)
		puff.set_meta("foot", _ground_at(p))
	return root


## Where a great work is under way (great_works.cpp): for the shrine, posts and a stack of timber that grows as it is
## brought; else an offering fire that grows with what has been given. At a shrine it burns in the shrine's own brazier;
## the sacrifice, out in the open, has an altar of its own for it.
const WORK_KIND := 29
const WOOD_TASK := 15  # PactTask::ShrineWood
const QUARRY_TASKS := [24, 29]  # the animal itself is the mark
const WORK_BEARER := 128  # on the row's seat: it follows whoever carries a quest's prize
const WORK_DROPPED := 64  # ... a torch lying where its runner fell
const NECKLACE_TASK := 25  # PactTask::Necklace: it is drawn itself, where it lies or on whoever has it
const BRAZIER_Y := 1.55   # the shrine model's own bowl (props.py altar_shrine); its roof starts at 2.7
const ALTAR_TOP := 1.1
var _works := {}  # row id -> {root, pile, fire}


func _draw_works(w: Dictionary) -> void:
	var live := {}
	for row in w.get("objectives", []):
		if int(row[1]) != WORK_KIND:
			continue
		var id := int(row[0])
		live[id] = true
		var dropped := int(row[6]) & WORK_DROPPED != 0
		# The necklace taken from its temple: what is left is the way home, and no fire burns there.
		var taken := int(row[5]) == NECKLACE_TASK and float(row[4]) > 0.0 and int(row[6]) & WORK_BEARER == 0
		if _works.has(id) and (_works[id]["dropped"] != dropped or _works[id]["taken"] != taken):  # it looks different now
			(_works[id]["root"] as Node).queue_free()
			_works.erase(id)
		if not _works.has(id):
			var at := Vector2(float(row[2]), float(row[3]))
			var shrined: bool = (w.get("shrines", []) as Array).any(func(r: Array) -> bool: return Vector2(float(r[1]), float(r[2])).distance_to(at) < 1.0)
			_works[id] = _build_work(at, int(row[5]), shrined, int(row[6]) & WORK_BEARER != 0, dropped, taken)
		(_works[id]["root"] as Node3D).position = _ground_at(Vector2(float(row[2]), float(row[3])))  # a quest's place moves on
		var done := float(row[4]) / 100.0
		var parts: Array = _works[id]["parts"]
		for i in parts.size():
			(parts[i] as Node3D).visible = float(i) / parts.size() < done
		var flame := _works[id].get("fire") as Node3D
		if flame != null:
			_flicker(flame, done)
		var necklace := _works[id].get("necklace") as Node3D
		if necklace != null:
			necklace.rotation.y = Time.get_ticks_msec() / 700.0
	for id in _works.keys():
		if not live.has(id):
			(_works[id]["root"] as Node).queue_free()
			_works.erase(id)


func _build_work(at: Vector2, task: int, shrined: bool, bearer: bool, dropped: bool, taken: bool) -> Dictionary:
	var root := Node3D.new()
	add_child(root)
	root.position = _ground_at(at)
	var parts: Array = []
	var out := {"root": root, "parts": parts, "dropped": dropped, "taken": taken}
	var wood := Color(0.55, 0.38, 0.2)
	if bearer:  # the prize, burning over its carrier's head
		var prize := _offering_fire(0.8)
		prize.position.y = 2.6
		root.add_child(prize)
		out["fire"] = prize
		if task == NECKLACE_TASK:
			out["necklace"] = _necklace(root, 3.9)
	elif dropped:  # the torch itself, on the ground and still alight
		var haft := CylinderMesh.new()
		haft.top_radius = 0.09
		haft.bottom_radius = 0.05
		haft.height = 1.3
		var stick := _part(haft, wood, Vector3(0, 0.2, 0), 0.0, root)
		stick.rotation.z = -1.35  # its burning end a little off the ground, toward +x
		var flame := _offering_fire(0.7)
		flame.position = Vector3(0.63, 0.34, 0)
		root.add_child(flame)
		out["fire"] = flame
	elif task in QUARRY_TASKS:
		pass
	elif task == WOOD_TASK:
		var post := CylinderMesh.new()
		post.top_radius = 0.14
		post.bottom_radius = 0.18
		post.height = 4.0
		for corner: Vector2 in [Vector2(-3, -3), Vector2(3, -3), Vector2(3, 3), Vector2(-3, 3)]:
			_part(post, wood, Vector3(corner.x, 2.0, corner.y), 0.0, root)
		var beam := BoxMesh.new()
		beam.size = Vector3(6.2, 0.2, 0.2)
		for z: float in [-3.0, 3.0]:
			_part(beam, wood, Vector3(0, 3.9, z), 0.0, root)
		var log_mesh := CylinderMesh.new()
		log_mesh.top_radius = 0.22
		log_mesh.bottom_radius = 0.22
		log_mesh.height = 2.6
		for i in 15:  # a stack, five to a layer
			var log_part := _part(log_mesh, Color(0.66, 0.47, 0.26), Vector3((i % 5 - 2) * 0.5, 0.25 + (i / 5) * 0.42, 4.6), 0.0, root)
			log_part.rotation.x = PI / 2.0
			parts.append(log_part)
	else:
		if not shrined:
			var slab := BoxMesh.new()
			slab.size = Vector3(2.6, 0.9, 1.8)
			_part(slab, Color(0.82, 0.8, 0.74), Vector3(0, 0.45, 0), 0.0, root)
			var cap := BoxMesh.new()
			cap.size = Vector3(3.0, 0.2, 2.1)
			_part(cap, Color(0.9, 0.88, 0.82), Vector3(0, 1.0, 0), 0.0, root)
		if taken:
			return out
		if task == NECKLACE_TASK:  # over the shrine's roof, where it is seen from the street and from above
			out["necklace"] = _necklace(root, 5.4 if shrined else 4.4)
			(out["necklace"] as Node3D).scale = Vector3.ONE * 2.0  # it has no carrier to pick it out yet, and may lie in fog
		# Under a shrine's roof the fire stays low enough to clear it; in the open it can stand tall.
		var flame := _offering_fire(1.1 if shrined else 1.7)
		flame.position.y = BRAZIER_Y if shrined else ALTAR_TOP
		root.add_child(flame)
		out["fire"] = flame
	return out


## Harmonia's necklace: a band of gold beads and a red stone, hung upright and turning.
func _necklace(root: Node3D, height: float) -> Node3D:
	var hung := Node3D.new()
	hung.position.y = height
	root.add_child(hung)
	var bead := SphereMesh.new()
	bead.radius = 0.11
	bead.height = 0.22
	for i in 18:
		var a := TAU * i / 18.0
		_part(bead, Color(1.0, 0.8, 0.2), Vector3(sin(a) * 0.6, cos(a) * 0.6, 0), 1.2, hung)
	var stone := SphereMesh.new()
	stone.radius = 0.24
	stone.height = 0.48
	_part(stone, Color(0.85, 0.08, 0.12), Vector3(0, -0.72, 0), 1.0, hung)
	return hung


## A fire in a bowl, `size` metres tall at its fullest: red tongues round an orange body and a yellow heart, sparks going
## up and a warm light on the stone round it. Its origin is where it sits.
func _offering_fire(size: float) -> Node3D:
	var fire := Node3D.new()
	fire.set_meta("size", size)
	var shape := _tongue_mesh()
	# [offset across the bowl, height, width, colour]
	for t: Array in [[Vector2.ZERO, 1.0, 0.44, Color(1.0, 0.32, 0.03, 0.55)], [Vector2.ZERO, 0.74, 0.32, Color(1.0, 0.58, 0.06, 0.8)],
			[Vector2.ZERO, 0.46, 0.2, Color(1.0, 0.9, 0.35, 0.95)], [Vector2(0.17, 0.03), 0.6, 0.2, Color(1.0, 0.25, 0.02, 0.7)],
			[Vector2(-0.14, 0.1), 0.52, 0.2, Color(1.0, 0.4, 0.04, 0.7)], [Vector2(-0.04, -0.17), 0.66, 0.18, Color(1.0, 0.3, 0.02, 0.7)]]:
		var tongue := _part(shape, t[3], Vector3(t[0].x, 0.0, t[0].y) * size, 0.0, fire, true)
		(tongue.material_override as StandardMaterial3D).render_priority = roundi(float(t[3].g) * 4.0)  # the hotter, the later: drawn over the red
		tongue.set_meta("across", float(t[2]) * size)
		tongue.set_meta("tall", float(t[1]) * size)
	var sparks := CPUParticles3D.new()
	sparks.amount = 10
	sparks.lifetime = 0.9
	sparks.preprocess = 0.9
	sparks.position.y = 0.35 * size
	sparks.emission_shape = CPUParticles3D.EMISSION_SHAPE_SPHERE
	sparks.emission_sphere_radius = 0.15 * size
	sparks.direction = Vector3.UP
	sparks.spread = 18.0
	sparks.gravity = Vector3(0, 0.4, 0)
	sparks.initial_velocity_min = 0.4 * size
	sparks.initial_velocity_max = 0.8 * size
	var fleck := BoxMesh.new()
	fleck.size = Vector3.ONE * 0.04
	fleck.material = _mat(Color(1.0, 0.75, 0.2), 2.0, false)
	sparks.mesh = fleck
	sparks.cast_shadow = GeometryInstance3D.SHADOW_CASTING_SETTING_OFF
	fire.add_child(sparks)
	var light := OmniLight3D.new()
	light.light_color = Color(1.0, 0.55, 0.2)
	light.omni_range = 4.0 * size
	light.light_energy = 1.2
	light.position.y = 0.6 * size
	fire.add_child(light)
	return fire


## Each tongue leaps and leans to its own beat; the whole fire stands taller the more has been given.
func _flicker(fire: Node3D, done: float) -> void:
	var t := Time.get_ticks_msec() / 1000.0
	var fed := 0.65 + 0.35 * clampf(done, 0.0, 1.0)
	var i := 0
	for c in fire.get_children():
		if not c.has_meta("tall"):
			continue
		var beat := 1.0 + 0.16 * sin(t * 9.0 + i * 2.1) + 0.08 * sin(t * 23.0 + i)
		var tongue := c as Node3D
		var across: float = tongue.get_meta("across") * fed
		tongue.scale = Vector3(across, float(tongue.get_meta("tall")) * fed * beat, across)
		tongue.rotation = Vector3(0.09 * sin(t * 6.0 + i * 1.3), float(i), 0.09 * sin(t * 7.3 + i * 0.7))
		i += 1


## A flame's outline turned on a lathe, one metre wide and tall: round at the foot, drawn out to a point.
var _tongue: ArrayMesh


func _tongue_mesh() -> ArrayMesh:
	if _tongue != null:
		return _tongue
	const SIDES := 7
	var outline := [Vector2(0.0, 0.0), Vector2(0.38, 0.06), Vector2(0.5, 0.22), Vector2(0.38, 0.45), Vector2(0.18, 0.72), Vector2(0.0, 1.0)]
	var verts := PackedVector3Array()
	for k in outline.size() - 1:
		for i in SIDES:
			var a := Vector2.from_angle(TAU * i / SIDES)
			var b := Vector2.from_angle(TAU * (i + 1) / SIDES)
			var lo: Vector2 = outline[k]
			var hi: Vector2 = outline[k + 1]
			var p := Vector3(a.x * lo.x, lo.y, a.y * lo.x)
			var q := Vector3(b.x * lo.x, lo.y, b.y * lo.x)
			var r := Vector3(b.x * hi.x, hi.y, b.y * hi.x)
			var u := Vector3(a.x * hi.x, hi.y, a.y * hi.x)
			verts.append_array([p, q, r, p, r, u])
	var arrays := []
	arrays.resize(Mesh.ARRAY_MAX)
	arrays[Mesh.ARRAY_VERTEX] = verts
	_tongue = ArrayMesh.new()
	_tongue.add_surface_from_arrays(Mesh.PRIMITIVE_TRIANGLES, arrays)
	return _tongue


## The ground Poseidon is about to take (world_events.h): each marked tile washed blue, stronger as the time runs out.
## It covers exactly the tiles that will be water.
const FLOOD_KIND := 28
const FLOOD_TILE := 8.0
var _flood: MeshInstance3D
var _flood_sig := ""


func _draw_flood(w: Dictionary) -> void:
	var tiles: Array = []
	var left := 100.0
	for row in w.get("objectives", []):
		if int(row[1]) == FLOOD_KIND:
			tiles.append(Vector2(float(row[2]), float(row[3])))
			left = float(row[4])
	if tiles.is_empty():
		if _flood != null:
			_flood.queue_free()
			_flood = null
			_flood_sig = ""
		return
	if _flood == null:
		_flood = MeshInstance3D.new()
		var paint := StandardMaterial3D.new()
		paint.shading_mode = BaseMaterial3D.SHADING_MODE_UNSHADED
		paint.transparency = BaseMaterial3D.TRANSPARENCY_ALPHA
		paint.cull_mode = BaseMaterial3D.CULL_DISABLED
		_flood.material_override = paint
		add_child(_flood)
	var sig := str(tiles)
	if sig != _flood_sig:
		_flood_sig = sig
		var verts := PackedVector3Array()
		var step := FLOOD_TILE / 4.0
		for c: Vector2 in tiles:
			for i in 4:
				for j in 4:
					var o := c - Vector2.ONE * FLOOD_TILE * 0.5 + Vector2(i, j) * step
					for p: Vector2 in [o, o + Vector2(step, 0), o + Vector2(step, step), o, o + Vector2(step, step), o + Vector2(0, step)]:
						verts.append(Vector3(p.x, _y(p.x, p.y) + 0.15, p.y))
		var arrays := []
		arrays.resize(Mesh.ARRAY_MAX)
		arrays[Mesh.ARRAY_VERTEX] = verts
		var mesh := ArrayMesh.new()
		mesh.add_surface_from_arrays(Mesh.PRIMITIVE_TRIANGLES, arrays)
		_flood.mesh = mesh
	var done := 1.0 - left / 100.0
	var beat := 0.5 + 0.5 * sin(Time.get_ticks_msec() / 1000.0 * (4.0 + 12.0 * done))
	(_flood.material_override as StandardMaterial3D).albedo_color = Color(0.2, 0.7, 1.0, 0.4 + 0.2 * done + 0.15 * beat)


## What stands where a running world event is (site_props.gd).
func _draw_sites(w: Dictionary) -> void:
	var live := {}
	for row in w.get("objectives", []):
		if int(row[1]) != 12 or not SiteProps.PLACED.has(int(row[5])):
			continue
		var id := int(row[0])
		live[id] = true
		if not _sites.has(id):
			var site := SiteProps.build(int(row[5]), Vector2(float(row[2]), float(row[3])), _y, WorldEventsHud.COLORS[int(row[5])])
			add_child(site)
			_sites[id] = site
	for id in _sites.keys():
		if not live.has(id):
			(_sites[id] as Node).queue_free()
			_sites.erase(id)


func _process(dt: float) -> void:
	var w: Dictionary = Net.world
	_draw_sites(w)
	_draw_flood(w)
	_draw_works(w)
	_draw_fires(w)
	_draw_slow_fields(w)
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
	_warn.offset_top = WorldEventsHud.warning_top
	WorldEventsHud.warning_up = warn != ""
	_warn.add_theme_color_override("font_color", warn_col)
	_flash_col.a = maxf(0.0, _flash_col.a - dt * 2.2)
	_screen.color = _flash_col if _flash_col.a > dark else Color(0.02, 0.02, 0.07, dark)
	_update_marks(w, t)
	_update_lodes(w, t)
	_update_ships(w, t)
	_update_giants(w, dt)
	_update_bits(dt)
	var cam := get_viewport().get_camera_3d()
	if cam != null:
		_shake = maxf(0.0, _shake - dt * 1.4)
		var k := _shake * _shake * (0.35 if _first_person else 1.2)
		cam.h_offset = randf_range(-k, k)
		cam.v_offset = randf_range(-k, k)


static func pulse_on(t: float) -> bool:
	return fmod(t, 0.3) < 0.15


# ---- Typhon's passing ----------------------------------------------------------------------------------------------

## Every few strides the ground jumps under him for whoever is near. (No dust: at arm's length it blinded the Spartan.)
func _update_giants(w: Dictionary, dt: float) -> void:
	var seen := {}
	for row in w.get("objectives", []):
		if int(row[1]) != 10:
			continue
		var id := int(row[0])
		var at := Vector2(float(row[2]), float(row[3]))
		seen[id] = true
		var g: Array = _giants.get(id, [at, 0.0])
		g[1] = float(g[1]) - dt
		if float(g[1]) <= 0.0 and at.distance_to(g[0]) > 2.0:
			_jolt(at, 0.55, 45.0)
			g = [at, 0.55]
		_giants[id] = g
	for id in _giants.keys():
		if not seen.has(id):
			_giants.erase(id)


# ---- ore laid bare -------------------------------------------------------------------------------------------------

## A glinting heap in a cleaved pass, under a thread of gold that shows from across the map. Low: it stops nobody.
## The Merchants' ships: out from the port and home again, a hull, a mast and a square sail, rocking on the swell.
func _update_ships(w: Dictionary, t: float) -> void:
	var seen := {}
	for row in w.get("objectives", []):
		if int(row[1]) != SHIP_KIND:
			continue
		var id := int(row[0])
		var at := Vector2(float(row[2]), float(row[3]))
		seen[id] = true
		if not _ships.has(id):
			var root := Node3D.new()
			add_child(root)
			var cargo := int(row[5]) if row.size() > 5 else 0  # what a supply ship brings (docs/features/imports.md)
			# A supply ship flies the colour of the city it is bound for.
			var stripe: Color = [Color(0.75, 0.16, 0.12), Color(0.55, 0.25, 0.8), Color(0.15, 0.4, 0.95)][clampi(cargo, 0, 2)]
			_load_ship(root, cargo)
			for part in [[Vector3(1.8, 0.9, 5.0), Vector3(0, 0.2, 0), Color(0.42, 0.25, 0.12)], [Vector3(2.2, 0.25, 4.2), Vector3(0, 0.75, 0), Color(0.55, 0.36, 0.18)],
					[Vector3(0.2, 3.6, 0.2), Vector3(0, 2.4, 0), Color(0.35, 0.22, 0.1)], [Vector3(3.0, 2.0, 0.12), Vector3(0, 3.0, 0.1), Color(0.9, 0.85, 0.7)],
					[Vector3(3.0, 0.35 if cargo == 0 else 0.9, 0.16), Vector3(0, 3.0, 0.1), stripe], [Vector3(0.5, 0.9, 0.5), Vector3(0, 0.9, 2.6), Color(0.75, 0.56, 0.2)]]:
				var box := BoxMesh.new()
				box.size = part[0]
				var mat := StandardMaterial3D.new()
				mat.albedo_color = part[2]
				var mi := MeshInstance3D.new()
				mi.mesh = box
				mi.material_override = mat
				mi.position = part[1]
				root.add_child(mi)
			root.position = _afloat(at)
			_ships[id] = root
		var ship := _ships[id] as Node3D
		var to := _afloat(at) + Vector3(0, 0.08 * sin(t * 2.0 + id), 0)
		var course := Vector2(to.x - ship.position.x, to.z - ship.position.z)
		if course.length() > 0.02:
			ship.rotation.y = lerp_angle(ship.rotation.y, atan2(course.x, course.y), 0.15)
		ship.position = ship.position.lerp(to, 0.3)
		ship.rotation.z = 0.05 * sin(t * 1.7 + id)
	for id in _ships.keys():
		if not seen.has(id):
			(_ships[id] as Node3D).queue_free()
			_ships.erase(id)


## A ship rides on the water's surface (MapView's plane), not on the bed below it.
func _afloat(at: Vector2) -> Vector3:
	return Vector3(at.x, maxf(_y(at.x, at.y), -0.45) + 0.15, at.y)


## The deck load, big enough to read from the strategy camera: a rack of spears for Thebes' Arms, a stack of logs
## for Athens' timber. A ship after Silver sails light.
func _load_ship(root: Node3D, cargo: int) -> void:
	if cargo == 1:
		for i in 6:
			var shaft := CylinderMesh.new()
			shaft.top_radius = 0.07
			shaft.bottom_radius = 0.07
			shaft.height = 2.4
			var at := Vector3(-0.6 + 0.6 * (i % 3), 1.9, -0.9 - 0.7 * (i / 3))
			_part(shaft, Color(0.35, 0.22, 0.1), at, 0.0, root)
			var tip := CylinderMesh.new()
			tip.top_radius = 0.0
			tip.bottom_radius = 0.2
			tip.height = 0.5
			_part(tip, Color(0.85, 0.6, 0.25), at + Vector3(0, 1.4, 0), 0.6, root)
	elif cargo == 2:
		var log_mesh := CylinderMesh.new()
		log_mesh.top_radius = 0.42
		log_mesh.bottom_radius = 0.42
		log_mesh.height = 2.6
		for spot in [Vector2(-0.85, 0), Vector2(0, 0), Vector2(0.85, 0), Vector2(-0.43, 0.72), Vector2(0.43, 0.72)]:
			var piece := _part(log_mesh, Color(0.93, 0.76, 0.5) if spot.y > 0 else Color(0.33, 0.2, 0.1), Vector3(spot.x, 1.3 + spot.y, -1.1), 0.0, root)
			piece.rotation.x = PI / 2


func _update_lodes(w: Dictionary, t: float) -> void:
	var seen := {}
	for row in w.get("objectives", []):
		if int(row[1]) != LODE_KIND:
			continue
		var id := int(row[0])
		seen[id] = true
		if not _lodes.has(id):
			var root := Node3D.new()
			add_child(root)
			var shard := CylinderMesh.new()
			shard.top_radius = 0.0
			shard.bottom_radius = 0.35
			shard.height = 0.9
			shard.radial_segments = 5
			for i in 11:
				var off := Vector2.from_angle(i * 2.4) * (0.15 * i)
				var piece := _part(shard, Color(1.0, 0.78, 0.25) if i % 3 else Color(0.45, 0.75, 0.7), Vector3(off.x, 0.3, off.y), 0.8, root)
				piece.rotation = Vector3(sin(i) * 0.5, i, cos(i * 1.7) * 0.5)
				piece.scale = Vector3.ONE * (1.0 - 0.04 * i)
			var beam := CylinderMesh.new()
			beam.top_radius = 0.1
			beam.bottom_radius = 0.35
			beam.height = 18.0
			beam.cap_top = false
			beam.cap_bottom = false
			_part(beam, Color(1.0, 0.85, 0.35, 0.3), Vector3(0, 9.0, 0), 1.5, root)
			_lodes[id] = root
		# Every frame: the row can arrive before MapView has cut the pass, when the ground here is still the peak.
		(_lodes[id] as Node3D).position = _ground_at(Vector2(float(row[2]), float(row[3])))
		(_lodes[id] as Node3D).scale = Vector3.ONE * (1.0 + 0.04 * sin(t * 3.0))
	for id in _lodes.keys():
		if not seen.has(id):
			(_lodes[id] as Node).queue_free()
			_lodes.erase(id)


# ---- curses that are still running --------------------------------------------------------------------------------

func _mark(key: String, at: Vector2, radius: float, color: Color, seen: Dictionary) -> void:
	if not _marks.has(key):
		_marks[key] = _part(ArrayMesh.new(), Color(color, 0.6), Vector3.ZERO, 1.0)
	_ring(_marks[key], at, radius * 0.8, radius, 0.18)
	seen[key] = true


## What _band draws, but on level ground (nearly all of it) by placing and sizing a ring made once: an army's worth
## of rings rebuilt point by point every frame cost several milliseconds.
func _ring(mi: MeshInstance3D, at: Vector2, r0: float, r1: float, lift: float) -> void:
	var h := _y(at.x, at.y)
	for i in 8:
		var p := at + Vector2.from_angle(TAU * i / 8.0) * r1
		if _y(p.x, p.y) != h:  # a bank or a hill under it: lay this one on the ground point by point
			if not mi.has_meta("own"):
				mi.set_meta("own", ArrayMesh.new())
			mi.mesh = mi.get_meta("own")
			mi.position = Vector3.ZERO
			mi.scale = Vector3.ONE
			_band(mi.mesh, at, r0, r1, lift)
			return
	var ratio := snappedf(r0 / r1, 0.001)
	if not _flat_rings.has(ratio):
		var verts := PackedVector3Array()
		for i in SEGMENTS + 1:
			var dir := Vector2.from_angle(TAU * i / SEGMENTS)
			for r in [ratio, 1.0]:
				verts.append(Vector3(dir.x * r, 0.0, dir.y * r))
		var arrays := []
		arrays.resize(Mesh.ARRAY_MAX)
		arrays[Mesh.ARRAY_VERTEX] = verts
		var mesh := ArrayMesh.new()
		mesh.add_surface_from_arrays(Mesh.PRIMITIVE_TRIANGLE_STRIP, arrays)
		_flat_rings[ratio] = mesh
	mi.mesh = _flat_rings[ratio]
	mi.position = Vector3(at.x, h + lift, at.y)
	mi.scale = Vector3(r1, 1.0, r1)


func _update_marks(w: Dictionary, t: float) -> void:
	var seen := {}
	var curses: Dictionary = w.get("curses", {})
	var beat := 1.0 + 0.12 * sin(t * 4.0)
	if float(curses.get("lame", 0.0)) > 0.0:
		for h in w.get("heroes", []):
			_mark("lame%d" % int(h[0]), Vector2(float(h[1]), float(h[2])), 1.3 * beat, POWERS[1][1], seen)
		var rings := 0  # a ring under everyone slowed (the first 60: a whole army would be a lot of rings)
		for u in w.get("units", []):
			_mark("lame%d" % int(u[0]), Vector2(float(u[1]), float(u[2])), 0.9 * beat, POWERS[1][1], seen)
			rings += 1
			if rings >= 60:
				break
	if float(curses.get("market", 0.0)) > 0.0 and w.has("shop"):
		_mark("market", Vector2(float(w["shop"]["x"]), float(w["shop"]["y"])), 7.0 * beat, POWERS[3][1], seen)
	var still := float(curses.get("stillness", 0.0)) > 0.0
	var blight := float(curses.get("harvest", 0.0)) > 0.0
	if still:  # ships lie becalmed
		for row in w.get("objectives", []):
			if int(row[1]) == SHIP_KIND:
				_mark("becalmed%d" % int(row[0]), Vector2(float(row[2]), float(row[3])), 4.0, POWERS[6][1], seen)
	if still or blight:
		for b in w.get("buildings", []):
			if int(b[5]) != Net.FACTION_THEBES and int(b[5]) != Net.FACTION_ATHENS:
				continue
			var at := Vector2(float(b[1]), float(b[2]))
			if still and int(b[4]) in WORKING:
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


## The bit just added comes to rest `lift` above the ground under it instead of sinking through.
func _lands(lift: float) -> void:
	var node := _bits[-1]["node"] as Node3D
	_bits[-1]["floor"] = _y(node.position.x, node.position.z) + lift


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
		if b.has("floor"):
			node.position.y = maxf(node.position.y, float(b["floor"]))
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


## Zeus' Javelins: the burst where one lands (WorldEventConfig.thunder_radius wide).
func thunder(at: Vector2) -> void:
	_bolt(at, 30.0, 0.3, 0.25)
	_shock(at, 6.0, Color(0.55, 0.75, 1.0, 0.7), 0.35)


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
	_scatter(at, radius, 12, Color(0.6, 0.5, 0.38, 0.3), 0.35, 2.0, 5.0, 0.6)  # low and brief: he stands in it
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
	if value != 2 or not POWERS.has(power):
		return  # the cast itself is shown by the omen row
	var radius := {4: 14.0, 5: 4.0, 11: 8.0, 15: 4.5, 16: 4.5, 23: 6.0}.get(power, 0.0) as float
	for o in _omens.values():
		if int(o["power"]) == power:
			radius = o["radius"]
	match power:
		11: _thunder(at, radius)
		4: _quake(at, radius)
		15, 16: _stomp(at, radius)
		19, 21: _quake(at, maxf(radius, 6.0))
		1: _shackle(at)
		2: _wither(at)
		3: _coins(at)
		5: _claws(at, maxf(radius, 4.0))
		6: _still(at)
		7: _rouse()
		8, 22: _minotaur(at)  # (both stir what is below: the gates show it)
		10: _seal(at)
		20: _splash(at, maxf(radius, 6.0))
		23: _swallow(at, maxf(radius, 6.0))
		_:
			_descend(at, radius, POWERS[power][1])


## The ground opens and takes them: a black pit that closes again, earth thrown up round its lip.
func _swallow(at: Vector2, radius: float) -> void:
	var hole := CylinderMesh.new()
	hole.top_radius = radius
	hole.bottom_radius = radius * 0.6
	hole.height = 0.3
	_bit(_part(hole, Color(0.02, 0.0, 0.04, 0.92), _ground_at(at, 0.2), 0.0), 2.2)
	_shock(at, radius * 1.3, Color(0.6, 0.35, 0.85, 0.9), 0.9)
	_scatter(at, radius, 40, Color(0.35, 0.27, 0.2), 0.35, 5.0, -6.0, 1.6)
	_light(at, Color(0.6, 0.35, 0.9), 0.9)
	_finish(at, Color(0.55, 0.3, 0.75))


# ---- each curse has its own shape, on the things it takes hold of ----------------------------------------------------

## Where the living things a curse grips are now; `fallback` when the world holds none (at most `most` of them).
func _targets(list: String, fallback: Vector2, most := 24, keep := Callable()) -> Array:
	var out: Array = []
	for row in Net.world.get(list, []):
		if keep.is_valid() and not keep.call(row):
			continue
		out.append(Vector2(float(row[1]), float(row[2])))
		if out.size() >= most:
			break
	return out if not out.is_empty() else [fallback]


func _city_buildings(at: Vector2, kind := -1) -> Array:
	return _targets("buildings", at, 24, func(b: Array) -> bool: return int(b[5]) in [Net.FACTION_THEBES, Net.FACTION_ATHENS] and (kind < 0 or int(b[4]) == kind))


func _ground_at(p: Vector2, lift := 0.0) -> Vector3:
	return Vector3(p.x, _y(p.x, p.y) + lift, p.y)


func _around(p: Vector2, radius: float) -> Vector2:
	return p + Vector2.from_angle(randf() * TAU) * sqrt(randf()) * radius


func _hoop(at: Vector3, radius: float, thick: float, color: Color, glow := 0.0) -> MeshInstance3D:
	var m := TorusMesh.new()
	m.inner_radius = radius - thick
	m.outer_radius = radius
	return _part(m, color, at, glow)


func _box(at: Vector3, size: Vector3, color: Color, glow := 0.0) -> MeshInstance3D:
	var m := BoxMesh.new()
	m.size = size
	return _part(m, color, at, glow)


func _finish(at: Vector2, color: Color) -> void:
	_light(at, color, 0.9)
	var view := _viewer()
	if Vector2(view.x, view.z).distance_to(at) <= 12.0:
		_flash_col = Color(color, 0.25)


## Lame foot: iron rings drop round the hero's legs and dark roots rise to hold them.
func _shackle(at: Vector2) -> void:
	var held := _targets("heroes", at, 4)
	held.append_array(_targets("units", at, 10, func(u: Array) -> bool: return Vector2(float(u[1]), float(u[2])).distance_to(at) < 60.0))
	for p: Vector2 in held:
		for i in 3:
			_bit(_hoop(_ground_at(p, 4.0 + i * 1.3), 1.6 - 0.2 * i, 0.24, Color(0.25, 0.2, 0.3)), 2.4, Vector3(0, -3.0 - i, 0))
			_lands(0.3 + 0.35 * i)
		for i in 9:
			var a := TAU * i / 9.0
			var root := _box(_ground_at(p + Vector2.from_angle(a) * 1.5, -0.7), Vector3(0.16, 2.0, 0.16), Color(0.3, 0.12, 0.45), 0.6)
			root.rotation = Vector3(sin(a) * -0.5, 0, cos(a) * 0.5)
			_bit(root, 2.6, Vector3(0, 0.7, 0))
		_shock(p, 3.0, Color(0.62, 0.35, 0.95, 0.9), 0.7)
	_finish(at, Color(0.62, 0.35, 0.95))


## Bad harvest: the leaves go brown and fall over every roof.
func _wither(at: Vector2) -> void:
	for p: Vector2 in _city_buildings(at):
		for i in 22:
			var leaf := _box(_ground_at(_around(p, 4.0), randf_range(5.0, 11.0)), Vector3(0.45, 0.05, 0.28), Color(0.55, 0.36, 0.1).darkened(randf() * 0.4))
			leaf.rotation = Vector3(randf(), randf() * TAU, randf())
			_bit(leaf, randf_range(2.5, 4.0), Vector3(randf_range(-1.2, 1.2), randf_range(-3.0, -1.5), randf_range(-1.2, 1.2)))
			_lands(0.15)
		_scorch(p, 3.5, Color(0.45, 0.32, 0.1, 0.5), 6.0)
	_finish(at, Color(0.75, 0.55, 0.2))


## Market fever: coin rains on the shop and runs through everyone's fingers.
func _coins(at: Vector2) -> void:
	var shop = Net.world.get("shop", null)
	var p := Vector2(float(shop.get("x", at.x)), float(shop.get("y", at.y))) if shop is Dictionary else at
	var disc := CylinderMesh.new()
	disc.top_radius = 0.3
	disc.bottom_radius = 0.3
	disc.height = 0.07
	disc.radial_segments = 10
	for i in 110:
		var coin := _part(disc, Color(1.0, 0.8, 0.2), _ground_at(_around(p, 9.0), randf_range(6.0, 18.0)), 0.9)
		coin.rotation = Vector3(randf() * TAU, randf() * TAU, 0)
		_bit(coin, randf_range(2.0, 3.0), Vector3(0, randf_range(-6.0, -2.0), 0), 6.0)
		_lands(0.1)
	_shock(p, 10.0, Color(1.0, 0.8, 0.2, 0.85), 0.8)
	_finish(p, Color(0.95, 0.75, 0.2))


## A summoned beast: the ground is raked open under it.
func _claws(at: Vector2, radius: float) -> void:
	var along := Vector2.from_angle(randf() * TAU)
	for i in 3:
		var off := along.orthogonal() * (i - 1) * radius * 0.45
		var a := at + off - along * radius
		var b := at + off + along * radius
		_segment(_ground_at(a, 0.2), _ground_at(at + off, 0.25), 0.55, Color(0.25, 0.02, 0.01), 6.0)
		_segment(_ground_at(at + off, 0.25), _ground_at(b, 0.2), 0.28, Color(0.25, 0.02, 0.01), 6.0)
	_scatter(at, radius, 34, Color(0.45, 0.36, 0.26, 0.7), 0.6, 6.0, 9.0, 1.6)
	_shock(at, radius * 1.6, Color(0.9, 0.2, 0.15, 0.9), 0.6)
	_jolt(at, 0.8, 40.0)
	_finish(at, Color(0.9, 0.2, 0.15))


## Stillness: pale crystal closes over the tooth fields.
func _still(at: Vector2) -> void:
	for p: Vector2 in _targets("buildings", at, 16, func(b: Array) -> bool: return int(b[4]) in WORKING):
		var spike := CylinderMesh.new()
		spike.top_radius = 0.0
		spike.bottom_radius = 0.7
		spike.height = 4.2
		spike.radial_segments = 6
		for i in 14:
			var a := TAU * i / 14.0 + randf() * 0.3
			var ice := _part(spike, Color(0.78, 0.86, 1.0, 0.85), _ground_at(p + Vector2.from_angle(a) * randf_range(2.8, 4.4), 0.4), 0.7)
			ice.rotation = Vector3(sin(a) * 0.35, 0, cos(a) * -0.35)
			_bit(ice, randf_range(3.0, 3.8), Vector3(0, 0.5, 0))
		_bit(_part(_sphere(4.6, 20), Color(0.7, 0.8, 1.0, 0.22), _ground_at(p), 0.4), 3.5)
	_finish(at, Color(0.7, 0.75, 0.85))


## The beasts are roused: each one, wherever it is, burns red and howls.
func _rouse() -> void:
	for row in Net.world.get("objectives", []):
		if int(row[1]) != 1 or float(row[2]) >= MazeView.SHIFT:
			continue
		var p := Vector2(float(row[2]), float(row[3]))
		var column := CylinderMesh.new()
		column.top_radius = 0.15
		column.bottom_radius = 1.6
		column.height = 14.0
		column.cap_top = false
		column.cap_bottom = false
		_bit(_part(column, Color(0.95, 0.15, 0.08, 0.4), _ground_at(p, 7.0), 2.0), 2.2)
		for i in 3:
			_shock(p, 5.0 + 4.0 * i, Color(0.95, 0.3, 0.15, 0.8), 0.7 + 0.4 * i)
		_scatter(p, 2.5, 20, Color(1.0, 0.35, 0.1), 0.16, 6.0, -0.5, 2.0)


## The Minotaur wakes below: every gate of the Labyrinth belches smoke and stone.
func _minotaur(at: Vector2) -> void:
	var gates: Array = []
	for g in Net.maze.get("portals", []):
		gates.append(Vector2(float(g[0]), float(g[1])))
	if gates.is_empty():
		gates = [at]
	for p: Vector2 in gates:
		_scatter(p, 2.0, 26, Color(0.12, 0.07, 0.06, 0.55), 1.3, 7.0, -0.6, 3.5)
		_scatter(p, 2.0, 18, Color(0.4, 0.33, 0.27), 0.35, 11.0, 20.0, 1.8)
		_scatter(p, 1.5, 16, Color(1.0, 0.25, 0.08), 0.2, 9.0, 4.0, 1.8)
		_shock(p, 9.0, Color(0.85, 0.15, 0.1, 0.9), 0.9)
		_light(p, Color(1.0, 0.25, 0.1), 1.6)
		_jolt(p, 1.1, 60.0)


## The shrines are sealed: a ring of stone falls over each.
func _seal(at: Vector2) -> void:
	for p: Vector2 in _targets("shrines", at, 8):
		var lid := _hoop(_ground_at(p, 10.0), 3.2, 0.8, Color(0.42, 0.43, 0.48))
		_bit(lid, 3.6, Vector3(0, -12.0, 0))
		_lands(0.5)
		for i in 8:
			var post := p + Vector2.from_angle(TAU * i / 8.0) * 2.9
			_bit(_box(_ground_at(post, 9.0 + i % 3), Vector3(0.55, 2.6, 0.55), Color(0.5, 0.5, 0.56)), 3.4, Vector3(0, -12.0 - i % 3, 0))
			_lands(1.3)
		_shock(p, 6.0, Color(0.7, 0.74, 0.85, 0.85), 0.9)
		_scatter(p, 3.0, 18, Color(0.6, 0.58, 0.54, 0.6), 0.8, 2.5, 3.0, 1.6)


## A river is loosed: water leaps where it breaks out.
func _splash(at: Vector2, radius: float) -> void:
	_scatter(at, radius, 70, Color(0.5, 0.8, 1.0, 0.85), 0.3, 13.0, 18.0, 1.8)
	_scatter(at, radius, 24, Color(0.85, 0.93, 1.0, 0.45), 1.1, 4.0, 5.0, 1.8)
	for i in 3:
		_shock(at, radius * (1.0 + 0.5 * i), Color(0.3, 0.7, 0.95, 0.85), 0.6 + 0.3 * i)
	_jolt(at, 0.7, 50.0)
	_finish(at, Color(0.25, 0.65, 0.95))
