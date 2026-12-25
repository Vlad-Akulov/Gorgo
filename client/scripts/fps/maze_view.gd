class_name MazeView
extends Node3D
## The Labyrinth layer, drawn from the kit (assets/models/labyrinth_kit_*.glb) the way docs/labyrinth.md describes:
## wall posts on the 4 m lattice (1 m thick), a floor slab per cell, the chamber slab and four pillars, torches, doors at
## the two gates, a shaft piece where a shaft is open. Everything of one piece is one MultiMesh, so ~3,500 pieces are a
## handful of draw calls. It is a port of tools/labyrinth/place.py (same rules, fed the passage bits the bridge sends in
## its "maze" message, bridge_json.cpp maze_json), plus the surface gates and the "F: enter / leave" prompt.
## The Labyrinth is rooms joined by hallways (world/labyrinth/rooms.h). The hallways move while the hero is elsewhere, and
## each time the bridge sends a new "maze" message the walls are rebuilt. Cells with no passage at all are solid rock.
## Frames: the kit's local frame is x east, z south, origin at the NW corner of the grid; the sim's tile map is that
## frame shifted by 0.5 m (so 1 m tiles line up with the 1 m posts), and the whole layer sits at x >= SHIFT
## (kMazeWorldX in game/include/gorgo/game/sim.h), which is how the server tells layers apart.

const SHIFT := 4096.0
const TILE_OFFSET := 0.5   # map metres = kit metres + this
const REACH := 3.5         # metres: how close a hero must stand to a gate for Use to work (kPortalReachM)
const CELL := 4.0
const FLOOR_TOP := 0.22  # the kit's floor slabs: anything lower is inside them
const N := 1
const E := 2
const S := 4
const W := 8
const OPEN_POST := 16  # the post at this cell's south-east corner is gone (rooms.h kOpenPost)
const KIT := {"labyrinth_kit_end": W, "labyrinth_kit_wall": E | W, "labyrinth_kit_corner": N | E,
	"labyrinth_kit_tjunction": N | E | W, "labyrinth_kit_cross": N | E | S | W}

var portals: Array = []  # [sx, sy, ix, iy] in world metres
var placements: Dictionary = {}  # piece name -> Array[Transform3D] (kit frame), kept for tests
var _prompt: Label
var _gated: Array = []  # the portals the doorways stand at: a fresh map moves them between matches
var _doors: Node3D
var _walls_hex := ""
var _walls := PackedByteArray()
var _size := 0
var _kit: Node3D  # everything that changes when the hallways move
var _exit: Node3D
var _hero_room := Vector2i(-1, -1)
var _shut := false
var _walls_hit: Array = []  # MazeSmash: the wall the Minotaur is at, and the holes he has left
var _rooms: MazeRooms  # what stands on each room's floor and walls: it does not move with the hallways


func _ready() -> void:
	add_to_group("maze_view")
	var layer := CanvasLayer.new()
	add_child(layer)
	_prompt = Label.new()
	_prompt.add_theme_font_size_override("font_size", 28)
	_prompt.add_theme_color_override("font_outline_color", Color(0, 0, 0, 0.9))
	_prompt.add_theme_constant_override("outline_size", 8)
	_prompt.horizontal_alignment = HORIZONTAL_ALIGNMENT_CENTER
	layer.add_child(_prompt)
	_prompt.set_anchors_and_offsets_preset(Control.PRESET_CENTER)
	_prompt.grow_horizontal = Control.GROW_DIRECTION_BOTH  # (the text arrives later: grow from the middle, not rightwards)
	_prompt.position.y -= 110  # above the crosshair: the Spartan's own prompts have the space under it
	_prompt.visible = false


## Builds the scene from a "maze" message, again when its walls differ (the bridge repeats the same one: that does nothing).
func build(m: Dictionary) -> void:
	var size := int(m.get("size", 41))
	var hex := str(m.get("walls", ""))
	var kinds := str(m.get("rooms", ""))
	if _rooms == null or _rooms.kinds != kinds:
		if _rooms != null:
			_rooms.free()
		_rooms = MazeRooms.new()
		add_child(_rooms)
		_rooms.build(kinds)
	if hex == _walls_hex and m.get("portals", []) == _gated:
		return
	if hex.length() != size * size * 2:
		push_warning("maze message has %d wall bytes, wanted %d" % [hex.length() / 2, size * size])
		return
	_walls_hex = hex
	_walls = hex.hex_decode()
	_size = size
	_hear_walls(hex.hex_decode(), size)
	if _kit != null:
		_kit.free()
	_kit = Node3D.new()
	_kit.name = "Kit"
	add_child(_kit)
	portals = m.get("portals", [])
	placements = place(hex.hex_decode(), size, m.get("chamber", [20, 20, 2]), m.get("entrances", []))
	var origin := Transform3D(Basis(), Vector3(SHIFT + TILE_OFFSET, 0, TILE_OFFSET))
	var missing := false
	for piece in placements:
		var entries: Array = Models.meshes(piece)
		if entries.is_empty():
			missing = true
			continue
		var xs: Array = placements[piece]
		for entry in entries:
			var mm := MultiMesh.new()
			mm.transform_format = MultiMesh.TRANSFORM_3D
			mm.mesh = entry["mesh"]
			mm.instance_count = xs.size()
			for i in xs.size():
				mm.set_instance_transform(i, origin * (xs[i] as Transform3D) * (entry["xform"] as Transform3D))
			var inst := MultiMeshInstance3D.new()
			inst.name = piece
			inst.multimesh = mm
			_kit.add_child(inst)
	if missing:
		push_warning("maze: some labyrinth_kit models are missing; run tools/assets/gen_assets.py. Drawing plain blocks instead.")
		_build_blocks(hex.hex_decode(), size)
	_add_ceiling(size)
	_add_hallways(hex.hex_decode(), size)
	if portals == _gated:
		return
	_gated = portals.duplicate(true)
	if _doors != null:
		_doors.free()
	_doors = Node3D.new()
	_doors.name = "Doors"
	add_child(_doors)
	for p in portals:
		_add_gate(Vector3(float(p[0]), 0, float(p[1])))
		_add_mark(Vector3(float(p[2]), FLOOR_TOP + 0.01, float(p[3])))


