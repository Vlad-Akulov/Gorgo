class_name PocketFeed
extends RefCounted
## Source of pocket state for the tactics view. `snapshot()` returns the same dictionary the real
## feed will (see docs/pocket.md, Replication); the fake one animates a plausible mission so the view
## can be built and screenshotted before the server hosts pockets.
##
## {
##   "blocked": PackedByteArray(4096), "cover": PackedByteArray(4096),
##   "round": int, "phase": "open"|"turn", "ticks_left": int, "phase_ticks": int,
##   "status": "open"|"won"|"wiped"|"expired",
##   "units":[{"id","cell":Vector2i,"hp","ap","armed":bool,"alive":bool}],
##   "intruders":[{"id","cell":Vector2i,"faction":String,"loud":bool}],
##   "objective": Vector2i, "turns_held": int,
## }

const OPEN_TICKS := 140
const TURN_TICKS := 100
const POCKET_HZ := 20.0

var _tick := 0
var _snap := {}
var _net: Node = null            # the Net autoload, for the real feed
var _arena := {}                 # last pocket_arena message
var _state_at_ms := 0            # when the last state arrived, to keep the clock moving between states
var _state_tick := 0
var _queues := {}                # unit id -> Array of orders typed in this round (resent whole)
var _queue_round := -1
var hits: Array = []             # hits from the latest state messages, for the view to flash
var arenas := 0                  # how many stars have risen
var patron := 8                  # the Faction this voyage sails for
var next_patron := 8             # ... and the next (Q)

## The real thing: reads the server's pocket through the Net autoload (docs/bridge.md, "Pocket").
## Before the arena arrives the snapshot has no units and "waiting" is true.
static func real(net: Node) -> PocketFeed:
	var f := PocketFeed.new()
	f._net = net
	f._snap = f._empty_snapshot()
	net.pocket_arena_received.connect(f._on_arena)
	net.pocket_state_received.connect(f._on_state)
	net.new_match.connect(func() -> void: f.next_patron = 8)  # the server's voyages start over, for Athens
	if not net.pocket_arena.is_empty():
		f._on_arena(net.pocket_arena)
	return f

func _empty_snapshot() -> Dictionary:
	return {"model": PocketModel.new(), "round": 0, "phase": "open", "ticks_left": OPEN_TICKS, "phase_ticks": OPEN_TICKS,
		"status": "open", "objective": Vector2i(32, 32), "turns_held": 0, "units": [], "intruders": [], "waiting": true}

func _on_arena(a: Dictionary) -> void:
	if a == _arena:
		return    # the bridge repeats the arena about once a second; keep the state we have
	_arena = a
	arenas += 1
	patron = int(a.get("patron", 8))
	if arenas == 1:
		next_patron = patron
	var model := PocketModel.new()
	var b := str(a.get("blocked", ""))
	var c := str(a.get("cover", ""))
	if b.length() != PocketModel.GRID * PocketModel.GRID or c.length() != b.length():
		return
	for i in b.length():
		model.blocked[i] = 1 if b.unicode_at(i) == 49 else 0
		model.cover[i] = 1 if c.unicode_at(i) == 49 else 0
	model.range_cells = int(a.get("range", model.range_cells))
	model.attack_ap = int(a.get("attack_ap", model.attack_ap))
	model.overwatch_ap = int(a.get("overwatch_ap", model.overwatch_ap))
	model.hit_pct = int(a.get("hit_pct", model.hit_pct))
	model.overwatch_hit_pct = int(a.get("overwatch_hit_pct", model.overwatch_hit_pct))
	model.cover_hit_penalty_pct = int(a.get("cover_hit_penalty_pct", model.cover_hit_penalty_pct))
	_snap = _empty_snapshot()
	_snap["model"] = model
	_snap["objective"] = Vector2i(int(a.get("objective_x", 32)), int(a.get("objective_y", 32)))
	_queues.clear()

func _on_state(s: Dictionary) -> void:
	if _arena.is_empty():
		return
	_state_tick = int(s.get("tick", 0))
	_state_at_ms = Time.get_ticks_msec()
	var names := ["open", "won", "wiped", "expired"]
	_snap["status"] = names[clampi(int(s.get("status", 0)), 0, 3)]
	_snap["turns_held"] = int(s.get("turns_held", 0))
	var units := []
	for i in (s.get("units", []) as Array).size():
		var u: Dictionary = s["units"][i]
		units.append({"id": i, "cell": Vector2i(int(u["cx"]), int(u["cy"])), "hp": int(u["hp"]), "ap": int(u["ap"]),
			"armed": int(u["armed"]) == 1, "alive": int(u["alive"]) == 1, "planned_ap": int(u["ap"])})
	var intruders := []
	for e in s.get("intruders", []):
		intruders.append({"id": int(e["id"]), "cell": Vector2i(int(e["cx"]), int(e["cy"])), "faction": "", "loud": false})
	_snap["units"] = units
	_snap["intruders"] = intruders
	hits = s.get("hits", [])
	_snap["waiting"] = false
	_apply_clock(_state_tick)

