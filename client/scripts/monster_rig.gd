extends Node3D
## The monsters, put together in code so that each moves its own way (the Hydra is in hydra_rig.gd). Faces -Z.
## A view tells it how the fight stands with two metas on this node: "lunge" (0..1, the strike) and "rear" (0..1,
## gathering itself). Legs walk by how far the node has actually moved.

const BONE := Color(0.93, 0.89, 0.74)
const DARK := Color(0.13, 0.07, 0.06)
const EYE := Color(1.0, 0.85, 0.15)

static var _mats: Dictionary = {}

var kind := "chimera"
var _legs: Array = []      # [hip pivot, knee pivot, swing phase]
var _tail: Array = []      # segments, then knots
var _knots: Array = []
var _wings: Array = []     # [pivot, side]
var _head: Node3D
var _jaw: Node3D
var _tail_head: Node3D
var _neck2: Node3D         # the chimera's goat
var _fire: CPUParticles3D
var _fire_left := 0.0
var _struck := false
var _walked := 0.0
var _arms: Array = []      # the cyclops's shoulders, and how far out each side is
var _held: Node3D          # the boulder between its hands
var _alt := 4.0            # a flier's height off the ground
var _gait := 0.0
var _last := Vector3.INF
var _t := 0.0


func _init(what := "chimera") -> void:
	kind = what
	_t = randf() * 10.0


func _ready() -> void:
	if has_node("Body"):
		return  # a copy of a dead one (the view's topple): it keeps the pose it was copied in and lies still
	var body := Node3D.new()
	body.name = "Body"
	add_child(body)
	if kind == "manticore":
		_manticore(body)
	elif kind == "cyclops":
		_cyclops(body)
	elif kind == "harpy":
		_harpy(body)
	elif kind == "griffin":
		_griffin(body)
	else:
		_chimera(body)
	_pose(0.0)


func _process(delta: float) -> void:
	_t += delta
	if _head == null and has_node("Body"):  # a dead copy: one that was flying drops
		var body := get_node("Body") as Node3D
		body.position.y = move_toward(body.position.y, 0.0, delta * 9.0)
	_pose(delta)


# ---- movement ---------------------------------------------------------------------------------

func _pose(delta: float) -> void:
	if _head == null:
		return  # a dead copy
	var lunge := float(get_meta("lunge", 0.0))
	var rear := float(get_meta("rear", 0.0))
	var here := global_position if is_inside_tree() else position
	var went := 0.0 if _last == Vector3.INF else Vector2(here.x - _last.x, here.z - _last.z).length()
	_last = here
	_walked += went
	_gait = move_toward(_gait, 1.0 if went > 0.4 * delta and delta > 0.0 else 0.0, delta * 5.0)
	for leg: Array in _legs:
		var s := sin(_walked * 2.3 + float(leg[2])) * _gait
		(leg[0] as Node3D).rotation.x = s * 0.55
		(leg[1] as Node3D).rotation.x = -maxf(0.0, s) * 0.6
	for w: Array in _wings:
		var beat := sin(_t * (2.0 + 5.0 * _gait)) * (0.16 + 0.2 * _gait) + rear * 0.55
		if flies():  # great slow strokes for the griffin, quick ones for the harpy; swept back to dive
			var rate := 11.0 if kind == "harpy" else 6.5
			(w[0] as Node3D).rotation.z = float(w[1]) * (sin(_t * rate) * 0.55 * (1.0 - lunge) + 0.12 + rear * 0.5)
			(w[0] as Node3D).rotation.y = -float(w[1]) * lunge * 0.8
		else:
			(w[0] as Node3D).rotation.z = float(w[1]) * (0.25 + beat)
	if kind == "manticore":
		_pose_sting(lunge, rear)
	elif kind == "cyclops":
		_pose_throw(lunge, rear)
	elif flies():
		_pose_flight(delta, lunge, rear)
	else:
		_pose_chimera(delta, lunge, rear)


func _pose_sting(lunge: float, rear: float) -> void:
	# the tail arches over the back; drawn up and back to gather, then thrown far out ahead
	var p0 := Vector3(0, 1.25, 1.0)
	var p1 := Vector3(0, 3.1 + rear * 0.6, 2.0 + rear * 0.3).lerp(Vector3(0, 3.4, 0.2), lunge)
	var p2 := Vector3(0, 3.7 + rear * 0.5, 0.2 + rear * 0.9).lerp(Vector3(0, 3.0, -3.0), lunge)
	var tip := Vector3(sin(_t * 1.6) * 0.25, 2.85 + sin(_t * 2.1) * 0.12 + rear * 0.3, -0.5 + rear * 0.8).lerp(Vector3(0, 0.9, -5.4), lunge)
	_chain(p0, p1, p2, tip)
	_tail_head.position = tip
	var down := (tip - p2).normalized()
	_tail_head.basis = Basis.looking_at(down, Vector3.BACK if absf(down.y) > 0.95 else Vector3.UP)
	_head.rotation.x = sin(_t * 1.4) * 0.07 + rear * 0.25 - lunge * 0.2
	_jaw.rotation.x = -0.1 - 0.35 * maxf(rear, lunge)