## A den shuts every hallway into its room (maze_host.h): the grinding of stone is heard when the hero's own room closes
## or opens again.
func _hear_walls(walls: PackedByteArray, size: int) -> void:
	var shut := _hero_room.x >= 0 and room_shut(walls, size, _hero_room.x, _hero_room.y)
	if shut != _shut:
		_shut = shut
		var sfx := get_node_or_null("/root/Sfx")  # (looked up: tool scripts load this class without the autoloads)
		if sfx != null:
			sfx.call("play", "crumble", null, 2.0 if shut else -4.0)


## Whether nothing but open floor lies between two places (world metres).
func sees(a: Vector2, b: Vector2) -> bool:
	var steps := int(a.distance_to(b) / 0.5) + 1
	for i in steps + 1:
		if not open_at(a.lerp(b, float(i) / steps)):
			return false
	return true


## Whether a place (world metres) is floor; everywhere up on the surface counts as open.
func open_at(at: Vector2) -> bool:
	if not inside(at.x):
		return true
	var p := at - Vector2(SHIFT, 0)
	return not _walls.is_empty() and _tile_floor(_walls, _size, int(floor(p.x)), int(floor(p.y)))


## The Minotaur's place, heading (sim radians) and nav.h mode. While he gathers at a wall (4), the far side of it
## (yours) cracks and sheds dust; once it has opened it bursts, and rubble is left in the mouth of the hole.
func minotaur_wall(at: Vector2, heading: float, mode: int) -> void:
	var last: MazeSmash = _walls_hit.back() if not _walls_hit.is_empty() else null
	if last != null and not last.broken:
		if mode != 4 and last.is_open(open_at):
			last.burst()
		elif mode != 4 and mode != 2:  # something stopped him before he set off
			_walls_hit.pop_back()
			last.queue_free()
	elif mode == 4:
		var dir := Vector2(roundf(cos(heading)), roundf(sin(heading)))
		var faces := wall_faces(at, dir)
		if faces.is_empty():
			return
		var smash := MazeSmash.new()
		add_child(smash)
		smash.crack(faces[0], faces[1], dir)
		_walls_hit.append(smash)


## A new Labyrinth has no holes in it yet.
func forget_walls() -> void:
	for w: Node in _walls_hit:
		w.queue_free()
	_walls_hit.clear()


## The two faces (world metres) of the rock ahead of `at` along `dir`: the near one and the one beyond it, or [].
func wall_faces(at: Vector2, dir: Vector2) -> Array:
	var near := Vector2.ZERO
	var rock := false
	for i in range(1, 200):
		var p := at + dir * (i * 0.25)
		var open := open_at(p)
		if not rock and not open:
			rock = true
			near = p
		elif rock and open:
			# (to the tile edge: tiles are 1 m, whole metres in the maze's frame)
			var along := dir.x * (near.x - SHIFT) + dir.y * near.y
			var far_along := dir.x * (p.x - SHIFT) + dir.y * p.y
			return [near + dir * (floorf(along) - along), p + dir * (floorf(far_along) - far_along)]
	return []


static func room_shut(walls: PackedByteArray, size: int, i: int, j: int) -> bool:
	var cx := 2 + 6 * i
	var cy := 2 + 6 * j
	var r := 2 if i == 3 and j == 3 else 1  # the Minotaur's hall is wider than the other rooms
	for side in [[0, -1, N], [1, 0, E], [0, 1, S], [-1, 0, W]]:
		if (int(walls[(cy + r * int(side[1])) * size + cx + r * int(side[0])]) & int(side[2])) != 0:
			return false
	return true


