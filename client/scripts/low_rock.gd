class_name LowRock
## The mountains as the views from above draw them (MapView.low_relief): low weathered rock whose outline wanders off
## the tile grid, with broken ridges, moss creeping in and scree along the foot, so that nothing hides behind it. Only
## drawing: what blocks is still the mountain tiles, and the drawn edge stays within about a metre of their line.

const STEP_M := 0.8      # the spacing of the surface's points
const REACH_M := 2.3     # how far round a point the blocked ground is weighed: rounds off corners and stairs
const CHUNK := 8         # tiles to a side of one piece: only those the Gods have changed are made again
const STONE_A := Color("988c6c")
const STONE_B := Color("afa27f")
const STONE_HIGH := Color("cabd99")
const STONE_FOOT := Color("776e4f")
const MOSS := Color("75864a")

static func _noise(seed_: int, freq: float) -> FastNoiseLite:
	var n := FastNoiseLite.new()
	n.seed = seed_
	n.noise_type = FastNoiseLite.TYPE_SIMPLEX_SMOOTH
	n.frequency = freq
	n.fractal_octaves = 2
	return n

static func build(mv: Node3D) -> Node3D:
	var root := Node3D.new()
	root.name = "Cliffs"
	var kept: Dictionary = mv.get_meta("low_rock", {})
	var now := {}
	for cy in ceili(float(mv.height) / CHUNK):
		for cx in ceili(float(mv.width) / CHUNK):
			# All that a piece is made from: which tiles just round it are mountain, and the lie of the ground there, to
			# the half metre. A fire burns the forest at a mountain's foot without making the rock again (that takes long).
			var key := "%d,%d:" % [cx, cy]
			var rock := false
			for ty in range(maxi(0, cy * CHUNK - 2), mini(mv.height, (cy + 1) * CHUNK + 2)):
				for tx in range(maxi(0, cx * CHUNK - 2), mini(mv.width, (cx + 1) * CHUNK + 2)):
					var high: bool = mv._kind(tx, ty) == "mountain"
					rock = rock or high
					key += "^" if high else str(int(round(mv.height_at((tx + 0.5) * mv.tile_size, (ty + 0.5) * mv.tile_size) * 2.0)))
			if not rock:
				continue
			# meshes are kept, not nodes: the old nodes are freed with the old ground
			var piece: Array = kept[key] if kept.has(key) else _piece(mv, Rect2i(cx * CHUNK, cy * CHUNK, CHUNK, CHUNK).intersection(Rect2i(0, 0, mv.width, mv.height)))
			now[key] = piece
			for part: Resource in piece:
				if part is MultiMesh:
					var mmi := MultiMeshInstance3D.new()
					mmi.multimesh = part
					root.add_child(mmi)
				else:
					var mi := MeshInstance3D.new()
					mi.mesh = part
					root.add_child(mi)
	mv.set_meta("low_rock", now)
	return root