func _pose_chimera(delta: float, lunge: float, rear: float) -> void:
	var sway := sin(_t * 1.7)
	var p0 := Vector3(0, 1.25, 1.1)
	var p1 := Vector3(sway * 0.5, 1.0, 2.2)
	var p2 := Vector3(-sway * 0.7, 2.6, 2.3)
	var tip := Vector3(sin(_t * 2.3) * 0.5, 2.55 + rear * 0.4, 1.35 - rear * 0.2)
	_chain(p0, p1, p2, tip)
	_tail_head.position = tip
	_tail_head.basis = Basis.looking_at(Vector3(sin(_t * 1.1) * 0.5, -0.25, -1).normalized(), Vector3.UP)
	_neck2.rotation = Vector3(sin(_t * 1.3) * 0.12 - rear * 0.2, sin(_t * 0.8) * 0.45, 0)
	_head.rotation.x = sin(_t * 1.4) * 0.05 + rear * 0.45 - lunge * 0.15  # head back to draw breath
	_jaw.rotation.x = -0.12 - 0.55 * maxf(rear, lunge)
	if lunge > 0.05 and not _struck:
		_fire_left = 0.55
	_struck = lunge > 0.05
	_fire_left = maxf(0.0, _fire_left - delta)
	_fire.emitting = _fire_left > 0.0


func _chain(p0: Vector3, p1: Vector3, p2: Vector3, p3: Vector3) -> void:
	var last := p0
	for i in _tail.size():
		var at := p0.bezier_interpolate(p1, p2, p3, float(i + 1) / _tail.size())
		var d := at - last
		var span := maxf(d.length(), 0.01)
		var y := d / span
		var x := y.cross(Vector3.FORWARD if absf(y.z) < 0.9 else Vector3.RIGHT).normalized()
		(_tail[i] as Node3D).transform = Transform3D(Basis(x, y * span, x.cross(y)), last + d * 0.5)
		(_knots[i] as Node3D).position = at
		last = at


# ---- the chimera: a lion with a goat rising from its back and a serpent for a tail --------------

