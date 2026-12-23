extends SceneTree
## Live check of the Gods seat. Needs: gorgo_server, bridges for --faction sparta, thebes and gods (gods on
## the default ports below; started from the repo root):
##   xvfb-run -a godot --path client --rendering-driver opengl3 -s res://tests/e2e_gods.gd -- out.png
## Opens the RTS view as the Gods, casts Lame foot, then Earthquake on the map centre, and exits 0 only if
## Devotion dropped and the curse shows in the world JSON.

func _initialize() -> void:
	_run.call_deferred()  # the root is not in the tree yet here, so Net cannot start


func _run() -> void:
	var out: String = OS.get_cmdline_user_args()[0] if OS.get_cmdline_user_args().size() > 0 else "/tmp/gods_e2e.png"
	root.size = Vector2i(1280, 720)
	var net := root.get_node("Net")
	net.start_real(4)
	var t0 := Time.get_ticks_msec()
	while not net.world.has("me") or not net.world["me"].has("devotion"):
		await process_frame
		if Time.get_ticks_msec() - t0 > 15000:
			print("e2e: no gods world (me=", net.world.get("me", {}), ")"); quit(1); return
	var start := int(net.world["me"]["devotion"])
	print("e2e: devotion ", start)
	var scene: Node = load("res://scenes/rts/rts_view.tscn").instantiate() if ResourceLoader.exists("res://scenes/rts/rts_view.tscn") else null
	if scene == null:
		print("e2e: no rts scene"); quit(1); return
	root.add_child(scene)
	for i in 30:
		await process_frame
	var panel = scene.gods_panel
	if panel == null:
		print("e2e: no gods panel"); quit(1); return
	panel._pick(1)
	panel._pick(4)
	await process_frame
	panel.consume_click(Vector2(640, 360))
	t0 = Time.get_ticks_msec()
	while float(net.world.get("curses", {}).get("lame", 0)) <= 0.0:
		await process_frame
		if Time.get_ticks_msec() - t0 > 5000:
			print("e2e: lame foot never showed: ", net.world.get("curses", {}), " ", net.world["me"]); quit(1); return
	for i in 20:
		await process_frame
	var now := int(net.world["me"]["devotion"])
	print("e2e: devotion ", now, " curses ", net.world["curses"], " cd ", net.world["me"].get("cd"))
	root.get_viewport().get_texture().get_image().save_png(out)
	var cds: Array = net.world["me"].get("cd", [])
	if cds.size() != 12:
		print("e2e: expected 12 cooldowns, got ", cds); quit(1); return
	quit(0 if now < start else 1)
