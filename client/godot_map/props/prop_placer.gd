class_name PropPlacer
extends RefCounted
## Decides which placeholder model stands where. Pure function of the map (and
## scatter records when given), integer hashing only. Output: Array of
## {entity, pos: Vector3, yaw, scale}.

static func _hash(a: int, b: int, c: int, d: int) -> int:
	var x: int = a * 0x9E3779B1 + b * 0x85EBCA77 + c * 0xC2B2AE3D + d * 0x27D4EB2F + 0x165667B1
	x = (x ^ (x >> 15)) * 0x2C1B3C6D
	x = (x ^ (x >> 12)) * 0x297A2D39
	x = x ^ (x >> 15)
	return x & 0x7FFFFFFF


static func _u(a: int, b: int, c: int, d: int) -> float:
	return float(_hash(a, b, c, d) & 0xFFFFFF) / float(0x1000000)


## scatter kind (kinds.json) -> candidate models; one is picked by hash, so the
## same map always gets the same layout.
const SCATTER_MODELS := {
	"olive": ["olive_mature", "olive_mature", "olive_ancient", "olive_grove_tree", "olive_windswept"],
	"cypress": ["cypress_columnar", "cypress_slim", "cypress_flame", "cypress_columnar"],
	"stone_pine": ["pine_stone", "pine_aleppo", "pine_coastal"],
	"oak": ["oak_holm", "oak_small", "oak_broad"],
	"maquis_shrub": ["shrub_lentisk", "shrub_bush_low", "shrub_cistus", "shrub_broom", "shrub_myrtle_flowering"],
	"phrygana": ["shrub_thyme_mound", "shrub_thorn", "thorn_scrub", "shrub_bush_low"],
	"herb_tuft": ["grass_clump_a", "grass_clump_b", "grass_clump_c", "grass_clump_d", "weed_dry_tuft", "flower_wildflower_patch"],
	"boulder": ["boulder_medium_a", "boulder_medium_b", "boulder_large_a", "rock_cluster", "boulder_mossy"],
	"outcrop": ["boulder_large_a", "boulder_large_b", "formation_stratified_outcrop"],
	"scree": ["rock_scree", "rock_small_a", "rock_small_b", "rock_small_c", "rock_pebble"],
}
## Trees used for proto0's forest tiles (no scatter file there).
const FOREST_MODELS := ["oak_small", "oak_holm", "pine_stone", "olive_mature", "cypress_flame"]

## `scatter` may be null; then forest tiles get hashed trees (proto0 has no scatter).
static func place(m: MapData, scatter: MapScatter = null, water_roads: WaterRoads = null) -> Array:
	var out: Array = []
	if scatter != null and scatter.ok():
		var i := 0
		for r in scatter.records:
			var models: Array = SCATTER_MODELS.get(r["kind"], [])
			if not models.is_empty():
				var p: Vector2 = r["pos"]
				_add(m, out, models[_hash(m.seed_value, i, 0, 21) % models.size()], p, r["yaw"], r["scale"])
			i += 1
	else:
		_forest_tiles(m, out)
	_mountain_tiles(m, out)
	_ground_cover(m, out)
	_features(m, out)
	if water_roads != null:
		out.append_array(FloraPlacer.place(m, water_roads))
	# The port is its own piece of work (landmarks.gd): nothing else is strewn over it.
	for f in m.features:
		if f["type"] == "port":
			var at: Vector2 = f["position"]
			out = out.filter(func(p: Dictionary) -> bool: return Vector2(p["pos"].x, p["pos"].z).distance_to(at) > PORT_CLEAR_M)
	# A generated map says itself where the solid things stand: the server stops walkers at exactly these.
	if m.lists_props:
		out = out.filter(func(p: Dictionary) -> bool: return not SOLID.has(p["entity"]))
		for p in m.props:
			_add(m, out, p["entity"], p["position"], p["yaw"], p["scale"])
	return out


static func _add(m: MapData, out: Array, entity: String, p: Vector2, yaw: float, scale: float = 1.0) -> void:
	out.append({"entity": entity, "pos": Vector3(p.x, m.height_at(p), p.y), "yaw": yaw, "scale": scale})


