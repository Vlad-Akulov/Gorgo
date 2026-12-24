class_name MonsterActor
extends Node3D
## One roaming monster: model + MonsterAnim, driven by the server's packed wander state.
## Behaviour (gait, speeds, attack timing) comes from assets/behavior/monsters_{a,b}.json, loaded
## defensively: a missing file, bad JSON or missing key falls back to gait "biped".
## Accepted JSON shapes: {"<entity>": {...}}, {"monsters": {...} | [...]}, or [{"entity"|"name"|"id": ..}].

const BEHAVIOR_FILES := ["assets/behavior/monsters_a.json", "assets/behavior/monsters_b.json"]

var entity := ""
var behavior: Dictionary = {}
var anim: MonsterAnim
var smooth_rate := 10.0        ## 1/s, position/yaw smoothing

var _target_pos := Vector3.ZERO
var _target_yaw := 0.0         ## Godot rotation.y
var _have_target := false
var _last_pos := Vector3.ZERO
var _since_last := 0.0
var _speed := 0.0
var _attack_cd := 0.0
var _mode := 0
var _moving := false


static func load_behavior(entity_name: String) -> Dictionary:
	for rel in BEHAVIOR_FILES:
		var path := ProjectSettings.globalize_path("res://").path_join("..").simplify_path().path_join(rel)
		if not FileAccess.file_exists(path):
			continue
		var found := _find_entry(JSON.parse_string(FileAccess.get_file_as_string(path)), entity_name)
		if not found.is_empty():
			return found
	return {}


static func _find_entry(data: Variant, entity_name: String) -> Dictionary:
	if typeof(data) == TYPE_DICTIONARY:
		var d: Dictionary = data
		if d.has(entity_name) and typeof(d[entity_name]) == TYPE_DICTIONARY:
			return d[entity_name]
		if d.has("monsters"):
			return _find_entry(d["monsters"], entity_name)
	elif typeof(data) == TYPE_ARRAY:
		for e in data:
			if typeof(e) == TYPE_DICTIONARY:
				for key in ["entity", "name", "id"]:
					if str(e.get(key, "")) == entity_name:
						return e
	return {}


## Build the model and animation. `fallback` is the FpsModels placeholder builder; `behavior_override`
## (optional) skips the JSON lookup; `model_node` (optional) skips FpsModels (tests, screenshots).
func setup(entity_name: String, fallback: Callable, behavior_override: Dictionary = {}, model_node: Node3D = null) -> MonsterActor:
	entity = entity_name
	behavior = behavior_override if not behavior_override.is_empty() else load_behavior(entity_name)
	var node: Node3D = model_node
	var h := float(behavior.get("height_m", 0.0))
	if node == null:
		# Loaded at runtime: models.gd needs the Net autoload, which does not exist in --script runs.
		var fm: GDScript = load("res://scripts/fps/models.gd")
		node = fm.call("make", entity_name, fallback)
		if h <= 0.0:
			var m: Variant = fm.get("_manifest").get(entity_name, {})
			if typeof(m) == TYPE_DICTIONARY:
				h = float(m.get("height_m", 0.0))
	if h <= 0.0:
		h = 2.0
	var atk: Variant = behavior.get("attack", {})
	var windup := float(atk.get("windup_s", 0.5)) if typeof(atk) == TYPE_DICTIONARY else 0.5
	anim = MonsterAnim.new().setup(node, str(behavior.get("gait", "biped")), h, windup)
	add_child(anim)
	return self


func _speed_for_mode(mode: int) -> float:
	var sp: Variant = behavior.get("speed_mps", {})
	if typeof(sp) != TYPE_DICTIONARY:
		return 1.5
	var key: String = ["patrol", "chase", "return"][clampi(mode, 0, 2)]
	return float(sp.get(key, 1.5))


## pos: Godot-space position (x, y, z). yaw: sim yaw in radians (0 faces +x, turns toward +y).
## mode: wander.h Mode (0 patrol, 1 chase, 2 return). moving: PackedState flag bit0.
func apply_server_state(pos: Vector3, yaw: float, mode: int, moving: bool) -> void:
	if not _have_target:
		position = pos
		_last_pos = pos
		rotation.y = -yaw - PI * 0.5
		_have_target = true
	elif _since_last > 0.0:
		var d := Vector2(pos.x - _last_pos.x, pos.z - _last_pos.z).length()
		_speed = d / _since_last
	_last_pos = pos
	_since_last = 0.0
	_target_pos = pos
	_target_yaw = -yaw - PI * 0.5
	_mode = mode
	_moving = moving
	_derive_state()


