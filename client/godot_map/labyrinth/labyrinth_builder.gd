class_name LabyrinthBuilder
extends RefCounted
## Lays a FairLabyrinthGen maze out in 4 m cells using the labyrinth_* models from
## assets/manifest.json, one MultiMesh per model part. The result is its own
## layer node, placed under the Knossos region centre at y_offset (default -20 m).
##
## Usage: add_child(LabyrinthBuilder.new().build(lab, "<repo>/assets", LabyrinthBuilder.origin_from_map(map, map_json)))
##
## Walls are 4 x 1 m segments (labyrinth_wall runs along X) laid on the cell edges; a pillar
## caps every lattice vertex a wall touches. Grid y is Godot +Z.

const CELL := 4.0
const Y_OFFSET := -20.0
const FLOOR_TOP := 0.22
const N := 0
const E := 1
const S := 2
const W := 3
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
	var cells := FairLabyrinthGen.SIZE
	var cell_m := CELL
	var lj: Dictionary = map_json.get("labyrinth", {})
	if lj.has("size_cells"):
		cells = int(lj["size_cells"][0])
	if lj.has("cell_m"):
		cell_m = float(lj["cell_m"])
	return centre - Vector2(cells, cells) * cell_m * 0.5


func build(lab: FairLabyrinthGen, assets_dir: String, origin_m: Vector2) -> Node3D:
	var lib := PropLibrary.new(assets_dir)
	_placements.clear()
	var node := Node3D.new()
	node.name = "Labyrinth"
	node.position = Vector3(origin_m.x, y_offset, origin_m.y)
	_seed_base = ("0x" + lab.hash().substr(0, 8)).hex_to_int()
	var counts := {"walls": 0, "floors": 0, "gates": 0, "altar": 0, "shafts": 0, "dressing": 0, "pillars": 0}
	var n := FairLabyrinthGen.SIZE
	var gates := FairLabyrinthGen.gate_cells()
	var post := PackedByteArray()  # lattice vertices (n+1)^2 touched by a wall segment
	post.resize((n + 1) * (n + 1))
	# walls: one segment per closed cell edge (each interior edge once), plus the outer ring
	for y in n:
		for x in n:
			if y == 0 and Vector2i(x, y) != gates[0]:
				_wall(x, y, N, counts, post)
			if y == n - 1 and Vector2i(x, y) != gates[1]:
				_wall(x, y, S, counts, post)
			if x == 0:
				_wall(x, y, W, counts, post)
			if x == n - 1:
				_wall(x, y, E, counts, post)
			if x < n - 1 and not lab.passage(x, y, E):
				_wall(x, y, E, counts, post)
			if y < n - 1 and not lab.passage(x, y, S):
				_wall(x, y, S, counts, post)
	for vy in n + 1:
		for vx in n + 1:
			if post[vy * (n + 1) + vx]:
				_add("labyrinth_pillar_cretan", Vector3(vx * CELL, 0, vy * CELL), _h(vx, vy, 9) * 0.001)
				counts["pillars"] += 1
	for y in n:
		for x in n:
			_place_floor(lab, x, y, counts)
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
	altar.position = _cell_pos(FairLabyrinthGen.CENTRE, FairLabyrinthGen.CENTRE, 4.5)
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
	FairLabyrinthGen.splitmix64(st)
	return FairLabyrinthGen.splitmix64(st) & 0x7FFFFFFF