func _chimera(body: Node3D) -> void:
	var hide := Color(0.86, 0.48, 0.14)
	var mane := Color(0.42, 0.10, 0.05)
	var goat := Color(0.82, 0.80, 0.74)
	var snake := Color(0.20, 0.50, 0.22)
	_ball(body, 0.66, hide, Vector3(0, 1.25, -0.45), Vector3(1.0, 1.0, 1.15))
	_ball(body, 0.54, hide, Vector3(0, 1.2, 0.3), Vector3(0.95, 0.95, 1.3))
	_ball(body, 0.52, hide.darkened(0.2), Vector3(0, 1.22, 0.85), Vector3(0.95, 1.0, 1.0))
	for sx: float in [-1.0, 1.0]:
		_leg(body, Vector3(sx * 0.5, 1.15, -0.6), 0.2, hide, hide.darkened(0.15), 0.0 if sx < 0 else PI, false)
		_leg(body, Vector3(sx * 0.46, 1.15, 0.8), 0.17, hide.darkened(0.25), Color(0.3, 0.2, 0.14), PI if sx < 0 else 0.0, true)
	_head = _pivot(body, Vector3(0, 1.65, -1.15))
	for i in 11:  # the mane: a ruff of spikes round the face
		var a := TAU * i / 11.0
		var out := Vector3(cos(a), sin(a), 0.35).normalized()
		_point(_head, Vector3(cos(a) * 0.4, sin(a) * 0.4, 0.05), out, 0.55, 0.19, mane)
	_ball(_head, 0.4, hide, Vector3(0, 0, -0.15), Vector3(1.0, 0.95, 1.0))
	_ball(_head, 0.21, hide.lightened(0.25), Vector3(0, -0.08, -0.52), Vector3(1.2, 0.75, 1.0))
	_ball(_head, 0.07, DARK, Vector3(0, -0.01, -0.73), Vector3(1.3, 0.8, 1.0))
	for sx: float in [-1.0, 1.0]:
		_ball(_head, 0.075, EYE, Vector3(sx * 0.19, 0.12, -0.47), Vector3.ONE, 1.4)
		_point(_head, Vector3(sx * 0.3, 0.3, -0.1), Vector3(sx * 0.4, 1, 0), 0.24, 0.11, hide)
		_point(_head, Vector3(sx * 0.1, -0.18, -0.64), Vector3.DOWN, 0.2, 0.04, BONE)
	_jaw = _pivot(_head, Vector3(0, -0.2, -0.2))
	_ball(_jaw, 0.19, hide.darkened(0.1), Vector3(0, -0.07, -0.26), Vector3(1.0, 0.5, 1.6))
	_ball(_jaw, 0.13, Color(0.7, 0.15, 0.1), Vector3(0, -0.01, -0.28), Vector3(1.0, 0.25, 1.6))
	# the goat: pale, on its own neck from the middle of the back, with great curled horns
	_neck2 = _pivot(body, Vector3(0, 1.55, 0.05))
	_limb(_neck2, Vector3.ZERO, Vector3(0, 1.0, -0.3), 0.27, 0.16, goat)
	var gh := _pivot(_neck2, Vector3(0, 1.12, -0.38))
	_ball(gh, 0.24, goat, Vector3.ZERO, Vector3(0.9, 1.0, 1.0))
	_limb(gh, Vector3(0, -0.02, -0.1), Vector3(0, -0.18, -0.5), 0.17, 0.1, goat)
	_point(gh, Vector3(0, -0.22, -0.38), Vector3(0, -1, 0.15), 0.38, 0.09, goat.darkened(0.35))  # beard
	for sx: float in [-1.0, 1.0]:
		_ball(gh, 0.055, Color(1.0, 0.3, 0.1), Vector3(sx * 0.16, 0.06, -0.2), Vector3.ONE, 1.4)
		var horn := [Vector3(sx * 0.12, 0.18, 0), Vector3(sx * 0.3, 0.55, 0.12), Vector3(sx * 0.5, 0.56, 0.48), Vector3(sx * 0.62, 0.24, 0.55), Vector3(sx * 0.66, 0.08, 0.28)]
		for i in horn.size() - 1:
			_limb(gh, horn[i], horn[i + 1], 0.12 - 0.022 * i, 0.098 - 0.022 * i, DARK.lightened(0.18))
	# the serpent tail
	for i in 9:
		var r := lerpf(0.2, 0.11, i / 9.0)
		_tail.append(_tube(body, r, r, 1.0, snake, Vector3.ZERO))
		_knots.append(_ball(body, r, snake if i % 2 == 0 else snake.lightened(0.25), Vector3.ZERO))
	_tail_head = _pivot(body, Vector3.ZERO)
	_ball(_tail_head, 0.22, snake, Vector3(0, 0, -0.12), Vector3(1.1, 0.65, 1.4))
	for sx: float in [-1.0, 1.0]:
		_ball(_tail_head, 0.055, EYE, Vector3(sx * 0.13, 0.08, -0.26), Vector3.ONE, 1.4)
		_point(_tail_head, Vector3(sx * 0.07, -0.07, -0.36), Vector3.DOWN, 0.16, 0.03, BONE)
	_point(_tail_head, Vector3(0, -0.05, -0.42), Vector3(0, -0.15, -1), 0.3, 0.025, Color(0.9, 0.1, 0.2))
	_fire = _flames()
	_head.add_child(_fire)
	_fire.position = Vector3(0, -0.15, -0.75)


func _flames() -> CPUParticles3D:
	var p := CPUParticles3D.new()
	p.emitting = false
	p.amount = 180
	p.lifetime = 0.55
	p.local_coords = false
	p.direction = Vector3(0, -0.06, -1)
	p.spread = 24.0
	p.gravity = Vector3(0, 1.5, 0)
	p.initial_velocity_min = 10.0
	p.initial_velocity_max = 14.0
	var m := SphereMesh.new()
	m.radius = 0.27
	m.height = 0.54
	m.radial_segments = 5
	m.rings = 3
	var mat := StandardMaterial3D.new()
	mat.shading_mode = BaseMaterial3D.SHADING_MODE_UNSHADED
	mat.vertex_color_use_as_albedo = true
	mat.transparency = BaseMaterial3D.TRANSPARENCY_ALPHA
	m.material = mat
	p.mesh = m
	var grow := Curve.new()
	grow.add_point(Vector2(0, 0.35))
	grow.add_point(Vector2(1, 2.4))
	p.scale_amount_curve = grow
	var heat := Gradient.new()
	heat.colors = PackedColorArray([Color(1.0, 0.95, 0.5, 0.95), Color(1.0, 0.5, 0.05, 0.85), Color(0.7, 0.1, 0.02, 0.0)])
	heat.offsets = PackedFloat32Array([0.0, 0.45, 1.0])
	p.color_ramp = heat
	return p


