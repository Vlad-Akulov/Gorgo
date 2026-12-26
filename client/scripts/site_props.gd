## What stands in the world where an event is (world_events.h): the thing itself (a wolf den, a fallen star, the port's
## storm or fair). Round the star a thin ring exactly as wide as what counts goes. Nothing here is solid.

const PLACED := [1, 2, 5, 8, 27, 28, 29, 30, 31, 32]  # the event kinds that have a place
const STAR_RADIUS := 7.0  # WorldEventConfig::star_radius
const DetailTex := preload("res://scripts/detail_tex.gd")
const SEGMENTS := 64


static func build(kind: int, at: Vector2, ground: Callable, ring: Color) -> Node3D:
	var root := Node3D.new()
	var rng := RandomNumberGenerator.new()
	rng.seed = int(at.x * 13.0 + at.y * 7.0) + kind
	match kind:
		1:  # a wolf den: trodden earth, a heap of boulders and what is left of their meals
			_den(root, rng, at, ground)
		2:  # Selene's moonstone: a pale crater with the piece of moon in it
			root.add_child(_band(at, STAR_RADIUS - 0.14, STAR_RADIUS, ground, Color(ring, 0.65), 0.12))
			_crater(root, rng, at, ground)
		5:  # a storm over the port
			_storm(root, rng, at, ground)
		8:  # a fair at the port: stalls round it
			_fair(root, at, ground)
	return root


## A heap of Midas' gold, with a shine that can be picked out across a field.
static func gold_heap() -> Node3D:
	var root := Node3D.new()
	var mat := preload("res://scripts/deer.gd").gold()
	var coin := CylinderMesh.new()
	coin.top_radius = 0.22
	coin.bottom_radius = 0.22
	coin.height = 0.07
	coin.radial_segments = 10
	for i in 12:
		var r := 0.12 * sqrt(float(i))
		_put(root, coin, mat, Vector3(cos(i * 2.4) * r, 0.06 + 0.05 * (12 - i) / 2.0, sin(i * 2.4) * r), Vector3(0.25 * sin(i * 1.7), 0, 0.25 * cos(i * 2.3)))
	_motes(root, Color(1.0, 0.9, 0.4), Vector3(0, 0.3, 0), 0.4, 6, 1.6, 1.4, Vector3.ONE * 0.09)
	return root


static func _on(p: Vector2, ground: Callable, up := 0.0) -> Vector3:
	return Vector3(p.x, float(ground.call(p.x, p.y)) + up, p.y)


## A lit, textured surface; `glow` above zero also shines by itself.
static func _stuff(color: Color, style := "stone", glow := 0.0) -> StandardMaterial3D:
	var m := StandardMaterial3D.new()
	m.albedo_color = color
	m.roughness = 0.9
	m.albedo_texture = DetailTex.texture(style)
	m.uv1_triplanar = true
	m.uv1_scale = Vector3.ONE * 0.8
	if glow > 0.0:
		m.emission_enabled = true
		m.emission = color
		m.emission_energy_multiplier = glow
	return m


static func _put(root: Node3D, mesh: Mesh, mat: Material, pos: Vector3, rot := Vector3.ZERO) -> MeshInstance3D:
	var mi := MeshInstance3D.new()
	mi.mesh = mesh
	mi.material_override = mat
	mi.position = pos
	mi.rotation = rot
	root.add_child(mi)
	return mi


## A lump of rock: a coarse ball with its corners knocked about, flat faced.
static func _rock(rng: RandomNumberGenerator, size: Vector3) -> ArrayMesh:
	var ball := SphereMesh.new()
	ball.radius = 1.0
	ball.height = 2.0
	ball.radial_segments = 8
	ball.rings = 4
	var arrays := ball.get_mesh_arrays()
	var verts: PackedVector3Array = arrays[Mesh.ARRAY_VERTEX]
	var index: PackedInt32Array = arrays[Mesh.ARRAY_INDEX]
	var moved := {}  # (a corner shared by faces must move once, or the rock comes apart)
	var st := SurfaceTool.new()
	st.begin(Mesh.PRIMITIVE_TRIANGLES)
	st.set_smooth_group(-1)
	for i in index:
		var key := Vector3i((verts[i] * 100.0).round())
		if not moved.has(key):
			moved[key] = verts[i] * size * rng.randf_range(0.72, 1.25)
		st.add_vertex(moved[key])
	st.generate_normals()
	return st.commit()


