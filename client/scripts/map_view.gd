class_name MapView
extends Node3D
## Builds a shared-world map (maps/<name>.json) as a low-poly 3D landscape.
## Sim coordinates: x,y in metres from the top-left; here x -> Godot X, y -> Godot Z.
## One terrain mesh + a few MultiMeshes; never a node per tile.

const COL_GRASS := Color("8a9a5b")
const COL_GRASS2 := Color("7c8d50")
const COL_FOREST := Color("73904a")
const COL_MOUNTAIN := Color("a39a8a")
const COL_MOUNTAIN_TOP := Color("cfc6b4")
const COL_WATER_BED := Color("4f7f8c")
const COL_SAND := Color("c9b27c")

var map_name := ""
var tile_size := 4.0
var width := 0
var height := 0
var terrain: PackedStringArray
var legend := {}
var features: Array = []
## Multiplies the size of trees, foliage and rocks (the RTS camera wants them smaller).
var vegetation_scale := 1.0
## For the views from above: mountains lie nearly flat behind a short sloped face, and tall trees and rocks are pressed
## down, so that nothing on the ground is hidden behind them. Set before load_map. Only drawing changes: the ground that
## can be stood on is the same. The Spartan's view leaves it off.
var low_relief := false
const LOW_TOP_M := 1.3     # how high a flattened mountain stands above the ground at its foot
const LOW_SLOPE_M := 1.8   # how far in from the blocked line its face leans back
const LOW_PROP_M := 3.0    # no tree or rock is taller than this
const LOW_ROCK := Color("93897a")  # the flattened tops: darker than the land, so the two never run together
const LOW_FACE := Color("332c24")  # the foot of a face
const LOW_LIP := Color("bdb39c")   # and the bright edge at the top of it
var starts := {}
var _corner_h: PackedFloat32Array  # (width+1)*(height+1)
var _walkable: PackedByteArray     # per tile
var _loaded := false
## Draw the placed .glb models (godot_map/) instead of the built-in primitive trees, rocks and
## feature stand-ins. Falls back to the primitives if the models or the loader are unavailable.
## Terrain, water and every gameplay query (height_at, is_walkable, rays) are unchanged.
var use_model_props := true

func load_map(path: String) -> bool:
	for c in get_children():
		c.queue_free()
	_loaded = false
	var f := FileAccess.open(path, FileAccess.READ)
	if f == null:
		push_error("MapView: cannot open %s" % path)
		return false
	var data = JSON.parse_string(f.get_as_text())
	if typeof(data) != TYPE_DICTIONARY or int(data.get("format", 0)) != 1:
		push_error("MapView: bad map file %s" % path)
		return false
	map_name = str(data.get("name", ""))
	tile_size = float(data.get("tile_size_m", 4.0))
	width = int(data.get("width", 0))
	height = int(data.get("height", 0))
	terrain = PackedStringArray(data.get("terrain", []))
	legend = data.get("legend", {})
	features = data.get("features", [])
	starts = data.get("starts", {})
	if width <= 0 or height <= 0 or terrain.size() != height:
		push_error("MapView: bad size in %s" % path)
		return false
	for row in terrain:
		if row.length() != width:
			push_error("MapView: ragged terrain row in %s" % path)
			return false
	_original = terrain.duplicate()
	_map_path = path
	_build_fields()
	_build_terrain()
	_build_water()
	if not (use_model_props and _build_model_props(path)):
		_build_trees()
		_build_rocks()
		_build_features()
	_loaded = true
	return true

# ---- reshaped ground ---------------------------------------------------------
## The Gods change tiles during a match (objective rows of kind 14: [id, 14, x, y, _, legend char code]). This view
## redraws itself to match whatever the latest world says, which also puts the ground back when a new match starts.

signal reshaped

var _original := PackedStringArray()
var _map_path := ""
var _edit_sig := ""

func _process(_dt: float) -> void:
	if not _loaded or not Net.world.has("objectives"):
		return
	var rows := []
	for o in Net.world["objectives"]:
		if int(o[1]) == 14:
			rows.append([int(float(o[2]) / tile_size), int(float(o[3]) / tile_size), String.chr(int(o[5]))])
	var sig := str(rows)
	if sig == _edit_sig:
		return
	_edit_sig = sig
	var next := _original.duplicate()
	for r in rows:
		if r[1] >= 0 and r[1] < height and r[0] >= 0 and r[0] < width and legend.has(r[2]):
			var row: String = next[r[1]]
			next[r[1]] = row.substr(0, r[0]) + r[2] + row.substr(r[0] + 1)
	terrain = next
	_build_fields()
	for n in ["Terrain", "Cliffs", "Water"]:
		var old := get_node_or_null(n)
		if old != null:
			remove_child(old)
			old.queue_free()
	_build_terrain()
	_build_water()
	_rebuild_props()
	reshaped.emit()

# ---- queries ---------------------------------------------------------------

func world_size() -> Vector2:
	return Vector2(width * tile_size, height * tile_size)

