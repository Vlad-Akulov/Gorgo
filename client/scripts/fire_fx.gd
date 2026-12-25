extends RefCounted
## The fires seen at work, for every view: who is lighting or putting out a watch-fire throws torch sparks or sand into
## it, and the fire itself catches, flickers, sinks and smokes. The cracked forge's sacred fire does the same. All of it
## is read off what a snapshot already says (a ring's progress climbing), so nothing is added to the wire.

const REACH := 8.0      # BeaconConfig.radius
const BOWL := 3.0       # height of the brazier above the ground
const HEARTH := Vector3(-0.5, 2.6, -0.3)  # the forge's fire, in the model's own metres (models.gd set_forge)
const SPARK := Color(1.0, 0.62, 0.12)
const SAND := Color(0.86, 0.72, 0.46)
const SMOKE := Color(0.22, 0.2, 0.2, 0.75)
const ACTIVE_S := 0.4   # progress seen climbing this recently means someone is at it
const AFTER_S := 4.0    # smoke left behind by a fire that has gone out

var _fires := {}        # fire node's instance id -> state


## `row` is the beacon's objective row. `crew` lists those who might be at it: [{node, theban, ...}]. Returns the ones
## who are, each with `lighting` set, so the view can turn them to the fire and swing their arms.
func beacon(fire: Node3D, row: Array, crew: Array, dt: float) -> Array:
	var st := _state(fire)
	var lit := int(row[5]) == 1
	var light := 0 if lit else int(row[4])
	var douse := int(row[6]) if lit and row.size() > 6 else 0
	if light > int(st.light):
		st.lighting = ACTIVE_S
	if douse > int(st.douse):
		st.dousing = ACTIVE_S
	st.light = light
	st.douse = douse
	st.lighting = maxf(0.0, st.lighting - dt)
	st.dousing = maxf(0.0, st.dousing - dt)
	if st.was_lit != null and st.was_lit != lit:
		(st.flare as CPUParticles3D).restart()
		(st.flare as CPUParticles3D).color = SPARK if lit else SAND
		st.after = 0.0 if lit else AFTER_S
	st.was_lit = lit
	st.after = maxf(0.0, st.after - dt)

	var out := []
	var bowl := fire.position + Vector3(0, BOWL, 0)
	var lighting: bool = st.lighting > 0.0 and not lit
	if lighting or st.dousing > 0.0:
		for c: Dictionary in crew:
			var node: Node3D = c.node
			if bool(c.theban) != lighting or Vector2(node.position.x - fire.position.x, node.position.z - fire.position.z).length() > REACH:
				continue
			c["lighting"] = lighting
			out.append(c)
	_streams(st, fire, out, bowl)

	var flame := fire.get_node_or_null("flame") as Node3D
	if flame != null and flame.visible:
		var size := 1.0 - 0.75 * douse / 100.0 if lit else 0.2 + 0.6 * light / 100.0
		var t := Time.get_ticks_msec() / 1000.0 + fire.position.x
		var flick := 0.12 * sin(t * 11.0) + 0.08 * sin(t * 23.0)
		flame.scale = Vector3(size * (1.0 - flick * 0.5), size * (1.0 + flick), size * (1.0 - flick * 0.5))
		flame.position.y = 2.5 + 1.1 * flame.scale.y  # it stands on the brazier however low it burns
	(st.embers as CPUParticles3D).emitting = lit or light > 0
	(st.smoke as CPUParticles3D).emitting = douse > 0 or st.after > 0.0
	return out


## Whether this watch-fire needs to be told who stands by it: its ring is filling, or a stream is still running.
func wanted(fire: Node3D, row: Array) -> bool:
	var st: Variant = _fires.get(fire.get_instance_id())
	if st != null and (st.lighting > 0.0 or st.dousing > 0.0):
		return true
	return int(row[6]) > 0 if int(row[5]) == 1 and row.size() > 6 else int(row[4]) > 0


## The same for the forge: its fire has just changed, or the handover is still being shown.
func forge_wanted(node: Node3D, burning: bool) -> bool:
	var st: Variant = _fires.get(node.get_instance_id())
	return st != null and (st.dousing > 0.0 or (st.was_lit != null and st.was_lit != burning))


## The forge's fire. `bearers` are the nodes near it when it is handed over (Corinth's caravan).
func forge(node: Node3D, burning: bool, bearers: Array, dt: float) -> void:
	var st := _state(node, HEARTH)
	if st.was_lit != null and st.was_lit != burning:
		if burning:
			st.dousing = 1.6  # (here: the handover)
			(st.flare as CPUParticles3D).restart()
		else:
			st.after = AFTER_S
	st.was_lit = burning
	st.after = maxf(0.0, st.after - dt)
	st.dousing = maxf(0.0, st.dousing - dt)
	st.grow = move_toward(st.grow, 1.0 if burning else 0.0, dt * 0.8)
	var unscale := 1.0 / maxf(node.scale.x, 0.01)
	var hearth := node.position + node.basis.orthonormalized() * HEARTH
	var near := []
	if st.dousing > 0.0:
		for b: Node3D in bearers:
			if Vector2(b.position.x - node.position.x, b.position.z - node.position.z).length() <= 12.0:
				near.append({"node": b, "lighting": true})
	_streams(st, node, near, hearth)
	var flame := node.get_node_or_null("Flame") as Node3D
	if flame != null and burning:
		var flick := 0.1 * sin(Time.get_ticks_msec() / 90.0) + 0.06 * sin(Time.get_ticks_msec() / 41.0)
		flame.scale = Vector3.ONE * unscale * (0.3 + 0.7 * st.grow)
		for tongue in flame.get_children():
			if tongue is MeshInstance3D and (tongue as MeshInstance3D).mesh is CylinderMesh:
				(tongue as Node3D).scale.y = 1.0 + flick * (1.0 if tongue.get_index() % 2 == 0 else -1.0)
	(st.embers as CPUParticles3D).emitting = burning
	(st.smoke as CPUParticles3D).emitting = st.after > 0.0


