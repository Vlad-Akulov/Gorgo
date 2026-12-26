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
const SoldierRig := preload("res://scripts/soldier_rig.gd")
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
				elif entity == "athenian_house":
					_house_openings(node)
				elif entity == "theban_bone_ballista":
					node.scale *= 0.65  # two metres across, as wide as it can be hit (gorgo::game kStats)
				elif entity == "wolf_pack_wolf":
					node.scale *= 1.5  # beside the other beasts it was a lap dog, and hard to pick out from above
	if node == null:
		missing.append(entity)
	_templates[entity] = node
	return node


## The house model is a bare box under a roof: give it the door and shuttered windows every other building has.
static func _house_openings(node: Node3D) -> void:
	var wood := _flat(Color(0.45, 0.27, 0.15))
	var trim := _flat(Color(0.72, 0.38, 0.22))  # the roof's terracotta
	var add := func(size: Vector3, pos: Vector3, mat: StandardMaterial3D, side: int) -> void:
		var mesh := BoxMesh.new()
		mesh.size = size
		mesh.material = mat  # on the mesh, not the node: the scenery draws these as MultiMeshes
		var mi := MeshInstance3D.new()
		mi.mesh = mesh
		var turn := Basis(Vector3.UP, side * PI * 0.5)
		mi.transform = Transform3D(turn, turn * pos)
		node.add_child(mi)
	for side in 4:  # 0 = the front (-z); the walls are 4 x 4 m and 2.4 m high
		if side == 0:
			add.call(Vector3(0.9, 1.6, 0.1), Vector3(0, 0.8, -2.0), wood, side)
			add.call(Vector3(1.2, 0.16, 0.14), Vector3(0, 1.68, -2.0), trim, side)
		for x: float in ([-1.3, 1.3] if side % 2 == 0 else [0.0]):
			add.call(Vector3(0.6, 0.65, 0.1), Vector3(x, 1.4, -2.0), wood, side)
			add.call(Vector3(0.8, 0.12, 0.16), Vector3(x, 1.02, -2.0), trim, side)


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
	if SoldierRig.available(entity):  # sculpted and jointed (soldier_rig.gd)
		var soldier: Node3D = SoldierRig.make(entity)
		if soldier != null:
			return soldier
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

# Full health by unit kind, 1..11: the server's kStats (sim.cpp), which the health bars are measured against. A game test
# reads this line and fails if the two differ.
const UNIT_HP := [40, 60, 400, 40, 30, 80, 60, 240, 160, 200, 110]
const ATHENS_PLAYER := 4  # its player index: the order of add_player in GameServer::reset_match
const ATHENS_COLOR := Color(0.3, 0.55, 0.95)
const MERCHANT_PLAYER := 3
const MERCHANT_COLOR := Color(0.5, 0.72, 0.28)  # the counter's green: caravans and guards are not Theban

const THEBAN_UNITS := {1: "theban_runner", 2: "theban_shieldwall", 3: "theban_brute_heavy", 4: "theban_sower", 5: "theban_bone_slinger", 6: "theban_war_drum_carrier", 7: "theban_trader", 8: "argonaut_hoplite",  # (7 is code-built; 8 and 11 are the Merchants' mercenary and cutthroat)
	 11: "spartan_krypteia_scout",
	 9: "theban_shieldwall", 10: "theban_bone_ballista"}
const ATHENIAN_UNITS := {3: "athenian_strategos_hero", 4: "athenian_farmer_with_scythe", 5: "athenian_archer", 7: "athenian_porter", 9: "athenian_hoplite"}

static func unit_entity(kind: int, owner: int) -> String:
	if kind == 7 and owner == MERCHANT_PLAYER:
		return "corinth_chariot"
	if owner == ATHENS_PLAYER and ATHENIAN_UNITS.has(kind):
		return ATHENIAN_UNITS[kind]
	return THEBAN_UNITS.get(kind, "theban_runner")