func _kind(tx: int, ty: int) -> String:
	if tx < 0 or ty < 0 or tx >= width or ty >= height:
		return "water"
	var ch := terrain[ty][tx]
	var e = legend.get(ch, null)
	return str(e.get("name", "grass")) if e != null else "grass"

func is_walkable(x: float, y: float) -> bool:
	var tx := int(floor(x / tile_size))
	var ty := int(floor(y / tile_size))
	if tx < 0 or ty < 0 or tx >= width or ty >= height:
		return false
	return _walkable[ty * width + tx] == 1

## Which way the nearest water lies from a spot on the shore (north, south, east or west), or zero if none is close.
func water_side(at: Vector2) -> Vector2:
	for step in range(1, 5):
		for way: Vector2 in [Vector2(0, -1), Vector2(-1, 0), Vector2(1, 0), Vector2(0, 1)]:
			var p := at + way * (step * tile_size * 0.75)
			if _kind(int(floor(p.x / tile_size)), int(floor(p.y / tile_size))) == "water":
				return way
	return Vector2.ZERO

func height_at(x: float, y: float) -> float:
	if not _loaded or x >= 2048.0:  # the Labyrinth's floor is flat (MazeView.SHIFT is 4096)
		return 0.0
	var fx := clampf(x / tile_size, 0.0, float(width) - 0.001)
	var fy := clampf(y / tile_size, 0.0, float(height) - 0.001)
	var ix := int(fx)
	var iy := int(fy)
	var tx := fx - ix
	var ty := fy - iy
	var w := width + 1
	var a := _corner_h[iy * w + ix]
	var b := _corner_h[iy * w + ix + 1]
	var c := _corner_h[(iy + 1) * w + ix]
	var d := _corner_h[(iy + 1) * w + ix + 1]
	return lerpf(lerpf(a, b, tx), lerpf(c, d, tx), ty)

func make_minimap_texture(px: int = 256) -> ImageTexture:
	var img := Image.create(px, px, false, Image.FORMAT_RGB8)
	for j in px:
		for i in px:
			var tx := clampi(int(float(i) / px * width), 0, width - 1)
			var ty := clampi(int(float(j) / px * height), 0, height - 1)
			img.set_pixel(i, j, _tile_color(tx, ty, 0.0).darkened(0.05))
	return ImageTexture.create_from_image(img)

## Intersection of a ray with the terrain (marched), or null.
func ground_point_from_ray(origin: Vector3, dir: Vector3):
	if not _loaded or dir.length() < 0.0001:
		return null
	dir = dir.normalized()
	var p := origin
	var step := tile_size * 0.5
	var max_dist := 2.0 * (world_size().length() + absf(origin.y))
	var t := 0.0
	var prev_t := 0.0
	while t < max_dist:
		p = origin + dir * t
		if p.x >= 0.0 and p.z >= 0.0 and p.x < world_size().x and p.z < world_size().y:
			if p.y <= height_at(p.x, p.z):
				# refine by bisection between prev_t and t
				var lo := prev_t
				var hi := t
				for _i in 12:
					var mid := (lo + hi) * 0.5
					var q := origin + dir * mid
					if q.y <= height_at(q.x, q.z):
						hi = mid
					else:
						lo = mid
				var r := origin + dir * hi
				return Vector3(r.x, height_at(r.x, r.z), r.z)
		prev_t = t
		t += step
	return null

# ---- building ---------------------------------------------------------------

func _tile_height(tx: int, ty: int) -> float:
	match _kind(tx, ty):
		"mountain": return 13.0
		"water": return -1.6
		"forest": return 0.15
		"hill": return 3.0
	return 0.0

func _hash(a: int, b: int, s: int = 0) -> float:
	var h := (a * 374761393 + b * 668265263 + s * 2147483647) & 0x7fffffff
	h = ((h ^ (h >> 13)) * 1274126177) & 0x7fffffff
	return float(h & 0xffff) / 65535.0

func _build_fields() -> void:
	_walkable = PackedByteArray()
	_walkable.resize(width * height)
	for ty in height:
		for tx in width:
			var e = legend.get(terrain[ty][tx], null)
			_walkable[ty * width + tx] = 1 if (e != null and bool(e.get("walkable", false))) else 0
	# corner heights: average of the 4 tiles around the corner, so mountains slope
	var w := width + 1
	_corner_h = PackedFloat32Array()
	_corner_h.resize(w * (height + 1))
	for cy in height + 1:
		for cx in w:
			# Same rule as the server (GameMap::corner_height): the mean of the WALKABLE tiles that meet at the corner, so the
			# foot of a mountain is level with the land beside it and what walks there matches the ground; a corner with no
			# walkable tile (deep mountain, open water) takes the mean of all four.
			var s := 0.0
			var n := 0
			var sw := 0.0
			var nw := 0
			for oy in [-1, 0]:
				for ox in [-1, 0]:
					var tx: int = cx + ox
					var ty: int = cy + oy
					var th := 0.0
					if tx < 0 or ty < 0 or tx >= width or ty >= height:
						th = _tile_height(-1, -1) if _kind(tx, ty) == "water" else 0.0
					else:
						th = _tile_height(tx, ty)
						if _walkable[ty * width + tx] == 1:
							sw += th
							nw += 1
					s += th
					n += 1
			var hgt := (sw / nw) if nw > 0 else (s / n)
			# craggy variation inside mountains only: never where anything can stand
			if nw == 0 and hgt > 1.0:
				hgt += (_hash(cx, cy, 3) - 0.5) * 3.2
				if low_relief:
					hgt = LOW_TOP_M + (_hash(cx, cy, 3) - 0.5) * 0.7
			_corner_h[cy * w + cx] = hgt

