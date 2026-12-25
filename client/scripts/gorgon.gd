extends Control
## The Gorgon's gaze (world_events.h): while it lasts an eye hangs at the top of every view, shut, then stirring, then
## open. Whatever moves while it is open stands as stone for a while. This control is the eye; `petrify` turns a model
## grey and back.

const KIND := 16
const WORLD_EVENT := 12  # schema.h kObjWorldEvent; its progress byte is the eye: 0 shut, 1 stirring, 2 open
const HERO_SICK := 0x02  # schema.h kHeroSickBit
const ORDER_STONE := 0x80  # schema.h kOrderStone
const HERO_STONE := 0x80  # a hero's flags
const HERO_FREEZING := 0x40  # ... out in Boreas' cold
const GREY := Color(0.56, 0.58, 0.56)

static var _stone: StandardMaterial3D

var eye := -1  # -1: no gaze on
var stoned := false  # our own hero is stone
var cold := false  # our own hero is freezing
var ill := false   # our own hero has the plague
var _lid := 0.0  # 0 shut .. 1 wide, eased


static var _ill: StandardMaterial3D


## Apollo's plague: a sickly wash over the model, until it is cured.
static func sicken(model: Node, on: bool) -> void:
	if model == null or (not on and not model.get_meta("ill", false)):
		return
	model.set_meta("ill", on)
	if _ill == null:
		_ill = StandardMaterial3D.new()
		_ill.transparency = BaseMaterial3D.TRANSPARENCY_ALPHA
		_ill.albedo_color = Color(0.55, 0.85, 0.1, 0.55)
		_ill.shading_mode = BaseMaterial3D.SHADING_MODE_UNSHADED
	var meshes: Array = model.find_children("*", "GeometryInstance3D", true, false)
	if model is GeometryInstance3D:
		meshes.append(model)
	for m: GeometryInstance3D in meshes:
		m.material_overlay = _ill if on else null


static func petrify(model: Node, on: bool) -> void:
	if model == null or (not on and not model.get_meta("stone", false)):
		return
	model.set_meta("stone", on)  # (every frame while on: parts of a model can be made after it first turned)
	if _stone == null:
		_stone = StandardMaterial3D.new()
		_stone.albedo_color = GREY
		_stone.roughness = 1.0
	var meshes: Array = model.find_children("*", "GeometryInstance3D", true, false)
	if model is GeometryInstance3D:
		meshes.append(model)
	for m: GeometryInstance3D in meshes:
		if on and m.material_override != _stone:
			m.set_meta("unstoned", m.material_override)
			m.material_override = _stone
		elif not on and m.has_meta("unstoned"):
			m.material_override = m.get_meta("unstoned")
			m.remove_meta("unstoned")


func _ready() -> void:
	set_anchors_and_offsets_preset(Control.PRESET_FULL_RECT)
	mouse_filter = Control.MOUSE_FILTER_IGNORE
	visible = false


func _process(dt: float) -> void:
	var w: Dictionary = Net.world
	var now := -1
	for row in w.get("objectives", []):
		if int(row[1]) == WORLD_EVENT and int(row[5]) == KIND:
			now = int(row[4])
	if now == 1 and eye != 1:
		Sfx.play("gorgon", null, -2.0)
	elif now == 2 and eye != 2:
		Sfx.play("petrify", null, -2.0)
	eye = now
	var me: Array = Net.local_hero()
	stoned = me.size() > 7 and (int(me[7]) & HERO_STONE) != 0
	cold = me.size() > 7 and (int(me[7]) & HERO_FREEZING) != 0
	ill = me.size() > 12 and (int(me[12]) & HERO_SICK) != 0
	visible = eye >= 0 or stoned or cold or ill
	_lid = move_toward(_lid, [0.0, 0.45, 1.0][clampi(eye, 0, 2)], dt * 3.0)
	if visible:
		queue_redraw()


func _draw() -> void:
	if cold:  # rime creeping in from the edges
		for i in 7:
			var rim := 14.0 * i
			draw_rect(Rect2(Vector2.ONE * rim, size - Vector2.ONE * rim * 2.0), Color(0.82, 0.92, 1.0, 0.34 - 0.045 * i), false, 14.0)
	if ill:  # a green sickness closing in from the edges
		for i in 6:
			var rim := 14.0 * i
			draw_rect(Rect2(Vector2.ONE * rim, size - Vector2.ONE * rim * 2.0), Color(0.45, 0.65, 0.05, 0.3 - 0.048 * i), false, 14.0)
	if stoned:
		draw_rect(Rect2(Vector2.ZERO, size), Color(0.45, 0.47, 0.45, 0.55))
	elif eye == 2:
		draw_rect(Rect2(Vector2.ZERO, size), Color(0.5, 0.65, 0.4, 0.12))
	if eye < 0:
		return
	var at := Vector2(size.x * 0.5, 206.0)
	var half := Vector2(74.0, 30.0 * _lid)
	var top := PackedVector2Array()
	var bottom := PackedVector2Array()
	for i in 17:
		var x := -1.0 + i / 8.0
		var bow := 1.0 - x * x
		top.append(at + Vector2(x * half.x, -bow * half.y))
		bottom.append(at + Vector2(x * half.x, bow * half.y))
	var rim := Color(0.12, 0.18, 0.08)
	if _lid > 0.05:
		var shape := top.duplicate()
		for i in range(15, 0, -1):
			shape.append(bottom[i])
		draw_colored_polygon(shape, Color(0.93, 0.85, 0.25) if eye == 2 else Color(0.7, 0.68, 0.35))
		var iris := minf(half.y * 0.9, 20.0)
		draw_circle(at, iris, Color(0.3, 0.55, 0.15))
		draw_line(at + Vector2(0, -iris), at + Vector2(0, iris), Color.BLACK, 5.0)
		draw_polyline(top, rim, 5.0, true)
		draw_polyline(bottom, rim, 5.0, true)
	else:  # shut: the closed lid and its lashes
		var lid := PackedVector2Array()
		for i in 17:
			var x := -1.0 + i / 8.0
			lid.append(at + Vector2(x * half.x, (1.0 - x * x) * 12.0))
		draw_polyline(lid, rim, 5.0, true)
		for i in [3, 6, 10, 13]:
			draw_line(lid[i], lid[i] + Vector2((i - 8) * 1.2, 11.0), rim, 3.0)
