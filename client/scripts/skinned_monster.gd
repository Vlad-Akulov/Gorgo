extends Node3D
## A monster sculpted in Blender (tools/assets/blender/) with a skeleton, moved bone by bone from code. Faces -Z.
## A view tells it how the fight stands with two metas on this node, as for monster_rig.gd: "lunge" (0..1, the
## strike) and "rear" (0..1, gathering itself). Legs walk by how far the node has actually moved.

const SIZE := {"chimera": 1.25, "manticore": 1.2, "cyclops": 1.0, "harpy": 1.05, "griffin": 1.1}  # the sculpt is scaled to the size the server's hitbox was set for
const FAR_M := 40.0              # beyond this the light mesh stands in

static var _templates: Dictionary = {}

var kind := "chimera"
var _skel: Skeleton3D
var _ids: Dictionary = {}       # bone name -> index
var _rest: Dictionary = {}      # index -> [parent's global rest basis inverted, own global rest basis]
var _mouth: BoneAttachment3D
var _flames: Array = []          # [puff, from, velocity, age]
static var _soft: GradientTexture2D
var _fire_left := 0.0
var _alt := -1.0              # a flier's height off the ground, metres
var _held: Node3D              # the cyclops's boulder while he heaves it up
var _struck := false
var _walked := 0.0
var _gait := 0.0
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
	for mi: MeshInstance3D in body.find_children("*", "MeshInstance3D", true, false):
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
	_turn("hips", 0.0, sin(step) * 0.09 * _gait, sin(step) * 0.05 * _gait)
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
	_gait = move_toward(_gait, 1.0 if went > 0.4 * delta and delta > 0.0 else 0.0, delta * 4.0)
	var step := _walked * 2.2
	if kind == "cyclops":
		_pose_cyclops(rear, lunge)
		return
	if flies():
		_pose_flier(delta, rear, lunge)
		return
	# a cat's walk: hind, then fore on the same side, then the other hind and fore
	for leg: Array in [["hl_l", 0.0, true], ["fl_l", 0.25, false], ["hl_r", 0.5, true], ["fl_r", 0.75, false]]:
		var p := step + float(leg[1]) * TAU
		var swing := sin(p) * _gait
		var lift := maxf(0.0, cos(p)) * _gait  # off the ground while it comes forward
		if leg[2]:
			_turn(leg[0] + "_up", swing * 0.36 + lift * 0.12 + rear * 0.22)
			_turn(leg[0] + "_lo", -lift * 0.42 - rear * 0.38)
			_turn(leg[0] + "_paw", lift * 0.34 + rear * 0.18)
		else:
			_turn(leg[0] + "_up", swing * 0.34 + lift * 0.1 - rear * 0.1)
			_turn(leg[0] + "_lo", lift * 0.25 + rear * 0.22)
			_turn(leg[0] + "_paw", -lift * 0.9 - rear * 0.12)
	var breath := sin(_t * 2.1)
	_turn("hips", sin(step * 2.0) * 0.025 * _gait, sin(step) * 0.05 * _gait)
	_turn("spine", -rear * 0.05, -sin(step) * 0.03 * _gait)
	_turn("chest", breath * 0.012 - rear * 0.12 + lunge * 0.06, -sin(step) * 0.04 * _gait)
	# head back to draw breath, then thrust out low to pour it
	_turn("neck", breath * 0.025 + rear * 0.34 - lunge * 0.22, sin(_t * 0.7) * 0.14 * (1.0 - maxf(rear, lunge)))
	_turn("head", sin(_t * 1.1) * 0.04 + rear * 0.18 + lunge * 0.08, sin(_t * 0.9 + 1.0) * 0.08 * (1.0 - maxf(rear, lunge)))
	_turn("jaw", -0.02 - maxf(0.0, breath) * 0.06 - rear * 0.25 - lunge * 0.4)
	if kind == "chimera":
		_pose_chimera(rear, lunge)
	elif kind == "manticore":
		_pose_manticore(rear, lunge)
	_breathe(delta)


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


## In the air. How high comes from the server ("alt" meta, metres): it glides between the heights and heaves with each
## stroke. It rears back with its talons coming up, then stoops head first with the wings swept behind it.
func _pose_flier(delta: float, rear: float, lunge: float) -> void:
	var want := float(get_meta("alt", 4.0))
	_alt = want if _alt < 0.0 or delta <= 0.0 else move_toward(_alt, want, delta * 9.0)
	var rate := 8.5 if kind == "harpy" else 5.0  # quick ragged strokes, or great slow ones
	var beat := sin(_t * rate)
	var trail := sin(_t * rate - 1.0)
	var dive := maxf(0.0, lunge)
	(get_node("Body") as Node3D).position.y = _alt - beat * 0.14 * (1.0 - dive)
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
