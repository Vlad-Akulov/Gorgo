class_name MapMesh
extends RefCounted
## Builds the terrain ArrayMesh (flat colour per tile) and a water plane.
## Each tile is its own quad with 4 vertices so colours stay flat (no blending).
## Corner heights are the mean of adjacent tile heights (MapData.corner_height),
## so MapData.height_at() agrees with the mesh surface.

## Vertical exaggeration applied to metres of height (1.0 = true scale).
## Sea floor is drawn below the water plane so the two surfaces are never
## within depth-buffer precision of each other (they striped at distance when
## the floor sat at 0 m and the plane at 0.5 m). Gameplay height_at() is untouched.
const SHALLOW_FLOOR_M := -2.0
const DEEP_FLOOR_M := -8.0


static func _visual_tile_height(data: MapData, t: Vector2i) -> float:
	var tt: Dictionary = data.terrain_type_at(t)
	match tt.get("name", ""):
		"deep_sea":
			return DEEP_FLOOR_M
		"shallow_sea", "water":
			return SHALLOW_FLOOR_M
	return data.tile_height(t)


static func _visual_corner_height(data: MapData, cx: int, cy: int) -> float:
	if data.heights.is_empty():
		return 0.0
	var s := 0.0
	var n := 0
	for dy in [-1, 0]:
		for dx in [-1, 0]:
			var t := Vector2i(cx + dx, cy + dy)
			if data.in_bounds(t):
				s += _visual_tile_height(data, t)
				n += 1
	return s / n if n > 0 else 0.0


static func build_terrain(data: MapData, height_exaggeration: float = 1.0) -> ArrayMesh:
	var w := data.width
	var h := data.height
	var n := w * h
	# corner heights, (w+1)*(h+1)
	var ch := PackedFloat32Array()
	ch.resize((w + 1) * (h + 1))
	for cy in h + 1:
		for cx in w + 1:
			ch[cy * (w + 1) + cx] = _visual_corner_height(data, cx, cy) * height_exaggeration
	var color_by_id := {}
	for tt in data.terrain_types:
		color_by_id[tt["id"]] = tt["color"]
	var verts := PackedVector3Array()
	var norms := PackedVector3Array()
	var cols := PackedColorArray()
	var idx := PackedInt32Array()
	verts.resize(n * 4)
	norms.resize(n * 4)
	cols.resize(n * 4)
	idx.resize(n * 6)
	var tm := data.tile_m
	for ty in h:
		for tx in w:
			var t := ty * w + tx
			var h00 := ch[ty * (w + 1) + tx]
			var h10 := ch[ty * (w + 1) + tx + 1]
			var h01 := ch[(ty + 1) * (w + 1) + tx]
			var h11 := ch[(ty + 1) * (w + 1) + tx + 1]
			var x0 := tx * tm
			var z0 := ty * tm
			var v := t * 4
			verts[v] = Vector3(x0, h00, z0)
			verts[v + 1] = Vector3(x0 + tm, h10, z0)
			verts[v + 2] = Vector3(x0, h01, z0 + tm)
			verts[v + 3] = Vector3(x0 + tm, h11, z0 + tm)
			# face normal of the quad (flat shading), up-facing
			var nrm := (verts[v + 2] - verts[v]).cross(verts[v + 1] - verts[v]).normalized()
			if nrm.y < 0.0:
				nrm = -nrm
			var c: Color = color_by_id.get(data.terrain[t], Color(1, 0, 1))
			for k in 4:
				norms[v + k] = nrm
				cols[v + k] = c
			# clockwise winding seen from above is front-facing in Godot
			var i := t * 6
			idx[i] = v
			idx[i + 1] = v + 1
			idx[i + 2] = v + 2
			idx[i + 3] = v + 1
			idx[i + 4] = v + 3
			idx[i + 5] = v + 2
	var arrays := []
	arrays.resize(Mesh.ARRAY_MAX)
	arrays[Mesh.ARRAY_VERTEX] = verts
	arrays[Mesh.ARRAY_NORMAL] = norms
	arrays[Mesh.ARRAY_COLOR] = cols
	arrays[Mesh.ARRAY_INDEX] = idx
	var mesh := ArrayMesh.new()
	mesh.add_surface_from_arrays(Mesh.PRIMITIVE_TRIANGLES, arrays)
	var mat := StandardMaterial3D.new()
	mat.vertex_color_use_as_albedo = true
	mat.roughness = 1.0
	mesh.surface_set_material(0, mat)
	return mesh


## A translucent quad covering the whole map at `level` metres.
static func build_water(data: MapData, level: float = 0.5, color: Color = Color(0.1, 0.3, 0.6, 0.55)) -> MeshInstance3D:
	var q := PlaneMesh.new()
	var s := data.size_m()
	q.size = s
	var mat := StandardMaterial3D.new()
	mat.albedo_color = color
	mat.transparency = BaseMaterial3D.TRANSPARENCY_ALPHA
	mat.roughness = 0.2
	q.material = mat
	var mi := MeshInstance3D.new()
	mi.name = "Water"
	mi.mesh = q
	mi.position = Vector3(s.x * 0.5, level, s.y * 0.5)
	return mi


## Terrain + water as one Node3D.
static func build_node(data: MapData, height_exaggeration: float = 1.0) -> Node3D:
	var root := Node3D.new()
	root.name = "Terrain"
	var mi := MeshInstance3D.new()
	mi.name = "Ground"
	mi.mesh = build_terrain(data, height_exaggeration)
	root.add_child(mi)
	root.add_child(build_water(data, data.sea_level_m * height_exaggeration))
	return root
