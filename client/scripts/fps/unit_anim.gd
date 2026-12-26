class_name UnitAnim
extends MonsterAnim
## Procedural animation for faction units (infantry, riders, beasts, boats, carts, siege machines) on
## static one-mesh .glb models. Same pivot/ground-clamp contract as MonsterAnim, plus per-entity profiles
## from assets/behavior/units.json:
##   {"gait", "march_hz", "run_hz", "lean_deg", "bob", "sway", "attack", "die", "lurch"(opt), "notes"}
## MARCH / RUN play at the profile's fixed step rates (steps per second) so a formation with the same
## `phase` moves in lockstep; WALK / CHASE keep MonsterAnim's speed-derived stride.
## Attack styles: thrust|swing|shoot|cast|ram|none. Die styles: collapse|topple|sink|crumble|none.

const PROFILE_FILE := "assets/behavior/units.json"
const ATTACKS := ["thrust", "swing", "shoot", "cast", "ram", "none"]
const DIES := ["collapse", "topple", "sink", "crumble", "none"]
const DEFAULT_WINDUP := {"thrust": 0.25, "swing": 0.4, "shoot": 0.35, "cast": 0.5, "ram": 0.5, "none": 0.2}

static var _cache: Dictionary = {}
static var _loaded := false

var entity := ""
var march_hz := 1.8
var run_hz := 3.0
var lean_deg := 12.0
var bob := 1.0
var sway := 0.5
var lurch := 0.0
var attack_style := "thrust"
var die_style := "collapse"
var legs: Array = []          # hip pivots, left and right (LegRig), for the models that have legs to swing
## The small stiff motion of those at peace (UnitMotion.chore): "idle", "pray", "haggle", "haul", or "still" (stone).
var chore := ""                 # (none until a view says)
var _odd := randf()           # so that a crowd does not fidget in step


## All profiles keyed by entity (loaded once).
static func profiles() -> Dictionary:
	if not _loaded:
		_loaded = true
		var path := ProjectSettings.globalize_path("res://").path_join("..").simplify_path().path_join(PROFILE_FILE)
		if FileAccess.file_exists(path):
			var data: Variant = JSON.parse_string(FileAccess.get_file_as_string(path))
			if typeof(data) == TYPE_DICTIONARY and typeof((data as Dictionary).get("units")) == TYPE_DICTIONARY:
				_cache = (data as Dictionary)["units"]
	return _cache


static func profile_for(entity_name: String) -> Dictionary:
	var p: Variant = profiles().get(entity_name)
	return p if typeof(p) == TYPE_DICTIONARY else {}


## Build an animator for `entity` around `model_node` (profile defaults to a plain biped if missing).
static func make(entity_name: String, model_node: Node3D) -> UnitAnim:
	var u := UnitAnim.new()
	u.entity = entity_name
	u.apply_profile(profile_for(entity_name if profiles().has(entity_name) else entity_name.trim_suffix("_heavy")))  # a dressed-up model without its own moves like its plain one
	u.setup(model_node, u.gait, _model_height(model_node), DEFAULT_WINDUP.get(u.attack_style, 0.3))
	if u.gait == "biped" and not model_node.has_method("pose"):
		u.legs = LegRig.rig(entity_name, model_node)
	return u


func apply_profile(p: Dictionary) -> UnitAnim:
	gait = str(p.get("gait", "biped")) if str(p.get("gait", "biped")) in GAITS else "biped"
	march_hz = clampf(float(p.get("march_hz", 1.8)), 0.1, 6.0)
	run_hz = clampf(float(p.get("run_hz", 3.0)), 0.1, 8.0)
	lean_deg = clampf(float(p.get("lean_deg", 12.0)), 0.0, 40.0)
	bob = clampf(float(p.get("bob", 1.0)), 0.0, 3.0)
	sway = clampf(float(p.get("sway", 0.5)), 0.0, 3.0)
	lurch = clampf(float(p.get("lurch", 0.0)), 0.0, 2.0)
	var a := str(p.get("attack", "thrust"))
	attack_style = a if a in ATTACKS else "thrust"
	var d := str(p.get("die", "collapse"))
	die_style = d if d in DIES else "collapse"
	return self


static func _model_height(n: Node3D) -> float:
	var top := 0.0
	var stack: Array = [[n, n.transform]]
	while not stack.is_empty():
		var it: Array = stack.pop_back()
		var node: Node3D = it[0]
		var xf: Transform3D = it[1]
		if node is MeshInstance3D and (node as MeshInstance3D).mesh != null:
			top = maxf(top, (xf * (node as MeshInstance3D).get_aabb()).end.y)
		for ch in node.get_children():
			if ch is Node3D:
				stack.append([ch, xf * (ch as Node3D).transform])
	return top if top > 0.05 else 2.0


