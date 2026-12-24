extends SceneTree
## Headless test for scripts/interp.gd:
##   godot --headless --path client --script tests/test_interp.gd

const InterpScript := preload("res://scripts/interp.gd")
var failures := 0


func check(cond: bool, what: String) -> void:
	if not cond:
		failures += 1
		print("FAIL: ", what)


func world(tick: int, x: float, yaw: float, extra: Array = []) -> Dictionary:
	var units: Array = [[1, x, 10.0, 30, yaw, 1, 0, 0, 1]]
	units.append_array(extra)
	return {"t": "world", "tick": tick, "units": units, "heroes": [[9, x * 0.5, 5.0, 0.0, yaw, 0.0, 100, 0, 0, 0, 0.0, 0.0]], "buildings": [], "nodes": [], "match": {}, "me": {}}


func unit(w: Dictionary, id: int) -> Array:
	for u in w.get("units", []):
		if int(u[0]) == id:
			return u
	return []


## Feeds snapshots from a unit moving at 10 m/s, 20 Hz, with jittered arrival, then renders at 144 fps.
func run_motion(drop_tick: int, jitter_ms: float) -> Dictionary:
	var ip = InterpScript.new()
	var rng := RandomNumberGenerator.new()
	rng.seed = 7
	var arrivals: Array = []
	for i in 100:
		var tick := i * 3                           # 20 Hz at 60 ticks/s
		if tick == drop_tick:
			continue
		var t := float(tick) / 60.0
		arrivals.append({"at": 5.0 + t + 0.03 + rng.randf() * jitter_ms / 1000.0, "w": world(tick, t * 10.0, 0.0)})
	arrivals.sort_custom(func(a, b): return a.at < b.at)
	var ai := 0
	var now := 5.0
	var prev := -1.0
	var max_step := 0.0
	var max_back := 0.0
	var samples := 0
	while now < 5.0 + 99.0 * 3.0 / 60.0:
		while ai < arrivals.size() and arrivals[ai].at <= now:
			ip.push(arrivals[ai].w, arrivals[ai].at)
			ai += 1
		var rw: Dictionary = ip.compute(now)
		var u := unit(rw, 1)
		if not u.is_empty() and now > 5.6:
			var x := float(u[1])
			if prev >= 0.0:
				max_step = maxf(max_step, absf(x - prev))
				max_back = maxf(max_back, prev - x)
				samples += 1
			prev = x
		now += 1.0 / 144.0
	return {"max_step": max_step, "max_back": max_back, "samples": samples, "delay": ip.current_delay(), "rate": ip.rate()}