## Kit placements per piece, as Transform3Ds in the kit frame. A port of tools/labyrinth/place.py `place`; `walls` are
## the passage bits (N=1 E=2 S=4 W=8, set = open), `entrances` the entrance cells (gates first, then open shafts).
static func place(walls: PackedByteArray, size: int, chamber: Array, entrances: Array) -> Dictionary:
	var out := {}
	var add := func(piece: String, rot_deg: float, x: float, z: float) -> void:
		if not out.has(piece):
			out[piece] = []
		out[piece].append(Transform3D(Basis(Vector3.UP, deg_to_rad(rot_deg)), Vector3(x, 0, z)))
	var cc := int(chamber[0])
	var r := int(chamber[2])
	var x0 := cc - r
	var x1 := cc + r
	var gates := {}      # cell -> true
	var shafts := {}     # open shaft cells
	for i in entrances.size():
		var c := Vector2i(int(entrances[i][0]), int(entrances[i][1]))
		if i < 2:
			gates[c] = true
		else:
			shafts[c] = true
	var corners := [Vector2i(0, 0), Vector2i(size - 1, 0), Vector2i(size - 1, size - 1), Vector2i(0, size - 1)]
	var floor_at := func(cx: int, cy: int) -> bool:  # part of a room or hallway, not solid rock
		return cx >= 0 and cy >= 0 and cx < size and cy < size and (int(walls[cy * size + cx]) & 15) != 0
	# floors
	for cy in size:
		for cx in size:
			if (cx >= x0 and cx <= x1 and cy >= x0 and cy <= x1) or not floor_at.call(cx, cy):
				continue
			add.call("labyrinth_kit_shaft" if shafts.has(Vector2i(cx, cy)) else "labyrinth_kit_floor", 0.0, CELL * cx + 2.0, CELL * cy + 2.0)
	add.call("labyrinth_kit_chamber_floor", 0.0, CELL * cc + 2.0, CELL * cc + 2.0)
	# doors on the outer wall at the gate cells
	var door_edges := {}
	for g in gates:
		var j := 0 if g.y == 0 else size
		door_edges[Vector2i(j, g.x)] = true
		add.call("labyrinth_kit_door", 0.0, CELL * g.x + 2.0, CELL * j)
	# wall posts on the lattice: wall segments are every closed edge of a floor cell (the rock behind needs no faces)
	var hw := func(j: int, i: int) -> bool:  # wall between lattice (i,j) and (i+1,j)
		if not (floor_at.call(i, j - 1) or floor_at.call(i, j)):
			return false
		return j == 0 or j == size or (int(walls[j * size + i]) & N) == 0
	var vw := func(i: int, j: int) -> bool:  # wall between lattice (i,j) and (i,j+1)
		if not (floor_at.call(i - 1, j) or floor_at.call(i, j)):
			return false
		return i == 0 or i == size or (int(walls[j * size + i]) & W) == 0
	for j in size + 1:
		for i in size + 1:
			var m := 0
			if j > 0 and vw.call(i, j - 1):
				m |= N
			if i < size and hw.call(j, i) and not door_edges.has(Vector2i(j, i)):
				m |= E
			if j < size and vw.call(i, j):
				m |= S
			if i > 0 and hw.call(j, i - 1) and not door_edges.has(Vector2i(j, i - 1)):
				m |= W
			if m != 0:
				var pick := _pick(m)
				add.call(pick[0], pick[1], CELL * i, CELL * j)
			elif i > 0 and j > 0 and i < size and j < size and floor_at.call(i - 1, j - 1) and floor_at.call(i, j) \
					and (int(walls[(j - 1) * size + i - 1]) & OPEN_POST) == 0:
				add.call("labyrinth_kit_pillar", 0.0, CELL * i, CELL * j)  # a free post: it stops you, so it is drawn
	# torches: dead ends, about one corridor cell in ten, and the chamber corners
	var dx := [0, 1, 0, -1]
	var dy := [-1, 0, 1, 0]
	for cy in size:
		for cx in size:
			if cx >= x0 and cx <= x1 and cy >= x0 and cy <= x1:
				continue
			var cell := Vector2i(cx, cy)
			if gates.has(cell) or shafts.has(cell) or cell in corners:
				continue
			var mk := int(walls[cy * size + cx]) & 15
			var deg := (mk & 1) + ((mk >> 1) & 1) + ((mk >> 2) & 1) + ((mk >> 3) & 1)
			# every room is lit from two opposite corners (rooms stand 6 cells apart from cell 2)
			var room_corner: bool = deg == 2 and ((cx % 6 == 1 and cy % 6 == 1) or (cx % 6 == 3 and cy % 6 == 3))
			if not (deg == 1 or room_corner or (deg == 2 and _hash32(cx, cy) % 10 == 0)):
				continue
			var d := 0
			if deg == 2:
				var closed: Array = []
				for k in 4:
					if (mk & (1 << k)) == 0:
						closed.append(k)
				d = closed[_hash32(cx, cy) % closed.size()]
			else:
				for k in 4:
					if (mk & (1 << k)) != 0:
						d = k ^ 2
						break
			add.call("labyrinth_kit_torch", 0.0, CELL * cx + 2.0 + 1.2 * dx[d], CELL * cy + 2.0 + 1.2 * dy[d])
	for c in [Vector2i(x0, x0), Vector2i(x1, x0), Vector2i(x0, x1), Vector2i(x1, x1)]:
		var sx := 1 if c.x == x0 else -1
		var sy := 1 if c.y == x0 else -1
		add.call("labyrinth_kit_torch", 0.0, CELL * c.x + 2.0 - 1.4 * sx, CELL * c.y + 2.0 - 1.4 * sy)
	return out