## The Spartan's Standard that is not planted (objective kind 33): waiting upright at the dock, lying where he fell,
## or borne on his back. `state` as sim.h Banner: 2 waiting, 3 carried, 4 fallen.
static func banner(pole: Node3D) -> Node3D:
	var root := Node3D.new()
	pole.name = "Pole"
	root.add_child(pole)
	return root


static func set_banner(root: Node3D, state: int) -> void:
	var pole := root.get_node_or_null("Pole") as Node3D
	if pole == null:
		return
	root.visible = state >= 2
	pole.rotation = Vector3(0, 0, PI * 0.47) if state == 4 else Vector3.ZERO
	pole.position = Vector3(0, 0.25, 0) if state == 4 else (Vector3(0, 0.6, 0) if state == 3 else Vector3.ZERO)
	pole.scale = Vector3.ONE * (0.7 if state == 3 else 1.0)


## [model, scale] for a building kind (gorgo::game::BuildingKind); the scale fits it to the ground it takes in the game.
static func building_model(kind: int, owner: int) -> Array:
	match kind:
		1: return ["lambda_standard", 1.0]
		3: return ["athenian_wall_corner_tower", 0.62] if owner == ATHENS_PLAYER else ["watch_tower", 1.0]
		4: return ["sawmill", 1.35]  # as big as the workshops beside it, not a shed a Brute looks over
		5: return ["theban_bone_forge", 0.7]
		6: return ["theban_serpent_pit_barracks", 0.5]
		7: return ["wheat_field_patch", 1.0]
		8: return ["athenian_workshop_forge", 0.65]
		9: return ["tannery", 1.35]
		10: return ["athenian_pottery_kiln", 0.65]  # the Craftsman's furnace
		11: return ["theban_cracked_forge", 1.0]
		12: return ["athenian_library", 1.0] if owner == ATHENS_PLAYER else ["theban_library", 1.0]
	return ["agora_market", 0.75] if owner == ATHENS_PLAYER else ["tooth_field", 1.0]

const FLAG_LOADED := 0x40  # gorgo::game::kFlagLoaded: a Trader with goods on it
const ORDER_ORE := 0x10  # gorgo::game::kOrderOre, over a unit's order: it carries raw adamantium
const ORDER_BAR := 0x20   # ... a finished bar
const ORDER_FIRE := 0x40  # ... the sacred fire

## Which of the loads worth hunting a unit's order byte says it carries, for set_load ("" for none).
static func precious(order: int) -> String:
	if order & ORDER_FIRE:
		return "fire"
	if order & ORDER_BAR:
		return "bar"
	return "ore" if order & ORDER_ORE else ""

## A heap of sacks and a crate on a loaded Trader, so that either side can pick out the cart worth raiding or guarding.
static func set_load(node: Node3D, entity: String, loaded: bool, precious := "") -> void:
	_set_precious(node, entity, precious)
	loaded = loaded and precious == ""  # what glows takes the sacks' place
	var heap: Node3D = node.get_node_or_null("Load")
	if heap == null:
		if not loaded:
			return
		heap = Node3D.new()
		heap.name = "Load"
		# The Theban's rides in the cart behind (+z); a porter's on their back.
		heap.position = Vector3(0, 0.95, 1.15) if entity == "theban_trader" else (Vector3(0, 0.9, 1.0) if entity == "corinth_chariot" else Vector3(0, 1.45, 0.45))
		if entity != "theban_trader":
			heap.scale = Vector3.ONE * 0.75
		var sack := SphereMesh.new()
		sack.radius = 0.36
		sack.height = 0.6
		sack.radial_segments = 8
		sack.rings = 4
		for at in [Vector3(-0.3, 0, -0.15), Vector3(0.3, 0, -0.05), Vector3(0, 0.35, -0.1)]:
			var m := MeshInstance3D.new()
			m.mesh = sack
			m.material_override = _matte(Color(0.93, 0.78, 0.45))
			m.position = at
			heap.add_child(m)
		var crate := MeshInstance3D.new()
		var box := BoxMesh.new()
		box.size = Vector3(0.55, 0.45, 0.45)
		crate.mesh = box
		crate.material_override = _matte(Color(0.5, 0.3, 0.14))
		crate.position = Vector3(0, 0.05, 0.4)
		heap.add_child(crate)
		node.add_child(heap)
	heap.visible = loaded

