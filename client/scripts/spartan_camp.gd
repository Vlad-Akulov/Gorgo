extends RefCounted
## The Spartan's camp round the spot he starts on: tents, a tall red standard, a fire and his arms. What blocks is
## PART(28) in game/include/gorgo/game/shapes.inc: move a piece here and move it there (test_hitboxes.gd checks).
## Built with +z as the camp's back; `turn` it about for a start on the north side of the map.

const RED := Color("b4202a")
const DARK_RED := Color("6e141b")
const BRONZE := Color("c8913c")
const WOOD := Color("6b4a2c")
const CANVAS := Color("e8dcc0")
const EARTH := Color("9c7f55")

static func turned(start: Vector2, world_height: float) -> bool:
	return start.y < world_height * 0.5

## `ground` gives the height under a point (x, z); without one the ground is flat.
static func build(at: Vector2, turn_about: bool, ground := Callable()) -> Node3D:
	var root := Node3D.new()
	root.name = "SpartanCamp"
	var base := _height(ground, at)
	root.position = Vector3(at.x, base, at.y)
	root.rotation.y = PI if turn_about else 0.0
	var turn := -1.0 if turn_about else 1.0
	var spot := func(x: float, z: float) -> Vector3:
		return Vector3(x, _height(ground, at + Vector2(x, z) * turn) - base, z)
	_tent(root, spot.call(0.0, 9.0), Vector2(3.0, 2.5), RED, DARK_RED)
	_tent(root, spot.call(-8.5, 3.0), Vector2(1.8, 2.2), CANVAS, RED)
	_tent(root, spot.call(8.5, 3.0), Vector2(1.8, 2.2), CANVAS, RED)
	_standard(root, spot.call(5.5, 7.0))
	_fire(root, spot.call(-5.0, 8.0))
	_shields(root, spot.call(8.5, -3.0))
	_spears(root, spot.call(-8.5, -3.0))
	if ground.is_valid():
		root.add_child(_earth(at, base, turn, ground))
	return root

static func _height(ground: Callable, p: Vector2) -> float:
	return float(ground.call(p.x, p.y)) if ground.is_valid() else 0.0

static func _mat(color: Color) -> StandardMaterial3D:
	var m := StandardMaterial3D.new()
	m.albedo_color = color
	m.roughness = 0.9
	return m

static func _put(parent: Node3D, mesh: Mesh, color: Color, pos: Vector3, rot := Vector3.ZERO) -> MeshInstance3D:
	var mi := MeshInstance3D.new()
	mi.mesh = mesh
	mi.material_override = _mat(color)
	mi.position = pos
	mi.rotation = rot
	parent.add_child(mi)
	return mi

static func _box(parent: Node3D, size: Vector3, color: Color, pos: Vector3, rot := Vector3.ZERO) -> MeshInstance3D:
	var b := BoxMesh.new()
	b.size = size
	return _put(parent, b, color, pos, rot)

static func _rod(parent: Node3D, radius: float, length: float, color: Color, pos: Vector3, rot := Vector3.ZERO) -> MeshInstance3D:
	var c := CylinderMesh.new()
	c.top_radius = radius
	c.bottom_radius = radius
	c.height = length
	c.radial_segments = 8
	return _put(parent, c, color, pos, rot)

## Upright cloth walls under a ridge roof, its door to the front (-z).
static func _tent(root: Node3D, pos: Vector3, half: Vector2, cloth: Color, trim: Color) -> void:
	var wall := 1.8
	_box(root, Vector3(half.x * 2.0, wall, half.y * 2.0), cloth, pos + Vector3(0, wall * 0.5, 0))
	var roof := PrismMesh.new()
	roof.size = Vector3(half.x * 2.0 + 0.3, half.x * 1.1, half.y * 2.0 + 0.3)
	_put(root, roof, trim, pos + Vector3(0, wall + roof.size.y * 0.5, 0))
	_box(root, Vector3(half.x * 0.7, 1.45, 0.06), Color("2c1a12"), pos + Vector3(0, 0.72, -half.y - 0.02))
	_rod(root, 0.09, half.y * 2.0 + 0.7, BRONZE, pos + Vector3(0, wall + roof.size.y, 0), Vector3(PI * 0.5, 0, 0))