static func _rot_mask(mask: int, k: int) -> int:
	var out := 0
	for i in 4:
		if (mask & (1 << i)) != 0:
			out |= 1 << posmod(i - k, 4)
	return out


## [kit piece name, rotation in degrees about +Y] for a non-zero wall-arm mask.
static func _pick(mask: int) -> Array:
	for name in KIT:
		for k in 4:
			if _rot_mask(int(KIT[name]), k) == mask:
				return [name, 90.0 * k]
	return ["labyrinth_kit_cross", 0.0]


## The same small integer hash as place.py (32-bit wrap), so torches land on the same cells.
static func _hash32(a: int, b: int) -> int:
	var x := (a * 0x9E3779B1 + b * 0x85EBCA6B + 0x27D4EB2F) & 0xFFFFFFFF
	x ^= x >> 15
	x = (x * 0x2C1B3C6D) & 0xFFFFFFFF
	x ^= x >> 12
	return x


## Last resort when the kit models are not on disk: the sim's tile map as plain 1 m blocks.
func _build_blocks(walls: PackedByteArray, size: int) -> void:
	var tiles := size * 4 + 1
	var solid: Array[Vector2i] = []
	for ty in tiles:
		for tx in tiles:
			if not _tile_floor(walls, size, tx, ty):
				solid.append(Vector2i(tx, ty))
	var box := BoxMesh.new()
	box.size = Vector3(1, 5, 1)
	var mm := MultiMesh.new()
	mm.transform_format = MultiMesh.TRANSFORM_3D
	mm.mesh = box
	mm.instance_count = solid.size()
	for i in solid.size():
		mm.set_instance_transform(i, Transform3D(Basis(), Vector3(SHIFT + solid[i].x + 0.5, 2.5, solid[i].y + 0.5)))
	var mat := StandardMaterial3D.new()
	mat.albedo_color = Color(0.46, 0.4, 0.33)
	var inst := MultiMeshInstance3D.new()
	inst.name = "Blocks"
	inst.multimesh = mm
	inst.material_override = mat
	_kit.add_child(inst)
	var floor_mesh := PlaneMesh.new()
	floor_mesh.size = Vector2(tiles, tiles)
	var fl := MeshInstance3D.new()
	fl.mesh = floor_mesh
	fl.position = Vector3(SHIFT + tiles / 2.0, 0, tiles / 2.0)
	var fm := StandardMaterial3D.new()
	fm.albedo_color = Color(0.3, 0.27, 0.23)
	fl.material_override = fm
	_kit.add_child(fl)


## The sim's tile map (1 m tiles; game/src/maze_host.cpp build_maze_map): cell floors are 3 x 3 tiles, an open passage the
## 3 tiles of the lattice line between two cells.
static func _tile_floor(walls: PackedByteArray, size: int, tx: int, ty: int) -> bool:
	var mx := tx % 4
	var my := ty % 4
	var cx := tx / 4
	var cy := ty / 4
	if mx != 0 and my != 0:
		return cx < size and cy < size and (int(walls[cy * size + cx]) & 15) != 0
	if mx == 0 and my == 0:
		return cx >= 1 and cy >= 1 and cx <= size and cy <= size and (int(walls[(cy - 1) * size + cx - 1]) & OPEN_POST) != 0
	if mx == 0:  # on a vertical lattice line: open if the cell to the west has an E passage
		return cx >= 1 and cx < size and cy < size and (int(walls[cy * size + cx - 1]) & E) != 0
	return cy >= 1 and cy < size and cx < size and (int(walls[(cy - 1) * size + cx]) & S) != 0


## Whether a cell belongs to one of the rooms (3 x 3 cells every 6, the middle one 5 x 5).
static func in_room(cx: int, cy: int) -> bool:
	var i := clampi((cx + 1) / 6, 0, 6)
	var j := clampi((cy + 1) / 6, 0, 6)
	var r := 2 if i == 3 and j == 3 else 1
	return absi(cx - (2 + 6 * i)) <= r and absi(cy - (2 + 6 * j)) <= r


