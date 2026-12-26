extends Node3D
## Corinth's caravan: a chariot behind one horse, put together from plain shapes so that its wheels can spin and its legs
## can gallop (stiffly: it is meant to look a bit silly). Faces -z, like every unit. UnitAnim calls pose() each frame.

const WOOD := Color(0.55, 0.36, 0.18)
const BRONZE := Color(0.78, 0.58, 0.24)
const HIDE := Color(0.42, 0.24, 0.12)
const MANE := Color(0.14, 0.09, 0.06)
const PAINT := Color(0.5, 0.72, 0.28)  # Models.MERCHANT_COLOR: Corinth's green

var _wheels: Array[Node3D] = []
var _legs: Array[Node3D] = []
var _horse: Node3D
var _car: Node3D


func _init() -> void:
	_horse = Node3D.new()
	_horse.position = Vector3(0, 0, -1.15)
	add_child(_horse)
	_box(_horse, Vector3(0.5, 0.55, 1.15), Vector3(0, 1.0, 0), HIDE)
	_box(_horse, Vector3(0.28, 0.7, 0.3), Vector3(0, 1.42, -0.55), HIDE).rotation.x = -0.5
	_box(_horse, Vector3(0.3, 0.3, 0.6), Vector3(0, 1.72, -0.88), HIDE).rotation.x = 0.25
	_box(_horse, Vector3(0.08, 0.6, 0.45), Vector3(0, 1.62, -0.48), MANE).rotation.x = -0.5
	for x in [-0.1, 0.1]:
		_box(_horse, Vector3(0.07, 0.2, 0.07), Vector3(x, 1.96, -0.74), HIDE)
	_box(_horse, Vector3(0.14, 0.6, 0.14), Vector3(0, 0.95, 0.68), MANE).rotation.x = 0.6
	_box(_horse, Vector3(0.54, 0.08, 0.5), Vector3(0, 1.3, 0.05), PAINT)  # a saddle cloth in the counter's colour
	for leg: Array in [[-0.17, -0.45], [0.17, -0.45], [-0.17, 0.45], [0.17, 0.45]]:
		var hip := Node3D.new()
		hip.position = Vector3(leg[0], 0.8, leg[1])
		_horse.add_child(hip)
		_box(hip, Vector3(0.14, 0.78, 0.16), Vector3(0, -0.39, 0), HIDE)
		_box(hip, Vector3(0.17, 0.12, 0.2), Vector3(0, -0.76, 0), MANE)
		_legs.append(hip)
	_car = Node3D.new()
	_car.position = Vector3(0, 0, 0.6)
	add_child(_car)
	_box(_car, Vector3(1.0, 0.1, 0.9), Vector3(0, 0.62, 0), WOOD)
	_box(_car, Vector3(1.0, 0.6, 0.08), Vector3(0, 0.97, -0.45), PAINT)
	_box(_car, Vector3(1.06, 0.08, 0.12), Vector3(0, 1.29, -0.45), BRONZE)
	for x in [-0.5, 0.5]:
		_box(_car, Vector3(0.08, 0.42, 0.75), Vector3(x, 0.88, -0.05), PAINT)
		_box(_car, Vector3(0.12, 0.08, 0.8), Vector3(x, 1.1, -0.05), BRONZE)
	_box(_car, Vector3(0.09, 0.09, 1.5), Vector3(0, 0.72, -0.95), WOOD)  # the pole to the horse
	_box(_car, Vector3(1.55, 0.09, 0.09), Vector3(0, 0.5, 0.1), MANE)  # the axle
	for x in [-0.72, 0.72]:
		var wheel := Node3D.new()
		wheel.position = Vector3(x, 0.5, 0.1)
		_car.add_child(wheel)
		var rim := MeshInstance3D.new()
		var torus := TorusMesh.new()
		torus.outer_radius = 0.52
		torus.inner_radius = 0.41
		torus.rings = 14
		torus.ring_segments = 6
		rim.mesh = torus
		rim.rotation.z = PI * 0.5
		rim.material_override = _paint(BRONZE)
		wheel.add_child(rim)
		for i in 3:
			_box(wheel, Vector3(0.07, 0.86, 0.07), Vector3.ZERO, WOOD).rotation.x = i * PI / 3.0
		_wheels.append(wheel)


static func _paint(c: Color) -> StandardMaterial3D:
	var m := StandardMaterial3D.new()
	m.albedo_color = c
	m.roughness = 0.9
	return m


static func _box(to: Node3D, size: Vector3, at: Vector3, c: Color) -> MeshInstance3D:
	var mi := MeshInstance3D.new()
	var b := BoxMesh.new()
	b.size = size
	mi.mesh = b
	mi.position = at
	mi.material_override = _paint(c)
	to.add_child(mi)
	return mi


## The man at the reins (any unit model), standing in the car.
func board(driver: Node3D) -> void:
	driver.position = Vector3(0, 0.66, 0.05)
	driver.scale = Vector3.ONE * 0.8
	_car.add_child(driver)


func pose(t: float, _ph: float, walk: float, charge: float, _wind: float, _strike: float, hit: float, fall: float, _ready: bool) -> void:
	var go := clampf(maxf(walk, charge), 0.0, 1.0)
	var beat := t * TAU * 3.2  # a gallop: front legs together, hind legs half a beat behind
	for i in _legs.size():
		_legs[i].rotation.x = sin(beat + (PI if i >= 2 else 0.0) + (i % 2) * 0.5) * 0.85 * go
	if go > 0.05:
		for w in _wheels:
			w.rotation.x = -t * 22.0
	_horse.position.y = absf(sin(beat)) * 0.16 * go
	_horse.rotation.x = sin(beat) * 0.09 * go
	_car.position.y = absf(sin(beat * 1.7)) * 0.09 * go  # the car rattles along behind
	_car.rotation.z = sin(beat * 0.9) * 0.06 * go + hit * 0.25
	rotation.z = fall * PI * 0.5  # over it goes
	position.y = fall * 0.5