func _tile_color(tx: int, ty: int, hgt: float) -> Color:
	var k := _kind(tx, ty)
	var v := _hash(tx, ty, 11)
	if low_relief and k == "mountain":
		return LOW_ROCK.darkened(v * 0.14)
	match k:
		"mountain":
			return COL_MOUNTAIN.lerp(COL_MOUNTAIN_TOP, clampf(hgt / 14.0, 0.0, 1.0)).darkened(v * 0.12)
		"water":
			return COL_WATER_BED
		"forest":
			return COL_FOREST.darkened(v * 0.1)
		"hill":
			return COL_GRASS.lerp(Color("b4b87c"), 0.55 + 0.2 * v)
	# grass, sandy near water
	var near_water := false
	for o in [Vector2i(1, 0), Vector2i(-1, 0), Vector2i(0, 1), Vector2i(0, -1)]:
		if _kind(tx + o.x, ty + o.y) == "water":
			near_water = true
	if near_water:
		return COL_SAND.darkened(v * 0.05)
	return COL_GRASS.lerp(COL_GRASS2, v)

## A water tile's ground drops steeply just inside the line where the game stops you, so the water you see starts at
## that line (a gentle slope left the shore dry for metres, and narrow rivers never showed water at all).
const BANK_M := 0.6
const BED_Y := -1.6

func _add_water_bed(tx: int, ty: int, verts: PackedVector3Array, cols: PackedColorArray, norms: PackedVector3Array) -> void:
	var cs := tile_size
	var cuts := [0.0, BANK_M, cs - BANK_M, cs]
	var pts := []
	for j in 4:
		for i in 4:
			var x: float = tx * cs + cuts[i]
			var z: float = ty * cs + cuts[j]
			var shore := false  # does this point touch ground that can be stood on?
			for oy in ([-1, 0] if j == 0 else ([0, 1] if j == 3 else [0])):
				for ox in ([-1, 0] if i == 0 else ([0, 1] if i == 3 else [0])):
					var nx: int = tx + ox
					var ny: int = ty + oy
					if nx >= 0 and ny >= 0 and nx < width and ny < height and _walkable[ny * width + nx] == 1:
						shore = true
			pts.append(Vector3(x, height_at(x, z) if shore else BED_Y, z))
	var col := _tile_color(tx, ty, BED_Y)
	for j in 3:
		for i in 3:
			var a: Vector3 = pts[j * 4 + i]
			var b: Vector3 = pts[j * 4 + i + 1]
			var c: Vector3 = pts[(j + 1) * 4 + i]
			var d: Vector3 = pts[(j + 1) * 4 + i + 1]
			for tri in [[a, b, d], [a, d, c]]:
				var n: Vector3 = (tri[1] - tri[0]).cross(tri[2] - tri[0]).normalized()
				if n.y < 0:
					n = -n
				for p in tri:
					verts.append(p)
					cols.append(col)
					norms.append(n)

func _build_terrain() -> void:
	var verts := PackedVector3Array()
	var cols := PackedColorArray()
	var norms := PackedVector3Array()
	var w := width + 1
	var cs := tile_size
	for ty in height:
		for tx in width:
			if _kind(tx, ty) == "water":
				_add_water_bed(tx, ty, verts, cols, norms)
				continue
			var h00 := _corner_h[ty * w + tx]
			var h10 := _corner_h[ty * w + tx + 1]
			var h01 := _corner_h[(ty + 1) * w + tx]
			var h11 := _corner_h[(ty + 1) * w + tx + 1]
			var p00 := Vector3(tx * cs, h00, ty * cs)
			var p10 := Vector3((tx + 1) * cs, h10, ty * cs)
			var p01 := Vector3(tx * cs, h01, (ty + 1) * cs)
			var p11 := Vector3((tx + 1) * cs, h11, (ty + 1) * cs)
			var avg := (h00 + h10 + h01 + h11) * 0.25
			var col := _tile_color(tx, ty, avg)
			var tris: Array
			# split along the diagonal that keeps the shape smoother
			if absf(h00 - h11) < absf(h10 - h01):
				tris = [p00, p10, p11, p00, p11, p01]
			else:
				tris = [p00, p10, p01, p10, p11, p01]
			for i in 2:
				var a: Vector3 = tris[i * 3]
				var b: Vector3 = tris[i * 3 + 1]
				var c: Vector3 = tris[i * 3 + 2]
				var n := (b - a).cross(c - a).normalized()
				if n.y < 0:
					n = -n
				for p in [a, b, c]:
					verts.append(p)
					cols.append(col)
					norms.append(n)
	var arrays := []
	arrays.resize(Mesh.ARRAY_MAX)
	arrays[Mesh.ARRAY_VERTEX] = verts
	arrays[Mesh.ARRAY_NORMAL] = norms
	arrays[Mesh.ARRAY_COLOR] = cols
	var mesh := ArrayMesh.new()
	mesh.add_surface_from_arrays(Mesh.PRIMITIVE_TRIANGLES, arrays)
	var mat := StandardMaterial3D.new()
	mat.vertex_color_use_as_albedo = true
	mat.roughness = 1.0
	mesh.surface_set_material(0, mat)
	var mi := MeshInstance3D.new()
	mi.name = "Terrain"
	mi.mesh = mesh
	add_child(mi)
	_build_cliffs()

