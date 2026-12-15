class_name GorgoPropLibrary
extends RefCounted
## Loads placeholder models named in assets/manifest.json straight from the .glb
## files at run time (no editor import step), flattened to {mesh, xform} parts.

var assets_dir: String
var manifest: Dictionary = {}  # entity -> manifest row
var _parts: Dictionary = {}  # entity -> Array[{mesh, xform}]
var missing: PackedStringArray = PackedStringArray()


func _init(dir: String) -> void:
	assets_dir = dir
	var text := FileAccess.get_file_as_string(dir.path_join("manifest.json"))
	var rows: Variant = JSON.parse_string(text)
	if typeof(rows) != TYPE_ARRAY:
		push_error("GorgoPropLibrary: cannot read manifest.json in %s" % dir)
		return
	for r in rows:
		manifest[str(r["entity"])] = r


func has_entity(entity: String) -> bool:
	return not parts(entity).is_empty()


func radius_m(entity: String) -> float:
	return float(manifest.get(entity, {}).get("radius_m", 1.0))


## Array of {mesh: Mesh, xform: Transform3D}; empty if the model is unavailable.
func parts(entity: String) -> Array:
	if _parts.has(entity):
		return _parts[entity]
	var result: Array = []
	_parts[entity] = result
	if not manifest.has(entity):
		missing.append(entity + " (not in manifest)")
		return result
	var file := assets_dir.path_join(str(manifest[entity]["file"]))
	if not FileAccess.file_exists(file):
		missing.append(entity + " (file missing)")
		return result
	var doc := GLTFDocument.new()
	var state := GLTFState.new()
	if doc.append_from_file(file, state) != OK:
		missing.append(entity + " (glb unreadable)")
		return result
	var root := doc.generate_scene(state)
	if root == null:
		missing.append(entity + " (glb empty)")
		return result
	_collect(root, Transform3D.IDENTITY, result)
	root.free()
	if result.is_empty():
		missing.append(entity + " (no meshes)")
	return result


func _collect(node: Node, parent_xf: Transform3D, out: Array) -> void:
	var xf := parent_xf
	if node is Node3D:
		xf = parent_xf * (node as Node3D).transform
	if node is MeshInstance3D and (node as MeshInstance3D).mesh != null:
		out.append({"mesh": (node as MeshInstance3D).mesh, "xform": xf})
	for c in node.get_children():
		_collect(c, xf, out)
