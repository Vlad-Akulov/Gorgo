class_name Landmarks
extends RefCounted
## Textured models for the map's trade landmarks: the dock (the neutral port) and the trade posts. Every surface has a texture
## drawn at runtime (planks, striped cloth, crate boards, stone), so nothing is a flat colour. Used by both the strategy and
## the first-person views: `Landmarks.make("dock")`, `Landmarks.make("post")`, and `Landmarks.set_post_stock(node, n)`.

static var _tex_cache := {}


static func _tex(kind: String) -> ImageTexture:
	if _tex_cache.has(kind):
		return _tex_cache[kind]
	var img := Image.create(64, 64, false, Image.FORMAT_RGB8)
	var rng := RandomNumberGenerator.new()
	rng.seed = hash(kind)
	for y in 64:
		for x in 64:
			var c := Color.WHITE
			match kind:
				"planks":  # wooden boards with dark seams and grain
					var board := int(y / 8)
					var base := 0.55 + 0.12 * sin(float(board) * 12.9898)
					c = Color(0.62, 0.42, 0.24) * (base + 0.08 * sin(float(x) * 0.7 + float(board) * 3.0) + rng.randf_range(-0.03, 0.03))
					if y % 8 == 0:
						c = Color(0.18, 0.11, 0.06)
				"awning":  # red and cream stripes
					c = Color(0.82, 0.2, 0.18) if int(x / 8) % 2 == 0 else Color(0.95, 0.9, 0.75)
					c *= 0.92 + rng.randf_range(0.0, 0.08)
				"sail":  # cream cloth with a blue band
					c = Color(0.93, 0.9, 0.8) * (0.93 + rng.randf_range(0.0, 0.07))
					if y > 24 and y < 36:
						c = Color(0.2, 0.4, 0.75)
				"crate":  # boards with a cross brace
					c = Color(0.7, 0.5, 0.28) * (0.9 + rng.randf_range(-0.05, 0.05))
					if x < 4 or x > 59 or y < 4 or y > 59 or absi(x - y) < 3 or absi(x + y - 63) < 3:
						c = Color(0.42, 0.27, 0.13)
				"stone":  # pale blocks
					var row := int(y / 16)
					var off := 8 if row % 2 == 1 else 0
					c = Color(0.82, 0.8, 0.76) * (0.9 + rng.randf_range(-0.05, 0.05))
					if y % 16 == 0 or (x + off) % 16 == 0:
						c = Color(0.5, 0.48, 0.45)
				"hull":  # dark boards with a pale rail
					c = Color(0.35, 0.2, 0.12) * (0.9 + rng.randf_range(-0.05, 0.05))
					if y % 10 == 0:
						c = Color(0.18, 0.1, 0.06)
					if y < 5:
						c = Color(0.9, 0.8, 0.5)
			img.set_pixel(x, y, c)
	var t := ImageTexture.create_from_image(img)
	_tex_cache[kind] = t
	return t


static func _mat(kind: String, uv_scale: Vector3 = Vector3(1, 1, 1)) -> StandardMaterial3D:
	var m := StandardMaterial3D.new()
	m.albedo_texture = _tex(kind)
	m.uv1_scale = uv_scale
	m.texture_filter = BaseMaterial3D.TEXTURE_FILTER_NEAREST_WITH_MIPMAPS
	m.roughness = 0.9
	return m


static func _box(parent: Node3D, size: Vector3, pos: Vector3, kind: String, uv: Vector3 = Vector3(1, 1, 1)) -> MeshInstance3D:
	var mi := MeshInstance3D.new()
	var b := BoxMesh.new()
	b.size = size
	mi.mesh = b
	mi.material_override = _mat(kind, uv)
	mi.position = pos
	parent.add_child(mi)
	return mi


static func _post(parent: Node3D, pos: Vector3, h: float, r: float = 0.18) -> void:
	var mi := MeshInstance3D.new()
	var c := CylinderMesh.new()
	c.top_radius = r
	c.bottom_radius = r
	c.height = h
	mi.mesh = c
	mi.material_override = _mat("planks", Vector3(1, 2, 1))
	mi.position = pos + Vector3(0, h * 0.5, 0)
	parent.add_child(mi)


static func make(kind: String) -> Node3D:
	var n: Node3D
	match kind:
		"dock": n = _dock()
		"post": n = _trade_post()
		"beacon": n = _beacon()
		"gate": n = _gate()
		"lair": n = _lair()
		_: return Node3D.new()
	n.tree_entered.connect(func() -> void: _animate(n, kind), CONNECT_ONE_SHOT)
	return n