## One stream from each doer's hands into the fire, and a torch for those who are lighting.
func _streams(st: Dictionary, host: Node3D, doers: Array, into: Vector3) -> void:
	var live := {}
	for c: Dictionary in doers:
		var node: Node3D = c.node
		var key := node.get_instance_id()
		live[key] = true
		if not st.streams.has(key):
			var p := _particles(18, 0.45, 0.12, SPARK)
			p.spread = 7.0
			p.gravity = Vector3(0, -14, 0)
			p.local_coords = false
			host.add_child(p)
			p.top_level = true
			var torch := _torch()
			host.add_child(torch)
			torch.top_level = true
			st.streams[key] = [p, torch]
		var stream: CPUParticles3D = st.streams[key][0]
		var torch: Node3D = st.streams[key][1]
		var flat := Vector3(into.x - node.position.x, 0, into.z - node.position.z).normalized()
		var swing := sin(Time.get_ticks_msec() / 140.0 + key % 7)
		var hand := node.position + Vector3(0, 1.7 + 0.25 * swing, 0) + flat * (0.55 + 0.2 * swing)
		var v := (into - hand) / 0.45 - 0.5 * stream.gravity * 0.45
		stream.global_position = hand
		stream.direction = v.normalized()
		stream.initial_velocity_min = v.length() * 0.95
		stream.initial_velocity_max = v.length() * 1.05
		stream.color = SPARK if bool(c.lighting) else SAND
		stream.emitting = true
		torch.visible = bool(c.lighting)
		torch.global_position = hand
	for key in st.streams.keys():
		if not live.has(key):
			(st.streams[key][0] as Node).queue_free()
			(st.streams[key][1] as Node).queue_free()
			st.streams.erase(key)


func _state(fire: Node3D, at := Vector3(0, BOWL, 0)) -> Dictionary:
	var id := fire.get_instance_id()
	if _fires.has(id):
		return _fires[id]
	for old in _fires.keys():  # a new match freed the old fires
		if not is_instance_id_valid(old):
			_fires.erase(old)
	var embers := _particles(16, 1.4, 0.14, SPARK)
	embers.gravity = Vector3(0, 1.5, 0)
	embers.initial_velocity_min = 0.8
	embers.initial_velocity_max = 2.0
	embers.spread = 30.0
	var smoke := _particles(22, 2.4, 0.8, SMOKE)
	smoke.gravity = Vector3(0.6, 1.2, 0)
	smoke.initial_velocity_min = 1.0
	smoke.initial_velocity_max = 2.2
	smoke.spread = 18.0
	var flare := _particles(40, 0.8, 0.18, SPARK)
	flare.one_shot = true
	flare.explosiveness = 0.95
	flare.gravity = Vector3(0, -6, 0)
	flare.initial_velocity_min = 3.0
	flare.initial_velocity_max = 7.0
	flare.spread = 70.0
	for p: CPUParticles3D in [embers, smoke, flare]:
		p.position = at
		fire.add_child(p)
	var st := {"light": 0, "douse": 0, "lighting": 0.0, "dousing": 0.0, "was_lit": null, "after": 0.0, "grow": 0.0,
		"embers": embers, "smoke": smoke, "flare": flare, "streams": {}}
	_fires[id] = st
	return st


func _particles(amount: int, life: float, size: float, color: Color) -> CPUParticles3D:
	var p := CPUParticles3D.new()
	var box := BoxMesh.new()
	box.size = Vector3.ONE * size
	var mat := StandardMaterial3D.new()
	mat.shading_mode = BaseMaterial3D.SHADING_MODE_UNSHADED
	mat.vertex_color_use_as_albedo = true
	mat.transparency = BaseMaterial3D.TRANSPARENCY_ALPHA
	box.material = mat
	p.mesh = box
	p.amount = amount
	p.lifetime = life
	p.direction = Vector3.UP
	p.color = color
	p.emitting = false
	p.cast_shadow = GeometryInstance3D.SHADOW_CASTING_SETTING_OFF
	return p


func _torch() -> Node3D:
	var root := Node3D.new()
	for spec: Array in [[0.04, 0.04, 0.8, Vector3(0, -0.3, 0), Color(0.4, 0.27, 0.15), false], [0.0, 0.16, 0.42, Vector3(0, 0.3, 0), SPARK, true]]:
		var cone := CylinderMesh.new()
		cone.top_radius = spec[0]
		cone.bottom_radius = spec[1]
		cone.height = spec[2]
		var mat := StandardMaterial3D.new()
		mat.albedo_color = spec[4]
		if spec[5]:
			mat.shading_mode = BaseMaterial3D.SHADING_MODE_UNSHADED
		var m := MeshInstance3D.new()
		m.mesh = cone
		m.material_override = mat
		m.position = spec[3]
		m.cast_shadow = GeometryInstance3D.SHADOW_CASTING_SETTING_OFF
		root.add_child(m)
	return root