## A sheer rock face along every edge where a mountain meets open ground, exactly on the line that blocks movement, so
## what you bump into is something you can see (the smooth slope alone looked walkable all the way to the edge).
func _build_cliffs() -> void:
	var verts := PackedVector3Array()
	var cols := PackedColorArray()
	var norms := PackedVector3Array()
	var cs := tile_size
	var w := width + 1
	var segs := 4
	# edge directions: neighbour offset, the two corner offsets along the edge (in tile units), outward normal
	var edges := [
		[Vector2i(0, -1), Vector2i(0, 0), Vector2i(1, 0), Vector3(0, 0, -1)],
		[Vector2i(0, 1), Vector2i(0, 1), Vector2i(1, 1), Vector3(0, 0, 1)],
		[Vector2i(-1, 0), Vector2i(0, 0), Vector2i(0, 1), Vector3(-1, 0, 0)],
		[Vector2i(1, 0), Vector2i(1, 0), Vector2i(1, 1), Vector3(1, 0, 0)],
	]
	for ty in height:
		for tx in width:
			if _kind(tx, ty) != "mountain":
				continue
			for e in edges:
				var nb: Vector2i = Vector2i(tx, ty) + (e[0] as Vector2i)
				if _kind(nb.x, nb.y) == "mountain" or (nb.x < 0 or nb.y < 0 or nb.x >= width or nb.y >= height):
					continue
				var ca: Vector2i = Vector2i(tx, ty) + (e[1] as Vector2i)
				var cb: Vector2i = Vector2i(tx, ty) + (e[2] as Vector2i)
				var n: Vector3 = e[3]
				var pa := Vector2(ca.x * cs, ca.y * cs)
				var pb := Vector2(cb.x * cs, cb.y * cs)
				var ha := _corner_h[ca.y * w + ca.x]
				var hb := _corner_h[cb.y * w + cb.x]
				for i in segs:
					var t0 := float(i) / segs
					var t1 := float(i + 1) / segs
					var q0 := pa.lerp(pb, t0)
					var q1 := pa.lerp(pb, t1)
					var b0 := lerpf(ha, hb, t0)
					var b1 := lerpf(ha, hb, t1)
					# crags: the top edge wanders, hashed on world position so neighbouring tiles agree
					var top0 := _cliff_top(q0)
					var top1 := _cliff_top(q1)
					var up0 := _lean_back(q0)
					var up1 := _lean_back(q1)
					var quad := [Vector3(q0.x, b0, q0.y), Vector3(q1.x, b1, q1.y), Vector3(up1.x, top1, up1.y), Vector3(up0.x, top0, up0.y)]
					var face := n
					if low_relief:  # a slope, lit as one
						face = (quad[1] - quad[0]).cross(quad[3] - quad[0]).normalized()
						if face.y < 0:
							face = -face
					var idx := [0, 1, 2, 0, 2, 3]
					for k in idx:
						var v: Vector3 = quad[k]
						verts.append(v)
						norms.append(face)
						var shade := clampf((v.y - 0.0) / 17.0, 0.0, 1.0)
						var col := Color("6f675c").lerp(Color("b9b0a0"), shade)
						if low_relief:  # dark at the foot and lighter above: it reads as a cliff without standing tall
							col = Color("8a7f6c") if (k == 2 or k >= 4) else LOW_FACE
						cols.append(col.darkened(0.1 * _hash(int(v.x * 2.0), int(v.z * 2.0), 43)))
					if low_relief:  # a bright line along the brow, a hand above the face's top edge
						var lip := [Vector3(up0.x, top0 + 0.06, up0.y), Vector3(up1.x, top1 + 0.06, up1.y)]
						var in0 := up0 - Vector2(n.x, n.z) * 0.35
						var in1 := up1 - Vector2(n.x, n.z) * 0.35
						for v: Vector3 in [lip[0], lip[1], Vector3(in1.x, top1 + 0.1, in1.y), lip[0], Vector3(in1.x, top1 + 0.1, in1.y), Vector3(in0.x, top0 + 0.1, in0.y)]:
							verts.append(v)
							norms.append(Vector3.UP)
							cols.append(LOW_LIP)
	# Roofs: where a mountain tile's ground lies low (beside open land) the cliffs alone would be a hollow box.
	for ty in height:
		for tx in width:
			if _kind(tx, ty) != "mountain":
				continue
			var low := false
			for c in [Vector2i(0, 0), Vector2i(1, 0), Vector2i(0, 1), Vector2i(1, 1)]:
				low = low or (_is_foot(tx + c.x, ty + c.y) if low_relief else _corner_h[(ty + c.y) * w + tx + c.x] < 8.0)
			if not low:
				continue
			var rim: Array = []  # once round the tile, clockwise from its north-west corner
			for side in [[Vector2i(0, -1), Vector2i(0, 0), Vector2i(1, 0)], [Vector2i(1, 0), Vector2i(1, 0), Vector2i(1, 1)],
					[Vector2i(0, 1), Vector2i(1, 1), Vector2i(0, 1)], [Vector2i(-1, 0), Vector2i(0, 1), Vector2i(0, 0)]]:
				var nb := Vector2i(tx, ty) + (side[0] as Vector2i)
				var cliff := nb.x >= 0 and nb.y >= 0 and nb.x < width and nb.y < height and _kind(nb.x, nb.y) != "mountain"
				var ca := Vector2i(tx, ty) + (side[1] as Vector2i)
				var cb := Vector2i(tx, ty) + (side[2] as Vector2i)
				for i in segs:
					var t := float(i) / segs
					var q := Vector2(ca) * cs
					q = q.lerp(Vector2(cb) * cs, t)
					var h := lerpf(_roof_corner(ca.x, ca.y), _roof_corner(cb.x, cb.y), t)
					if cliff:
						h = _cliff_top(q)
					var at := _lean_back(q)  # (a corner on the blocked line leans in even from a side shared with rock)
					rim.append(Vector3(at.x, h, at.y))
			var peak := Vector3((tx + 0.5) * cs, 15.0 + 3.0 * _hash(tx, ty, 47), (ty + 0.5) * cs)
			if low_relief:
				peak.y = LOW_TOP_M + 0.3 + 0.9 * _hash(tx, ty, 47)
			for i in rim.size():
				var a: Vector3 = rim[i]
				var b: Vector3 = rim[(i + 1) % rim.size()]
				var n: Vector3 = (a - peak).cross(b - peak).normalized()
				if n.y < 0:
					n = -n
				for v in [peak, a, b]:
					verts.append(v)
					norms.append(n)
					var rock := Color("8d8577").lerp(Color("b9b0a0"), clampf((v.y - 13.0) / 5.0, 0.0, 1.0))
					if low_relief:
						rock = LOW_ROCK.darkened(0.12 * _hash(tx, ty, 49))
					cols.append(rock.darkened(0.1 * _hash(int(v.x * 2.0), int(v.z * 2.0), 43)))
	if verts.is_empty():
		return
	var arrays := []
	arrays.resize(Mesh.ARRAY_MAX)
	arrays[Mesh.ARRAY_VERTEX] = verts
	arrays[Mesh.ARRAY_NORMAL] = norms
	arrays[Mesh.ARRAY_COLOR] = cols
	var mesh := ArrayMesh.new()
	mesh.add_surface_from_arrays(Mesh.PRIMITIVE_TRIANGLES, arrays)
	var mat := StandardMaterial3D.new()
	mat.vertex_color_use_as_albedo = true
	mat.roughness = 1.0
	mat.cull_mode = BaseMaterial3D.CULL_DISABLED
	mesh.surface_set_material(0, mat)
	var mi := MeshInstance3D.new()
	mi.name = "Cliffs"
	mi.mesh = mesh
	add_child(mi)

