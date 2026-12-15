extends SceneTree
## godot --headless --path client/godot_map --script res://tests/run_labyrinth_tests.gd
var failures := 0

# [seed, season, size, hash (from the C++ build), floor_count, loops_added]
const VECTORS := [
	[0, 0, 41, "cd0a5230739a5cac", 838, 22],
	[1, 0, 41, "cf649090f6680c70", 842, 25],
	[1, 1, 41, "144e3ac95c5605d7", 841, 25],
	[12345, 7, 41, "222ff7e610383ad1", 841, 25],
	[-2401053089206453570, 3, 41, "81f474bdf12f7da9", 837, 20],  # seed 0xDEADBEEFCAFEBABE
	[-1, 4294967295, 41, "c6bac345de865f02", 836, 20],  # seed and season at u64/u32 max
	[42, 2, 21, "70778f9473ac8084", 230, 13],
	[99, 5, 61, "31759cda66781433", 1847, 31],
]


func check(c: bool, msg: String) -> void:
	print("  ok   " if c else "  FAIL ", msg)
	if not c:
		failures += 1


func _initialize() -> void:
	var repo := ProjectSettings.globalize_path("res://").path_join("../..").simplify_path()
	print("C++ test vectors")
	for v in VECTORS:
		var l := LabyrinthGen.generate(v[0], v[1], v[2])
		check(l.hash_hex() == v[3] and l.floor_count() == v[4] and l.loops_added == v[5],
			"seed %d season %d size %d -> %s floor %d (want %s %d)" % [v[0], v[1], v[2], l.hash_hex(), l.floor_count(), v[3], v[4]])
		check(l.reachable_count(l.centre) == l.floor_count(), "  connected: %d reachable" % l.reachable_count(l.centre))
	print("determinism / seasons")
	check(LabyrinthGen.generate(7, 1).hash_hex() == LabyrinthGen.generate(7, 1).hash_hex(), "same inputs, same maze")
	check(LabyrinthGen.generate(7, 1).hash_hex() != LabyrinthGen.generate(7, 2).hash_hex(), "different season, different maze")
	check(LabyrinthGen.generate(7, 1).hash_hex() != LabyrinthGen.generate(8, 1).hash_hex(), "different seed, different maze")
	check(LabyrinthGen.generate(7, 1, 20).size == 0 and LabyrinthGen.generate(7, 1, 19).size == 0, "even or small size gives empty")
	print("gates match map.json")
	var mj: Dictionary = JSON.parse_string(FileAccess.get_file_as_string(repo.path_join("maps/crete_proto/map.json")))
	var m := MapData.load_file(repo.path_join("maps/crete_proto/map.json"))
	var org := LabyrinthBuilder.origin_from_map(m, mj)
	var lab := LabyrinthGen.generate(12345, 7)
	for e in mj["labyrinth"]["entrances"]:
		var cell: Vector2i = lab.gate_n if e["id"] == "gate_n" else lab.gate_s
		var p := org + (Vector2(cell) + Vector2(0.5, 0.5)) * 4.0
		check(p.is_equal_approx(Vector2(e["position"][0], e["position"][1])), "%s world pos %s" % [e["id"], str(p)])
	print("builder")
	var b := LabyrinthBuilder.new()
	var node := b.build(lab, repo.path_join("assets"), org)
	check(node is Node3D and node.get_child_count() > 10, "%d child nodes" % node.get_child_count())
	check(b.stats["missing_models"].is_empty(), "no missing models %s" % str(b.stats["missing_models"]))
	check(b.stats["gates"] == 2 and b.stats["altar"] == 1, "2 gates, 1 altar")
	check(b.stats["walls"] > 100 and b.stats["floors"] == lab.floor_count(), "%d wall pieces, %d floor tiles" % [b.stats["walls"], b.stats["floors"]])
	print("  stats ", b.stats)
	var node2 := LabyrinthBuilder.new().build(LabyrinthGen.generate(12345, 8), repo.path_join("assets"), org)
	check(node2.get_child_count() > 0, "other season builds")
	node.free()
	node2.free()
	print("RESULT: ", "PASS" if failures == 0 else "%d FAILED" % failures)
	quit(failures)
