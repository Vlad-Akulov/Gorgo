class_name PropsBuilder
extends RefCounted
## Builds the Props node: one MultiMesh per model part, from PropPlacer output.
## Usage: add_child(PropsBuilder.new().build(map, "<repo>/assets", scatter))

var stats: Dictionary = {}


func build(m: MapData, assets_dir: String, scatter: MapScatter = null, water_roads: WaterRoads = null) -> Node3D:
	var lib := PropLibrary.new(assets_dir)
	var placements := PropPlacer.place(m, scatter, water_roads)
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
	stats = {"props_placed": placed, "props_requested": placements.size(),
		"kinds": by_entity.size(), "missing_models": lib.missing}
	return node
