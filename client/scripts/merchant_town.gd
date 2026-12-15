class_name MerchantTown
extends Node3D
## The Corinthian Exchange's trading post: a ring of stalls with striped awnings, a banner pole, crates, and a few merchants
## who idle and sway. Placeholder geometry, one node used by both the Spartan and the Theban view; origin = the shop spot.

const GOLD := Color(0.95, 0.78, 0.3)
const TEAL := Color(0.15, 0.55, 0.6)
const PLUM := Color(0.5, 0.2, 0.5)
const WOOD := Color(0.5, 0.33, 0.18)
const ROBES := [Color(0.6, 0.15, 0.2), Color(0.2, 0.45, 0.6), Color(0.85, 0.7, 0.25), Color(0.45, 0.25, 0.55)]

var _merchants: Array = []
var _t := 0.0

func _mat(c: Color, emissive := 0.0) -> StandardMaterial3D:
	var m := StandardMaterial3D.new()
	m.albedo_color = c
	m.roughness = 0.85
	if emissive > 0.0:
		m.emission_enabled = true
		m.emission = c
		m.emission_energy_multiplier = emissive
	return m

func _part(mesh: Mesh, c: Color, pos: Vector3, emissive := 0.0) -> MeshInstance3D:
	var mi := MeshInstance3D.new()
	mi.mesh = mesh
	mi.material_override = _mat(c, emissive)
	mi.position = pos
	return mi

func _ready() -> void:
	# Banner pole with a gold pennant: visible from far away.
	var pole := CylinderMesh.new()
	pole.top_radius = 0.12
	pole.bottom_radius = 0.18
	pole.height = 9.0
	add_child(_part(pole, WOOD, Vector3(0, 4.5, 0)))
	var flag := BoxMesh.new()
	flag.size = Vector3(0.1, 1.6, 3.0)
	add_child(_part(flag, GOLD, Vector3(0, 8.0, 1.6), 0.6))
	var coin := CylinderMesh.new()
	coin.top_radius = 0.5
	coin.bottom_radius = 0.5
	coin.height = 0.12
	var c := _part(coin, GOLD, Vector3(0, 8.0, 1.7), 1.0)
	c.rotation.z = PI / 2.0
	c.position.x = 0.1
	add_child(c)
	# Stalls on a ring, counters facing the middle.
	for i in 5:
		var a := TAU * float(i) / 5.0 + 0.3
		var stall := Node3D.new()
		stall.position = Vector3(cos(a), 0, sin(a)) * 7.5
		stall.rotation.y = -a - PI / 2.0
		add_child(stall)
		var counter := BoxMesh.new()
		counter.size = Vector3(3.2, 1.0, 1.1)
		stall.add_child(_part(counter, WOOD, Vector3(0, 0.5, 0)))
		for sx in [-1.5, 1.5]:
			var post := CylinderMesh.new()
			post.top_radius = 0.08
			post.bottom_radius = 0.08
			post.height = 2.6
			stall.add_child(_part(post, WOOD, Vector3(sx, 1.3, -0.5)))
		var awning := BoxMesh.new()
		awning.size = Vector3(3.6, 0.15, 2.0)
		var aw := _part(awning, TEAL if i % 2 == 0 else PLUM, Vector3(0, 2.6, -0.2))
		aw.rotation.x = 0.18
		stall.add_child(aw)
		for k in 3:  # goods on the counter
			var g := SphereMesh.new()
			g.radius = 0.2
			g.height = 0.4
			stall.add_child(_part(g, [GOLD, Color(0.8, 0.3, 0.2), Color(0.3, 0.6, 0.3)][k], Vector3(-1.0 + float(k), 1.2, 0.0)))
		# the merchant behind the counter
		var m := Node3D.new()
		m.position = Vector3(0, 0, -1.2)
		var robe := CylinderMesh.new()
		robe.top_radius = 0.3
		robe.bottom_radius = 0.5
		robe.height = 1.4
		m.add_child(_part(robe, ROBES[i % ROBES.size()], Vector3(0, 0.7, 0)))
		var head := SphereMesh.new()
		head.radius = 0.25
		head.height = 0.5
		m.add_child(_part(head, Color(0.8, 0.6, 0.45), Vector3(0, 1.65, 0)))
		var hat := CylinderMesh.new()
		hat.top_radius = 0.2
		hat.bottom_radius = 0.38
		hat.height = 0.2
		m.add_child(_part(hat, ROBES[(i + 2) % ROBES.size()], Vector3(0, 1.95, 0)))
		stall.add_child(m)
		_merchants.append(m)
	# Crates in the middle.
	for i in 4:
		var b := BoxMesh.new()
		b.size = Vector3(0.9, 0.9, 0.9)
		var cr := _part(b, WOOD.lightened(0.1), Vector3(-1.2 + 0.9 * float(i % 3), 0.45 + 0.9 * float(i / 3), 0.6 * float(i % 2)))
		cr.rotation.y = 0.4 * float(i)
		add_child(cr)

func _process(dt: float) -> void:
	_t += dt
	for i in _merchants.size():
		var m: Node3D = _merchants[i]
		m.position.y = 0.04 * sin(_t * 1.5 + float(i))
		m.rotation.y = 0.15 * sin(_t * 0.7 + float(i) * 2.0)
