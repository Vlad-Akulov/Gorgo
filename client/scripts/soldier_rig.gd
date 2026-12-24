extends Node3D
## A line soldier sculpted in Blender (tools/assets/blender/soldier.py): one skinned mesh and thirteen bones, so sixty
## can stand on the field. UnitAnim keeps the clock and the state (walk, attack, hit, death) and calls pose() here
## instead of rocking a stiff model about. Faces -Z. A positive turn about x lifts what points ahead.

const FILES := {"theban_shieldwall": "unit_theban_spearman", "athenian_hoplite": "unit_athenian_hoplite"}
const FAR_M := 35.0  # beyond this the light mesh stands in
const LEVEL := -1.52  # the spear's turn from upright to couched, point ahead
# The pikeman (Athens) holds a long pike in both hands. Places are in the skeleton's space (x right, y up, -z ahead).
const PIKE := "athenian_hoplite"
const PIKE_UPRIGHT := Vector3(0.18, 1.00, -0.28)  # the right hand's grip on the march (soldier.py PIKE_GRIP)
const PIKE_COUCHED := Vector3(0.27, 1.02, 0.22)   # ... and levelled, drawn back at the hip
const HANDS := {"r": Vector3(0.40, 1.08, -0.245), "l": Vector3(-0.34, 1.11, -0.23)}  # where the model's hands are at rest

static var _templates: Dictionary = {}

var _pike := false
var _skel: Skeleton3D
var _body: Node3D
var _ids: Dictionary = {}   # bone name -> index
var _rest: Dictionary = {}  # index -> [parent's global rest basis inverted, own global rest basis]
var _couched := 0.0         # 0 the spear stands upright, 1 it is levelled
var _was := 0.0
var _side := 1.0            # which way this one goes down


static func file_of(entity: String) -> String:
	return ProjectSettings.globalize_path("res://").path_join("../assets/models/%s.glb" % FILES[entity]).simplify_path()


static func available(entity: String) -> bool:
	return FILES.has(entity) and FileAccess.file_exists(file_of(entity))


static func make(entity: String) -> Node3D:
	var rig: Node3D = new()
	if rig._build(entity):
		return rig
	rig.free()
	return null


func _build(entity: String) -> bool:
	if not _templates.has(entity):
		var doc := GLTFDocument.new()
		var state := GLTFState.new()
		if doc.append_from_file(file_of(entity), state) != OK:
			return false
		var scene := doc.generate_scene(state)
		for mi: MeshInstance3D in scene.find_children("*", "MeshInstance3D", true, false):
			for surface in mi.mesh.get_surface_count():
				(mi.mesh.surface_get_material(surface) as BaseMaterial3D).vertex_color_is_srgb = true  # or they wash out
			if String(mi.name).begins_with("far"):
				mi.visibility_range_begin = FAR_M
			else:
				mi.visibility_range_end = FAR_M
		_templates[entity] = scene
	_body = (_templates[entity] as Node3D).duplicate() as Node3D
	_body.name = "Body"
	_pike = entity == PIKE
	add_child(_body)
	_side = 1.0 if randf() < 0.5 else -1.0
	return true


func _ready() -> void:
	_bones()


func _bones() -> void:
	if _skel != null or _body == null:
		return
	_skel = _body.find_children("*", "Skeleton3D", true, false)[0] as Skeleton3D
	for i in _skel.get_bone_count():
		_ids[_skel.get_bone_name(i)] = i
		var p := _skel.get_bone_parent(i)
		var above := Basis.IDENTITY if p < 0 else _skel.get_bone_global_rest(p).basis
		_rest[i] = [above.inverse(), _skel.get_bone_global_rest(i).basis]


func _turn(bone: String, x: float, y := 0.0, z := 0.0) -> void:
	var i: int = _ids.get(bone, -1)
	if i < 0:
		return
	var r: Array = _rest[i]
	_skel.set_bone_pose_rotation(i, ((r[0] as Basis) * Basis.from_euler(Vector3(x, y, z)) * (r[1] as Basis)).get_rotation_quaternion())


