extends SceneTree
## Live check of the Labyrinth against a real server and bridge:
##   gorgo_server --maze & gorgo_client_bridge --server 127.0.0.1:7000 --faction sparta &
##   xvfb-run -a godot --path client --rendering-driver opengl3 -s res://tests/e2e_maze.gd -- out.png
## Waits for the maze message, walks the hero to the first gate, presses F (Use), checks the hero is now inside the
## maze (x >= 4096) and that the hallways it cannot see have moved, saves a screenshot from inside, presses F again at the entrance cell and checks it came back.
## Exits 0 only if both crossings happened on the server.

func _hero(net: Node) -> Array:
	return net.local_hero()


func _initialize() -> void:
	_run.call_deferred()  # the root is not in the tree yet here, so Net cannot start


func _run() -> void:
	var out: String = OS.get_cmdline_user_args()[0] if OS.get_cmdline_user_args().size() > 0 else "/tmp/maze_e2e.png"
	root.size = Vector2i(1280, 720)
	await process_frame  # autoloads are not ready before the first frame
	var net := root.get_node("Net")
	net.start_real(1)
	var t0 := Time.get_ticks_msec()
	while net.maze.is_empty() or _hero(net).is_empty():
		await process_frame
		if Time.get_ticks_msec() - t0 > 15000:
			print("e2e: no maze message or no hero (is the server running with --maze?)"); quit(1); return
	var portals: Array = net.maze["portals"]
	print("e2e: maze with ", portals.size(), " portals, first gate at ", portals[0])
	var gate := Vector2(float(portals[0][0]), float(portals[0][1]))
	# Walk to the gate: face it each frame, hold forward, until within reach (no obstacles on the demo's centre line).
	t0 = Time.get_ticks_msec()
	while true:
		var h := _hero(net)
		var pos := Vector2(float(h[1]), float(h[2]))
		var d := gate - pos
		if d.length() < 2.5:
			break
		var yaw := int(fposmod(atan2(d.y, d.x), TAU) / TAU * 65536.0) & 0xFFFF
		net.send_input(0, 127, yaw, 0, 0)
		await process_frame
		if Time.get_ticks_msec() - t0 > 60000:
			print("e2e: did not reach the gate; at ", pos, " gate ", gate); quit(1); return
	print("e2e: at the gate, pressing Use")
	var walls_before := str(net.maze["walls"])
	for i in 20:
		net.send_input(0, 0, 0, 0, 16)
		await process_frame
		if float(_hero(net)[1]) >= 4096.0:
			break
	net.send_input(0, 0, 0, 0, 0)
	await create_timer(0.3).timeout
	var inside := _hero(net)
	if inside.is_empty() or float(inside[1]) < 4096.0:
		print("e2e: Use did not take the hero into the maze: ", inside); quit(1); return
	print("e2e: inside the maze at ", Vector2(float(inside[1]), float(inside[2])))
	# Entering redraws the hallways out of sight; the bridge sends them within its next status (1 s).
	await create_timer(1.5).timeout
	if str(net.maze["walls"]) == walls_before:
		print("e2e: the hallways did not move"); quit(1); return
	print("e2e: hallways moved")
	# The server shows the Minotaur (monster kind 3) to a hero inside; it starts at the chamber, 80 m from this gate.
	var boss := []
	for i in 60:
		for mo in net.world.get("monsters", []):
			if int(mo[6]) == 3:
				boss = mo
		if not boss.is_empty():
			break
		await process_frame
	if boss.is_empty():
		print("e2e: the Minotaur was never replicated"); quit(1); return
	print("e2e: Minotaur at ", Vector2(float(boss[1]) / 100.0, float(boss[2]) / 100.0), " mode ", boss[4])
	var scene: PackedScene = load("res://scenes/fps/fps_view.tscn") if ResourceLoader.exists("res://scenes/fps/fps_view.tscn") else null
	if scene != null:
		var view := scene.instantiate()
		root.add_child(view)
		for i in 40:
			await process_frame
		await RenderingServer.frame_post_draw
		root.get_viewport().get_texture().get_image().save_png(out)
		view.queue_free()
		await process_frame
	# And back out, on a fresh press.
	for i in 20:
		net.send_input(0, 0, 0, 0, 16)
		await process_frame
		if float(_hero(net)[1]) < 4096.0:
			break
	net.send_input(0, 0, 0, 0, 0)
	var back := _hero(net)
	if back.is_empty() or float(back[1]) >= 4096.0:
		print("e2e: Use did not bring the hero back: ", back); quit(1); return
	print("e2e: back on the surface at ", Vector2(float(back[1]), float(back[2])))
	quit(0)
