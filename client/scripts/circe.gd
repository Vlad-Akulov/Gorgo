extends Node3D
## Circe's draught (world_events.h): while it holds, everyone above ground is drawn as a pig. Each pig wears a band in
## its side's colour, so a player can still tell their own apart. This node is one pig; the statics say when to use it.

const KIND := 15
const PIGS_S := 20.0  # WorldEventConfig::pigs_s: the last this-many seconds of the event are the change itself
const NAME := "CircePig"
const PINK := Color(0.93, 0.6, 0.62)
const DARK := Color(0.72, 0.4, 0.45)

var _legs: Array[Node3D] = []
var _last := Vector3.INF
var _phase := 0.0


static func active(w: Dictionary) -> bool:
	for row in w.get("objectives", []):
		if int(row[1]) == 12 and int(row[5]) == KIND:
			return float(row[6]) <= PIGS_S
	return false


## The collar for a unit's owner (a hero's is red).
static func band(owner: int) -> Color:
	if owner == Models.ATHENS_PLAYER:
		return Models.ATHENS_COLOR
	if owner == Models.MERCHANT_PLAYER:
		return Models.MERCHANT_COLOR
	return Color(0.5, 0.25, 0.65)


## Puts `holder` into or out of pig shape. `models` are hidden while the pig stands in for them.
static func dress(holder: Node3D, models: Array, pig: bool, collar: Color) -> void:
	var have := holder.get_node_or_null(NAME)
	if pig == (have != null):
		return
	if pig:
		var script: GDScript = load("res://scripts/circe.gd")
		var it: Node3D = script.new()
		it.name = NAME
		it.call("build", collar)
		holder.add_child(it)
	else:
		holder.remove_child(have)
		have.queue_free()
	for model: Node3D in models:
		model.visible = not pig


func _paint(c: Color) -> StandardMaterial3D:
	var m := StandardMaterial3D.new()
	m.albedo_color = c
	m.roughness = 0.9
	return m


func _add(mesh: Mesh, c: Color, at: Vector3, parent: Node3D = self) -> MeshInstance3D:
	var part := MeshInstance3D.new()
	part.mesh = mesh
	part.material_override = _paint(c)
	part.position = at
	parent.add_child(part)
	return part


func _ball(r: float) -> SphereMesh:
	var s := SphereMesh.new()
	s.radius = r
	s.height = r * 2.0
	s.radial_segments = 12
	s.rings = 6
	return s


func _tube(top: float, bottom: float, high: float) -> CylinderMesh:
	var c := CylinderMesh.new()
	c.top_radius = top
	c.bottom_radius = bottom
	c.height = high
	c.radial_segments = 8
	return c


## The model faces -Z, as every unit's does.
func build(band: Color) -> void:
	var body := _add(_ball(0.45), PINK, Vector3(0, 0.62, 0.05))
	body.scale = Vector3(0.95, 0.9, 1.45)
	var collar := _add(_tube(0.34, 0.34, 0.14), band, Vector3(0, 0.68, -0.45))
	collar.rotation.x = PI / 2.0
	_add(_ball(0.28), PINK, Vector3(0, 0.76, -0.66))
	var snout := _add(_tube(0.11, 0.13, 0.18), DARK, Vector3(0, 0.71, -0.94))
	snout.rotation.x = PI / 2.0
	for side: float in [-1.0, 1.0]:
		var ear := _add(_tube(0.0, 0.1, 0.22), DARK, Vector3(0.17 * side, 1.03, -0.62))
		ear.rotation.z = -0.5 * side
		_add(_ball(0.035), Color(0.1, 0.05, 0.05), Vector3(0.11 * side, 0.85, -0.91))
		for end: float in [-0.35, 0.45]:
			var hip := Node3D.new()
			hip.position = Vector3(0.24 * side, 0.42, end)
			add_child(hip)
			_add(_tube(0.11, 0.08, 0.42), PINK, Vector3(0, -0.21, 0), hip)
			_legs.append(hip)
	var tail := TorusMesh.new()
	tail.inner_radius = 0.06
	tail.outer_radius = 0.13
	var curl := _add(tail, DARK, Vector3(0, 0.75, 0.74))
	curl.rotation.z = PI / 2.0


## The legs trot when the pig is being moved.
func _process(dt: float) -> void:
	var here := global_position
	var speed := 0.0 if _last == Vector3.INF or dt <= 0.0 else Vector2(here.x - _last.x, here.z - _last.z).length() / dt
	_last = here
	var swing := 0.0
	if speed > 0.4:
		_phase += dt * 14.0
		swing = sin(_phase) * 0.6
	for i in _legs.size():
		_legs[i].rotation.x = swing if i in [0, 3] else -swing
