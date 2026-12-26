extends SceneTree
## Live check of unit animation against a real server and bridge (a Theban bot supplies the units):
##   gorgo_server & gorgo_client_bridge --server 127.0.0.1:7000 --faction sparta &   (bridge started from the repo root)
##   xvfb-run -a godot --path client --rendering-driver opengl3 -s res://tests/e2e_troops.gd -- out.png
## Walks the hero toward the Theban side until units are replicated, then watches the first-person view for 12 s and requires at least two different animation states on units.
## Exits 0 only if it does.

func _hero(net: Node) -> Array:
	return net.local_hero()


func _initialize() -> void:
	_run.call_deferred()  # the root is not in the tree yet here, so Net cannot start


func _run() -> void:
	var out: String = OS.get_cmdline_user_args()[0] if OS.get_cmdline_user_args().size() > 0 else "/tmp/troops_e2e.png"
	root.size = Vector2i(1280, 720)
	var net := root.get_node("Net")
	net.start_real(1)
	var t0 := Time.get_ticks_msec()
	while _hero(net).is_empty():
		await process_frame
		if Time.get_ticks_msec() - t0 > 15000:
			print("e2e: no hero"); quit(1); return
	var scene: PackedScene = load("res://scenes/fps/fps_view.tscn")
	var view := scene.instantiate()
	root.add_child(view)
	# Walk north (toward the Thebans) until their units show up.
	t0 = Time.get_ticks_msec()
	while net.world.get("units", []).is_empty():
		var h := _hero(net)
		net.send_input(0, 127, int(fposmod(-PI / 2.0, TAU) / TAU * 65536.0) & 0xFFFF, 0, 0)
		await process_frame
		if Time.get_ticks_msec() - t0 > 120000:
			print("e2e: never saw a unit; hero at ", Vector2(float(h[1]), float(h[2]))); quit(1); return
	var states := {}
	var frames := 0
	t0 = Time.get_ticks_msec()
	while Time.get_ticks_msec() - t0 < 12000:
		await process_frame
		frames += 1
		for id in view._entities:
			var e: Dictionary = view._entities[id]
			if e.has("anim") and e["anim"] != null:
				states[(e["anim"] as MonsterAnim).state] = true
	print("e2e: animation states seen on units: ", states.keys())
	await RenderingServer.frame_post_draw
	root.get_viewport().get_texture().get_image().save_png(out)
	quit(0 if states.size() >= 2 else 1)
