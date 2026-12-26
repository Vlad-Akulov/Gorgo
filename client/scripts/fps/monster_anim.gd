class_name MonsterAnim
extends Node3D
## Procedural animation for static one-mesh monster models (no skeleton, no AnimationPlayer).
## Wraps a model made by FpsModels.make (facing -Z, y=0 at feet). Every offset goes onto an internal
## pivot node; the model's own transform is never touched. Motion is a pure function of an internal
## clock, so two instances fed the same inputs give the same transform.
##
## Rotation about the feet would sink one side into the ground, so the pivot is lifted until the lowest
## corner of the model's bounding box sits at y >= 0 (the body never clips the terrain).

enum State { IDLE, WALK, CHASE, ATTACK, STAGGER, DEAD, MARCH, RUN }   # MARCH/RUN used by UnitAnim
const GAITS := ["biped", "quadruped", "serpent", "winged", "hover", "stationary", "multi_headed", "swimmer",
		"rowed_boat", "wheeled", "siege"]   # last three: UnitAnim only (monsters ignore them)

const STRIKE_S := 0.12      ## time of the forward surge
const RECOIL_S := 0.35      ## return to rest after the surge
const STAGGER_S := 0.45
const DEATH_S := 1.2

var gait := "biped"
var height_m := 2.0
var windup_s := 0.5
var phase := 0.0            ## per-instance time offset so a herd does not move in unison
var state: int = State.IDLE
var speed_mps := 0.0
var pivot: Node3D
var model: Node3D

var _t := 0.0               ## animation clock (frozen once the death topple is done)
var _cycle := 0.0           ## steps taken, added up frame by frame: rate times clock jumped whenever the speed changed
var _flap := 0.0            ## and wing strokes, likewise
var _walk_amt := 0.0        ## smoothed 0..1 weights so state changes blend
var _chase_amt := 0.0
var _attack_t := -1.0       ## < 0: no attack running
var brace := 0.0            ## 0..1: held back, gathering itself, for as long as the view says so
var _stagger_t := -1.0
var _dead_t := 0.0
var _topple_roll := true    ## fall sideways (true) or forwards/backwards (false); all gaits fall on their side
var _corners: Array[Vector3] = []


## Wrap `model_node` (added under the pivot). Returns self for chaining.
func setup(model_node: Node3D, gait_name: String, size_m: float, windup: float = 0.5) -> MonsterAnim:
	gait = gait_name if gait_name in GAITS else "biped"
	height_m = maxf(size_m, 0.1)
	windup_s = maxf(windup, 0.05)
	_topple_roll = true
	if pivot == null:
		pivot = Node3D.new()
		pivot.name = "Pivot"
		add_child(pivot)
	if model != null and model.get_parent() == pivot:
		pivot.remove_child(model)
	model = model_node
	if model.get_parent() != null:
		model.get_parent().remove_child(model)
	pivot.add_child(model)
	_compute_corners()
	tick(0.0)
	return self


func set_state(s: int, speed: float = 0.0) -> void:
	speed_mps = maxf(speed, 0.0)
	if s == state:
		return
	var prev := state
	state = s
	if prev == State.DEAD:
		return
	if s == State.ATTACK:
		_attack_t = 0.0
	elif s == State.STAGGER:
		_stagger_t = 0.0
	elif s == State.DEAD:
		_dead_t = 0.0


## Restart the attack animation (used when an attack repeats while already in ATTACK).
func trigger_attack() -> void:
	if state != State.DEAD:
		state = State.ATTACK
		_attack_t = 0.0


func is_dead_settled() -> bool:
	return state == State.DEAD and _dead_t >= DEATH_S


func attack_duration() -> float:
	return windup_s + STRIKE_S + RECOIL_S


func _process(delta: float) -> void:
	tick(delta)


