class_name HadesView
extends Node3D
## Hades, the trial layer (server flag --hades; docs/features/hades.md): a cavern beside the Labyrinth where the cities'
## dead wait, the Styx across it with two fords, Hades' throne at the far end, a mouth on the surface. The numbers are
## game/include/gorgo/game/hades.h in the Labyrinth map's metres; the walls you see are the walls the sim has.

const X0 := 186.0
const X1 := 246.0
const Y0 := 40.0
const Y1 := 130.0
const STYX_Y0 := 86.0
const STYX_Y1 := 92.0
const FORDS := [196.0, 232.0]
const FORD_WIDE := 4.0
const ARRIVE := Vector2(216.0, 124.0)
const THRONE := Vector2(216.0, 46.0)
const REACH := 3.0
const WALL_H := 15.0  # up to the roof
const KIND_SHADE := 22
const KIND_THRONE := 23
const KIND_MOUTH := 24
const SIDE := {2: Color(1.0, 0.45, 0.35), 8: Color(0.45, 0.7, 1.0)}  # Thebes, Athens (Net.FACTION_*)

var _prompt: Label
var _shades: Dictionary = {}  # objective id -> node
var _mouth: Node3D
var _mouth_at := Vector2.INF
var _t := 0.0


static func inside(x: float) -> bool:
	return x >= MazeView.SHIFT + 175.0


static func _mat(color: Color, glow := 0.0) -> StandardMaterial3D:
	var m := StandardMaterial3D.new()
	m.albedo_color = color
	m.roughness = 0.95
	if color.a < 1.0:
		m.transparency = BaseMaterial3D.TRANSPARENCY_ALPHA
	if glow > 0.0:
		m.emission_enabled = true
		m.emission = Color(color, 1.0)
		m.emission_energy_multiplier = glow
	return m


static func _box(parent: Node3D, size: Vector3, at: Vector3, color: Color, glow := 0.0) -> MeshInstance3D:
	var mi := MeshInstance3D.new()
	var mesh := BoxMesh.new()
	mesh.size = size
	mi.mesh = mesh
	mi.material_override = _mat(color, glow)
	mi.position = at
	parent.add_child(mi)
	return mi


static func _ball(parent: Node3D, radius: float, at: Vector3, color: Color, glow := 0.0, tall := 2.0) -> MeshInstance3D:
	var mi := MeshInstance3D.new()
	var mesh := SphereMesh.new()
	mesh.radius = radius
	mesh.height = radius * tall
	mesh.radial_segments = 10
	mesh.rings = 5
	mi.mesh = mesh
	mi.material_override = _mat(color, glow)
	mi.position = at
	parent.add_child(mi)
	return mi


## Cerberus: a black hound as big as a cart, with three heads.
static func make_hound() -> Node3D:
	var n := Node3D.new()
	var hide := Color(0.09, 0.07, 0.08)
	_box(n, Vector3(1.3, 1.1, 2.4), Vector3(0, 1.25, 0), hide)
	for lx in [-0.45, 0.45]:
		for lz in [-0.85, 0.85]:
			_box(n, Vector3(0.32, 0.8, 0.32), Vector3(lx, 0.4, lz), hide)
	for hx in [-0.65, 0.0, 0.65]:
		var up := 2.3 if hx == 0.0 else 1.95
		_box(n, Vector3(0.52, 0.52, 0.8), Vector3(hx, up, -1.5), hide)
		for ex in [-0.13, 0.13]:
			_ball(n, 0.07, Vector3(hx + ex, up + 0.1, -1.92), Color(1.0, 0.25, 0.1), 4.0)
	return n


func _ready() -> void:
	var layer := CanvasLayer.new()
	add_child(layer)
	_prompt = Label.new()
	_prompt.add_theme_font_size_override("font_size", 28)
	_prompt.add_theme_color_override("font_outline_color", Color(0, 0, 0, 0.9))
	_prompt.add_theme_constant_override("outline_size", 8)
	_prompt.horizontal_alignment = HORIZONTAL_ALIGNMENT_CENTER
	layer.add_child(_prompt)
	_prompt.set_anchors_and_offsets_preset(Control.PRESET_CENTER)
	_prompt.grow_horizontal = Control.GROW_DIRECTION_BOTH
	_prompt.position.y -= 110
	_prompt.visible = false
	_build_cavern()


