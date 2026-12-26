extends RefCounted
## Snapshot interpolation for remote entities (see Net.render_world).
##
## Snapshots are placed on the *server's* clock (tick / tick_hz), not on the clock of when they
## happened to arrive, so network jitter does not become motion jitter. We render a little in the
## past (the "delay"), always between two snapshots we already have, and only extrapolate (for at
## most MAX_EXTRAPOLATION) when the network starves us.

const WINDOW := 1.0           # seconds of snapshots kept
const MIN_DELAY := 0.1   # never below two 20 Hz snapshot gaps, so we interpolate instead of extrapolating
const MAX_DELAY := 0.25
const MAX_EXTRAPOLATION := 0.1
const TELEPORT_M := 10.0
# A weapon or a bash throws a unit metres in one server tick. Drawn as it arrives, that is a teleport, so it is slid instead.
const SHOVE_SPEED := 20.0   # m/s; nothing walks or charges this fast
const SHOVE_MIN_M := 0.8
const SHOVE_S := 0.18       # how long the slide takes

# Entity sections of a world message: name -> {angle indices, extra scalar-lerp indices}.
# Positions are indices 1 and 2, except where "at" says where x stands.
# Objectives are [id, kind, x, y, ...]: the kinds in MOVING_KINDS are smoothed. Every section the bridge sends and
# every kObj kind in schema.h must be named here (test_bridge_json.cpp), so that nothing new is left to jump.
# Kinds that walk or ride: beast, relic, Giant, omen, ship, shade.
const MOVING_KINDS := [1, 2, 10, 13, 21, 22, 33, 39]
# Kinds that stand where they are put (or whose x, y are not a place): stone, post, beacon, vault, heart, pact,
# whisper, world event, tile, exit, shift, altar, hoard, lode, prices, throne, mouth, trap, star, Hydra head, flood mark, work site, fire, king's gold, sown field, Ares' altar, Hermes' race, the Palladium's drop spot, blockade, slowing field,
# the Labyrinth's way home, the camp its prizes go to.
const STILL_KINDS := [3, 4, 6, 7, 8, 9, 11, 12, 14, 15, 16, 17, 18, 19, 20, 23, 24, 25, 26, 27, 28, 29, 30, 31, 32, 34, 35, 36, 37, 38, 40, 41, 42, 43, 44]
# Sections not smoothed here: shrines stand still, monsters smooth themselves (monster_actor.gd), fx are effects.
const OTHER_SECTIONS := ["shrines", "monsters", "fx"]
const SECTIONS := {
	"units": {"angles": [4], "lerp": []},
	"heroes": {"angles": [4], "lerp": [3, 5, 10, 11]},   # yaw; z, pitch, vx, vy
	"buildings": {"angles": [], "lerp": []},
	"nodes": {"angles": [], "lerp": []},
	"objectives": {"angles": [], "lerp": [], "at": 2, "kinds": MOVING_KINDS},
}

var tick_hz := 60.0
var fixed_delay := -1.0       # >= 0 forces a delay in seconds (tests, debugging)

var snaps: Array = []          # oldest first: {t, arrival, w, idx}
var last_tick := -1
# network statistics
var interval := 0.0            # EMA of the gap between snapshot arrivals
var jitter := 0.0              # EMA of how late a snapshot is versus the fastest recent one
var delay := 0.1               # the delay currently used
var offset := 0.0              # arrival time minus server time for the fastest recent snapshot
var _have_offset := false
var _last_arrival := -1.0
var _shoves := {}            # unit or beast id -> {t: server time it was thrown, from: where it stood}


func clear() -> void:
	snaps.clear()
	_shoves.clear()
	last_tick = -1
	_have_offset = false
	_last_arrival = -1.0
	interval = 0.0
	jitter = 0.0


func depth() -> int:
	return snaps.size()


func rate() -> float:
	return 1.0 / interval if interval > 0.0 else 0.0


