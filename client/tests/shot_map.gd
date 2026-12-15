extends SceneTree
## xvfb-run godot --path client --script tests/shot_map.gd -- <map> <out.png> [view]
var mv: MapView
func _init() -> void:
	var args := OS.get_cmdline_user_args()
	var mp: String = args[0]; var out: String = args[1]; var view := args[2] if args.size() > 2 else "high"
	root.size = Vector2i(1280, 800)
	mv = MapView.new()
	root.add_child(mv)
	mv.load_map(mp)
	var env := Environment.new()
	env.background_mode = Environment.BG_COLOR
	env.background_color = Color("b9c9d0")
	env.ambient_light_source = Environment.AMBIENT_SOURCE_COLOR
	env.ambient_light_color = Color("c8d0d8")
	env.ambient_light_energy = 0.55
	var we := WorldEnvironment.new(); we.environment = env; root.add_child(we)
	var sun := DirectionalLight3D.new()
	sun.rotation_degrees = Vector3(-50, -35, 0); sun.light_energy = 1.1
	root.add_child(sun)
	var cam := Camera3D.new()
	root.add_child(cam)
	var c := mv.world_size() * 0.5
	if view == "high":
		cam.look_at_from_position(Vector3(c.x, 150, c.y + 105), Vector3(c.x, 0, c.y - 8))
	else:
		cam.look_at_from_position(Vector3(c.x - 40, 30, c.y + 70), Vector3(c.x, 2, c.y - 10))
	cam.far = 1000
	for i in 4:
		await process_frame
	await RenderingServer.frame_post_draw
	root.get_viewport().get_texture().get_image().save_png(out)
	quit()
