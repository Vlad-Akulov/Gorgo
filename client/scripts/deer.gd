extends Object
## What a world event puts on the map (schema.h): Artemis' golden deer, Pandora's jar and Ares' bronze bull, which are
## drawn over a beast's model, and the treasures that are carried about.

const KIND := 13  # kWireHind; then the jar and the bull
const JAR := 14
const BULL := 15
static var _paints := {}


static func paint(color: Color, glow := 0.4) -> StandardMaterial3D:
	if not _paints.has(color):
		var m := StandardMaterial3D.new()
		m.albedo_color = color
		m.metallic = 0.7
		m.roughness = 0.35
		m.emission_enabled = true
		m.emission = color
		m.emission_energy_multiplier = glow
		_paints[color] = m
	return _paints[color]


static func gold() -> StandardMaterial3D:
	return paint(Color(1.0, 0.75, 0.18), 0.6)


static func _part(on: Node3D, mesh: Mesh, mat: Material, at: Vector3, tilt := Vector3.ZERO) -> void:
	var mi := MeshInstance3D.new()
	mi.mesh = mesh
	mi.material_override = mat
	mi.position = at
	mi.rotation = tilt
	mi.set_meta("added", true)
	on.add_child(mi)


static func _cone(top: float, bottom: float, height: float) -> CylinderMesh:
	var m := CylinderMesh.new()
	m.top_radius = top
	m.bottom_radius = bottom
	m.height = height
	m.radial_segments = 10
	return m


static func _ball(radius: float, height: float) -> SphereMesh:
	var m := SphereMesh.new()
	m.radius = radius
	m.height = height
	m.radial_segments = 12
	m.rings = 6
	return m


## Every frame is fine: parts of the model are made after it is, and what is added is added only once.
static func dress(model: Node3D, kind: int) -> void:
	for m: GeometryInstance3D in model.find_children("*", "GeometryInstance3D", true, false):
		if m.has_meta("added"):
			continue
		if kind == JAR:
			m.visible = false
		elif kind == KIND:
			m.material_override = gold()
		else:
			m.material_override = paint(Color(0.62, 0.34, 0.14), 0.25)
	if model.has_meta("dressed"):
		return
	model.set_meta("dressed", true)
	if kind == JAR:
		var clay := paint(Color(0.75, 0.32, 0.18), 0.15)
		var dark := paint(Color(0.12, 0.08, 0.1), 0.0)
		_part(model, _ball(0.95, 2.1), clay, Vector3(0, 1.05, 0))
		_part(model, _cone(0.55, 0.45, 0.6), clay, Vector3(0, 2.3, 0))
		_part(model, _cone(0.62, 0.62, 0.14), gold(), Vector3(0, 2.66, 0))
		_part(model, _cone(0.97, 0.97, 0.22), dark, Vector3(0, 1.1, 0))
		for side in [-1.0, 1.0]:
			_part(model, _cone(0.09, 0.09, 0.9), dark, Vector3(side * 0.82, 2.0, 0), Vector3(0, 0, side * 0.6))
		return
	var tines: Array = [[Vector3(0.22, 1.75, 0.75), 0.9, 0.5], [Vector3(0.42, 2.05, 0.7), 0.55, 1.1], [Vector3(0.3, 2.15, 0.95), 0.5, -0.1]]
	if kind == BULL:
		tines = [[Vector3(0.5, 1.9, 1.05), 1.0, 1.25], [Vector3(0.95, 2.25, 1.05), 0.6, 0.15]]
	for side in [-1.0, 1.0]:
		for tine in tines:
			var horn := _cone(0.02, 0.16 if kind == BULL else 0.07, tine[1])
			_part(model, horn, gold(), tine[0] * Vector3(side, 1.0, 1.0), Vector3(0, 0, -side * float(tine[2])))


## A treasure to carry (kObjTreasure): 1 the Golden Fleece, 2 Zeus' thunderbolt, 3 Eris' apple.
static func treasure(kind: int) -> Node3D:
	var root := Node3D.new()
	var held := Node3D.new()
	held.name = "held"
	root.add_child(held)
	if kind == 1:
		_part(held, _ball(0.55, 0.55), gold(), Vector3(0, 0.3, 0))
		for i in 7:
			_part(held, _ball(0.24, 0.4), gold(), Vector3(cos(i * 0.9) * 0.5, 0.25, sin(i * 0.9) * 0.4))
		_part(held, _ball(0.22, 0.4), gold(), Vector3(0, 0.45, 0.6))
	elif kind == 2:
		var blue := paint(Color(0.65, 0.85, 1.0), 1.6)
		for i in 4:
			_part(held, _cone(0.02 if i == 0 else 0.11, 0.11, 0.55), blue, Vector3(0.18 if i % 2 == 0 else -0.18, 0.3 + 0.42 * i, 0), Vector3(0, 0, 0.7 if i % 2 == 0 else -0.7))
	else:
		_part(held, _ball(0.38, 0.72), gold(), Vector3(0, 0.5, 0))
		_part(held, _cone(0.03, 0.04, 0.3), paint(Color(0.35, 0.22, 0.1), 0.0), Vector3(0.04, 0.95, 0), Vector3(0, 0, -0.3))
	# A tall shaft of light, to be found from across the field.
	var shaft := StandardMaterial3D.new()
	shaft.albedo_color = Color(1.0, 0.9, 0.45, 0.22)
	shaft.transparency = BaseMaterial3D.TRANSPARENCY_ALPHA
	shaft.shading_mode = BaseMaterial3D.SHADING_MODE_UNSHADED
	_part(root, _cone(0.25, 0.25, 14.0), shaft, Vector3(0, 8.0, 0))
	return root
