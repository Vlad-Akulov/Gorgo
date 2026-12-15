class_name GorgoMapBuilder
extends RefCounted
## Turns GorgoMapData into a Node3D tree: Terrain, Water, Props (MultiMesh per
## model part), Spawns (Marker3D). Metres; x east, z south, y up.

const COLORS := {
	"grass": Color("6f9b4b"), "plain": Color("86a653"), "forest": Color("3f6b33"),
	"hill": Color("9a8a58"), "mountain": Color("857b72"), "beach": Color("dccb8c"),
	"shallow_sea": Color("3c8fb0"), "deep_sea": Color("1d5478"), "water": Color("2f7fa3"),
}
const SEA_FLOOR := {"shallow_sea": -1.5, "deep_sea": -6.0, "water": -1.5}

var stats: Dictionary = {}


## `assets_dir` is the folder with manifest.json and models/. Pass "" to build
## terrain only.
func build(m: GorgoMapData, assets_dir: String = "") -> Node3D:
	var root := Node3D.new()
	root.name = "Map_" + m.name.validate_node_name()
	root.set_meta("map_data", m)
	root.add_child(_terrain(m))
	root.add_child(_water(m))
	root.add_child(_spawns(m))
	if assets_dir != "":
		root.add_child(_props(m, assets_dir))
	return root


func _tile_height(m: GorgoMapData, tx: int, ty: int) -> float:
	var i := m.tile_index(tx, ty)
	var n: String = m.terrain_names[m.terrain[i]]
	if SEA_FLOOR.has(n):
		return SEA_FLOOR[n]
	return m.heights[i]


func _corner_height(m: GorgoMapData, cx: int, cy: int) -> float:
	# Average of the up to four tiles that share this corner.
	var sum := 0.0
	var n := 0
	for dy in [-1, 0]:
		for dx in [-1, 0]:
			var tx: int = cx + dx
			var ty: int = cy + dy
			if m.in_bounds(tx, ty):
				sum += _tile_height(m, tx, ty)
				n += 1
	return sum / n


func _terrain(m: GorgoMapData) -> MeshInstance3D:
	var w := m.width
	var h := m.height
	var corner := PackedFloat32Array()
	corner.resize((w + 1) * (h + 1))
	for cy in h + 1:
		for cx in w + 1:
			corner[cy * (w + 1) + cx] = _corner_height(m, cx, cy)
	var verts := PackedVector3Array()
	var cols := PackedColorArray()
	var idx := PackedInt32Array()
	verts.resize(w * h * 4)
	cols.resize(w * h * 4)
	idx.resize(w * h * 6)
	for ty in h:
		for tx in w:
			var t := ty * w + tx
			var col: Color = COLORS.get(m.terrain_names[m.terrain[t]], Color.MAGENTA)
			# Small per-tile brightness variation, deterministic.
			var shade := 0.94 + 0.12 * GorgoPropPlacer._u(m.map_seed, tx, ty, 5)
			col = Color(col.r * shade, col.g * shade, col.b * shade)
			var x0 := tx * m.tile_m
			var z0 := ty * m.tile_m
			var x1 := x0 + m.tile_m
			var z1 := z0 + m.tile_m
			var v := t * 4
			verts[v] = Vector3(x0, corner[ty * (w + 1) + tx], z0)
			verts[v + 1] = Vector3(x1, corner[ty * (w + 1) + tx + 1], z0)
			verts[v + 2] = Vector3(x1, corner[(ty + 1) * (w + 1) + tx + 1], z1)
			verts[v + 3] = Vector3(x0, corner[(ty + 1) * (w + 1) + tx], z1)
			for k in 4:
				cols[v + k] = col
			var o := t * 6
			# Clockwise seen from above (+Y) is front-facing in Godot.
			idx[o] = v
			idx[o + 1] = v + 1
			idx[o + 2] = v + 2
			idx[o + 3] = v
			idx[o + 4] = v + 2
			idx[o + 5] = v + 3
	var arrays := []
	arrays.resize(Mesh.ARRAY_MAX)
	arrays[Mesh.ARRAY_VERTEX] = verts
	arrays[Mesh.ARRAY_COLOR] = cols
	arrays[Mesh.ARRAY_INDEX] = idx
	var st := SurfaceTool.new()
	var mesh := ArrayMesh.new()
	mesh.add_surface_from_arrays(Mesh.PRIMITIVE_TRIANGLES, arrays)
	st.create_from(mesh, 0)
	st.generate_normals()
	var mat := StandardMaterial3D.new()
	mat.vertex_color_use_as_albedo = true
	mat.roughness = 1.0
	st.set_material(mat)
	var mi := MeshInstance3D.new()
	mi.name = "Terrain"
	mi.mesh = st.commit()
	stats["terrain_tiles"] = w * h
	return mi


func _water(m: GorgoMapData) -> MeshInstance3D:
	var plane := PlaneMesh.new()
	plane.size = m.world_size()
	var mat := StandardMaterial3D.new()
	mat.albedo_color = Color(0.2, 0.5, 0.7, 0.55)
	mat.transparency = BaseMaterial3D.TRANSPARENCY_ALPHA
	mat.roughness = 0.2
	plane.material = mat
	var mi := MeshInstance3D.new()
	mi.name = "Water"
	mi.mesh = plane
	mi.position = Vector3(plane.size.x * 0.5, -0.2, plane.size.y * 0.5)
	return mi


func _spawns(m: GorgoMapData) -> Node3D:
	var n := Node3D.new()
	n.name = "Spawns"
	for faction in m.spawns:
		var p: Vector2 = m.spawns[faction]
		var mk := Marker3D.new()
		mk.name = str(faction)
		mk.position = Vector3(p.x, m.height_at(p.x, p.y), p.y)
		mk.add_to_group("spawn_" + str(faction))
		n.add_child(mk)
	return n


func _props(m: GorgoMapData, assets_dir: String) -> Node3D:
	var lib := GorgoPropLibrary.new(assets_dir)
	var placements := GorgoPropPlacer.place(m)
	var by_entity := {}
	for p in placements:
		if not by_entity.has(p["entity"]):
			by_entity[p["entity"]] = []
		by_entity[p["entity"]].append(p)
	var node := Node3D.new()
	node.name = "Props"
	var placed := 0
	for entity in by_entity:
		var parts := lib.parts(entity)
		if parts.is_empty():
			continue
		var list: Array = by_entity[entity]
		for pi in parts.size():
			var part: Dictionary = parts[pi]
			var mm := MultiMesh.new()
			mm.transform_format = MultiMesh.TRANSFORM_3D
			mm.mesh = part["mesh"]
			mm.instance_count = list.size()
			for i in list.size():
				var pl: Dictionary = list[i]
				var xf := Transform3D(Basis(Vector3.UP, pl["yaw"]).scaled(Vector3.ONE * pl["scale"]), pl["pos"])
				mm.set_instance_transform(i, xf * (part["xform"] as Transform3D))
			var mmi := MultiMeshInstance3D.new()
			mmi.name = "%s_%d" % [entity, pi]
			mmi.multimesh = mm
			node.add_child(mmi)
		placed += list.size()
	stats["props_placed"] = placed
	stats["props_requested"] = placements.size()
	stats["prop_kinds"] = by_entity.keys().size()
	stats["missing_models"] = lib.missing
	return node
