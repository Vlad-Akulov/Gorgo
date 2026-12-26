extends Object
## Artemis' golden deer (schema.h kWireHind): a small beast's legs under a pair of antlers, all of it shining gold.

const KIND := 13
static var _gold: StandardMaterial3D


static func gold() -> StandardMaterial3D:
	if _gold == null:
		_gold = StandardMaterial3D.new()
		_gold.albedo_color = Color(1.0, 0.78, 0.2)
		_gold.metallic = 0.8
		_gold.roughness = 0.3
		_gold.emission_enabled = true
		_gold.emission = Color(1.0, 0.65, 0.1)
		_gold.emission_energy_multiplier = 0.6
	return _gold


## Every frame is fine: parts of the model are made after it is, and the antlers are hung only once.
static func dress(model: Node3D) -> void:
	for m: GeometryInstance3D in model.find_children("*", "GeometryInstance3D", true, false):
		if m.material_override != gold():
			m.material_override = gold()
	if model.has_meta("antlers"):
		return
	model.set_meta("antlers", true)
	for side in [-1.0, 1.0]:
		for tine in [[Vector3(0.22, 1.75, 0.75), 0.9, 0.5], [Vector3(0.42, 2.05, 0.7), 0.55, 1.1], [Vector3(0.3, 2.15, 0.95), 0.5, -0.1]]:
			var horn := CylinderMesh.new()
			horn.top_radius = 0.015
			horn.bottom_radius = 0.07
			horn.height = tine[1]
			var mi := MeshInstance3D.new()
			mi.mesh = horn
			mi.material_override = gold()
			mi.position = tine[0] * Vector3(side, 1.0, 1.0)
			mi.rotation.z = -side * float(tine[2])
			model.add_child(mi)
