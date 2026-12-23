## What marks a world event's place to hold (world_events.h): the thing itself (a vein, wheat, a spring, a sanded
## arena) inside a thin ring that is exactly as wide as what counts. Nothing here is solid, so it is kept low.

const RADIUS := 8.0  # WorldEventConfig::site_radius
const SEGMENTS := 64


static func build(kind: int, at: Vector2, ground: Callable, ring: Color) -> Node3D:
	var root := Node3D.new()
	var rng := RandomNumberGenerator.new()
	rng.seed = int(at.x * 13.0 + at.y * 7.0) + kind
	root.add_child(_band(at, RADIUS - 0.14, RADIUS, ground, Color(ring, 0.65), 0.12))
	match kind:
		4:  # an adamant vein: broken rock with pale crystals standing in it
			root.add_child(_band(at, 0.0, 2.1, ground, Color(0.22, 0.2, 0.24), 0.05))
			var shard := CylinderMesh.new()
			shard.top_radius = 0.0
			shard.bottom_radius = 0.2
			shard.height = 1.0
			shard.radial_segments = 5
			_scatter(root, rng, at, ground, shard, Color(0.6, 0.95, 1.0), 16, 1.7, Vector2(0.45, 1.1), 0.4, 0.5)
		7:  # a spring: a pool with stones round it
			root.add_child(_band(at, 0.0, 2.4, ground, Color(0.25, 0.75, 0.85, 0.85), 0.08))
			root.add_child(_band(at, 1.3, 1.45, ground, Color(0.8, 1.0, 1.0, 0.7), 0.1))
			var stone := SphereMesh.new()
			stone.radius = 0.28
			stone.height = 0.4
			stone.radial_segments = 6
			stone.rings = 3
			for i in 14:
				var p := at + Vector2.from_angle(TAU * i / 14.0) * 2.55
				root.add_child(_one(stone, Color(0.62, 0.64, 0.62), Vector3(p.x, float(ground.call(p.x, p.y)) + 0.1, p.y)))
		9:  # a golden field: standing wheat
			var stalk := CylinderMesh.new()
			stalk.top_radius = 0.09
			stalk.bottom_radius = 0.02
			stalk.height = 1.0
			stalk.radial_segments = 4
			_scatter(root, rng, at, ground, stalk, Color(0.95, 0.76, 0.22), 420, RADIUS - 0.8, Vector2(0.45, 0.75), 0.18, 0.15)
		11:  # an arena: a sanded floor inside a second line
			root.add_child(_band(at, 0.0, RADIUS - 0.5, ground, Color(0.85, 0.66, 0.42, 0.55), 0.06))
			root.add_child(_band(at, 3.0, 3.14, ground, Color(0.55, 0.16, 0.1, 0.8), 0.09))
	return root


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


## Many of one thing inside `spread`, each its own height (a unit-high mesh is stretched) and lean.
static func _scatter(root: Node3D, rng: RandomNumberGenerator, at: Vector2, ground: Callable, mesh: Mesh, color: Color, n: int, spread: float,
		high: Vector2, lean: float, spin: float) -> void:
	var many := MultiMesh.new()
	many.transform_format = MultiMesh.TRANSFORM_3D
	many.mesh = mesh
	many.instance_count = n
	for i in n:
		var p := at + Vector2.from_angle(rng.randf() * TAU) * sqrt(rng.randf()) * spread
		var h := rng.randf_range(high.x, high.y)
		var b := Basis(Vector3.UP, rng.randf() * TAU) * Basis(Vector3.RIGHT, rng.randf_range(-lean, lean))
		b = b.scaled_local(Vector3(1.0 + rng.randf() * spin, h, 1.0 + rng.randf() * spin))
		many.set_instance_transform(i, Transform3D(b, Vector3(p.x, float(ground.call(p.x, p.y)) + h * 0.45, p.y)))
	var mm := MultiMeshInstance3D.new()
	mm.multimesh = many
	mm.material_override = _mat(color)
	mm.cast_shadow = GeometryInstance3D.SHADOW_CASTING_SETTING_OFF
	root.add_child(mm)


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
