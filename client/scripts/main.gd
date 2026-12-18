extends Control
## Start screen. Command line (after `--`):
##   --fake             play a synthetic world, no server
##   --view=fps|rts|gods|merchants|spectate  skip the menu
##   --faction=1|2|4|5|7|8  seat to ask for (8 Daedalus, 1 Sparta, 2 Thebes, 4 the Gods, 5 the Merchants, 7 Odysseus; --view=gods picks 4)
##   --shot=PATH        (fps view) save a screenshot after a moment and quit
##   --script-input     (fps view) drive the hero with scripted input, for screenshots

const FPS_SCENE := "res://scenes/fps/fps_view.tscn"
const DAEDALUS_SCENE := "res://scenes/daedalus/daedalus_view.tscn"
const RTS_SCENE := "res://scenes/rts/rts_view.tscn"
const POCKET_SCENE := "res://scenes/pocket/pocket_view.tscn"  # --view=pocket: the Argo pocket of a server started with --pocket-demo

var _args := {}


func _ready() -> void:
	for a in OS.get_cmdline_user_args():
		var kv := a.lstrip("-").split("=", true, 1)
		_args[kv[0]] = kv[1] if kv.size() > 1 else "1"
	Net.set_meta("args", _args)
	if _args.has("view"):
		_start(str(_args["view"]), _args.has("fake"))
		return
	_build_menu()


func _build_menu() -> void:
	var bg := ColorRect.new()
	bg.color = Color(0.05, 0.04, 0.08)
	bg.set_anchors_preset(Control.PRESET_FULL_RECT)
	add_child(bg)
	var box := VBoxContainer.new()
	box.set_anchors_and_offsets_preset(Control.PRESET_CENTER)
	box.custom_minimum_size = Vector2(440, 0)
	box.position -= Vector2(220, 340)
	box.add_theme_constant_override("separation", 10)
	add_child(box)
	var title := UiKit.label("GORGO", 56, UiKit.accent_text())
	title.horizontal_alignment = HORIZONTAL_ALIGNMENT_CENTER
	box.add_child(title)
	var sub := UiKit.label("one world, many ways to play it", UiKit.FONT_BODY, UiKit.MUTED)
	sub.horizontal_alignment = HORIZONTAL_ALIGNMENT_CENTER
	box.add_child(sub)
	# One row per seat: the same button and blurb for every one. The merchants' seat has its slot, greyed out until it exists.
	_seat(box, "Sparta: the hero (first person)", "One Spartan hero. Strip Theban mines, plant Standards, earn Kleos.", func() -> void: _start("fps", false))
	_seat(box, "Thebes: the Sown Men (strategy)", "Command the army. Hold the mines, sow units, hunt the hero.", func() -> void: _start("rts", false))
	_seat(box, "The Gods (stall the match)", "Earn Devotion from Thebes' followers and Spartan deeds; curse both sides. If time runs out, you win.", func() -> void: _start("gods", false))
	_seat(box, "Spectate (watch the bots)", "No seat: four bots play and you see everything, no fog, with a free camera.", func() -> void: _start("spectate", false))
	_seat(box, "Daedalus: the maze keeper (tower defense)", "Lay spikes, snares and alarms in the Labyrinth. Every second a hero spends inside pays you Kleos.", func() -> void: _start("daedalus", false))
	_seat(box, "Odysseus: the infiltrator (stealth)", "Fast and frail, no weapons. Sneak into Theban villages and sabotage them; Q makes you a shimmer and leaves a ghost to fool them.", func() -> void: _start("odysseus", false))
	_seat(box, "The Merchants (run the shop)", "Set prices, boycott, ship cargo, buy the Spartan's goods and resell them. Win on profit.", func() -> void: _start("merchants", false))
	box.add_child(HSeparator.new())
	_seat(box, "Demo: Sparta, no server", "Try the Spartan offline against a scripted world.", func() -> void: _start("fps", true))
	_button(box, "Quit", func() -> void: get_tree().quit())
	var hint := UiKit.label("Esc opens the help for your seat once you are in a match.", UiKit.FONT_SMALL, UiKit.MUTED)
	hint.horizontal_alignment = HORIZONTAL_ALIGNMENT_CENTER
	box.add_child(hint)


func _seat(parent: Control, text: String, blurb: String, cb: Callable) -> void:
	_button(parent, text, cb)
	if cb.is_null():
		(parent.get_child(parent.get_child_count() - 1) as Button).disabled = true
	_desc(parent, blurb)


func _desc(parent: Control, text: String) -> void:
	var l := Label.new()
	l.text = text
	l.add_theme_font_size_override("font_size", UiKit.FONT_SMALL)
	l.add_theme_color_override("font_color", UiKit.MUTED)
	l.horizontal_alignment = HORIZONTAL_ALIGNMENT_CENTER
	l.autowrap_mode = TextServer.AUTOWRAP_WORD_SMART
	parent.add_child(l)


func _note(parent: Control, text: String) -> void:
	var l := Label.new()
	l.text = text
	l.add_theme_font_size_override("font_size", 13)
	l.add_theme_color_override("font_color", Color(0.75, 0.75, 0.85))
	l.autowrap_mode = TextServer.AUTOWRAP_WORD_SMART
	l.horizontal_alignment = HORIZONTAL_ALIGNMENT_CENTER
	parent.add_child(l)


func _button(parent: Control, text: String, cb: Callable) -> void:
	var b := Button.new()
	b.text = text
	b.custom_minimum_size = Vector2(0, 48)
	if not cb.is_null():
		b.pressed.connect(cb)
	parent.add_child(b)


func _start(view: String, fake: bool) -> void:
	var scene := DAEDALUS_SCENE if view == "daedalus" else FPS_SCENE if view == "fps" or view == "odysseus" else (POCKET_SCENE if view == "pocket" else RTS_SCENE)
	var faction := Net.FACTION_SPARTA if view == "fps" or view == "pocket" else Net.FACTION_THEBES
	if view == "gods":
		faction = Net.FACTION_GODS  # the Gods use the strategy camera with their own panel
	if view == "merchants":
		faction = Net.FACTION_MERCHANTS
	if view == "spectate":
		faction = Net.FACTION_SPECTATOR
	if view == "odysseus":
		faction = Net.FACTION_ODYSSEUS
	if view == "daedalus":
		faction = Net.FACTION_DAEDALUS
	if _args.has("faction"):
		faction = int(_args["faction"])
	if not ResourceLoader.exists(scene):
		push_warning("%s is not available yet" % scene)
		return
	Net.set_meta("pocket_real", view == "pocket" and not fake)
	if fake:
		Net.use_fake_world(str(_args.get("replay", "")), faction)
	else:
		Net.start_real(faction)
	if view == "pocket":
		UiKit.set_seat(get_tree().root, 3)   # the Argo seat has its own look
	get_tree().change_scene_to_file.call_deferred(scene)
