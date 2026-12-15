extends SceneTree
## LIBGL_ALWAYS_SOFTWARE=1 xvfb-run -a godot --path client/godot_map --rendering-driver opengl3 \
##   --script res://godot_map/labyrinth/render_labyrinth.gd -- <out.png> [top|angle] [seed] [season] [ortho_size] [centre_x_m] [centre_z_m]
func _initialize() -> void:
	var args := OS.get_cmdline_user_args()
	var repo := ProjectSettings.globalize_path("res://").path_join("..").simplify_path()
	var lab := FairLabyrinthGen.generate(int(args[2]) if args.size() > 2 else 12345, int(args[3]) if args.size() > 3 else 7)
	var root := Node3D.new()
	get_root().add_child(root)
	var b := LabyrinthBuilder.new()
	b.y_offset = 0.0
	var lnode := b.build(lab, repo.path_join("assets"), Vector2.ZERO)
	root.add_child(lnode)
	var sun := DirectionalLight3D.new()
	sun.rotation_degrees = Vector3(-60, -30, 0)
	root.add_child(sun)
	var env := WorldEnvironment.new()
	env.environment = Environment.new()
	env.environment.background_mode = Environment.BG_COLOR
	env.environment.background_color = Color(0.1, 0.12, 0.15)
	env.environment.ambient_light_source = Environment.AMBIENT_SOURCE_COLOR
	env.environment.ambient_light_color = Color(0.6, 0.6, 0.65)
	root.add_child(env)
	var cam := Camera3D.new()
	cam.far = 1000.0
	root.add_child(cam)
	var c := Vector3(float(args[5]) if args.size() > 5 else 82.0, 0, float(args[6]) if args.size() > 6 else 82.0)
	if args.size() > 1 and args[1] == "angle":
		cam.look_at_from_position(c + Vector3(0, 70, 95), c + Vector3(0, 0, 10))
	else:
		cam.projection = Camera3D.PROJECTION_ORTHOGONAL
		cam.size = float(args[4]) if args.size() > 4 else 175.0
		cam.look_at_from_position(c + Vector3(0, 200, 0.01), c)
	cam.current = true
	get_root().size = Vector2i(1200, 1200)
	await create_timer(0.5).timeout
	await process_frame
	await process_frame
	get_root().get_texture().get_image().save_png(args[0])
	quit()
