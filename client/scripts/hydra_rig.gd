extends Node3D
## The Hydra, put together in code so that its necks can move: five serpent necks on a slime mound, each swaying on
## its own, jaws that open, and a strike with the front heads. Faces -Z. A view tells it how the fight stands with
## two metas on this node: "lunge" (0..1, the bite) and "rear" (0..1, gathering itself). A cut neck is a raw stump.

const SKIN := Color(0.25, 0.45, 0.22)
const BELLY := Color(0.50, 0.62, 0.30)
const GLOW := Color(0.85, 0.95, 0.20)
const MAW := Color(0.45, 0.08, 0.10)
const SEGMENTS := 7
# [bearing from dead ahead (degrees), head height, how far out the head hangs]; neck 0 is the middle one
const NECKS := [[0.0, 3.1, 1.25], [-48.0, 2.45, 1.55], [48.0, 2.6, 1.5], [-105.0, 1.95, 1.6], [105.0, 2.1, 1.55]]

static var _mats: Dictionary = {}

var heads := 5
var _necks: Array = []  # {dir, side, height, reach, cut, seg: [], knot: [], head, jaw}
var _t := 0.0


func _init(count := 5) -> void:
	heads = count
	_t = randf() * 10.0


func _ready() -> void:
	if has_node("Mound"):
		return  # a copy of a dead one (the view's topple): it keeps the pose it was copied in and lies still
	_mound()
	for i in NECKS.size():
		_necks.append(_neck(i, i > 0 and i <= 5 - heads))  # the same necks fall first as ever
	_pose()


func _process(delta: float) -> void:
	_t += delta
	_pose()


func _pose() -> void:
	var lunge := float(get_meta("lunge", 0.0))
	var rear := float(get_meta("rear", 0.0))
	for i in _necks.size():
		var n: Dictionary = _necks[i]
		var dir: Vector3 = n["dir"]
		var side: Vector3 = n["side"]
		var strike := lunge * (1.0 if i < 3 else 0.35)  # the front three do the biting
		var tip := dir * float(n["reach"]) + Vector3(0, float(n["height"]), 0)
		tip += side * sin(_t * 1.3 + i * 1.7) * 0.22 + Vector3(0, sin(_t * 1.9 + i * 2.3) * 0.14, 0)
		tip += dir * sin(_t * 0.9 + i) * 0.12 - dir * rear * 0.35
		tip += Vector3(0, -1.25, -1.1) * strike
		var p0 := dir * 0.35 + Vector3(0, 0.95, 0)
		var p1 := p0 + Vector3(0, 1.25, 0) - dir * 0.1 + side * sin(_t * 1.1 + i) * 0.2
		var p2 := tip - dir * 0.75 + Vector3(0, 0.45, 0)
		var last := p0
		var shown := 4 if n["cut"] else SEGMENTS
		for s in SEGMENTS:
			var at := p0.bezier_interpolate(p1, p2, tip, float(s + 1) / SEGMENTS)
			if s < shown:
				_span(n["seg"][s], last, at)
				(n["knot"][s] as Node3D).position = at
			last = at
		if n["cut"]:
			(n["head"] as Node3D).position = p0.bezier_interpolate(p1, p2, tip, 4.0 / SEGMENTS)
			continue
		var head := n["head"] as Node3D
		var look := (dir + Vector3(0, -0.22 - 0.3 * strike, 0) + side * sin(_t * 1.7 + i) * 0.18).normalized()
		head.position = tip
		head.basis = Basis.looking_at(look, Vector3.UP)
		var gape := 0.12 + 0.12 * maxf(0.0, sin(_t * 2.2 + i * 2.9)) + 0.55 * strike + 0.6 * rear
		(n["jaw"] as Node3D).rotation.x = -gape


func _span(m: MeshInstance3D, a: Vector3, b: Vector3) -> void:
	var d := b - a
	var len := maxf(d.length(), 0.01)
	var y := d / len
	var x := y.cross(Vector3.FORWARD if absf(y.z) < 0.9 else Vector3.RIGHT).normalized()
	m.transform = Transform3D(Basis(x, y * len, x.cross(y)), a + d * 0.5)