## Advance the clock by `delta` seconds and update the pivot transform.
func tick(delta: float) -> void:
	if pivot == null:
		return
	if state == State.DEAD:
		_dead_t = minf(_dead_t + delta, DEATH_S)
		if _dead_t < DEATH_S:
			_t += delta
	else:
		_t += delta
		var w_target := 0.0
		var c_target := 0.0
		if state == State.WALK or state == State.CHASE or state == State.MARCH or state == State.RUN:
			w_target = 1.0
			c_target = 1.0 if (state == State.CHASE or state == State.RUN) else 0.0
		var k := minf(delta * 5.0, 1.0)
		_walk_amt += (w_target - _walk_amt) * k
		_chase_amt += (c_target - _chase_amt) * k
		if _attack_t >= 0.0:
			_attack_t += delta
			if _attack_t > attack_duration():
				_attack_t = -1.0
		if _stagger_t >= 0.0:
			_stagger_t += delta
			if _stagger_t > STAGGER_S:
				_stagger_t = -1.0
		_cycle += _step_rate() * delta
		_flap += clampf(3.0 / sqrt(height_m), 0.6, 4.0) * (1.0 + 0.3 * _chase_amt) * delta
	_apply()


# ---------------------------------------------------------------------------------------------

func _step_rate() -> float:
	return _stride_hz()


func _stride_hz() -> float:
	# Steps scale with speed over body size; a giant strides slowly.
	var stride_len := height_m * (1.4 if gait == "quadruped" else 1.2)  # long, unhurried steps
	return clampf(speed_mps / stride_len, 0.25, 2.6) if speed_mps > 0.0 else 1.2 / sqrt(height_m)