## A raw ore waiting on a mine: the same glowing rock its carrier will wear, held over the mine where it shows at once.
static func set_ore_mark(node: Node3D, on: bool) -> void:
	var mark: Node3D = node.get_node_or_null("OreMark")
	if mark == null:
		if not on:
			return
		mark = Node3D.new()
		mark.name = "OreMark"
		mark.position = Vector3(0, 1.4, -0.81)  # (over the mine's mouth: _set_precious sets it back and up, as on a porter)
		mark.scale = Vector3.ONE * 1.8
		node.add_child(mark)
	_set_precious(mark, "", "ore" if on else "")

## The loads worth hunting, told apart at a glance and lit so that they show from far off: "ore" (raw adamantium, dark
## rock with blue veins), "bar" (refined, pale ingots) and "fire" (a brazier of sacred fire). "" takes it away.
static func _set_precious(node: Node3D, entity: String, kind: String) -> void:
	var old: Node3D = node.get_node_or_null("Precious")
	if old != null:
		if str(old.get_meta("kind")) == kind:
			return
		node.remove_child(old)
		old.queue_free()
	if kind == "":
		return
	var root := Node3D.new()
	root.name = "Precious"
	root.set_meta("kind", kind)
	root.position = Vector3(0, 1.1, 1.15) if entity == "theban_trader" else (Vector3(0, 1.0, 1.05) if entity == "corinth_chariot" else Vector3(0, 1.75, 0.45))
	var add := func(mesh: Mesh, mat: Material, at: Vector3, turn := Vector3.ZERO) -> void:
		var m := MeshInstance3D.new()
		m.mesh = mesh
		m.material_override = mat
		m.position = at
		m.rotation = turn
		m.cast_shadow = GeometryInstance3D.SHADOW_CASTING_SETTING_OFF
		root.add_child(m)
	var light := Color(0.1, 0.35, 1.0)
	match kind:
		"ore":
			var rock := SphereMesh.new()
			rock.radius = 0.42
			rock.height = 0.7
			rock.radial_segments = 6
			rock.rings = 3
			var stone := _lit(Color(0.16, 0.2, 0.3), Color(0.1, 0.25, 0.7), 0.6)
			add.call(rock, stone, Vector3(0, 0.1, 0), Vector3(0.4, 0.3, 0.2))
			var vein := PrismMesh.new()
			vein.size = Vector3(0.2, 0.55, 0.2)
			var blue := _lit(light, light, 3.0)
			for i in 5:
				var turn := TAU * i / 5.0
				add.call(vein, blue, Vector3(cos(turn) * 0.34, 0.2 + 0.12 * (i % 2), sin(turn) * 0.34), Vector3(sin(turn) * 0.8, 0, -cos(turn) * 0.8))
		"bar":
			light = Color(0.55, 1.0, 1.0)
			var bar := BoxMesh.new()
			bar.size = Vector3(0.95, 0.2, 0.3)
			var metal := _lit(Color(0.8, 0.95, 1.0), light, 2.2)
			for at in [Vector3(0, 0, -0.18), Vector3(0, 0, 0.18), Vector3(0, 0.23, 0)]:
				add.call(bar, metal, at)
		"fire":
			light = Color(1.0, 0.42, 0.05)
			var bowl := CylinderMesh.new()
			bowl.top_radius = 0.42
			bowl.bottom_radius = 0.2
			bowl.height = 0.32
			add.call(bowl, _matte(Color(0.6, 0.4, 0.15)), Vector3.ZERO)
			var flame := CylinderMesh.new()
			flame.top_radius = 0.0
			flame.bottom_radius = 0.24
			flame.height = 0.95
			var outer := _lit(Color(1.0, 0.45, 0.05), light, 2.5)
			add.call(flame, outer, Vector3(0, 0.62, 0))
			add.call(flame, outer, Vector3(-0.18, 0.45, 0.08), Vector3(0, 0, 0.35))
			add.call(flame, outer, Vector3(0.18, 0.45, -0.08), Vector3(0, 0, -0.35))
			add.call(flame, _lit(Color(1.0, 0.95, 0.5), Color(1.0, 0.9, 0.4), 3.0), Vector3(0, 0.45, 0.12))
	root.scale = Vector3.ONE * 1.5
	root.add_child(_halo(light))
	var lamp := OmniLight3D.new()
	lamp.light_color = light
	lamp.light_energy = 3.0
	lamp.omni_range = 7.0
	lamp.position = Vector3(0, 0.5, 0)
	root.add_child(lamp)
	node.add_child(root)