## `t` the unit's own clock, `ph` the step phase, `walk` and `charge` 0..1, `wind` and `strike` 0..1 through a thrust,
## `hit` 1..0 after a blow, `fall` 0..1 through dying; `ready` while it is fighting.
func pose(t: float, ph: float, walk: float, charge: float, wind: float, strike: float, hit: float, fall: float, ready: bool) -> void:
	_bones()
	if _skel == null:
		return
	var dt := clampf(t - _was, 0.0, 0.1)
	_was = t
	_couched = move_toward(_couched, 1.0 if (ready or charge > 0.5) else 0.0, dt * 5.0)
	var buckle := smoothstep(0.0, 0.45, fall)
	var down := smoothstep(0.25, 1.0, fall)
	var alive := 1.0 - buckle
	var breath := sin(t * 2.1)
	var step := ph * 0.5
	var stride := sin(step) * (0.55 + 0.3 * charge) * walk
	var jab := strike * alive

	for leg: Array in [["l", 1.0], ["r", -1.0]]:
		var n := String(leg[0])
		var s := float(leg[1])
		var knee := maxf(0.0, cos(step) * s) * (0.9 + 0.4 * charge) * walk  # it bends while the leg comes forward
		var lunge := jab * (0.55 if s > 0.0 else -0.35)  # the left foot goes out with the thrust
		_turn("leg_%s_up" % n, stride * s + knee * 0.3 + lunge + buckle * (1.0 - down) * 0.9 + down * 0.15 * s, 0.0, -s * 0.03 - down * s * 0.12)
		_turn("leg_%s_lo" % n, -knee - absf(lunge) * 0.6 - buckle * (1.6 - 1.2 * down))

	var bob := absf(cos(step)) * 0.05 * walk
	_body.position = Vector3(0, bob - jab * 0.08 - buckle * (1.0 - down) * 0.34, -jab * 0.30 + hit * hit * 0.14)
	# dying: the knees go first, then he topples over backwards, some to one side and some to the other
	_body.rotation = Vector3(down * 1.50, down * 0.35 * _side, down * 0.20 * _side)
	_body.position.y += down * 0.20

	_turn("hips", -0.12 * charge * walk, sin(step) * 0.10 * walk - wind * 0.15 + jab * 0.12, sin(step) * 0.04 * walk)
	_turn("chest", breath * 0.015 - 0.14 * charge * walk + wind * 0.10 - jab * 0.30 + hit * 0.45, -sin(step) * 0.14 * walk - wind * 0.45 + jab * 0.55,
			sin(t * 55.0) * hit * 0.06)
	_turn("head", hit * 0.35 - 0.05 * jab + down * 0.3, (sin(t * 0.7) * 0.25 * (1.0 - walk) if not ready else 0.0) + wind * 0.25 - jab * 0.3, down * 0.4 * _side)

	if _pike:
		var levelled := maxf(_couched, maxf(wind, strike)) * alive
		_turn("chest", breath * 0.015 - 0.10 * charge * walk - jab * 0.15 + hit * 0.45, -0.7 * levelled - wind * 0.15 + jab * 0.2,
				sin(t * 55.0) * hit * 0.06)
		_wield(levelled, wind * alive, jab, bob)
		return

	# the spear arm: upright on the march; couched to fight, drawn back and driven through
	var swing := -sin(step) * 0.20 * walk * (1.0 - _couched)
	var arm := (swing - 0.30 * _couched - wind * 0.75 + jab * 1.55) * (1.0 - down)
	var fore := (0.35 * _couched + wind * 0.35 - jab * 0.45) * (1.0 - down)
	_turn("arm_r", arm - down * 0.55, 0.0, 0.10 * wind + down * 0.9)  # flung out, the spear beside him
	_turn("fore_r", fore - down * 0.35)
	var couch := maxf(_couched, maxf(wind, strike)) * alive
	_turn("spear", lerpf(-0.04 - arm - fore, LEVEL - arm - fore, couch) + down * 1.45, 0.0, -down * 0.8)

	# the shield arm: held up in a fight, knocked back by a blow, flung wide in death
	_turn("arm_l", 0.20 * _couched + sin(step) * 0.10 * walk + wind * 0.25 - jab * 0.45 - hit * 0.5 - down * 0.1, down * 0.3, -down * 0.9)
	_turn("fore_l", 0.10 * _couched - hit * 0.2, -sin(step) * 0.06 * walk, -down * 0.5)


## The pike goes where the fight wants it (upright, or levelled and driven forward), and both arms reach for it.
func _wield(levelled: float, wind: float, jab: float, bob: float) -> void:
	var i: int = _ids.get("spear", -1)
	if i < 0:
		return
	var grip := PIKE_UPRIGHT.lerp(PIKE_COUCHED + Vector3(0, 0, wind * 0.22 - jab * 0.60), levelled) + Vector3(0, bob * 0.5, 0)
	var turn := Basis(Vector3.RIGHT, LEVEL * levelled - 0.04 * (1.0 - levelled))
	var parent := _skel.get_bone_global_pose(_skel.get_bone_parent(i))
	var local := parent.affine_inverse() * Transform3D(turn * (_rest[i][1] as Basis), grip)
	_skel.set_bone_pose_position(i, local.origin)
	_skel.set_bone_pose_rotation(i, local.basis.get_rotation_quaternion())
	_reach("r", grip)
	_reach("l", grip + turn * Vector3.UP * lerpf(0.34, 0.55, levelled))


## Bends one arm so that its hand lands on `target` (or as near as it can stretch), elbow out and down.
func _reach(side: String, target: Vector3) -> void:
	var upper: int = _ids["arm_" + side]
	var fore: int = _ids["fore_" + side]
	var a := _skel.get_bone_global_rest(upper).origin
	var e := _skel.get_bone_global_rest(fore).origin
	var h: Vector3 = HANDS[side]
	var one := a.distance_to(e)
	var two := e.distance_to(h)
	var above := _skel.get_bone_global_pose(_skel.get_bone_parent(upper))
	var shoulder := above * (_skel.get_bone_global_rest(_skel.get_bone_parent(upper)).affine_inverse() * a)
	var line := target - shoulder
	var d := clampf(line.length(), absf(one - two) + 0.01, one + two - 0.002)
	line = line.normalized()
	var along := (one * one - two * two + d * d) / (2.0 * d)
	var out := Vector3(1.0 if side == "r" else -1.0, -0.8, 0.4)
	out = (out - line * out.dot(line)).normalized()
	var elbow := shoulder + line * along + out * sqrt(maxf(0.0, one * one - along * along))
	var first := Basis(Quaternion((e - a).normalized(), (elbow - shoulder).normalized())) * (_rest[upper][1] as Basis)
	var second := Basis(Quaternion((h - e).normalized(), (shoulder + line * d - elbow).normalized())) * (_rest[fore][1] as Basis)
	_skel.set_bone_pose_rotation(upper, (above.basis.orthonormalized().inverse() * first).get_rotation_quaternion())
	_skel.set_bone_pose_rotation(fore, (first.inverse() * second).get_rotation_quaternion())