## A 4 m wall segment (the model is 4 x 1 m along X) on side d of cell (x, y);
## marks its two end vertices for a pillar.
func _wall(x: int, y: int, d: int, counts: Dictionary, post: PackedByteArray) -> void:
	var n := FairLabyrinthGen.SIZE
	var v0: Vector2i
	var v1: Vector2i
	match d:
		N:
			v0 = Vector2i(x, y)
			v1 = Vector2i(x + 1, y)
		S:
			v0 = Vector2i(x, y + 1)
			v1 = Vector2i(x + 1, y + 1)
		W:
			v0 = Vector2i(x, y)
			v1 = Vector2i(x, y + 1)
		_:
			v0 = Vector2i(x + 1, y)
			v1 = Vector2i(x + 1, y + 1)
	post[v0.y * (n + 1) + v0.x] = 1
	post[v1.y * (n + 1) + v1.x] = 1
	var mid := (Vector2(v0) + Vector2(v1)) * 0.5 * CELL
	var r := _h(x, y, 1 + d) % 100
	var entity := "labyrinth_wall_cracked" if r < 8 else ("labyrinth_wall_murals" if r < 20 else "labyrinth_wall")
	_add(entity, Vector3(mid.x, 0, mid.y), 0.0 if v0.y == v1.y else PI * 0.5)
	counts["walls"] += 1


func _place_floor(lab: FairLabyrinthGen, x: int, y: int, counts: Dictionary) -> void:
	counts["floors"] += 1
	var pos := _cell_pos(x, y)
	var cell := Vector2i(x, y)
	var shafts := FairLabyrinthGen.shaft_cells()
	for i in 4:
		if shafts[i] == cell:
			_add("labyrinth_floor_tile", pos)
			if lab.shaft_open[i]:
				_add("labyrinth_stairs_down", pos)
				counts["shafts"] += 1
			return
	if FairLabyrinthGen.in_chamber(x, y):
		var dx := absi(x - FairLabyrinthGen.CENTRE)
		var dy := absi(y - FairLabyrinthGen.CENTRE)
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
	var closed := []
	for d in 4:
		if not lab.passage(x, y, d):
			closed.append(d)
	var top := pos + Vector3(0, FLOOR_TOP, 0)
	var r := _h(x, y, 3) % 1000
	if closed.size() == 3:  # dead end
		if r < 450:
			_add("labyrinth_bone_pile", top + Vector3((_h(x, y, 4) % 100) * 0.01 - 0.5, 0, (_h(x, y, 5) % 100) * 0.01 - 0.5), _h(x, y, 6) * 0.001)
		elif r < 600:
			_add("labyrinth_skeleton_adventurer", top, _h(x, y, 6) * 0.001)
		elif r < 700:
			_add("labyrinth_sarcophagus_of_fallen", top, (_h(x, y, 7) % 2) * PI * 0.5)
		else:
			_add("labyrinth_rubble_pile", top, _h(x, y, 6) * 0.001)
		counts["dressing"] += 1
	elif not closed.is_empty() and r < 110:  # torch on a post beside a wall
		var d: int = closed[_h(x, y, 8) % closed.size()]
		_add("labyrinth_torch_sconce", top + Vector3(DIRS[d].x, 0, DIRS[d].y) * 1.45)
		counts["dressing"] += 1
	elif r > 975:
		_add("labyrinth_rubble_pile", top, _h(x, y, 6) * 0.001)
		counts["dressing"] += 1


func _place_special(_lab: FairLabyrinthGen, counts: Dictionary) -> void:
	var c := FairLabyrinthGen.CENTRE
	_add("labyrinth_minotaur_throne_altar", _cell_pos(c, c, FLOOR_TOP), PI)
	counts["altar"] = 1
	var n := FairLabyrinthGen.SIZE
	var gates := FairLabyrinthGen.gate_cells()
	# gates close the openings in the outer wall: north edge of gates[0], south edge of gates[1]
	for i in 2:
		var g: Vector2i = gates[i]
		var edge := Vector3((g.x + 0.5) * CELL, FLOOR_TOP, (0.0 if i == 0 else float(n)) * CELL)
		_add("labyrinth_gate_bronze", edge)
		_add("labyrinth_thread_spool", _cell_pos(g.x, g.y, FLOOR_TOP) + Vector3(1.2, 0, 1.2))
		counts["gates"] += 1