## Looping idle motion, started when the landmark enters the tree: flames flicker, flags flutter, sails sway,
## the lantern breathes, lair rings pulse.
static func _animate(root: Node3D, kind: String) -> void:
	match kind:
		"beacon":
			var flame := root.get_node_or_null("flame") as Node3D
			if flame != null:
				_loop(root, flame, "rotation:y", 0.0, TAU, 2.2, false)
				_loop(root, flame, "position:y", 3.5, 3.72, 0.37)
		"post":
			var flag := root.get_node_or_null("flag") as Node3D
			if flag != null:
				_loop(root, flag, "rotation:y", -0.35, 0.35, 0.9)
		"dock":
			var sail := root.get_node_or_null("sail") as Node3D
			if sail != null:
				_loop(root, sail, "rotation:y", -0.1, 0.1, 2.6)
			var lamp := root.get_node_or_null("lamp") as OmniLight3D
			if lamp != null:
				_loop(root, lamp, "light_energy", 0.6, 1.0, 0.8)
		"gate":
			for i in 2:
				var fire := root.get_node_or_null("fire%d" % i) as Node3D
				if fire != null:
					_loop(root, fire, "scale:y", 0.85, 1.25, 0.35 + 0.11 * i)
				var glow := root.get_node_or_null("glow%d" % i) as OmniLight3D
				if glow != null:
					_loop(root, glow, "light_energy", 0.5, 1.0, 0.5 + 0.13 * i)
		"lair":
			for i in 2:
				var ring := root.get_node_or_null("ring%d" % i) as MeshInstance3D
				if ring != null:
					_loop(root, ring, "material_override:albedo_color:a", 1.0, 0.35, 0.9 + 0.7 * i)


static func _loop(owner_node: Node, target: Object, prop: String, a: Variant, b: Variant, period: float, pingpong := true) -> void:
	var tw := owner_node.create_tween().set_loops()
	tw.set_trans(Tween.TRANS_SINE)
	tw.tween_property(target, prop, b, period * 0.5 if pingpong else period).from(a)
	if pingpong:
		tw.tween_property(target, prop, a, period * 0.5)


## A beast's ground: a red disc out to where it gives up the chase (28 m), a bright ring at the
## distance where it notices you (12 m). You only fight it inside the disc.
static func _lair() -> Node3D:
	var root := Node3D.new()
	var disc := MeshInstance3D.new()
	var cm := CylinderMesh.new()
	cm.top_radius = 28.0
	cm.bottom_radius = 28.0
	cm.height = 0.05
	cm.radial_segments = 48
	disc.mesh = cm
	disc.material_override = _flat(Color(1.0, 0.2, 0.15, 0.28))
	disc.position.y = 1.0
	root.add_child(disc)
	var ri := 0
	for r in [28.0, 12.0]:
		var ring := MeshInstance3D.new()
		ring.name = "ring%d" % ri
		ri += 1
		var tm := TorusMesh.new()
		tm.outer_radius = r
		tm.inner_radius = r - (0.7 if r > 20.0 else 0.5)
		tm.rings = 48
		tm.ring_segments = 4
		ring.mesh = tm
		ring.scale = Vector3(1, 0.05, 1)
		ring.material_override = _flat(Color(1.0, 0.25, 0.15, 1.0 if r < 20.0 else 0.9))
		ring.position.y = 1.2
		root.add_child(ring)
	return root


static func _flat(c: Color) -> StandardMaterial3D:
	var m := StandardMaterial3D.new()
	m.albedo_color = c
	m.shading_mode = BaseMaterial3D.SHADING_MODE_UNSHADED
	m.transparency = BaseMaterial3D.TRANSPARENCY_ALPHA
	m.cull_mode = BaseMaterial3D.CULL_DISABLED
	return m


## A wooden pier with a moored boat, a sail and crates: where goods leave the map.
static func _dock() -> Node3D:
	var root := Node3D.new()
	root.name = "dock"
	_box(root, Vector3(9, 0.35, 4), Vector3(0, 0.6, 0), "planks", Vector3(4, 2, 1))
	for x in [-4.0, 0.0, 4.0]:
		for z in [-1.7, 1.7]:
			_post(root, Vector3(x, 0, z), 1.0)
	var hull := _box(root, Vector3(6, 0.9, 2.2), Vector3(0, 0.45, 4.2), "hull", Vector3(3, 1, 1))
	hull.rotation.y = 0.05
	_post(root, Vector3(0, 0.8, 4.2), 5.0, 0.15)
	var sail := _box(root, Vector3(0.1, 3.2, 3.0), Vector3(0.1, 3.4, 4.2), "sail")
	sail.rotation.y = 0.0
	sail.name = "sail"
	for p in [Vector3(-3, 0.9, 0.3), Vector3(-2.2, 0.9, -0.5), Vector3(-2.6, 1.6, 0.0)]:
		_box(root, Vector3(0.8, 0.8, 0.8), p, "crate")
	_box(root, Vector3(0.9, 3.4, 0.9), Vector3(4.3, 1.7, -1.8), "stone", Vector3(1, 3, 1))  # a lantern pillar
	var lamp := OmniLight3D.new()
	lamp.name = "lamp"
	lamp.position = Vector3(4.3, 3.8, -1.8)
	lamp.light_color = Color(1.0, 0.8, 0.5)
	lamp.omni_range = 9.0
	lamp.light_energy = 0.8
	root.add_child(lamp)
	return root


