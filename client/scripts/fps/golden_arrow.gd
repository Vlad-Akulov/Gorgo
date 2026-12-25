extends Node3D
## Apollo's golden arrow, which guided Abaris: the Spartan raises it in his off hand (R) and it swings toward where he
## is being sent (sites.gd). It tells the way and nothing else, and it is something he holds, not a mark on the screen.

const HOLD := Vector3(-0.2, -0.2, -0.62)
const LOWERED := Vector3(-0.3, -0.62, -0.55)
const GOLD := Color(1.0, 0.78, 0.25)

var _needle := Node3D.new()  # turns; its parent is tipped toward the eye so that the turning can be read
var _up := 0.0
var _turn := 0.0


func _init() -> void:
	var rest := Node3D.new()
	rest.rotation.x = 0.55
	add_child(rest)
	rest.add_child(_needle)
	var shaft := CylinderMesh.new()
	shaft.top_radius = 0.008
	shaft.bottom_radius = 0.008
	shaft.height = 0.36
	_gold(_needle, shaft, Vector3.ZERO)
	var head := CylinderMesh.new()
	head.top_radius = 0.0
	head.bottom_radius = 0.038
	head.height = 0.1
	_gold(_needle, head, Vector3(0, 0, -0.23))
	for side: float in [-1.0, 1.0]:  # the fletching, which tells the tail from the head
		var feather := BoxMesh.new()
		feather.size = Vector3(0.03, 0.004, 0.09)
		var f := _piece(_needle, feather, Vector3(side * 0.018, 0, 0.16), Color(0.96, 0.93, 0.85), 0.25)
		f.rotation.y = side * 0.25
	# the open hand it lies over, and the forearm running back out of the view
	var palm := BoxMesh.new()
	palm.size = Vector3(0.085, 0.03, 0.1)
	_piece(self, palm, Vector3(0, -0.075, 0.02), WeaponView.SKIN, 0.0)
	var elbow := Vector3(-0.14, -0.32, 0.36)
	var limb := BoxMesh.new()
	limb.size = Vector3(0.06, 0.06, elbow.length())
	var arm := _piece(self, limb, Vector3(0, -0.075, 0.02) + elbow * 0.5, WeaponView.SKIN, 0.0)
	arm.basis = Basis.looking_at(elbow.normalized(), Vector3.UP)
	visible = false
	position = LOWERED


func _gold(on: Node3D, mesh: Mesh, at: Vector3) -> void:
	var m := _piece(on, mesh, at, GOLD, 0.7)
	if mesh is CylinderMesh:
		m.rotation.x = -PI / 2.0  # the cylinder's top points ahead


func _piece(on: Node3D, mesh: Mesh, at: Vector3, color: Color, glow: float) -> MeshInstance3D:
	var m := FpsModels.part(mesh, color, at, glow)
	m.cast_shadow = GeometryInstance3D.SHADOW_CASTING_SETTING_OFF
	on.add_child(m)
	return m


## Each frame: up while `wanted`, turning toward `bearing` (radians clockwise from dead ahead).
func point(wanted: bool, bearing: float, dt: float) -> void:
	if wanted and _up <= 0.0:
		_turn = bearing
	_up = move_toward(_up, 1.0 if wanted else 0.0, dt * 6.0)
	visible = _up > 0.0
	position = LOWERED.lerp(HOLD, _up)
	_turn = lerp_angle(_turn, bearing, 1.0 - exp(-dt * 8.0))
	_needle.rotation.y = -_turn


func raised() -> bool:
	return visible