static func _rocks(root: Node3D, rng: RandomNumberGenerator, at: Vector2, ground: Callable, n: int, r: float, size: float, color: Color) -> void:
	var mat := _stuff(color)
	for i in n:
		var p := at + Vector2.from_angle(TAU * i / n + rng.randf() * 0.4) * r * rng.randf_range(0.85, 1.15)
		var s := size * rng.randf_range(0.6, 1.3)
		_put(root, _rock(rng, Vector3(s, s * 0.75, s)), mat, _on(p, ground, s * 0.25), Vector3(0, rng.randf() * TAU, 0))


static func _light(root: Node3D, color: Color, pos: Vector3, reach: float) -> void:
	var lamp := OmniLight3D.new()
	lamp.light_color = color
	lamp.light_energy = 1.4
	lamp.omni_range = reach
	lamp.position = pos
	root.add_child(lamp)


## Small bright motes drifting up (or, with `fall`, rain coming down) from a disc.
static func _motes(root: Node3D, color: Color, pos: Vector3, spread: float, n: int, speed: float, life: float, size: Vector3) -> void:
	var bit := BoxMesh.new()
	bit.size = size
	bit.material = _mat(color)
	var p := CPUParticles3D.new()
	p.mesh = bit
	p.amount = n
	p.lifetime = life
	p.preprocess = life
	p.emission_shape = CPUParticles3D.EMISSION_SHAPE_BOX
	p.emission_box_extents = Vector3(spread, 0.2, spread)
	p.direction = Vector3.UP if speed > 0.0 else Vector3.DOWN
	p.spread = 4.0
	p.gravity = Vector3.ZERO
	p.initial_velocity_min = absf(speed) * 0.7
	p.initial_velocity_max = absf(speed)
	p.cast_shadow = GeometryInstance3D.SHADOW_CASTING_SETTING_OFF
	p.position = pos
	root.add_child(p)


static func _crater(root: Node3D, rng: RandomNumberGenerator, at: Vector2, ground: Callable) -> void:
	root.add_child(_band(at, 0.0, 4.2, ground, Color(0.72, 0.76, 0.86, 0.45), 0.04))
	root.add_child(_band(at, 0.0, 2.9, ground, Color(0.3, 0.33, 0.42), 0.06))
	root.add_child(_band(at, 0.0, 1.9, ground, Color(0.75, 0.85, 1.0, 0.7), 0.08))
	_rocks(root, rng, at, ground, 15, 3.1, 0.65, Color(0.6, 0.62, 0.68))  # the thrown-up rim
	var pale := _stuff(Color(0.86, 0.88, 0.94), "stone", 0.15)
	var shine := _stuff(Color(0.7, 0.84, 1.0), "stone", 0.8)
	_put(root, _rock(rng, Vector3(1.45, 1.2, 1.35)), pale, _on(at, ground, 0.85), Vector3(0.2, 0.7, 0.15))
	for i in 7:  # moonlight showing through its cracks
		var d := Vector3(cos(i * 2.4), 0.25 + 0.6 * float(i % 3) * 0.5, sin(i * 2.4)).normalized()
		_put(root, _rock(rng, Vector3.ONE * 0.42), shine, _on(at, ground, 0.85) + d * Vector3(1.2, 1.0, 1.15))
	_light(root, Color(0.75, 0.85, 1.0), _on(at, ground, 2.8), 10.0)
	_motes(root, Color(0.85, 0.92, 1.0), _on(at, ground, 0.6), 1.6, 30, 2.2, 2.0, Vector3.ONE * 0.13)


static func _den(root: Node3D, rng: RandomNumberGenerator, at: Vector2, ground: Callable) -> void:
	root.add_child(_band(at, 0.0, 3.4, ground, Color(0.33, 0.24, 0.16, 0.85), 0.05))
	var rock := _stuff(Color(0.45, 0.42, 0.4))
	for spot in [[Vector2(-1.3, -1.0), 1.4], [Vector2(1.2, -1.2), 1.2], [Vector2(-0.1, -1.8), 1.7]]:
		var s: float = spot[1]
		_put(root, _rock(rng, Vector3(s, s * 0.9, s)), rock, _on(at + spot[0], ground, s * 0.4), Vector3(0, rng.randf() * TAU, 0))
	var mouth := SphereMesh.new()  # the hole under the rocks
	mouth.radius = 0.8
	mouth.height = 1.3
	_put(root, mouth, _mat(Color(0.05, 0.04, 0.04)), _on(at + Vector2(0, -0.6), ground, 0.15))
	var bone := CapsuleMesh.new()
	bone.radius = 0.09
	bone.height = 1.0
	var white := _stuff(Color(0.93, 0.9, 0.8), "cloth")
	for i in 10:
		var p := at + Vector2(rng.randf_range(-2.4, 2.4), rng.randf_range(0.2, 2.6))
		_put(root, bone, white, _on(p, ground, 0.12), Vector3(PI / 2.0, rng.randf() * TAU, 0))


