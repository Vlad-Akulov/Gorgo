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
	match kind:
		"dock": return _dock()
		"post": return _trade_post()
	return Node3D.new()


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
	for p in [Vector3(-3, 0.9, 0.3), Vector3(-2.2, 0.9, -0.5), Vector3(-2.6, 1.6, 0.0)]:
		_box(root, Vector3(0.8, 0.8, 0.8), p, "crate")
	_box(root, Vector3(0.9, 3.4, 0.9), Vector3(4.3, 1.7, -1.8), "stone", Vector3(1, 3, 1))  # a lantern pillar
	var lamp := OmniLight3D.new()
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


## Show one crate per two goods in stock (0 to 4 crates) and tint the flag when the post is empty.
static func set_post_stock(node: Node3D, stock: int) -> void:
	var crates := node.get_node_or_null("crates")
	if crates == null:
		return
	var shown := clampi(int(ceil(float(stock) / 2.0)), 0, crates.get_child_count())
	for i in crates.get_child_count():
		(crates.get_child(i) as Node3D).visible = i < shown
