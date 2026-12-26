extends Node3D
## A monster sculpted in Blender (tools/assets/blender/) with a skeleton, moved bone by bone from code. Faces -Z.
## A view tells it how the fight stands with two metas on this node, as for monster_rig.gd: "lunge" (0..1, the
## strike) and "rear" (0..1, gathering itself). Legs walk by how far the node has actually moved.

const SIZE := {"chimera": 1.25, "manticore": 1.2, "cyclops": 1.0, "harpy": 1.05, "griffin": 1.1, "hydra": 1.0, "boar": 1.1, "wolf": 1.15, "werewolf": 1.05, "lion": 1.35, "minotaur": 1.0, "spartos": 1.0, "shade": 1.0, "typhon": 0.9, "brood": 1.4}  # the sculpt is scaled to the size the server's hitbox was set for
const FAR_M := 40.0              # beyond this the light mesh stands in

static var _templates: Dictionary = {}

var kind := "chimera"
var heads := 5                 # the Hydra's, those still on it
var _wind := [0.0, 0.0, 0.0, 0.0, 0.0]  # how far each of its heads has drawn back, and struck
var _hit := [0.0, 0.0, 0.0, 0.0, 0.0]
var _look := [Vector3.ZERO, Vector3.ZERO, Vector3.ZERO, Vector3.ZERO, Vector3.ZERO]
var _hydra_t := 0.0
var _glows := {}
var _skel: Skeleton3D
var _ids: Dictionary = {}       # bone name -> index
var _rest: Dictionary = {}      # index -> [parent's global rest basis inverted, own global rest basis]
var _mouth: BoneAttachment3D
var _flames: Array = []          # [puff, from, velocity, age]
static var _soft: GradientTexture2D
var _fire_left := 0.0
var _alt := -1.0              # a flier's height off the ground, metres
var _down := 0.0             # the Spartos: 0 standing, 1 a heap of bones
var _leapt := 0.0            # and how far through its leap it is, seconds
var _drawn := 0.0            # and how far it has drawn back to fling its bones
var _held: Node3D              # the cyclops's boulder while he heaves it up
var _struck := false
var _loot: Node3D              # what the harpy carries off
var _walked := 0.0
var _pace := 0.0             # how fast it has been going, m/s
var _hurry := 0.0            # 0 a walk, 1 a charge
var _gait := 0.0
var _facing := 0.0           # a flier's heading last frame, and how far it is leaning into a turn
var _bank := 0.0
var _last := Vector3.INF
var _t := 0.0


static func file_of(what: String) -> String:
	return ProjectSettings.globalize_path("res://").path_join("../assets/models/monster_%s.glb" % what).simplify_path()


static func available(what: String) -> bool:
	return SIZE.has(what) and FileAccess.file_exists(file_of(what))


func _init(what := "chimera") -> void:
	kind = what
	_t = randf() * 10.0


func _ready() -> void:
	if has_node("Body"):
		return  # a copy of a dead one (the view's topple): it keeps the pose it was copied in and lies still
	var body := _load()
	if body == null:
		return
	body.name = "Body"
	body.scale = Vector3.ONE * float(SIZE.get(kind, 1.0))
	add_child(body)
	_skel = body.find_children("*", "Skeleton3D", true, false)[0] as Skeleton3D
	for i in _skel.get_bone_count():
		_ids[_skel.get_bone_name(i)] = i
		var p := _skel.get_bone_parent(i)
		var above := Basis.IDENTITY if p < 0 else _skel.get_bone_global_rest(p).basis
		_rest[i] = [above.inverse(), _skel.get_bone_global_rest(i).basis]
	var far := body.find_children("far*", "MeshInstance3D", true, false)
	for mi: MeshInstance3D in body.find_children("*", "MeshInstance3D", true, false):
		if far.is_empty():
			continue  # one with no light stand-in is drawn however far off
		if String(mi.name).begins_with("far"):
			mi.visibility_range_begin = FAR_M
		else:
			mi.visibility_range_end = FAR_M
	if kind == "cyclops":
		_held = _rock()
		if _held != null:
			_held.visible = false
			add_child(_held)
	if kind == "chimera":
		_mouth = BoneAttachment3D.new()
		_skel.add_child(_mouth)
		_mouth.bone_name = "head"
	_pose(0.0)


func flies() -> bool:
	return kind == "harpy" or kind == "griffin"


func _load(what := "") -> Node3D:
	var key := kind if what == "" else what
	if not _templates.has(key):
		var doc := GLTFDocument.new()
		var state := GLTFState.new()
		if doc.append_from_file(file_of(key), state) != OK:
			return null
		_templates[key] = doc.generate_scene(state)
	return (_templates[key] as Node3D).duplicate() as Node3D


func _rock() -> Node3D:
	return _load("cyclops_rock")


const ROCK_SPEED := 14.0  # these three are monster_moves.cpp's: what is drawn is what hits
const ROCK_ROLL := 1.3
const NOSE := 1.6
const QUILL_SPEED := 22.0  # and these the manticore's quills
const QUILL_RANGE := 16.0
const QUILL_SPREAD := 0.2


## Five quills fan out from the manticore (or five splinters of bone from the Spartos), straight and flat as the server flies them. One that reaches the Spartan
## stops there (in him, or on his shield); jumping carries him over.
func _shoot() -> void:
	if not is_inside_tree():
		return
	var ahead := -global_basis.z
	ahead.y = 0.0
	ahead = ahead.normalized()
	var from := global_position + ahead * NOSE + Vector3(0, 1.3, 0)
	for i in 5:
		var dir := ahead.rotated(Vector3.UP, float(i - 2) * QUILL_SPREAD)
		var quill := _quill()
		get_parent().add_child(quill)
		quill.global_position = from
		quill.global_basis = Basis(Quaternion(Vector3.UP, dir))
		var maze := get_tree().get_first_node_in_group("maze_view")
		var tw := quill.create_tween()
		tw.tween_method(func(t: float) -> void:
			quill.global_position = from + dir * QUILL_SPEED * t
			if maze != null and not maze.open_at(Vector2(quill.global_position.x, quill.global_position.z)):
				quill.queue_free()  # into a wall of the Labyrinth
				return
			var cam := quill.get_viewport().get_camera_3d()
			if cam != null and Vector2(cam.global_position.x - quill.global_position.x, cam.global_position.z - quill.global_position.z).length() < 0.5 and cam.global_position.y - quill.global_position.y < 1.0:
				quill.queue_free(), 0.0, QUILL_RANGE / QUILL_SPEED, QUILL_RANGE / QUILL_SPEED)
		tw.chain().tween_callback(quill.queue_free)


