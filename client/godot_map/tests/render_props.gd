extends SceneTree
## Renders a top-down view to a PNG (needs a display or xvfb):
## godot --path client --script res://godot_map/tests/render_props.gd -- <map.json> <out.png> [height_m]
func _initialize() -> void:
	var args := OS.get_cmdline_user_args()
	var repo := ProjectSettings.globalize_path("res://").path_join("..").simplify_path()
	var m := MapData.load_file(args[0])
	var root := MapMesh.build_node(m)
	var dir: String = args[0].get_base_dir()
	var sc: MapScatter = MapScatter.load_dir(dir) if FileAccess.file_exists(dir.path_join("scatter.bin")) else null
	var wr: WaterRoads = WaterRoads.load_dir(dir, m) if FileAccess.file_exists(dir.path_join("roads_rivers.json")) else null
	root.add_child(PropsBuilder.new().build(m, repo.path_join("assets"), sc, wr))
	get_root().add_child(root)
	var sun := DirectionalLight3D.new()
	sun.rotation_degrees = Vector3(-55, -30, 0)
	root.add_child(sun)
	var env := WorldEnvironment.new()
	env.environment = Environment.new()
	env.environment.background_mode = Environment.BG_COLOR
	env.environment.background_color = Color(0.1, 0.15, 0.2)
	env.environment.ambient_light_source = Environment.AMBIENT_SOURCE_COLOR
	env.environment.ambient_light_color = Color(0.6, 0.6, 0.65)
	root.add_child(env)
	var cam := Camera3D.new()
	var sz := m.size_m()
	cam.far = 10000.0
	var from := Vector3(sz.x * 0.5, float(args[2]) if args.size() > 2 else sz.y * 0.9, sz.y * 0.5 + sz.y * 0.35)
	root.add_child(cam)
	cam.current = true
	cam.look_at_from_position(from, Vector3(sz.x * 0.5, 0, sz.y * 0.5))
	get_root().size = Vector2i(1280, 800)
	await create_timer(0.5).timeout
	await process_frame
	await process_frame
	get_root().get_texture().get_image().save_png(args[1])
	quit()
