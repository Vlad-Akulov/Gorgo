extends SceneTree
## A live client of the real server: listens on a loopback UDP port for gorgo_client_bridge's JSON ("world" messages
## carry `monsters`, docs/bridge.md), feeds them to MonstersBuilder and renders the animated monsters. Prints, once a
## second, where each monster is, whether it follows the server or its local stand-in, and how far the server's
## packet was from the local path (0 cm: both sides computed the same path). Kill the server mid-run to watch the
## offline fallback take over after 5 s.
##   game/tools/live_wander.sh   runs the whole thing (server, bridge, this script)
##   godot --path client --rendering-driver opengl3 --script res://godot_map/monsters/live_wander.gd -- <out_dir> <godot_port> <seconds> [shot_at_s ...]

func _initialize() -> void:
	var args := OS.get_cmdline_user_args()
	var out_dir: String = args[0]
	var port := int(args[1])
	var seconds := float(args[2])
	var shots: Array = []
	for i in range(3, args.size()):
		shots.append(float(args[i]))
	var repo := ProjectSettings.globalize_path("res://").path_join("..").simplify_path()
	DirAccess.make_dir_recursive_absolute(out_dir)
	# the server's test arena (its sim map) plus the monster roster it was started with
	var m := MapData.load_file(repo.path_join("game/tests/data/test_arena.json"))
	m.monsters = MapData.monsters_from_file(repo.path_join("game/tests/data/arena_monsters_hostile.json"))
	var world_root := Node3D.new()
	world_root.add_child(MapMesh.build_node(m))
	var mb := MonstersBuilder.new()
	mb.animated = true
	mb.manual_step = true
	world_root.add_child(mb.build(m, repo.path_join("assets"), 0))
	var fxl := AttackFx.new().setup(m)
	world_root.add_child(fxl)
	var fx_shot := false
	var sun := DirectionalLight3D.new()
	sun.rotation_degrees = Vector3(-50, -35, 0)
	world_root.add_child(sun)
	var we := WorldEnvironment.new()
	we.environment = Environment.new()
	we.environment.background_mode = Environment.BG_COLOR
	we.environment.background_color = Color("b9c9d0")
	we.environment.ambient_light_source = Environment.AMBIENT_SOURCE_COLOR
	we.environment.ambient_light_color = Color("c8d0d8")
	we.environment.ambient_light_energy = 0.55
	world_root.add_child(we)
	var cam := Camera3D.new()
	cam.far = 1000
	world_root.add_child(cam)
	get_root().add_child(world_root)
	cam.current = true
	var udp := PacketPeerUDP.new()
	if udp.bind(port, "127.0.0.1") != OK:
		push_error("cannot listen on %d" % port)
		quit(1)
		return
	var lib := PropLibrary.new(repo.path_join("assets"))
	var t_start := Time.get_ticks_msec()
	var last_t := t_start
	var last_report := -1.0
	var wander_tick := 0
	var last_rows: Array = []
	var welcomed := false
	var shot_i := 0
	var n_world := 0
	var clock_tick := 0
	var last_tick_ms := Time.get_ticks_msec()
	var ids := ["wolves", "chimaera_near", "harpies_roost"]
	while (Time.get_ticks_msec() - t_start) / 1000.0 < seconds:
		await process_frame
		var now := Time.get_ticks_msec()
		var dt := minf((now - last_t) / 1000.0, 0.1)
		last_t = now
		while udp.get_available_packet_count() > 0:
			var msg: Variant = JSON.parse_string(udp.get_packet().get_string_from_utf8())
			if typeof(msg) != TYPE_DICTIONARY:
				continue
			if msg.get("t") == "welcome" and not welcomed:
				welcomed = true
				mb.set_match_seed(int(msg.get("seed", 0)))
				print("welcome: match seed %d, map %s" % [int(msg.get("seed", 0)), str(msg.get("map", ""))])
			elif msg.get("t") == "world" and welcomed:
				wander_tick = mb.apply_world_message(msg, 60)
				last_rows = msg.get("monsters", [])
				fxl.apply_world_message(msg)
				n_world += 1
		# between packets the wander clock keeps running at 20 Hz, like a client between snapshots
		if n_world > 0:
			clock_tick = maxi(clock_tick, wander_tick) + (1 if now - last_tick_ms >= 50 else 0)
			if now - last_tick_ms >= 50:
				last_tick_ms = now
			mb.update(clock_tick)
		mb.advance(dt)
		fxl.advance(dt)
		if not fx_shot and out_dir != "":
			for fid in fxl.nodes:  # the first breath cone: look at it from behind and above
				if fxl.nodes[fid]["shape"] == AttackFx.SHAPE_CONE and float(fxl.nodes[fid]["age"]) > 1.0:
					var cn: Node3D = fxl.nodes[fid]["node"]
					var back := cn.transform.basis.z
					cam.look_at_from_position(cn.position + back * 9.0 + Vector3(0, 7.0, 0), cn.position - back * 5.0)
					await process_frame
					await RenderingServer.frame_post_draw
					var cpath := out_dir.path_join("live_fx_cone.png")
					get_root().get_texture().get_image().save_png(cpath)
					print("shot %s" % cpath)
					fx_shot = true
					break
		var elapsed := (now - t_start) / 1000.0
		if elapsed - last_report >= 1.0 and n_world > 0:
			last_report = elapsed
			var parts: PackedStringArray = []
			for row in last_rows:
				var id := mb._id_of_agent(int(row[0]))
				var e: Dictionary = mb.entries[id]
				var src := mb.source_of(id, clock_tick)
				var local: Vector2 = mb._local_state(e, wander_tick)["pos"]
				var off := roundi((local * 100.0 - Vector2(int(row[1]), int(row[2]))).length())
				parts.append("%s[%s, %d cm from local]" % [id, src, off])
			print("t=%4.1fs wander tick %d: %s" % [elapsed, wander_tick, ", ".join(parts)])
		if shot_i < shots.size() and elapsed >= shots[shot_i] and n_world > 0:
			var id: String = ids[shot_i % ids.size()]
			var node: Node3D = mb.entries[id]["node"]
			var ent: String = mb.entries[id]["entity"]
			var hm := float(lib.manifest.get(ent, {}).get("height_m", 2.0))
			var r := maxf(lib.radius_m(ent), hm * 0.6)
			var fwd := -node.transform.basis.z
			var side := fwd.cross(Vector3.UP).normalized()
			var focus := node.position + Vector3(0, hm * 0.45, 0)
			cam.look_at_from_position(focus + (side + fwd * 0.35).normalized() * r * 4.5 + Vector3(0, hm * 0.4, 0), focus)
			await process_frame
			await RenderingServer.frame_post_draw
			var path := out_dir.path_join("live_%02d_%s_%s.png" % [shot_i, id, mb.source_of(id, wander_tick)])
			get_root().get_texture().get_image().save_png(path)
			print("shot %s" % path)
			shot_i += 1
	print("done: %d world messages with monsters" % n_world)
	quit()