## A bone-pale spike with a venom-red point, long enough to see coming.
func _quill() -> Node3D:
	var root := Node3D.new()
	var point := Color(0.86, 0.82, 0.7) if kind == "spartos" else Color(0.9, 0.08, 0.05)  # bone, or venom
	for part: Array in [[0.09, 0.09, 0.9, 0.0, Color(0.95, 0.88, 0.62)], [0.0, 0.13, 0.35, 0.6, point]]:
		var mesh := CylinderMesh.new()
		mesh.top_radius = part[0]
		mesh.bottom_radius = part[1]
		mesh.height = part[2]
		mesh.radial_segments = 6
		var mi := MeshInstance3D.new()
		mi.mesh = mesh
		mi.position.y = part[3]
		var m := StandardMaterial3D.new()
		m.albedo_color = part[4]
		m.shading_mode = BaseMaterial3D.SHADING_MODE_UNSHADED
		mi.material_override = m
		root.add_child(mi)
	return root


## The purse a harpy has snatched, swinging from its talons.
func _sack() -> Node3D:
	var root := Node3D.new()
	for part: Array in [[0.24, 0.0, Color(0.93, 0.72, 0.2)], [0.10, 0.24, Color(0.55, 0.35, 0.12)]]:
		var mesh := SphereMesh.new()
		mesh.radius = part[0]
		mesh.height = float(part[0]) * 2.0
		mesh.radial_segments = 8
		mesh.rings = 5
		var mi := MeshInstance3D.new()
		mi.mesh = mesh
		mi.position.y = part[1]
		var m := StandardMaterial3D.new()
		m.albedo_color = part[2]
		m.emission_enabled = true
		m.emission = part[2]
		m.emission_energy_multiplier = 0.25
		mi.material_override = m
		root.add_child(mi)
	return root


## A hunched giant's walk, heavy from foot to foot. Gathering himself he heaves a boulder over his head; the strike
## brings both arms down and sends it rolling.
func _pose_cyclops(rear: float, lunge: float) -> void:
	var step := _walked * 1.9
	var breath := sin(_t * 1.7)
	var free := 1.0 - maxf(rear, lunge)
	for side: Array in [["l", -1.0, 0.0], ["r", 1.0, PI]]:
		var n := String(side[0])
		var s := float(side[1])
		var p := step + float(side[2])
		var swing := sin(p) * _gait
		var lift := maxf(0.0, cos(p)) * _gait
		_turn("leg_%s_up" % n, swing * 0.4 + lift * 0.15)
		_turn("leg_%s_lo" % n, -lift * 0.55)
		_turn("leg_%s_paw" % n, lift * 0.3)
		var up := rear * 2.8 + lunge * 1.1
		_turn("arm_" + n, up - swing * 0.35 * free, 0.0, s * (rear * 0.22 + breath * 0.02 + 0.03))
		_turn("fore_" + n, rear * 0.3 + lunge * 0.2 + 0.12 * free - swing * 0.15 * free)
		_turn("hand_" + n, rear * 0.2)
	(get_node("Body") as Node3D).position.y = absf(sin(step)) * 0.22 * _gait
	(get_node("Body") as Node3D).rotation.z = sin(step) * 0.07 * _gait * free
	_turn("hips", 0.0, sin(step) * 0.12 * _gait, sin(step) * 0.08 * _gait)
	_turn("spine", -0.07 + rear * 0.2 - lunge * 0.35, -sin(step) * 0.06 * _gait)
	_turn("chest", breath * 0.018 - 0.05 + rear * 0.1 - lunge * 0.2, -sin(step) * 0.06 * _gait)
	_turn("neck", -rear * 0.1 + lunge * 0.2, sin(_t * 0.6) * 0.2 * free)
	_turn("head", sin(_t * 1.1) * 0.05 + lunge * 0.2, sin(_t * 0.9) * 0.12 * free)
	_turn("jaw", -maxf(0.0, breath) * 0.07 - maxf(rear, lunge) * 0.45)
	if _held != null:
		_held.visible = rear > 0.05
		_held.position = Vector3(0, lerpf(1.2, 5.3, rear), lerpf(-1.5, -0.1, rear))
	if lunge > 0.05 and not _struck:
		_bowl()
	_struck = lunge > 0.05


