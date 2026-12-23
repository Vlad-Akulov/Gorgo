extends SceneTree
## Live check of the pocket against a real server and bridge:
##   gorgo_server --pocket-demo & gorgo_client_bridge --server 127.0.0.1:7000 --faction argo &
##   xvfb-run -a godot --path client --rendering-driver opengl3 -s res://tests/e2e_pocket.gd -- out.png
## Waits for the arena, orders unit 0 to walk a few cells, waits for the Argo turn to run it, saves a
## screenshot and exits 0 only if the unit really moved on the server.

func _initialize() -> void:
	_run.call_deferred()  # the root is not in the tree yet here, so Net cannot start


func _run() -> void:
	var out: String = OS.get_cmdline_user_args()[0] if OS.get_cmdline_user_args().size() > 0 else "/tmp/pocket_e2e.png"
	root.size = Vector2i(1280, 720)
	var net := root.get_node("Net")
	net.start_real(3)  # the Argo seat: only it may give orders
	# loaded here, not named: these scripts use the Net autoload, which this file cannot when it is compiled
	var feed: Object = load("res://scripts/pocket/pocket_feed.gd").real(net)
	var v: Control = load("res://scripts/pocket/pocket_view.gd").new()
	v.feed = feed
	v.size = Vector2(1280, 720)
	root.add_child(v)
	var t0 := Time.get_ticks_msec()
	while feed.snapshot().get("waiting", true):
		await process_frame
		if Time.get_ticks_msec() - t0 > 15000:
			print("e2e: no pocket arrived"); quit(1); return
	var u0: Dictionary = feed.snapshot()["units"][0]
	var start: Vector2i = u0["cell"]
	print("e2e: arena ok, unit 0 at ", start, " objective ", feed.snapshot()["objective"])
	# Walk toward the objective, a few cells at a time.
	var goal: Vector2i = feed.snapshot()["objective"]
	var model: Object = feed.model()
	var path: Array = model.find_path(start, goal, v.unit_cells(0))
	var n := mini(4, path.size())
	for i in n:
		feed.add_order(0, {"k": "move", "x": path[i].x, "y": path[i].y})
	var want: Vector2i = path[n - 1]
	await create_timer(1.0).timeout
	print("e2e: ordered ", n, " moves to ", want, ", phase ", feed.snapshot()["phase"])
	v.hover = want
	for i in 3:
		await process_frame
	await RenderingServer.frame_post_draw
	root.get_viewport().get_texture().get_image().save_png(out.replace(".png", "_ordered.png"))
	t0 = Time.get_ticks_msec()
	while feed.snapshot()["units"][0]["cell"] != want:
		await process_frame
		if Time.get_ticks_msec() - t0 > 30000:
			print("e2e: unit did not arrive; at ", feed.snapshot()["units"][0]["cell"], ", phase ", feed.snapshot()["phase"])
			quit(1); return
	print("e2e: unit 0 arrived at ", want, " round ", feed.snapshot()["round"])
	for i in 3:
		await process_frame
	await RenderingServer.frame_post_draw
	root.get_viewport().get_texture().get_image().save_png(out)
	quit(0)
