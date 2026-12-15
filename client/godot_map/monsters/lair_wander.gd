class_name LairWander
extends RefCounted
## Lair wandering for position-only (non-anchored) map monsters: bit-exact integer port of
## world/wander/lair.cpp (LairWander). A trip is out to a seeded point inside the wander radius, a
## pause, and back, one per fixed-length slot; the monster rests at the centre for the rest of the
## slot. Pure function of (config, seed, tick); the vectors in tests/run_monsters_tests.gd are
## printed by the C++ `lair_tests --vectors`, so server and client agree.
## All positions are integer centimetres (Vector2i); metres are the caller's business.

const TICK_HZ := 20
const MAX_SPEED_CMPS := 100000
const MAX_PAUSE_TICKS := 1 << 30
const COORD_LIMIT := 1 << 22
const GOLDEN := -0x61C8864680B583EB        # 0x9E3779B97F4A7C15
const ATTEMPT_MUL := -0x2E4AB5CD2E6D12FD   # 0xD1B54A32D192ED03
const PHASE_SALT := 0x1A15
const TRIES := 16
const PROBE_CM := 100

var center := Vector2i.ZERO
var radius_cm := 0
var speed_cmps := 0
var tick_hz := TICK_HZ
var pause_ticks := 0
var ground: LairGround = null   ## null: anywhere
var seed_value := 0              ## signed view of the u64 seed

var _slot := 0


## null on a config the C++ side refuses (radius, speed, hz, pause or range).
static func make(center_cm: Vector2i, radius: int, speed: int, hz: int, pause_t: int, seed_v: int, g: LairGround = null) -> LairWander:
	if radius <= 0 or radius > COORD_LIMIT or speed <= 0 or speed > MAX_SPEED_CMPS:
		return null
	if hz <= 0 or hz > 1000 or pause_t < 0 or pause_t > MAX_PAUSE_TICKS:
		return null
	if absi(center_cm.x) + radius > COORD_LIMIT or absi(center_cm.y) + radius > COORD_LIMIT:
		return null
	var w := LairWander.new()
	w.center = center_cm
	w.radius_cm = radius
	w.speed_cmps = speed
	w.tick_hz = hz
	w.pause_ticks = pause_t
	w.seed_value = seed_v
	w.ground = g
	var leg_max := maxi(1, WanderRoute.ceili_div(radius * hz, speed))
	w._slot = 2 * (leg_max + pause_t)
	return w


func slot_ticks() -> int:
	return _slot


static func _dist_cm(dx: int, dy: int) -> int:  # ceil(sqrt(dx^2 + dy^2))
	var d2 := dx * dx + dy * dy
	var len := WanderRoute.isqrt(d2)
	if len * len < d2:
		len += 1
	return len


## Far point of trip k (the centre if no valid point was found).
@warning_ignore("integer_division")
func target(k: int) -> Vector2i:
	var c := center
	var R := radius_cm
	if ground != null and not ground.at(c):
		return c
	for a in TRIES:
		var h := WanderRoute.splitmix64(seed_value + k * GOLDEN + a * ATTEMPT_MUL)
		var x := (h & 0xFFFFFFFF) % (2 * R + 1) - R
		var y := ((h >> 32) & 0xFFFFFFFF) % (2 * R + 1) - R
		if x * x + y * y > R * R:
			continue
		if ground != null:
			var n := maxi(1, WanderRoute.ceili_div(_dist_cm(x, y), PROBE_CM))
			var good := true
			for i in range(1, n + 1):
				if not ground.at(Vector2i(c.x + x * i / n, c.y + y * i / n)):
					good = false
					break
			if not good:
				continue
		return Vector2i(c.x + x, c.y + y)
	return c


## {pos: Vector2i (cm), heading: u16 turns, moving: bool} at `tick` (0 <= tick < 2^40).
@warning_ignore("integer_division")
func sample(tick: int) -> Dictionary:
	var phase := WanderRoute.umod(WanderRoute.splitmix64(seed_value ^ PHASE_SALT), _slot)
	var t := tick + phase
	var k := t / _slot
	var o := t % _slot
	var c := center
	var p := target(k)
	var dx := p.x - c.x
	var dy := p.y - c.y
	if dx == 0 and dy == 0:
		return {"pos": c, "heading": 0, "moving": false}
	var T := maxi(1, WanderRoute.ceili_div(_dist_cm(dx, dy) * tick_hz, speed_cmps))
	var out := WanderRoute.atan2_turns(dy, dx)
	var back := WanderRoute.atan2_turns(-dy, -dx)
	if o < T:
		return {"pos": Vector2i(c.x + dx * o / T, c.y + dy * o / T), "heading": out, "moving": true}
	if o < T + pause_ticks:
		return {"pos": p, "heading": out, "moving": false}
	if o < 2 * T + pause_ticks:
		var r := o - T - pause_ticks
		return {"pos": Vector2i(p.x - dx * r / T, p.y - dy * r / T), "heading": back, "moving": true}
	return {"pos": c, "heading": back, "moving": false}
