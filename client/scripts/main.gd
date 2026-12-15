extends Control
## Start screen. Command line (after `--`):
##   --fake             play a synthetic world, no server
##   --view=fps|rts     skip the menu
##   --faction=1|2      seat to ask for (1 Sparta, 2 Thebes)
##   --shot=PATH        (fps view) save a screenshot after a moment and quit
##   --script-input     (fps view) drive the hero with scripted input, for screenshots

const FPS_SCENE := "res://scenes/fps/fps_view.tscn"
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
	var box := VBoxContainer.new()
	box.set_anchors_and_offsets_preset(Control.PRESET_CENTER)
	box.custom_minimum_size = Vector2(360, 0)
	box.position -= Vector2(180, 150)
	box.add_theme_constant_override("separation", 12)
	add_child(box)
	var title := Label.new()
	title.text = "GORGO"
	title.add_theme_font_size_override("font_size", 56)
	title.horizontal_alignment = HORIZONTAL_ALIGNMENT_CENTER
	box.add_child(title)
	var sub := Label.new()
	sub.text = "one world, two ways to play it"
	sub.horizontal_alignment = HORIZONTAL_ALIGNMENT_CENTER
	box.add_child(sub)
	_button(box, "Sparta: the hero (first person)", func() -> void: _start("fps", false))
	_button(box, "Thebes: the Sown Men (strategy)", func() -> void: _start("rts", false))
	_button(box, "Demo: Sparta, no server", func() -> void: _start("fps", true))
	_button(box, "Quit", func() -> void: get_tree().quit())


func _button(parent: Control, text: String, cb: Callable) -> void:
	var b := Button.new()
	b.text = text
	b.custom_minimum_size = Vector2(0, 48)
	b.pressed.connect(cb)
	parent.add_child(b)


func _start(view: String, fake: bool) -> void:
	var scene := FPS_SCENE if view == "fps" else (POCKET_SCENE if view == "pocket" else RTS_SCENE)
	var faction := Net.FACTION_SPARTA if view == "fps" or view == "pocket" else Net.FACTION_THEBES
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
	get_tree().change_scene_to_file.call_deferred(scene)
