extends SceneTree
## godot --headless --path client --script tests/test_pocket_model.gd
## Checks the client-side preview rules against the cases the C++ pocket tests use (world/pocket/tests).
var fails := 0

func check(c: bool, what: String) -> void:
	if not c:
		fails += 1
		print("FAIL ", what)

func _init() -> void:
	var m := PocketModel.new()
	# Path and reach on open ground.
	var p := m.find_path(Vector2i(32, 32), Vector2i(36, 32))
	check(p.size() == 4 and p[3] == Vector2i(36, 32), "straight path is 4 cells")
	var reach := m.reachable(Vector2i(32, 32), 6)
	check(reach.size() == 2 * 6 * (6 + 1), "diamond of radius 6 has 84 cells")  # 2r(r+1)
	check(reach[Vector2i(38, 32)] == 6 and not reach.has(Vector2i(39, 32)), "cost 6 at the edge, none beyond")
	# Walls block paths, sight and reach.
	m.blocked[PocketModel.idx(Vector2i(34, 32))] = 1
	check(m.find_path(Vector2i(32, 32), Vector2i(36, 32)).size() == 6, "detours round a wall")
	check(not m.line_of_sight(Vector2i(32, 32), Vector2i(36, 32)), "wall blocks sight")
	check(m.line_of_sight(Vector2i(32, 32), Vector2i(34, 32)), "the target cell itself never blocks")
	check(m.find_path(Vector2i(32, 32), Vector2i(34, 32)).is_empty(), "cannot path into a wall")
	check(m.find_path(Vector2i(32, 32), Vector2i(33, 32), [Vector2i(33, 32)]).is_empty(), "cannot path into an occupied cell")
	# Attack preview: AP, range, sight, cover.
	m = PocketModel.new()
	var a := Vector2i(32, 32)
	var pv := m.attack_preview(a, Vector2i(38, 32), 6)
	check(pv["ok"] and pv["hit_pct"] == 70, "clear shot is 70%")
	m.cover[PocketModel.idx(Vector2i(38, 32))] = 1
	check(m.attack_preview(a, Vector2i(38, 32), 6)["hit_pct"] == 45, "cover takes 25 off")
	check(m.attack_preview(a, Vector2i(38, 32), 6, true)["hit_pct"] == 25, "overwatch in cover is 25%")
	check(m.attack_preview(a, Vector2i(38, 32), 1)["reason"] == "not enough AP", "AP gate")
	check(m.attack_preview(a, Vector2i(45, 32), 6)["reason"] == "out of range", "range gate (12 cells)")
	check(m.attack_preview(a, Vector2i(44, 32), 6)["ok"], "12 cells is in range")
	m.blocked[PocketModel.idx(Vector2i(35, 32))] = 1
	check(m.attack_preview(a, Vector2i(38, 32), 6)["reason"] == "no line of sight", "wall gate")
	# Overwatch coverage excludes shadowed cells and stays inside the square.
	var sight := m.sight_cells(a)
	check(not sight.has(Vector2i(38, 32)) and sight.has(Vector2i(34, 32)), "zone has a shadow behind the wall")
	for c in sight:
		check(maxi(absi(c.x - a.x), absi(c.y - a.y)) <= 12, "zone stays in range")
	# Cell <-> metres round trip.
	check(m.cell_from_offset_m(m.offset_m_from_cell(Vector2i(10, 50))) == Vector2i(10, 50), "cell/metre round trip")
	# Fake feed is self-consistent: every unit and intruder stands on a walkable cell.
	var f := PocketFeed.fake()
	f.advance(600)
	var s := f.snapshot()
	for u in s["units"]:
		check(f.model().walkable(u["cell"]), "unit on walkable cell")
	for e in s["intruders"]:
		check(f.model().walkable(e["cell"]), "intruder on walkable cell")
	check(s["round"] == 2 and s["phase"] in ["open", "turn"], "fake clock advances")
	print("pocket model: ", "ok" if fails == 0 else "%d failures" % fails)
	quit(1 if fails > 0 else 0)