## The hallways are roofed with timber: a beam across every cell, and a deep bronze-studded lintel over each mouth where
## one opens into a room. All of it is overhead.
func _add_hallways(walls: PackedByteArray, size: int) -> void:
	var beams: Array[Transform3D] = []
	var lintels: Array[Transform3D] = []
	var studs: Array[Transform3D] = []
	for cy in size:
		for cx in size:
			var open := int(walls[cy * size + cx]) & 15
			if open == 0 or in_room(cx, cy):
				continue
			var at := Vector3(SHIFT + TILE_OFFSET + CELL * cx + 2.0, 0, TILE_OFFSET + CELL * cy + 2.0)
			var east_west := open & (E | W) != 0
			var across := Basis() if not east_west else Basis(Vector3.UP, PI * 0.5)
			beams.append(Transform3D(across, at + Vector3(0, 4.55, 0)))
			for side in [[1, 0], [-1, 0], [0, 1], [0, -1]]:
				if not in_room(cx + side[0], cy + side[1]) or (int(walls[cy * size + cx]) & _bit(side[0], side[1])) == 0:
					continue
				var mouth := at + Vector3(side[0], 0, side[1]) * 2.0
				var face := Basis() if side[0] == 0 else Basis(Vector3.UP, PI * 0.5)
				lintels.append(Transform3D(face, mouth + Vector3(0, 4.2, 0)))
				for k in [-1.0, -0.5, 0.0, 0.5, 1.0]:
					for f in [-0.56, 0.56]:
						studs.append(Transform3D(Basis(), mouth + face * Vector3(k, 0, f) + Vector3(0, 4.2, 0)))
	var beam := BoxMesh.new()
	beam.size = Vector3(3.2, 0.3, 0.35)
	_scatter_mesh(beam, beams, Color(0.3, 0.18, 0.09))
	var lintel := BoxMesh.new()
	lintel.size = Vector3(3.2, 1.1, 1.05)
	_scatter_mesh(lintel, lintels, Color(0.55, 0.2, 0.13))
	var stud := SphereMesh.new()
	stud.radius = 0.11
	stud.height = 0.22
	stud.radial_segments = 8
	stud.rings = 4
	_scatter_mesh(stud, studs, Color(0.95, 0.72, 0.3))


static func _bit(dx: int, dy: int) -> int:
	return E if dx > 0 else (W if dx < 0 else (S if dy > 0 else N))


func _scatter_mesh(mesh: Mesh, at: Array[Transform3D], color: Color) -> void:
	if at.is_empty():
		return
	var mm := MultiMesh.new()
	mm.transform_format = MultiMesh.TRANSFORM_3D
	mm.mesh = mesh
	mm.instance_count = at.size()
	for i in at.size():
		mm.set_instance_transform(i, at[i])
	var inst := MultiMeshInstance3D.new()
	inst.multimesh = mm
	var m := StandardMaterial3D.new()
	m.albedo_color = color
	m.roughness = 0.85
	m.emission_enabled = true
	m.emission = color
	m.emission_energy_multiplier = 0.08
	inst.material_override = m
	_kit.add_child(inst)


func _add_ceiling(size: int) -> void:
	var extent := float(size) * CELL + 1.0
	var pm := PlaneMesh.new()
	pm.size = Vector2(extent, extent)
	var ceil_inst := MeshInstance3D.new()
	ceil_inst.name = "Ceiling"
	ceil_inst.mesh = pm
	ceil_inst.position = Vector3(SHIFT + extent / 2.0, 5.0, extent / 2.0)
	ceil_inst.rotation.x = PI  # faces down
	var m := StandardMaterial3D.new()
	m.albedo_color = Color(0.16, 0.14, 0.12)
	ceil_inst.material_override = m
	_kit.add_child(ceil_inst)


## An entrance inside the maze: a glowing disc on the floor of the entrance cell.
func _add_mark(at: Vector3) -> void:
	var disc := MeshInstance3D.new()
	var cm := CylinderMesh.new()
	cm.top_radius = 0.9
	cm.bottom_radius = 0.9
	cm.height = 0.02
	disc.mesh = cm
	disc.position = at
	var m := StandardMaterial3D.new()
	m.albedo_color = Color(0.9, 0.6, 0.2)
	m.emission_enabled = true
	m.emission = Color(0.9, 0.55, 0.15)
	m.emission_energy_multiplier = 0.8
	disc.material_override = m
	_doors.add_child(disc)


## The doors up on the surface stand on the ground, which may be a hill, and which the Gods may reshape.
func settle_gates(ground: Callable) -> void:
	if _doors == null:
		return
	for g: Node3D in _doors.get_children():
		if not inside(g.position.x):
			g.position.y = ground.call(g.position.x, g.position.z)


