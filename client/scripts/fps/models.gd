class_name FpsModels
extends RefCounted
## Finds assets/models/<entity>.glb (see assets/manifest.json) and falls back to
## placeholder primitives when a model is missing, so the view always shows something.

static var _manifest: Dictionary = {}
static var _templates: Dictionary = {}
static var _loaded_manifest := false


static func _load_manifest() -> void:
	if _loaded_manifest:
		return
	_loaded_manifest = true
	var path := Net.repo_root().path_join("assets/manifest.json")
	if not FileAccess.file_exists(path):
		return
	var parsed: Variant = JSON.parse_string(FileAccess.get_file_as_string(path))
	if typeof(parsed) == TYPE_ARRAY:
		for e in parsed:
			if typeof(e) == TYPE_DICTIONARY and e.has("entity"):
				_manifest[str(e["entity"])] = e
	elif typeof(parsed) == TYPE_DICTIONARY:
		for k in parsed:
			_manifest[str(k)] = parsed[k]


## A new node for `entity` (e.g. "theban_runner"), ground-centred, facing -Z.
static func make(entity: String, fallback: Callable) -> Node3D:
	_load_manifest()
	if not _templates.has(entity):
		_templates[entity] = _load_glb(entity)
	var tmpl: Variant = _templates[entity]
	if tmpl != null:
		return (tmpl as Node3D).duplicate()
	return fallback.call()


static func _load_glb(entity: String) -> Node3D:
	var rel := "assets/models/%s.glb" % entity
	if _manifest.has(entity) and typeof(_manifest[entity]) == TYPE_DICTIONARY and _manifest[entity].has("file"):
		rel = str(_manifest[entity]["file"])
	var path := Net.repo_root().path_join(rel)
	if not FileAccess.file_exists(path):
		return null
	var doc := GLTFDocument.new()
	var state := GLTFState.new()
	if doc.append_from_file(path, state) != OK:
		push_warning("could not read %s" % path)
		return null
	var node := doc.generate_scene(state)
	return node as Node3D


# ---- placeholders ------------------------------------------------------------

static func mat(color: Color, emissive: float = 0.0) -> StandardMaterial3D:
	var m := StandardMaterial3D.new()
	m.albedo_color = color
	m.roughness = 0.85
	if emissive > 0.0:
		m.emission_enabled = true
		m.emission = color
		m.emission_energy_multiplier = emissive
	return m


static func part(mesh: Mesh, color: Color, pos: Vector3, emissive: float = 0.0) -> MeshInstance3D:
	var mi := MeshInstance3D.new()
	mi.mesh = mesh
	mi.material_override = mat(color, emissive)
	mi.position = pos
	return mi


static func capsule(r: float, h: float) -> CapsuleMesh:
	var c := CapsuleMesh.new()
	c.radius = r
	c.height = h
	return c


static func unit_placeholder(kind: int) -> Node3D:
	var root := Node3D.new()
	match kind:
		1:  # runner: lean and quick
			root.add_child(part(capsule(0.35, 1.6), Color(0.72, 0.28, 0.18), Vector3(0, 0.8, 0)))
			root.add_child(part(SphereMesh.new(), Color(0.85, 0.6, 0.4), Vector3(0, 1.75, 0)))
			(root.get_child(1) as MeshInstance3D).scale = Vector3.ONE * 0.4
		2:  # shieldwall: a wall with a round bronze shield facing forward (-Z)
			root.add_child(part(capsule(0.45, 1.8), Color(0.55, 0.3, 0.2), Vector3(0, 0.9, 0)))
			var shield := CylinderMesh.new()
			shield.top_radius = 0.7
			shield.bottom_radius = 0.7
			shield.height = 0.08
			var s := part(shield, Color(0.75, 0.55, 0.2), Vector3(0, 1.0, -0.55))
			s.rotation.x = PI / 2.0
			root.add_child(s)
		_:  # brute: broad and tall
			root.add_child(part(capsule(0.8, 2.8), Color(0.4, 0.15, 0.12), Vector3(0, 1.4, 0)))
			var club := BoxMesh.new()
			club.size = Vector3(0.3, 0.3, 1.8)
			root.add_child(part(club, Color(0.3, 0.25, 0.2), Vector3(0.9, 1.4, -0.6)))
	return root


static func hero_placeholder() -> Node3D:
	var root := Node3D.new()
	root.add_child(part(capsule(0.4, 1.8), Color(0.75, 0.1, 0.1), Vector3(0, 0.9, 0)))
	var h := part(SphereMesh.new(), Color(0.8, 0.65, 0.2), Vector3(0, 1.95, 0))
	h.scale = Vector3.ONE * 0.45
	root.add_child(h)
	return root


static func standard_placeholder() -> Node3D:
	var root := Node3D.new()
	var pole := CylinderMesh.new()
	pole.top_radius = 0.06
	pole.bottom_radius = 0.08
	pole.height = 5.0
	root.add_child(part(pole, Color(0.45, 0.35, 0.25), Vector3(0, 2.5, 0)))
	var cloth := BoxMesh.new()
	cloth.size = Vector3(1.6, 1.4, 0.04)
	root.add_child(part(cloth, Color(0.75, 0.08, 0.08), Vector3(0.85, 4.1, 0), 0.4))
	var base := CylinderMesh.new()
	base.top_radius = 0.5
	base.bottom_radius = 0.9
	base.height = 0.6
	root.add_child(part(base, Color(0.4, 0.38, 0.35), Vector3(0, 0.3, 0)))
	return root


static func tooth_field_placeholder() -> Node3D:
	var root := Node3D.new()
	var rng := RandomNumberGenerator.new()
	rng.seed = 7
	for i in 18:
		var cone := CylinderMesh.new()
		cone.top_radius = 0.0
		cone.bottom_radius = rng.randf_range(0.18, 0.3)
		cone.height = rng.randf_range(1.0, 2.2)
		var a := rng.randf() * TAU
		var d := sqrt(rng.randf()) * 2.2
		var m := part(cone, Color(0.85, 0.82, 0.7), Vector3(cos(a) * d, cone.height * 0.5, sin(a) * d))
		m.rotation = Vector3(rng.randf_range(-0.2, 0.2), 0, rng.randf_range(-0.2, 0.2))
		root.add_child(m)
	var mound := CylinderMesh.new()
	mound.top_radius = 2.0
	mound.bottom_radius = 2.8
	mound.height = 0.4
	root.add_child(part(mound, Color(0.3, 0.22, 0.14), Vector3(0, 0.2, 0)))
	return root


static func mine_placeholder() -> Node3D:
	var root := Node3D.new()
	var rng := RandomNumberGenerator.new()
	rng.seed = 3
	for i in 6:
		var b := BoxMesh.new()
		b.size = Vector3(rng.randf_range(0.8, 1.6), rng.randf_range(0.8, 1.8), rng.randf_range(0.8, 1.6))
		var m := part(b, Color(0.55, 0.38, 0.2), Vector3(rng.randf_range(-1.5, 1.5), b.size.y * 0.5, rng.randf_range(-1.5, 1.5)))
		m.rotation.y = rng.randf() * TAU
		root.add_child(m)
	var ore := SphereMesh.new()
	ore.radius = 0.4
	ore.height = 0.8
	root.add_child(part(ore, Color(0.9, 0.55, 0.15), Vector3(0, 1.6, 0), 0.6))
	return root
