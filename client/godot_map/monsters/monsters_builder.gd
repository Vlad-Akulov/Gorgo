class_name MonstersBuilder
extends RefCounted
## Draws map.monsters: roamers follow WanderRoute (same maths as the C++ server),
## stationary ones sit at their position. The Minotaur (layer "labyrinth") is
## skipped: the labyrinth is drawn elsewhere.
## Usage:
##   var mb := MonstersBuilder.new(); add_child(mb.build(map, "<repo>/assets", tick))
##   each frame/tick: mb.update(tick)

## species -> assets/manifest.json entity
const SPECIES_ENTITY := {
	"cretan_bull": "cretan_bull", "talos": "talos", "scylla": "scylla", "charybdis": "charybdis",
	"harpy_flock": "harpy_flock_roost", "nemean_lion": "nemean_lion",
	"lernaean_hydra": "lernaean_hydra_small", "lernaean_hydra_small": "lernaean_hydra_small",
	"chimera": "chimera_young", "chimera_young": "chimera_young",
	"cyclops": "cyclops_wanderer", "cyclops_wanderer": "cyclops_wanderer",
	"erymanthian_boar": "giant_boar_erymanthian", "giant_boar_erymanthian": "giant_boar_erymanthian",
	"medusa": "medusa_gorgon", "medusa_gorgon": "medusa_gorgon", "sphinx": "sphinx",
	"stymphalian_bird": "stymphalian_bird", "siren": "siren_rock", "siren_rock": "siren_rock",
	"calydonian_boar": "calydonian_boar",
}

## true: each monster is a MonsterActor (procedural walk / idle animation from the behaviour
## data's gait) instead of a static model. `e["node"]` is then the actor itself.
var animated := false
## true: actors and their animators do not tick themselves; call advance(dt) (deterministic
## screenshots and tests).
var manual_step := false
var stats: Dictionary = {}
var missing: PackedStringArray = PackedStringArray()
var root: Node3D
## id -> {node, route (WanderRoute or null), seed, species, entity}
var entries: Dictionary = {}
## Per-match seed (signed view of u64). The server picks it per match and must
## send it in its match-start message; 0 until then. Effective route seed is
## WanderRoute.effective_route_seed(map seed field, match_seed). Change it with
## set_match_seed() after build().
var match_seed: int = 0
var _map: MapData
var behavior: BehaviorData


## `seeds` optionally maps monster id -> final route seed (signed u64), overriding
## everything. Otherwise a monster's map.json `seed` (decimal u64 string) is
## mixed with match_seed; maps without it fall back to
## WanderRoute.seed_from_string(id) (legacy, not mixed with match_seed).
func build(m: MapData, assets_dir: String, tick: int = 0, seeds: Dictionary = {}) -> Node3D:
	_map = m
	var lib := PropLibrary.new(assets_dir)
	behavior = BehaviorData.load_dir(assets_dir)
	root = Node3D.new()
	root.name = "Monsters"
	var skipped := 0
	var mon_idx := -1
	for mon in m.monsters:
		mon_idx += 1
		if str(mon["layer"]) == "labyrinth":
			skipped += 1
			continue
		var species := str(mon["species"])
		# The map's own `behavior` key names the entity (the server loader looks it up the same way);
		# maps without it fall back to the species table, then the species itself.
		var bh0 := str(mon.get("behavior", ""))
		var entity: String = bh0 if bh0 != "" and lib.manifest.has(bh0) else SPECIES_ENTITY.get(species, species)
		var parts := lib.parts(entity)
		var node := Node3D.new()
		node.name = str(mon["id"])
		if parts.is_empty():
			# no model for this species: a magenta box placeholder, reported in `missing`
			missing.append("%s (%s)" % [mon["id"], entity])
			var pm := MeshInstance3D.new()
			var bm := BoxMesh.new()
			bm.size = Vector3(3, 4, 3)
			pm.mesh = bm
			pm.position = Vector3(0, 2, 0)
			var mat := StandardMaterial3D.new()
			mat.albedo_color = Color(1, 0, 1)
			pm.material_override = mat
			node.add_child(pm)
		for pi in parts.size():
			var mi := MeshInstance3D.new()
			mi.mesh = parts[pi]["mesh"]
			mi.transform = parts[pi]["xform"]
			node.add_child(mi)
		var actor: MonsterActor = null
		if animated and not parts.is_empty():
			var bh: Dictionary = behavior.entries.get(entity, {}).duplicate()
			bh["height_m"] = float(lib.manifest.get(entity, {}).get("height_m", 2.0))
			actor = MonsterActor.new().setup(entity, Callable(), bh, node)
			actor.name = str(mon["id"])
			if manual_step:
				actor.set_process(false)
				actor.anim.set_process(false)
			node = actor
		root.add_child(node)
		var route: WanderRoute = null
		var rpts: Array = mon["route"]
		if rpts.size() >= 2:
			route = WanderRoute.from_metres(rpts,
				behavior.speed_cmps(entity, WanderRoute.DEFAULT_SPEED_CMPS),
				WanderRoute.DEFAULT_TICK_HZ,
				behavior.pause_ticks(entity, WanderRoute.DEFAULT_TICK_HZ, WanderRoute.DEFAULT_PAUSE_TICKS))
		# Position-only mobile monster: a lair it wanders around (radius = tether), like the server's LairSpec.
		var lair: LairWander = null
		var agent_id := mon_idx + 1  # same numbering as world/wander/behavior.cpp
		if route == null and rpts.size() < 2:
			var bd: Dictionary = behavior.entries.get(entity, {})
			var patrol := float(bd.get("speed_mps", {}).get("patrol", 0.0))
			if patrol > 0.0:
				var tether := float(bd.get("aggro", {}).get("tether_m", 30.0))
				var ptk := behavior.pause_ticks(entity, WanderRoute.DEFAULT_TICK_HZ, 100)
				lair = LairWander.make(mon["position"], tether, patrol, ptk, _lair_seed(agent_id),
					_ground_ok.bind(str(mon["layer"]) == "sea"))
		var base: Variant = null
		if str(mon.get("seed", "")) != "":
			base = WanderRoute.parse_seed(str(mon["seed"]))
			if base == null:
				push_error("monster %s: non-canonical seed '%s'; using id hash" % [mon["id"], mon["seed"]])
		var sd: int
		if seeds.has(mon["id"]):
			sd = seeds[mon["id"]]
		elif base != null:
			sd = WanderRoute.effective_route_seed(base, match_seed)
		else:
			sd = WanderRoute.seed_from_string(str(mon["id"]))
		entries[mon["id"]] = {"node": node, "actor": actor, "lair": lair, "agent_id": agent_id, "route": route, "seed": sd, "base": base, "species": species,
			"entity": entity, "behavior": behavior.entries.get(entity, {}), "layer": str(mon["layer"]), "position": mon["position"]}
	stats = {"drawn": entries.size(), "skipped_labyrinth": skipped, "missing": missing,
		"roamers": entries.values().filter(func(e): return e["route"] != null).size(),
		"lair_roamers": entries.values().filter(func(e): return e["lair"] != null).size()}
	update(tick)
	return root


