class_name LairWander
extends RefCounted
## Wandering for a position-only (non-anchored) map monster: it lives at a lair and roams to
## seeded random points within `radius_m` of it (the loader sets that to the behaviour's tether
## radius, see world/wander/behavior.h LairSpec), pausing between legs.
##
## The C++ server only plans lairs so far (LairSpec: centre, tether radius, seed); it has no lair
## wander step yet, so this is the Godot client's deterministic stand-in: a pure function of
## (seed, tick) using the same splitmix64 as WanderRoute, so two clients agree. When the server
## gets its own lair wander it should replace this, like WanderRoute mirrors world/wander.
##
## Targets stay on tiles `valid` accepts (the whole leg is sampled), so land monsters do not
## walk into the sea and sea monsters stay on water. No valid target: the monster stays put.

const TICK_HZ := 20
const TRIES := 8

var center := Vector2.ZERO
var radius_m := 30.0
var speed_mps := 1.0
var pause_ticks := 100
var seed_value := 0
var valid: Callable = Callable()  ## (Vector2 metres) -> bool; empty means everywhere is valid

var _t0 := 0
var _from := Vector2.ZERO
var _to := Vector2.ZERO
var _travel := 0
var _heading := 0
var _k := 0


static func make(center_m: Vector2, radius: float, speed: float, pause_t: int, seed_v: int, valid_fn: Callable = Callable()) -> LairWander:
	var w := LairWander.new()
	w.center = center_m
	w.radius_m = maxf(radius, 0.0)
	w.speed_mps = maxf(speed, 0.01)
	w.pause_ticks = maxi(pause_t, 0)
	w.seed_value = seed_v
	w.valid = valid_fn
	w.reset()
	return w


func reset() -> void:
	_k = 0
	_t0 = 0
	_from = center
	_heading = 0
	_begin()


func _unit(k: int, salt: int) -> float:
	var x := WanderRoute.splitmix64(seed_value + k * 0x1F3D5B79 + salt * 0x51ED)
	return float((x >> 11) & 0x1FFFFFFFFFFFFF) / 9007199254740992.0


func _ok(p: Vector2) -> bool:
	return not valid.is_valid() or valid.call(p)


func _leg_ok(a: Vector2, b: Vector2) -> bool:
	var n := maxi(1, ceili(a.distance_to(b) / 3.0))  # a tile is 16 m: never skip over a thin strip
	for i in range(1, n + 1):
		if not _ok(a.lerp(b, float(i) / n)):
			return false
	return true


## Target of leg k, starting at `from`: a seeded point in the lair disc on valid ground, else `from`.
func pick_target(k: int, from: Vector2) -> Vector2:
	for a in TRIES:
		var r := radius_m * sqrt(_unit(k, a * 2 + 1))
		var ang := _unit(k, a * 2 + 2) * TAU
		var p := center + Vector2(cos(ang), sin(ang)) * r
		if _leg_ok(from, p):
			return p
	return from


func _begin() -> void:
	_to = pick_target(_k, _from)
	var d := _from.distance_to(_to)
	_travel = ceili(d / speed_mps * TICK_HZ) if d > 0.01 else 0
	if _travel > 0:
		var turns := atan2(_to.y - _from.y, _to.x - _from.x) / TAU
		_heading = int(round(fposmod(turns, 1.0) * 65536.0)) & 0xFFFF


## {pos: Vector2 metres, heading: turns (u16, 0 = +x, turning toward +y), moving: bool} at `tick`.
## Cheap when called with increasing ticks; going back restarts from tick 0.
func sample(tick: int) -> Dictionary:
	if tick < _t0:
		reset()
	while tick >= _t0 + _travel + pause_ticks and (_travel + pause_ticks) > 0:
		_t0 += _travel + pause_ticks
		_from = _to
		_k += 1
		_begin()
	var dt := tick - _t0
	if dt < _travel:
		return {"pos": _from.lerp(_to, float(dt) / float(_travel)), "heading": _heading, "moving": true}
	return {"pos": _to, "heading": _heading, "moving": false}
