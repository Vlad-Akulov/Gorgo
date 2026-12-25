extends SceneTree
## Writes maps/<name>.solids.json, the circles the server treats as solid, from the client's own prop placement.
## Run after changing a map or PropPlacer:  godot --headless --path client -s res://godot_map/export_solids.gd
## With `-- --check` it writes nothing and fails if the file is out of date.

const MAPS := ["proto0"]

func _initialize() -> void:
	var repo := ProjectSettings.globalize_path("res://").path_join("..").simplify_path()
	var check := "--check" in OS.get_cmdline_user_args()
	var stale := 0
	for name in MAPS:
		var m := MapData.load_file(repo.path_join("maps/%s.json" % name))
		var placed := PropPlacer.place(m)
		var text := JSON.stringify({"solids": PropPlacer.solids(placed), "sites": PropPlacer.sites(placed)}) + "\n"
		var path := repo.path_join("maps/%s.solids.json" % name)
		if check:
			if FileAccess.get_file_as_string(path) != text:
				print("stale: ", path); stale += 1
		else:
			FileAccess.open(path, FileAccess.WRITE).store_string(text)
			print("wrote ", path)
	quit(1 if stale > 0 else 0)