## A soft bloom of the load's colour round the whole carrier: what the eye picks up across a field. It grows with the
## distance (up to three times), so it is still a clear patch of colour where the carrier itself is a few pixels.
const HALO_SHADER := """
shader_type spatial;
render_mode unshaded, cull_disabled, depth_draw_never, fog_disabled, blend_mix;
uniform vec4 tint : source_color;
void vertex() {
	vec3 centre = (MODELVIEW_MATRIX * vec4(0.0, 0.0, 0.0, 1.0)).xyz;
	float grow = clamp(length(centre) / 18.0, 1.0, 3.0);
	POSITION = PROJECTION_MATRIX * vec4(centre + vec3(VERTEX.xy * grow, 0.0), 1.0);
}
void fragment() {
	float r = length(UV - vec2(0.5)) * 2.0;
	float core = 1.0 - smoothstep(0.0, 0.45, r);
	float glow = 1.0 - smoothstep(0.1, 1.0, r);
	ALBEDO = mix(tint.rgb, vec3(1.0), core * 0.35);
	ALPHA = clamp(glow * 0.6 + core * 0.3, 0.0, 0.85);
}
"""
static var _halo_shader: Shader

static func _halo(c: Color) -> MeshInstance3D:
	if _halo_shader == null:
		_halo_shader = Shader.new()
		_halo_shader.code = HALO_SHADER
	var mat := ShaderMaterial.new()
	mat.shader = _halo_shader
	mat.set_shader_parameter("tint", c)
	var quad := QuadMesh.new()
	quad.size = Vector2(2.4, 2.4)
	var m := MeshInstance3D.new()
	m.mesh = quad
	m.material_override = mat
	m.cast_shadow = GeometryInstance3D.SHADOW_CASTING_SETTING_OFF
	m.extra_cull_margin = 8.0
	return m

static func _lit(albedo: Color, glow: Color, energy: float) -> StandardMaterial3D:
	var m := StandardMaterial3D.new()
	m.albedo_color = albedo
	m.roughness = 0.35
	m.emission_enabled = true
	m.emission = glow
	m.emission_energy_multiplier = energy
	return m

