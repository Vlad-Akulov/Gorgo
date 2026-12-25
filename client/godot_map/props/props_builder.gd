class_name PropsBuilder
extends RefCounted
## Builds the Props node: one MultiMesh per model part, from PropPlacer output.
## Usage: add_child(PropsBuilder.new().build(map, "<repo>/assets", scatter))

## Heavy kinds are cut into squares of this size, so what is out of view (or out of the sun's shadow range) is not drawn.
const CHUNK_M := 128.0
const CHUNK_OVER_TRIS := 30000  # lighter kinds stay whole: one draw call costs more than their triangles

var stats: Dictionary = {}
var skip: Array = []  # entities something else draws


func build(m: MapData, assets_dir: String, scatter: MapScatter = null, water_roads: WaterRoads = null) -> Node3D:
	return build_from(PropPlacer.place(m, scatter, water_roads), assets_dir)


var _lib: PropLibrary  # kept, so laying the props out again does not read every model again

func build_from(placements: Array, assets_dir: String) -> Node3D:
	if _lib == null:
		_lib = PropLibrary.new(assets_dir)
	var lib := _lib
	var by_entity := {}
	for p in placements:
		if p["entity"] in skip:
			continue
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
			var mesh: Mesh = _shaded(part["mesh"]) if entity in PropPlacer.MOUNTAIN_MODELS else part["mesh"]
			var xforms: Array = []
			for pl: Dictionary in list:
				var s: float = pl["scale"]
				var size := Vector3(s, s * float(pl.get("squash", 1.0)), s)
				var xf := Transform3D(Basis(Vector3.UP, pl["yaw"]).scaled(size), pl["pos"])
				xforms.append(xf * (part["xform"] as Transform3D))
			var groups := chunks(mesh, xforms)
			for g in groups.size():
				var mm := MultiMesh.new()
				mm.transform_format = MultiMesh.TRANSFORM_3D
				mm.mesh = mesh
				mm.instance_count = groups[g].size()
				for i in groups[g].size():
					mm.set_instance_transform(i, groups[g][i])
				var mmi := MultiMeshInstance3D.new()
				mmi.name = "%s_%d" % [entity, pi] if groups.size() == 1 else "%s_%d_%d" % [entity, pi, g]
				mmi.multimesh = mm
				mmi.set_meta("part", part["xform"])
				node.add_child(mmi)
		placed += list.size()
	stats = {"props_placed": placed, "props_requested": placements.size(),
		"kinds": by_entity.size(), "missing_models": lib.missing}
	return node


## `xforms` as one group, or split by ground square when together they are many triangles.
static func chunks(mesh: Mesh, xforms: Array) -> Array:
	var tris := 0
	for s in mesh.get_surface_count():
		var arr := mesh.surface_get_arrays(s)
		var index = arr[Mesh.ARRAY_INDEX]
		tris += (index.size() if index != null and index.size() > 0 else arr[Mesh.ARRAY_VERTEX].size()) / 3
	if tris * xforms.size() < CHUNK_OVER_TRIS:
		return [xforms]
	var by_square := {}
	for t: Transform3D in xforms:
		var key := Vector2i(floori(t.origin.x / CHUNK_M), floori(t.origin.z / CHUNK_M))
		if not by_square.has(key):
			by_square[key] = []
		by_square[key].append(t)
	return by_square.values()


## The mountains' rocks are a field of broad flat faces turned to the sun, which the Compatibility renderer washes out
## to white: give them a darker copy of their own colours.
const MOUNTAIN_SHADE := 0.68

static func _shaded(mesh: Mesh) -> Mesh:
	var copy := mesh.duplicate() as Mesh
	for i in copy.get_surface_count():
		var mat := copy.surface_get_material(i) as BaseMaterial3D
		if mat == null:
			continue
		var dark := mat.duplicate() as BaseMaterial3D
		var c := dark.albedo_color
		dark.albedo_color = Color(c.r * MOUNTAIN_SHADE, c.g * MOUNTAIN_SHADE, c.b * MOUNTAIN_SHADE, c.a)
		copy.surface_set_material(i, dark)
	return copy