func _cliff_top(q: Vector2) -> float:
	if low_relief:
		return _foot_height(q) + LOW_TOP_M + 0.5 * _hash(int(q.x * 4.0), int(q.y * 4.0), 41)
	return 14.0 + 3.0 * _hash(int(q.x * 4.0), int(q.y * 4.0), 41)

## The height of the walkable ground along a mountain's foot, at a point on the line between two tiles.
func _foot_height(q: Vector2) -> float:
	var w := width + 1
	var f := q / tile_size
	var a := Vector2i(int(floor(f.x + 0.001)), int(floor(f.y + 0.001))).clamp(Vector2i.ZERO, Vector2i(width, height))
	var b := Vector2i(int(ceil(f.x - 0.001)), int(ceil(f.y - 0.001))).clamp(Vector2i.ZERO, Vector2i(width, height))
	var t := maxf(f.x - a.x, f.y - a.y)
	return lerpf(_corner_h[a.y * w + a.x], _corner_h[b.y * w + b.x], clampf(t, 0.0, 1.0))

## Where the top of the face over point `q` of the blocked line sits: the same place in the Spartan's view, further into
## the mountain in the views from above. A function of the point alone, so faces and roofs meet at every corner.
func _lean_back(q: Vector2) -> Vector2:
	if not low_relief:
		return q
	var in_dir := Vector2.ZERO
	for o: Vector2 in [Vector2(-1, -1), Vector2(1, -1), Vector2(-1, 1), Vector2(1, 1)]:
		var p := (q + o * 0.05) / tile_size
		if _kind(int(floor(p.x)), int(floor(p.y))) == "mountain":
			in_dir += o
	return q + in_dir.normalized() * LOW_SLOPE_M

