class_name LabyrinthBuilder
extends RefCounted
## Lays a LabyrinthGen maze out in 4 m cells using the labyrinth_* models from
## assets/manifest.json, one MultiMesh per model part. The result is its own
## layer node, placed under the Knossos region centre at y_offset (default -20 m).
##
## Usage: add_child(LabyrinthBuilder.new().build(lab, "<repo>/assets", LabyrinthBuilder.origin_from_map(map, map_json)))
##
## Model orientation (measured from the glb bounds; the manifest role text lists the
## arms mirrored, i.e. in Blender axes): in Godot space with the arms as imported,
## wall_corner joins -X and -Z, wall_tee joins -X +X -Z, wall_end joins -X (stub
## towards +X), wall / doorway / gate_bronze run along X. Grid y is Godot +Z.

const CELL := 4.0
const Y_OFFSET := -20.0
const FLOOR_TOP := 0.22
const N := 0
const E := 1
const S := 2
const W := 3
## Connections of each wall piece as imported.
const BASE_CORNER := [N, W]
const BASE_TEE := [N, E, W]
const BASE_END := [W]
const BASE_STRAIGHT := [E, W]
const DIRS := [Vector2i(0, -1), Vector2i(1, 0), Vector2i(0, 1), Vector2i(-1, 0)]

var y_offset := Y_OFFSET
var stats: Dictionary = {}
var _placements := {}  # entity -> Array[Transform3D] (local to the layer node)
var _seed_base := 0


## Maze origin (NW corner, world metres) so that the maze centre sits under the Knossos region centre.
## map_json (parsed map.json) is optional; its labyrinth.size_cells/cell_m are used when present.
static func origin_from_map(m: MapData, map_json: Dictionary = {}) -> Vector2:
	var centre := Vector2.ZERO
	for r in m.regions:
		if r["id"] == "knossos":
			centre = r["center"]
	var cells := LabyrinthGen.DEFAULT_SIZE
	var cell_m := CELL
	var lj: Dictionary = map_json.get("labyrinth", {})
	if lj.has("size_cells"):
		cells = int(lj["size_cells"][0])
	if lj.has("cell_m"):
		cell_m = float(lj["cell_m"])
	return centre - Vector2(cells, cells) * cell_m * 0.5


func build(lab: LabyrinthGen, assets_dir: String, origin_m: Vector2) -> Node3D:
	var lib := PropLibrary.new(assets_dir)
	_placements.clear()
	var node := Node3D.new()
	node.name = "Labyrinth"
	node.position = Vector3(origin_m.x, y_offset, origin_m.y)
	if lab.size == 0:
		stats = {"walls": 0, "floors": 0, "gates": 0, "altar": 0, "missing_models": lib.missing}
		return node
	_seed_base = ("0x" + lab.hash_hex().substr(0, 8)).hex_to_int()
	var counts := {"walls": 0, "floors": 0, "gates": 0, "altar": 0, "shafts": 0, "dressing": 0}
	var n := lab.size
	for y in n:
		for x in n:
			if lab.is_floor(x, y):
				_place_floor(lab, x, y, counts)
			else:
				_place_wall(lab, x, y, counts)
	_place_special(lab, counts)
	for entity in _placements:
		var parts := lib.parts(entity)
		if parts.is_empty():
			continue
		var list: Array = _placements[entity]
		for pi in parts.size():
			var part: Dictionary = parts[pi]
			var mm := MultiMesh.new()
			mm.transform_format = MultiMesh.TRANSFORM_3D
			mm.mesh = part["mesh"]
			mm.instance_count = list.size()
			for i in list.size():
				mm.set_instance_transform(i, (list[i] as Transform3D) * (part["xform"] as Transform3D))
			var mmi := MultiMeshInstance3D.new()
			mmi.name = "%s_%d" % [entity, pi]
			mmi.multimesh = mm
			node.add_child(mmi)
	var altar := OmniLight3D.new()
	altar.name = "AltarLight"
	altar.position = _cell_pos(lab.centre.x, lab.centre.y, 4.5)
	altar.light_color = Color(1.0, 0.7, 0.4)
	altar.omni_range = 18.0
	node.add_child(altar)
	counts["missing_models"] = lib.missing
	counts["kinds"] = _placements.size()
	stats = counts
	return node


# ---------------------------------------------------------------- placement

func _cell_pos(x: int, y: int, h: float = 0.0) -> Vector3:
	return Vector3((x + 0.5) * CELL, h, (y + 0.5) * CELL)


func _add(entity: String, pos: Vector3, yaw: float = 0.0) -> void:
	if not _placements.has(entity):
		_placements[entity] = []
	_placements[entity].append(Transform3D(Basis(Vector3.UP, yaw), pos))


## Deterministic hash of a cell and a salt, 0..2^31-1.
func _h(x: int, y: int, salt: int) -> int:
	var st := [(_seed_base ^ (x * 73856093) ^ (y * 19349663) ^ (salt * 83492791)) + salt]
	LabyrinthGen.splitmix64(st)
	return LabyrinthGen.splitmix64(st) & 0x7FFFFFFF


## Yaw (multiple of 90 degrees) turning a piece with imported connections `base` into `want`.
static func yaw_for(base: Array, want: Array) -> float:
	for k in 4:
		var rot := {}
		for d in base:
			rot[(int(d) - k) & 3] = true
		if rot.size() == want.size() and want.all(func(d): return rot.has(d)):
			return k * PI * 0.5
	return 0.0