## A gate on the surface: the kit's door piece (a bronze gate) when it is there, else two pillars and a lintel.
func _add_gate(at: Vector3) -> void:
	var g: Node3D = Models.instance("labyrinth_gate_bronze")
	if g == null:
		g = Node3D.new()
		var stone := StandardMaterial3D.new()
		stone.albedo_color = Color(0.62, 0.58, 0.5)
		for dx in [-1.6, 1.6]:
			var pillar := MeshInstance3D.new()
			var pm := BoxMesh.new()
			pm.size = Vector3(0.7, 3.6, 0.7)
			pillar.mesh = pm
			pillar.position = Vector3(dx, 1.8, 0)
			pillar.material_override = stone
			g.add_child(pillar)
		var lintel := MeshInstance3D.new()
		var lm := BoxMesh.new()
		lm.size = Vector3(4.0, 0.6, 0.8)
		lintel.mesh = lm
		lintel.position = Vector3(0, 3.9, 0)
		lintel.material_override = stone
		g.add_child(lintel)
	g.position = at
	var light := OmniLight3D.new()
	light.position = Vector3(0, 2.2, 1.0)
	light.omni_range = 9.0
	light.light_color = Color(1.0, 0.7, 0.35)
	light.light_energy = 1.0
	g.add_child(light)
	_doors.add_child(g)


## The way out: a ring of light on the floor of its room, with the prize heaped in it. `at` in world metres.
func set_exit(at: Vector3, open: bool) -> void:
	if _exit == null:
		_exit = Node3D.new()
		var gold := StandardMaterial3D.new()
		gold.albedo_color = Color(1.0, 0.78, 0.2)
		gold.metallic = 0.8
		gold.roughness = 0.35
		gold.emission_enabled = true
		gold.emission = Color(0.5, 0.35, 0.05)
		var ring := MeshInstance3D.new()
		var tm := TorusMesh.new()
		tm.inner_radius = 2.6
		tm.outer_radius = 3.0
		ring.mesh = tm
		var glow := StandardMaterial3D.new()
		glow.albedo_color = Color(0.4, 1.0, 0.6)
		glow.emission_enabled = true
		glow.emission = Color(0.3, 1.0, 0.55)
		ring.material_override = glow
		ring.scale.y = 0.6
		ring.position.y = FLOOR_TOP + 0.05
		_exit.add_child(ring)
		for k in 7:
			var piece := MeshInstance3D.new()
			var box := BoxMesh.new()
			box.size = Vector3.ONE * (0.45 if k == 0 else 0.28)
			piece.mesh = box
			piece.material_override = gold
			piece.position = Vector3(cos(k * 1.05) * 0.55, FLOOR_TOP + box.size.y / 2.0, sin(k * 1.05) * 0.55) if k > 0 else Vector3(0, FLOOR_TOP + 0.22, 0)
			piece.rotation.y = k * 0.7
			_exit.add_child(piece)
		# daylight falling from a hole in the roof: this is the way up
		var sky := MeshInstance3D.new()
		var hole := CylinderMesh.new()
		hole.top_radius = 2.2
		hole.bottom_radius = 2.2
		hole.height = 0.02
		sky.mesh = hole
		sky.position.y = 4.97
		sky.material_override = _glow(Color(0.95, 0.93, 0.8))
		_exit.add_child(sky)
		for r in [Vector2(2.2, 2.9), Vector2(1.1, 1.4)]:
			var shaft := MeshInstance3D.new()
			var sm := CylinderMesh.new()
			sm.top_radius = r.x
			sm.bottom_radius = r.y
			sm.height = 5.0
			sm.cap_top = false
			sm.cap_bottom = false
			shaft.mesh = sm
			shaft.position.y = 2.5
			var haze := StandardMaterial3D.new()
			haze.albedo_color = Color(1.0, 0.95, 0.7, 0.11)
			haze.transparency = BaseMaterial3D.TRANSPARENCY_ALPHA
			haze.shading_mode = BaseMaterial3D.SHADING_MODE_UNSHADED
			haze.cull_mode = BaseMaterial3D.CULL_DISABLED
			shaft.material_override = haze
			_exit.add_child(shaft)
		var light := OmniLight3D.new()
		light.position.y = 2.5
		light.omni_range = 11.0
		light.light_color = Color(0.5, 1.0, 0.65)
		light.light_energy = 2.0
		_exit.add_child(light)
		add_child(_exit)
	_exit.position = at
	_exit.visible = open


## A shrine room's altar: a rune ring flat on the floor (nothing to walk into) with a column of light; dark while resting.
static func make_altar() -> Node3D:
	var root := Node3D.new()
	var glow := _glow(Color(0.45, 0.75, 1.0))
	for r in [1.0, 2.2]:
		var ring := MeshInstance3D.new()
		var tm := TorusMesh.new()
		tm.inner_radius = r - 0.18
		tm.outer_radius = r
		ring.mesh = tm
		ring.scale.y = 0.5
		ring.position.y = FLOOR_TOP + 0.03
		ring.material_override = glow
		root.add_child(ring)
	var lit := Node3D.new()
	lit.name = "Lit"
	var beam := MeshInstance3D.new()
	var cm := CylinderMesh.new()
	cm.top_radius = 0.5
	cm.bottom_radius = 0.9
	cm.height = 5.0
	cm.cap_top = false
	cm.cap_bottom = false
	beam.mesh = cm
	beam.position.y = 2.5
	var soft := StandardMaterial3D.new()
	soft.albedo_color = Color(0.45, 0.75, 1.0, 0.22)
	soft.transparency = BaseMaterial3D.TRANSPARENCY_ALPHA
	soft.shading_mode = BaseMaterial3D.SHADING_MODE_UNSHADED
	soft.cull_mode = BaseMaterial3D.CULL_DISABLED
	beam.material_override = soft
	lit.add_child(beam)
	var light := OmniLight3D.new()
	light.position.y = 2.5
	light.omni_range = 10.0
	light.light_color = Color(0.5, 0.75, 1.0)
	light.light_energy = 2.0
	lit.add_child(light)
	root.add_child(lit)
	return root