func _apply_clock(tick: int) -> void:
	var open_t := int(_arena.get("open_ticks", OPEN_TICKS))
	var turn_t := int(_arena.get("turn_ticks", TURN_TICKS))
	var t := maxi(0, tick - int(_arena.get("opened_tick", 0)))
	var inr := t % (open_t + turn_t)
	var rnd := t / (open_t + turn_t)
	if rnd != _queue_round:
		_queue_round = rnd
		_queues.clear()          # a new round: the orders were consumed by the last turn
	if inr < open_t:
		_snap["phase"] = "open"
		_snap["ticks_left"] = open_t - inr
		_snap["phase_ticks"] = open_t
	else:
		_snap["phase"] = "turn"
		_snap["ticks_left"] = open_t + turn_t - inr
		_snap["phase_ticks"] = turn_t
	_snap["round"] = rnd
	if _net != null and _snap["phase"] == "open":
		# Orders are planned against the AP the units will have when the turn starts.
		for u in _snap["units"]:
			if u["alive"]:
				# The server's figure while it is planning (it includes Athenian provisions); the base figure otherwise.
				u["ap"] = maxi(int(u.get("planned_ap", 0)), int(_arena.get("ap", 6)))

## Whom to sail for from the next star on: Thebes, Athens, Sparta, the Merchants, and round again.
func cycle_patron() -> void:
	var order := [8, 2, 1, 5]
	next_patron = order[(order.find(next_patron) + 1) % order.size()]
	if _net != null:
		_net.send_pocket_orders(4, [{"k": "attack", "id": next_patron}])  # unit 4: the patron (docs/features/argo-voyages.md)

## Orders typed this round for a unit (they are resent whole each time one is added).
func queue_of(unit: int) -> Array:
	return _queues.get(unit, [])

func add_order(unit: int, order: Dictionary) -> bool:
	var q: Array = _queues.get(unit, []).duplicate()
	if q.size() >= 8:
		return false
	q.append(order)
	_queues[unit] = q
	_send_queue(unit)
	return true

func clear_orders(unit: int) -> void:
	_queues[unit] = []
	_send_queue(unit)

func _send_queue(unit: int) -> void:  # the fake feed has no server and just keeps the queue
	if _net != null:
		_net.send_pocket_orders(unit, _queues[unit])

static func fake() -> PocketFeed:
	var f := PocketFeed.new()
	f._build()
	return f

func _build() -> void:
	var model := PocketModel.new()
	var rng := RandomNumberGenerator.new()
	rng.seed = 12345
	# Disc of radius 32 cells; walls are clusters, cover sits beside them.
	for y in PocketModel.GRID:
		for x in PocketModel.GRID:
			var dx := x - 31.5
			var dy := y - 31.5
			if dx * dx + dy * dy > 32.0 * 32.0:
				model.blocked[y * PocketModel.GRID + x] = 1
	var walls := [Vector2i(26, 26), Vector2i(27, 26), Vector2i(28, 26), Vector2i(36, 30), Vector2i(36, 31), Vector2i(36, 32),
			Vector2i(30, 37), Vector2i(31, 37), Vector2i(24, 33), Vector2i(24, 34), Vector2i(40, 24), Vector2i(41, 24), Vector2i(33, 22)]
	for w in walls:
		model.blocked[PocketModel.idx(w)] = 1
	var covers := [Vector2i(29, 27), Vector2i(35, 31), Vector2i(37, 33), Vector2i(32, 36), Vector2i(25, 32), Vector2i(34, 23),
			Vector2i(39, 25), Vector2i(29, 33), Vector2i(31, 29)]
	for c in covers:
		model.cover[PocketModel.idx(c)] = 1
	_snap = {
		"model": model,
		"round": 0, "phase": "open", "ticks_left": OPEN_TICKS, "phase_ticks": OPEN_TICKS, "status": "open",
		"objective": Vector2i(32, 32), "turns_held": 0,
		"units": [
			{"id": 0, "cell": Vector2i(27, 38), "hp": 100, "ap": 6, "armed": false, "alive": true},
			{"id": 1, "cell": Vector2i(28, 38), "hp": 100, "ap": 4, "armed": true, "alive": true},
			{"id": 2, "cell": Vector2i(27, 39), "hp": 60, "ap": 6, "armed": false, "alive": true},
			{"id": 3, "cell": Vector2i(28, 39), "hp": 0, "ap": 0, "armed": false, "alive": false},
		],
		"intruders": [
			{"id": 7, "cell": Vector2i(38, 29), "faction": "sparta", "loud": true},
			{"id": 9, "cell": Vector2i(30, 25), "faction": "thebes", "loud": false},
		],
	}

func model() -> PocketModel:
	return _snap["model"]

## Advance the fake clock by `ticks` and wander the intruders a little.
func advance(ticks: int) -> void:
	for i in ticks:
		_tick += 1
		var in_round := _tick % (OPEN_TICKS + TURN_TICKS)
		if in_round < OPEN_TICKS:
			_snap["phase"] = "open"
			_snap["ticks_left"] = OPEN_TICKS - in_round
			_snap["phase_ticks"] = OPEN_TICKS
		else:
			_snap["phase"] = "turn"
			_snap["ticks_left"] = OPEN_TICKS + TURN_TICKS - in_round
			_snap["phase_ticks"] = TURN_TICKS
		_snap["round"] = _tick / (OPEN_TICKS + TURN_TICKS)
		if _tick % 20 == 0:
			var intr: Array = _snap["intruders"]
			for e in intr:
				var c: Vector2i = e["cell"]
				var step := Vector2i(1 if ((_tick / 20 + e["id"]) % 3) == 0 else 0, -1 if ((_tick / 20 + e["id"]) % 4) == 0 else 0)
				if _snap["model"].walkable(c + step):
					e["cell"] = c + step

func snapshot() -> Dictionary:
	if _net != null and not _arena.is_empty() and not _snap.get("waiting", true):
		# The clock keeps running between state messages (about 10 a second).
		var since := float(Time.get_ticks_msec() - _state_at_ms) / 1000.0
		_apply_clock(_state_tick + int(since * POCKET_HZ))
	return _snap
