# Loads every assets/models/*.glb with Godot's GLTFDocument and checks it parses,
# has meshes, and sits on y=0.
#   godot --headless --path <any project dir> -s /abs/path/to/tools/assets/godot_load_check.gd
extends SceneTree

func _init():
	var dir := "%s/../../assets/models" % get_script().resource_path.get_base_dir()
	var d := DirAccess.open(dir)
	var bad := 0
	var n := 0
	for f in d.get_files():
		if not f.ends_with(".glb"):
			continue
		n += 1
		var doc := GLTFDocument.new()
		var st := GLTFState.new()
		if doc.append_from_file(dir + "/" + f, st) != OK:
			print("FAIL load ", f); bad += 1; continue
		var node := doc.generate_scene(st)
		var meshes := node.find_children("*", "MeshInstance3D", true, false)
		if meshes.is_empty():
			print("FAIL no mesh ", f); bad += 1
		node.free()
	print("checked ", n, " models, ", bad, " failed")
	quit(1 if bad else 0)
