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
				if entity == "bronze_mine":
					_silver_ore(node)
	if node == null:
		missing.append(entity)
	_templates[entity] = node
	return node


## The mines yield silver (the model's file still says bronze): turn its orange ore pale, leave the grey rock alone.
static func _silver_ore(node: Node) -> void:
	for m in node.find_children("*", "MeshInstance3D", true, false):
		var mesh := (m as MeshInstance3D).mesh
		if mesh == null:
			continue
		for i in mesh.get_surface_count():
			var mat := mesh.surface_get_material(i)
			if mat is StandardMaterial3D:
				var sm := mat as StandardMaterial3D
				var c := sm.albedo_color
				if c.r > c.b * 1.5 and c.r > c.g * 1.15:
					sm.albedo_color = Color(0.86, 0.9, 0.97)
					sm.metallic = 0.45
					sm.roughness = 0.35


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


# ---- which model stands for what ------------------------------------------------
# Shared by the strategy and first-person views, so a thing looks the same from every seat.

const ATHENS_PLAYER := 4  # its player index: the order of add_player in GameServer::reset_match
const ATHENS_COLOR := Color(0.3, 0.55, 0.95)

const THEBAN_UNITS := {1: "theban_runner", 2: "theban_shieldwall", 3: "theban_brute_heavy", 4: "theban_sower", 5: "theban_bone_slinger", 6: "theban_war_drum_carrier", 7: "theban_trader", 8: "bronze_automaton_guard",  # (7 is code-built, 8 the Exchange's hired guard)
	 9: "theban_shieldwall"}
const ATHENIAN_UNITS := {3: "athenian_strategos_hero", 4: "athenian_farmer_with_scythe", 5: "athenian_archer", 7: "athenian_porter", 9: "athenian_hoplite"}

static func unit_entity(kind: int, owner: int) -> String:
	if owner == ATHENS_PLAYER and ATHENIAN_UNITS.has(kind):
		return ATHENIAN_UNITS[kind]
	return THEBAN_UNITS.get(kind, "theban_runner")

## [model, scale] for a building kind (gorgo::game::BuildingKind); the scale fits it to the ground it takes in the game.
static func building_model(kind: int, owner: int) -> Array:
	match kind:
		1: return ["lambda_standard", 1.0]
		3: return ["watch_tower", 1.0]
		4: return ["sawmill", 1.0]
		5: return ["theban_bone_forge", 0.7]
		6: return ["theban_serpent_pit_barracks", 0.5]
		7: return ["wheat_field_patch", 1.0]
		8: return ["athenian_workshop_forge", 0.65]
		9: return ["tannery", 1.0]
	return ["agora_market", 0.75] if owner == ATHENS_PLAYER else ["tooth_field", 1.0]

