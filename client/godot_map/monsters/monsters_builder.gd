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

var stats: Dictionary = {}
var missing: PackedStringArray = PackedStringArray()
var root: Node3D
## id -> {node, route (WanderRoute or null), seed, species, entity}
var entries: Dictionary = {}
var _map: MapData
var behavior: BehaviorData


## `seeds` optionally maps monster id -> unsigned-64 seed (as signed int); the
## default is WanderRoute.seed_from_string(id).
func build(m: MapData, assets_dir: String, tick: int = 0, seeds: Dictionary = {}) -> Node3D:
	_map = m
	var lib := PropLibrary.new(assets_dir)
	behavior = BehaviorData.load_dir(assets_dir)
	root = Node3D.new()
	root.name = "Monsters"
	var skipped := 0
	for mon in m.monsters:
		if str(mon["layer"]) == "labyrinth":
			skipped += 1
			continue
		var species := str(mon["species"])
		var entity: String = SPECIES_ENTITY.get(species, species)
		var parts := lib.parts(entity)
		if parts.is_empty():
			missing.append("%s (%s)" % [mon["id"], entity])
			continue
		var node := Node3D.new()
		node.name = str(mon["id"])
		for pi in parts.size():
			var mi := MeshInstance3D.new()
			mi.mesh = parts[pi]["mesh"]
			mi.transform = parts[pi]["xform"]
			node.add_child(mi)
		root.add_child(node)
		var route: WanderRoute = null
		var rpts: Array = mon["route"]
		if rpts.size() >= 2:
			route = WanderRoute.from_metres(rpts,
				behavior.speed_cmps(entity, WanderRoute.DEFAULT_SPEED_CMPS),
				WanderRoute.DEFAULT_TICK_HZ,
				behavior.pause_ticks(entity, WanderRoute.DEFAULT_TICK_HZ, WanderRoute.DEFAULT_PAUSE_TICKS))
		var sd: int = seeds.get(mon["id"], WanderRoute.seed_from_string(str(mon["id"])))
		entries[mon["id"]] = {"node": node, "route": route, "seed": sd, "species": species,
			"entity": entity, "behavior": behavior.entries.get(entity, {}), "layer": str(mon["layer"]), "position": mon["position"]}
	stats = {"drawn": entries.size(), "skipped_labyrinth": skipped, "missing": missing,
		"roamers": entries.values().filter(func(e): return e["route"] != null).size()}
	update(tick)
	return root


## Position (metres, sim plane) and heading (turns) of a monster at `tick`.
func state_at(id: String, tick: int) -> Dictionary:
	var e: Dictionary = entries[id]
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
		node.position = _map.to_godot(pos, h)
		if e["route"] != null:
			node.rotation = Vector3(0.0, WanderRoute.yaw_for_heading(st["heading"]), 0.0)
