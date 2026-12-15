class_name GorgoPropPlacer
extends RefCounted
## Decides what stands where. Pure function of the map: integer hashing only,
## so every client (and the server, if it ever wants to) gets the same layout.
## Returns Array of {entity, pos: Vector3, yaw: float, scale: float}.

static func _hash(a: int, b: int, c: int, d: int) -> int:
	var x: int = a * 0x9E3779B1 + b * 0x85EBCA77 + c * 0xC2B2AE3D + d * 0x27D4EB2F + 0x165667B1
	x = (x ^ (x >> 15)) * 0x2C1B3C6D
	x = (x ^ (x >> 12)) * 0x297A2D39
	x = x ^ (x >> 15)
	return x & 0x7FFFFFFF


## Uniform in [0,1) from a hash slot.
static func _u(a: int, b: int, c: int, d: int) -> float:
	return float(_hash(a, b, c, d) & 0xFFFFFF) / float(0x1000000)


static func place(m: GorgoMapData) -> Array:
	var out: Array = []
	_forests(m, out)
	_features(m, out)
	return out


static func _add(m: GorgoMapData, out: Array, entity: String, x: float, z: float, yaw: float, scale: float = 1.0) -> void:
	out.append({"entity": entity, "pos": Vector3(x, m.height_at(x, z), z), "yaw": yaw, "scale": scale})


static func _forests(m: GorgoMapData, out: Array) -> void:
	# About one tree per 28 m^2 of forest: 1 per tile at 4 m, 9 per tile at 16 m.
	var per_tile := maxf(1.0, (m.tile_m * m.tile_m) / 28.0)
	var whole := int(per_tile)
	var frac := per_tile - whole
	for ty in m.height:
		for tx in m.width:
			if m.terrain_name_at(tx, ty) != "forest":
				continue
			var n := whole
			if _u(m.map_seed, tx, ty, 99) < frac:
				n += 1
			for k in n:
				var x := (tx + _u(m.map_seed, tx, ty, k * 4 + 1)) * m.tile_m
				var z := (ty + _u(m.map_seed, tx, ty, k * 4 + 2)) * m.tile_m
				var yaw := _u(m.map_seed, tx, ty, k * 4 + 3) * TAU
				var s := 0.8 + 0.5 * _u(m.map_seed, tx, ty, k * 4 + 4)
				_add(m, out, "olive_tree", x, z, yaw, s)


static func _features(m: GorgoMapData, out: Array) -> void:
	for i in m.features.size():
		var f: Dictionary = m.features[i]
		var p: Vector2 = f["pos"]
		var yaw := _u(m.map_seed, i, 0, 7) * TAU
		match f["type"]:
			"bronze_mine":
				_add(m, out, "bronze_mine", p.x, p.y, yaw)
			"sanctuary":
				_add(m, out, "relic_pedestal", p.x, p.y, 0.0)
				for k in 4:
					var a := k * TAU / 4.0 + 0.4
					_add(m, out, "column_ruin", p.x + cos(a) * 5.0, p.y + sin(a) * 5.0, a)
			"chokepoint":
				# A broken gate: two column pairs across the pass, some cover between.
				for side in [-1.0, 1.0]:
					_add(m, out, "column_ruin", p.x + side * 9.0, p.y - 2.0, 0.0)
					_add(m, out, "column_ruin", p.x + side * 9.0, p.y + 2.0, 0.0)
					_add(m, out, "cover_low", p.x + side * 4.0, p.y + 4.0, 0.3 * side)
					_add(m, out, "cover_low", p.x + side * 4.0, p.y - 4.0, -0.3 * side)
			"sacred_polis":
				_add(m, out, "greek_temple", p.x, p.y, 0.0)
			"polis":
				_ring(m, out, i, p, "athenian_house", 5, 22.0)
				_add(m, out, "watch_tower", p.x, p.y, yaw)
			"home_capital":
				_ring(m, out, i, p, "athenian_house", 8, 30.0)
				_add(m, out, "granary", p.x, p.y, 0.0)
				_add(m, out, "watch_tower", p.x + 14.0, p.y, 0.0)
			"labyrinth_gate":
				_add(m, out, "labyrinth_wall", p.x - 4.0, p.y, 0.0)
				_add(m, out, "labyrinth_wall", p.x + 4.0, p.y, 0.0)
			"monster":
				if f["ref"] == "minotaur":
					_add(m, out, "minotaur", p.x, p.y, yaw)
			"harbor":
				_add(m, out, "watch_tower", p.x, p.y, yaw)


static func _ring(m: GorgoMapData, out: Array, salt: int, c: Vector2, entity: String, n: int, radius: float) -> void:
	for k in n:
		var a := k * TAU / n + _u(m.map_seed, salt, k, 11) * 0.3
		var r := radius * (0.8 + 0.4 * _u(m.map_seed, salt, k, 12))
		_add(m, out, entity, c.x + cos(a) * r, c.y + sin(a) * r, -a)
