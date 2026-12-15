extends SceneTree
## Renders 12 frames of four faction formations (marching, then attacking) to /tmp/unit_frames/fNNN.png
##   xvfb-run -a -s "-screen 0 1280x720x24" godot --path client --rendering-driver opengl3 --resolution 960x540 -s res://tests/unit_frames.gd
## Then: python3 tools/assets/frames_to_gif.py /tmp/unit_frames out.gif 12

const S := MonsterAnim.State
const ROWS := [
	["Sparta", ["spartan_champion", "spartan_officer", "spartan_leonidas_hero", "spartan_peltast"]],
	["Thebes", ["theban_skeleton_warrior", "theban_spearman", "theban_archer", "theban_bone_war_beast"]],
	["Athens", ["athenian_hoplite", "athenian_marine", "athenian_philosopher", "athenian_strategos_hero"]],
	["Argonauts", ["argonaut_jason_hero", "argonaut_telamon_shieldbearer", "argonaut_atalanta_scout", "argonaut_boreads_flyer"]],
]
const MARCH_FRAMES := 7
const N := 12

func _load_model(entity: String) -> Node3D:
	var path := ProjectSettings.globalize_path("res://").path_join("../assets/models/%s.glb" % entity).simplify_path()
	var doc := GLTFDocument.new()
	var st := GLTFState.new()
	if doc.append_from_file(path, st) != OK:
		push_error("cannot load " + path)
		return Node3D.new()
	return doc.generate_scene(st) as Node3D

func _init() -> void:
	DirAccess.make_dir_recursive_absolute("/tmp/unit_frames")
	var env := Environment.new()
	env.background_mode = Environment.BG_COLOR
	env.background_color = Color("b9c9d0")
	env.ambient_light_source = Environment.AMBIENT_SOURCE_COLOR
	env.ambient_light_color = Color("c8d0d8")
	env.ambient_light_energy = 0.6
	var we := WorldEnvironment.new(); we.environment = env; root.add_child(we)
	var sun := DirectionalLight3D.new()
	sun.rotation_degrees = Vector3(-50, 150, 0); sun.light_energy = 1.2
	root.add_child(sun)
	var ground := MeshInstance3D.new()
	var pm := PlaneMesh.new(); pm.size = Vector2(200, 200)
	ground.mesh = pm
	var gm := StandardMaterial3D.new(); gm.albedo_color = Color("8d8a62")
	ground.material_override = gm
	root.add_child(ground)
	var actors: Array = []
	for r in ROWS.size():
		var lab := Label3D.new()
		lab.text = ROWS[r][0]; lab.font_size = 96; lab.pixel_size = 0.012
		lab.billboard = BaseMaterial3D.BILLBOARD_ENABLED
		lab.modulate = Color("202428")
		lab.position = Vector3(12.0, 0.8, r * 4.0)
		root.add_child(lab)
		for i in 4:
			var a := UnitAnim.make(ROWS[r][1][i], _load_model(ROWS[r][1][i]))
			a.phase = 0.0                 # same phase: the formation moves in lockstep
			a.position = Vector3((i - 1.5) * 3.8 + 2.0, 0, r * 4.0)
			root.add_child(a)
			a.set_process(false)
			a.set_state(S.MARCH)
			actors.append(a)
	var cam := Camera3D.new()
	cam.far = 300
	root.add_child(cam)
	cam.fov = 40
	cam.look_at_from_position(Vector3(2.0, 10.5, -12), Vector3(2.0, 1.0, 5.0))
	for f in N:
		var attacking := f >= MARCH_FRAMES
		for a in actors:
			if attacking and f == MARCH_FRAMES:
				a.set_state(S.ATTACK)
			a.tick(0.09 if not attacking else 0.12)
		for j in 2:
			await process_frame
		await RenderingServer.frame_post_draw
		root.get_viewport().get_texture().get_image().save_png("/tmp/unit_frames/f%03d.png" % f)
	quit()
