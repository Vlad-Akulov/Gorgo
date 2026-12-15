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


## `scatter` may be null; then forest tiles get hashed trees (proto0 has no scatter).
## Only tree-group scatter has a model so far (olive_tree); shrubs, tufts and
## rocks are skipped until the asset stream makes them.
static func place(m: MapData, scatter: MapScatter = null) -> Array:
	var out: Array = []
	if scatter != null and scatter.ok():
		for r in scatter.records:
			if r["group"] == "tree":
				var p: Vector2 = r["pos"]
				_add(m, out, "olive_tree", p, r["yaw"], r["scale"])
	else:
		_forest_tiles(m, out)
	_features(m, out)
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
				_add(m, out, "olive_tree", p, _u(m.seed_value, tx, ty, k * 4 + 3) * TAU,
					0.8 + 0.5 * _u(m.seed_value, tx, ty, k * 4 + 4))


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
