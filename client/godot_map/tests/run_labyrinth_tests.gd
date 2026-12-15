extends SceneTree
## godot --headless --path client/godot_map --script res://tests/run_labyrinth_tests.gd
var failures := 0

# [match_seed (two's complement for >= 2^63), season, fnv1a64 hex], from world/labyrinth/fair_golden.txt
const GOLDEN := [
	[1, 0, "f16fb7a2ceb02518"],
	[1, 1, "7037c1930c9c1b1c"],
	[42, 0, "957c4729e4eac707"],
	[42, 5, "9b55b35ee7e7ffec"],
	[12345, 3, "aaec51fdaf91b264"],
	[38560216914062, 3, "09b1dcd32fbe1209"],
	[25048249697899, 2, "68757e9bd0c45fd4"],
	[-1, 7, "fd20c046419fc88f"],
	[0, 0, "38b809c9d48bf6c6"],
	[99, 100, "89633293f4defcbb"],
]


func check(c: bool, msg: String) -> void:
	print("  ok   " if c else "  FAIL ", msg)
	if not c:
		failures += 1


func _initialize() -> void:
	var repo := ProjectSettings.globalize_path("res://").path_join("../..").simplify_path()
	print("golden vectors (fair_golden.txt)")
	for v in GOLDEN:
		var l := FairLabyrinthGen.generate(v[0], v[1])
		check(l.hash() == v[2], "seed %d season %d -> %s (want %s)" % [v[0], v[1], l.hash(), v[2]])
		var d := Array(l.depths())
		check(d.min() >= 0, "  connected, max depth %d, shaft spread %d, gate spread %d" % [d.max(), l.shaft_spread, l.gate_spread])
		check(l.shaft_open.count(true) == 2 and l.shaft_open[0] == l.shaft_open[2] and l.shaft_open[1] == l.shaft_open[3], "  exactly one opposite shaft pair open")
	print("determinism / seasons")
	check(FairLabyrinthGen.generate(7, 1).hash() == FairLabyrinthGen.generate(7, 1).hash(), "same inputs, same maze")
	check(FairLabyrinthGen.generate(7, 1).hash() != FairLabyrinthGen.generate(7, 2).hash(), "different season, different maze")
	check(FairLabyrinthGen.generate(7, 1).hash() != FairLabyrinthGen.generate(8, 1).hash(), "different seed, different maze")
	var l0 := FairLabyrinthGen.generate(12345, 3)
	var sym := true
	for y in 41:
		for x in 41:
			for d in 4:
				if l0.passage(x, y, d) != l0.passage(x + FairLabyrinthGen.DX[d], y + FairLabyrinthGen.DY[d], (d + 2) % 4) and FairLabyrinthGen.in_grid(x + FairLabyrinthGen.DX[d], y + FairLabyrinthGen.DY[d]):
					sym = false
			if (x == 0 and l0.passage(x, y, 3)) or (y == 0 and l0.passage(x, y, 0)) or (x == 40 and l0.passage(x, y, 1)) or (y == 40 and l0.passage(x, y, 2)):
				sym = false
	check(sym, "passages symmetric, none leave the grid")
	print("gates vs map.json")
	var mj: Dictionary = JSON.parse_string(FileAccess.get_file_as_string(repo.path_join("maps/crete_proto/map.json")))
	var m := MapData.load_file(repo.path_join("maps/crete_proto/map.json"))
	var org := LabyrinthBuilder.origin_from_map(m, mj)
	var gc := FairLabyrinthGen.gate_cells()
	for e in mj["labyrinth"]["entrances"]:
		var cell: Vector2i = gc[0] if e["id"] == "gate_n" else gc[1]
		var p := org + (Vector2(cell) + Vector2(0.5, 0.5)) * 4.0
		check(is_equal_approx(p.x, e["position"][0]), "%s world x %s == map.json %s" % [e["id"], p.x, e["position"][0]])
		print("  note %s: fair gate cell world y %s, map.json y %s" % [e["id"], p.y, e["position"][1]])
	print("builder")
	var lab := FairLabyrinthGen.generate(12345, 7)
	var b := LabyrinthBuilder.new()
	var node := b.build(lab, repo.path_join("assets"), org)
	check(node is Node3D and node.get_child_count() > 10, "%d child nodes" % node.get_child_count())
	check(b.stats["missing_models"].is_empty(), "no missing models %s" % str(b.stats["missing_models"]))
	check(b.stats["gates"] == 2 and b.stats["altar"] == 1, "2 gates, 1 altar")
	check(b.stats["shafts"] == 2, "only the 2 open shafts drawn")
	var edges := 0
	for y in 41:
		for x in 41:
			if x < 40 and not lab.passage(x, y, 1):
				edges += 1
			if y < 40 and not lab.passage(x, y, 2):
				edges += 1
	edges += 4 * 41 - 2  # outer wall minus the two gate openings
	check(b.stats["walls"] == edges, "%d wall segments == %d closed edges" % [b.stats["walls"], edges])
	check(b.stats["floors"] == 41 * 41, "%d floor tiles" % b.stats["floors"])
	print("  stats ", b.stats)
	var node2 := LabyrinthBuilder.new().build(FairLabyrinthGen.generate(12345, 8), repo.path_join("assets"), org)
	check(node2.get_child_count() > 0, "other season builds")
	node.free()
	node2.free()
	print("RESULT: ", "PASS" if failures == 0 else "%d FAILED" % failures)
	quit(failures)
