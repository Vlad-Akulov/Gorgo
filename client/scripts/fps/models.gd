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


# the older beasts keep their names; where one has been sculpted it takes the old model's place
const SCULPTED := {"calydonian_boar": "boar", "wolf_pack_wolf": "wolf", "nemean_lion": "lion", "lycaon_werewolf": "werewolf", "minotaur": "minotaur"}


## A new node for `entity` (e.g. "theban_runner"), ground-centred, facing -Z.
static func make(entity: String, fallback: Callable) -> Node3D:
	if entity.begins_with("lernaean_hydra"):  # built in code so its necks move (hydra_rig.gd)
		var count := 5 if entity.ends_with("small") else int(entity.right(1))
		if SkinnedMonster.available("hydra"):
			var hydra := SkinnedMonster.new("hydra")
			hydra.heads = count
			return hydra
		return HydraRig.new(count)
	if entity.begins_with("monster_"):  # each moves its own way: sculpted ones, else built in code (monster_rig.gd)
		var what := entity.trim_prefix("monster_")
		return SkinnedMonster.new(what) if SkinnedMonster.available(what) else MonsterRig.new(what)
	if SCULPTED.has(entity) and SkinnedMonster.available(SCULPTED[entity]):
		return SkinnedMonster.new(SCULPTED[entity])
	var n := Models.instance(entity)
	if n == null:
		n = Models.built(entity)  # the few things put together in code
	return n if n != null else fallback.call()


const HydraRig := preload("res://scripts/hydra_rig.gd")
const MonsterRig := preload("res://scripts/monster_rig.gd")
const SkinnedMonster := preload("res://scripts/skinned_monster.gd")
const BEAST_MODELS := ["calydonian_boar", "wolf_pack_wolf", "nemean_lion", "lycaon_werewolf", "lernaean_hydra_small", "monster_chimera", "monster_manticore", "monster_cyclops", "monster_harpy", "monster_griffin", "monster_spartos", "monster_shade"]
const FLIGHT_HEIGHT := [0.0, 1.2, 2.5, 4.0]  # kFlightHeight (objectives.h)
## The long-bodied beasts by their number in BEAST_MODELS: half length and half width of what stands on the ground.
const BEAST_SPANS := {0: Vector2(1.0, 0.5), 1: Vector2(0.8, 0.35), 2: Vector2(1.2, 0.5), 4: Vector2(1.3, 0.9),
	5: Vector2(1.3, 0.6), 6: Vector2(1.3, 0.6), 9: Vector2(1.3, 0.6)}


## Which beast an objective row [id, kind, x, y, progress, aux0, aux1] is: an index into BEAST_MODELS.
static func beast_kind(o: Array) -> int:
	if (int(o[6]) & 128) != 0:
		return 4
	if is_shade(o):
		return 11  # one of the restless dead: its own shape, a Spartos in how it moves
	var past := int(o[5]) >> 4  # the kinds after the Hydra
	return past if past > 4 and past < BEAST_MODELS.size() else (int(o[6]) >> 1) & 3


## One of the restless dead (schema.h kWireShade).
static func is_shade(o: Array) -> bool:
	return (int(o[6]) & 128) == 0 and int(o[5]) >> 4 == 11


## The Hydra as its health leaves it: a head is gone for every fifth it has lost (heads that grow back return).
static func hydra_model(hp_percent: int) -> String:
	var heads := 5 - clampi((100 - hp_percent) / 20, 0, 4)
	return "lernaean_hydra_small" if heads == 5 else "lernaean_hydra_%d" % heads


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
		4:  # worker: small and unarmed, a pick on the shoulder
			root.add_child(part(capsule(0.3, 1.4), Color(0.6, 0.5, 0.3), Vector3(0, 0.7, 0)))
			var pick := BoxMesh.new()
			pick.size = Vector3(0.08, 0.08, 1.0)
			root.add_child(part(pick, Color(0.35, 0.3, 0.25), Vector3(0.3, 1.2, 0)))
		_:  # brute: broad and tall
			root.add_child(part(capsule(0.8, 2.8), Color(0.4, 0.15, 0.12), Vector3(0, 1.4, 0)))
			var club := BoxMesh.new()
			club.size = Vector3(0.3, 0.3, 1.8)
			root.add_child(part(club, Color(0.3, 0.25, 0.2), Vector3(0.9, 1.4, -0.6)))
		5:  # slinger: thin, a sling over the shoulder
			root.add_child(part(capsule(0.3, 1.6), Color(0.55, 0.5, 0.35), Vector3(0, 0.8, 0)))
			root.add_child(part(SphereMesh.new(), Color(0.85, 0.6, 0.4), Vector3(0, 1.75, 0)))
			(root.get_child(1) as MeshInstance3D).scale = Vector3.ONE * 0.4
			var sling := BoxMesh.new()
			sling.size = Vector3(0.05, 0.05, 1.0)
			root.add_child(part(sling, Color(0.35, 0.25, 0.15), Vector3(0.4, 1.3, -0.4)))
		6:  # drummer: a barrel drum on the belly
			root.add_child(part(capsule(0.45, 1.8), Color(0.45, 0.2, 0.45), Vector3(0, 0.9, 0)))
			var drum := CylinderMesh.new()
			drum.top_radius = 0.55
			drum.bottom_radius = 0.55
			drum.height = 0.6
			var d := part(drum, Color(0.85, 0.7, 0.3), Vector3(0, 1.0, -0.5))
			d.rotation.x = PI / 2.0
			root.add_child(d)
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


