extends SceneTree
## Each link of the cross-faction economy is announced to the seats it touches.
##   godot --headless --path client -s res://tests/test_cues.gd

var failed := 0


func _initialize() -> void:
	_run.call_deferred()


func _run() -> void:
	await process_frame
	var net := root.get_node("Net")
	var hud := root.get_node("WorldEventsHud")
	const SPARTA := 1
	const THEBES := 2
	const MERCHANTS := 5
	const ATHENS := 8
	# [seat, its player index, event {a, b, value}, words the line must hold ("" = the seat hears nothing)]
	var cases := [
		[SPARTA, 0, ["pelts_sold", 2, ATHENS, 40], "+40 Drachma"],
		[ATHENS, 4, ["pelts_sold", 2, ATHENS, 40], "you: your Tannery"],
		[THEBES, 1, ["pelts_sold", 2, ATHENS, 40], "Athens, to arm"],
		[THEBES, 1, ["tanned", 7, 1, 1], "Tannery: your spearmen"],
		[SPARTA, 0, ["adamant_sold", 1, THEBES, 30], "to Thebes  (+30 Drachma)"],
		[THEBES, 1, ["adamant_sold", 1, THEBES, 30], "heaviest troops"],
		[ATHENS, 4, ["grain_sold", 9, 4, 6], "bought Grain: +6"],
		[THEBES, 1, ["timber_sold", 9, 1, 3], "bought your timber: +3"],
		[ATHENS, 4, ["timber_sold", 9, 1, 3], "Theban timber bought"],
		[THEBES, 1, ["rations_in", 9, 1, 36], "heal for 36 s"],
		[ATHENS, 4, ["harbour_fee", 0, 3, 19], "keeps 19%"],
		[THEBES, 1, ["guard_hired", 9, 1, 120], "is yours"],
		[THEBES, 1, ["import_landed", 1, 1, 4], "brought you 4 Arms"],
		[THEBES, 1, ["offering", 0, 1, 10], "accepts your offering"],
		[ATHENS, 4, ["offering", 0, 1, 10], "Thebes made an offering"],
		[MERCHANTS, 3, ["import_landed", 2, 4, 6], "6 timber for Athens"],
		[THEBES, 1, ["cart_seized", 9, 1, 4], "seized an Athenian cart"],
		[ATHENS, 4, ["cart_seized", 9, 1, 4], "escort your Traders"],
		[THEBES, 1, ["relation", 8, 2, 2], "Athens declare you an enemy"],
		[THEBES, 1, ["relation", 2, 1, 6], "hit you and are now your enemy"],
		[SPARTA, 2, ["relation", 2, 1, 6], "you drew blood"],
		[THEBES, 1, ["festival", 1, 3, 90], "loads sell for double"],
		[MERCHANTS, 3, ["festival", 2, 255, 12], "12 loads were brought"],
		[THEBES, 1, ["pact", 0, 1, 3], "press O to sign"],
		[ATHENS, 4, ["pact", 0, 3, 4], "+4 Kleos"],
		[ATHENS, 4, ["voyage", 2, 8, 12], "+12 Kleos to you"],
		[THEBES, 1, ["voyage", 2, 8, 12], "+12 Kleos to Athens"],
		[THEBES, 1, ["pact", 0, 4, 3], "You held it up"],
		[ATHENS, 4, ["pact", 0, 4, 3], "Thebes held it up"],
		[THEBES, 1, ["arms_bought", 9, 1, 4], "Bought Arms: 4"],
		[ATHENS, 4, ["arms_bought", 9, 1, 4], "Thebes bought Arms: +4"],
		[ATHENS, 4, ["port_sale", 9, 4, 12], "Trader sold at the port: +12"],
		[MERCHANTS, 3, ["port_sale", 9, 3, 12], "chariot sold at the port: +12"],
		[THEBES, 1, ["port_sale", 9, 4, 12], ""],
		[SPARTA, 0, ["goods_sold", 0, 0, 24], "+24 Drachma"],
		[MERCHANTS, 3, ["goods_sold", 0, 0, 24], "into your warehouse"],
		[SPARTA, 0, ["goods_sold", 5, 0, 0], "took goods"],
		[THEBES, 1, ["goods_sold", 9, 1, -15], "bought goods at the Exchange for 15"],
		[MERCHANTS, 3, ["goods_sold", 9, 1, -15], "from your warehouse: +15"],
		[ATHENS, 4, ["goods_sold", 9, 1, -15], ""],
		[SPARTA, 0, ["hit", 9, 0, -1], "The Palladium protects Athens"],
		[SPARTA, 0, ["hit", 9, 0, 12], ""],
		[SPARTA, 0, ["standard_lost", 9, 0, THEBES], "taken by Thebes"],
		[ATHENS, 4, ["standard_lost", 9, 0, ATHENS], "+10 Kleos"],
		[THEBES, 1, ["standard_lost", 9, 0, ATHENS], "Athens took"],
		[MERCHANTS, 3, ["shop_looted", 9, 0, 40], "robbed your till"],
		[THEBES, 1, ["world_event", 2, THEBES, 3], "moonstone is yours"],
		[ATHENS, 4, ["world_event", 22, 0, 2], "+15 Kleos"],
		[THEBES, 1, ["world_event", 22, THEBES, 4], "You broke the truce"],
		[THEBES, 1, ["world_event", 22, 0, 2], "weapons are free again"],
	]
	for c in cases:
		net.me_faction = c[0]
		net.me_player = c[1]
		hud.clear_cues()
		net.event_received.emit({"type": c[2][0], "a": c[2][1], "b": c[2][2], "value": c[2][3]})
		var got: String = hud.cue_text()
		if (c[3] == "" and got != "") or (c[3] != "" and not got.contains(c[3])):
			failed += 1
			print("FAIL seat %d %s: \"%s\", wanted \"%s\"" % [c[0], c[2], got, c[3]])
	# A task's end is told to its seat; a great work also to the others. A pact row: [id, 9, seat, terms / 100, left %, state].
	var row := func(id: int, seat: int, faction: int, boon: int, state: int) -> Array:
		return [id, 9, seat, float(8 | boon << 5 | 3 << 10 | faction << 28) / 100.0, 50, state, 0]
	net.me_faction = ATHENS
	net.me_player = 4
	net.world = {"match": {"phase": 1}}
	var told := func(tick: int, rows: Array) -> String:
		hud.clear_cues()
		hud._watch_works({"tick": tick, "objectives": rows})
		return hud.cue_text()
	told.call(1, [])
	var steps := [
		[[row.call(1, 4, ATHENS, 0, 1), row.call(2, 1, THEBES, 10, 1)], "Thebes has taken up a great task"],
		[[row.call(1, 4, ATHENS, 0, 2), row.call(2, 1, THEBES, 10, 1)], "Your task is done"],
		[[row.call(2, 1, THEBES, 10, 2), row.call(3, 4, ATHENS, 1, 1)], "bolts follow the Spartan"],
		[[], "Time is up"],
	]
	for i in steps.size():
		var got: String = told.call(2 + i, steps[i][0])
		if not got.contains(steps[i][1]):
			failed += 1
			print("FAIL task news %d: \"%s\", wanted \"%s\"" % [i, got, steps[i][1]])

	# A busy moment: sales add up on one line, and a raid is not talked over.
	net.me_faction = ATHENS
	net.me_player = 4
	hud.clear_cues()
	for e in [["raided", 0, 4, 2], ["port_sale", 9, 4, 7], ["pelts_sold", 3, ATHENS, 45], ["port_sale", 9, 4, 9]]:
		net.event_received.emit({"type": e[0], "a": e[1], "b": e[2], "value": e[3]})
	var busy: String = hud.cue_text()
	if not (busy.begins_with("Your Trader was killed in the wild") and busy.ends_with("+16 silver")):
		failed += 1
		print("FAIL busy moment: \"%s\"" % busy)
	for i in 40:
		hud._process(0.1)
	if not hud.cue_text().contains("Tannery"):
		failed += 1
		print("FAIL the pelts news did not follow the raid: \"%s\"" % hud.cue_text())
	# The end coming: each warning is said once, and only while the match runs.
	var said := {}
	var lines: Array = hud.stretch_lines({"phase": 1, "goal": 180, "left": 300, "sparta": 150, "thebes": 40}, SPARTA, said)
	lines.append_array(hud.stretch_lines({"phase": 1, "goal": 180, "left": 119, "sparta": 151, "thebes": 40}, SPARTA, said))
	lines.append_array(hud.stretch_lines({"phase": 1, "goal": 180, "left": 100, "sparta": 152, "thebes": 40}, SPARTA, said))
	if lines != ["You are 30 Kleos from winning", "Two minutes left: you lead with 151 of 180 Kleos"]:
		failed += 1
		print("FAIL the end coming: %s" % [lines])
	hud.stretch_lines({"phase": 2, "goal": 180}, SPARTA, said)
	if not said.is_empty():
		failed += 1
		print("FAIL the warnings are not ready for the next match")
	# The result card says where the Kleos came from.
	var card := load("res://scripts/match_result.gd")
	if card.breakdown([80, 0, 12, 30, 2], 1) != "deeds 80 · trade 12 · pacts 30 · events 2  (1 event won)" or card.biggest([80, 0, 12, 30, 2]) != "deeds":
		failed += 1
		print("FAIL breakdown: \"%s\"" % card.breakdown([80, 0, 12, 30, 2], 1))

	# Routine sales keep quiet for a while after their line, then arrive as one total.
	hud.clear_cues()
	net.event_received.emit({"type": "port_sale", "a": 9, "b": 4, "value": 5})
	for i in 40:
		hud._process(0.1)
	net.event_received.emit({"type": "port_sale", "a": 9, "b": 4, "value": 6})
	if hud.cue_text() != "":
		failed += 1
		print("FAIL a second sale so soon spoke up: \"%s\"" % hud.cue_text())
	hud._sale_told.clear()
	net.event_received.emit({"type": "port_sale", "a": 9, "b": 4, "value": 1})
	if not hud.cue_text().contains("+7 silver"):
		failed += 1
		print("FAIL the held sales did not arrive as a total: \"%s\"" % hud.cue_text())

	# The golden arrow: the Palladium in a city's hands, before a trade post, never while the Spartan has it.
	var sites := load("res://scripts/sites.gd")
	var post := [1, 4, 100.0, 100.0, 0, 0, 0]
	var seek := func(state: int, side: int) -> String:
		return str(sites.sought({"objectives": [post, [2, 2, 124.0, 45.0, 0, state, side]]}, 0, Vector2.ZERO).get("name", ""))
	if seek.call(3, ATHENS) != "the Palladium" or seek.call(3, MERCHANTS) != "the Palladium" or seek.call(1, SPARTA) != "" or seek.call(0, 0) != "":  # nothing to point at: the arrow spins
		failed += 1
		print("FAIL the arrow and the Palladium: %s / %s / %s" % [seek.call(3, ATHENS), seek.call(1, SPARTA), seek.call(0, 0)])
	var gold := [5, 38, 60.0, 0.0, 0, 0, 0]
	var deer := [6, 12, 0.0, 90.0, 50, 27, 60]
	var fire := [7, 6, 10.0, 0.0, 0, 1, 0]
	var chase := str(sites.sought({"objectives": [fire, deer]}, 0, Vector2.ZERO).get("name", ""))
	var near := str(sites.sought({"objectives": [deer, gold]}, 0, Vector2.ZERO).get("name", ""))
	var held := sites.sought({"objectives": [[8, 12, 1.0, 0.0, 50, 30, 60]]}, 0, Vector2.ZERO) as Dictionary
	if chase != "the golden deer" or near != "a heap of gold" or not held.is_empty():  # the Fleece in his arms is no goal
		failed += 1
		print("FAIL the arrow and a chase: %s / %s / %s" % [chase, near, held])
	print("cues: %d cases, %d failed" % [cases.size(), failed])
	quit(0 if failed == 0 else 1)