func _build_cavern() -> void:
	var cave := Node3D.new()
	cave.position = Vector3(MazeView.SHIFT, 0, 0)
	add_child(cave)
	var ground := Color(0.16, 0.16, 0.19)
	var meadow := Color(0.19, 0.22, 0.2)
	var rock := Color(0.11, 0.1, 0.13)
	# The floor in pieces, so each is lit by its own few lamps (the renderer allows eight to an object).
	for gx in 3:
		for band in [[Y0, 55.0, meadow], [55.0, 70.0, meadow], [70.0, STYX_Y0, meadow], [STYX_Y1, 108.0, ground], [108.0, Y1, ground]]:
			var w := (X1 - X0) / 3.0
			_box(cave, Vector3(w, 0.4, band[1] - band[0]), Vector3(X0 + w * (gx + 0.5), -0.2, (band[0] + band[1]) * 0.5), band[2])
	# The Styx, and the two fords across it.
	_box(cave, Vector3(X1 - X0, 0.2, STYX_Y1 - STYX_Y0), Vector3((X0 + X1) * 0.5, -0.25, (STYX_Y0 + STYX_Y1) * 0.5), Color(0.05, 0.28, 0.3), 0.7)
	for fx in FORDS:
		_box(cave, Vector3(FORD_WIDE, 0.3, STYX_Y1 - STYX_Y0), Vector3(fx + FORD_WIDE * 0.5, -0.14, (STYX_Y0 + STYX_Y1) * 0.5), Color(0.35, 0.34, 0.36))
	_box(cave, Vector3(X1 - X0 + 4.0, 0.5, Y1 - Y0 + 4.0), Vector3((X0 + X1) * 0.5, 15.0, (Y0 + Y1) * 0.5), Color(0.03, 0.03, 0.05))  # the roof
	# Walls all round, broken rock along their tops.
	for side in [[X0 - 1.0, true], [X1 + 1.0, true], [Y0 - 1.0, false], [Y1 + 1.0, false]]:
		var along: bool = side[1]
		var from: float = Y0 if along else X0
		var to: float = Y1 if along else X1
		var k := 0
		var at := from
		while at < to:
			var len := minf(6.0, to - at)
			var h := WALL_H
			var size := Vector3(2.0, h, len) if along else Vector3(len, h, 2.0)
			var pos := Vector3(side[0], h * 0.5, at + len * 0.5) if along else Vector3(at + len * 0.5, h * 0.5, side[0])
			_box(cave, size, pos, rock.lightened(0.05 * float(k % 3)))
			at += len
			k += 1
	# The throne on its steps.
	for i in 3:
		_box(cave, Vector3(7.0 - 1.6 * i, 0.12, 5.0 - 1.2 * i), Vector3(THRONE.x, 0.06 + 0.12 * i, THRONE.y - 2.5), Color(0.14, 0.11, 0.18))
	_box(cave, Vector3(2.0, 0.9, 1.4), Vector3(THRONE.x, 0.8, THRONE.y - 3.2), Color(0.08, 0.06, 0.1))
	_box(cave, Vector3(2.0, 4.2, 0.4), Vector3(THRONE.x, 2.4, THRONE.y - 4.0), Color(0.08, 0.06, 0.1))
	for hx in [-0.9, 0.9]:
		_ball(cave, 0.3, Vector3(THRONE.x + hx, 4.7, THRONE.y - 4.0), Color(0.7, 0.35, 1.0), 3.0)
	# Cold fire: along the way from the way up to the throne.
	for at in [Vector2(208, 122), Vector2(224, 106), Vector2(FORDS[0] + 2, STYX_Y1 + 2), Vector2(FORDS[1] + 2, STYX_Y1 + 2), Vector2(200, 70), Vector2(232, 70), Vector2(210, 50), Vector2(222, 50)]:
		_box(cave, Vector3(0.4, 1.4, 0.4), Vector3(at.x, 0.7, at.y), rock)
		_ball(cave, 0.28, Vector3(at.x, 1.7, at.y), Color(0.25, 0.75, 1.0), 1.1)
		var lamp := OmniLight3D.new()
		lamp.position = Vector3(at.x, 2.4, at.y)
		lamp.light_color = Color(0.5, 0.75, 1.0)
		lamp.light_energy = 2.4
		lamp.omni_range = 24.0
		cave.add_child(lamp)
	# The way up: a shaft of daylight.
	var shaft := MeshInstance3D.new()
	var cyl := CylinderMesh.new()
	cyl.top_radius = 1.6
	cyl.bottom_radius = 2.2
	cyl.height = 14.0
	cyl.cap_top = false
	cyl.cap_bottom = false
	shaft.mesh = cyl
	shaft.material_override = _mat(Color(1.0, 0.92, 0.7, 0.16), 1.0)
	shaft.position = Vector3(ARRIVE.x, 7.0, ARRIVE.y)
	cave.add_child(shaft)


