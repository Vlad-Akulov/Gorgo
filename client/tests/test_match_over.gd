## The end of a match and what comes after it, with no server: the result card says who won and with how much, and
## neither a new match nor leaving for the menu keeps anything of the old one.
##   godot --headless --path client -s res://tests/test_match_over.gd
extends SceneTree

var failed := 0


func _initialize() -> void:
	_run.call_deferred()


func expect(what: String, ok: bool) -> void:
	if not ok:
		failed += 1
		print("FAIL " + what)


func _run() -> void:
	var net := root.get_node("Net")
	var hud := root.get_node("WorldEventsHud")
	var card := root.get_node("MatchResult")
	var sfx := root.get_node("Sfx")
	net.set_meta("args", {})
	net.me_faction = 2

	# A match late on: every watch-fire lit, every Standard up, long past the start.
	var fires := [[1, 6, 10, 10, 0, 1, 0], [2, 33, 20, 20, 0, 1, 0], [3, 33, 30, 30, 0, 1, 0], [4, 33, 40, 40, 0, 1, 0]]
	_show(net, {"tick": 90000, "objectives": fires, "match": {"phase": 1, "goal": 360, "left": 600}})
	expect("the lit fires and Standards are noticed", hud.fires_lit and hud.banners_up)

	# Thebes reach the goal.
	_show(net, {"tick": 90060, "match": {"phase": 2, "winner": 2, "goal": 360, "left": 500, "thebes": 362, "sparta": 120, "athens": 0, "merchants": 40}})
	var says := _text(card)
	expect("the card is up", card._card.visible)
	expect("the winner is told they won, and why: " + says, "VICTORY" in says and "Thebes win: first to 360 Kleos" in says)
	for side in ["Sparta", "Thebes (you)", "Athens", "Corinth"]:
		expect("%s is on the card" % side, side in says)
	expect("with their scores: " + says, "362 Kleos" in says and "120 Kleos" in says and "0 Kleos" in says and "40 Kleos" in says)
	net.me_faction = 1
	_show(net, {"tick": 90120, "match": {"phase": 2, "winner": 8, "goal": 360, "left": 0, "athens": 200, "sparta": 120}})
	says = _text(card)
	expect("a loser is told so, and that time ran out: " + says, "DEFEAT" in says and "Athens wins: the clock ran out" in says)

	# The next match: what was up in the old one is not news in the new.
	net.new_match.emit()
	hud.clear_cues()
	_show(net, {"tick": 5, "objectives": [[1, 6, 10, 10, 0, 0, 0]], "match": {"phase": 1, "goal": 360, "left": 900}})
	expect("no word of the old fires or Standards: " + hud.cue_text(), not "watch-fire" in hud.cue_text() and not "Standard" in hud.cue_text())
	expect("the sound timers run forwards again", sfx._bird_t < 14.0 and sfx._growl_t < 6.0)
	expect("the card is gone", not card._card.visible)

	# Leaving for the menu with a result, an event and news on screen.
	_show(net, {"tick": 100, "objectives": fires + [[9, 12, 0, 0, 0, 14, 30]], "match": {"phase": 1, "goal": 360, "left": 600}})
	hud.warning_up = true  # a god's warning was up: the view that would have taken it down is gone
	net.start_lobby()
	await process_frame
	await process_frame
	expect("the menu has no event, fire line or news left", not hud._banner.visible and not hud._fires.visible and hud.cue_text() == "" and not hud.warning_up)
	net.in_menu = false
	_show(net, {"tick": 200, "match": {"phase": 2, "winner": 2, "goal": 360, "left": 5, "thebes": 362}})
	net.start_lobby()
	expect("nor a result card", not card._card.visible)

	print("match over: %d failed" % failed)
	quit(1 if failed > 0 else 0)


func _show(net: Node, world: Dictionary) -> void:
	net.world = world
	net.render_world = world
	net.world_updated.emit()


func _text(card: Node) -> String:
	return "\n".join(PackedStringArray(card.find_children("*", "Label", true, false).map(func(l: Label) -> String: return l.text)))