## A heavy walk that drops into a head-down charge; gathering himself he swings the double axe up over his head, and
## the strike brings it down.
func _pose_minotaur(rear: float, lunge: float) -> void:
	var step := _walked * 1.8
	var breath := sin(_t * 2.0)
	var free := 1.0 - maxf(rear, lunge)
	_hurry = move_toward(_hurry, clampf((_pace - 2.5) / 2.5, 0.0, 1.0), 0.05)
	var low := _hurry * free
	for side: Array in [["l", -1.0, 0.0], ["r", 1.0, PI]]:
		var n := String(side[0])
		var s := float(side[1])
		var p := step + float(side[2])
		var swing := sin(p) * _gait
		var lift := maxf(0.0, cos(p)) * _gait
		_turn("leg_%s_up" % n, swing * (0.42 + 0.2 * _hurry) + lift * 0.15)
		_turn("leg_%s_lo" % n, -lift * 0.5)
		_turn("leg_%s_paw" % n, lift * 0.4)
		var armed := s > 0.0  # the axe is in his right hand
		var up := rear * (2.5 if armed else 1.2) + lunge * (0.7 if armed else 0.5)
		_turn("arm_" + n, up - swing * (0.18 if armed else 0.45) * free, 0.0, s * (rear * (0.55 if armed else 0.2) + breath * 0.025 + 0.04))
		_turn("fore_" + n, rear * 0.35 + lunge * 0.25 + (0.1 - swing * 0.12) * free + (0.35 * low if armed else 0.0))
		_turn("hand_" + n, rear * -2.1 - lunge * 2.0 if armed else rear * 0.1)  # the wrist keeps the axe head up, then over
	_turn("hips", 0.0, sin(step) * 0.09 * _gait, sin(step) * 0.04 * _gait)
	_turn("spine", -0.22 * low + rear * 0.2 - lunge * 0.3, -sin(step) * 0.05 * _gait)
	_turn("chest", breath * 0.025 - 0.14 * low + rear * 0.12 - lunge * 0.22, -sin(step) * 0.07 * _gait - lunge * 0.15)
	_turn("neck", -0.12 * low + rear * 0.2, sin(_t * 0.7) * 0.22 * free * (1.0 - _hurry))
	_turn("head", sin(_t * 1.3) * 0.05 - 0.05 * low + rear * 0.3 + lunge * 0.1, sin(_t * 1.1) * 0.12 * free * (1.0 - _hurry))
	_turn("jaw", -maxf(0.0, breath) * 0.1 - rear * 0.4 - lunge * 0.3)
	for i in 2:
		_turn("tail%d" % (i + 1), 0.0, sin(_t * (1.7 + 3.0 * _hurry) - i * 0.8) * 0.22)


## Lopes hunched with its long arms swinging; gathering itself it throws them wide and howls, striking it rakes both
## claws down and across.
func _pose_werewolf(rear: float, lunge: float) -> void:
	var step := _walked * 2.4
	var breath := sin(_t * 2.4)
	var free := 1.0 - maxf(rear, lunge)
	for side: Array in [["l", -1.0, 0.0], ["r", 1.0, PI]]:
		var n := String(side[0])
		var s := float(side[1])
		var p := step + float(side[2])
		var swing := sin(p) * _gait
		var lift := maxf(0.0, cos(p)) * _gait
		_turn("leg_%s_up" % n, swing * 0.55 + lift * 0.2)
		_turn("leg_%s_lo" % n, -lift * 0.5)
		_turn("leg_%s_paw" % n, lift * 0.45)
		_turn("arm_" + n, -swing * 0.55 * free + rear * 0.5 + lunge * 1.7, -s * lunge * 0.45, s * (rear * 1.25 + breath * 0.03 + 0.04))
		_turn("fore_" + n, (0.18 - swing * 0.2) * free + rear * 0.7 + lunge * 0.3)
		_turn("hand_" + n, rear * 0.25 - lunge * 0.3)
	_turn("hips", 0.0, sin(step) * 0.1 * _gait, sin(step) * 0.04 * _gait)
	_turn("spine", -0.12 * _gait + rear * 0.18 - lunge * 0.25, -sin(step) * 0.06 * _gait)
	_turn("chest", breath * 0.025 + rear * 0.15 - lunge * 0.2, -sin(step) * 0.08 * _gait)
	_turn("neck", rear * 0.35 + lunge * 0.15, sin(_t * 0.8) * 0.22 * free)
	_turn("head", sin(_t * 1.3) * 0.05 + rear * 0.4 + lunge * 0.1, sin(_t * 1.1) * 0.14 * free)
	_turn("jaw", -maxf(0.0, breath) * 0.1 - rear * 0.45 - lunge * 0.3)
	for i in 2:
		_turn("tail%d" % (i + 1), rear * 0.3, sin(_t * 2.1 - i * 0.8) * 0.2)


## A dead man's walk: stooped, stiff and lurching, the shield held up in front. Gathering itself it crouches with the
## sword raised high behind its head, leaps, and brings it down. Struck down it falls into a heap, stirs, and stands.
## The "state" meta is the server's: 1 in the air, 2 lying as bones.
func _pose_spartos(delta: float, rear: float, lunge: float) -> void:
	var state := int(get_meta("state", 0))
	if _drawn > 0.5 and state == 0:  # both arms come forward: the bones are away
		_shoot()
		_drawn = 0.0
	_drawn = move_toward(_drawn, 1.0 if state == 3 else 0.0, delta * 8.0)
	var was_down := _down
	_down = move_toward(_down, 1.0 if state == 2 else 0.0, delta * (4.0 if state == 2 else 1.8))
	_leapt = _leapt + delta if state == 1 else 0.0
	var air := sin(clampf(_leapt / 0.4, 0.0, 1.0) * PI)  # kChopLeap
	var d := _down * _down * (3.0 - 2.0 * _down)
	var up := 1.0 - d
	# bones stirring: a rattle once it has lain a while, and as it pulls itself up
	var stir := sin(_t * 31.0) * 0.05 * (1.0 if state == 2 and was_down >= 1.0 and fmod(_t, 1.1) < 0.3 else 0.0)
	var step := _walked * 2.3
	var breath := sin(_t * 1.6)
	var high := maxf(rear, air) * up  # sword overhead
	var chop := lunge * up
	var free := up * (1.0 - maxf(high, chop))
	for side: Array in [["l", -1.0, 0.0], ["r", 1.0, PI]]:
		var n := String(side[0])
		var s := float(side[1])
		var p := step + float(side[2])
		var swing := sin(p) * _gait * up
		var lift := maxf(0.0, cos(p)) * _gait * up
		_turn("leg_%s_up" % n, swing * 0.45 + lift * 0.2 + high * 0.35 - chop * (0.3 if s < 0.0 else -0.4) + d * 1.55, s * d * 0.25, s * (d * 0.3 + stir))
		_turn("leg_%s_lo" % n, -lift * 0.6 - high * 0.7 - chop * 0.2 - d * 0.1)
		_turn("leg_%s_paw" % n, lift * 0.3 + high * 0.35)
		if s > 0.0:  # the sword arm
			_turn("arm_r", high * 2.7 + chop * 1.0 - swing * 0.25 * free - d * 0.2, 0.0, high * 0.2 + d * 1.1 + 0.05 * up)
			_turn("fore_r", high * 0.7 + chop * 0.1 + 0.15 * free)
			_turn("hand_r", high * -0.9 - chop * 0.5)
		else:  # the shield arm stays across the body, and is flung wide to strike or to fall
			_turn("arm_l", 0.35 * free - high * 0.2 + chop * -0.4 + swing * 0.08 - d * 0.1 + _drawn * 2.6, -0.2 * free, -0.5 * high - 0.4 * chop - d * 1.2 + breath * 0.02)  # (both arms up: the bones are coming)
			_turn("fore_l", 0.5 * free + 0.2 * high, -0.25 * free)
			_turn("hand_l", 0.0)
	var body := get_node("Body") as Node3D
	body.position.y = (absf(sin(step)) * 0.08 * _gait - rear * 0.2 - chop * 0.18) * up + air * 1.5 - d * 0.9
	body.rotation.z = sin(step) * 0.05 * _gait * free
	_turn("hips", -d * 0.15, sin(step) * 0.14 * _gait * up + stir, sin(step) * 0.07 * _gait * up)
	_turn("spine", -0.1 * free + high * 0.3 - chop * 0.45 - d * 0.75, -sin(step) * 0.08 * _gait * up, d * 0.2)
	_turn("chest", breath * 0.015 - 0.06 * free + high * 0.2 - chop * 0.3 - d * 0.6, -sin(step) * 0.08 * _gait * up + stir)
	_turn("neck", -high * 0.2 + chop * 0.2 - d * 0.4, sin(_t * 0.7) * 0.18 * free, stir * 2.0)
	# the skull tips and ticks as no living head would
	var tick := 0.22 * signf(sin(_t * 0.83)) * clampf(absf(sin(_t * 0.83)) * 8.0 - 6.5, 0.0, 1.0)
	_turn("head", chop * 0.2 - d * 0.5, sin(_t * 1.1) * 0.1 * free, tick * free + d * 0.7)
	_turn("jaw", -maxf(0.0, sin(_t * 9.0)) * 0.12 * free * float(_gait > 0.5) - high * 0.55 - chop * 0.2 - d * 0.5)


