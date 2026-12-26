class_name UnitMotion
extends RefCounted
## Drives a UnitAnim from what a snapshot shows: moving (walk, faster = chase), standing in range with an attack order
## (attack swing, repeated), losing health (stagger) and vanishing right after being hurt (death). Shared by the Spartan
## first-person view and the Theban strategy view. An entity dictionary needs "node" (the UnitAnim), "anim" and "hp".

const DEATH_LINGER_S := 1.8
const ATTACK_ORDER := 3  # UnitState.order: attacking
## Units seen to lose health in the last this-many seconds are assumed to have died (not just left view).
const RECENT_HURT_MS := 700
const WORK_REACH_M := 8.0  # the sim's mine radius, the widest a Worker works from
const PRAY_M := 5.5        # the sim's shrine radius and a step
const COUNTER_M := 9.0     # how near the Exchange or the port one stands to be doing business there

static var _altars: Array[Vector2] = []
static var _counters: Array[Vector2] = []


## Where the shrines and the trading counters are, from a view's world: call it as each arrives.
static func places(w: Dictionary) -> void:
	_altars.clear()
	_counters.clear()
	for r in w.get("shrines", []):
		_altars.append(Vector2(float(r[1]), float(r[2])))
	for key in ["shop", "port"]:
		var spot: Variant = w.get(key, null)
		if spot is Dictionary:
			_counters.append(Vector2(float(spot.get("x", 0)), float(spot.get("y", 0))))


## What one at peace is seen to be at (UnitAnim.chore). `s` is its speed.
static func chore(e: Dictionary, at: Vector3, s: float) -> String:
	if e.get("stone", false):
		return "still"
	if s >= 0.6:
		return "haul" if e.get("loaded", false) else "idle"
	var p := Vector2(at.x, at.z)
	if _altars.any(func(a: Vector2) -> bool: return a.distance_to(p) <= PRAY_M):
		return "pray"
	# A Trader on a route stands only to do business; anyone else does it at a counter.
	if (e.get("trader", false) and e.get("busy", false)) or _counters.any(func(a: Vector2) -> bool: return a.distance_to(p) <= COUNTER_M):
		return "haggle"
	return "idle"


## Is this unit beside something to work? Only a Worker with a job swings there (`busy`, order 4 on the wire).
static func at_work(node: Node3D, sites: Array) -> bool:
	for p in sites:
		if Vector2(node.position.x - p.x, node.position.z - p.z).length() <= WORK_REACH_M:
			return true
	return false


static func make_anim(entity: String, model: Node3D) -> UnitAnim:
	return UnitAnim.make(entity, model)


## A heavy walk for a big model that has no UnitAnim (the Gods' Giant): it rises and rocks with each stride
## it has really covered, so it no longer slides over the ground.
static func stride(body: Node3D, moved: float) -> void:
	var walked := float(body.get_meta("walked", 0.0)) + moved
	body.set_meta("walked", walked)
	var phase := walked / 3.5 * PI
	body.position.y = absf(sin(phase)) * 0.55
	body.rotation.z = sin(phase) * 0.07


## Whether a unit's row differs from the one it was last made up from in nothing but where it stands and faces: then a
## view need only move it, which for a big army is most of the work saved every frame.
static func only_moved(was: Array, row: Array) -> bool:
	if was.size() != row.size():
		return false
	for i in row.size():
		if i != 1 and i != 2 and i != 4 and was[i] != row[i]:  # x, y, heading
			return false
	return true


## Call once per frame per unit. `order` is the snapshot's order, `hp` its current health.
static func drive(e: Dictionary, dt: float, order: int, hp: int, working := false) -> void:
	var anim: UnitAnim = e.get("anim")
	if anim == null or dt <= 0.0:
		return
	var node: Node3D = e["node"]
	var pos := node.position
	var last: Vector3 = e.get("last_pos", pos)
	var speed := (pos - last).length() / dt
	e["last_pos"] = pos
	e["speed"] = lerpf(float(e.get("speed", 0.0)), speed, 1.0 - exp(-dt * 8.0))
	var now := Time.get_ticks_msec()
	var last_hp := int(e.get("last_hp", hp))
	if hp < last_hp:
		e["hurt_ms"] = now
		e["stagger_until"] = now + 250
		anim.set_state(MonsterAnim.State.STAGGER, 0.0)
	e["last_hp"] = hp
	if now < int(e.get("stagger_until", 0)):
		return
	var s: float = e["speed"]
	anim.chore = chore(e, pos, s)
	if not e.has("own_attack"):
		e["own_attack"] = anim.attack_style
	# tools are swung, whatever the unit does with its hands in a fight (the Theban Worker "casts": it only trembled)
	anim.attack_style = "swing" if working else str(e["own_attack"])
	if (order == ATTACK_ORDER and s < 1.5) or (working and s < 0.6):
		var strike := bool(e.get("strike", false))  # the sim: the blow lands in a moment (kFlagStrike)
		if anim.state != MonsterAnim.State.ATTACK:
			anim.set_state(MonsterAnim.State.ATTACK, 0.0)
			e["swing_ms"] = now
		elif (strike and not bool(e.get("struck", false))) or (working and now - int(e.get("swing_ms", 0)) > 900):
			anim.trigger_attack()
			e["swing_ms"] = now
		e["struck"] = strike
	elif s > 7.5:
		anim.set_state(MonsterAnim.State.CHASE, s)
	elif s > 0.6:
		anim.set_state(MonsterAnim.State.WALK, s)
	else:
		anim.set_state(MonsterAnim.State.IDLE, 0.0)


## The server says this one was killed: a single blow takes a unit before any loss of health is seen.
static func killed(e: Dictionary) -> void:
	e["hurt_ms"] = Time.get_ticks_msec()


## True when the unit that just vanished was probably killed (so play a death instead of popping out).
static func looks_dead(e: Dictionary) -> bool:
	return e.get("anim") != null and Time.get_ticks_msec() - int(e.get("hurt_ms", -100000)) < RECENT_HURT_MS


## Plays the death and frees the node a little later. The caller drops the entity from its own tables.
static func retire(e: Dictionary, host: Node) -> void:
	var anim: UnitAnim = e["anim"]
	anim.set_state(MonsterAnim.State.DEAD, 0.0)
	for child in (e["node"] as Node3D).get_children():
		if child is Node3D and child != anim and child != anim.pivot:  # (the body itself must be seen to fall)
			(child as Node3D).visible = false  # hp bar, selection ring
	host.get_tree().create_timer(DEATH_LINGER_S).timeout.connect(func() -> void:
		if is_instance_valid(e["node"]):
			(e["node"] as Node3D).queue_free())