func _init() -> void:
	var frame_step := 10.0 / 144.0    # 10 m/s at 144 fps
	# 1. clean
	var r := run_motion(-1, 0.0)
	print("clean   ", r)
	check(r.samples > 200, "enough samples")
	check(r.max_step < frame_step * 1.25, "clean: per-frame step bounded (%f)" % r.max_step)
	check(r.max_back <= 0.0001, "clean: never moves backwards")
	check(absf(r.rate - 20.0) < 1.0, "rate estimated at ~20/s")
	# 2. jittered arrival (+-20 ms)
	r = run_motion(-1, 40.0)
	print("jitter  ", r)
	check(r.max_step < frame_step * 1.5, "jitter: per-frame step bounded (%f)" % r.max_step)
	check(r.max_back <= 0.0001, "jitter: never moves backwards")
	# 3. a dropped snapshot: interpolation spans the gap; speed stays constant
	r = run_motion(150, 0.0)
	print("dropped ", r)
	check(r.max_step < frame_step * 1.25, "drop: per-frame step bounded (%f)" % r.max_step)
	# 4. teleport: snaps, never slides 40 m across the map
	var ip = InterpScript.new()
	ip.fixed_delay = 0.1
	var t0 := 100.0
	for i in 10:
		var tick := i * 3
		var x := float(tick) / 60.0 * 10.0
		if i >= 5:
			x += 50.0    # respawn far away
		ip.push(world(tick, x, 0.0), t0 + float(tick) / 60.0)
	var prev := -1.0
	var worst := 0.0
	var now := t0 + 0.3
	while now < t0 + 0.45 + 0.1:
		var u := unit(ip.compute(now), 1)
		if not u.is_empty():
			if prev >= 0.0:
				worst = maxf(worst, absf(float(u[1]) - prev))
			prev = float(u[1])
		now += 1.0 / 144.0
	print("teleport worst frame step ", worst)
	# the only big step allowed is the snap itself (50 m); no frame may show an in-between
	var saw_mid := false
	now = t0 + 0.3
	while now < t0 + 0.55:
		var u := unit(ip.compute(now), 1)
		if not u.is_empty():
			var x := float(u[1])
			var base := (now - t0 - 0.1) * 10.0
			if x > base + 3.0 and x < base + 47.0:
				saw_mid = true
		now += 1.0 / 144.0
	check(not saw_mid, "teleport: no sliding through the middle")
	# 5. angles take the short way round the circle
	ip = InterpScript.new()
	ip.fixed_delay = 0.0
	ip.push(world(0, 0.0, TAU - 0.1), 10.0)
	ip.push(world(3, 1.0, 0.1), 10.05)
	var u := unit(ip.compute(10.025), 1)
	check(absf(wrapf(float(u[4]), -PI, PI)) < 0.01, "angle: interpolates 0.1 rad across the wrap, got %f" % float(u[4]))
	# 6. entities appear and disappear at their snapshot's time
	ip = InterpScript.new()
	ip.fixed_delay = 0.0
	ip.push(world(0, 0.0, 0.0), 20.0)
	ip.push(world(3, 1.0, 0.0, [[2, 5.0, 5.0, 30, 0.0, 1, 0, 0, 1]]), 20.05)
	check(unit(ip.compute(20.025), 2).is_empty(), "new entity is not shown before its snapshot")
	check(not unit(ip.compute(20.05), 2).is_empty(), "new entity is shown at its snapshot")
	ip.push(world(6, 2.0, 0.0), 20.10)
	check(not unit(ip.compute(20.06), 2).is_empty(), "entity stays until the snapshot that dropped it")
	check(unit(ip.compute(20.10), 2).is_empty(), "entity gone at the snapshot that dropped it")
	# 7. starved: extrapolate at most 100 ms
	ip = InterpScript.new()
	ip.fixed_delay = 0.0
	ip.push(world(0, 0.0, 0.0), 30.0)
	ip.push(world(3, 0.5, 0.0), 30.05)   # 10 m/s
	var x_now := float(unit(ip.compute(30.05), 1)[1])
	var x_long := float(unit(ip.compute(31.0), 1)[1])
	check(absf(x_long - x_now - 1.0) < 0.05, "extrapolation capped at 100 ms (1 m), got %f" % (x_long - x_now))
	# 8. duplicates and old snapshots are ignored; a restart clears the buffer
	ip = InterpScript.new()
	ip.push(world(300, 0.0, 0.0), 1.0)
	ip.push(world(300, 9.0, 0.0), 1.01)
	ip.push(world(299, 9.0, 0.0), 1.02)
	check(ip.depth() == 1, "duplicate and late snapshots ignored")
	ip.push(world(2, 0.0, 0.0), 2.0)
	check(ip.depth() == 1 and ip.last_tick == 2, "tick going back by a lot clears the buffer")
	# 9. a unit thrown 4 m between two snapshots slides there instead of jumping
	ip = InterpScript.new()
	ip.fixed_delay = 0.0
	for i in 20:
		ip.push(world(i * 3, 0.0 if i < 10 else 4.0, 0.0), float(i) * 0.05)
	var xs: Array = []
	ip.push(world(60, 4.0, 0.0), 1.0)
	for i in 30:
		xs.append(float(unit(ip.compute(0.45 + i * 0.01), 1)[1]))
	var biggest := 0.0
	for i in xs.size() - 1:
		biggest = maxf(biggest, xs[i + 1] - xs[i])
		check(xs[i + 1] >= xs[i] - 0.001, "a slide never goes back")
	check(biggest < 0.7 and is_equal_approx(xs[0], 0.0) and is_equal_approx(xs.back(), 4.0), "shove slid, biggest step %f: %s" % [biggest, xs])
	# 10. beasts are objectives, [id, kind 1, x, y, ...]: they glide between snapshots, a thrown one slides and is
	# named in "shoved", and other objectives are left alone
	ip = InterpScript.new()
	ip.fixed_delay = 0.0
	for i in 21:
		var at := 0.1 * i if i < 10 else 0.1 * i + 2.0
		var w := world(i * 3, 0.0, 0.0)
		w["objectives"] = [[7, 1, at, 0.0, 100, 0, 0], [8, 9, float(i), 0.0, 0, 0, 0]]
		ip.push(w, float(i) * 0.05)
	var mid: Dictionary = ip.compute(0.225)
	check(absf(float(mid.objectives[0][2]) - 0.45) < 0.02, "a beast glides between snapshots, got %f" % float(mid.objectives[0][2]))
	check(float(mid.objectives[1][2]) == floorf(float(mid.objectives[1][2])), "another objective is not blended")
	var was_at := float(ip.compute(0.42).objectives[0][2])
	var step := 0.0
	var named := false
	for i in 40:
		var now_w: Dictionary = ip.compute(0.43 + i * 0.01)
		var bx := float(now_w.objectives[0][2])
		named = named or now_w.get("shoved", {}).has(7)
		step = maxf(step, bx - was_at)
		was_at = bx
	check(named and step < 0.7, "a thrown beast slides, biggest step %f" % step)
	print("interp tests: ", "ok" if failures == 0 else "%d FAILED" % failures)
	quit(1 if failures > 0 else 0)