## The boulder leaves his hands: it drops, then rolls straight on as the server's does.
func _bowl() -> void:
	if not is_inside_tree():
		return
	var rock := _rock()
	if rock == null:
		return
	get_parent().add_child(rock)
	var ahead := -global_basis.z
	ahead.y = 0.0
	ahead = ahead.normalized()
	var from := global_position + ahead * NOSE
	rock.global_position = from + Vector3(0, 3.0, 0)
	var side := ahead.cross(Vector3.UP).normalized()
	var tw := rock.create_tween().set_parallel(true)
	tw.tween_method(func(t: float) -> void:
		var drop := maxf(0.0, 1.0 - t / 0.3)
		rock.global_position = from + ahead * ROCK_SPEED * t + Vector3(0, 0.8 + 2.2 * drop * drop, 0)
		rock.global_basis = Basis(side, -ROCK_SPEED * t / 0.85), 0.0, ROCK_ROLL, ROCK_ROLL)
	tw.chain().tween_callback(rock.queue_free)


func _process(delta: float) -> void:
	_t += delta
	_pose(delta)


## A cat's walk (hind, then fore on the same side, then the other two), which turns into a bounding run when it
## hurries: the hind legs drive together, then the fore legs reach together. The whole body rides the stride.
func _walk_on_four(rear: float) -> void:
	_hurry = move_toward(_hurry, clampf((_pace - 3.5) / 2.5, 0.0, 1.0), 0.05)
	var step := _walked * lerpf(2.4, 1.7, _hurry)  # longer strides at a run
	for leg: Array in [["hl_l", 0.0, 0.0, true], ["fl_l", 0.25, 0.5, false], ["hl_r", 0.5, 0.08, true], ["fl_r", 0.75, 0.58, false]]:
		var p := step + lerp_angle(float(leg[1]) * TAU, float(leg[2]) * TAU, _hurry)
		var swing := sin(p) * _gait
		var lift := maxf(0.0, cos(p)) * _gait  # off the ground while it comes forward
		var reach := 1.0 + 0.4 * _hurry
		if leg[3]:
			_turn(leg[0] + "_up", swing * 0.52 * reach + lift * 0.2 + rear * 0.22)
			_turn(leg[0] + "_lo", -lift * 0.75 - rear * 0.38)
			_turn(leg[0] + "_paw", lift * 0.6 + rear * 0.18)
		else:
			_turn(leg[0] + "_up", swing * 0.5 * reach + lift * 0.18 - rear * 0.1)
			_turn(leg[0] + "_lo", lift * 0.45 + rear * 0.22)
			_turn(leg[0] + "_paw", -lift * 1.3 - rear * 0.12)
	var body := get_node("Body") as Node3D
	body.position.y = (absf(sin(step)) * 0.1 * (1.0 - _hurry) + maxf(0.0, sin(step + 1.2)) * 0.34 * _hurry) * _gait
	body.rotation.x = sin(step + 0.4) * 0.09 * _hurry * _gait


## Turns a bone from rest about the model's own axes: x up and down (positive lifts what points ahead, and swings
## a hanging leg forward), y left and right, z roll.
func _turn(bone: String, x: float, y := 0.0, z := 0.0) -> void:
	var i: int = _ids.get(bone, -1)
	if i < 0:
		return
	var r: Array = _rest[i]
	_skel.set_bone_pose_rotation(i, ((r[0] as Basis) * Basis.from_euler(Vector3(x, y, z)) * (r[1] as Basis)).get_rotation_quaternion())