## The Merchants' festival: a ring of poles with pennants round the port, gone when it ends.
static func festival_dress() -> Node3D:
	var root := Node3D.new()
	var pole := CylinderMesh.new()
	pole.top_radius = 0.12
	pole.bottom_radius = 0.16
	pole.height = 5.0
	pole.radial_segments = 6
	var flag := PrismMesh.new()
	flag.size = Vector3(1.6, 0.9, 0.08)
	var colours := [Color(0.95, 0.25, 0.2), Color(1.0, 0.8, 0.2), Color(0.3, 0.6, 1.0), Color(0.5, 0.85, 0.3)]
	for i in 10:
		var turn := TAU * i / 10.0
		if sin(turn) > 0.5:
			continue  # that side of the port is the harbour: no poles stand in the water
		var post := MeshInstance3D.new()
		post.mesh = pole
		post.material_override = _matte(Color(0.45, 0.3, 0.18))
		post.position = Vector3(cos(turn) * 7.0, 2.5, sin(turn) * 7.0)
		root.add_child(post)
		var pennant := MeshInstance3D.new()
		pennant.mesh = flag
		pennant.material_override = _glow(colours[i % colours.size()])
		pennant.position = Vector3(0.55, 1.7, 0.0)  # its hoist on the pole, under the top
		pennant.rotation.z = -PI / 2.0  # the point of the prism flies out from the pole
		post.add_child(pennant)
	return root

## What a Farm or a Workshop has waiting, stacked at its front: sheaves of Grain, or spears in a rack. Either side can see
## from the road whether it is worth a visit.
static func _box(root: Node3D, size: Vector3, at: Vector3, mat: Material, turn := Vector3.ZERO) -> MeshInstance3D:
	var m := MeshInstance3D.new()
	var mesh := BoxMesh.new()
	mesh.size = size
	m.mesh = mesh
	m.material_override = mat
	m.position = at
	m.rotation_degrees = turn
	root.add_child(m)
	return m

## The cracked forge (Thebes): an old stone hearth split down its face, a broken chimney and an anvil. The flames and
## the stored ore are put on by set_forge.
static func _build_forge(root: Node3D) -> void:
	var stone := _matte(Color(0.56, 0.53, 0.50))
	var dark := _matte(Color(0.30, 0.28, 0.28))
	var soot := _matte(Color(0.10, 0.08, 0.08))
	var trim := _matte(Color(0.50, 0.12, 0.46))
	var iron := _matte(Color(0.22, 0.24, 0.28))
	_box(root, Vector3(4.6, 0.35, 4.0), Vector3(0, 0.17, 0), dark)
	_box(root, Vector3(3.0, 1.5, 2.2), Vector3(-0.5, 1.10, -0.3), stone)        # the hearth
	_box(root, Vector3(3.2, 0.25, 2.4), Vector3(-0.5, 1.95, -0.3), trim)        # its lip, in the city's purple
	_box(root, Vector3(2.4, 0.08, 1.6), Vector3(-0.5, 2.10, -0.3), soot)        # the fire bed
	_box(root, Vector3(1.0, 0.8, 0.06), Vector3(-0.9, 0.85, 0.82), soot)        # the mouth
	# the crack: a jagged split down the face and over the lip
	for part: Array in [[Vector3(0.25, 1.75, 0.81), 24.0], [Vector3(0.14, 1.35, 0.81), -30.0], [Vector3(0.30, 0.95, 0.81), 28.0], [Vector3(0.18, 0.55, 0.81), -22.0]]:
		_box(root, Vector3(0.14, 0.52, 0.05), part[0], soot, Vector3(0, 0, part[1]))
	# the chimney, snapped off, with the fallen piece beside it
	_box(root, Vector3(0.9, 1.6, 0.9), Vector3(-1.3, 2.9, -0.8), stone)
	_box(root, Vector3(0.45, 0.5, 0.9), Vector3(-1.52, 3.9, -0.8), stone, Vector3(0, 0, 10))
	_box(root, Vector3(0.8, 0.6, 0.8), Vector3(-1.7, 0.6, 1.3), stone, Vector3(18, 30, 22))
	# the anvil on its stump
	_box(root, Vector3(0.6, 0.7, 0.6), Vector3(1.55, 0.7, 0.8), _matte(Color(0.45, 0.30, 0.16)))
	_box(root, Vector3(1.15, 0.28, 0.45), Vector3(1.55, 1.2, 0.8), iron)

