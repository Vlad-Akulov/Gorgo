class_name WanderRoute
extends RefCounted
## Client port of world/wander/wander.cpp Route::make / sample / start_index.
## Integer-only so position and heading at a tick are bit-identical to the C++
## server. GDScript ints are signed 64-bit: seeds are passed as the signed
## reinterpretation of the unsigned 64-bit seed (use seed_from_string / u64
## literals as negatives), and unsigned shifts/modulo are emulated below.
## Route points are centimetres, speed cm/s, pauses in ticks (aggro Agent skipped).

const COORD_LIMIT := 1 << 22
const MAX_WAYPOINTS := 4096
const MAX_SPEED_CMPS := 100000
const MAX_PAUSE_TICKS := 1 << 30
const MAX_TICK_HZ := 1000

## Defaults used by maps/crete_proto (world/wander/check_routes.py).
const DEFAULT_SPEED_CMPS := 400
const DEFAULT_TICK_HZ := 20
const DEFAULT_PAUSE_TICKS := 400

const _ATAN := [536870912, 316933406, 167458907, 85004756, 42667331, 21354465, 10679838,
	5340245, 2670163, 1335087, 667544, 333772, 166886, 83443, 41722, 20861, 10430, 5215, 2608, 1304]

var points: Array[Vector2i] = []
var speed_cmps := 0
var tick_hz := 0
var seg_len: Array[int] = []
var seg_ticks: Array[int] = []
var seg_heading: Array[int] = []
var cum: Array[int] = []   # n+1 entries
var pause: Array[int] = []
var length_cm := 0
var error := ""


func cycle_ticks() -> int:
	return cum[cum.size() - 1]


# ------------------------------------------------------------ integer helpers

## floor(sqrt(v)) for 0 <= v < 2^63.
static func isqrt(v: int) -> int:
	var r := 0
	var bit := 1 << 62
	while bit > v:
		bit >>= 2
	while bit != 0:
		if v >= r + bit:
			v -= r + bit
			r = (r >> 1) + bit
		else:
			r >>= 1
		bit >>= 2
	return r


## Unsigned 64-bit splitmix64; input and output are the signed reinterpretation.
static func splitmix64(x: int) -> int:
	x += -0x61C8864680B583EB            # 0x9E3779B97F4A7C15 (wraps mod 2^64)
	x = (x ^ ((x >> 30) & 0x3FFFFFFFF)) * -0x40A7B892E31B1A47   # 0xBF58476D1CE4E5B9
	x = (x ^ ((x >> 27) & 0x1FFFFFFFFF)) * -0x6B2FB644ECCEEE15  # 0x94D049BB133111EB
	return x ^ ((x >> 31) & 0x1FFFFFFFF)


## (unsigned x) % n for n > 0.
static func umod(x: int, n: int) -> int:
	if x >= 0:
		return x % n
	return ((((x >> 1) & 0x7FFFFFFFFFFFFFFF) % n) * 2 + (x & 1)) % n


## 65536 == full turn, 0 == +x, CCW in the sim's (x, y) plane.
static func atan2_turns(dy: int, dx: int) -> int:
	if dx == 0 and dy == 0:
		return 0
	var x := dx * 65536
	var y := dy * 65536
	var z := 0
	if x < 0:
		x = -x
		y = -y
		z = 1 << 31
	for i in 20:
		var d := 1 if y < 0 else -1
		var nx := x - d * (y >> i)
		var ny := y + d * (x >> i)
		x = nx
		y = ny
		z -= d * (_ATAN[i] as int)
	return ((z + (1 << 15)) >> 16) & 0xFFFF


## FNV-1a 64 of a string, as a signed int: a stable per-monster seed from its id.
static func seed_from_string(s: String) -> int:
	var h := -0x340D631B7BDDDCDB  # 0xCBF29CE484222325
	for b in s.to_utf8_buffer():
		h = (h ^ b) * 0x100000001B3
	return h


## Strict parse of a canonical decimal u64 (map.json per-monster `seed`): digits
## only, no sign/whitespace, no leading zeros except "0", value <= 2^64-1.
## Returns the signed reinterpretation of the u64 (wraps above 2^63; `int(str)`
## would not), or null on any violation.
static func parse_seed(s: String) -> Variant:
	var n := s.length()
	if n == 0 or n > 20 or (n > 1 and s[0] == "0"):
		return null
	for i in n:
		var c := s.unicode_at(i)
		if c < 48 or c > 57:
			return null
	if n == 20 and s > "18446744073709551615":  # same length: lexicographic == numeric
		return null
	var v := 0
	for i in n:
		v = v * 10 + (s.unicode_at(i) - 48)  # wraps mod 2^64
	return v


## Per-match route seed: splitmix64(base ^ match_seed) (all signed views of u64).
## The server picks match_seed per match and must send it to clients in its
## match-start message (protocol not defined here); default 0 until then.
static func effective_route_seed(base: int, match_seed: int) -> int:
	return splitmix64(base ^ match_seed)


# ------------------------------------------------------------------- building

