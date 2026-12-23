extends SceneTree
## Headless test for LegRig on the beasts: each comes apart into legs without losing a triangle.
##   godot --headless --path client --script tests/test_leg_rig.gd

const WANT := {"calydonian_boar": 4, "wolf_pack_wolf": 4, "nemean_lion": 4, "lycaon_werewolf": 2}


func _initialize() -> void:
	var failures := 0
	for n in WANT:
		var doc := GLTFDocument.new()
		var st := GLTFState.new()
		doc.append_from_file(ProjectSettings.globalize_path("res://").path_join("../assets/models/%s.glb" % n), st)
		var model := doc.generate_scene(st) as Node3D
		var before := _faces(model)
		var legs: Array = load("res://scripts/leg_rig.gd").rig_beast(n, model)
		var after := _faces(model)
		print(n, ": ", legs.size(), " legs, faces ", before, " -> ", after)
		if legs.size() != WANT[n] or before != after:
			failures += 1
			print("FAIL: ", n)
		model.free()
	print("leg rig: ", WANT.size(), " beasts, failures ", failures)
	quit(1 if failures > 0 else 0)


func _faces(n: Node) -> int:
	var total := 0
	for mi: MeshInstance3D in n.find_children("*", "MeshInstance3D", true, false):
		total += mi.mesh.get_faces().size() / 3
	return total