## A city's Library: a small colonnaded hall under a pitched roof in the city's colour, with scrolls on the step.
static func _build_library(root: Node3D, colour: Color) -> void:
	var stone := _matte(Color(0.82, 0.79, 0.72))
	var shade := _matte(Color(0.45, 0.42, 0.40))
	var trim := _matte(colour)
	var paper := _matte(Color(0.93, 0.86, 0.66))
	_box(root, Vector3(4.6, 0.25, 4.0), Vector3(0, 0.12, 0), shade)
	_box(root, Vector3(4.2, 0.25, 3.6), Vector3(0, 0.37, 0), stone)
	_box(root, Vector3(3.2, 1.8, 2.0), Vector3(0, 1.4, -0.55), shade)      # the back room
	for x: float in [-1.65, -0.55, 0.55, 1.65]:
		_box(root, Vector3(0.36, 1.8, 0.36), Vector3(x, 1.4, 1.05), stone)
	_box(root, Vector3(4.2, 0.3, 3.2), Vector3(0, 2.45, 0.05), stone)
	for side: float in [-1.0, 1.0]:                                        # the roof, two slopes
		_box(root, Vector3(2.35, 0.22, 3.4), Vector3(side * 1.02, 3.02, 0.05), trim, Vector3(0, 0, -side * 24.0))
	_box(root, Vector3(0.28, 0.28, 3.5), Vector3(0, 3.55, 0.05), stone)
	for at: Vector3 in [Vector3(-1.1, 0.68, 1.65), Vector3(-0.65, 0.68, 1.65), Vector3(-0.87, 1.0, 1.65), Vector3(1.0, 0.68, 1.6)]:
		_box(root, Vector3(0.38, 0.34, 0.62), at, paper)                    # scrolls
		_box(root, Vector3(0.40, 0.36, 0.12), at, trim)

## The forge's state at a glance: tall flames while the sacred fire burns in it, a lump of veined rock for each raw ore
## waiting to be smelted.
static func set_forge(node: Node3D, burning: bool, ore: int) -> void:
	var unscale := 1.0 / maxf(node.scale.x, 0.01)
	var flame: Node3D = node.get_node_or_null("Flame")
	if flame == null and burning:
		flame = Node3D.new()
		flame.name = "Flame"
		flame.scale = Vector3.ONE * unscale
		for spec: Array in [[Vector3(-0.5, 2.9, -0.3), 0.75, 1.9, Color(1.0, 0.45, 0.1)], [Vector3(-1.15, 2.6, -0.1), 0.42, 1.1, Color(1.0, 0.6, 0.15)],
				[Vector3(0.15, 2.65, -0.45), 0.46, 1.2, Color(1.0, 0.6, 0.15)], [Vector3(-0.45, 2.55, 0.1), 0.36, 0.9, Color(1.0, 0.9, 0.4)]]:
			var m := MeshInstance3D.new()
			var cone := CylinderMesh.new()
			cone.top_radius = 0.0
			cone.bottom_radius = spec[1]
			cone.height = spec[2]
			cone.radial_segments = 7
			m.mesh = cone
			m.material_override = _glow(spec[3])
			m.position = spec[0]
			flame.add_child(m)
		_box(flame, Vector3(0.9, 0.7, 0.07), Vector3(-0.9, 0.85, 0.84), _glow(Color(1.0, 0.5, 0.1)))
		node.add_child(flame)
	if flame != null:
		flame.visible = burning
	var wanted := mini(ore, 4)
	var pile: Node3D = node.get_node_or_null("Stock")
	if pile == null:
		if wanted <= 0:
			return
		pile = Node3D.new()
		pile.name = "Stock"
		pile.scale = Vector3.ONE * unscale
		for i in 4:
			var rock := Node3D.new()
			rock.position = Vector3(-1.3 + i * 0.85, 0.62, 1.55)
			var lump := SphereMesh.new()
			lump.radius = 0.34
			lump.height = 0.54
			lump.radial_segments = 6
			lump.rings = 3
			var m := MeshInstance3D.new()
			m.mesh = lump
			m.material_override = _matte(Color(0.16, 0.17, 0.24))
			rock.add_child(m)
			_box(rock, Vector3(0.12, 0.30, 0.12), Vector3(0.08, 0.20, 0.05), _glow(Color(0.35, 0.6, 1.0)), Vector3(0, 0, -30))
			pile.add_child(rock)
		node.add_child(pile)
	for i in pile.get_child_count():
		(pile.get_child(i) as Node3D).visible = i < wanted