## Lair wander seed: same derivation as the server's LairSpec::seed (splitmix64(seed ^ splitmix64(agent_id * golden))).
func _lair_seed(agent_id: int) -> int:
	return WanderRoute.splitmix64(match_seed ^ WanderRoute.splitmix64(agent_id * -0x61C8864680B583EB))


## Ground a lair monster may walk on: sea tiles for sea-layer monsters, dry walkable tiles otherwise.
func _ground_ok(p: Vector2, sea: bool) -> bool:
	var t := _map.world_to_tile(p)
	if not _map.in_bounds(t):
		return false
	if sea:
		return _map.is_sea_id(_map.terrain_id_at(t))
	return _map.is_walkable(t) and not _map.is_sea_id(_map.terrain_id_at(t))


func set_match_seed(value: int) -> void:
	match_seed = value
	for id in entries:
		var l: LairWander = entries[id]["lair"]
		if l != null:
			l.seed_value = _lair_seed(entries[id]["agent_id"])
			l.reset()
	for id in entries:
		var e: Dictionary = entries[id]
		if e["base"] != null:
			e["seed"] = WanderRoute.effective_route_seed(e["base"], match_seed)


## Position (metres, sim plane) and heading (turns) of a monster at `tick`.
func state_at(id: String, tick: int) -> Dictionary:
	var e: Dictionary = entries[id]
	if e["lair"] != null:
		var ls: Dictionary = (e["lair"] as LairWander).sample(tick)
		return {"pos": ls["pos"], "heading": ls["heading"], "moving": ls["moving"]}
	if e["route"] != null:
		var s: Dictionary = (e["route"] as WanderRoute).sample(e["seed"], tick)
		var p: Vector2i = s["pos"]
		return {"pos": Vector2(p.x, p.y) / 100.0, "heading": s["heading"], "moving": s["moving"]}
	return {"pos": e["position"], "heading": 0, "moving": false}


func update(tick: int) -> void:
	for id in entries:
		var e: Dictionary = entries[id]
		var st := state_at(id, tick)
		var pos: Vector2 = st["pos"]
		var h: float = _map.height_at(pos)
		if e["layer"] == "sea":
			h = _map.sea_level_m
		else:
			h = maxf(h, _map.sea_level_m)
		var node: Node3D = e["node"]
		var actor: MonsterActor = e["actor"]
		var mobile: bool = e["route"] != null or e["lair"] != null
		if actor != null:
			# the actor smooths position and yaw, and picks idle / walk from `moving` and its own speed
			var yaw: float = WanderRoute.heading_rad(st["heading"]) if mobile else -(node.rotation.y + PI * 0.5)
			actor.apply_server_state(_map.to_godot(pos, h), yaw, 0, st["moving"])
			continue
		node.position = _map.to_godot(pos, h)
		if mobile:
			node.rotation = Vector3(0.0, WanderRoute.yaw_for_heading(st["heading"]), 0.0)


## Step every actor and animator by dt seconds (only with manual_step).
func advance(dt: float) -> void:
	for id in entries:
		var a: MonsterActor = entries[id]["actor"]
		if a != null:
			a.step(dt)
			a.anim.tick(dt)
