extends SceneTree
## xvfb-run -a godot --path . --rendering-driver opengl3 -s res://tests/shot_monsters.gd
## Writes /tmp/monsters_a.png and /tmp/monsters_b.png (same lineup, two moments of the animation).
## Models are read straight from assets/models (models.gd needs the Net autoload, absent under -s).

const S := MonsterAnim.State
# entity, gait, height_m, x, z, state A, state B, speed
const LINEUP := [
	["talos", "biped", 9.3, -17.0, 0.0, S.WALK, S.ATTACK, 2.0],
	["cretan_bull", "quadruped", 3.6, -9.0, 3.0, S.CHASE, S.WALK, 6.0],
	["harpy", "winged", 1.93, -3.5, 4.0, S.WALK, S.CHASE, 4.0],
	["lernaean_hydra_small", "multi_headed", 3.1, 2.0, 3.0, S.IDLE, S.ATTACK, 0.0],
	["lamia", "serpent", 2.46, 7.0, 4.0, S.WALK, S.STAGGER, 1.5],
	["centaur_archer", "quadruped", 2.7, 12.5, 3.0, S.WALK, S.DEAD, 3.0],
	["cerberus", "multi_headed", 2.53, 18.0, 4.0, S.ATTACK, S.CHASE, 5.0],
	["typhon", "biped", 17.37, 3.0, -30.0, S.WALK, S.IDLE, 2.5],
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
	for i in LINEUP.size():
		var e: Array = LINEUP[i]
		var a := MonsterAnim.new()
		a.setup(_load_model(e[0]), e[1], e[2], 0.6)
		a.phase = i * 0.37
		a.position = Vector3(e[3], 0, e[4])
		root.add_child(a)
		a.set_state(e[5], e[7])
		actors.append(a)
	var cam := Camera3D.new()
	cam.far = 500
	root.add_child(cam)
	cam.fov = 45
	cam.look_at_from_position(Vector3(0, 7, 38), Vector3(0, 4.5, 0))
	await _run(actors, 1.3, 0.0, 0, "/tmp/monsters_a.png")
	await _run(actors, 1.0, 0.0, 1, "/tmp/monsters_b.png")
	quit()

func _run(actors: Array, seconds: float, _unused: float, which: int, out: String) -> void:
	if which == 1:
		for i in actors.size():
			actors[i].set_state(LINEUP[i][6], LINEUP[i][7])
	# fixed-step ticks so the frame is reproducible; the nodes' own _process also runs, so freeze it
	for a in actors:
		a.set_process(false)
	var t := 0.0
	while t < seconds:
		for a in actors:
			a.tick(1.0 / 30.0)
		t += 1.0 / 30.0
		if which == 1 and absf(t - seconds + 0.05) < 0.02:
			pass
	for i in 3:
		await process_frame
	await RenderingServer.frame_post_draw
	root.get_viewport().get_texture().get_image().save_png(out)
