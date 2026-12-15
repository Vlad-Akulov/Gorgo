extends SceneTree
## LIBGL_ALWAYS_SOFTWARE=1 xvfb-run -a godot --path client/godot_map --rendering-driver opengl3 \
##   --script res://godot_map/monsters/render_monsters.gd -- <out.png> [monster_id] [tick]
func _initialize() -> void:
	var args := OS.get_cmdline_user_args()
	var repo := ProjectSettings.globalize_path("res://").path_join("..").simplify_path()
	var m := MapData.load_file(repo.path_join("maps/crete_proto/map.json"))
	var root := MapMesh.build_node(m)
	var mb := MonstersBuilder.new()
	var tick := int(args[2]) if args.size() > 2 else 3000
	root.add_child(mb.build(m, repo.path_join("assets"), tick))
	var id: String = args[1] if args.size() > 1 else "talos"
	var target: Node3D = mb.entries[id]["node"]
	var sun := DirectionalLight3D.new()
	sun.rotation_degrees = Vector3(-45, -30, 0)
	root.add_child(sun)
	var env := WorldEnvironment.new()
	env.environment = Environment.new()
	env.environment.background_mode = Environment.BG_COLOR
	env.environment.background_color = Color(0.45, 0.6, 0.8)
	env.environment.ambient_light_source = Environment.AMBIENT_SOURCE_COLOR
	env.environment.ambient_light_color = Color(0.6, 0.6, 0.65)
	root.add_child(env)
	var cam := Camera3D.new()
	root.add_child(cam)
	var r: float = PropLibrary.new(repo.path_join("assets")).radius_m(mb.entries[id]["entity"])
	var fwd := -target.transform.basis.z
	var side := fwd.cross(Vector3.UP).normalized()
	var tp := target.position + Vector3(0, r * 1.2, 0)
	get_root().add_child(root)
	cam.current = true
	cam.look_at_from_position(tp + (side + fwd * 0.6).normalized() * r * 5.0 + Vector3(0, r * 0.8, 0), tp)
	get_root().size = Vector2i(1024, 768)
	await create_timer(0.5).timeout
	await process_frame
	await process_frame
	get_root().get_texture().get_image().save_png(args[0])
	quit()
