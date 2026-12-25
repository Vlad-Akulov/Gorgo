## Live check of match end and what follows, for one seat: play to the end and read the result card, wait for the next
## match, then at its end quit to the menu and take another seat (any script error fails the run in the wrapper below).
## Needs a short match:
##   gorgo_server --match-seconds 25 & gorgo_client_bridge --server 127.0.0.1:7000 &
##   xvfb-run -a godot --path client --rendering-driver opengl3 -s res://tests/e2e_rematch.gd -- <seat> [out-prefix]
## tools/test_rematch.sh runs every seat.
extends SceneTree

const SEATS := {"sparta": 1, "thebes": 2, "merchants": 5, "spectate": 6, "athens": 8}
const NEXT := {"sparta": "thebes", "thebes": "merchants", "merchants": "athens", "athens": "spectate", "spectate": "sparta"}
const TITLES := {"sparta": "Sparta: the hero", "thebes": "Thebes: the Sown Men", "merchants": "Corinth", "athens": "Athens: the City League", "spectate": "Spectate"}

var failed := 0


func _initialize() -> void:
	_run.call_deferred()


func _run() -> void:
	var args := OS.get_cmdline_user_args()
	var seat := args[0] if args.size() > 0 else "thebes"
	var out := args[1] if args.size() > 1 else "/tmp/rematch_" + seat
	root.size = Vector2i(1280, 720)
	var net := root.get_node("Net")
	net.set_meta("args", {"nointro": true})
	net.start_real(SEATS[seat])
	var scene: Node = load("res://scenes/fps/fps_view.tscn" if seat == "sparta" else "res://scenes/rts/rts_view.tscn").instantiate()
	root.add_child(scene)
	current_scene = scene  # as the menu would leave it, so that "Quit to menu" replaces it
	var rematches := [0]
	net.new_match.connect(func() -> void: rematches[0] += 1)
	if not await _until(func() -> bool: return int(net.world.get("match", {}).get("phase", 0)) == 2, 90.0):
		print("FAIL the match never ended: %s" % str(net.world.get("match", {})))
		quit(1)
		return
	await create_timer(1.0).timeout
	root.get_texture().get_image().save_png(out + "_end.png")
	_check_card(net, seat)
	var t_end := Time.get_ticks_msec()
	var ok := await _until(func() -> bool:
		var m: Dictionary = net.world.get("match", {})
		return rematches[0] > 0 and int(m.get("phase", 0)) == 1, 40.0)
	print("new match seen %.1f s after the screenshot of the end, left %s, fps %d" % [(Time.get_ticks_msec() - t_end) / 1000.0, str(net.world.get("match", {}).get("left")), Engine.get_frames_per_second()])
	await create_timer(3.0).timeout
	root.get_texture().get_image().save_png(out + "_next.png")
	var w: Dictionary = net.world
	print("%s: rematches %d, match %s, me %s, units %d buildings %d" % [seat, rematches[0], str(w.get("match", {})), str(w.get("me", {})).left(160), (w.get("units", []) as Array).size(), (w.get("buildings", []) as Array).size()])
	_expect("the result card is down in the next match", not root.get_node("MatchResult")._card.visible)
	await _leave_and_join(net, seat, scene)
	quit(0 if ok and failed == 0 else 1)


func _expect(what: String, ok: bool) -> void:
	if not ok:
		failed += 1
		print("FAIL " + what)


func _check_card(net: Node, seat: String) -> void:
	var card: Node = root.get_node("MatchResult")
	var m: Dictionary = net.world.get("match", {})
	var says := "\n".join(PackedStringArray(card.find_children("*", "Label", true, false).map(func(l: Label) -> String: return l.text)))
	var winner := int(m.get("winner", 0))
	print("card: " + says.replace("\n", " | "))
	_expect("the card is up", card._card.visible)
	_expect("it names the winner %d" % winner, str({1: "Sparta wins", 2: "Thebes win", 5: "Corinth wins", 8: "Athens wins"}.get(winner, "A draw")) in says)
	if winner != 0 and seat != "spectate":
		_expect("it says whether we won", ("VICTORY" if winner == SEATS[seat] else "DEFEAT") in says)
	for side in ["sparta", "thebes", "athens", "merchants"]:
		_expect("it has %s's %d Kleos" % [side, int(m.get(side, 0))], "%d Kleos" % int(m.get(side, 0)) in says)


## The next match ends too: leave from its result card by the help page, then take another seat from the menu.
func _leave_and_join(net: Node, seat: String, scene: Node) -> void:
	if not await _until(func() -> bool: return int(net.world.get("match", {}).get("phase", 0)) == 2, 90.0):
		_expect("the second match ends", false)
		return
	await create_timer(0.5).timeout
	# A real click on the card's button (the Spartan's mouse is locked until the card frees it).
	if seat == "sparta":
		_expect("the card frees the mouse", Input.mouse_mode == Input.MOUSE_MODE_VISIBLE)
	var out_by := _button(root.get_node("MatchResult")._card, "Change side" if seat in ["sparta", "merchants", "spectate"] else "Quit to menu")
	var at := out_by.get_global_rect().get_center()
	var move := InputEventMouseMotion.new()
	move.position = at
	move.global_position = at
	root.push_input(move, true)
	for down in [true, false]:
		var e := InputEventMouseButton.new()
		e.button_index = MOUSE_BUTTON_LEFT
		e.position = at
		e.global_position = at
		e.pressed = down
		root.push_input(e, true)
	if not await _until(func() -> bool: return current_scene != null and current_scene.scene_file_path == "res://scenes/main.tscn", 10.0):
		_expect("the card's button brings up the menu", false)
		return
	await create_timer(1.5).timeout
	root.get_texture().get_image().save_png("/tmp/rematch_" + seat + "_menu.png")
	var hud: Node = root.get_node("WorldEventsHud")
	_expect("no result card over the menu", not root.get_node("MatchResult")._card.visible)
	_expect("no news or event over the menu", hud.cue_text() == "" and not hud._banner.visible and not hud._fires.visible)
	var next: String = NEXT[seat]
	var play: Button = null
	for card in current_scene.find_children("*", "PanelContainer", true, false):
		if card.find_children("*", "Label", true, false).any(func(l: Label) -> bool: return l.text == TITLES[next]):
			play = _button(card, "Play")
	_expect("the menu offers %s" % next, play != null and not play.disabled)
	if play == null:
		return
	play.pressed.emit()
	var joined := await _until(func() -> bool: return net.me_faction == SEATS[next] and not net.world.get("match", {}).is_empty(), 30.0)
	_expect("we are in as %s" % next, joined)
	await create_timer(3.0).timeout
	root.get_texture().get_image().save_png("/tmp/rematch_" + seat + "_joined.png")
	print("%s then %s: match %s" % [seat, next, str(net.world.get("match", {})).left(200)])


func _button(under: Node, starts: String) -> Button:
	for b in under.find_children("*", "Button", true, false):
		if b.text.begins_with(starts):
			return b
	return null


func _until(cond: Callable, secs: float) -> bool:
	var t0 := Time.get_ticks_msec()
	while not cond.call():
		if Time.get_ticks_msec() - t0 > secs * 1000.0:
			return false
		await process_frame
	return true