static func _forest_tiles(m: MapData, out: Array) -> void:
	var per_tile := maxf(1.0, (m.tile_m * m.tile_m) / 28.0)
	var whole := int(per_tile)
	var frac := per_tile - whole
	for ty in m.height:
		for tx in m.width:
			if m.terrain_type_at(Vector2i(tx, ty))["name"] != "forest":
				continue
			var n := whole + (1 if _u(m.seed_value, tx, ty, 99) < frac else 0)
			for k in n:
				var p := Vector2(tx + _u(m.seed_value, tx, ty, k * 4 + 1), ty + _u(m.seed_value, tx, ty, k * 4 + 2)) * m.tile_m
				var model: String = FOREST_MODELS[_hash(m.seed_value, tx, ty, k + 50) % FOREST_MODELS.size()]
				_tree(m, out, model, p, _u(m.seed_value, tx, ty, k * 4 + 3) * TAU,
					0.8 + 0.5 * _u(m.seed_value, tx, ty, k * 4 + 4))


const COVER_LOW := ["grass_clump_a", "grass_clump_b", "grass_clump_c", "grass_clump_d", "weed_dry_tuft", "flower_wildflower_patch"]
const COVER_SHRUB := ["shrub_lentisk", "shrub_bush_low", "shrub_cistus", "shrub_broom", "shrub_myrtle_flowering"]
const LONE_TREES := ["olive_mature", "oak_small", "cypress_flame", "pine_stone"]


## Grass and hills are never bare: tufts and flowers nearly everywhere, bushes in drifts (a slow hash field
## makes them cluster instead of sprinkling evenly), the odd lone tree, and rocks only near mountains. Water's
## edge stays clear. Same on every client because it is a pure function of the map.
static func _ground_cover(m: MapData, out: Array) -> void:
	for ty in m.height:
		for tx in m.width:
			var kind: String = m.terrain_type_at(Vector2i(tx, ty))["name"]
			if kind != "grass" and kind != "hill":
				continue
			var near_water := false
			for o in [Vector2i(1, 0), Vector2i(-1, 0), Vector2i(0, 1), Vector2i(0, -1)]:
				if m.terrain_type_at(Vector2i(tx, ty) + o).get("name", "") == "water":
					near_water = true
			if near_water:
				continue
			# drift: a smooth-ish value over 4x4 tile blocks
			var drift := _u(m.seed_value, tx / 4, ty / 4, 301)
			for k in 2:
				if _u(m.seed_value, tx, ty, 310 + k) < 0.45:
					var p := Vector2(tx + _u(m.seed_value, tx, ty, 320 + k), ty + _u(m.seed_value, tx, ty, 330 + k)) * m.tile_m
					var model: String = COVER_LOW[_hash(m.seed_value, tx, ty, 340 + k) % COVER_LOW.size()]
					_add(m, out, model, p, _u(m.seed_value, tx, ty, 350 + k) * TAU, 1.8 + 1.0 * _u(m.seed_value, tx, ty, 360 + k))
			if drift > 0.55 and _u(m.seed_value, tx, ty, 370) < 0.5:
				var p2 := Vector2(tx + _u(m.seed_value, tx, ty, 371), ty + _u(m.seed_value, tx, ty, 372)) * m.tile_m
				var shrub: String = COVER_SHRUB[_hash(m.seed_value, tx, ty, 373) % COVER_SHRUB.size()]
				var yaw2 := _u(m.seed_value, tx, ty, 374) * TAU
				var size2 := 0.9 + 0.6 * _u(m.seed_value, tx, ty, 375)
				if SOLID.has(shrub):  # a bush stops a walker, so it is placed as carefully as a tree
					_tree(m, out, shrub, p2, yaw2, size2)
				else:
					_add(m, out, shrub, p2, yaw2, size2)
			if _u(m.seed_value, tx, ty, 380) < 0.03:
				var p3 := Vector2(tx + _u(m.seed_value, tx, ty, 381), ty + _u(m.seed_value, tx, ty, 382)) * m.tile_m
				_tree(m, out, LONE_TREES[_hash(m.seed_value, tx, ty, 383) % LONE_TREES.size()], p3, _u(m.seed_value, tx, ty, 384) * TAU, 0.9 + 0.4 * _u(m.seed_value, tx, ty, 385))


const MOUNTAIN_MODELS := ["boulder_large_a", "boulder_large_b", "formation_stratified_outcrop", "boulder_large_a", "rock_cluster"]


## Every blocked mountain tile is covered in big rocks, including the flat foot of a ridge (its ground is
## level with the land beside it), so a tile that cannot be entered never looks open. No rock may reach more than
## ROCK_OVERHANG past the line where the game stops you: what you can walk up to is what you see.
const ROCK_OVERHANG := 0.4
const ROCK_REACH := {"boulder_large_a": 2.1, "boulder_large_b": 2.3, "formation_stratified_outcrop": 7.6, "rock_cluster": 1.5}