## Whether walkable ground meets this corner.
func _is_foot(cx: int, cy: int) -> bool:
	for o: Vector2i in [Vector2i(-1, -1), Vector2i(0, -1), Vector2i(-1, 0), Vector2i(0, 0)]:
		var t := Vector2i(cx, cy) + o
		if t.x >= 0 and t.y >= 0 and t.x < width and t.y < height and _walkable[t.y * width + t.x] == 1:
			return true
	return false

func _roof_height_over(p: Vector2) -> float:
	return height_at(p.x, p.y) + 0.2

## Presses tall trees and the mountains' rocks down for the views from above.
func _lay_low(list: Array, assets: String) -> void:
	if not low_relief:
		return
	var parsed = JSON.parse_string(FileAccess.get_file_as_string(assets.path_join("manifest.json")))
	var tall := {}
	for a in (parsed.get("assets", []) if parsed is Dictionary else parsed):
		tall[str(a.get("entity", ""))] = float(a.get("height_m", 0.0))
	for p: Dictionary in list:
		if p["entity"] == "formation_stratified_outcrop":  # pressed flat it is a wide pale slab that flickers
			p["entity"] = "boulder_large_b"
			p["scale"] = minf(float(p["scale"]), 0.9)
		var h: float = tall.get(p["entity"], 0.0) * float(p["scale"])
		var rock: bool = p["entity"] in PropPlacer.MOUNTAIN_MODELS
		if rock:
			p["pos"].y = _roof_height_over(Vector2(p["pos"].x, p["pos"].z))
		var most := LOW_PROP_M * 0.4 if rock else LOW_PROP_M
		if h > most and (rock or _is_growth(str(p["entity"]))):
			p["squash"] = most / h

static func _is_growth(entity: String) -> bool:
	for word: String in ["tree", "pine", "cypress", "oak", "olive", "palm", "boulder", "rock", "formation", "cliff", "mountain", "mesa", "stack"]:
		if word in entity:
			return true
	return false

func _roof_corner(cx: int, cy: int) -> float:
	var h := _corner_h[cy * (width + 1) + cx]
	if low_relief:
		return _cliff_top(Vector2(cx, cy) * tile_size) if _is_foot(cx, cy) else h
	return h if h >= 8.0 else _cliff_top(Vector2(cx, cy) * tile_size)

func _build_water() -> void:
	var has_water := false
	for row in terrain:
		for ch in row:
			var e = legend.get(ch, null)
			if e != null and str(e.get("name", "")) == "water":
				has_water = true
	if not has_water:
		return
	var plane := PlaneMesh.new()
	plane.size = world_size() + Vector2(8, 8)
	plane.subdivide_width = 1
	plane.subdivide_depth = 1
	var mat := StandardMaterial3D.new()
	mat.albedo_color = Color(0.22, 0.5, 0.62, 0.62)
	mat.transparency = BaseMaterial3D.TRANSPARENCY_ALPHA
	mat.roughness = 0.25
	mat.metallic_specular = 0.8
	plane.material = mat
	var mi := MeshInstance3D.new()
	mi.name = "Water"
	mi.mesh = plane
	mi.position = Vector3(world_size().x * 0.5, -0.45, world_size().y * 0.5)
	add_child(mi)

func _flat_mat(c: Color) -> StandardMaterial3D:
	var m := StandardMaterial3D.new()
	m.albedo_color = c
	m.roughness = 1.0
	return m

func _make_tree_mesh() -> ArrayMesh:
	# olive/cypress-ish: trunk + two stacked cones, vertex-coloured
	var st := SurfaceTool.new()
	st.begin(Mesh.PRIMITIVE_TRIANGLES)
	_add_cone(st, Vector3(0, 0, 0), 0.22, 0.22, 1.2, 5, Color("6b4a2f"))
	_add_cone(st, Vector3(0, 0.9, 0), 1.5, 0.15, 3.4, 6, Color("6f9a45"))
	_add_cone(st, Vector3(0, 2.4, 0), 1.1, 0.0, 2.6, 6, Color("86ad52"))
	st.generate_normals()
	var mesh := st.commit()
	var mat := StandardMaterial3D.new()
	mat.vertex_color_use_as_albedo = true
	mat.roughness = 1.0
	mesh.surface_set_material(0, mat)
	return mesh

func _add_cone(st: SurfaceTool, base: Vector3, r0: float, r1: float, h: float, seg: int, col: Color) -> void:
	for i in seg:
		var a0 := TAU * i / seg
		var a1 := TAU * (i + 1) / seg
		var b0 := base + Vector3(cos(a0) * r0, 0, sin(a0) * r0)
		var b1 := base + Vector3(cos(a1) * r0, 0, sin(a1) * r0)
		var t0 := base + Vector3(cos(a0) * r1, h, sin(a0) * r1)
		var t1 := base + Vector3(cos(a1) * r1, h, sin(a1) * r1)
		for v in [b0, t0, b1, b1, t0, t1]:
			st.set_color(col)
			st.add_vertex(v)
		if r0 > 0.01:  # underside, so low cones are not hollow
			for v in [base, b1, b0]:
				st.set_color(col.darkened(0.3))
				st.add_vertex(v)