## `world` is a world message; `arrival` is the local time it arrived, in seconds.
func push(world: Dictionary, arrival: float) -> void:
	var tick := int(world.get("tick", 0))
	if last_tick >= 0 and tick < last_tick - 120:
		clear()  # the match restarted
	if tick <= last_tick:
		return    # duplicate or late: we already moved past it
	last_tick = tick
	var t := float(tick) / tick_hz
	var o := arrival - t
	if not _have_offset:
		offset = o
		_have_offset = true
	elif o < offset:
		# a faster packet than any seen: follow it quickly but not in one jump, because a jump
		# pushes render time past the newest snapshot (extrapolation) and units then snap back
		offset += (o - offset) * 0.25
	else:
		offset += (o - offset) * 0.002  # creep up slowly so a permanent slowdown is followed
	jitter += ((o - offset) - jitter) * 0.05
	if _last_arrival >= 0.0:
		var gap := arrival - _last_arrival
		interval = gap if interval == 0.0 else interval + (gap - interval) * 0.05
	_last_arrival = arrival
	var idx := {}
	for s in SECTIONS:
		var m := {}
		for e in world.get(s, []):
			m[int(e[0])] = e
		idx[s] = m
	if not snaps.is_empty():
		for s in ["units", "objectives"]:
			_note_shoves(snaps.back(), idx, s, t)
	snaps.append({"t": t, "arrival": arrival, "w": world, "idx": idx})
	while snaps.size() > 2 and t - float(snaps[0].t) > WINDOW:
		snaps.pop_front()
	# delay: two snapshot gaps plus a margin for jitter (in server time the gap is the tick gap)
	var gap_s := maxf(interval, 1.0 / tick_hz)
	var want := clampf(2.0 * gap_s + 2.0 * jitter, MIN_DELAY, MAX_DELAY)
	delay += (want - delay) * 0.1


func current_delay() -> float:
	return fixed_delay if fixed_delay >= 0.0 else delay


func _note_shoves(prev: Dictionary, idx: Dictionary, section: String, t: float) -> void:
	var was: Dictionary = prev.idx[section]
	var now: Dictionary = idx[section]
	var spec: Dictionary = SECTIONS[section]
	var x: int = spec.get("at", 1)
	var reach := maxf(SHOVE_MIN_M, SHOVE_SPEED * (t - float(prev.t)))
	for id in now:
		if was.has(id) and _moves(now[id], spec):
			var from := Vector2(float(was[id][x]), float(was[id][x + 1]))
			var moved := from.distance_to(Vector2(float(now[id][x]), float(now[id][x + 1])))
			if moved > reach and moved <= TELEPORT_M:
				_shoves[id] = {"t": float(prev.t), "from": from}


func _moves(e: Array, spec: Dictionary) -> bool:
	return not spec.has("kinds") or int(e[1]) in spec.kinds


## Holds a thrown unit or beast back along the way it came, easing to where it is over SHOVE_S.
## "shoved" names those on the way, so that a view does not turn them to face where they are thrown.
func _slide_shoves(w: Dictionary, rt: float) -> Dictionary:
	var out := w.duplicate()
	var shoved := {}
	for section in ["units", "objectives"]:
		var x: int = SECTIONS[section].get("at", 1)
		var rows: Array = w.get(section, []).duplicate()
		for i in rows.size():
			var id := int(rows[i][0])
			if not _shoves.has(id):
				continue
			var k := (rt - float(_shoves[id].t)) / SHOVE_S
			if k >= 1.0:
				_shoves.erase(id)
			elif k >= 0.0:
				var r: Array = rows[i].duplicate()
				var p: Vector2 = (_shoves[id].from as Vector2).lerp(Vector2(float(r[x]), float(r[x + 1])), 1.0 - (1.0 - k) * (1.0 - k))
				r[x] = p.x
				r[x + 1] = p.y
				rows[i] = r
				shoved[id] = true
		out[section] = rows
	out["shoved"] = shoved
	return out