func _derive_state() -> void:
	if anim == null or anim.state == MonsterAnim.State.DEAD:
		return
	if _moving:
		var sp := _speed if _speed > 0.05 else _speed_for_mode(_mode)
		anim.set_state(MonsterAnim.State.CHASE if _mode == 1 else MonsterAnim.State.WALK, sp)
	elif _mode == 1:
		if anim.state != MonsterAnim.State.ATTACK:
			var atk: Variant = behavior.get("attack", {})
			_attack_cd = float(atk.get("cooldown_s", 1.5)) if typeof(atk) == TYPE_DICTIONARY else 1.5
		anim.set_state(MonsterAnim.State.ATTACK, 0.0)
	else:
		anim.set_state(MonsterAnim.State.IDLE, 0.0)


func die() -> void:
	if anim != null:
		anim.set_state(MonsterAnim.State.DEAD)


const RISE_S := 1.4   ## how long it takes to heave up out of the floor
const LIE_S := 2.6    ## how long the body lies before the floor takes it

## The arrival: up out of the floor in a burst of dust and red light, and a swing of the horns once it stands.
func rise() -> void:
	if anim == null:
		return
	anim.position.y = -3.4
	var t := create_tween()
	t.tween_property(anim, "position:y", 0.0, RISE_S).set_trans(Tween.TRANS_BACK).set_ease(Tween.EASE_OUT)
	t.tween_callback(anim.trigger_attack)
	_dust()
	var light := OmniLight3D.new()
	light.position.y = 1.2
	light.light_color = Color(1.0, 0.25, 0.1)
	light.light_energy = 5.0
	light.omni_range = 9.0
	add_child(light)
	var fade := light.create_tween()
	fade.tween_property(light, "light_energy", 0.0, RISE_S + 0.6)
	fade.tween_callback(light.queue_free)


## The death: it topples, lies, and sinks into the floor. The node frees itself.
func fall() -> void:
	die()
	var t := create_tween()
	t.tween_interval(LIE_S)
	t.tween_callback(_dust)
	t.tween_property(self, "position:y", position.y - 3.0, 1.2).set_trans(Tween.TRANS_QUAD).set_ease(Tween.EASE_IN)
	t.tween_callback(queue_free)


func _dust() -> void:
	var p := CPUParticles3D.new()
	var bit := BoxMesh.new()
	bit.size = Vector3.ONE * 0.16
	var stone := StandardMaterial3D.new()
	stone.albedo_color = Color(0.5, 0.42, 0.32)
	bit.material = stone
	p.mesh = bit
	p.amount = 70
	p.lifetime = 1.3
	p.one_shot = true
	p.explosiveness = 0.7
	p.emission_shape = CPUParticles3D.EMISSION_SHAPE_SPHERE
	p.emission_sphere_radius = 1.3
	p.direction = Vector3.UP
	p.spread = 55.0
	p.initial_velocity_min = 2.0
	p.initial_velocity_max = 5.0
	p.gravity = Vector3(0, -9.0, 0)
	add_child(p)
	p.emitting = true
	get_tree().create_timer(2.5).timeout.connect(p.queue_free)


func stagger() -> void:
	if anim != null and anim.state != MonsterAnim.State.DEAD:
		anim.set_state(MonsterAnim.State.STAGGER)


func _process(delta: float) -> void:
	step(delta)


func step(delta: float) -> void:
	_since_last += delta
	if _have_target:
		var k := 1.0 - exp(-smooth_rate * delta)
		position = position.lerp(_target_pos, k)
		rotation.y = lerp_angle(rotation.y, _target_yaw, k)
	if anim == null:
		return
	# Stopped long enough that no new packet came: treat as standing.
	if _since_last > 0.6 and _moving:
		_speed = 0.0
	if anim.state == MonsterAnim.State.ATTACK and not _moving and _mode == 1:
		_attack_cd -= delta
		if _attack_cd <= 0.0 and anim._attack_t < 0.0:
			var atk: Variant = behavior.get("attack", {})
			_attack_cd = float(atk.get("cooldown_s", 1.5)) if typeof(atk) == TYPE_DICTIONARY else 1.5
			anim.trigger_attack()
	if not is_inside_tree():
		anim.tick(delta)