static func set_stock(node: Node3D, kind: int, stock: int) -> void:
	var wanted := mini((stock + 1) / 2, 6) if kind == 7 else mini(stock, 8)
	var stack: Node3D = node.get_node_or_null("Stock")
	if stack == null:
		if wanted <= 0:
			return
		stack = Node3D.new()
		stack.name = "Stock"
		var unscale := 1.0 / maxf(node.scale.x, 0.01)  # (the Spartan's view hands us the scaled model itself)
		stack.scale = Vector3.ONE * unscale
		stack.position = Vector3(0, 0, 3.4 * unscale)
		var piece: Mesh
		if kind == 7:
			var sheaf := CylinderMesh.new()
			sheaf.top_radius = 0.1
			sheaf.bottom_radius = 0.45
			sheaf.height = 1.1
			sheaf.radial_segments = 7
			piece = sheaf
		else:
			var shaft := CylinderMesh.new()
			shaft.top_radius = 0.06
			shaft.bottom_radius = 0.06
			shaft.height = 2.0
			shaft.radial_segments = 5
			piece = shaft
		for i in (6 if kind == 7 else 8):
			var m := MeshInstance3D.new()
			m.mesh = piece
			if kind == 7:
				m.material_override = _matte(Color(0.95, 0.78, 0.3))
				m.position = Vector3((i % 3 - 1) * 0.95, 0.55, (i / 3) * 0.9)
			else:
				m.material_override = _matte(Color(0.5, 0.33, 0.18))
				m.position = Vector3((i - 3.5) * 0.42, 1.0, 0.0)
				m.rotation.x = -0.18
				var tip := MeshInstance3D.new()
				var head := PrismMesh.new()
				head.size = Vector3(0.26, 0.42, 0.08)
				tip.mesh = head
				tip.material_override = _glow(Color(0.85, 0.66, 0.3))
				tip.position.y = 1.2
				m.add_child(tip)
			stack.add_child(m)
		node.add_child(stack)
	for i in stack.get_child_count():
		(stack.get_child(i) as Node3D).visible = i < wanted

## Theban timber waiting at a Workshop: a small pile of logs beside its spears.
static func set_logs(node: Node3D, has_timber: bool) -> void:
	var pile: Node3D = node.get_node_or_null("Logs")
	if pile == null:
		if not has_timber:
			return
		pile = Node3D.new()
		pile.name = "Logs"
		var unscale := 1.0 / maxf(node.scale.x, 0.01)
		pile.scale = Vector3.ONE * unscale
		pile.position = Vector3(-3.2, 0, 2.4) * unscale
		var log_mesh := CylinderMesh.new()
		log_mesh.top_radius = 0.26
		log_mesh.bottom_radius = 0.26
		log_mesh.height = 1.8
		log_mesh.radial_segments = 7
		for at in [Vector3(-0.55, 0.26, 0), Vector3(0, 0.26, 0), Vector3(0.55, 0.26, 0), Vector3(-0.28, 0.7, 0), Vector3(0.28, 0.7, 0), Vector3(0, 1.14, 0)]:
			var m := MeshInstance3D.new()
			m.mesh = log_mesh
			m.material_override = _matte(Color(0.55, 0.36, 0.2))
			m.position = at
			m.rotation.x = PI / 2.0
			pile.add_child(m)
		node.add_child(pile)
	pile.visible = has_timber