## The world as it should be drawn at local time `now`.
func compute(now: float) -> Dictionary:
	if snaps.is_empty():
		return {}
	var rt := now - offset - current_delay()   # render time on the server's clock
	var w := _at(rt)
	return w if _shoves.is_empty() else _slide_shoves(w, rt)


func _at(rt: float) -> Dictionary:
	var n := snaps.size()
	var last: Dictionary = snaps[n - 1]
	if n == 1 or rt <= float(snaps[0].t):
		return _copy_of(snaps[0].w)
	if rt >= float(last.t):
		return _extrapolate(snaps[n - 2], last, minf(rt - float(last.t), MAX_EXTRAPOLATION))
	var i := n - 2
	while i > 0 and float(snaps[i].t) > rt:
		i -= 1
	var a: Dictionary = snaps[i]
	var b: Dictionary = snaps[i + 1]
	var span := float(b.t) - float(a.t)
	var alpha := clampf((rt - float(a.t)) / span, 0.0, 1.0) if span > 0.0 else 1.0
	return _blend(a, b, alpha)


func _copy_of(w: Dictionary) -> Dictionary:
	return w  # callers treat it as read-only


func _blend(a: Dictionary, b: Dictionary, alpha: float) -> Dictionary:
	var out: Dictionary = (b.w if alpha >= 0.5 else a.w).duplicate()  # scalars and sections from the nearer snapshot
	for s in SECTIONS:
		var spec: Dictionary = SECTIONS[s]
		var arr: Array = []
		var ai: Dictionary = a.idx[s]
		var bi: Dictionary = b.idx[s]
		for id in bi:
			var eb: Array = bi[id]
			if not ai.has(id):
				# appears when its snapshot's time is reached, not before
				if alpha >= 1.0:
					arr.append(eb)
				continue
			var ea: Array = ai[id]
			arr.append(eb if ea == eb else _lerp_entity(ea, eb, alpha, spec))  # one standing still needs no new row
		for id in ai:
			if not bi.has(id) and alpha < 1.0:
				arr.append(ai[id])   # still there until the snapshot that dropped it
		out[s] = arr
	return out


func _lerp_entity(ea: Array, eb: Array, alpha: float, spec: Dictionary) -> Array:
	var near: Array = eb if alpha >= 0.5 else ea
	var r := near.duplicate()
	if not _moves(eb, spec):
		return r
	var x: int = spec.get("at", 1)
	var pa := Vector2(float(ea[x]), float(ea[x + 1]))
	var pb := Vector2(float(eb[x]), float(eb[x + 1]))
	if pa.distance_to(pb) > TELEPORT_M:
		return r   # a jump (respawn, spawn point): do not slide across the map
	var p := pa.lerp(pb, alpha)
	r[x] = p.x
	r[x + 1] = p.y
	for k in spec.angles:
		r[k] = lerp_angle(float(ea[k]), float(eb[k]), alpha)
	for k in spec.lerp:
		if k < ea.size() and k < eb.size():
			r[k] = lerpf(float(ea[k]), float(eb[k]), alpha)
	return r


## Past the newest snapshot: continue at the velocity seen between the last two, for a short time.
func _extrapolate(a: Dictionary, b: Dictionary, ahead: float) -> Dictionary:
	var out: Dictionary = b.w.duplicate()
	var span := float(b.t) - float(a.t)
	if ahead <= 0.0 or span <= 0.0:
		return out
	for s in SECTIONS:
		var ai: Dictionary = a.idx[s]
		var arr: Array = []
		for e in b.idx[s].values():
			var r: Array = e.duplicate()
			var spec: Dictionary = SECTIONS[s]
			var x: int = spec.get("at", 1)
			if ai.has(int(e[0])) and _moves(e, spec):
				var ea: Array = ai[int(e[0])]
				var d := Vector2(float(e[x]) - float(ea[x]), float(e[x + 1]) - float(ea[x + 1]))
				if d.length() <= TELEPORT_M:
					r[x] = float(e[x]) + d.x / span * ahead
					r[x + 1] = float(e[x + 1]) + d.y / span * ahead
			arr.append(r)
		out[s] = arr
	return out