## A tall pole with a red cloth and a bronze lambda on both faces: the thing seen from across the field.
static func _standard(root: Node3D, pos: Vector3) -> void:
	_rod(root, 0.22, 11.0, WOOD, pos + Vector3(0, 5.5, 0))
	var ball := SphereMesh.new()
	ball.radius = 0.45
	ball.height = 0.9
	_put(root, ball, BRONZE, pos + Vector3(0, 11.2, 0))
	_box(root, Vector3(3.6, 0.18, 0.18), WOOD, pos + Vector3(-1.7, 10.4, 0))
	_box(root, Vector3(3.2, 3.8, 0.1), RED, pos + Vector3(-1.85, 8.4, 0))
	for face: float in [-0.1, 0.1]:
		for side: float in [-1.0, 1.0]:
			_box(root, Vector3(0.45, 2.9, 0.08), CANVAS, pos + Vector3(-1.85 + side * 0.6, 8.3, face), Vector3(0, 0, side * 0.42))

static func _fire(root: Node3D, pos: Vector3) -> void:
	for i in 8:
		var a := TAU * i / 8.0
		_box(root, Vector3(0.45, 0.6, 0.45), Color("8d877c"), pos + Vector3(cos(a) * 0.55, 0.3, sin(a) * 0.55), Vector3(0, -a, 0))
	for i in 3:
		_rod(root, 0.12, 1.2, WOOD, pos + Vector3(0, 0.45, 0), Vector3(PI * 0.42, TAU * i / 3.0, 0))
	for i in 3:
		var flame := CylinderMesh.new()
		flame.top_radius = 0.0
		flame.bottom_radius = 0.42 - 0.1 * i
		flame.height = 1.5 - 0.3 * i
		flame.radial_segments = 6
		var mi := _put(root, flame, Color("ff7a14").lerp(Color("ffe070"), i * 0.45), pos + Vector3(0.1 * (i - 1), 0.5 + flame.height * 0.5, 0.08 * i))
		(mi.material_override as StandardMaterial3D).shading_mode = BaseMaterial3D.SHADING_MODE_UNSHADED
	var light := OmniLight3D.new()
	light.light_color = Color("ff9a3c")
	light.omni_range = 9.0
	light.light_energy = 1.6
	light.position = pos + Vector3(0, 1.6, 0)
	root.add_child(light)

## A rail of round shields, facing out to the side.
static func _shields(root: Node3D, pos: Vector3) -> void:
	_box(root, Vector3(0.15, 0.15, 3.2), WOOD, pos + Vector3(0, 1.25, 0))
	for z: float in [-1.52, 1.52]:
		_box(root, Vector3(0.18, 1.3, 0.16), WOOD, pos + Vector3(0, 0.65, z))
	for z: float in [-1.0, 0.0, 1.0]:
		_rod(root, 0.6, 0.14, BRONZE, pos + Vector3(0, 0.8, z), Vector3(0, 0, PI * 0.5))
		_rod(root, 0.42, 0.18, RED, pos + Vector3(0, 0.8, z), Vector3(0, 0, PI * 0.5))

static func _spears(root: Node3D, pos: Vector3) -> void:
	_box(root, Vector3(2.4, 0.15, 0.2), WOOD, pos + Vector3(0, 1.1, 0))
	for x: float in [-1.12, 1.12]:
		_box(root, Vector3(0.16, 1.2, 0.3), WOOD, pos + Vector3(x, 0.6, 0))
	for x: float in [-0.75, -0.25, 0.25, 0.75]:
		_rod(root, 0.05, 2.8, WOOD, pos + Vector3(x, 1.4, 0))
		var tip := CylinderMesh.new()
		tip.top_radius = 0.0
		tip.bottom_radius = 0.13
		tip.height = 0.4
		_put(root, tip, BRONZE, pos + Vector3(x, 3.0, 0))

## The trodden earth under it all, laid on the ground, so the camp reads as one place from above.
static func _earth(at: Vector2, base: float, turn: float, ground: Callable) -> MeshInstance3D:
	var st := SurfaceTool.new()
	st.begin(Mesh.PRIMITIVE_TRIANGLES)
	st.set_normal(Vector3.UP)
	var rings := 6
	var around := 28
	var point := func(ring: int, i: int) -> Vector3:
		var a := TAU * i / around
		var p := Vector2(cos(a) * 12.0, 3.0 + sin(a) * 10.5) * (float(ring) / rings)
		return Vector3(p.x, _height(ground, at + p * turn) - base + 0.04, p.y)
	for ring in rings:
		for i in around:
			for v: Array in [[ring, i], [ring + 1, i], [ring + 1, i + 1], [ring, i], [ring + 1, i + 1], [ring, i + 1]]:
				st.add_vertex(point.call(v[0], v[1]))
	var mi := MeshInstance3D.new()
	mi.mesh = st.commit()
	var m := _mat(EARTH)
	m.cull_mode = BaseMaterial3D.CULL_DISABLED
	mi.material_override = m
	return mi
