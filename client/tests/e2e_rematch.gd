## Live check of match end and rematch for one seat: play to the end, wait for the next match, and see that the view
## carries on (any script error fails the run in the wrapper below). Needs a short match:
##   gorgo_server --match-seconds 25 & gorgo_client_bridge --server 127.0.0.1:7000 &
##   xvfb-run -a godot --path client --rendering-driver opengl3 -s res://tests/e2e_rematch.gd -- <seat> [out-prefix]
## tools/test_rematch.sh runs every seat.
extends SceneTree

const SEATS := {"sparta": 1, "thebes": 2, "gods": 4, "merchants": 5, "spectate": 6, "athens": 8}


func _initialize() -> void:
	_run.call_deferred()


func _run() -> void:
	var args := OS.get_cmdline_user_args()
	var seat := args[0] if args.size() > 0 else "thebes"
	var out := args[1] if args.size() > 1 else "/tmp/rematch_" + seat
	root.size = Vector2i(1280, 720)
	var net := root.get_node("Net")
	net.set_meta("args", {"nointro": true})
	net.start_real(SEATS[seat])
	var scene: Node = load("res://scenes/fps/fps_view.tscn" if seat == "sparta" else "res://scenes/rts/rts_view.tscn").instantiate()
	root.add_child(scene)
	var rematches := [0]
	net.new_match.connect(func() -> void: rematches[0] += 1)
	if not await _until(func() -> bool: return int(net.world.get("match", {}).get("phase", 0)) == 2, 90.0):
		print("FAIL the match never ended: %s" % str(net.world.get("match", {})))
		quit(1)
		return
	await create_timer(1.0).timeout
	root.get_texture().get_image().save_png(out + "_end.png")
	var t_end := Time.get_ticks_msec()
	var ok := await _until(func() -> bool:
		var m: Dictionary = net.world.get("match", {})
		return rematches[0] > 0 and int(m.get("phase", 0)) == 1, 40.0)
	print("new match seen %.1f s after the screenshot of the end, left %s, fps %d" % [(Time.get_ticks_msec() - t_end) / 1000.0, str(net.world.get("match", {}).get("left")), Engine.get_frames_per_second()])
	await create_timer(3.0).timeout
	root.get_texture().get_image().save_png(out + "_next.png")
	var w: Dictionary = net.world
	print("%s: rematches %d, match %s, me %s, units %d buildings %d" % [seat, rematches[0], str(w.get("match", {})), str(w.get("me", {})).left(160), (w.get("units", []) as Array).size(), (w.get("buildings", []) as Array).size()])
	quit(0 if ok else 1)


func _until(cond: Callable, secs: float) -> bool:
	var t0 := Time.get_ticks_msec()
	while not cond.call():
		if Time.get_ticks_msec() - t0 > secs * 1000.0:
			return false
		await process_frame
	return true
