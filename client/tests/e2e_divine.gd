extends SceneTree
## Live check of Daimons, beast kinds and textures. Needs: gorgo_server --no-gods-bot, one gorgo_client_bridge
## (the Godot hello picks the seat), started from the repo root:
##   xvfb-run -a godot --path client --rendering-driver opengl3 -s res://tests/e2e_divine.gd -- out.png
## Opens the RTS view as the Gods, sends a Daimon beside a shrine, and exits 0 once the world shows it
## (objective kind 4) and several beast kinds.

func _initialize() -> void:
	_run.call_deferred()  # the root is not in the tree yet here, so Net cannot start


func _run() -> void:
	var out: String = OS.get_cmdline_user_args()[0] if OS.get_cmdline_user_args().size() > 0 else "/tmp/divine_e2e.png"
	root.size = Vector2i(1280, 720)
	var net := root.get_node("Net")
	net.start_real(4)
	var t0 := Time.get_ticks_msec()
	while not net.world.has("me") or not net.world["me"].has("devotion") or net.world.get("shrines", []).is_empty():
		await process_frame
		if Time.get_ticks_msec() - t0 > 15000:
			print("e2e: no gods world"); quit(1); return
	var scene: Node = load("res://scenes/rts/rts_view.tscn").instantiate()
	root.add_child(scene)
	var sh: Array = net.world["shrines"][0]
	scene.camera_focus(Vector2(float(sh[1]), float(sh[2]))) if scene.has_method("camera_focus") else null
	for i in 30:
		await process_frame
	var panel = scene.gods_panel
	panel._pick(12)
	await process_frame
	var at := Vector2(float(sh[1]) + 3.0, float(sh[2]))
	panel._cast(12, at)
	t0 = Time.get_ticks_msec()
	var found := false
	while not found:
		await process_frame
		for o in net.world.get("objectives", []):
			if int(o[1]) == 5:
				found = true
		if Time.get_ticks_msec() - t0 > 5000:
			print("e2e: no daimon row"); quit(1); return
	var kinds := {}
	for o in net.world.get("objectives", []):
		if int(o[1]) == 1:
			kinds[(int(o[6]) >> 1) & 3] = true
	print("e2e: beast kinds ", kinds.keys(), " cd ", net.world["me"].get("cd"))
	for i in 90:
		await process_frame
	var marks := 0
	var shrines := 0
	for k in scene._trade_marks.keys():
		marks += int(k.begins_with("div"))
		shrines += int(k.begins_with("shrine"))
	print("e2e: daimon models ", marks, " shrine models ", shrines)
	if marks < 1 or shrines < 1:
		quit(1); return
	root.get_viewport().get_texture().get_image().save_png(out)
	quit(0 if kinds.size() >= 3 else 1)
