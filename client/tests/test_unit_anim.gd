extends SceneTree
## godot --headless --path client --script tests/test_unit_anim.gd

const SIZES := [0.5, 1.8, 3.0, 9.0]

func _box_model(h: float) -> Node3D:
	var n := Node3D.new()
	var mi := MeshInstance3D.new()
	var bm := BoxMesh.new()
	bm.size = Vector3(h * 0.5, h, h * 0.8)
	mi.mesh = bm
	mi.position = Vector3(0, h * 0.5, 0)
	n.add_child(mi)
	return n

func _make(gait: String, h: float, atk := "thrust", die := "collapse") -> UnitAnim:
	var a := UnitAnim.new()
	a.apply_profile({"gait": gait, "attack": atk, "die": die, "lurch": 0.5})
	a.setup(_box_model(h), a.gait, h, 0.4)
	root.add_child(a)
	return a

func _min_y(a: UnitAnim) -> float:
	var mi: MeshInstance3D = a.model.get_child(0)
	var bb := mi.get_aabb()
	var xf: Transform3D = a.pivot.transform * a.model.transform * mi.transform
	var m := INF
	for i in 8:
		m = minf(m, (xf * bb.get_endpoint(i)).y)
	return m

func _init() -> void:
	var fails := 0
	# 1. profiles
	var manifest: Array = JSON.parse_string(FileAccess.get_file_as_string(
		ProjectSettings.globalize_path("res://").path_join("../assets/manifest.json").simplify_path()))
	var ents := {}
	for e in manifest:
		ents[e["entity"]] = e
	var profs := UnitAnim.profiles()
	if profs.size() < 40:
		print("FAIL few profiles ", profs.size()); fails += 1
	var fac := {}
	for name in profs:
		var p: Dictionary = profs[name]
		if not ents.has(name) and not name in ["theban_trader", "corinth_chariot"]:  # (those are built in code, not from the manifest)
			print("FAIL not in manifest ", name); fails += 1
		fac[p.get("faction", "")] = true
		if not (p.get("gait", "") in UnitAnim.GAITS) or not (p.get("attack", "") in UnitAnim.ATTACKS) or not (p.get("die", "") in UnitAnim.DIES):
			print("FAIL bad enum ", name); fails += 1
		for key in ["march_hz", "run_hz", "lean_deg", "bob", "sway"]:
			if typeof(p.get(key)) != TYPE_FLOAT and typeof(p.get(key)) != TYPE_INT:
				print("FAIL missing ", key, " ", name); fails += 1
		if ents.has(name) and ents[name]["faction"] != p.get("faction"):
			print("FAIL faction mismatch ", name); fails += 1
		var a := UnitAnim.make(name, _box_model(float(ents[name]["height_m"]) if ents.has(name) else 2.0))
		root.add_child(a)
		if a.gait != p["gait"] or a.attack_style != p["attack"]:
			print("FAIL make ", name); fails += 1
		a.free()
	for f in ["sparta", "thebes", "athens", "argo"]:
		if not fac.has(f):
			print("FAIL faction missing ", f); fails += 1
	# every person/beast/vehicle role in those factions has a profile
	var must := ["spartan_champion", "theban_skeleton_warrior", "athenian_trireme", "athenian_donkey_cart",
		"argonaut_boreads_flyer", "argonaut_wounded_downed", "theban_bone_ballista", "argo_rowing_boat_small"]
	for m in must:
		if not profs.has(m):
			print("FAIL no profile ", m); fails += 1
	# unknown entity -> default biped
	var d := UnitAnim.make("__nope__", _box_model(2.0)); root.add_child(d)
	if d.gait != "biped":
		print("FAIL default"); fails += 1
	d.free()

	# 2. all gaits x states x attack/die styles: no ground clipping, bounded offsets
	var states := [UnitAnim.State.IDLE, UnitAnim.State.WALK, UnitAnim.State.CHASE, UnitAnim.State.ATTACK,
		UnitAnim.State.STAGGER, UnitAnim.State.DEAD, UnitAnim.State.MARCH, UnitAnim.State.RUN]
	for gait in UnitAnim.GAITS:
		for h in SIZES:
			for st in states:
				var combos: Array = [["thrust", "collapse"]]
				if st == UnitAnim.State.ATTACK:
					combos = []
					for at in UnitAnim.ATTACKS: combos.append([at, "collapse"])
				elif st == UnitAnim.State.DEAD:
					combos = []
					for dd in UnitAnim.DIES: combos.append(["thrust", dd])
				for cb in combos:
					var a := _make(gait, h, cb[0], cb[1])
					a.set_state(UnitAnim.State.MARCH, 2.0)
					for i in 15: a.tick(1.0 / 30.0)
					a.set_state(st, 3.0)
					for i in 150:
						a.tick(1.0 / 30.0)
						var my := _min_y(a)
						if my < -0.001:
							print("FAIL clip ", gait, " ", cb, " h=", h, " st=", st, " y=", my); fails += 1; break
						if a.pivot.position.length() >= 0.6 * h or not is_finite(a.pivot.position.length()):
							print("FAIL offset ", gait, " ", cb, " h=", h, " st=", st, " off=", a.pivot.position.length()); fails += 1; break
					a.free()
	# 3. attack styles are distinct from each other
	var sig := {}
	for at in ["thrust", "swing", "shoot", "cast", "ram"]:
		var a := _make("biped", 2.0, at)
		for i in 10: a.tick(0.05)
		a.set_state(UnitAnim.State.ATTACK)
		var tr: Array = []
		for i in 60:
			a.tick(0.02); tr.append(a.pivot.transform)
		sig[at] = tr
		a.free()
	var keys := sig.keys()
	for i in keys.size():
		for j in range(i + 1, keys.size()):
			var diff := 0.0
			for n in 60:
				diff += (sig[keys[i]][n].origin - sig[keys[j]][n].origin).length() + (sig[keys[i]][n].basis.get_euler() - sig[keys[j]][n].basis.get_euler()).length()
			if diff < 0.2:
				print("FAIL attacks too alike ", keys[i], " ", keys[j], " ", diff); fails += 1
	# die styles distinct and frozen
	var dsig := {}
	for dd in ["collapse", "topple", "sink", "crumble"]:
		var a := _make("biped", 2.0, "thrust", dd)
		a.set_state(UnitAnim.State.DEAD)
		for i in 100: a.tick(1.0 / 60.0)
		var x1 := a.pivot.transform
		for i in 100: a.tick(1.0 / 60.0)
		if x1 != a.pivot.transform or not a.is_dead_settled():
			print("FAIL die not frozen ", dd); fails += 1
		dsig[dd] = x1
		a.free()
	for i in 4:
		for j in range(i + 1, 4):
			var k1: String = dsig.keys()[i]; var k2: String = dsig.keys()[j]
			if dsig[k1].is_equal_approx(dsig[k2]):
				print("FAIL die alike ", k1, " ", k2); fails += 1

	# 4. formation: 4 units, same phase, in lockstep and deterministic
	for st in [UnitAnim.State.MARCH, UnitAnim.State.RUN]:
		var run1: Array = []
		for rep in 2:
			var form: Array = []
			for i in 4:
				var a := _make("biped", 1.9)
				a.march_hz = 1.8
				a.phase = 0.25
				a.set_state(st, 0.0)
				form.append(a)
			var xs: Array = []
			for s in 90:
				for a in form: a.tick(0.0173)
				for i in range(1, 4):
					if form[i].pivot.transform != form[0].pivot.transform:
						print("FAIL formation out of phase step ", s); fails += 1; break
				xs.append(form[0].pivot.transform)
			run1.append(xs)
			for a in form: a.free()
		if run1[0] != run1[1]:
			print("FAIL formation nondeterministic"); fails += 1
		if run1[0][10] == run1[0][40]:
			print("FAIL formation does not move"); fails += 1
	# marching actually moves; march faster than idle
	var m := _make("biped", 2.0); m.set_state(UnitAnim.State.MARCH, 0.0)
	var lo := INF; var hi := -INF
	for i in 120:
		m.tick(1.0 / 60.0); lo = minf(lo, m.pivot.position.y); hi = maxf(hi, m.pivot.position.y)
	if hi - lo < 0.01:
		print("FAIL march no bob"); fails += 1
	m.free()
	# the peaceful motions move the body and never squash it (a squashed one cannot be drawn in a batch)
	for chore in ["idle", "pray", "haggle", "haul"]:
		var c := _make("biped", 2.0); c.chore = chore; c._odd = 0.0
		if chore == "haul": c.set_state(UnitAnim.State.WALK, 2.0)
		var seen := {}
		for i in 600:
			c.tick(1.0 / 30.0)
			var s := c.pivot.transform.basis.get_scale()
			if absf(s.x - s.y) > 0.04 * s.x or absf(s.z - s.x) > 0.04 * s.x:
				print("FAIL chore squashes ", chore); fails += 1; break
			seen[snappedf(c.pivot.rotation.x + c.pivot.rotation.y + c.pivot.rotation.z, 0.2)] = true
		if seen.size() < 2:
			print("FAIL chore does not move ", chore); fails += 1
		c.free()
	UnitMotion.places({"shrines": [[1, 10.0, 0.0]], "shop": {"x": 100.0, "y": 0.0}})
	for t in [[{}, Vector3(12, 0, 0), 0.0, "pray"], [{}, Vector3(104, 0, 0), 0.0, "haggle"], [{}, Vector3(40, 0, 0), 0.0, "idle"],
			[{"trader": true, "busy": true}, Vector3(40, 0, 0), 0.0, "haggle"], [{"loaded": true}, Vector3(10, 0, 0), 3.0, "haul"],
			[{"stone": true}, Vector3(10, 0, 0), 0.0, "still"]]:
		if UnitMotion.chore(t[0], t[1], t[2]) != t[3]:
			print("FAIL chore for ", t); fails += 1
	print("unit_anim tests: ", "ok (%d profiles)" % profs.size() if fails == 0 else "%d failed" % fails)
	quit(1 if fails else 0)
