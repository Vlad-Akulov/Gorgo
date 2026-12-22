class_name PropsBuilder
extends RefCounted
## Builds the Props node: one MultiMesh per model part, from PropPlacer output.
## Usage: add_child(PropsBuilder.new().build(map, "<repo>/assets", scatter))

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
			var mm := MultiMesh.new()
			mm.transform_format = MultiMesh.TRANSFORM_3D
			mm.mesh = _shaded(part["mesh"]) if entity in PropPlacer.MOUNTAIN_MODELS else part["mesh"]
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
	stats = {"props_placed": placed, "props_requested": placements.size(),
		"kinds": by_entity.size(), "missing_models": lib.missing}
	return node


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