# ---- the fliers ---------------------------------------------------------------------------------

func flies() -> bool:
	return kind == "harpy" or kind == "griffin"


## How high it is comes from the server ("alt" meta, metres); it glides between the heights and bobs on its strokes.
func _pose_flight(delta: float, lunge: float, rear: float) -> void:
	var body := get_node("Body") as Node3D
	_alt = float(get_meta("alt", 4.0)) if delta <= 0.0 else move_toward(_alt, float(get_meta("alt", 4.0)), delta * 9.0)
	body.position.y = _alt + sin(_t * (5.5 if kind == "harpy" else 3.2)) * 0.18
	body.rotation.x = -0.45 * lunge + 0.35 * rear  # it rears up in the air, then stoops head first
	_head.rotation.x = sin(_t * 1.5) * 0.08 - rear * 0.3
	_jaw.rotation.x = -0.1 - 0.4 * maxf(rear, lunge)
	for a: Array in _arms:  # the talons come forward to seize
		(a[0] as Node3D).rotation.x = -0.25 + maxf(rear, lunge) * 1.2 + sin(_t * 3.0) * 0.06


func _harpy(body: Node3D) -> void:
	var skin := Color(0.80, 0.66, 0.60)
	var plume := Color(0.30, 0.20, 0.44)
	var tipc := Color(0.62, 0.45, 0.75)
	var shank := Color(0.95, 0.66, 0.15)
	_ball(body, 0.34, plume, Vector3(0, 0.85, 0.1), Vector3(1.0, 0.95, 1.5))
	_limb(body, Vector3(0, 0.95, -0.15), Vector3(0, 1.45, -0.35), 0.24, 0.2, skin)
	_ball(body, 0.27, plume, Vector3(0, 1.22, -0.27), Vector3(1.1, 0.8, 0.9))
	for i in [-1, 0, 1]:  # tail feathers
		_point(body, Vector3(i * 0.14, 0.85, 0.5), Vector3(i * 0.35, -0.1, 1), 0.85, 0.13, tipc if i == 0 else plume)
	_head = _pivot(body, Vector3(0, 1.72, -0.42))
	_ball(_head, 0.24, skin, Vector3.ZERO)
	for i in 7:  # wild hair streaming back
		var a := PI * i / 6.0
		_point(_head, Vector3(cos(a) * 0.17, sin(a) * 0.19, 0.06), Vector3(cos(a) * 0.5, sin(a) * 0.5 + 0.2, 1), 0.6, 0.09, DARK)
	_point(_head, Vector3(0, 0.0, -0.21), Vector3(0, -0.6, -1), 0.2, 0.065, shank)  # a beak of a nose
	for sx: float in [-1.0, 1.0]:
		_ball(_head, 0.05, Color(1.0, 0.25, 0.1), Vector3(sx * 0.1, 0.06, -0.2), Vector3.ONE, 1.6)
	_jaw = _pivot(_head, Vector3(0, -0.12, -0.1))
	_ball(_jaw, 0.1, skin.darkened(0.15), Vector3(0, -0.04, -0.08), Vector3(1.2, 0.5, 1.2))
	for sx: float in [-1.0, 1.0]:
		_feathers(body, sx, Vector3(sx * 0.2, 1.35, -0.2), 2.3, plume, tipc)
		var leg := _pivot(body, Vector3(sx * 0.2, 0.72, 0.1))
		_limb(leg, Vector3.ZERO, Vector3(0, -0.3, 0.15), 0.13, 0.08, plume)
		_limb(leg, Vector3(0, -0.3, 0.15), Vector3(0, -0.66, -0.05), 0.06, 0.05, shank)
		for t in [-1, 0, 1]:
			_point(leg, Vector3(0, -0.66, -0.05), Vector3(t * 0.45, -0.35, -1), 0.3, 0.045, DARK)
		_arms.append([leg, sx])