func _pose(delta: float) -> void:
	if _skel == null:
		return
	var lunge := float(get_meta("lunge", 0.0))
	var rear := float(get_meta("rear", 0.0))
	var here := global_position if is_inside_tree() else position
	var went := 0.0 if _last == Vector3.INF else Vector2(here.x - _last.x, here.z - _last.z).length()
	_last = here
	_walked += went
	if delta > 0.0:
		_pace = lerpf(_pace, went / delta, 1.0 - exp(-4.0 * delta))
	_gait = move_toward(_gait, 1.0 if went > 0.4 * delta and delta > 0.0 else 0.0, delta * 4.0)
	var step := _walked * 2.2
	if kind == "typhon":
		_pose_typhon(rear, lunge)
		return
	if kind == "brood":
		_pose_brood()
		return
	if kind == "cyclops":
		_pose_cyclops(rear, lunge)
		return
	if kind == "minotaur":
		_pose_minotaur(rear, lunge)
		return
	if kind == "werewolf":
		_pose_werewolf(rear, lunge)
		return
	if kind == "hydra":
		_pose_hydra(rear, lunge)
		return
	if kind == "spartos" or kind == "shade":
		_pose_spartos(delta, rear, lunge)
		return
	if flies():
		_pose_flier(delta, rear, lunge)
		return
	_walk_on_four(rear)
	var breath := sin(_t * 2.1)
	var bound := _hurry * _gait
	_turn("hips", sin(step * 2.0) * 0.05 * _gait + sin(step) * 0.12 * bound, sin(step) * 0.1 * _gait * (1.0 - _hurry), sin(step) * 0.07 * _gait * (1.0 - _hurry))
	_turn("spine", -rear * 0.05 - sin(step) * 0.14 * bound, -sin(step) * 0.07 * _gait * (1.0 - _hurry))
	_turn("chest", breath * 0.012 - rear * 0.12 + lunge * 0.06 - sin(step) * 0.08 * bound, -sin(step) * 0.08 * _gait * (1.0 - _hurry), -sin(step) * 0.06 * _gait)
	# head back to draw breath, then thrust out low to pour it
	_turn("neck", breath * 0.025 + rear * 0.34 - lunge * 0.22 + sin(step * 2.0 + 0.6) * 0.08 * _gait + sin(step) * 0.1 * bound, sin(_t * 0.7) * 0.14 * (1.0 - maxf(rear, lunge)))
	_turn("head", sin(_t * 1.1) * 0.04 + rear * 0.18 + lunge * 0.08, sin(_t * 0.9 + 1.0) * 0.08 * (1.0 - maxf(rear, lunge)))
	_turn("jaw", -0.02 - maxf(0.0, breath) * 0.06 - rear * 0.25 - lunge * 0.4)
	if kind == "chimera":
		_pose_chimera(rear, lunge)
	elif kind == "manticore":
		_pose_manticore(rear, lunge)
	elif kind == "boar":
		_pose_boar(rear, lunge)
	elif kind == "lion":
		for i in 4:  # the heavy tail swings, and lashes as it gathers itself
			_turn("tail%d" % (i + 1), sin(_t * 1.4 - i * 0.6) * 0.05, sin(_t * (1.5 + rear * 5.0) - i * 0.8) * (0.1 + 0.2 * rear))
	elif kind == "wolf":
		for i in 3:  # the brush swings low behind it, and stiffens as it gathers itself
			_turn("tail%d" % (i + 1), rear * 0.25, sin(_t * 2.0 - i * 0.8) * 0.18 * (1.0 - rear))
	_breathe(delta)


## Typhon slithers on two serpents, each rippling from hip to tail, under a mane that never stops writhing. Gathering
## himself he rears with arms overhead (or spread wide to loose his brood); the blow brings them down.
func _pose_typhon(rear: float, lunge: float) -> void:
	var act := int(get_meta("act", 0))
	var roar := float(get_meta("roar", 0.0))
	var step := _walked * 0.8 + _t * 0.6
	var move := 0.35 + 0.65 * _gait
	for side: Array in [["l", -1.0, 0.0], ["r", 1.0, PI]]:
		var n := String(side[0])
		var s := float(side[1])
		for i in 6:
			var w := sin(step * 2.0 + float(side[2]) - i * 1.1) * move
			_turn("leg_%s%d" % [n, i], w * 0.06 * float(i > 0), w * 0.2)
		var spread := rear * 1.3 if act == 2 else 0.0
		var up := 0.0 if act == 2 else rear * 2.7 + lunge * 0.9
		var swing := sin(step * 2.0 + float(side[2])) * _gait * 0.25 * (1.0 - rear)
		_turn("arm_" + n, up + swing, 0.0, s * (spread + rear * 0.25 + 0.04 * sin(_t * 1.5)))
		_turn("fore_" + n, rear * 0.4 + 0.2 + lunge * 0.3)
		_turn("hand_" + n, rear * 0.3)
		var beat := sin(_t * (1.4 + rear * 6.0))
		_turn("wing_" + n, 0.0, s * (-beat * 0.3 + rear * 0.5), s * (beat * 0.12 + rear * 0.35))
	var body := get_node("Body") as Node3D
	body.position.y = absf(sin(step * 2.0)) * 0.35 * _gait - lunge * 0.8
	_turn("hips", 0.0, sin(step * 2.0) * 0.12 * _gait, sin(step * 2.0) * 0.07 * _gait)
	var breath := sin(_t * 1.6)
	_turn("spine", rear * 0.22 - lunge * 0.5, -sin(step * 2.0) * 0.1 * _gait)
	_turn("chest", breath * 0.025 + rear * 0.18 - lunge * 0.3 + roar * 0.15)
	_turn("neck", roar * 0.3 + rear * 0.1 - lunge * 0.1, sin(_t * 0.6) * 0.2 * (1.0 - rear))
	_turn("head", roar * 0.25 + lunge * 0.15, sin(_t * 0.9) * 0.15 * (1.0 - rear), sin(_t * 31.0) * 0.06 * roar)
	_turn("jaw", -0.08 - maxf(0.0, breath) * 0.08 - maxf(roar, maxf(rear, lunge)) * 0.6)
	var fury := maxf(rear, roar)
	for k in 14:
		var fast := 1.0 + fury * 1.6
		_turn("s%da" % k, sin(_t * 1.7 * fast + k) * 0.16 - fury * 0.25 + lunge * 0.3, cos(_t * 1.3 * fast + k * 2.1) * 0.2)
		_turn("s%db" % k, sin(_t * 2.6 * fast + k * 1.7) * 0.3 + lunge * 0.7, sin(_t * 2.1 * fast + k * 0.9) * 0.3)