## A treasure room's hoard: a chest thrown open on a heap of gold, gone once a hero walks up to it.
static func make_hoard() -> Node3D:
	var root := Node3D.new()
	var gold := _metal(Color(1.0, 0.76, 0.22), Color(0.4, 0.26, 0.03))
	var bronze := _metal(Color(0.72, 0.46, 0.22), Color(0.1, 0.05, 0.01))
	var clay := _metal(Color(0.66, 0.3, 0.14), Color(0.07, 0.02, 0.0))
	clay.metallic = 0.0
	var wood := _metal(Color(0.36, 0.19, 0.09), Color.BLACK)
	wood.metallic = 0.0
	var rng := RandomNumberGenerator.new()
	rng.seed = 91
	var mound := SphereMesh.new()
	mound.radius = 1.0
	mound.height = 1.0
	mound.is_hemisphere = false
	_piece(root, mound, gold, Vector3(0, FLOOR_TOP - 0.12, 0.1), Vector3.ZERO, Vector3(1.25, 0.8, 1.05))
	var coin := CylinderMesh.new()
	coin.top_radius = 0.13
	coin.bottom_radius = 0.13
	coin.height = 0.035
	coin.radial_segments = 10
	for k in 140:
		var a := rng.randf() * TAU
		var far := sqrt(rng.randf()) * 1.9
		var up := maxf(0.0, 0.34 * (1.0 - far / 1.2))  # they ride up the mound
		_piece(root, coin, gold, Vector3(cos(a) * far, FLOOR_TOP + 0.03 + up + rng.randf() * 0.03, sin(a) * far + 0.1),
			Vector3(rng.randf_range(-0.5, 0.5), a, rng.randf_range(-0.5, 0.5)))
	var box := BoxMesh.new()
	box.size = Vector3(1.3, 0.6, 0.75)
	_piece(root, box, wood, Vector3(0, FLOOR_TOP + 0.42, -0.35))
	var band := BoxMesh.new()
	band.size = Vector3(0.1, 0.63, 0.78)
	for x in [-0.48, 0.0, 0.48]:
		_piece(root, band, bronze, Vector3(x, FLOOR_TOP + 0.42, -0.35))
	var lid := CylinderMesh.new()
	lid.top_radius = 0.38
	lid.bottom_radius = 0.38
	lid.height = 1.3
	_piece(root, lid, wood, Vector3(0, FLOOR_TOP + 1.0, -0.82), Vector3(0, 0, PI * 0.5), Vector3(1.0, 1.0, 0.45))
	var heap := SphereMesh.new()
	heap.radius = 0.5
	heap.height = 0.5
	_piece(root, heap, gold, Vector3(0, FLOOR_TOP + 0.72, -0.35), Vector3.ZERO, Vector3(1.15, 0.8, 0.65))
	var bar := BoxMesh.new()
	bar.size = Vector3(0.46, 0.13, 0.2)
	for k in 6:  # ingots, stacked three, two and one
		var row := 0 if k < 3 else (1 if k < 5 else 2)
		var along := [0.0, 0.23, 0.46, 0.115, 0.345, 0.23][k] as float
		_piece(root, bar, gold, Vector3(1.15, FLOOR_TOP + 0.07 + row * 0.14, 0.35 + along), Vector3(0, 0.1 * (k % 3), 0))
	var shield := CylinderMesh.new()
	shield.top_radius = 0.55
	shield.bottom_radius = 0.55
	shield.height = 0.07
	_piece(root, shield, bronze, Vector3(-1.05, FLOOR_TOP + 0.45, -0.1), Vector3(PI * 0.5 - 0.4, 0.5, 0))
	var boss := SphereMesh.new()
	boss.radius = 0.16
	boss.height = 0.22
	_piece(root, boss, gold, Vector3(-1.02, FLOOR_TOP + 0.48, -0.03))
	for at in [Vector3(-1.2, 0, 0.75), Vector3(0.95, 0, -0.75)]:  # amphorae
		var belly := SphereMesh.new()
		belly.radius = 0.28
		belly.height = 0.7
		_piece(root, belly, clay, at + Vector3(0, FLOOR_TOP + 0.34, 0))
		var neck := CylinderMesh.new()
		neck.top_radius = 0.13
		neck.bottom_radius = 0.08
		neck.height = 0.32
		_piece(root, neck, clay, at + Vector3(0, FLOOR_TOP + 0.8, 0))
	var gem := SphereMesh.new()
	gem.radius = 0.09
	gem.height = 0.16
	gem.radial_segments = 5
	gem.rings = 2
	var reds := _glow(Color(0.85, 0.12, 0.15))
	var blues := _glow(Color(0.2, 0.55, 0.9))
	for k in 9:
		var a := k * 2.4
		_piece(root, gem, reds if k % 2 == 0 else blues, Vector3(cos(a) * 0.75, FLOOR_TOP + 0.2 + 0.12 * (k % 2), sin(a) * 0.6 + 0.25))
	var light := OmniLight3D.new()
	light.position.y = 1.8
	light.omni_range = 7.0
	light.light_color = Color(1.0, 0.8, 0.35)
	root.add_child(light)
	merge_still(root)
	return root