## Steps per second for the current state.
func _step_hz() -> float:
	if state == State.MARCH:
		return march_hz
	if state == State.RUN:
		return run_hz
	return lerpf(march_hz, run_hz, _chase_amt) if speed_mps <= 0.0 and _walk_amt > 0.01 else _stride_hz()


func _step_rate() -> float:
	return _step_hz()


func _apply() -> void:
	var h := height_m
	var t := _t + phase
	var pos := Vector3.ZERO
	var rot := Vector3.ZERO      # x pitch (+ = top leans back), y yaw, z roll
	var scl := Vector3.ONE
	var dead := state == State.DEAD
	var w := 0.0 if dead else _walk_amt
	var c := 0.0 if dead else _chase_amt
	var run := 1.0 + 0.5 * c
	var lean := deg_to_rad(lean_deg)

	var breath_hz := clampf(0.45 / sqrt(h), 0.12, 0.6)
	if not dead:
		var breath := 0.5 + 0.5 * sin(TAU * breath_hz * t)
		var amp := 0.012 * (1.0 - 0.7 * w)
		scl.y += amp * breath
		scl.x += amp * 0.4 * breath

	var f := _step_hz()
	# a march keeps to the shared clock, so a formation steps together
	var ph := TAU * f * t if state == State.MARCH or state == State.RUN else TAU * (_cycle + phase)
	if model.has_method("pose"):  # a jointed soldier moves itself; the pivot stays put
		_pose_jointed(t, ph, w, c)
		if gait == "biped" and not dead and _attack_t < 0.0 and _stagger_t < 0.0:
			_apply_chore(Vector3.ZERO, Vector3.ZERO, h, t, ph, w)
			pivot.transform = Transform3D(Basis.from_euler(_r), _p)
		return
	if not dead:
		match gait:
			"biped", "multi_headed":
				pos.y += absf(sin(ph * 0.5)) * 0.03 * h * bob * w * run
				rot.z += sin(ph * 0.5) * (0.05 if legs.size() == 2 else 0.13) * sway * w * run  # no legs to swing: it waddles
				rot.x -= lean * c * w
				if lurch > 0.0:
					# uneven, dragging step: second harmonic + lagging yaw twist
					rot.x += lurch * 0.05 * w * sin(ph + 0.8 * sin(ph * 0.5))
					rot.y += lurch * 0.06 * w * sin(ph * 0.5 + 1.0)
					pos.y += lurch * 0.01 * h * w * maxf(0.0, sin(ph * 1.5))
				if gait == "multi_headed":
					rot.y += sin(TAU * 0.35 * t / sqrt(h) * 2.0) * 0.06 * (0.4 + w)
			"quadruped":
				pos.y += absf(sin(ph * 0.5)) * 0.02 * h * bob * w * run
				rot.x += sin(ph) * 0.04 * bob * w * run
				rot.z += sin(ph * 0.5) * 0.02 * sway * w
				rot.x -= lean * 0.5 * c * w
				if lurch > 0.0:
					rot.y += lurch * 0.05 * w * sin(ph * 0.5 + 1.0)
			"serpent", "swimmer":
				var a := lerpf(0.35, 1.0, w) * (1.0 if gait == "serpent" else 0.8) * sway * 2.0
				var sh := TAU * maxf(f, 0.5 / sqrt(h)) * t
				rot.y += sin(sh) * 0.12 * a
				pos.x += sin(sh + PI * 0.5) * 0.04 * h * a
				if gait == "swimmer":
					rot.x += sin(sh * 0.5) * 0.04 * a
					pos.y += (0.5 + 0.5 * sin(sh * 0.5)) * 0.03 * h
			"winged":
				var fp := TAU * (_flap + phase)
				pos.y += 0.08 * h + sin(fp) * 0.04 * h * bob
				rot.z += sin(fp * 0.5) * 0.08 * sway * 2.0
				rot.x -= lean * c * w
			"hover":
				var hp := TAU * 0.6 / sqrt(h) * t
				pos.y += 0.10 * h + sin(hp) * 0.03 * h * bob
				rot.z += sin(hp * 0.7) * 0.04 * sway * 2.0
				rot.x += sin(hp * 0.5) * 0.03 - lean * c * w
			"stationary":
				rot.z += sin(TAU * breath_hz * 0.5 * t) * 0.01 * sway
				if lurch > 0.0:     # springing sprout: slow pulse upwards
					scl.y += lurch * 0.06 * (0.5 + 0.5 * sin(TAU * 0.7 * t))
			"rowed_boat":
				# Rocks on the water: roll + pitch at slow, size-scaled rates; heave only ever lifts (no dip
				# below the waterline), the ground clamp handles the rest.
				var rk := clampf(0.55 / pow(h, 0.35), 0.15, 0.7)
				var act := lerpf(0.6, 1.0, w)
				rot.z += sin(TAU * rk * t) * 0.07 * sway * act
				rot.x += sin(TAU * rk * 0.73 * t + 1.1) * 0.035 * sway * act
				pos.y += (0.5 + 0.5 * sin(TAU * rk * 1.4 * t)) * 0.012 * h * bob * act
				if w > 0.0:     # oar stroke: small periodic yaw/pitch kick at step rate
					rot.x += sin(ph) * 0.012 * w
					rot.y += sin(ph * 0.5) * 0.01 * w
			"wheeled":
				# Axle bumps: positive-only hops and a deterministic jitter on pitch/roll.
				pos.y += absf(sin(ph * 0.5)) * 0.018 * h * bob * w * run
				pos.y += maxf(0.0, sin(ph * 1.7 + 0.6)) * 0.008 * h * bob * w
				rot.x += (sin(ph * 2.3) + 0.6 * sin(ph * 5.1)) * 0.018 * bob * w
				rot.z += sin(ph * 0.5) * 0.02 * sway * w + sin(ph * 3.3) * 0.008 * w
			"siege":
				pos.y += absf(sin(ph * 0.5)) * 0.01 * h * bob * w
				rot.x += sin(ph) * 0.012 * w
				rot.z += sin(ph * 0.5) * 0.015 * sway * w
				rot.y += lurch * 0.03 * w * sin(ph * 0.5 + 1.0)

	if gait == "biped" and not dead and _attack_t < 0.0 and _stagger_t < 0.0:
		_apply_chore(pos, rot, h, t, ph, w)
		pos = _p
		rot = _r

	if legs.size() == 2:  # one step for every half turn of ph, in time with the bob above
		var stride := sin(ph * 0.5) * (0.5 + 0.25 * c) * w
		(legs[0] as Node3D).rotation.x = stride
		(legs[1] as Node3D).rotation.x = -stride

	if _attack_t >= 0.0 and not dead:
		_apply_attack(pos, rot, h, t)
		pos = _p
		rot = _r

	if _stagger_t >= 0.0 and not dead:
		var d := 1.0 - _stagger_t / STAGGER_S
		rot.x += 0.25 * d * d
		rot.z += sin(_stagger_t * 55.0) * 0.07 * d
		pos.z += 0.06 * h * d

	if dead and die_style != "none":
		var p := _ease(clampf(_dead_t / DEATH_S, 0.0, 1.0))
		match die_style:
			"collapse":      # legs buckle, then fall forward
				var p1 := _ease(clampf(p / 0.4, 0.0, 1.0))
				var p2 := _ease(clampf((p - 0.4) / 0.6, 0.0, 1.0))
				scl.y = 1.0 - 0.3 * p1
				rot.x -= p2 * 1.45
				pos.z -= 0.05 * h * p2
			"topple":        # stiff, falls like a felled tree onto its side
				rot.z += p * (PI * 0.5)
				rot.x += sin(p * PI) * 0.1
				pos.z += 0.02 * h * p
			"sink":          # lists, bows down, settles low (ground clamp keeps the hull at y >= 0)
				rot.z += p * 0.7
				rot.x -= p * 0.5
				scl.y = 1.0 - 0.45 * p
			"crumble":       # shakes, flattens and spreads like a heap of bones
				scl.y = 1.0 - 0.8 * p
				scl.x = 1.0 + 0.25 * p
				scl.z = 1.0 + 0.25 * p
				rot.z += sin(_dead_t * 45.0) * 0.05 * (1.0 - p)
	elif dead:
		scl = Vector3.ONE

	var b := Basis.from_euler(Vector3(rot.x, rot.y, rot.z)) * Basis.from_scale(scl)
	var min_y := 0.0
	for k in _corners:
		min_y = minf(min_y, (b * k).y)
	pos.y = maxf(pos.y, -min_y)
	pivot.transform = Transform3D(b, pos)


