extends SceneTree
## Screenshot of the start menu: `xvfb-run -a godot --path client --rendering-driver opengl3 -s res://tests/shot_menu.gd -- out.png`
func _initialize() -> void:
	var out := "/tmp/menu.png"
	var args := OS.get_cmdline_user_args()
	if args.size() > 0:
		out = args[0]
	var scene: Node = load("res://scenes/main.tscn").instantiate()
	root.add_child(scene)
	for i in 20:
		await process_frame
	await RenderingServer.frame_post_draw
	root.get_viewport().get_texture().get_image().save_png(out)
	print("saved ", out)
	quit()
