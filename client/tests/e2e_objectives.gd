extends SceneTree
## Live check of the relic against a real server and bridge:
##   gorgo_server & gorgo_client_bridge --server 127.0.0.1:7000 --faction sparta &   (bridge started from the repo root)
##   a second bridge `--faction thebes` must be running so the match starts
##   xvfb-run -a godot --path client --rendering-driver opengl3 -s res://tests/e2e_trade.gd -- out.png
## Walks the hero to the relic (objective kind 2), checks it is carried, walks to the shop, gives it to Thebes and checks
## the reward (60 Drachma by default) arrived; saves a screenshot of the Spartan HUD on the way. Exits 0 only on success.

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
			print("e2e: stuck at ", Vector2(float(h[1]), float(h[2])), " heading for ", target)
			return false
	return false


func _initialize() -> void:
	_run.call_deferred()  # the root is not in the tree yet here, so Net cannot start


func _run() -> void:
	var out: String = OS.get_cmdline_user_args()[0] if OS.get_cmdline_user_args().size() > 0 else "/tmp/objectives_e2e.png"
	root.size = Vector2i(1280, 720)
	var net := root.get_node("Net")
	net.start_real(1)
	var t0 := Time.get_ticks_msec()
	while net.world.get("objectives", []).is_empty() or _hero(net).is_empty() or not net.world.has("shop"):
		await process_frame
		if Time.get_ticks_msec() - t0 > 15000:
			print("e2e: no objectives or no hero in the world"); quit(1); return
	var relic: Array = []
	var beasts := 0
	var stones := 0
	for o in net.world["objectives"]:
		if int(o[1]) == 2: relic = o
		if int(o[1]) == 1: beasts += 1
		if int(o[1]) == 3: stones += 1
	print("e2e: ", beasts, " beasts, ", stones, " stones, relic ", relic)
	if relic.is_empty() or stones != 3 or beasts < 1:
		print("e2e: objectives missing"); quit(1); return
	var money := int(net.world["me"].get("drachma", 0))
	# The relic sits in a nook of the mountains that opens to the south: go round by the open ground first.
	var rp := Vector2(float(relic[2]), float(relic[3]))
	if not await _walk_to(net, Vector2(rp.x, rp.y + 26.0), 2.0, 90000) or not await _walk_to(net, rp, 1.5, 30000):
		print("e2e: never reached the relic"); quit(1); return
	t0 = Time.get_ticks_msec()
	var carried := false
	while not carried:
		for o in net.world["objectives"]:
			if int(o[1]) == 2 and int(o[5]) == 1: carried = true
		await process_frame
		if Time.get_ticks_msec() - t0 > 5000:
			print("e2e: relic was not picked up"); quit(1); return
	print("e2e: carrying the relic")
	var shop: Dictionary = net.world["shop"]
	var sp := Vector2(float(shop["x"]), float(shop["y"]))
	if not await _walk_to(net, Vector2(rp.x, rp.y + 26.0), 2.0, 30000) or not await _walk_to(net, Vector2(sp.x, rp.y + 26.0), 2.0, 60000) or not await _walk_to(net, sp, 3.0, 60000):
		print("e2e: never reached the shop (hero hp ", _hero(net)[6], ")"); quit(1); return
	net.send_command({"t": "cmd", "type": "buy", "item": 42})  # weapons.h kRelicGiftBase + Thebes
	t0 = Time.get_ticks_msec()
	while int(net.world["me"].get("drachma", 0)) < money + 60:
		await process_frame
		if Time.get_ticks_msec() - t0 > 5000:
			print("e2e: no reward; drachma ", net.world["me"].get("drachma"), " was ", money); quit(1); return
	print("e2e: relic delivered, drachma ", net.world["me"]["drachma"])
	var scene: PackedScene = load("res://scenes/fps/fps_view.tscn") if ResourceLoader.exists("res://scenes/fps/fps_view.tscn") else null
	if scene != null:
		var view := scene.instantiate()
		root.add_child(view)
		for i in 40:
			await process_frame
		await RenderingServer.frame_post_draw
		root.get_viewport().get_texture().get_image().save_png(out)
	quit(0)
