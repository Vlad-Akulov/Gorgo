extends SceneTree
## Renders a short frame sequence of animated monsters (real .glb models) to /tmp/anim_frames/f000.png ...
##   xvfb-run -a -s "-screen 0 1280x720x24" godot --path client --rendering-driver opengl3 --resolution 960x540 -s res://tests/anim_frames.gd
## Then assemble: python3 tools/assets/frames_to_gif.py /tmp/anim_frames out.gif

const S := MonsterAnim.State
const FPS := 15.0
# entity, gait, height_m, speed, attack on second half
const CAST := [
	["cretan_bull", "quadruped", 3.6, 5.0],
	["harpy", "winged", 1.93, 4.0],
	["centaur_archer", "quadruped", 2.7, 4.0],
	["lamia", "serpent", 2.46, 2.0],
	["lernaean_hydra_small", "multi_headed", 3.1, 1.0],
	["cerberus", "multi_headed", 2.53, 5.0],
	["minotaur_champion", "biped", 4.27, 2.5],
	["pegasus", "winged", 2.5, 4.0],
]

func _load_model(entity: String) -> Node3D:
	var path := ProjectSettings.globalize_path("res://").path_join("../assets/models/%s.glb" % entity).simplify_path()
	var doc := GLTFDocument.new()
	var st := GLTFState.new()
	if doc.append_from_file(path, st) != OK:
		push_error("cannot load " + path)
		return Node3D.new()
	return doc.generate_scene(st) as Node3D

func _init() -> void:
	DirAccess.make_dir_recursive_absolute("/tmp/anim_frames")
	var env := Environment.new()
	env.background_mode = Environment.BG_COLOR
	env.background_color = Color("b9c9d0")
	env.ambient_light_source = Environment.AMBIENT_SOURCE_COLOR
	env.ambient_light_color = Color("c8d0d8")
	env.ambient_light_energy = 0.6
	var we := WorldEnvironment.new(); we.environment = env; root.add_child(we)
	var sun := DirectionalLight3D.new()
	sun.rotation_degrees = Vector3(-45, -30, 0); sun.light_energy = 1.2
	root.add_child(sun)
	var ground := MeshInstance3D.new()
	var pm := PlaneMesh.new(); pm.size = Vector2(200, 200)
	ground.mesh = pm
	var gm := StandardMaterial3D.new(); gm.albedo_color = Color("8d8a62")
	ground.material_override = gm
	root.add_child(ground)
	var actors: Array = []
	var cols := 4
	for i in CAST.size():
		var e: Array = CAST[i]
		var a := MonsterAnim.new()
		a.setup(_load_model(e[0]), e[1], e[2], 0.6)
		a.phase = i * 0.37
		a.position = Vector3((i % cols - 1.5) * 6.0, 0, (i / cols) * 7.0)
		root.add_child(a)
		a.set_process(false)
		a.set_state(S.WALK, e[3])
		actors.append(a)
	var cam := Camera3D.new()
	cam.far = 300
	root.add_child(cam)
	cam.fov = 40
	cam.look_at_from_position(Vector3(0, 8, -22), Vector3(0, 1.8, 2))
	var n := 48
	for f in n:
		# 0-23 walking/chasing, 24-47: every monster lunges once, staggered, then walks
		for i in actors.size():
			var st: int = S.WALK
			if f >= 24:
				var k := f - 24 - i * 2
				if k >= 0 and k < 8:
					st = S.ATTACK
			if actors[i].state != st:
				actors[i].set_state(st, CAST[i][3])
			for s in 1:
				actors[i].tick(1.0 / FPS)
		for j in 2:
			await process_frame
		await RenderingServer.frame_post_draw
		root.get_viewport().get_texture().get_image().save_png("/tmp/anim_frames/f%03d.png" % f)
	quit()
