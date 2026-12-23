extends SceneTree
## Live check of goods: kill a beast with javelins (goods > 0 in `me`), walk to the shop, sell (T key's command),
## and check goods went to 0 and drachma rose. Also checks the world carries the neutral port.
##   gorgo_server, `--faction sparta` bridge started from the repo root, a `--faction thebes` bridge (match start)
##   xvfb-run -a godot --path client --rendering-driver opengl3 -s res://tests/e2e_goods.gd

func _hero(net: Node) -> Array:
	return net.local_hero()


func _yaw(d: Vector2) -> int:
	return int(fposmod(atan2(d.y, d.x), TAU) / TAU * 65536.0) & 0xFFFF


func _walk_to(net: Node, target: Vector2, reach: float, limit_ms: int) -> bool:
	var t0 := Time.get_ticks_msec()
	while true:
		var h := _hero(net)
		var d := target - Vector2(float(h[1]), float(h[2]))
		if d.length() < reach:
			net.send_input(0, 0, 0, 0, 0)
			return true
		net.send_input(0, 127, _yaw(d), 0, 0)
		await process_frame
		if Time.get_ticks_msec() - t0 > limit_ms:
			return false
	return false


func _initialize() -> void:
	_run.call_deferred()  # the root is not in the tree yet here, so Net cannot start


func _run() -> void:
	root.size = Vector2i(1280, 720)
	var net := root.get_node("Net")
	net.start_real(1)
	var t0 := Time.get_ticks_msec()
	while net.world.get("objectives", []).is_empty() or _hero(net).is_empty():
		await process_frame
		if Time.get_ticks_msec() - t0 > 15000:
			print("e2e: no objectives or hero"); quit(1); return
	if not net.world.has("port"):
		print("e2e: no port in the world"); quit(1); return
	print("e2e: port ", net.world["port"])
	var h := _hero(net)
	var hp := Vector2(float(h[1]), float(h[2]))
	var beasts: Array = []
	for o in net.world["objectives"]:
		if int(o[1]) == 1:
			beasts.append(o)
	beasts.sort_custom(func(a, b): return hp.distance_to(Vector2(float(a[2]), float(a[3]))) < hp.distance_to(Vector2(float(b[2]), float(b[3]))))
	var shop: Dictionary = net.world["shop"]
	var shop_at := Vector2(float(shop["x"]), float(shop["y"]))
	for b in beasts:
		var id := int(b[0])
		print("e2e: hunting beast ", id)
		if not await _walk_to(net, Vector2(float(b[2]), float(b[3])), 40.0, 90000):
			continue
		t0 = Time.get_ticks_msec()
		while int(net.world["me"].get("goods", 0)) <= 0 and Time.get_ticks_msec() - t0 < 25000:
			var cur := Vector2(float(b[2]), float(b[3]))
			for o in net.world["objectives"]:
				if int(o[0]) == id:
					cur = Vector2(float(o[2]), float(o[3]))
			var hh := _hero(net)
			var mine := Vector2(float(hh[1]), float(hh[2]))
			var d := cur - mine
			# fire (button 1) every frame, back off when it gets within 12 m
			net.send_input(0, 127 if d.length() > 16.0 else 0, _yaw(d), 0, 1)
			await process_frame
		if int(net.world["me"].get("goods", 0)) > 0:
			break
	var goods := int(net.world["me"].get("goods", 0))
	print("e2e: goods ", goods)
	if goods <= 0:
		print("e2e: no goods from the hunt"); quit(1); return
	var drachma := int(net.world["me"].get("drachma", 0))
	if not await _walk_to(net, shop_at, 3.0, 120000):
		print("e2e: never reached the shop"); quit(1); return
	net.send_command({"t": "cmd", "type": "sell"})
	t0 = Time.get_ticks_msec()
	while int(net.world["me"].get("goods", 0)) > 0:
		await process_frame
		if Time.get_ticks_msec() - t0 > 5000:
			print("e2e: the shop never bought"); quit(1); return
	var after := int(net.world["me"].get("drachma", 0))
	print("e2e: sold ", goods, " goods, drachma ", drachma, " -> ", after)
	quit(0 if after >= drachma + goods * 4 else 1)