static func _matte(c: Color) -> StandardMaterial3D:
	var mat := StandardMaterial3D.new()
	mat.albedo_color = c
	mat.roughness = 1.0
	return mat

## Things assembled from other assets, for entities that have no model of their own.
static func built(entity: String) -> Node3D:
	var root := Node3D.new()
	if entity.ends_with("_library"):
		_build_library(root, Color(0.50, 0.12, 0.46) if entity == "theban_library" else Color(0.15, 0.35, 0.75))
		return root
	if entity == "theban_cracked_forge":
		_build_forge(root)
		return root
	if entity == "corinth_chariot":  # a horse, a car and a man at the reins (chariot_rig.gd)
		var chariot: Node3D = load("res://scripts/chariot_rig.gd").new()
		var driver := instance("theban_sower")
		if driver:
			_paint_primary(driver, MERCHANT_COLOR)
			chariot.board(driver)
		return chariot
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

const THEBAN_CLOTH := Color(0.45, 0.2, 0.65)  # as on their towers

## The paint and pennants that say whose a unit is, where the stock model cannot: the Merchants' hirelings wear their
## owner's colour (green until a city buys them), their caravans fly a green pennant and a Ballista a purple one.
static func dress_unit(node: Node3D, kind: int, owner: int) -> void:
	var side := MERCHANT_COLOR if owner == MERCHANT_PLAYER else (ATHENS_COLOR if owner == ATHENS_PLAYER else THEBAN_CLOTH)
	if kind == 8 or kind == 11:  # mercenary, cutthroat
		_paint_primary(node, side)
	elif kind == 10:  # Ballista (its model is drawn at 0.65)
		_paint_primary(node, side)
		_pennant(node, side, Vector3(0.8, 0.6, 1.5), 3.0)
	elif kind == 7 and owner == MERCHANT_PLAYER:  # a caravan: its pennant shows over heads and roofs
		_pennant(node, side, Vector3(0.42, 0.7, 1.0), 3.0)

static var _painted := {}

## Every model names its cloth "<entity>_primary"; the trim and skin keep their own colours.
static func _paint_primary(node: Node3D, color: Color) -> void:
	for m in node.find_children("*", "MeshInstance3D", true, false):
		var mi := m as MeshInstance3D
		if mi.mesh == null:
			continue
		for s in mi.mesh.get_surface_count():
			var base := mi.get_active_material(s) as StandardMaterial3D
			if base != null and base.resource_name.ends_with("_primary"):
				var key := [base, color]  # one paint pot for all who wear it, so they can be drawn together (crowd.gd)
				if not _painted.has(key):
					var c := base.duplicate() as StandardMaterial3D
					c.albedo_color = color
					_painted[key] = c
				mi.set_surface_override_material(s, _painted[key])

static func _pennant(node: Node3D, color: Color, foot: Vector3, height: float) -> void:
	var pole := MeshInstance3D.new()
	var shaft := CylinderMesh.new()
	shaft.top_radius = 0.05
	shaft.bottom_radius = 0.06
	shaft.height = height - foot.y
	shaft.radial_segments = 6
	pole.mesh = shaft
	pole.material_override = _matte(Color(0.4, 0.27, 0.15))
	pole.position = Vector3(foot.x, (height + foot.y) * 0.5, foot.z)
	node.add_child(pole)
	var flag := MeshInstance3D.new()
	var cloth := PrismMesh.new()
	cloth.size = Vector3(0.8, 1.2, 0.07)
	flag.mesh = cloth
	flag.material_override = _matte(color)
	flag.position = Vector3(foot.x, height - 0.4, foot.z + 0.62)  # streams out behind (units face -z)
	flag.rotation = Vector3(0.0, PI / 2.0, PI / 2.0)  # on its side: the point trails, the flat shows from the flank
	node.add_child(flag)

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
