class_name FloraPlacer
extends RefCounted
## Cosmetic dressing drawn from the overlay and the terrain: reeds and lily pads
## on rivers, bridges at fords, herms and cypresses along roads, farmland round
## the poleis, driftwood on beaches, cliff faces on cliff tiles. Deterministic
## (integer hashing); same output as PropPlacer's other placements: {entity, pos, yaw, scale}.

const FARM_KINDS := ["polis", "sacred_polis"]


static func _u(m: MapData, a: int, b: int, c: int) -> float:
	return PropPlacer._u(m.seed_value, a, b, c + 1000)


static func place(m: MapData, wr: WaterRoads) -> Array:
	var out: Array = []
	var ts := m.tile_m
	var farm_regions := {}
	for r in m.regions:
		if r["kind"] in FARM_KINDS:
			farm_regions[int(r["index"])] = r["center"]
	for ty in m.height:
		for tx in m.width:
			var t := Vector2i(tx, ty)
			var ov := wr.at(tx, ty) if wr != null and wr.ok() else WaterRoads.NONE
			var name: String = m.terrain_type_at(t)["name"]
			var c := (Vector2(tx, ty) + Vector2(0.5, 0.5)) * ts
			if name in ["deep_sea", "shallow_sea", "water"]:
				continue
			match ov:
				WaterRoads.RIVER:
					_river(m, wr, out, tx, ty, c, ts)
				WaterRoads.FORD:
					_bridge(m, wr, out, tx, ty, c, ts)
				WaterRoads.ROAD:
					_road(m, out, tx, ty, c, ts)
				WaterRoads.CLIFF:
					_cliff(m, out, tx, ty, c, ts)
				_:
					if name == "beach":
						_beach(m, out, tx, ty, c, ts)
					elif name == "plain" and farm_regions.has(int(m.region[ty * m.width + tx])):
						_farm(m, out, tx, ty, c, ts, farm_regions[int(m.region[ty * m.width + tx])])
	return out


static func _add(m: MapData, out: Array, entity: String, p: Vector2, yaw: float, scale: float = 1.0) -> void:
	out.append({"entity": entity, "pos": Vector3(p.x, m.height_at(p), p.y), "yaw": yaw, "scale": scale})


static func _jitter(m: MapData, tx: int, ty: int, k: int, ts: float) -> Vector2:
	return Vector2(_u(m, tx, ty, k * 2 + 1) - 0.5, _u(m, tx, ty, k * 2 + 2) - 0.5) * ts * 0.9


static func _river(m: MapData, wr: WaterRoads, out: Array, tx: int, ty: int, c: Vector2, ts: float) -> void:
	var bank := false
	for d in [Vector2i(1, 0), Vector2i(-1, 0), Vector2i(0, 1), Vector2i(0, -1)]:
		var o := wr.at(tx + d.x, ty + d.y)
		if o == WaterRoads.NONE:
			bank = true
	if bank:
		for k in 3:
			if _u(m, tx, ty, 10 + k) < 0.55:
				var e: String = ["reeds_a", "reeds_b", "reeds_cattail"][PropPlacer._hash(m.seed_value, tx, ty, 20 + k) % 3]
				_add(m, out, e, c + _jitter(m, tx, ty, k, ts), _u(m, tx, ty, 30 + k) * TAU, 0.8 + 0.5 * _u(m, tx, ty, 40 + k))
	if _u(m, tx, ty, 50) < 0.3:
		_add(m, out, "lily_pads", c + _jitter(m, tx, ty, 5, ts) * 0.5, _u(m, tx, ty, 51) * TAU)


static func _road_axis_is_x(wr: WaterRoads, tx: int, ty: int) -> bool:
	var xs := 0
	var ys := 0
	for d in [-1, 1]:
		if wr.at(tx + d, ty) in [WaterRoads.ROAD, WaterRoads.FORD]:
			xs += 1
		if wr.at(tx, ty + d) in [WaterRoads.ROAD, WaterRoads.FORD]:
			ys += 1
	return xs >= ys


static func _bridge(m: MapData, wr: WaterRoads, out: Array, tx: int, ty: int, c: Vector2, ts: float) -> void:
	# Bridge segments are 4 m long and run along local Z: yaw 0 = along z (north-south).
	var along_x := _road_axis_is_x(wr, tx, ty)
	var yaw := PI / 2.0 if along_x else 0.0
	var dir := Vector2(1, 0) if along_x else Vector2(0, 1)
	var model := "stone_bridge_segment" if _u(m, tx, ty, 60) < 0.5 else "wooden_bridge_segment"
	for k in int(ts / 4.0):
		_add(m, out, model, c + dir * ((k + 0.5) * 4.0 - ts * 0.5), yaw)


static func _road(m: MapData, out: Array, tx: int, ty: int, c: Vector2, ts: float) -> void:
	if _u(m, tx, ty, 70) < 0.04:
		_add(m, out, "milestone_hermes_herm", c + Vector2(ts * 0.42, 0), _u(m, tx, ty, 71) * TAU)
	elif _u(m, tx, ty, 72) < 0.10:
		var side := 1.0 if _u(m, tx, ty, 73) < 0.5 else -1.0
		_add(m, out, "cypress_slim", c + Vector2(side * ts * 0.45, _u(m, tx, ty, 74) * ts * 0.4), 0.0, 0.9 + 0.3 * _u(m, tx, ty, 75))


static func _cliff(m: MapData, out: Array, tx: int, ty: int, c: Vector2, ts: float) -> void:
	# Two 8 m faces per 16 m tile, facing hashed quarter turns; chains of tiles read as a wall.
	var yaw := (PropPlacer._hash(m.seed_value, tx, ty, 80) % 4) * PI / 2.0
	for k in 2:
		_add(m, out, "cliff_face_straight", c + Vector2((k - 0.5) * 8.0, 0), yaw + (PI if k == 1 else 0.0) * 0.0)


static func _beach(m: MapData, out: Array, tx: int, ty: int, c: Vector2, ts: float) -> void:
	var u := _u(m, tx, ty, 90)
	if u < 0.05:
		_add(m, out, "driftwood_beach", c + _jitter(m, tx, ty, 1, ts), _u(m, tx, ty, 91) * TAU)
	elif u < 0.08:
		_add(m, out, "tidal_rock_beach", c + _jitter(m, tx, ty, 2, ts), _u(m, tx, ty, 92) * TAU)


static func _farm(m: MapData, out: Array, tx: int, ty: int, c: Vector2, ts: float, centre: Vector2) -> void:
	var d := c.distance_to(centre)
	if d < 45.0 or d > 260.0:
		return  # the settlement itself and the far outskirts stay clear
	var u := _u(m, tx, ty, 100)
	if u < 0.35:
		for k in 4:  # 2x2 wheat patches of 4 m, a field in the middle of the tile
			var off := Vector2((k % 2) - 0.5, (k / 2) - 0.5) * 5.0
			_add(m, out, "wheat_field_patch", c + off, 0.0)
	elif u < 0.45:
		for k in 3:
			_add(m, out, "grape_vines_row", c + Vector2(0, (k - 1) * 4.0), PI / 2.0)
	elif u < 0.50:
		for k in 3:
			_add(m, out, "barley_stook", c + _jitter(m, tx, ty, k, ts) * 0.6, _u(m, tx, ty, 101 + k) * TAU)
	elif u < 0.53:
		_add(m, out, "lavender_row", c, PI / 2.0)