static func _mountain_tiles(m: MapData, out: Array) -> void:
	var s := m.tile_m / 4.0   # model radius is about 2 m, a tile is tile_m wide
	for ty in m.height:
		for tx in m.width:
			if m.terrain_type_at(Vector2i(tx, ty))["name"] != "mountain":
				continue
			for k in 3:
				var p := Vector2(tx + 0.15 + 0.7 * _u(m.seed_value, tx, ty, k * 4 + 201), ty + 0.15 + 0.7 * _u(m.seed_value, tx, ty, k * 4 + 202)) * m.tile_m
				var model: String = MOUNTAIN_MODELS[_hash(m.seed_value, tx, ty, k + 250) % MOUNTAIN_MODELS.size()]
				# step back from any open side, then shrink to what still fits
				var lo := Vector2(tx, ty) * m.tile_m
				var back := minf(2.6, m.tile_m * 0.4)
				if _open(m, tx - 1, ty): p.x = maxf(p.x, lo.x + back)
				if _open(m, tx + 1, ty): p.x = minf(p.x, lo.x + m.tile_m - back)
				if _open(m, tx, ty - 1): p.y = maxf(p.y, lo.y + back)
				if _open(m, tx, ty + 1): p.y = minf(p.y, lo.y + m.tile_m - back)
				var scale: float = s * (0.8 + 0.6 * _u(m.seed_value, tx, ty, k * 4 + 204))
				scale = minf(scale, (_clearance(m, p, tx, ty) + ROCK_OVERHANG) / float(ROCK_REACH[model]))
				_add(m, out, model, p, _u(m.seed_value, tx, ty, k * 4 + 203) * TAU, scale)
				out[-1]["pos"].y = maxf(out[-1]["pos"].y, 13.5)  # on the mountain, not buried inside it


static func _open(m: MapData, tx: int, ty: int) -> bool:
	if tx < 0 or ty < 0 or tx >= m.width or ty >= m.height:
		return false
	return m.terrain_type_at(Vector2i(tx, ty))["name"] != "mountain"


## Distance from `p` (in tile tx, ty) to the nearest tile around it that is not mountain.
static func _clearance(m: MapData, p: Vector2, tx: int, ty: int) -> float:
	var best := 1.0e9
	for oy in range(-2, 3):
		for ox in range(-2, 3):
			if not _open(m, tx + ox, ty + oy):
				continue
			var lo := Vector2(tx + ox, ty + oy) * m.tile_m
			best = minf(best, p.distance_to(p.clamp(lo, lo + Vector2.ONE * m.tile_m)))
	return best


# ---- solid things ------------------------------------------------------------------------------------------------
## What cannot be walked through on open ground: entity -> the room it takes at scale 1 when placed. The server reads
## where they stand from maps/<name>.solids.json (written by godot_map/export_solids.gd from this very list) and knows
## the shape of each from game/include/gorgo/game/shapes.inc. Grass and small plants are walked through.
const SOLID := {"cypress_flame": 1.35, "olive_mature": 0.45, "oak_small": 0.9, "oak_holm": 1.2, "pine_stone": 0.5,
	"column_ruin": 0.55, "cover_low": 1.1, "athenian_house": 2.9, "watch_tower": 1.9,
	"shrub_lentisk": 0.75, "shrub_broom": 0.75, "shrub_myrtle_flowering": 0.55}
const PORT_CLEAR_M := 24.0
const UNIT_GAP := 1.7   # room between two solids for anything to pass
# Where default_maze_gates (maze_host.cpp) puts the doors on proto0, in tiles; a test there keeps them clear.
const GATE_TILES := [Vector2(6.5, 24.5), Vector2(54.5, 37.5), Vector2(15.5, 18.5), Vector2(49.5, 16.5), Vector2(15.5, 47.5), Vector2(49.5, 47.5)]


static func solids(placements: Array) -> Array:
	var out: Array = []
	for p in placements:
		if SOLID.has(p["entity"]):
			var pos: Vector3 = p["pos"]
			out.append([p["entity"], snappedf(pos.x, 0.01), snappedf(pos.z, 0.01), snappedf(float(p["yaw"]), 0.001), snappedf(float(p["scale"]), 0.001)])
	return out