## cfg: points (Array of Vector2i, cm), speed_cmps, tick_hz, pause_ticks,
## optional pause_per_waypoint. Returns null on error (see push_error text).
static func make(pts: Array, speed: int = DEFAULT_SPEED_CMPS, hz: int = DEFAULT_TICK_HZ,
		pause_ticks: int = DEFAULT_PAUSE_TICKS, pause_per_waypoint: Array = []) -> WanderRoute:
	var n := pts.size()
	var err := ""
	if n < 2: err = "too few points"
	elif n > MAX_WAYPOINTS: err = "too many points"
	elif speed == 0 or speed > MAX_SPEED_CMPS: err = "bad speed"
	elif hz == 0 or hz > MAX_TICK_HZ: err = "bad tick_hz"
	elif not pause_per_waypoint.is_empty() and pause_per_waypoint.size() != n: err = "bad pause list"
	elif pause_ticks < 0 or pause_ticks > MAX_PAUSE_TICKS: err = "bad pause"
	if err == "":
		for p in pause_per_waypoint:
			if p < 0 or p > MAX_PAUSE_TICKS: err = "bad pause"
		for p in pts:
			if absi(p.x) > COORD_LIMIT or absi(p.y) > COORD_LIMIT: err = "out of range"
	if err != "":
		push_error("WanderRoute.make: " + err)
		return null
	var r := WanderRoute.new()
	for p in pts:
		r.points.append(Vector2i(p.x, p.y))
	r.speed_cmps = speed
	r.tick_hz = hz
	for i in n:
		r.pause.append(pause_per_waypoint[i] if not pause_per_waypoint.is_empty() else pause_ticks)
	r.cum.append(0)
	for i in n:
		var a: Vector2i = r.points[i]
		var b: Vector2i = r.points[(i + 1) % n]
		var dx := b.x - a.x
		var dy := b.y - a.y
		if dx == 0 and dy == 0:
			push_error("WanderRoute.make: zero length segment")
			return null
		var d2 := dx * dx + dy * dy
		var ln := isqrt(d2)
		if ln * ln < d2:
			ln += 1
		var ticks := maxi(1, ceili_div(ln * hz, speed))
		r.seg_len.append(ln)
		r.seg_ticks.append(ticks)
		r.seg_heading.append(atan2_turns(dy, dx))
		r.length_cm += ln
		r.cum.append(r.cum[i] + ticks + r.pause[(i + 1) % n])
	return r


static func ceili_div(a: int, b: int) -> int:
	return a / b + (1 if a % b != 0 else 0)


## Metre waypoints (map.json) to centimetres, rounding half away from zero (llround).
static func from_metres(route_m: Array, speed: int = DEFAULT_SPEED_CMPS, hz: int = DEFAULT_TICK_HZ,
		pause_ticks: int = DEFAULT_PAUSE_TICKS) -> WanderRoute:
	var pts: Array = []
	for p in route_m:
		pts.append(Vector2i(roundi(float(p.x) * 100.0), roundi(float(p.y) * 100.0)))
	return make(pts, speed, hz, pause_ticks)


# ------------------------------------------------------------------- sampling

func start_index(seed_value: int) -> int:
	return umod(splitmix64(seed_value), points.size())


## First i with cum[i] <= t < cum[i+1] (upper_bound - 1).
func _segment_at(t: int) -> int:
	var lo := 0
	var hi := cum.size()  # upper_bound over cum
	while lo < hi:
		var mid := (lo + hi) >> 1
		if cum[mid] <= t:
			lo = mid + 1
		else:
			hi = mid
	return lo - 1


## Pure function of (route, seed, tick). Returns
## {pos: Vector2i (cm), heading (0..65535), moving, segment, next_waypoint, eta_ticks, pause_left}.
func sample(seed_value: int, tick: int) -> Dictionary:
	var n := points.size()
	var cycle := cum[n]
	var t := (tick % cycle + cum[start_index(seed_value)]) % cycle
	var i := _segment_at(t)
	var in_seg := t - cum[i]
	var a: Vector2i = points[i]
	var b: Vector2i = points[(i + 1) % n]
	var T := seg_ticks[i]
	var s := {"segment": i, "heading": seg_heading[i]}
	if in_seg < T:
		var dx := b.x - a.x
		var dy := b.y - a.y
		s["pos"] = Vector2i(a.x + dx * in_seg / T, a.y + dy * in_seg / T)
		s["moving"] = true
		s["next_waypoint"] = (i + 1) % n
		s["eta_ticks"] = T - in_seg
		s["pause_left"] = 0
	else:
		var left := cum[i + 1] - t
		s["pos"] = b
		s["moving"] = false
		s["pause_left"] = left
		s["next_waypoint"] = (i + 2) % n
		s["eta_ticks"] = left + seg_ticks[(i + 1) % n]
	return s


## Heading in turns -> radians in the sim plane (CCW from +x, y down).
static func heading_rad(heading: int) -> float:
	return float(heading) * TAU / 65536.0


## Godot yaw (rotation about +Y) that points a model facing -Z along the sim
## heading, where Godot X = sim x and Godot Z = sim y.
## -Z rotated by yaw is (-sin yaw, 0, -cos yaw); equate with (cos h, 0, sin h).
static func yaw_for_heading(heading: int) -> float:
	return -heading_rad(heading) - PI * 0.5