## The rock over one square of tiles: its surface mesh and its loose stones.
static func _piece(mv: Node3D, tiles: Rect2i) -> Array:
	var parts := []
	var edge := _noise(11, 0.27)
	var ridge := _noise(23, 0.075)
	ridge.fractal_octaves = 2
	ridge.domain_warp_enabled = true  # bent and branching, not loops of one width
	ridge.domain_warp_amplitude = 9.0
	ridge.domain_warp_frequency = 0.09
	var mound := _noise(41, 0.06)
	mound.fractal_octaves = 4
	var broken := _noise(67, 0.05)
	var tone := _noise(37, 0.05)
	var moss := _noise(53, 0.11)
	var mat := StandardMaterial3D.new()
	mat.vertex_color_use_as_albedo = true
	mat.roughness = 1.0
	var cs: float = mv.tile_size
	var sub := maxi(1, int(round(cs / STEP_M)))
	var step := cs / sub
	var rock := PackedByteArray()
	rock.resize(mv.width * mv.height)
	for ty in mv.height:
		for tx in mv.width:
			rock[ty * mv.width + tx] = 1 if mv._kind(tx, ty) == "mountain" else 0
	var w: int = mv.width
	var h: int = mv.height
	var solid := func(x: float, z: float) -> float:
		var tx := clampi(int(floor(x / cs)), 0, w - 1)
		var ty := clampi(int(floor(z / cs)), 0, h - 1)
		return float(rock[ty * w + tx])
	var ring: Array[Vector2] = []
	for i in 8:
		ring.append(Vector2.from_angle(TAU * i / 8.0) * REACH_M)
	var points := {}  # fine grid corner -> [how far inside the outline, position, colour]
	var at := func(i: int, j: int) -> Array:
		var key := Vector2i(i, j)
		if points.has(key):
			return points[key]
		var x := i * step
		var z := j * step
		var near: float = solid.call(x, z)
		for o in ring:
			near += solid.call(x + o.x, z + o.y)
		near /= 9.0
		# the outline wanders, but never so far in that it opens holes in the middle of a mountain
		var bite := edge.get_noise_2d(x, z)
		bite *= 1.25 if bite < 0.0 else 0.6  # bays bite well in; spurs barely step out
		var f := near - 0.5 + bite * clampf((1.0 - near) * 2.0, 0.0, 1.0)
		var lift := 0.0
		var col := STONE_A
		if near > 0.0:
			# broken ridges: creases where the noise crosses zero
			var crest := pow(1.0 - absf(ridge.get_noise_2d(x, z)), 4.0) * clampf(broken.get_noise_2d(x, z) * 2.5 + 0.25, 0.0, 1.0)
			var swell := clampf(mound.get_noise_2d(x, z) * 1.3 + 0.5, 0.0, 1.0)
			var inside := clampf(f / 0.4, 0.0, 1.0)
			lift = 0.1 + 0.3 * smoothstep(0.0, 0.6, inside) + (1.2 * swell + 0.7 * crest) * inside
			col = STONE_A.lerp(STONE_B, clampf(tone.get_noise_2d(x, z) * 0.9 + swell - 0.0, 0.0, 1.0))
			col = col.lerp(STONE_HIGH, clampf(crest * inside * 1.5 - 0.5, 0.0, 1.0))
			col = col.lerp(STONE_FOOT, clampf(1.0 - f / 0.12, 0.0, 1.0) * 0.8)
			var green := clampf((moss.get_noise_2d(x, z) + 0.05) * 3.5, 0.0, 1.0) * (1.0 - 0.45 * inside) * (1.0 - crest)
			col = col.lerp(MOSS, green * 0.85)
		var p := [f, Vector3(x, mv.height_at(x, z) + lift, z), col]
		points[key] = p
		return p
	var c := [PackedVector3Array(), PackedVector3Array(), PackedColorArray()]  # corners, normals, colours
	for ty in range(tiles.position.y, tiles.end.y):
		for tx in range(tiles.position.x, tiles.end.x):
			if rock[ty * w + tx] == 0:
				continue
			for sj in sub:
				for si in sub:
					var i := tx * sub + si
					var j := ty * sub + sj
					var quad := [at.call(i, j), at.call(i + 1, j), at.call(i + 1, j + 1), at.call(i, j + 1)]
					# the part of this little square that lies inside the outline
					var poly: Array = []
					for k in 4:
						var a: Array = quad[k]
						var b: Array = quad[(k + 1) % 4]
						if a[0] > 0.0:
							poly.append(a)
						if (a[0] > 0.0) != (b[0] > 0.0):
							var t: float = a[0] / (a[0] - b[0])
							var cut: Vector3 = (a[1] as Vector3).lerp(b[1], t)
							cut.y = mv.height_at(cut.x, cut.z) + 0.05
							poly.append([0.0, cut, (a[2] as Color).lerp(b[2], t).lerp(STONE_FOOT, 0.6)])
					for k in range(1, poly.size() - 1):
						var tri := [poly[0], poly[k], poly[k + 1]]
						var n: Vector3 = ((tri[2][1] - tri[0][1]) as Vector3).cross(tri[1][1] - tri[0][1]).normalized()
						if n.y < 0:
							n = -n
						var flat: Color = ((tri[0][2] as Color) + (tri[1][2] as Color) + (tri[2][2] as Color)) / 3.0
						for v: Array in tri:
							c[0].append(v[1])
							c[1].append(n)
							c[2].append((v[2] as Color).lerp(flat, 0.6))
	if c[0].is_empty():
		return parts
	var arrays := []
	arrays.resize(Mesh.ARRAY_MAX)
	arrays[Mesh.ARRAY_VERTEX] = c[0]
	arrays[Mesh.ARRAY_NORMAL] = c[1]
	arrays[Mesh.ARRAY_COLOR] = c[2]
	var mesh := ArrayMesh.new()
	mesh.add_surface_from_arrays(Mesh.PRIMITIVE_TRIANGLES, arrays)
	mesh.surface_set_material(0, mat)
	parts.append(mesh)
	var surface := func(p: Vector2) -> float:
		var q: Array = at.call(int(round(p.x / step)), int(round(p.y / step)))
		return (q[1] as Vector3).y if q[0] > 0.0 else mv.height_at(p.x, p.y)
	_scree(parts, mv, tiles, rock, mat, surface)
	return parts