func _pose_jointed(t: float, ph: float, w: float, c: float) -> void:
	var wind := 0.0
	var strike := 0.0
	var a := _attack_t
	if a >= 0.0 and state != State.DEAD:
		if a < windup_s:
			wind = _ease(a / windup_s)
		elif a < windup_s + STRIKE_S:
			strike = _ease((a - windup_s) / STRIKE_S)
			wind = 1.0 - strike
		else:
			strike = 1.0 - _ease((a - windup_s - STRIKE_S) / RECOIL_S)
	var hit := 1.0 - _stagger_t / STAGGER_S if _stagger_t >= 0.0 and state != State.DEAD else 0.0
	var fall := clampf(_dead_t / DEATH_S, 0.0, 1.0) if state == State.DEAD else 0.0
	pivot.transform = Transform3D.IDENTITY
	model.call("pose", t, ph, w, c, wind, strike, hit, fall, state == State.ATTACK)


var _p := Vector3.ZERO
var _r := Vector3.ZERO


## 0 -> 1 or -1 almost at once, held, and back: the stiff kind of movement.
static func _snap(x: float) -> float:
	return clampf(sin(x * TAU) * 3.0, -1.0, 1.0)


## Adds the chore's motion onto pos/rot (results in _p/_r). Turns and moves only, never a scale: a squashed body
## cannot be drawn in a batch (crowd.gd).
func _apply_chore(pos: Vector3, rot: Vector3, h: float, t: float, ph: float, w: float) -> void:
	var still := clampf(1.0 - w * 3.0, 0.0, 1.0)
	match chore:
		"haul":         # bent under the load, waddling wide
			rot.x -= 0.22 * w
			rot.z += sin(ph * 0.5) * 0.16 * w
		"pray":         # deep bows, straight as a plank
			var p := fmod(t / 1.8 + _odd, 1.0)
			rot.x -= 0.42 * maxf(0.0, _snap(p)) * still
			pos.y += 0.1 * h * maxf(0.0, -_snap(p * 2.0)) * maxf(0.0, -_snap(p)) * still  # and a hop between
		"haggle":       # poke forward, shake, hop
			var p := t / 1.4 + _odd
			rot.x -= 0.38 * maxf(0.0, _snap(p)) * still
			rot.z += 0.2 * _snap(p * 3.0) * maxf(0.0, -_snap(p)) * still
			pos.y += 0.07 * h * absf(sin(p * TAU * 2.0)) * maxf(0.0, _snap(p)) * still
		"idle":         # every few seconds: a look about, two hops or a rock from foot to foot
			var turn := t / 5.0 + _odd * 3.0
			var u := fmod(turn, 1.0) / 0.3
			if u < 1.0:
				match int(turn) % 3:
					0: rot.y += 0.7 * _snap(u) * still
					1: pos.y += 0.12 * h * absf(sin(u * TAU)) * still
					2: rot.z += 0.2 * _snap(u * 2.0) * still
	_p = pos
	_r = rot


