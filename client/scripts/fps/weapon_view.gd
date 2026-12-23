class_name WeaponView
extends RefCounted
## What the right hand holds, for the weapons bought at the Exchange (the javelin and the spear use the spear model).
## Built from boxes and cylinders in the same frame as the viewmodel: -z forward.

const WOOD := Color(0.45, 0.3, 0.17)
const IRON := Color(0.72, 0.74, 0.78)
const BRONZE := Color(0.8, 0.62, 0.3)
const SKIN := Color(0.8, 0.6, 0.45)
const CRIMSON := Color(0.62, 0.1, 0.1)
const GRIP := Vector3(0.3, -0.3, -0.62)
const GLOW := {3: Color(1.0, 0.45, 0.1), 4: Color(0.45, 0.8, 1.0), 6: Color(0.7, 0.55, 1.0), 7: Color(0.8, 0.1, 0.15)}  # burning, chilling, arcing, thirsting


## A node for `code` (base * 8 + effect), or null when the spear model will do.
static func make(code: int) -> Node3D:
	var base := WeaponNames.base_of(code)
	if base == 0 or base == 5:
		return null
	var root := Node3D.new()
	var effect := WeaponNames.effect_of(code)
	var head: Color = GLOW.get(effect, IRON)
	var lit := 0.55 if GLOW.has(effect) else 0.0
	# the hand on the grip and the forearm running back out of the view, so that nothing floats
	_box(root, Vector3(0.062, 0.075, 0.07), Vector3(0.004, 0.0, 0.004), Vector3(-0.55, 0.0, 0.16), SKIN)
	var forearm := Node3D.new()  # its own node: the view keeps it running out of frame however the weapon turns
	forearm.name = "Arm"
	root.add_child(forearm)
	var elbow := Vector3(0.2, -0.3, 0.34)
	var limb := BoxMesh.new()
	limb.size = Vector3(0.06, 0.06, elbow.length())
	var arm := FpsModels.part(limb, SKIN, elbow * 0.5, 0.0)
	arm.basis = Basis.looking_at(elbow.normalized(), Vector3.UP)
	arm.cast_shadow = GeometryInstance3D.SHADOW_CASTING_SETTING_OFF
	forearm.add_child(arm)
	var bracer := BoxMesh.new()
	bracer.size = Vector3(0.076, 0.076, 0.14)
	var cuff := FpsModels.part(bracer, CRIMSON, elbow * 0.3, 0.0)
	cuff.basis = arm.basis
	cuff.cast_shadow = GeometryInstance3D.SHADOW_CASTING_SETTING_OFF
	forearm.add_child(cuff)
	var haft := Node3D.new()  # tilted so the head shows above the hand
	haft.rotation = Vector3(-0.55, 0.0, 0.16)
	root.add_child(haft)
	match base:
		1:  # bow: two limbs, a string and a nocked arrow
			for s in [1.0, -1.0]:
				_box(haft, Vector3(0.022, 0.24, 0.03), Vector3(0, 0.11 * s, 0.0), Vector3(-0.3 * s, 0, 0), WOOD)
				_box(haft, Vector3(0.018, 0.14, 0.024), Vector3(0, 0.27 * s, 0.06), Vector3(-0.75 * s, 0, 0), BRONZE)
			_box(haft, Vector3(0.004, 0.64, 0.004), Vector3(0, 0, 0.11), Vector3.ZERO, Color(0.9, 0.88, 0.8))
			_box(haft, Vector3(0.01, 0.01, 0.46), Vector3(0, 0, -0.1), Vector3.ZERO, WOOD)
			_box(haft, Vector3(0.03, 0.03, 0.06), Vector3(0, 0, -0.35), Vector3(0, 0, 0.78), head, lit)
		2:  # axe
			_box(haft, Vector3(0.028, 0.4, 0.028), Vector3(0, 0.1, 0), Vector3.ZERO, WOOD)
			_box(haft, Vector3(0.022, 0.13, 0.12), Vector3(0, 0.27, -0.06), Vector3.ZERO, head, lit)
			_box(haft, Vector3(0.014, 0.17, 0.035), Vector3(0, 0.27, -0.13), Vector3.ZERO, head, lit)
		3:  # maul: a long haft and a heavy block
			_box(haft, Vector3(0.034, 0.52, 0.034), Vector3(0, 0.12, 0), Vector3.ZERO, WOOD)
			_box(haft, Vector3(0.12, 0.12, 0.2), Vector3(0, 0.4, 0), Vector3.ZERO, head, lit)
			for z in [-0.085, 0.085]:
				_box(haft, Vector3(0.135, 0.135, 0.025), Vector3(0, 0.4, z), Vector3.ZERO, BRONZE)
		4:  # sword
			_box(haft, Vector3(0.026, 0.11, 0.03), Vector3(0, -0.01, 0), Vector3.ZERO, WOOD)
			_box(haft, Vector3(0.04, 0.025, 0.14), Vector3(0, 0.055, 0), Vector3.ZERO, BRONZE)
			_box(haft, Vector3(0.012, 0.38, 0.055), Vector3(0, 0.26, 0), Vector3.ZERO, head, lit)
			_box(haft, Vector3(0.012, 0.055, 0.055), Vector3(0, 0.45, 0), Vector3(0.78, 0, 0), head, lit)
	return root


static func _box(parent: Node3D, size: Vector3, pos: Vector3, rot: Vector3, color: Color, emissive := 0.0) -> void:
	var mesh := BoxMesh.new()
	mesh.size = size
	var mi := FpsModels.part(mesh, color, pos, emissive)
	mi.rotation = rot
	mi.cast_shadow = GeometryInstance3D.SHADOW_CASTING_SETTING_OFF
	parent.add_child(mi)