func _neck(i: int, cut: bool) -> Dictionary:
	var bearing := deg_to_rad(float(NECKS[i][0]))
	var dir := Vector3(sin(bearing), 0, -cos(bearing))
	var n := {"dir": dir, "side": dir.cross(Vector3.UP), "height": NECKS[i][1], "reach": NECKS[i][2], "cut": cut, "seg": [], "knot": []}
	for s in (4 if cut else SEGMENTS):
		var r0 := lerpf(0.36, 0.19, float(s) / SEGMENTS)
		var r1 := lerpf(0.36, 0.19, float(s + 1) / SEGMENTS)
		n["seg"].append(_add(self, _tube(r1, r0, 1.0, 6), _mat(SKIN), Vector3.ZERO))
		var knot := _add(self, _ball(r1 * 1.02, 6), _mat(BELLY if s % 2 == 0 else SKIN), Vector3.ZERO)
		n["knot"].append(knot)
	var head := Node3D.new()
	add_child(head)
	n["head"] = head
	if cut:
		_add(head, _ball(0.27, 6), _mat(GLOW, 0.8), Vector3.ZERO).scale = Vector3(1, 0.6, 1)
		return n
	# skull and upper jaw (the head looks along -Z)
	_add(head, _ball(0.3, 7), _mat(SKIN), Vector3(0, 0.03, -0.05)).scale = Vector3(1.05, 0.8, 1.15)
	var snout := _add(head, _tube(0.11, 0.24, 0.55, 5), _mat(SKIN), Vector3(0, 0.03, -0.48))
	snout.rotation.x = -PI / 2.0
	snout.scale = Vector3(1.1, 1, 0.55)
	_add(head, _box(Vector3(0.24, 0.02, 0.45)), _mat(MAW), Vector3(0, -0.07, -0.45))
	for sx: float in [-1.0, 1.0]:
		_add(head, _ball(0.075, 5), _mat(GLOW, 1.2), Vector3(sx * 0.2, 0.15, -0.26))
		_add(head, _box(Vector3(0.16, 0.07, 0.24)), _mat(SKIN), Vector3(sx * 0.2, 0.23, -0.2)).rotation.z = -sx * 0.35  # brow
		var horn := _add(head, _tube(0.0, 0.07, 0.42, 4), _mat(BELLY), Vector3(sx * 0.19, 0.22, 0.24))
		horn.rotation = Vector3(deg_to_rad(65), sx * 0.35, 0)
		_add(head, _tube(0.035, 0.0, 0.2, 4), _mat(Color(0.95, 0.95, 0.82)), Vector3(sx * 0.09, -0.16, -0.66))
	var jaw := Node3D.new()
	jaw.position = Vector3(0, -0.08, -0.05)
	head.add_child(jaw)
	var chin := _add(jaw, _tube(0.08, 0.19, 0.58, 5), _mat(BELLY), Vector3(0, -0.06, -0.36))
	chin.rotation.x = -PI / 2.0
	chin.scale = Vector3(1.05, 1, 0.45)
	_add(jaw, _box(Vector3(0.18, 0.02, 0.4)), _mat(MAW), Vector3(0, -0.005, -0.34))
	for sx: float in [-1.0, 1.0]:
		_add(jaw, _tube(0.0, 0.028, 0.13, 4), _mat(Color(0.95, 0.95, 0.82)), Vector3(sx * 0.07, 0.05, -0.58))
	n["jaw"] = jaw
	return n


func _mound() -> void:
	_add(self, _tube(1.1, 1.8, 0.9, 10), _mat(SKIN.darkened(0.25)), Vector3(0, 0.45, 0)).name = "Mound"
	_add(self, _ball(1.1, 10), _mat(SKIN.darkened(0.1)), Vector3(0, 0.9, 0)).scale = Vector3(1, 0.36, 1)
	for i in 6:
		var a := TAU * i / 6.0 + 0.1
		var spine := _add(self, _tube(0.0, 0.14, 0.65, 4), _mat(GLOW, 0.5), Vector3(cos(a) * 1.5, 0.66, sin(a) * 1.5))
		spine.rotation = Vector3(sin(a) * 0.35, 0, -cos(a) * 0.35)
		var coil := _add(self, _ball(0.55, 7), _mat(SKIN if i % 2 == 0 else BELLY.darkened(0.3)), Vector3(cos(a + 0.5) * 1.35, 0.22, sin(a + 0.5) * 1.35))
		coil.scale = Vector3(1, 0.55, 1)


static func _add(parent: Node3D, mesh: Mesh, mat: Material, at: Vector3) -> MeshInstance3D:
	var m := MeshInstance3D.new()
	m.mesh = mesh
	m.material_override = mat
	m.position = at
	parent.add_child(m)
	return m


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


static func _tube(top: float, bottom: float, height: float, sides: int) -> CylinderMesh:
	var c := CylinderMesh.new()
	c.top_radius = top
	c.bottom_radius = bottom
	c.height = height
	c.radial_segments = sides
	c.rings = 1
	return c


static func _ball(r: float, sides: int) -> SphereMesh:
	var s := SphereMesh.new()
	s.radius = r
	s.height = r * 2.0
	s.radial_segments = sides
	s.rings = maxi(3, sides / 2)
	return s


static func _box(size: Vector3) -> BoxMesh:
	var b := BoxMesh.new()
	b.size = size
	return b