func _multimesh(mesh: Mesh, xforms: Array, nm: String) -> void:
	if xforms.is_empty():
		return
	var groups := PropsBuilder.chunks(mesh, xforms)
	for g in groups.size():
		var mm := MultiMesh.new()
		mm.transform_format = MultiMesh.TRANSFORM_3D
		mm.mesh = mesh
		mm.instance_count = groups[g].size()
		for i in groups[g].size():
			mm.set_instance_transform(i, groups[g][i])
		var mi := MultiMeshInstance3D.new()
		mi.name = nm if groups.size() == 1 else "%s_%d" % [nm, g]
		mi.multimesh = mm
		add_child(mi)

func _build_model_props(map_path: String) -> bool:
	var assets := map_path.get_base_dir().path_join("../assets").simplify_path()
	if not FileAccess.file_exists(assets.path_join("manifest.json")):
		return false
	var md := MapData.load_file(map_path)
	if not md.ok():
		return false
	md.height_override = func(p: Vector2) -> float: return height_at(p.x, p.y)
	_md = md
	_placements = PropPlacer.place(md)
	_lay_low(_placements, assets)
	_assets = assets
	_builder = PropsBuilder.new()
	_builder.skip = ["bronze_mine"]  # the views draw the mines where the server has them
	var props := _builder.build_from(_placements, assets)
	if _builder.stats.get("props_placed", 0) == 0:
		props.free()
		return false
	props.name = "Props"
	add_child(props)
	return true

var _md: MapData
var _placements: Array = []
var _assets := ""
var _builder: PropsBuilder

## Trees and the like stay where they were, except on changed tiles; the mountains' rocks are laid again.
func _rebuild_props() -> void:
	var old := get_node_or_null("Props")
	if old == null or _md == null:
		return
	remove_child(old)
	old.queue_free()
	var md := MapData.load_file(_map_path)
	md.height_override = func(p: Vector2) -> float: return height_at(p.x, p.y)
	md.set_terrain_rows(terrain)
	var list := _placements.filter(func(p: Dictionary) -> bool:
		if p["entity"] in PropPlacer.MOUNTAIN_MODELS:
			return false
		var tx := int(float(p["pos"].x) / tile_size)
		var ty := int(float(p["pos"].z) / tile_size)
		return tx < 0 or ty < 0 or tx >= width or ty >= height or terrain[ty][tx] == _original[ty][tx])
	var rocks: Array = []
	PropPlacer._mountain_tiles(md, rocks)
	_lay_low(rocks, _assets)
	list.append_array(rocks)
	var props := _builder.build_from(list, _assets)
	props.name = "Props"
	add_child(props)

func vs_scaled(_t: Transform3D) -> Transform3D:
	return Transform3D(Basis.from_scale(Vector3.ONE * vegetation_scale), Vector3.ZERO)


## Spreads `xforms` over several model species (picked by hash), one MultiMesh per mesh of each.
## Returns false, building nothing, if none of the species has a model.
func _multimesh_species(species: Array, xforms: Array, nm: String) -> bool:
	var avail: Array = []
	for sp in species:
		if not Models.meshes(sp).is_empty():
			avail.append(sp)
	if avail.is_empty():
		return false
	var buckets: Dictionary = {}
	for i in xforms.size():
		var sp: String = avail[int(_hash(i, 7, 5) * avail.size()) % avail.size()]
		if not buckets.has(sp):
			buckets[sp] = []
		buckets[sp].append(xforms[i])
	for sp in buckets:
		var k := 0
		for entry in Models.meshes(sp):
			var local: Transform3D = entry["xform"]
			var list: Array = []
			for t in buckets[sp]:
				list.append((t as Transform3D) * vs_scaled(t as Transform3D) * local)
			_multimesh(entry["mesh"], list, "%s_%s_%d" % [nm, sp, k])
			k += 1
	return true


## Small ground cover scattered on grass and forest floors.
func _build_foliage() -> void:
	var xf: Array = []
	for ty in height:
		for tx in width:
			var k := _kind(tx, ty)
			if k != "grass" and k != "forest":
				continue
			if _hash(tx, ty, 111) >= (0.5 if k == "forest" else 0.12):
				continue
			var x := (tx + 0.1 + 0.8 * _hash(tx, ty, 112)) * tile_size
			var z := (ty + 0.1 + 0.8 * _hash(tx, ty, 113)) * tile_size
			var s := 0.8 + 0.5 * _hash(tx, ty, 114)
			xf.append(Transform3D(Basis().rotated(Vector3.UP, _hash(tx, ty, 115) * TAU).scaled(Vector3(s, s, s)), Vector3(x, height_at(x, z), z)))
	_multimesh_species(["shrub_bush_low", "shrub_lentisk", "grass_clump_a", "grass_clump_b", "shrub_thyme_mound"], xf, "Foliage")


