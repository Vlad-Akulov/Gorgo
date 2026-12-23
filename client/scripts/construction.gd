## A building going up (both views): it rises in stages inside a timber scaffold, with dust and hammering while a
## builder is at it, and everything stands still when nobody is. It follows the server's percentage and nothing else.
extends Node3D

const DetailTex := preload("res://scripts/detail_tex.gd")
const GROUP := "construction_at_work"
const STAGES := 4
const WORKING_S := 1.0     # no progress for this long: nobody is at it
const REACH := 7.0         # how near a Worker stands to be the one building (kBuildWorkReach is 6)
const HAMMER_S := 0.55     # one stroke

var _model: Node3D
var _base := Vector3.ONE   # the model's own size
var _box := AABB()         # of the finished building, in metres round its foot
var _percent := 0
var _moved_at := -100.0
var _now := 0.0
var _rise := 0.0
var _drawn := -1
var _frame: Node3D
var _dust: CPUParticles3D
var _clank := 0.0


## Call whenever the building is heard of. `raising` false takes the works down and leaves the building whole.
static func update(model: Node3D, percent: int, raising: bool) -> void:
	var works: Node3D = model.get_node_or_null("Works")
	if not raising:
		if works != null:
			model.scale = works._base
			model.remove_child(works)
			works.queue_free()
		return
	if works == null:
		works = new()
		works.name = "Works"
		works._setup(model, percent)
		model.add_child(works)
	if percent > works._percent:
		works._moved_at = works._now
	works._percent = percent


## Gives a Worker a swinging hammer while they stand at a site that is going up, and takes it back otherwise.
static func builder(unit: Node3D, standing: bool) -> void:
	var tool: Node3D = unit.get_node_or_null("Hammer")
	var site: Node3D = null
	if standing and unit.is_inside_tree():
		for works: Node3D in unit.get_tree().get_nodes_in_group(GROUP):
			var away := works.global_position - unit.global_position
			if Vector2(away.x, away.z).length() <= REACH:
				site = works
	if site == null:
		if tool != null:
			unit.remove_child(tool)
			tool.queue_free()
		return
	if tool == null:
		tool = _hammer()
		unit.add_child(tool)
	var to := site.global_position - unit.global_position
	tool.global_rotation.y = atan2(-to.x, -to.z)
	tool.scale = Vector3.ONE * 1.35 / maxf(unit.global_basis.get_scale().x, 0.01)  # (oversized, to be seen from above)


static func _wood(color: Color) -> StandardMaterial3D:
	var m := StandardMaterial3D.new()
	m.albedo_color = color
	m.albedo_texture = DetailTex.texture("wood")
	m.uv1_triplanar = true
	return m


static func _plank(parent: Node3D, size: Vector3, pos: Vector3, mat: Material) -> MeshInstance3D:
	var mesh := BoxMesh.new()
	mesh.size = size
	var mi := MeshInstance3D.new()
	mi.mesh = mesh
	mi.material_override = mat
	mi.position = pos
	parent.add_child(mi)
	return mi


static func _hammer() -> Node3D:
	var root := Node3D.new()
	root.name = "Hammer"
	var arm := Node3D.new()
	arm.position = Vector3(0.45, 1.25, -0.2)
	root.add_child(arm)
	_plank(arm, Vector3(0.1, 1.0, 0.1), Vector3(0, 0.45, 0), _wood(Color(0.55, 0.36, 0.2)))
	var iron := StandardMaterial3D.new()
	iron.albedo_color = Color(0.3, 0.31, 0.34)
	iron.metallic = 0.7
	_plank(arm, Vector3(0.28, 0.28, 0.6), Vector3(0, 0.95, 0), iron)
	root.tree_entered.connect(func() -> void:
		var t := root.create_tween().set_loops()
		t.tween_property(arm, "rotation:x", -1.7, HAMMER_S * 0.3).set_ease(Tween.EASE_IN).set_trans(Tween.TRANS_QUAD)
		t.tween_property(arm, "rotation:x", 0.35, HAMMER_S * 0.7), CONNECT_ONE_SHOT)
	return root


