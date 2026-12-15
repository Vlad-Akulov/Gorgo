extends SceneTree
## Animated roaming monsters on a real map, stepped deterministically (no wall clock), one PNG per shot.
##   LIBGL_ALWAYS_SOFTWARE=1 xvfb-run -a -s "-screen 0 1280x720x24" godot --path client \
##     --rendering-driver opengl3 --resolution 960x540 --script res://godot_map/monsters/shot_wander.gd -- \
##     <out_dir> [map.json relative to repo, default maps/crete_proto/map.json] [monster ids comma list] [shots] [seconds between]
## Each shot: advance the 20 Hz sim by <seconds between>, stepping every actor at 1/20 s, then frame the
## monster whose turn it is (ids are cycled) from the side, plus a final wide shot of the whole map.
const DT := 0.05


func _initialize() -> void:
	var args := OS.get_cmdline_user_args()
	var out_dir: String = args[0]
	var repo := ProjectSettings.globalize_path("res://").path_join("..").simplify_path()
	var map_rel: String = args[1] if args.size() > 1 else "maps/crete_proto/map.json"
	var m := MapData.load_file(repo.path_join(map_rel))
	if not m.ok():
		push_error("map load failed: %s" % str(m.errors))
		quit(1)
		return
	DirAccess.make_dir_recursive_absolute(out_dir)
	var root := Node3D.new()
	root.add_child(MapMesh.build_node(m))
	var mb := MonstersBuilder.new()
	mb.animated = true
	mb.manual_step = true
	root.add_child(mb.build(m, repo.path_join("assets"), 0))
	var ids: PackedStringArray = (args[2] as String).split(",") if args.size() > 2 and args[2] != "" else PackedStringArray()
	if ids.is_empty():
		for id in mb.entries:
			if mb.entries[id]["route"] != null or mb.entries[id]["lair"] != null:
				ids.append(id)
	var shots := int(args[3]) if args.size() > 3 else 6
	var gap_s := float(args[4]) if args.size() > 4 else 6.0
	var sun := DirectionalLight3D.new()
	sun.rotation_degrees = Vector3(-50, -35, 0)
	sun.light_energy = 1.1
	root.add_child(sun)
	var we := WorldEnvironment.new()
	we.environment = Environment.new()
	we.environment.background_mode = Environment.BG_COLOR
	we.environment.background_color = Color("b9c9d0")
	we.environment.ambient_light_source = Environment.AMBIENT_SOURCE_COLOR
	we.environment.ambient_light_color = Color("c8d0d8")
	we.environment.ambient_light_energy = 0.55
	root.add_child(we)
	var cam := Camera3D.new()
	cam.far = 4000
	root.add_child(cam)
	get_root().add_child(root)
	cam.current = true
	var lib := PropLibrary.new(repo.path_join("assets"))
	var tick := 0
	var log := []
	for s in shots:
		for _i in int(gap_s / DT):
			tick += 1
			mb.update(tick)
			mb.advance(DT)
		var id := ids[s % ids.size()]
		var e: Dictionary = mb.entries[id]
		var node: Node3D = e["node"]
		var hm := float(lib.manifest.get(e["entity"], {}).get("height_m", 2.0))
		var r := maxf(lib.radius_m(e["entity"]), hm * 0.6)
		var fwd := -node.transform.basis.z
		var side := fwd.cross(Vector3.UP).normalized()
		var focus := node.position + Vector3(0, hm * 0.45, 0)
		cam.look_at_from_position(focus + (side * 1.0 + fwd * 0.35).normalized() * r * 4.5 + Vector3(0, hm * 0.4, 0), focus)
		var path := out_dir.path_join("shot_%02d_%s_t%03ds.png" % [s, id, int(tick * DT)])
		await _grab(path)
		log.append("%s t=%.0fs pos=(%.0f, %.0f) anim=%s" % [id, tick * DT, node.position.x, node.position.z,
			MonsterAnim.State.keys()[(e["actor"] as MonsterActor).anim.state]])
	# overview: the first roamer from 60 m up, so its path across the map reads
	var n0: Node3D = mb.entries[ids[0]]["node"]
	cam.look_at_from_position(n0.position + Vector3(0, 60, 90), n0.position)
	await _grab(out_dir.path_join("overview.png"))
	print("\n".join(log))
	quit()


func _grab(path: String) -> void:
	for _i in 3:
		await process_frame
	await RenderingServer.frame_post_draw
	get_root().get_texture().get_image().save_png(path)