func _griffin(body: Node3D) -> void:
	var gold := Color(0.84, 0.60, 0.18)
	var white := Color(0.96, 0.94, 0.88)
	var brown := Color(0.40, 0.24, 0.10)
	var beak := Color(1.0, 0.72, 0.05)
	_ball(body, 0.52, gold, Vector3(0, 1.0, 0.55), Vector3(1.0, 1.0, 1.35))
	_ball(body, 0.62, brown, Vector3(0, 1.1, -0.3), Vector3(1.0, 1.0, 1.2))
	_limb(body, Vector3(0, 1.25, -0.65), Vector3(0, 1.95, -1.1), 0.42, 0.25, white)
	_head = _pivot(body, Vector3(0, 2.05, -1.18))
	_ball(_head, 0.33, white, Vector3.ZERO, Vector3(0.95, 1.0, 1.1))
	_limb(_head, Vector3(0, 0.02, -0.25), Vector3(0, -0.04, -0.65), 0.2, 0.12, beak)
	_point(_head, Vector3(0, -0.04, -0.62), Vector3(0, -1, -0.45), 0.3, 0.12, beak)  # the hook
	for sx: float in [-1.0, 1.0]:
		_ball(_head, 0.07, DARK, Vector3(sx * 0.25, 0.09, -0.19))
		_ball(_head, 0.035, EYE, Vector3(sx * 0.3, 0.1, -0.22), Vector3.ONE, 1.6)
		_point(_head, Vector3(sx * 0.18, 0.22, 0.05), Vector3(sx * 0.3, 1, 0.45), 0.5, 0.11, white)  # ear tufts
	_jaw = _pivot(_head, Vector3(0, -0.12, -0.2))
	_limb(_jaw, Vector3(0, -0.03, 0), Vector3(0, -0.08, -0.38), 0.11, 0.05, beak.darkened(0.2))
	for sx: float in [-1.0, 1.0]:
		_feathers(body, sx, Vector3(sx * 0.42, 1.5, -0.25), 3.1, brown, white)
		var fore := _pivot(body, Vector3(sx * 0.38, 0.9, -0.6))
		_limb(fore, Vector3.ZERO, Vector3(0, -0.45, 0.0), 0.2, 0.13, brown)
		_limb(fore, Vector3(0, -0.45, 0.0), Vector3(0, -0.8, -0.2), 0.09, 0.08, beak)
		for t in [-1, 0, 1]:
			_point(fore, Vector3(0, -0.8, -0.2), Vector3(t * 0.5, -0.4, -1), 0.34, 0.06, DARK)
		_arms.append([fore, sx])
		_limb(body, Vector3(sx * 0.35, 0.95, 0.75), Vector3(sx * 0.38, 0.4, 1.05), 0.24, 0.12, gold)
		_limb(body, Vector3(sx * 0.38, 0.4, 1.05), Vector3(sx * 0.38, 0.1, 0.8), 0.11, 0.1, gold)
		_ball(body, 0.15, gold.darkened(0.2), Vector3(sx * 0.38, 0.1, 0.72), Vector3(1.0, 0.7, 1.4))
	var tail := [Vector3(0, 1.05, 1.1), Vector3(0, 0.85, 1.65), Vector3(0, 1.05, 2.15), Vector3(0, 1.45, 2.4)]
	for i in tail.size() - 1:
		_limb(body, tail[i], tail[i + 1], 0.1, 0.08, gold)
	_ball(body, 0.2, brown, Vector3(0, 1.52, 2.45), Vector3(0.8, 1.2, 0.9))


## A feathered wing: a leading bone and a fan of long flight feathers, pale at the ends.
func _feathers(body: Node3D, sx: float, at: Vector3, span: float, main: Color, ends: Color) -> void:
	var w := _pivot(body, at)
	var elbow := Vector3(sx * span * 0.45, 0.2, -0.1)
	var tip := Vector3(sx * span, 0.05, 0.25)
	_limb(w, Vector3.ZERO, elbow, 0.12, 0.09, main)
	_limb(w, elbow, tip, 0.09, 0.03, main)
	var st := SurfaceTool.new()
	var st2 := SurfaceTool.new()
	st.begin(Mesh.PRIMITIVE_TRIANGLES)
	st2.begin(Mesh.PRIMITIVE_TRIANGLES)
	var count := 9
	for i in count:
		var f := float(i) / count
		var g := float(i + 0.85) / count
		var a := Vector3.ZERO.lerp(elbow, f * 2.0) if f < 0.5 else elbow.lerp(tip, f * 2.0 - 1.0)
		var b := Vector3.ZERO.lerp(elbow, g * 2.0) if g < 0.5 else elbow.lerp(tip, g * 2.0 - 1.0)
		var length := span * (0.28 + 0.2 * f)
		var back := Vector3(sx * f * 0.45, -0.08, 1.0).normalized() * length
		var am := a + back * 0.65
		var bm := b + back * 0.65
		for v: Vector3 in [a, am, b, b, am, bm]:
			st.add_vertex(v)
		for v: Vector3 in [am, (a + b) * 0.5 + back, bm]:
			st2.add_vertex(v)
	for pair: Array in [[st, main], [st2, ends]]:
		(pair[0] as SurfaceTool).generate_normals()
		var m := MeshInstance3D.new()
		m.mesh = (pair[0] as SurfaceTool).commit()
		var mat := _mat(pair[1]).duplicate() as StandardMaterial3D
		mat.cull_mode = BaseMaterial3D.CULL_DISABLED
		m.material_override = mat
		w.add_child(m)
	_wings.append([w, sx])