func _setup(model: Node3D, percent: int) -> void:
	_model = model
	_base = model.scale
	_percent = percent
	var first := true
	for m: MeshInstance3D in model.find_children("*", "MeshInstance3D", true, false):
		var to_model := Transform3D.IDENTITY
		var n: Node3D = m
		while n != model:
			to_model = n.transform * to_model
			n = n.get_parent() as Node3D
		var box := Transform3D(Basis.from_scale(_base), Vector3.ZERO) * to_model * m.get_aabb()
		_box = box if first else _box.merge(box)
		first = false
	if first:
		_box = AABB(Vector3(-2, 0, -2), Vector3(4, 3, 4))
	_rise = _height_of(percent)
	_frame = Node3D.new()
	add_child(_frame)
	_dust = CPUParticles3D.new()
	var puff := SphereMesh.new()
	puff.radius = 0.22
	puff.height = 0.44
	puff.radial_segments = 6
	puff.rings = 3
	var haze := StandardMaterial3D.new()
	haze.shading_mode = BaseMaterial3D.SHADING_MODE_UNSHADED
	haze.albedo_color = Color(0.82, 0.74, 0.6, 0.55)
	haze.transparency = BaseMaterial3D.TRANSPARENCY_ALPHA
	puff.material = haze
	_dust.mesh = puff
	_dust.amount = 22
	_dust.lifetime = 1.1
	_dust.emission_shape = CPUParticles3D.EMISSION_SHAPE_BOX
	_dust.emission_box_extents = Vector3(_box.size.x * 0.55, 0.2, _box.size.z * 0.55)
	_dust.direction = Vector3.UP
	_dust.spread = 50.0
	_dust.gravity = Vector3(0, -0.6, 0)
	_dust.initial_velocity_min = 0.5
	_dust.initial_velocity_max = 1.4
	_dust.scale_amount_min = 0.6
	_dust.scale_amount_max = 1.6
	_dust.emitting = false
	_dust.cast_shadow = GeometryInstance3D.SHADOW_CASTING_SETTING_OFF
	add_child(_dust)


## The share of its height a building stands at: in quarters, so that each stage is seen to arrive.
func _height_of(percent: int) -> float:
	return 0.16 + 0.84 * float(mini(percent * STAGES / 100, STAGES - 1)) / float(STAGES)


func _process(dt: float) -> void:
	_now += dt
	var working := _now - _moved_at < WORKING_S
	if working != is_in_group(GROUP):
		if working:
			add_to_group(GROUP)
		else:
			remove_from_group(GROUP)
	_dust.emitting = working
	_rise = move_toward(_rise, _height_of(_percent), dt * 0.8)
	_model.scale = _base * Vector3(1.0, _rise, 1.0)
	scale = Vector3.ONE / _model.scale  # (the scaffold is measured in metres)
	var stage := mini(_percent * STAGES / 100, STAGES - 1)
	if stage != _drawn:
		_drawn = stage
		_scaffold(stage)
	if working:
		_clank -= dt
		if _clank <= 0.0:
			_clank = HAMMER_S
			Sfx.play("hammer", Vector2(global_position.x, global_position.z), -4.0)


## Posts at the corners, a rail round them for every stage reached and boards to stand on at the top one.
func _scaffold(stage: int) -> void:
	for c in _frame.get_children():
		c.queue_free()
	var lo := Vector2(_box.position.x, _box.position.z) - Vector2(0.35, 0.35)
	var hi := Vector2(_box.end.x, _box.end.z) + Vector2(0.35, 0.35)
	var full := maxf(1.6, _box.end.y)
	var top := full * float(stage + 1) / float(STAGES) + 0.5
	var wood := _wood(Color(0.66, 0.48, 0.27))
	var mid := (lo + hi) * 0.5
	var span := hi - lo
	for x in [lo.x, mid.x, hi.x]:
		for z in [lo.y, mid.y, hi.y]:
			if x != mid.x or z != mid.y:
				_plank(_frame, Vector3(0.18, top, 0.18), Vector3(x, top * 0.5, z), wood)
	for level in stage + 1:
		var y := full * float(level + 1) / float(STAGES)
		for z in [lo.y, hi.y]:
			_plank(_frame, Vector3(span.x, 0.14, 0.14), Vector3(mid.x, y, z), wood)
		for x in [lo.x, hi.x]:
			_plank(_frame, Vector3(0.14, 0.14, span.y), Vector3(x, y, mid.y), wood)
	var deck := full * float(stage + 1) / float(STAGES) + 0.1
	var boards := _wood(Color(0.8, 0.62, 0.38))
	_plank(_frame, Vector3(span.x, 0.08, 0.55), Vector3(mid.x, deck, hi.y - 0.2), boards)
	_plank(_frame, Vector3(0.55, 0.08, span.y), Vector3(lo.x + 0.2, deck, mid.y), boards)