## Buildings that no asset exists for: a sawmill (stacked logs and a saw) and a tannery (a shed and stretched hides).
static func built(entity: String) -> Node3D:
	var root := Node3D.new()
	if entity == "theban_trader":  # a Sower between the shafts of a hand cart, so it cannot be taken for a Worker
		var puller := instance("theban_sower")
		var cart := instance("wooden_cart")
		if puller:
			root.add_child(puller)
		if cart:
			cart.scale = Vector3.ONE * 0.55
			cart.position = Vector3(0, 0, 1.1)  # units face -z: the cart trails behind
			root.add_child(cart)
		return root
	if entity == "theban_brute_heavy":  # the horned champion, with the bright back plate that says "hit me here" (x3 damage)
		var body := instance("theban_champion")
		if body:
			body.scale = Vector3(1.25, 1.15, 1.25)  # broad: it has to read as the big one
			root.add_child(body)
			var plate := MeshInstance3D.new()
			var slab := BoxMesh.new()
			slab.size = Vector3(0.9, 0.95, 0.14)
			plate.mesh = slab
			plate.material_override = _glow(Color(1.0, 0.65, 0.15))
			plate.position = Vector3(0, 1.95, 0.48)  # units face -z: this is the back
			root.add_child(plate)
		return root
	if entity == "gods_giant":  # the Gods' Giant: a dragon-tooth giant twice the usual size, in their angry red
		var giant := instance("theban_dragon_tooth_giant")
		if giant == null:
			root.free()
			return null
		giant.scale = Vector3.ONE * 2.2
		tint(giant, Color(0.75, 0.18, 0.12), 0.65)
		root.add_child(giant)
		return root
	if entity == "objective_relic":  # the relic on its pedestal, with the pale blue light its marker uses
		var plinth := instance("relic_pedestal")
		if plinth:
			plinth.scale *= 1.7
			root.add_child(plinth)
		var orb := MeshInstance3D.new()
		var ball := SphereMesh.new()
		ball.radius = 0.32
		ball.height = 0.64
		orb.mesh = ball
		orb.material_override = _glow(Color(0.4, 0.9, 1.0))
		orb.position = Vector3(0, 2.8, 0)  # floats just clear of the gold
		root.add_child(orb)
		return root
	if entity == "objective_stone":  # a riddle stone: a herm; the ring at its foot ("Glow") shows once it is lit
		var herm := instance("milestone_hermes_herm")
		if herm:
			herm.scale *= 1.4
			root.add_child(herm)
		var ring := MeshInstance3D.new()
		ring.name = "Glow"
		var torus := TorusMesh.new()
		torus.inner_radius = 0.9
		torus.outer_radius = 1.25
		ring.mesh = torus
		ring.material_override = _glow(Color(1.0, 0.9, 0.35))
		ring.position.y = 0.15
		ring.visible = false
		root.add_child(ring)
		return root
	if entity == "sawmill":
		for i in 5:
			var log := instance("tree_log")
			if log:
				log.position = Vector3(-0.9 + 0.9 * float(i % 3) + (0.45 if i > 2 else 0.0), 0.55 * float(i / 3), 0.9)
				log.rotation.y = PI / 2.0
				root.add_child(log)
		_box(root, Vector3(2.6, 0.9, 1.0), Vector3(0, 0.45, -1.0), Color(0.55, 0.36, 0.2))  # the sawing bench
		var blade := MeshInstance3D.new()
		var disc := CylinderMesh.new()
		disc.top_radius = 0.85
		disc.bottom_radius = 0.85
		disc.height = 0.08
		disc.radial_segments = 14
		blade.mesh = disc
		blade.rotation.x = PI / 2.0
		blade.position = Vector3(0.3, 1.15, -1.0)
		blade.material_override = _flat(Color(0.75, 0.78, 0.82))
		root.add_child(blade)
		return root
	if entity == "tannery":
		_box(root, Vector3(3.6, 1.5, 2.4), Vector3(0, 0.75, 0.8), Color(0.55, 0.4, 0.27))
		var roof := MeshInstance3D.new()
		var prism := PrismMesh.new()
		prism.size = Vector3(4.1, 1.2, 2.9)
		roof.mesh = prism
		roof.position = Vector3(0, 2.1, 0.8)
		roof.material_override = _flat(Color(0.36, 0.2, 0.14))
		root.add_child(roof)
		for i in 3:  # hides laced to frames
			var x := -1.5 + 1.5 * float(i)
			_box(root, Vector3(0.1, 1.8, 0.1), Vector3(x - 0.55, 0.9, -1.5), Color(0.3, 0.22, 0.14))
			_box(root, Vector3(0.1, 1.8, 0.1), Vector3(x + 0.55, 0.9, -1.5), Color(0.3, 0.22, 0.14))
			_box(root, Vector3(0.85, 1.2, 0.06), Vector3(x, 1.0, -1.5), Color(0.82, 0.66, 0.44))
		return root
	root.free()
	return null

## The watch towers are Thebes': the stock model wears Athenian blue. Only the blue paint turns purple; the
## stonework stays stone, so the door, slits and parapet read.
static func dress(node: Node3D, entity: String) -> void:
	if entity != "watch_tower":
		return
	for m in node.find_children("*", "MeshInstance3D", true, false):
		var mi := m as MeshInstance3D
		if mi.mesh == null:
			continue
		for s in mi.mesh.get_surface_count():
			var base := mi.get_active_material(s) as StandardMaterial3D
			if base != null and base.albedo_color.b > base.albedo_color.r + 0.1:
				var c := base.duplicate() as StandardMaterial3D
				c.albedo_color = Color(0.45, 0.2, 0.65)
				mi.set_surface_override_material(s, c)

static func _flat(c: Color) -> StandardMaterial3D:
	var mat := StandardMaterial3D.new()
	mat.albedo_color = c
	mat.roughness = 0.85
	return mat

static func _glow(c: Color) -> StandardMaterial3D:
	var mat := _flat(c)
	mat.emission_enabled = true
	mat.emission = c
	return mat

static func _box(parent: Node3D, size: Vector3, pos: Vector3, c: Color) -> void:
	var mi := MeshInstance3D.new()
	var mesh := BoxMesh.new()
	mesh.size = size
	mi.mesh = mesh
	mi.position = pos
	mi.material_override = _flat(c)
	parent.add_child(mi)