# ---- the cyclops: a one-eyed giant who tears up boulders and bowls them ------------------------

const ROCK := Color(0.45, 0.44, 0.42)
const ROCK_SPEED := 14.0  # these three are monster_moves.cpp's: what is drawn is what hits
const ROCK_ROLL := 1.3
const NOSE := 1.6


func _cyclops(body: Node3D) -> void:
	var skin := Color(0.45, 0.56, 0.62)
	var hide := Color(0.36, 0.20, 0.10)
	for sx: float in [-1.0, 1.0]:
		_leg(body, Vector3(sx * 0.5, 1.6, 0.05), 0.34, skin, skin.darkened(0.3), 0.0 if sx < 0 else PI, false)
	_ball(body, 0.62, hide, Vector3(0, 1.65, 0.05), Vector3(1.25, 0.7, 0.9))  # a hide about the hips
	_limb(body, Vector3(0, 1.7, 0.05), Vector3(0, 3.0, -0.1), 0.55, 0.9, skin)
	_ball(body, 0.88, skin, Vector3(0, 2.95, -0.08), Vector3(1.1, 0.75, 0.8))
	_head = _pivot(body, Vector3(0, 3.75, -0.25))
	_ball(_head, 0.55, skin, Vector3.ZERO, Vector3(1.0, 1.05, 0.95))
	_ball(_head, 0.26, Color(0.97, 0.95, 0.88), Vector3(0, 0.08, -0.4), Vector3(1.2, 0.9, 0.6))  # the one eye
	_ball(_head, 0.12, Color(0.95, 0.25, 0.05), Vector3(0, 0.08, -0.57), Vector3.ONE, 1.6)
	_limb(_head, Vector3(-0.34, 0.34, -0.42), Vector3(0.34, 0.34, -0.42), 0.09, 0.09, DARK)      # one brow
	_point(_head, Vector3(0, 0.5, -0.05), Vector3(0, 1, -0.2), 0.42, 0.13, BONE)                  # and a horn
	_jaw = _pivot(_head, Vector3(0, -0.28, -0.2))
	_ball(_jaw, 0.3, skin.darkened(0.15), Vector3(0, -0.08, -0.12), Vector3(1.1, 0.55, 1.0))
	for sx: float in [-1.0, 1.0]:
		_point(_jaw, Vector3(sx * 0.17, 0.02, -0.38), Vector3.UP, 0.2, 0.06, BONE)  # tusks
		var arm := _pivot(body, Vector3(sx * 1.02, 3.1, -0.08))
		_ball(arm, 0.36, skin, Vector3.ZERO)
		_limb(arm, Vector3.ZERO, Vector3(sx * 0.15, -0.95, 0.0), 0.3, 0.22, skin)
		_limb(arm, Vector3(sx * 0.15, -0.95, 0.0), Vector3(sx * 0.05, -1.75, -0.35), 0.24, 0.2, skin)
		_ball(arm, 0.28, skin.darkened(0.2), Vector3(sx * 0.05, -1.85, -0.4))
		_arms.append([arm, sx])
	_held = _boulder()
	body.add_child(_held)


func _boulder() -> Node3D:
	var n := Node3D.new()
	_ball(n, 0.85, ROCK, Vector3.ZERO, Vector3(1.0, 0.92, 1.05))
	_ball(n, 0.45, ROCK.darkened(0.2), Vector3(0.45, 0.3, -0.3))
	_ball(n, 0.4, ROCK.lightened(0.12), Vector3(-0.4, -0.2, -0.45))
	return n


func _pose_throw(lunge: float, rear: float) -> void:
	_head.rotation.x = sin(_t * 1.2) * 0.05 + rear * 0.2 - lunge * 0.3
	_jaw.rotation.x = -0.1 - 0.4 * maxf(rear, lunge)
	for a: Array in _arms:
		var swing := sin(_walked * 2.3 + (PI if float(a[1]) < 0 else 0.0)) * 0.35 * _gait
		var up := rear * 2.85 + lunge * 1.2
		(a[0] as Node3D).rotation = Vector3(up if up > 0.01 else swing, 0, -float(a[1]) * rear * 0.12)
	_held.visible = rear > 0.05
	_held.position = Vector3(0, lerpf(1.2, 5.2, rear), lerpf(-1.4, -0.1, rear))
	if lunge > 0.05 and not _struck:
		_bowl()
	_struck = lunge > 0.05