## The buildings the game gives a use (game/src/scenery.cpp): [entity, x, z], written beside the solids.
static func sites(placements: Array) -> Array:
	var out: Array = []
	for p in placements:
		if p["entity"] in ["athenian_house", "watch_tower"]:
			out.append([p["entity"], snappedf(p["pos"].x, 0.01), snappedf(p["pos"].z, 0.01)])
	return out


## A tree on open ground: kept off the tile's middle (paths run through it), out of the clearings, and not so near
## another solid that a pocket forms. One that does not fit is left out.
static func _tree(m: MapData, out: Array, entity: String, p: Vector2, yaw: float, scale: float) -> void:
	var r := float(SOLID[entity]) * scale
	var middle := (Vector2(Vector2i(p / m.tile_m)) + Vector2(0.5, 0.5)) * m.tile_m
	var keep := r + 1.0
	if p.distance_to(middle) < keep:
		var away := (p - middle).normalized() if p.distance_to(middle) > 0.01 else Vector2.RIGHT
		p = middle + away * keep
	for f in m.features:
		if p.distance_to(f["position"]) < r + 6.0:
			return
	for g in GATE_TILES:
		if p.distance_to(g * m.tile_m) < r + 14.0:
			return
	for o in out:
		if SOLID.has(o["entity"]):
			var q := Vector2(o["pos"].x, o["pos"].z)
			if p.distance_to(q) < r + float(SOLID[o["entity"]]) * float(o["scale"]) + UNIT_GAP:
				return
	# nothing solid pokes into ground that is blocked anyway, or out of the map
	if p.x < 0.0 or p.y < 0.0 or p.x >= m.width * m.tile_m or p.y >= m.height * m.tile_m:
		return
	var here: String = m.terrain_type_at(Vector2i(p / m.tile_m))["name"]
	if here == "mountain" or here == "water":
		return
	_add(m, out, entity, p, yaw, scale)


static func _features(m: MapData, out: Array) -> void:
	var i := 0
	for f in m.features:
		var p: Vector2 = f["position"]
		var yaw := _u(m.seed_value, i, 0, 7) * TAU
		match f["type"]:
			"bronze_mine":
				_add(m, out, "bronze_mine", p, yaw)
			"sanctuary":
				_add(m, out, "relic_pedestal", p, 0.0)
				for k in 4:
					var a := k * TAU / 4.0 + 0.4
					_add(m, out, "column_ruin", p + Vector2(cos(a), sin(a)) * 5.0, a)
			"chokepoint":
				# A broken gate: column pairs across the pass, cover between.
				for side in [-1.0, 1.0]:
					_add(m, out, "column_ruin", p + Vector2(side * 9.0, -2.0), 0.0)
					_add(m, out, "column_ruin", p + Vector2(side * 9.0, 2.0), 0.0)
					_add(m, out, "cover_low", p + Vector2(side * 4.0, 4.0), 0.3 * side)
					_add(m, out, "cover_low", p + Vector2(side * 4.0, -4.0), -0.3 * side)
		i += 1
	for r in m.regions:
		var c: Vector2 = r["center"]
		match r["kind"]:
			"sacred_polis":
				_add(m, out, "greek_temple", c, 0.0)
			"polis":
				_ring(m, out, int(r["index"]), c, "athenian_house", 5, 22.0)
				_add(m, out, "watch_tower", c, _u(m.seed_value, int(r["index"]), 0, 8) * TAU)
			"harbor":
				_add(m, out, "watch_tower", c, 0.0)
	var h := 100
	for faction in m.homes:
		var cap: Vector2 = m.homes[faction]["capital"]
		if m.format_kind == MapData.FORMAT_LAYERS:
			_ring(m, out, h, cap, "athenian_house", 8, 30.0)
			_add(m, out, "granary", cap, 0.0)
			_add(m, out, "watch_tower", cap + Vector2(14.0, 0.0), 0.0)
		h += 1
	for mon in m.monsters:
		if mon["species"] == "minotaur":
			var p: Vector2 = mon["position"]
			if is_finite(p.x):
				_add(m, out, "minotaur", p, 0.0)


static func _ring(m: MapData, out: Array, salt: int, c: Vector2, entity: String, n: int, radius: float) -> void:
	for k in n:
		var a := k * TAU / n + _u(m.seed_value, salt, k, 11) * 0.3
		var r := radius * (0.8 + 0.4 * _u(m.seed_value, salt, k, 12))
		_add(m, out, entity, c + Vector2(cos(a), sin(a)) * r, -a)