## A trade post: a striped-awning stall. Its crates show how many goods it holds (set_post_stock).
static func _trade_post() -> Node3D:
	var root := Node3D.new()
	root.name = "trade_post"
	for x in [-1.6, 1.6]:
		for z in [-1.1, 1.1]:
			_post(root, Vector3(x, 0, z), 2.4)
	var awning := _box(root, Vector3(4.0, 0.12, 3.0), Vector3(0, 2.5, 0), "awning", Vector3(1, 1, 1))
	awning.rotation.x = 0.18
	_box(root, Vector3(3.0, 0.9, 1.0), Vector3(0, 0.45, -0.3), "planks", Vector3(2, 1, 1))  # the counter
	_box(root, Vector3(0.12, 2.6, 0.12), Vector3(-2.0, 1.3, 1.3), "planks")  # a flag pole
	var flag := _box(root, Vector3(0.05, 0.6, 1.0), Vector3(-2.0, 2.4, 1.8), "awning")
	flag.name = "flag"
	var crates := Node3D.new()
	crates.name = "crates"
	root.add_child(crates)
	var spots := [Vector3(2.4, 0.35, 0.4), Vector3(2.4, 0.35, -0.5), Vector3(2.4, 1.05, 0.0), Vector3(-2.4, 0.35, -0.2)]
	for p in spots:
		_box(crates, Vector3(0.7, 0.7, 0.7), p, "crate")
	return root


## A Labyrinth gate seen from the strategy camera: two tall stone pillars, a bronze lintel, a dark doorway and a red ring on the ground.
static func _gate() -> Node3D:
	var root := Node3D.new()
	root.name = "labyrinth_gate"
	for dx in [-3.0, 3.0]:
		_box(root, Vector3(1.4, 8.0, 1.4), Vector3(dx, 4.0, 0), "stone", Vector3(1, 4, 1))
	_box(root, Vector3(8.0, 1.2, 1.8), Vector3(0, 8.6, 0), "planks")
	var door := MeshInstance3D.new()
	var dm := BoxMesh.new()
	dm.size = Vector3(4.6, 7.4, 0.4)
	door.mesh = dm
	var mat := StandardMaterial3D.new()
	mat.albedo_color = Color(0.05, 0.02, 0.02)
	door.material_override = mat
	door.position = Vector3(0, 3.7, 0)
	root.add_child(door)
	var ring := MeshInstance3D.new()
	var tm := TorusMesh.new()
	tm.inner_radius = 5.2
	tm.outer_radius = 5.7
	ring.mesh = tm
	var rm := StandardMaterial3D.new()
	rm.albedo_color = Color(0.9, 0.2, 0.15)
	rm.emission_enabled = true
	rm.emission = Color(0.9, 0.2, 0.15)
	ring.material_override = rm
	ring.position.y = 0.15
	ring.cast_shadow = GeometryInstance3D.SHADOW_CASTING_SETTING_OFF
	root.add_child(ring)
	var tag := Label3D.new()
	tag.name = "Tag"
	tag.text = "LABYRINTH GATE"
	tag.font_size = 56
	tag.pixel_size = 0.04
	tag.billboard = BaseMaterial3D.BILLBOARD_ENABLED
	tag.no_depth_test = true
	tag.position = Vector3(0, 11.5, 0)
	tag.modulate = Color(1.0, 0.6, 0.5)
	tag.outline_size = 14
	tag.set_meta("full", tag.text)
	tag.add_to_group("map_tags")  # the strategy view shrinks these from high up
	root.add_child(tag)
	_gate_surroundings(root)
	return root