## One of his runners: all legs and mouth.
func _pose_brood() -> void:
	var step := _walked * 2.6
	_turn("leg_l", sin(step) * 0.9 * _gait)
	_turn("leg_r", -sin(step) * 0.9 * _gait)
	_turn("body", -0.15 * _gait, 0.0, sin(step) * 0.18 * _gait)
	_turn("head", sin(_t * 9.0) * 0.2, sin(_t * 4.0) * 0.3)
	_turn("tail", 0.0, sin(_t * 8.0) * 0.45)
	(get_node("Body") as Node3D).position.y = absf(sin(step)) * 0.22 * _gait


func _pose_chimera(rear: float, lunge: float) -> void:
	_turn("goat1", sin(_t * 1.3) * 0.04 - rear * 0.1, sin(_t * 0.55) * 0.18)
	_turn("goat2", sin(_t * 1.7) * 0.05, sin(_t * 0.8 + 2.0) * 0.3)
	_turn("goat_head", sin(_t * 2.3) * 0.08 + rear * 0.2, sin(_t * 1.1) * 0.25)
	for i in 5:  # the serpent weaves on its own, and draws back to hiss when the beast gathers itself
		_turn("tail%d" % (i + 1), sin(_t * 1.5 - i * 0.7) * 0.05 + rear * 0.04, sin(_t * 1.9 - i * 0.9) * (0.07 + 0.02 * i))
	_turn("snake_head", sin(_t * 2.7) * 0.12 - lunge * 0.2, sin(_t * 1.6 + 1.0) * 0.35)
	if lunge > 0.05 and not _struck:
		_fire_left = 0.55
	_struck = lunge > 0.05


## Gathering itself it drops its head and paws the ground; striking, it hooks its tusks up and over.
func _pose_boar(rear: float, lunge: float) -> void:
	var busy := maxf(rear, lunge)
	_turn("neck", -rear * 0.3 + lunge * 0.3, sin(_t * 0.7) * 0.1 * (1.0 - busy))
	_turn("head", sin(_t * 1.1) * 0.04 - rear * 0.25 + lunge * 0.5, sin(_t * 0.9 + 1.0) * 0.1 * (1.0 - busy) + lunge * 0.25)
	_turn("jaw", -maxf(0.0, sin(_t * 2.1)) * 0.07 - busy * 0.35)
	_turn("tail1", 0.0, sin(_t * 4.0) * 0.3)
	if rear > 0.05:
		var paw := sin(_t * 11.0)
		_turn("fl_r_up", rear * (0.2 + 0.4 * paw))
		_turn("fl_r_lo", -rear * (0.4 + 0.35 * paw))


## The tail sways over its back, draws further back to aim, and whips down past its head; the wings beat slowly and
## flare wide as it strikes.
func _pose_manticore(rear: float, lunge: float) -> void:
	for i in 6:
		var sway := sin(_t * 1.7 - i * 0.5)
		var whip := rear * (0.10 if i < 3 else 0.05) - lunge * (0.16 if i < 4 else 0.10)
		_turn("tail%d" % (i + 1), sway * 0.025 + whip, sin(_t * 1.1 - i * 0.6) * 0.06 * (1.0 - lunge))
	_turn("sting", sin(_t * 2.6) * 0.1 - lunge * 0.3 + rear * 0.2)
	var beat := sin(_t * 1.6 + _walked * 1.1)
	var flare := maxf(rear, lunge)
	for side: Array in [["wing_l", -1.0], ["wing_r", 1.0]]:
		var s := float(side[1])
		_turn(side[0] + "1", 0.0, s * (-rear * 0.25 + lunge * 0.35), s * (beat * 0.16 + flare * 0.3))
		_turn(side[0] + "2", 0.0, s * -flare * 0.2, s * (sin(_t * 1.6 + _walked * 1.1 - 0.8) * 0.2 - 0.1 + flare * 0.2))
	if lunge > 0.05 and not _struck:
		_shoot()
	_struck = lunge > 0.05


## In the air. How high comes from the server ("alt" meta, metres): it glides between the heights and heaves with each
## stroke. It rears back with its talons coming up, then stoops head first with the wings swept behind it.
func _pose_flier(delta: float, rear: float, lunge: float) -> void:
	var want := float(get_meta("alt", 4.0))
	_alt = want if _alt < 0.0 or delta <= 0.0 else move_toward(_alt, want, delta * 9.0)
	var rate := 8.5 if kind == "harpy" else 5.0  # quick ragged strokes, or great slow ones
	var beat := sin(_t * rate)
	var trail := sin(_t * rate - 1.0)
	var dive := maxf(0.0, lunge)
	var laden := bool(get_meta("laden", false))
	if laden and _loot == null:
		_loot = _sack()
		add_child(_loot)
	if _loot != null:
		_loot.visible = laden
		_loot.position = Vector3(sin(_t * 3.0) * 0.12, _alt - 0.25, -0.1)
	# The whole animal flies: it is thrown up by each downstroke and sinks on the recovery, pitches with it, leans into
	# the way it is going, banks as it turns and never hangs quite still.
	var soar := 1.0 - maxf(rear, dive)
	var body := get_node("Body") as Node3D
	var heave := -sin(_t * rate - 0.9)
	body.position = Vector3(sin(_t * 0.9) * 0.22 * soar, _alt + (heave * 0.45 + sin(_t * 1.3) * 0.15) * soar, cos(_t * 1.1) * 0.15 * soar)
	var turned := 0.0 if delta <= 0.0 else wrapf(global_rotation.y - _facing, -PI, PI) / delta
	_facing = global_rotation.y
	_bank = lerpf(_bank, clampf(turned * 0.35, -0.5, 0.5), 1.0 - exp(-5.0 * delta))
	body.rotation.x = (cos(_t * rate - 0.9) * 0.18 - (0.45 if kind == "harpy" else 0.22) * _gait) * soar
	body.rotation.z = _bank + sin(_t * 0.9 + 1.0) * 0.1 * soar
	_turn("body", rear * 0.35 - dive * 0.55)
	for side: Array in [["l", -1.0], ["r", 1.0]]:
		var n := String(side[0])
		var s := float(side[1])
		_turn("wing_%s1" % n, 0.0, -s * dive * 0.75, s * ((beat * 0.5 - 0.12) * (1.0 - dive) + rear * 0.4))
		_turn("wing_%s2" % n, 0.0, -s * dive * 0.45, s * (trail * 0.42 * (1.0 - dive) + rear * 0.15 - dive * 0.3))
		var reach := maxf(rear, dive)
		_turn("leg_" + n, -0.3 + reach * 1.25 + sin(_t * 3.0 + s) * 0.06)
		_turn("foot_" + n, 0.25 - reach * 0.5)
		_turn("leg_%s_up" % n, -0.45 + reach * 0.9 + sin(_t * 2.3 + s) * 0.06)  # a griffin's four legs
		_turn("leg_%s_lo" % n, 0.35 - reach * 0.6)
		_turn("arm_%s_up" % n, 0.2 + reach * 1.0 + sin(_t * 2.3 - s) * 0.06)
		_turn("arm_%s_lo" % n, -0.7 + reach * 0.8)
	_turn("chest", trail * 0.03)
	_turn("neck", -rear * 0.3 + dive * 0.4 + sin(_t * 1.3) * 0.06, sin(_t * 0.7) * 0.2 * (1.0 - maxf(rear, dive)))
	_turn("head", -rear * 0.1 + dive * 0.15 + sin(_t * 1.7) * 0.05, sin(_t * 1.1) * 0.15 * (1.0 - maxf(rear, dive)))
	_turn("jaw", -0.03 - maxf(rear, dive) * 0.55 - maxf(0.0, sin(_t * 0.9)) * 0.08)
	_turn("tail", sin(_t * rate - 1.6) * 0.12 + rear * 0.3, sin(_t * 1.2) * 0.1)