## The boulder leaves its hands: it drops, then rolls straight on as the server's does.
func _bowl() -> void:
	if not is_inside_tree():
		return
	var rock := _boulder()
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


# ---- the manticore: a red lion with a man's face, bat wings and a scorpion's tail ---------------

func _manticore(body: Node3D) -> void:
	var hide := Color(0.62, 0.11, 0.08)
	var mane := Color(0.16, 0.06, 0.05)
	var skin := Color(0.86, 0.62, 0.45)
	var shell := Color(0.30, 0.09, 0.07)
	_ball(body, 0.62, hide, Vector3(0, 1.15, -0.45), Vector3(1.0, 1.0, 1.15))
	_ball(body, 0.48, hide, Vector3(0, 1.1, 0.3), Vector3(0.9, 0.9, 1.35))
	_ball(body, 0.48, hide.darkened(0.2), Vector3(0, 1.15, 0.85), Vector3(1.0, 1.0, 1.0))
	for sx: float in [-1.0, 1.0]:
		_leg(body, Vector3(sx * 0.5, 1.05, -0.6), 0.19, hide, hide.darkened(0.3), 0.0 if sx < 0 else PI, false)
		_leg(body, Vector3(sx * 0.46, 1.05, 0.8), 0.18, hide.darkened(0.2), hide.darkened(0.4), PI if sx < 0 else 0.0, true)
		_wing(body, sx, Color(0.24, 0.05, 0.07), shell)
	_head = _pivot(body, Vector3(0, 1.6, -1.1))
	for i in 13:
		var a := TAU * i / 13.0
		var out := Vector3(cos(a), sin(a) * 0.9 + 0.1, 0.6).normalized()
		_point(_head, Vector3(cos(a) * 0.34, sin(a) * 0.36, 0.08), out, 0.65, 0.17, mane)
	_ball(_head, 0.36, skin, Vector3(0, 0, -0.14), Vector3(0.95, 1.05, 0.85))
	_point(_head, Vector3(0, 0.02, -0.42), Vector3(0, -0.45, -1), 0.2, 0.08, skin.darkened(0.1))  # nose
	_point(_head, Vector3(0, -0.28, -0.3), Vector3(0, -1, -0.25), 0.42, 0.17, mane)               # beard
	for sx: float in [-1.0, 1.0]:
		_ball(_head, 0.06, EYE, Vector3(sx * 0.14, 0.09, -0.42), Vector3.ONE, 1.4)
		_limb(_head, Vector3(sx * 0.04, 0.19, -0.44), Vector3(sx * 0.27, 0.25, -0.36), 0.035, 0.03, mane)  # brow
	_jaw = _pivot(_head, Vector3(0, -0.18, -0.18))
	_ball(_jaw, 0.15, skin.darkened(0.12), Vector3(0, -0.07, -0.2), Vector3(1.3, 0.55, 1.2))
	_ball(_jaw, 0.12, DARK, Vector3(0, -0.01, -0.24), Vector3(1.5, 0.3, 1.0))
	for sx: float in [-1.0, 1.0]:  # three rows of teeth, as the old writers have it; two fangs show
		_point(_jaw, Vector3(sx * 0.1, 0.02, -0.34), Vector3.UP, 0.14, 0.03, BONE)
		_point(_head, Vector3(sx * 0.13, -0.16, -0.46), Vector3.DOWN, 0.16, 0.035, BONE)
	for i in 10:
		var r := lerpf(0.24, 0.14, i / 10.0)
		_tail.append(_tube(body, r * 0.55, r * 0.55, 1.0, shell.darkened(0.3), Vector3.ZERO))
		_knots.append(_ball(body, r, shell if i % 2 == 0 else hide, Vector3.ZERO))
	_tail_head = _pivot(body, Vector3.ZERO)
	_ball(_tail_head, 0.3, shell, Vector3(0, 0, 0), Vector3(1.0, 1.0, 1.25))
	_point(_tail_head, Vector3(0, -0.03, -0.3), Vector3(0, -0.2, -1), 0.6, 0.12, DARK)
	_ball(_tail_head, 0.09, Color(0.75, 0.95, 0.2), Vector3(0, -0.2, -0.82), Vector3.ONE, 1.6)  # the venom