static func _storm(root: Node3D, rng: RandomNumberGenerator, at: Vector2, ground: Callable) -> void:
	root.add_child(_band(at, 6.6, 7.0, ground, Color(0.9, 0.95, 1.0, 0.55), 0.1))  # surf
	root.add_child(_band(at, 8.4, 8.7, ground, Color(0.9, 0.95, 1.0, 0.35), 0.1))
	var cloud := _mat(Color(0.2, 0.23, 0.3, 0.5))  # thin enough to see and click the port through
	var puff := SphereMesh.new()
	puff.radius = 1.0
	puff.height = 2.0
	puff.radial_segments = 12
	puff.rings = 6
	for i in 9:
		var p := at + Vector2.from_angle(TAU * i / 9.0 + rng.randf()) * (0.0 if i == 0 else rng.randf_range(3.0, 6.0))
		var s := rng.randf_range(1.8, 2.8)
		var c := _put(root, puff, cloud, _on(p, ground, 9.0 + rng.randf()))
		c.scale = Vector3(s, s * 0.4, s)
		c.cast_shadow = GeometryInstance3D.SHADOW_CASTING_SETTING_OFF
	_motes(root, Color(0.75, 0.85, 1.0, 0.7), _on(at, ground, 8.0), 5.5, 140, -14.0, 0.6, Vector3(0.05, 1.0, 0.05))


static func _fair(root: Node3D, at: Vector2, ground: Callable) -> void:
	var post := CylinderMesh.new()
	post.top_radius = 0.09
	post.bottom_radius = 0.09
	post.height = 2.2
	var wood := _stuff(Color(0.5, 0.34, 0.2), "wood")
	var roof := PrismMesh.new()
	roof.size = Vector3(2.6, 0.8, 1.9)
	var crate := BoxMesh.new()
	crate.size = Vector3(1.8, 0.8, 0.8)
	var colours := [Color(0.93, 0.3, 0.22), Color(1.0, 0.78, 0.2), Color(0.28, 0.55, 0.95)]
	for i in 6:
		var turn := TAU * (i + 0.5) / 6.0
		var stall := Node3D.new()
		stall.position = _on(at + Vector2.from_angle(turn) * 7.5, ground)
		stall.rotation.y = -turn + PI / 2.0
		root.add_child(stall)
		for x in [-1.1, 1.1]:
			for z in [-0.7, 0.7]:
				_put(stall, post, wood, Vector3(x, 1.1, z))
		_put(stall, roof, _stuff(colours[i % 3], "cloth"), Vector3(0, 2.6, 0))
		_put(stall, crate, wood, Vector3(0, 0.4, 0))


static func _mat(color: Color) -> StandardMaterial3D:
	var m := StandardMaterial3D.new()
	m.shading_mode = BaseMaterial3D.SHADING_MODE_UNSHADED
	m.albedo_color = color
	m.cull_mode = BaseMaterial3D.CULL_DISABLED
	if color.a < 1.0:
		m.transparency = BaseMaterial3D.TRANSPARENCY_ALPHA
	return m


static func _one(mesh: Mesh, color: Color, pos: Vector3) -> MeshInstance3D:
	var mi := MeshInstance3D.new()
	mi.mesh = mesh
	mi.material_override = _mat(color)
	mi.cast_shadow = GeometryInstance3D.SHADOW_CASTING_SETTING_OFF
	mi.position = pos
	return mi


## A flat band between radii r0 and r1 that lies on the terrain.
static func _band(at: Vector2, r0: float, r1: float, ground: Callable, color: Color, lift: float) -> MeshInstance3D:
	var verts := PackedVector3Array()
	for i in SEGMENTS + 1:
		var dir := Vector2.from_angle(TAU * i / SEGMENTS)
		for r in [r0, r1]:
			var p: Vector2 = at + dir * r
			verts.append(Vector3(p.x, float(ground.call(p.x, p.y)) + lift, p.y))
	var arrays := []
	arrays.resize(Mesh.ARRAY_MAX)
	arrays[Mesh.ARRAY_VERTEX] = verts
	var mesh := ArrayMesh.new()
	mesh.add_surface_from_arrays(Mesh.PRIMITIVE_TRIANGLE_STRIP, arrays)
	return _one(mesh, color, Vector3.ZERO)