## Adds the attack offsets for the profile's style onto pos/rot (results in _p/_r).
## wnd = draw-back 0..1 during the windup; k = strike extent: 0 -> 1 in the strike, eases back to 0.
func _apply_attack(pos: Vector3, rot: Vector3, h: float, t: float) -> void:
	var a := _attack_t
	var wnd := 0.0
	var k := 0.0
	if a < windup_s:
		wnd = _ease(a / windup_s)
	elif a < windup_s + STRIKE_S:
		var u := _ease((a - windup_s) / STRIKE_S)
		wnd = 1.0 - u
		k = u
	else:
		k = 1.0 - _ease((a - windup_s - STRIKE_S) / RECOIL_S)
	match attack_style:
		"thrust":       # quick forward jab
			pos.z += 0.04 * h * wnd - 0.18 * h * k
			rot.x += 0.06 * wnd - 0.08 * k
		"swing":        # overhead arc: lean back, whip forward
			rot.x += 0.40 * wnd - 0.35 * k
			rot.y -= 0.30 * k - 0.15 * wnd
			pos.z -= 0.06 * h * k
		"shoot":        # steady draw, kick back on release
			rot.x -= 0.03 * wnd
			pos.z += 0.05 * h * k
			rot.x += 0.14 * k
		"cast":         # rise and tremble
			var lift := wnd + k
			pos.y += 0.12 * h * lift
			rot.z += sin(t * 55.0) * 0.035 * lift
			rot.x += 0.06 * lift
		"ram":          # back off, then surge
			pos.z += 0.18 * h * wnd - 0.26 * h * k  # (farther and a near unit lunges into the camera)
			rot.x += 0.10 * wnd - 0.10 * k
		_:
			pass
	if gait == "siege":  # recoil of the machine itself
		pos.z += 0.06 * h * k
		rot.x += 0.05 * k
	_p = pos
	_r = rot