func _wing(body: Node3D, sx: float, skin: Color, bone: Color) -> void:
	var w := _pivot(body, Vector3(sx * 0.42, 1.55, -0.2))
	var tips := [Vector3(sx * 1.0, 1.15, 0.0), Vector3(sx * 2.3, 0.85, 0.35), Vector3(sx * 2.0, 0.1, 0.8), Vector3(sx * 1.25, 0.05, 1.15), Vector3(sx * 0.2, -0.1, 0.9)]
	var st := SurfaceTool.new()
	st.begin(Mesh.PRIMITIVE_TRIANGLES)
	for i in tips.size() - 1:
		for v: Vector3 in [Vector3.ZERO, tips[i], tips[i + 1]]:
			st.add_vertex(v)
	st.generate_normals()
	var m := MeshInstance3D.new()
	m.mesh = st.commit()
	var mat := _mat(skin).duplicate() as StandardMaterial3D
	mat.cull_mode = BaseMaterial3D.CULL_DISABLED
	m.material_override = mat
	w.add_child(m)
	_limb(w, Vector3.ZERO, tips[0], 0.09, 0.07, bone)
	for i in [1, 2, 3]:
		_limb(w, tips[0] if i < 3 else Vector3.ZERO, tips[i], 0.05, 0.02, bone)
	_point(w, tips[0], Vector3(0, 1, -0.4), 0.22, 0.05, BONE)
	_wings.append([w, sx])


# ---- pieces ------------------------------------------------------------------------------------

func _leg(body: Node3D, at: Vector3, r: float, upper: Color, lower: Color, phase: float, hind: bool) -> void:
	var hip := _pivot(body, at)
	var knee := Vector3(0, -at.y * 0.5, 0.22 if hind else -0.05)
	_limb(hip, Vector3.ZERO, knee, r * 1.25, r * 0.8, upper)
	var shin := _pivot(hip, knee)
	var foot := Vector3(0, -at.y * 0.5 + 0.08, -knee.z)
	_limb(shin, Vector3.ZERO, foot, r * 0.8, r * 0.6, upper)
	_ball(shin, r, lower, foot + Vector3(0, 0, -0.08), Vector3(1.0, 0.6, 1.4))
	_legs.append([hip, shin, phase])


static func _pivot(parent: Node3D, at: Vector3) -> Node3D:
	var n := Node3D.new()
	n.position = at
	parent.add_child(n)
	return n


static func _add(parent: Node3D, mesh: Mesh, c: Color, at: Vector3, glow := 0.0) -> MeshInstance3D:
	var m := MeshInstance3D.new()
	m.mesh = mesh
	m.material_override = _mat(c, glow)
	m.position = at
	parent.add_child(m)
	return m


static func _ball(parent: Node3D, r: float, c: Color, at: Vector3, stretch := Vector3.ONE, glow := 0.0) -> MeshInstance3D:
	var s := SphereMesh.new()
	s.radius = r
	s.height = r * 2.0
	s.radial_segments = 8
	s.rings = 4
	var m := _add(parent, s, c, at, glow)
	m.scale = stretch
	return m


static func _tube(parent: Node3D, top: float, bottom: float, height: float, c: Color, at: Vector3) -> MeshInstance3D:
	var t := CylinderMesh.new()
	t.top_radius = top
	t.bottom_radius = bottom
	t.height = height
	t.radial_segments = 6
	t.rings = 1
	return _add(parent, t, c, at)


## A tapered limb from a to b.
static func _limb(parent: Node3D, a: Vector3, b: Vector3, ra: float, rb: float, c: Color) -> void:
	var d := b - a
	var m := _tube(parent, rb, ra, d.length(), c, (a + b) * 0.5)
	m.quaternion = Quaternion(Vector3.UP, d.normalized())


## A spike with its base at `at`, pointing along `dir`.
static func _point(parent: Node3D, at: Vector3, dir: Vector3, length: float, r: float, c: Color) -> void:
	var d := dir.normalized()
	var m := _tube(parent, 0.0, r, length, c, at + d * length * 0.5)
	m.quaternion = Quaternion(Vector3(0, 0, 1) if d.y < -0.999 else Vector3.UP, PI) if d.y < -0.999 else Quaternion(Vector3.UP, d)


static func _mat(c: Color, glow := 0.0) -> StandardMaterial3D:
	var key := [c, glow]
	if not _mats.has(key):
		var m := StandardMaterial3D.new()
		m.albedo_color = c
		m.roughness = 0.85
		if glow > 0.0:
			m.emission_enabled = true
			m.emission = c
			m.emission_energy_multiplier = glow
		_mats[key] = m
	return _mats[key]