# hydra.py's: bearing from dead ahead (degrees), head height, how far out the head hangs; neck 0 is the middle one
const NECKS := [[0.0, 3.1, 1.25], [-48.0, 2.45, 1.55], [48.0, 2.6, 1.5], [-105.0, 1.95, 1.6], [105.0, 2.1, 1.55]]
const JOINTS := 6


## Five necks, each swaying on its own, jaws working, the front three darting down to bite. A neck cut off ends at a
## raw stump (the same necks fall first as ever). The great body walks under them.
func _pose_hydra(rear: float, lunge: float) -> void:
	var told: Array = get_meta("heads", [])  # the server's word on each head (hydra_heads.gd); none in a menu or a test
	var delta := _t - _hydra_t
	_hydra_t = _t
	for i in told.size():
		_wind[i] = move_toward(float(_wind[i]), 1.0 if int(told[i]["phase"]) == 1 else 0.0, delta * 3.0)
		_hit[i] = move_toward(float(_hit[i]), 1.0 if int(told[i]["phase"]) == 2 else 0.0, delta * (12.0 if int(told[i]["phase"]) == 2 else 4.0))
	for i in NECKS.size():
		var bearing := deg_to_rad(float(NECKS[i][0]))
		var dir := Vector3(sin(bearing), 0, -cos(bearing))
		var side := dir.cross(Vector3.UP)
		var fire := i >= 3
		var head: Dictionary = told[i] if i < told.size() else {}
		var wind := float(_wind[i])
		var hit := float(_hit[i])
		var strike := lunge * (1.0 if i < 3 else 0.35)
		var rest_tip := dir * float(NECKS[i][2]) + Vector3(0, float(NECKS[i][1]), 0)
		var p0 := dir * 0.45 + Vector3(0, 1.15, 0)
		var rest_p1 := p0 + Vector3(0, 1.25, 0) - dir * 0.1
		var rest_p2 := rest_tip - dir * 0.75 + Vector3(0, 0.45, 0)
		var tip := rest_tip + side * sin(_t * 1.3 + i * 1.7) * 0.22 + Vector3(0, sin(_t * 1.9 + i * 2.3) * 0.14, 0)
		tip += dir * (sin(_t * 0.9 + i) * 0.12 - rear * 0.35) + Vector3(0, -1.25, -1.1) * strike
		if not head.is_empty():
			var aim := head["aim"] as Vector2
			var here := global_position
			var spot := global_transform.affine_inverse() * Vector3(aim.x, here.y + 0.7, aim.y)
			if fire:  # it rears, turns its mouth on the spot and throws its head forward as it spits
				var way := (spot - rest_tip).normalized()
				tip += Vector3(0, 0.35, 0) * wind - way * 0.3 * wind + way * 0.7 * hit
				if int(head["phase"]) != 0:
					_look[i] = way
			else:  # drawn back high, then down onto the spot
				tip += (Vector3(0, 0.75, 0) - dir * 0.55) * wind
				# the head comes down just short of the spot, so that it is seen landing and not only its neck
				tip = tip.lerp(p0 + (spot - p0).limit_length(4.6) - dir * 1.3 + Vector3(0, 0.5, 0), hit)
				strike = maxf(strike, hit)
		var p1 := rest_p1 + side * sin(_t * 1.1 + i) * 0.2
		var p2 := tip - dir * 0.75 + Vector3(0, 0.45, 0)
		var cut: bool = (i > 0 and i <= 5 - heads) if head.is_empty() else int(head["hp"]) <= 0
		var turned := Basis.IDENTITY
		var at := p0
		for k in (4 if cut else JOINTS):
			var t0 := float(k) / JOINTS
			var t1 := float(k + 1) / JOINTS
			at = p0.bezier_interpolate(p1, p2, tip, t0)
			var next := p0.bezier_interpolate(p1, p2, tip, t1)
			var was := p0.bezier_interpolate(rest_p1, rest_p2, rest_tip, t1) - p0.bezier_interpolate(rest_p1, rest_p2, rest_tip, t0)
			turned = Basis(Quaternion(was.normalized(), (next - at).normalized()))
			_place("n%d_%d" % [i, k + 1], turned, at)
		var stump := "n%d_stump" % i
		if cut:
			_place(stump, turned, p0.bezier_interpolate(p1, p2, tip, 4.0 / JOINTS))
			_shrink("n%d_5" % i)
			continue
		_shrink(stump)
		var rest_look := Basis.looking_at((dir + Vector3(0, -0.22, 0)).normalized())
		var look := (dir + Vector3(0, -0.22 - 0.3 * strike, 0) + side * sin(_t * 1.7 + i) * 0.18).normalized()
		if fire and maxf(wind, hit) > 0.05 and _look[i] != Vector3.ZERO:
			look = look.lerp(_look[i] as Vector3, maxf(wind, hit)).normalized()
		var d := Basis.looking_at(look) * rest_look.inverse()
		_place("n%d_head" % i, d, tip)
		if fire:  # the fire gathers in its mouth
			_glow(i, tip + look * 0.55, wind)
		var jaw: int = _ids.get("n%d_jaw" % i, -1)
		if jaw >= 0:
			var gape := 0.12 * maxf(0.0, sin(_t * 2.2 + i * 2.9)) + 0.55 * strike + 0.6 * rear + (0.7 * maxf(wind, hit) if fire else 0.4 * wind)
			var hinge := _skel.get_bone_global_rest(jaw).origin - rest_tip
			_place("n%d_jaw" % i, d * Basis(rest_look.x, -gape), tip + d * hinge)
	var step := _walked * 2.4
	for leg: Array in [["fl", -1.0, 0.0], ["fr", 1.0, PI], ["hl", -1.0, PI], ["hr", 1.0, 0.0]]:
		var p := step + float(leg[2])
		var swing := sin(p) * _gait
		var lift := maxf(0.0, cos(p)) * _gait
		_turn("leg_%s_up" % leg[0], lift * 0.12, float(leg[1]) * swing * 0.26, float(leg[1]) * lift * 0.14)
		_turn("leg_%s_lo" % leg[0], -lift * 0.2)
	for i in 3:
		_turn("tail%d" % (i + 1), 0.0, sin(_t * 1.1 - i * 0.9) * (0.08 + 0.07 * i) + sin(step) * 0.1 * _gait)