func _apply() -> void:
	var h := height_m
	var t := _t + phase
	var pos := Vector3.ZERO
	var rot := Vector3.ZERO      # x pitch (+ = top leans back), y yaw, z roll
	var scl := Vector3.ONE
	var w := _walk_amt
	var run := 1.0 + 0.5 * _chase_amt

	# idle breathing: tiny pulse of y-scale, slower for big bodies
	var breath_hz := clampf(0.45 / sqrt(h), 0.12, 0.6)
	var breath := 0.5 + 0.5 * sin(TAU * breath_hz * t)
	var breath_amp := 0.012 * (1.0 - 0.7 * w)
	scl.y += breath_amp * breath
	scl.x += breath_amp * 0.4 * breath
	if state == State.DEAD:
		scl = Vector3.ONE

	var f := _stride_hz()
	var ph := TAU * (_cycle + phase)
	match gait:
		"biped", "multi_headed":
			pos.y += absf(sin(ph * 0.5)) * 0.03 * h * w * run
			rot.z += sin(ph * 0.5) * 0.1 * w * run  # a waddle
			rot.x -= 0.10 * _chase_amt * w
			if gait == "multi_headed":
				rot.y += sin(TAU * 0.35 * t / sqrt(h) * 2.0) * 0.06 * (0.4 + w)
		"quadruped":
			pos.y += absf(sin(ph * 0.5)) * 0.02 * h * w * run
			rot.x += sin(ph) * 0.04 * w * run            # pitch rock, front/back
			rot.z += sin(ph * 0.5) * 0.02 * w
			rot.x -= 0.06 * _chase_amt * w
		"serpent", "swimmer":
			var amp := 1.0 if gait == "serpent" else 0.8
			var sh := TAU * maxf(f, 0.5 / sqrt(h)) * t
			var a := lerpf(0.35, 1.0, w) * amp
			rot.y += sin(sh) * 0.12 * a
			pos.x += sin(sh + PI * 0.5) * 0.04 * h * a
			if gait == "swimmer":
				rot.x += sin(sh * 0.5) * 0.04 * a
				pos.y += (0.5 + 0.5 * sin(sh * 0.5)) * 0.03 * h
		"winged":
			var fp := TAU * (_flap + phase)
			pos.y += 0.08 * h + sin(fp) * 0.04 * h
			rot.z += sin(fp * 0.5) * 0.08
			rot.x -= 0.12 * _chase_amt * w
		"hover":
			var hp := TAU * 0.6 / sqrt(h) * t
			pos.y += 0.10 * h + sin(hp) * 0.03 * h
			rot.z += sin(hp * 0.7) * 0.04
			rot.x += sin(hp * 0.5) * 0.03 - 0.08 * _chase_amt * w
		"stationary":
			rot.z += sin(TAU * breath_hz * 0.5 * t) * 0.01

	# attack: windup lean back, forward surge along -Z, recoil
	if _attack_t >= 0.0 and state != State.DEAD:
		var a_t := _attack_t
		var surge := 0.0
		var lean := 0.0
		if a_t < windup_s:
			lean = _ease(a_t / windup_s)                      # 0..1 lean back
			surge = -0.04 * lean
		elif a_t < windup_s + STRIKE_S:
			var u := (a_t - windup_s) / STRIKE_S
			lean = 1.0 - u * 2.0                              # snap from lean-back to lean-forward
			surge = lerpf(-0.04, 1.0, _ease(u))
		else:
			var u := clampf((a_t - windup_s - STRIKE_S) / RECOIL_S, 0.0, 1.0)
			lean = -1.0 * (1.0 - _ease(u))
			surge = 1.0 - _ease(u)
		rot.x += lean * 0.22
		pos.z -= surge * 0.35 * h
	if model != null:  # a sculpted body (skinned_monster.gd) strikes with its limbs as well
		var a_now := _attack_t if state != State.DEAD else -1.0
		var gathering := 0.0 if a_now < 0.0 or a_now >= windup_s else _ease(a_now / windup_s)
		var striking := 0.0 if a_now < windup_s else 1.0 - _ease((a_now - windup_s - STRIKE_S) / RECOIL_S)
		model.set_meta("rear", maxf(gathering, brace))
		model.set_meta("lunge", striking)

	# stagger: recoil backwards with a shiver, decays to rest
	if _stagger_t >= 0.0 and state != State.DEAD:
		var d := 1.0 - _stagger_t / STAGGER_S
		rot.x += 0.25 * d * d
		rot.z += sin(_stagger_t * 55.0) * 0.07 * d
		pos.z += 0.06 * h * d

	# death: topple over ~1.2 s, then freeze
	if state == State.DEAD:
		var p := _ease(clampf(_dead_t / DEATH_S, 0.0, 1.0))
		if _topple_roll:
			rot.z += p * (PI * 0.5)
		else:
			rot.x += p * (PI * 0.5)
		pos.z += 0.02 * h * p
		pos.y = 0.0

	var b := Basis.from_euler(Vector3(rot.x, rot.y, rot.z)) * Basis.from_scale(scl)
	var min_y := 0.0
	for c in _corners:
		min_y = minf(min_y, (b * c).y)
	pos.y = maxf(pos.y, -min_y)
	pivot.transform = Transform3D(b, pos)


static func _ease(x: float) -> float:
	x = clampf(x, 0.0, 1.0)
	return x * x * (3.0 - 2.0 * x)


func _compute_corners() -> void:
	_corners.clear()
	var box := AABB()
	var have := false
	var stack: Array = [[model, model.transform]]
	while not stack.is_empty():
		var it: Array = stack.pop_back()
		var n: Node3D = it[0]
		var xf: Transform3D = it[1]
		if n is MeshInstance3D and (n as MeshInstance3D).mesh != null:
			var bb: AABB = xf * (n as MeshInstance3D).get_aabb()
			box = bb if not have else box.merge(bb)
			have = true
		for ch in n.get_children():
			if ch is Node3D:
				stack.append([ch, xf * (ch as Node3D).transform])
	if not have:
		var r := height_m * 0.3
		box = AABB(Vector3(-r, 0, -r), Vector3(2 * r, height_m, 2 * r))
	for i in 8:
		_corners.append(box.get_endpoint(i))