## A rounded, irregular lump of stone, a metre or so across.
static func _lump(seed_: int) -> ArrayMesh:
	var rng := RandomNumberGenerator.new()
	rng.seed = seed_
	var ball := SphereMesh.new()
	ball.radius = 0.5
	ball.height = 1.0
	ball.radial_segments = 7
	ball.rings = 4
	var a := ball.get_mesh_arrays()
	var verts: PackedVector3Array = a[Mesh.ARRAY_VERTEX]
	var index: PackedInt32Array = a[Mesh.ARRAY_INDEX]
	var moved := {}
	var st := SurfaceTool.new()
	st.begin(Mesh.PRIMITIVE_TRIANGLES)
	st.set_smooth_group(-1)
	for i in index:
		var key := Vector3i((verts[i] * 100.0).round())
		if not moved.has(key):
			moved[key] = verts[i] * rng.randf_range(0.7, 1.35)
		st.set_color(Color.WHITE)
		st.add_vertex(moved[key])
	st.generate_normals()
	return st.commit()

## Loose stones along the foot, and a few on the rock itself.
static func _scree(parts: Array, mv: Node3D, tiles: Rect2i, rock: PackedByteArray, mat: Material, surface: Callable) -> void:
	var cs: float = mv.tile_size
	var lists := [[], [], []]
	for ty in range(tiles.position.y, tiles.end.y):
		for tx in range(tiles.position.x, tiles.end.x):
			if rock[ty * mv.width + tx] == 0:
				continue
			var sides: Array[Vector2i] = []
			for o: Vector2i in [Vector2i(0, -1), Vector2i(0, 1), Vector2i(-1, 0), Vector2i(1, 0)]:
				var nb := Vector2i(tx, ty) + o
				if nb.x >= 0 and nb.y >= 0 and nb.x < mv.width and nb.y < mv.height and rock[nb.y * mv.width + nb.x] == 0:
					sides.append(o)
			var n := 0
			for o in sides:  # fallen stones along the foot, a few big ones among many small
				for k in 5:
					var j: int = k + 6 * n
					var along: float = mv._hash(tx, ty, 201 + j)
					var inw: float = -0.3 + 1.3 * mv._hash(tx, ty, 231 + j)  # some have rolled just past the line
					var p := Vector2(tx + 0.5, ty + 0.5) * cs + Vector2(o) * (cs * 0.5 - inw) + Vector2(-o.y, o.x) * (along - 0.5) * cs
					lists[j % 3].append(_stone(mv, p, 0.3 + 1.4 * pow(mv._hash(tx, ty, 261 + j), 3.0), tx, ty, j, surface.call(p)))
				n += 1
			if mv._hash(tx, ty, 301) < 0.32:  # and a tumble of boulders here and there on top
				var heart := Vector2(tx + mv._hash(tx, ty, 302), ty + mv._hash(tx, ty, 303)) * cs
				for k in 4:
					var p: Vector2 = heart + Vector2.from_angle(TAU * mv._hash(tx, ty, 310 + k)) * (0.4 + 0.5 * k)
					if rock[clampi(int(p.y / cs), 0, mv.height - 1) * mv.width + clampi(int(p.x / cs), 0, mv.width - 1)] == 1:
						lists[k % 3].append(_stone(mv, p, (1.9 - 0.4 * k) * (0.6 + 0.6 * mv._hash(tx, ty, 320 + k)), tx, ty, 40 + k, surface.call(p)))
	for i in 3:
		if lists[i].is_empty():
			continue
		var mesh := _lump(71 + i)
		var m := (mat as StandardMaterial3D).duplicate() as StandardMaterial3D
		mesh.surface_set_material(0, m)
		var mm := MultiMesh.new()
		mm.transform_format = MultiMesh.TRANSFORM_3D
		mm.use_colors = true
		mm.mesh = mesh
		mm.instance_count = lists[i].size()
		for k in lists[i].size():
			mm.set_instance_transform(k, lists[i][k][0])
			mm.set_instance_color(k, lists[i][k][1])
		parts.append(mm)

static func _stone(mv: Node3D, p: Vector2, size: float, tx: int, ty: int, s: int, ground: float) -> Array:
	var basis := Basis(Vector3.UP, mv._hash(tx, ty, 401 + s) * TAU).scaled(Vector3(size, size * 0.6, size * (0.7 + 0.5 * mv._hash(tx, ty, 431 + s))))
	var col := STONE_A.lerp(STONE_HIGH, mv._hash(tx, ty, 461 + s))
	if mv._hash(tx, ty, 491 + s) < 0.2:
		col = col.lerp(MOSS, 0.6)
	return [Transform3D(basis, Vector3(p.x, ground + size * 0.12, p.y)), col]