## Ground dressing so a gate reads as a place: a worn flagstone plaza, a ring of standing stones, two lit braziers
## by the pillars and a paved approach on each side of the door.
static func _gate_surroundings(root: Node3D) -> void:
	var plaza := MeshInstance3D.new()
	var cm := CylinderMesh.new()
	cm.top_radius = 13.0
	cm.bottom_radius = 13.5
	cm.height = 0.25
	cm.radial_segments = 24
	plaza.mesh = cm
	var pm := _mat("stone", Vector3(6, 1, 6))
	pm.albedo_color = Color(0.62, 0.6, 0.57)
	plaza.material_override = pm
	plaza.position.y = 0.05
	plaza.name = "plaza"
	root.add_child(plaza)
	for i in 10:
		var a := float(i) / 10.0 * TAU + 0.3
		var h := 1.6 + 1.2 * fmod(absf(sin(float(i) * 12.9898)) * 43758.5, 1.0)
		var at := Vector3(cos(a) * 11.5, h * 0.5, sin(a) * 11.5)
		if absf(sin(a)) < 0.18:
			continue  # keep the doorway's approach open
		_box(root, Vector3(1.1, h, 1.1), at, "stone", Vector3(1, 2, 1)).rotation.y = a
	for dx in [-6.5, 6.5]:
		_box(root, Vector3(1.3, 1.1, 1.3), Vector3(dx, 0.55, 2.0), "stone")
		_box(root, Vector3(1.0, 0.3, 1.0), Vector3(dx, 1.25, 2.0), "planks")
		var fire := MeshInstance3D.new()
		var sm := SphereMesh.new()
		sm.radius = 0.55
		sm.height = 1.5
		fire.mesh = sm
		var fm := StandardMaterial3D.new()
		fm.albedo_color = Color(1.0, 0.6, 0.15)
		fm.emission_enabled = true
		fm.emission = Color(1.0, 0.45, 0.1)
		fm.emission_energy_multiplier = 2.0
		fire.material_override = fm
		fire.position = Vector3(dx, 2.0, 2.0)
		fire.name = "fire%d" % (0 if dx < 0 else 1)
		fire.cast_shadow = GeometryInstance3D.SHADOW_CASTING_SETTING_OFF
		root.add_child(fire)
		var lamp := OmniLight3D.new()
		lamp.name = "glow%d" % (0 if dx < 0 else 1)
		lamp.light_color = Color(1.0, 0.55, 0.25)
		lamp.light_energy = 0.8
		lamp.omni_range = 14.0
		lamp.position = Vector3(dx, 3.0, 2.0)
		root.add_child(lamp)


## A watch-fire: a stone plinth, a bronze brazier and a flame that shows when it is lit (set_beacon). A ring on the ground marks the radius.
static func _beacon() -> Node3D:
	var root := Node3D.new()
	root.name = "beacon"
	_box(root, Vector3(2.2, 0.6, 2.2), Vector3(0, 0.3, 0), "stone")
	_box(root, Vector3(0.9, 1.6, 0.9), Vector3(0, 1.4, 0), "stone")
	_box(root, Vector3(1.6, 0.35, 1.6), Vector3(0, 2.3, 0), "planks")
	var flame := MeshInstance3D.new()
	flame.name = "flame"
	var cone := CylinderMesh.new()
	cone.top_radius = 0.05
	cone.bottom_radius = 0.7
	cone.height = 2.2
	flame.mesh = cone
	var fm := StandardMaterial3D.new()
	fm.albedo_color = Color(1.0, 0.6, 0.15)
	fm.emission_enabled = true
	fm.emission = Color(1.0, 0.5, 0.1)
	fm.emission_energy_multiplier = 2.5
	flame.material_override = fm
	flame.position = Vector3(0, 3.6, 0)
	root.add_child(flame)
	var ring := MeshInstance3D.new()
	ring.name = "ring"
	var tm := TorusMesh.new()
	tm.inner_radius = 7.6
	tm.outer_radius = 8.0
	ring.mesh = tm
	var rm := StandardMaterial3D.new()
	rm.albedo_color = Color(0.6, 0.6, 0.65)
	rm.emission_enabled = true
	rm.emission = Color(0.6, 0.6, 0.65)
	ring.material_override = rm
	ring.position.y = 0.12
	ring.cast_shadow = GeometryInstance3D.SHADOW_CASTING_SETTING_OFF
	root.add_child(ring)
	set_beacon(root, false, 0)
	return root


## Lit: tall orange flame and a gold ring. Being lit up (percent 1..99): a small flame. Dark: no flame.
static func set_beacon(node: Node3D, lit: bool, percent: int) -> void:
	var flame := node.get_node_or_null("flame") as MeshInstance3D
	var ring := node.get_node_or_null("ring") as MeshInstance3D
	if flame == null:
		return
	flame.visible = lit or percent > 0
	flame.scale = Vector3.ONE * (1.0 if lit else 0.3 + 0.5 * float(percent) / 100.0)
	var col := Color(1.0, 0.8, 0.2) if lit else (Color(0.9, 0.9, 0.5) if percent > 0 else Color(0.6, 0.6, 0.65))
	var rm := ring.material_override as StandardMaterial3D
	rm.albedo_color = col
	rm.emission = col


## Show one crate per two goods in stock (0 to 4 crates) and tint the flag when the post is empty.
static func set_post_stock(node: Node3D, stock: int) -> void:
	var crates := node.get_node_or_null("crates")
	if crates == null:
		return
	var shown := clampi(int(ceil(float(stock) / 2.0)), 0, crates.get_child_count())
	for i in crates.get_child_count():
		(crates.get_child(i) as Node3D).visible = i < shown
