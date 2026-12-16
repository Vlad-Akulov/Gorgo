class_name Models
extends RefCounted
## Shared loader for assets/models/<entity>.glb (see assets/manifest.json).
##
## - `instance(entity)` a fresh Node3D, ground-centred, facing -Z, in metres.
## - `meshes(entity)` the meshes of a model with their local transforms, for MultiMesh use.
## - `play(node, "idle"|"move"|"attack"|"death")` plays an animation if the model has one.
## - `tint(node, color, amount)` mixes a team colour into every material (copies, never edits the shared one).
## Returns null when there is no model, so callers fall back to their own placeholder.

static var _manifest: Dictionary = {}
static var _templates: Dictionary = {}
static var _meshes: Dictionary = {}
static var _manifest_loaded := false
static var missing: Array[String] = []
## The glb files store colours as the sRGB-looking numbers their authors chose (0.9 for a pale
## colour), but glTF means those as linear values, which renders them washed out. Treat them
## as sRGB instead. Set to false if the asset pipeline starts writing true linear values.
const FACTORS_ARE_SRGB := true


static func _load_manifest() -> void:
	if _manifest_loaded:
		return
	_manifest_loaded = true
	var root := ProjectSettings.globalize_path("res://").path_join("..").simplify_path()
	var path := root.path_join("assets/manifest.json")
	if not FileAccess.file_exists(path):
		return
	var parsed: Variant = JSON.parse_string(FileAccess.get_file_as_string(path))
	if typeof(parsed) == TYPE_ARRAY:
		for e in parsed:
			if typeof(e) == TYPE_DICTIONARY and e.has("entity"):
				_manifest[str(e["entity"])] = e


static func root_dir() -> String:
	return ProjectSettings.globalize_path("res://").path_join("..").simplify_path()


static func has(entity: String) -> bool:
	_load_manifest()
	return _manifest.has(entity) and FileAccess.file_exists(_file_of(entity))


static func height_of(entity: String, default := 1.0) -> float:
	_load_manifest()
	return float(_manifest.get(entity, {}).get("height_m", default))


static func radius_of(entity: String, default := 0.5) -> float:
	_load_manifest()
	return float(_manifest.get(entity, {}).get("radius_m", default))


static func _file_of(entity: String) -> String:
	var rel := "assets/models/%s.glb" % entity
	if _manifest.has(entity):
		var f := str(_manifest[entity].get("file", ""))
		if f != "":
			rel = f if f.begins_with("assets/") else "assets/" + f
	return root_dir().path_join(rel)


static func _template(entity: String) -> Node3D:
	_load_manifest()
	if _templates.has(entity):
		return _templates[entity]
	var node: Node3D = null
	var path := _file_of(entity)
	if FileAccess.file_exists(path):
		var doc := GLTFDocument.new()
		var state := GLTFState.new()
		if doc.append_from_file(path, state) == OK:
			node = doc.generate_scene(state) as Node3D
			if node:
				_fit_to_manifest(node, entity)
				if FACTORS_ARE_SRGB:
					_fix_colours(node)
				DetailTex.apply(node, entity)
	if node == null:
		missing.append(entity)
	_templates[entity] = node
	return node


## The glb files are authored in metres. If one ever disagrees with the manifest by
## a lot, trust the manifest's height so gameplay sizes (radius, hit tests) stay right.
static func _fit_to_manifest(node: Node3D, entity: String) -> void:
	if not _manifest.has(entity):
		return
	var want := float(_manifest[entity].get("height_m", 0.0))
	var box := _aabb(node)
	if want > 0.0 and box.size.y > 0.01 and absf(box.size.y / want - 1.0) > 0.25:
		node.scale *= want / box.size.y


static func _fix_colours(node: Node) -> void:
	var done: Dictionary = {}
	for m in node.find_children("*", "MeshInstance3D", true, false):
		var mesh := (m as MeshInstance3D).mesh
		if mesh == null or done.has(mesh):
			continue
		done[mesh] = true
		for i in mesh.get_surface_count():
			var mat := mesh.surface_get_material(i)
			if mat is StandardMaterial3D:
				var sm := mat.duplicate() as StandardMaterial3D
				sm.albedo_color = sm.albedo_color.srgb_to_linear()
				mesh.surface_set_material(i, sm)


static func _aabb(node: Node3D) -> AABB:
	var box := AABB()
	var first := true
	for m in node.find_children("*", "MeshInstance3D", true, false):
		var mi := m as MeshInstance3D
		var b: AABB = (node.global_transform.affine_inverse() * mi.global_transform) * mi.get_aabb() if mi.is_inside_tree() else mi.transform * mi.get_aabb()
		box = b if first else box.merge(b)
		first = false
	return box


static func instance(entity: String) -> Node3D:
	var t := _template(entity)
	if t == null:
		return null
	var n := t.duplicate() as Node3D
	return n


## [{mesh: Mesh, xform: Transform3D}] for MultiMesh use.
static func meshes(entity: String) -> Array:
	if _meshes.has(entity):
		return _meshes[entity]
	var out: Array = []
	var t := _template(entity)
	if t != null:
		_collect(t, Transform3D(Basis.from_scale(t.scale), Vector3.ZERO), out)
	_meshes[entity] = out
	return out


static func _collect(n: Node, xf: Transform3D, out: Array) -> void:
	for c in n.get_children():
		if c is Node3D:
			var x: Transform3D = xf * (c as Node3D).transform
			if c is MeshInstance3D and (c as MeshInstance3D).mesh != null:
				out.append({"mesh": (c as MeshInstance3D).mesh, "xform": x})
			_collect(c, x, out)


static func play(node: Node, anim: String, loop := true) -> bool:
	for p in node.find_children("*", "AnimationPlayer", true, false):
		var ap := p as AnimationPlayer
		for name in ap.get_animation_list():
			if str(name).to_lower().ends_with(anim):
				var a := ap.get_animation(name)
				if a:
					a.loop_mode = Animation.LOOP_LINEAR if loop else Animation.LOOP_NONE
				if ap.current_animation != name:
					ap.play(name)
				return true
	return false


static func tint(node: Node, color: Color, amount := 0.35) -> void:
	for m in node.find_children("*", "MeshInstance3D", true, false):
		var mi := m as MeshInstance3D
		if mi.mesh == null:
			continue
		for s in mi.mesh.get_surface_count():
			var base := mi.get_active_material(s)
			if base is StandardMaterial3D:
				var c := (base as StandardMaterial3D).duplicate() as StandardMaterial3D
				c.albedo_color = c.albedo_color.lerp(color, amount)
				mi.set_surface_override_material(s, c)