func _build_trees() -> void:
	var xf: Array = []
	for ty in height:
		for tx in width:
			var k := _kind(tx, ty)
			var count := 0
			if k == "forest":
				count = 3
			elif k == "grass" and _hash(tx, ty, 21) < 0.04:
				count = 1  # lone trees
			for i in count:
				var x := (tx + 0.15 + 0.7 * _hash(tx, ty, 31 + i)) * tile_size
				var z := (ty + 0.15 + 0.7 * _hash(tx, ty, 41 + i)) * tile_size
				var s := 0.8 + 0.7 * _hash(tx, ty, 51 + i)
				var b := Basis().rotated(Vector3.UP, _hash(tx, ty, 61 + i) * TAU).scaled(Vector3(s, s * (0.9 + 0.4 * _hash(tx, ty, 71 + i)), s))
				xf.append(Transform3D(b, Vector3(x, height_at(x, z) - 0.05, z)))
	if not _multimesh_species(["pine_stone", "pine_aleppo", "olive_tree", "cypress_tall", "pine_young"], xf, "Trees"):
		_multimesh(_make_tree_mesh(), xf, "Trees")
	_build_foliage()

func _build_rocks() -> void:
	var xf: Array = []
	for ty in height:
		for tx in width:
			var k := _kind(tx, ty)
			if k == "water" or k == "mountain":
				continue
			var near_mtn := false
			for o in [Vector2i(1, 0), Vector2i(-1, 0), Vector2i(0, 1), Vector2i(0, -1)]:
				if _kind(tx + o.x, ty + o.y) == "mountain":
					near_mtn = true
			var chance := 0.45 if near_mtn else 0.025
			if _hash(tx, ty, 91) >= chance:
				continue
			var x := (tx + 0.2 + 0.6 * _hash(tx, ty, 92)) * tile_size
			var z := (ty + 0.2 + 0.6 * _hash(tx, ty, 93)) * tile_size
			var s := 0.5 + 1.3 * _hash(tx, ty, 94)
			var b := Basis().rotated(Vector3.UP, _hash(tx, ty, 95) * TAU).scaled(Vector3(s, s * 0.7, s))
			xf.append(Transform3D(b, Vector3(x, height_at(x, z) + 0.1, z)))
	var rock := SphereMesh.new()
	rock.radius = 0.9
	rock.height = 1.4
	rock.radial_segments = 5
	rock.rings = 3
	rock.material = _flat_mat(Color("8d8678"))
	if not _multimesh_species(["boulder_medium_a", "boulder_medium_b", "rock_medium", "rock_large", "boulder_mossy"], xf, "Rocks"):
		_multimesh(rock, xf, "Rocks")

func _build_features() -> void:
	var root := Node3D.new()
	root.name = "Features"
	add_child(root)
	var bronze := _flat_mat(Color("c98a3a"))
	bronze.metallic = 0.6
	bronze.roughness = 0.5
	var stone := _flat_mat(Color("a89f8e"))
	for f in features:
		var t := str(f.get("type", ""))
		var x := (float(f.get("x", 0)) + 0.5) * tile_size
		var z := (float(f.get("y", 0)) + 0.5) * tile_size
		var y := height_at(x, z)
		if t == "bronze_mine" and Models.has("bronze_mine"):
			var mine := Models.instance("bronze_mine")
			mine.position = Vector3(x, y, z)
			root.add_child(mine)
			continue
		if t == "bronze_mine":
			var base := MeshInstance3D.new()
			var cyl := CylinderMesh.new()
			cyl.top_radius = 2.2
			cyl.bottom_radius = 2.8
			cyl.height = 1.0
			cyl.radial_segments = 8
			cyl.material = stone
			base.mesh = cyl
			base.position = Vector3(x, y + 0.5, z)
			root.add_child(base)
			for i in 3:
				var ore := MeshInstance3D.new()
				var m := BoxMesh.new()
				m.size = Vector3(1.1, 1.3, 1.1)
				m.material = bronze
				ore.mesh = m
				var a := TAU * i / 3.0 + 0.5
				ore.position = Vector3(x + cos(a) * 0.9, y + 1.4 + 0.2 * i, z + sin(a) * 0.9)
				ore.rotation = Vector3(0.3 * i, a, 0.2)
				root.add_child(ore)
		elif t == "chokepoint":
			for sgn in [-1.0, 1.0]:
				var pillar := MeshInstance3D.new()
				var c := CylinderMesh.new()
				c.top_radius = 0.7
				c.bottom_radius = 0.9
				c.height = 5.0
				c.radial_segments = 8
				c.material = _flat_mat(Color("d8d0bd"))
				pillar.mesh = c
				pillar.position = Vector3(x + sgn * 7.0, y + 2.5, z)
				root.add_child(pillar)
		elif t == "sanctuary":
			var s := MeshInstance3D.new()
			var bm := BoxMesh.new()
			bm.size = Vector3(3.5, 0.6, 3.5)
			bm.material = _flat_mat(Color("e6dfcc"))
			s.mesh = bm
			s.position = Vector3(x, y + 0.3, z)
			root.add_child(s)