## Joins the still pieces under `root` into one mesh per material: a hoard of 170 coins and pots, each its own draw
## call, becomes a handful. Only for things that never move on their own (the whole may still be hidden).
static func merge_still(root: Node3D) -> void:
	var tools := {}  # [material, shadow] -> SurfaceTool
	var gone: Array = []
	var stack: Array = []
	for child in root.get_children():
		stack.append([child, Transform3D.IDENTITY])
	while not stack.is_empty():
		var item: Array = stack.pop_back()
		var node: Node = item[0]
		if not (node is Node3D) or not (node as Node3D).visible or node.name in ["Lit", "Glow"]:
			continue
		var xf: Transform3D = (item[1] as Transform3D) * (node as Node3D).transform
		for child in node.get_children():
			stack.append([child, xf])
		if not (node is MeshInstance3D) or (node as MeshInstance3D).mesh == null or node.get_child_count() > 0:
			continue
		var mi := node as MeshInstance3D
		for s in mi.mesh.get_surface_count():
			var material: Material = mi.material_override if mi.material_override else mi.get_active_material(s)
			var key := [material, mi.cast_shadow]
			if not tools.has(key):
				tools[key] = SurfaceTool.new()
			(tools[key] as SurfaceTool).append_from(mi.mesh, s, xf)
		gone.append(mi)
	for mi: Node in gone:
		mi.get_parent().remove_child(mi)
		mi.free()
	for key: Array in tools:
		var joined := MeshInstance3D.new()
		joined.mesh = (tools[key] as SurfaceTool).commit()
		joined.material_override = key[0]
		joined.cast_shadow = key[1]
		root.add_child(joined)


static func _metal(albedo: Color, emission: Color) -> StandardMaterial3D:
	var m := StandardMaterial3D.new()
	m.albedo_color = albedo
	m.metallic = 0.7
	m.roughness = 0.38
	m.emission_enabled = emission != Color.BLACK
	m.emission = emission
	return m


static func _piece(root: Node3D, mesh: Mesh, mat: Material, at: Vector3, turn := Vector3.ZERO, size := Vector3.ONE) -> void:
	var mi := MeshInstance3D.new()
	mi.mesh = mesh
	mi.material_override = mat
	mi.position = at
	mi.rotation = turn
	mi.scale = size
	mi.visibility_range_end = 60.0
	root.add_child(mi)


static func _glow(c: Color) -> StandardMaterial3D:
	var m := StandardMaterial3D.new()
	m.albedo_color = c
	m.emission_enabled = true
	m.emission = c
	return m


## True when a world x is inside the maze layer.
static func inside(x: float) -> bool:
	return x >= SHIFT * 0.5


func update_traps(objectives: Array) -> void:
	if _rooms != null:
		_rooms.update_traps(objectives)
		_rooms.update_plates(objectives)


## The nearest gate the hero (world metres x, y) can use, as {"inside": bool}, or {} when none is in reach. Also shows
## the prompt.
func update_hero(x: float, y: float, show: bool, barred_s: int = 0) -> Dictionary:
	var here := inside(x)
	var best := {}
	var best_d := REACH
	for p in portals:
		var d := Vector2(x - float(p[2] if here else p[0]), y - float(p[3] if here else p[1])).length()
		if d <= best_d:
			best_d = d
			best = {"inside": here}
	_hero_room = Vector2i(clampi(roundi((x - SHIFT - 10.5) / 24.0), 0, 6), clampi(roundi((y - 10.5) / 24.0), 0, 6)) if here else Vector2i(-1, -1)
	if _rooms != null:
		_rooms.light_near(Vector3(x, 0, y))
	var text := ""
	if not best.is_empty():
		var gold := _rooms != null and _rooms.carries_gold
		if here:
			text = "F   leave the Labyrinth (the king's gold stays behind)" if gold else "F   leave the Labyrinth"
		else:
			text = "The door is barred: %d s" % barred_s if barred_s > 0 else "F   enter the Labyrinth (the Minotaur hunts here)"
	elif here and _rooms != null:
		text = _rooms.prompt_at(x, y)
	_prompt.visible = show and text != ""
	if _prompt.visible:
		_prompt.text = text
	return best
