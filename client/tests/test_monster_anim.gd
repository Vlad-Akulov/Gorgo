extends SceneTree
## godot --headless --path client --script tests/test_monster_anim.gd

const SIZES := [1.5, 2.2, 10.0]

func _box_model(h: float) -> Node3D:
	var n := Node3D.new()
	var mi := MeshInstance3D.new()
	var bm := BoxMesh.new()
	bm.size = Vector3(h * 0.5, h, h * 0.8)
	mi.mesh = bm
	mi.position = Vector3(0, h * 0.5, 0)
	n.add_child(mi)
	return n

func _make(gait: String, h: float) -> MonsterAnim:
	var a := MonsterAnim.new()
	a.setup(_box_model(h), gait, h, 0.5)
	root.add_child(a)
	return a

## Lowest world y of the model's box, computed from the live transforms (independent of the lift code).
func _min_y(a: MonsterAnim) -> float:
	var mi: MeshInstance3D = a.model.get_child(0)
	var bb := mi.get_aabb()
	var xf: Transform3D = a.pivot.transform * a.model.transform * mi.transform
	var m := INF
	for i in 8:
		m = minf(m, (xf * bb.get_endpoint(i)).y)
	return m

func _init() -> void:
	print("running")
	var fails := 0
	var states := [MonsterAnim.State.IDLE, MonsterAnim.State.WALK, MonsterAnim.State.CHASE,
		MonsterAnim.State.ATTACK, MonsterAnim.State.STAGGER, MonsterAnim.State.DEAD]
	for gait in MonsterAnim.GAITS:
		for h in SIZES:
			for st in states:
				var a := _make(gait, h)
				a.set_state(MonsterAnim.State.WALK, 2.0)
				for i in 15: a.tick(1.0 / 30.0)
				a.set_state(st, 3.0)
				for i in 150:
					a.tick(1.0 / 30.0)
					var my := _min_y(a)
					if my < -0.001:
						print("FAIL clip ", gait, " h=", h, " st=", st, " y=", my); fails += 1; break
					var off := a.pivot.position.length()
					if off >= 0.6 * h:
						print("FAIL offset ", gait, " h=", h, " st=", st, " off=", off); fails += 1; break
				a.free()
	# attack lunge returns to rest within windup+recoil, and surges ~0.35*size
	for gait in MonsterAnim.GAITS:
		var h := 2.0
		var a := _make(gait, h)
		for i in 10: a.tick(0.05)
		var rest := a.pivot.position
		a.set_state(MonsterAnim.State.ATTACK)
		var peak := 0.0
		var t := 0.0
		while t < a.windup_s + 0.12 + 0.35 + 0.05:
			a.tick(0.01); t += 0.01
			peak = maxf(peak, -(a.pivot.position.z - rest.z))
		var back: float = absf(a.pivot.position.z - rest.z)
		if peak < 0.3 * h or peak > 0.4 * h:
			print("FAIL lunge peak ", gait, " ", peak); fails += 1
		if back > 0.02 * h:
			print("FAIL lunge rest ", gait, " ", back); fails += 1
		a.free()
	# death freezes
	for gait in MonsterAnim.GAITS:
		var a := _make(gait, 2.0)
		a.set_state(MonsterAnim.State.DEAD)
		for i in 100: a.tick(1.0 / 60.0)
		if not a.is_dead_settled():
			print("FAIL not settled ", gait); fails += 1
		var x1 := a.pivot.transform
		for i in 200: a.tick(1.0 / 60.0)
		if not x1.is_equal_approx(a.pivot.transform) or a.pivot.transform != x1:
			print("FAIL death not frozen ", gait); fails += 1
		if a.pivot.basis.get_euler().length() < 1.0:
			print("FAIL death did not topple ", gait); fails += 1
		a.free()
	# determinism
	for gait in MonsterAnim.GAITS:
		var a := _make(gait, 3.0)
		var b := _make(gait, 3.0)
		for s in [MonsterAnim.State.WALK, MonsterAnim.State.ATTACK, MonsterAnim.State.CHASE, MonsterAnim.State.STAGGER]:
			a.set_state(s, 2.5); b.set_state(s, 2.5)
			for i in 77:
				a.tick(0.0173); b.tick(0.0173)
			if a.pivot.transform != b.pivot.transform:
				print("FAIL determinism ", gait); fails += 1
		if not a.model.transform.is_equal_approx(Transform3D(Basis.IDENTITY, Vector3.ZERO)):
			print("FAIL model transform touched ", gait); fails += 1
		a.free(); b.free()
	# actor: defaults without behavior, state derivation
	var act := MonsterActor.new()
	root.add_child(act)
	act.setup("__no_such_monster__", Callable(), {}, _box_model(2.0))
	if act.anim.gait != "biped":
		print("FAIL default gait"); fails += 1
	act.apply_server_state(Vector3(0, 0, 0), 0.0, 0, false)
	act.step(0.1)
	act.apply_server_state(Vector3(0.5, 0, 0), 0.0, 0, true)
	act.step(0.1)
	if act.anim.state != MonsterAnim.State.WALK or absf(act.anim.speed_mps - 5.0) > 0.01:
		print("FAIL actor walk ", act.anim.state, " ", act.anim.speed_mps); fails += 1
	act.apply_server_state(Vector3(1.0, 0, 0), 0.0, 1, true)
	if act.anim.state != MonsterAnim.State.CHASE:
		print("FAIL actor chase"); fails += 1
	act.apply_server_state(Vector3(1.0, 0, 0), 0.0, 1, false)
	if act.anim.state != MonsterAnim.State.ATTACK:
		print("FAIL actor attack"); fails += 1
	for i in 20: act.step(0.1)
	if act.position.distance_to(Vector3(1, 0, 0)) > 0.01:
		print("FAIL actor smoothing"); fails += 1
	print("monster_anim tests: ", "ok" if fails == 0 else "%d failed" % fails)
	quit(1 if fails else 0)
