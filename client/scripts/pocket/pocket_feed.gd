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

var _tick := 0
var _snap := {}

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
	return _snap