## The mouth on the surface: a black hole in a ring of leaning stones, a violet fire over it so it is seen from far off.
func _make_mouth() -> Node3D:
	var n := Node3D.new()
	_box(n, Vector3(3.4, 0.08, 3.4), Vector3(0, 0.06, 0), Color(0.01, 0.0, 0.02))
	for i in 8:
		var a := TAU * i / 8.0
		var stone := _box(n, Vector3(0.7, 2.2 + 0.5 * float(i % 3), 0.5), Vector3(cos(a) * 2.6, 1.0, sin(a) * 2.6), Color(0.16, 0.14, 0.18))
		stone.rotation = Vector3(sin(a) * 0.22, -a, -cos(a) * 0.22)
	_ball(n, 0.45, Vector3(0, 4.2, 0), Color(0.65, 0.3, 1.0), 3.0, 3.0)
	return n


func _make_shade(side: int) -> Node3D:
	var n := Node3D.new()
	var tint: Color = SIDE.get(side, Color(0.8, 0.8, 0.8))
	var pale := tint.lerp(Color(0.75, 0.9, 1.0), 0.25)
	pale.a = 0.6
	var robe := MeshInstance3D.new()  # a hooded soldier: a long robe, a head, a helmet crest in his city's colour
	var cone := CylinderMesh.new()
	cone.top_radius = 0.2
	cone.bottom_radius = 0.45
	cone.height = 1.45
	cone.radial_segments = 8
	robe.mesh = cone
	robe.material_override = _mat(pale, 0.3)
	robe.position = Vector3(0, 0.85, 0)
	n.add_child(robe)
	_ball(n, 0.23, Vector3(0, 1.75, 0), pale, 0.4)
	_box(n, Vector3(0.09, 0.2, 0.5), Vector3(0, 2.02, 0), Color(tint, 0.8), 0.8)
	return n


## `ground` gives the surface height at (x, z); `hero` is the Spartan's place in world metres.
func update(world: Dictionary, hero: Vector2, ground: Callable, dt: float, show: bool) -> void:
	_t += dt
	var seen: Dictionary = {}
	for o in world.get("objectives", []):
		var kind := int(o[1])
		var at := Vector2(float(o[2]), float(o[3]))
		if kind == KIND_MOUTH and int(o[4]) == 0:
			if _mouth == null:
				_mouth = _make_mouth()
				add_child(_mouth)
			_mouth_at = at
			_mouth.position = Vector3(at.x, float(ground.call(at.x, at.y)), at.y)
		elif kind == KIND_SHADE:
			var id := int(o[0])
			var bob := 0.15 * sin(_t * 1.7 + float(id))
			if not _shades.has(id):
				_shades[id] = _make_shade(int(o[5]))
				add_child(_shades[id])
				_shades[id].position = Vector3(at.x, bob, at.y)
			_shades[id].position = _shades[id].position.lerp(Vector3(at.x, bob, at.y), clampf(dt * 10.0, 0.0, 1.0))
			seen[id] = true
	for id in _shades.keys():
		if not seen.has(id):
			_shades[id].queue_free()
			_shades.erase(id)
	var text := ""
	var local := hero - Vector2(MazeView.SHIFT, 0)
	if inside(hero.x):
		if local.distance_to(ARRIVE) <= REACH:
			text = "F   go back up\n(each city buys back the dead you lead, if it can)"
		elif local.distance_to(THRONE) <= REACH:
			text = "F   give the dead you lead to Hades\n(1 Kleos each)"
	elif hero.distance_to(_mouth_at) <= MazeView.REACH:
		text = "F   go down to Hades"
	_prompt.visible = show and text != ""
	_prompt.text = text