func _wall_mask(lab: LabyrinthGen, x: int, y: int) -> Array:
	var out := []
	for d in 4:
		var p: Vector2i = Vector2i(x, y) + DIRS[d]
		if lab.in_bounds(p.x, p.y) and not lab.is_floor(p.x, p.y):
			out.append(d)
	return out


func _place_wall(lab: LabyrinthGen, x: int, y: int, counts: Dictionary) -> void:
	var m := _wall_mask(lab, x, y)
	var pos := _cell_pos(x, y)
	var entity := ""
	var base: Array = []
	match m.size():
		0:
			entity = "labyrinth_pillar_cretan"
		1:
			entity = "labyrinth_wall_end"
			base = BASE_END
		2:
			if (m.has(N) and m.has(S)) or (m.has(E) and m.has(W)):
				base = BASE_STRAIGHT
				var r := _h(x, y, 1) % 100
				entity = "labyrinth_wall_cracked" if r < 8 else ("labyrinth_wall_murals" if r < 20 else "labyrinth_wall")
			else:
				entity = "labyrinth_wall_corner"
				base = BASE_CORNER
		3:
			entity = "labyrinth_wall_tee"
			base = BASE_TEE
		_:
			entity = "labyrinth_wall_cross"
	_add(entity, pos, yaw_for(base, m) if not base.is_empty() else 0.0)
	counts["walls"] += 1


func _place_floor(lab: LabyrinthGen, x: int, y: int, counts: Dictionary) -> void:
	counts["floors"] += 1
	var pos := _cell_pos(x, y)
	var cell := Vector2i(x, y)
	if lab.shafts.has(cell):
		_add("labyrinth_floor_tile", pos)
		_add("labyrinth_stairs_down", pos)
		counts["shafts"] += 1
		return
	var in_chamber := x >= lab.chamber_x0 and x <= lab.chamber_x1 and y >= lab.chamber_y0 and y <= lab.chamber_y1
	if in_chamber:
		var dx := absi(x - lab.centre.x)
		var dy := absi(y - lab.centre.y)
		if dx == 2 and dy == 2:
			_add("labyrinth_floor_tile", pos)
			_add("labyrinth_brazier_large", pos + Vector3(0, FLOOR_TOP, 0), _h(x, y, 2) * 0.001)
			counts["dressing"] += 1
		elif (dx == 2 and dy == 0) or (dx == 0 and dy == 2):
			_add("labyrinth_floor_spiral", pos)
		else:
			_add("labyrinth_floor_tile", pos)
		return
	_add("labyrinth_floor_tile", pos)
	var walls := _wall_mask(lab, x, y)
	# count open neighbours (out of bounds counts as wall)
	var open := 0
	for d in 4:
		var p: Vector2i = cell + DIRS[d]
		if lab.is_floor(p.x, p.y):
			open += 1
	var top := pos + Vector3(0, FLOOR_TOP, 0)
	var r := _h(x, y, 3) % 1000
	if open == 1:  # dead end
		if r < 450:
			_add("labyrinth_bone_pile", top + Vector3((_h(x, y, 4) % 100) * 0.01 - 0.5, 0, (_h(x, y, 5) % 100) * 0.01 - 0.5), _h(x, y, 6) * 0.001)
		elif r < 600:
			_add("labyrinth_skeleton_adventurer", top, _h(x, y, 6) * 0.001)
		elif r < 700:
			_add("labyrinth_sarcophagus_of_fallen", top, (_h(x, y, 7) % 2) * PI * 0.5)
		else:
			_add("labyrinth_rubble_pile", top, _h(x, y, 6) * 0.001)
		counts["dressing"] += 1
	elif not walls.is_empty() and r < 110:  # torch on a post beside a wall
		var d: int = walls[_h(x, y, 8) % walls.size()]
		_add("labyrinth_torch_sconce", top + Vector3(DIRS[d].x, 0, DIRS[d].y) * 1.45)
		counts["dressing"] += 1
	elif r > 975:
		_add("labyrinth_rubble_pile", top, _h(x, y, 6) * 0.001)
		counts["dressing"] += 1


func _place_special(lab: LabyrinthGen, counts: Dictionary) -> void:
	_add("labyrinth_minotaur_throne_altar", _cell_pos(lab.centre.x, lab.centre.y, FLOOR_TOP), PI)
	counts["altar"] = 1
	for g in [lab.gate_n, lab.gate_s]:
		# the gate spans the corridor: along X if the corridor runs N-S
		var yaw := 0.0
		if lab.is_floor(g.x - 1, g.y) and lab.is_floor(g.x + 1, g.y) and not (lab.is_floor(g.x, g.y - 1) and lab.is_floor(g.x, g.y + 1)):
			yaw = PI * 0.5
		_add("labyrinth_gate_bronze", _cell_pos(g.x, g.y, FLOOR_TOP), yaw)
		_add("labyrinth_thread_spool", _cell_pos(g.x, g.y, FLOOR_TOP) + Vector3(1.2, 0, 1.2))
		counts["gates"] += 1
	# doorways into the goal chamber where the approach corridor is one cell wide
	for side in 4:
		var d: Vector2i = DIRS[side]
		var c := lab.centre + d * 3
		if not lab.is_floor(c.x, c.y):
			continue
		var perp: Vector2i = Vector2i(-d.y, d.x)
		if lab.is_floor(c.x + perp.x, c.y + perp.y) or lab.is_floor(c.x - perp.x, c.y - perp.y):
			continue
		_add("labyrinth_doorway", _cell_pos(c.x, c.y, FLOOR_TOP), 0.0 if d.x == 0 else PI * 0.5)