static func tower_placeholder() -> Node3D:
	var root := Node3D.new()
	var shaft := CylinderMesh.new()
	shaft.top_radius = 1.0
	shaft.bottom_radius = 1.5
	shaft.height = 6.0
	root.add_child(part(shaft, Color(0.45, 0.4, 0.35), Vector3(0, 3.0, 0)))
	var top := CylinderMesh.new()
	top.top_radius = 1.7
	top.bottom_radius = 1.3
	top.height = 1.0
	root.add_child(part(top, Color(0.55, 0.15, 0.12), Vector3(0, 6.5, 0)))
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


# Neutral objectives (placeholders until real models exist).
static func beast_placeholder() -> Node3D:
	var root := Node3D.new()
	var body := BoxMesh.new()
	body.size = Vector3(1.0, 0.9, 1.8)
	root.add_child(part(body, Color(0.45, 0.22, 0.15), Vector3(0, 0.8, 0)))
	var head := BoxMesh.new()
	head.size = Vector3(0.7, 0.7, 0.7)
	root.add_child(part(head, Color(0.55, 0.28, 0.2), Vector3(0, 1.0, -1.1)))
	for sx in [-0.45, 0.45]:
		var horn := CylinderMesh.new()
		horn.top_radius = 0.02
		horn.bottom_radius = 0.1
		horn.height = 0.6
		root.add_child(part(horn, Color(0.9, 0.85, 0.7), Vector3(sx, 1.55, -1.1)))
	return root


static func relic_placeholder() -> Node3D:
	var root := Node3D.new()
	var c := CylinderMesh.new()
	c.top_radius = 0.25
	c.bottom_radius = 0.4
	c.height = 1.0
	root.add_child(part(c, Color(0.95, 0.8, 0.3), Vector3(0, 1.3, 0), 0.8))
	var s := SphereMesh.new()
	s.radius = 0.3
	s.height = 0.6
	root.add_child(part(s, Color(0.4, 0.9, 1.0), Vector3(0, 2.1, 0), 1.0))
	return root


## The Gods' Giant: a very large figure with a glowing head.
static func giant_placeholder() -> Node3D:
	var root := Node3D.new()
	var body := capsule(1.6, 7.0)
	root.add_child(part(body, Color(0.55, 0.2, 0.15), Vector3(0, 4.0, 0), 0.2))
	var s := SphereMesh.new()
	s.radius = 1.2
	s.height = 2.4
	root.add_child(part(s, Color(1.0, 0.5, 0.2), Vector3(0, 8.6, 0), 1.8))
	return root


## A tall glowing column with a light: the Labyrinth's shard vaults and the heart of the maze.
static func goal_pillar(col: Color) -> Node3D:
	var root := Node3D.new()
	var c := CylinderMesh.new()
	c.top_radius = 0.18
	c.bottom_radius = 0.3
	c.height = 2.6
	root.add_child(part(c, col, Vector3(0, 1.3, 0), 1.6))
	var s := SphereMesh.new()
	s.radius = 0.4
	s.height = 0.8
	root.add_child(part(s, col, Vector3(0, 2.9, 0), 2.4))
	var l := OmniLight3D.new()
	l.light_color = col
	l.omni_range = 7.0
	l.position = Vector3(0, 2.0, 0)
	root.add_child(l)
	return root


static func stone_placeholder(lit: bool) -> Node3D:
	var root := Node3D.new()
	var c := CylinderMesh.new()
	c.top_radius = 0.9
	c.bottom_radius = 1.1
	c.height = 0.6
	root.add_child(part(c, Color(0.9, 0.85, 0.4) if lit else Color(0.5, 0.5, 0.55), Vector3(0, 0.3, 0), 1.2 if lit else 0.0))
	return root
