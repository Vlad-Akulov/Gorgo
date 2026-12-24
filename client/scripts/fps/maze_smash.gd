class_name MazeSmash
extends Node3D
## A wall the Minotaur smashes (maze_view.gd minotaur_wall): cracks and falling dust on the far face while he gathers
## himself, a burst of stone as he sets off, then rubble at both sides of the hole. It draws only: the hole itself is the
## server's new hallway. The rubble lies against the jambs, lower than the floor's lip, so nothing drawn blocks the way.

var broken := false
var _near := Vector3.ZERO  # world, on the floor: the middle of the face on the bull's side
var _far := Vector3.ZERO   # ... and on the other side
var _dir := Vector3.FORWARD
var _side := Vector3.RIGHT
var _cracks: Node3D
var _dust: CPUParticles3D
var _grow := 0.0
var _rng := RandomNumberGenerator.new()


func crack(near: Vector2, far: Vector2, dir: Vector2) -> void:
	_near = Vector3(near.x, 0, near.y)
	_far = Vector3(far.x, 0, far.y)
	_dir = Vector3(dir.x, 0, dir.y)
	_side = Vector3(-dir.y, 0, dir.x)
	_rng.seed = hash(Vector2i(far))
	_cracks = Node3D.new()
	add_child(_cracks)
	var black := StandardMaterial3D.new()
	black.albedo_color = Color(0.03, 0.02, 0.02)
	black.shading_mode = BaseMaterial3D.SHADING_MODE_UNSHADED
	var glow := StandardMaterial3D.new()
	glow.albedo_color = Color(1.0, 0.45, 0.12)
	glow.shading_mode = BaseMaterial3D.SHADING_MODE_UNSHADED
	# jagged lines spreading from where the horns will come through, on the face you see
	var heart := _far + _dir * 0.08 + Vector3(0, 1.7, 0)
	for k in 9:
		var at := heart
		var angle := TAU * k / 9.0 + _rng.randf_range(-0.3, 0.3)
		for seg in 4:
			var bend := angle + _rng.randf_range(-0.6, 0.6)
			var length := _rng.randf_range(0.45, 0.85)
			var to := at + (_side * cos(bend) + Vector3.UP * sin(bend)) * length
			var width := 0.17 - seg * 0.035
			_line(at, to, width, black)
			if seg < 2:
				_line(at + _dir * 0.02, to + _dir * 0.02, width * 0.35, glow)
			at = to
	_cracks.scale = Vector3.ONE
	_dust = _spray(_far + _dir * 0.3 + Vector3(0, 3.0, 0), 50, 0.07, 1.2, false)
	_dust.direction = Vector3.DOWN
	_dust.spread = 15.0
	_dust.initial_velocity_min = 0.2
	_dust.initial_velocity_max = 1.0
	_show_cracks(0.0)


func _line(a: Vector3, b: Vector3, width: float, material: Material) -> void:
	var box := BoxMesh.new()
	box.size = Vector3(width, width * 0.5, a.distance_to(b) + width * 0.5)
	var line := MeshInstance3D.new()
	line.mesh = box
	line.material_override = material
	line.transform = Transform3D(Basis.looking_at(b - a, _dir), (a + b) * 0.5)
	line.set_meta("reach", a.distance_to(_far + _dir * 0.08 + Vector3(0, 1.7, 0)))
	_cracks.add_child(line)


func _show_cracks(spread: float) -> void:
	for line in _cracks.get_children():
		(line as Node3D).visible = float(line.get_meta("reach")) <= 0.2 + spread * 3.0


func _process(delta: float) -> void:
	if _cracks == null or broken:
		return
	_grow = minf(1.0, _grow + delta / 1.6)
	_show_cracks(_grow)


func burst() -> void:
	broken = true
	_cracks.queue_free()
	_cracks = null
	_dust.queue_free()
	for face in [[_near, -_dir], [_far, _dir]]:
		var stones := _spray(face[0] + Vector3(0, 1.6, 0), 90, 0.34, 1.1, true)
		stones.direction = face[1]
		var cloud := _spray(face[0] + Vector3(0, 1.4, 0), 120, 0.12, 2.0, true)
		cloud.direction = face[1]
		cloud.gravity = Vector3(0, -2.0, 0)
		_rubble(face[0], face[1])
	var sfx := get_node_or_null("/root/Sfx")
	if sfx != null:
		var at := Vector2(_far.x, _far.z)
		sfx.call("play", "crumble", at, 8.0)
		sfx.call("play", "thud", at, 8.0)


func _stone(shade: float) -> StandardMaterial3D:
	var m := StandardMaterial3D.new()
	m.albedo_color = Color(0.52, 0.45, 0.35) * shade
	m.albedo_color.a = 1.0
	m.roughness = 0.95
	return m


func _spray(at: Vector3, amount: int, size: float, life: float, once: bool) -> CPUParticles3D:
	var p := CPUParticles3D.new()
	var bit := BoxMesh.new()
	bit.size = Vector3.ONE * size
	bit.material = _stone(1.0)
	p.mesh = bit
	p.amount = amount
	p.lifetime = life
	p.one_shot = once
	p.explosiveness = 0.9 if once else 0.0
	p.emission_shape = CPUParticles3D.EMISSION_SHAPE_BOX
	p.emission_box_extents = Vector3(1.4 if _side.x != 0.0 else 0.2, 1.2 if once else 0.1, 1.4 if _side.z != 0.0 else 0.2)
	p.spread = 45.0
	p.initial_velocity_min = 3.0
	p.initial_velocity_max = 9.0
	p.gravity = Vector3(0, -12.0, 0)
	p.scale_amount_min = 0.3
	p.position = at
	add_child(p)
	p.emitting = true
	if once:
		get_tree().create_timer(life + 0.5).timeout.connect(p.queue_free)
	return p


## Broken blocks against both jambs of the 3 m hole, and grit across it.
func _rubble(face: Vector3, out: Vector3) -> void:
	for k in 26:
		var flat := k >= 14
		var size := _rng.randf_range(0.06, 0.12) if flat else _rng.randf_range(0.2, 0.45)
		var box := BoxMesh.new()
		box.size = Vector3(size, size * (0.4 if flat else 0.7), size * _rng.randf_range(0.7, 1.3))
		var rock := MeshInstance3D.new()
		rock.mesh = box
		rock.material_override = _stone(_rng.randf_range(0.6, 1.1))
		var across := _rng.randf_range(-1.3, 1.3) if flat else (1.0 if k % 2 == 0 else -1.0) * _rng.randf_range(1.35, 1.7)
		var up := MazeView.FLOOR_TOP + (0.01 if flat else size * 0.25)
		rock.position = face + out * _rng.randf_range(0.05, 1.0 if flat else 0.6) + _side * across + Vector3(0, up, 0)
		rock.rotation = Vector3(_rng.randf_range(-0.4, 0.4), _rng.randf() * TAU, _rng.randf_range(-0.4, 0.4))
		add_child(rock)


## Whether the way through is open now.
func is_open(open_at: Callable) -> bool:
	var mid := (_near + _far) * 0.5
	return bool(open_at.call(Vector2(mid.x, mid.z)))
