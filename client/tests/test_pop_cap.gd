extends SceneTree
## A full city still has places for its adamantium troops, so the order has to reach the server.
##   godot --headless --path client -s res://tests/test_pop_cap.gd

class FakeNet:
	var sent := []
	func send_command(m: Dictionary) -> void:
		sent.append(m)

class FakeHud:
	var said := ""
	var real  # rts_hud.gd, for its words for a refusal; nothing is drawn
	func sow_why(kind: int) -> String:
		return real.sow_why(kind)
	func toast(text: String) -> void:
		said = text

var failed := 0


func _initialize() -> void:
	_run.call_deferred()


func _run() -> void:
	await process_frame
	var script: GDScript = load("res://scripts/rts/rts_view.gd")
	# [athens, building kind, unit kind, pop, adamant, sent, words a refusal must hold]
	var cases := [
		[true, 8, 3, 30, 1, true, ""],    # Athens' Champion at a full city
		[true, 8, 3, 35, 1, true, ""],
		[true, 8, 3, 36, 1, false, "cap"],
		[true, 8, 3, 30, 0, false, "adamantium"],
		[true, 8, 9, 30, 1, false, "cap"],  # a Hoplite gets no extra place
		[false, 6, 3, 30, 1, true, ""],    # the Theban Brute
		[false, 6, 3, 36, 1, false, "cap"],
		[false, 5, 2, 30, 1, false, "cap"],
	]
	for c in cases:
		var view = script.new()
		var net := FakeNet.new()
		var hud := FakeHud.new()
		hud.real = load("res://scripts/rts/rts_hud.gd").new()
		hud.real.view = view
		view.net = net
		view.hud = hud
		view.athens = c[0]
		view.tiered = true
		view._world = {"me": {"bronze": 50, "wood": 50, "adamant": c[4], "pop": c[3], "pop_cap": 30}}
		view.ents = {7: {"group": "field", "own": true, "kind": c[1], "queued": 0, "stock": 1, "progress": 0.0, "hp": 100}}
		view.sow(c[2])
		if (net.sent.size() == 1) != c[5] or (c[6] != "" and not hud.said.contains(c[6])):
			failed += 1
			print("FAIL %s kind %d at %d with %d adamant: sent %d, said \"%s\"" % ["Athens" if c[0] else "Thebes", c[2], c[3], c[4], net.sent.size(), hud.said])
		view.free()
		hud.real.free()
	print("pop cap: %d cases, %d failed" % [cases.size(), failed])
	quit(1 if failed > 0 else 0)
