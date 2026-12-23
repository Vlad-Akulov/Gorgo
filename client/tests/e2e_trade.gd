extends SceneTree
## Live check of the build-up objectives and the shop against a real server and bridge:
##   gorgo_server & gorgo_client_bridge --server 127.0.0.1:7000 --faction sparta &   (bridge started from the repo root)
##   a second bridge `--faction thebes` must be running so the match starts
##   xvfb-run -a godot --path client --rendering-driver opengl3 -s res://tests/e2e_trade.gd -- out.png
## Walks the hero to the nearest shrine until drachma rises, walks to the shop, buys hero HP (item 1), saves a
## screenshot of the Spartan HUD at the shop, and exits 0 only if the drachma and the hp level moved on the server.

func _hero(net: Node) -> Array:
	return net.local_hero()


func _walk_to(net: Node, target: Vector2, reach: float, limit_ms: int) -> bool:
	var t0 := Time.get_ticks_msec()
	while true:
		var h := _hero(net)
		var d := target - Vector2(float(h[1]), float(h[2]))
		if d.length() < reach:
			net.send_input(0, 0, 0, 0, 0)
			return true
		var yaw := int(fposmod(atan2(d.y, d.x), TAU) / TAU * 65536.0) & 0xFFFF
		net.send_input(0, 127, yaw, 0, 0)
		await process_frame
		if Time.get_ticks_msec() - t0 > limit_ms:
			return false
	return false


func _initialize() -> void:
	_run.call_deferred()  # the root is not in the tree yet here, so Net cannot start


func _run() -> void:
	var out: String = OS.get_cmdline_user_args()[0] if OS.get_cmdline_user_args().size() > 0 else "/tmp/trade_e2e.png"
	root.size = Vector2i(1280, 720)
	var net := root.get_node("Net")
	net.start_real(1)
	var t0 := Time.get_ticks_msec()
	while net.world.get("shrines", []).is_empty() or _hero(net).is_empty():
		await process_frame
		if Time.get_ticks_msec() - t0 > 15000:
			print("e2e: no shrines or no hero in the world"); quit(1); return
	var shrines: Array = net.world["shrines"]
	var h := _hero(net)
	var hp := Vector2(float(h[1]), float(h[2]))
	var todo: Array = shrines.duplicate()
	todo.sort_custom(func(x, y): return hp.distance_to(Vector2(float(x[1]), float(x[2]))) < hp.distance_to(Vector2(float(y[1]), float(y[2]))))
	# Hero HP costs 40 and a shrine pays 30, so take shrines until there is enough.
	for best in todo:
		if int(net.world["me"].get("drachma", 0)) >= 40:
			break
		print("e2e: going to shrine ", best)
		var before := int(net.world["me"].get("drachma", 0))
		if not await _walk_to(net, Vector2(float(best[1]), float(best[2])), 2.0, 90000):
			print("e2e: never reached the shrine"); quit(1); return
		t0 = Time.get_ticks_msec()
		while int(net.world["me"].get("drachma", 0)) <= before:
			await process_frame
			if Time.get_ticks_msec() - t0 > 15000:
				print("e2e: standing on the shrine paid nothing"); quit(1); return
	var money := int(net.world["me"]["drachma"])
	print("e2e: shrine paid, drachma ", money)
	var shop: Dictionary = net.world["shop"]
	if not await _walk_to(net, Vector2(float(shop["x"]), float(shop["y"])), 3.0, 90000):
		print("e2e: never reached the shop"); quit(1); return
	net.send_command({"t": "cmd", "type": "buy", "item": 1})
	t0 = Time.get_ticks_msec()
	while int((net.world["me"].get("lv", [0]) as Array)[0]) < 1:
		await process_frame
		if Time.get_ticks_msec() - t0 > 5000:
			print("e2e: buy did not raise the hero hp level; drachma ", net.world["me"].get("drachma"), " (shrine paid ", money, ")"); quit(1); return
	print("e2e: bought hero hp, drachma now ", net.world["me"]["drachma"])
	var scene: PackedScene = load("res://scenes/fps/fps_view.tscn") if ResourceLoader.exists("res://scenes/fps/fps_view.tscn") else null
	if scene != null:
		var view := scene.instantiate()
		root.add_child(view)
		for i in 40:
			await process_frame
		await RenderingServer.frame_post_draw
		root.get_viewport().get_texture().get_image().save_png(out)
	quit(0)