func _glow(i: int, at: Vector3, size: float) -> void:
	var ball := _glows.get(i) as MeshInstance3D
	if ball == null:
		var mesh := SphereMesh.new()
		mesh.radius = 0.3
		mesh.height = 0.6
		var m := StandardMaterial3D.new()
		m.shading_mode = BaseMaterial3D.SHADING_MODE_UNSHADED
		m.albedo_color = Color(1.0, 0.6, 0.05)
		ball = MeshInstance3D.new()
		ball.mesh = mesh
		ball.material_override = m
		add_child(ball)
		_glows[i] = ball
	ball.visible = size > 0.05
	ball.position = at
	ball.scale = Vector3.ONE * maxf(size, 0.01)


## Puts a bone at `at` (the model's own space), turned by `turn` from how it rests. Parents must be placed first.
func _place(bone: String, turn: Basis, at: Vector3) -> void:
	var i: int = _ids.get(bone, -1)
	if i >= 0:
		_skel.set_bone_global_pose(i, Transform3D(turn * _skel.get_bone_global_rest(i).basis, at))


func _shrink(bone: String) -> void:
	var i: int = _ids.get(bone, -1)
	if i >= 0:
		_skel.set_bone_pose_scale(i, Vector3.ONE * 0.001)


## The chimera's breath: soft round puffs thrown from the mouth, swelling and reddening as they go. (Sprites moved
## by hand: this renderer drew a particle system's newest puffs as a black disc.)
func _breathe(delta: float) -> void:
	_fire_left = maxf(0.0, _fire_left - delta)
	if _mouth == null or not is_inside_tree():
		return
	if _fire_left > 0.0:
		var ahead := -global_basis.z.normalized()
		var from := _mouth.global_position + ahead * 0.55 + Vector3(0, -0.18, 0)
		for n in int(ceil(delta * 130.0)):
			var puff := _puff()
			var way := (ahead + Vector3(randf_range(-0.4, 0.4), randf_range(-0.12, 0.2), randf_range(-0.4, 0.4))).normalized()
			_flames.append([puff, from, way * randf_range(9.0, 13.0), 0.0])
	for k in range(_flames.size() - 1, -1, -1):
		var f: Array = _flames[k]
		f[3] = float(f[3]) + delta
		var age := float(f[3]) / 0.55
		var puff := f[0] as Sprite3D
		if age >= 1.0:
			puff.queue_free()
			_flames.remove_at(k)
			continue
		puff.global_position = (f[1] as Vector3) + (f[2] as Vector3) * float(f[3]) + Vector3(0, age * age * 0.35, 0)
		puff.pixel_size = lerpf(0.004, 0.026, age)
		var heat := Color(1.0, 0.85, 0.3).lerp(Color(1.0, 0.36, 0.02), minf(1.0, age * 2.2))
		if age > 0.5:
			heat = heat.lerp(Color(0.5, 0.05, 0.01), (age - 0.5) * 2.0)
		heat.a = 0.85 * (1.0 - age * age)
		puff.modulate = heat


func _puff() -> Sprite3D:
	if _soft == null:
		var soft := GradientTexture2D.new()
		soft.width = 64
		soft.height = 64
		soft.fill = GradientTexture2D.FILL_RADIAL
		soft.fill_from = Vector2(0.5, 0.5)
		soft.fill_to = Vector2(1.0, 0.5)
		var edge := Gradient.new()
		edge.offsets = PackedFloat32Array([0.0, 0.45, 1.0])
		edge.colors = PackedColorArray([Color(1, 1, 1, 1), Color(1, 1, 1, 0.65), Color(1, 1, 1, 0)])
		soft.gradient = edge
		_soft = soft
	var p := Sprite3D.new()
	p.texture = _soft
	p.billboard = BaseMaterial3D.BILLBOARD_ENABLED
	p.shaded = false
	p.top_level = true
	add_child(p)
	return p
