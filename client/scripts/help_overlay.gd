class_name HelpOverlay
extends CanvasLayer
# Escape help screen shared by the Spartan (first person) and Theban (strategy)
# views. It never pauses anything: the server keeps running behind it.
# Usage: var h := HelpOverlay.make(Net.FACTION_SPARTA); add_child(h); h.toggle()

signal opened
signal closed

const SPARTA := {
	"title": "SPARTA: the Hero",
	"goal": "You are one Spartan against the army of Thebes. Win by earning Kleos (glory) first: reach the Kleos goal shown at the top, or lead when the clock runs out. You earn Kleos by STRIPPING Theban bronze mines (stand alone near one for 4 seconds: +3), by holding planted Standards (+1 every 5 seconds each), and by killing Thebans (Brutes are worth most) and their tooth fields. Thebes earns Kleos by killing you and by destroying your Standards, so do not wander into the crowd.",
	"controls": [
		["W A S D", "Move"],
		["Mouse", "Look"],
		["Space", "Jump"],
		["Left click", "Use your weapon (a thrown one flies on an arc: aim a little high and lead moving targets)"],
		["Tab", "Next weapon you own"],
		["F1 F2 F3", "At the shop: buy this match's three weapons (they change every game)"],
		["Right click / Shift", "Shield bash"],
		["E", "Plant a Standard (max 2, 20 m apart)"],
		["Esc", "This help (the game keeps running)"],
	],
	"tips": [
		"Follow the gold arrow to a Theban mine and stand beside it, alone, until it is stripped.",
		"Plant a Standard, then go raiding: it earns Kleos while it stands.",
		"Shieldwalls block javelins from the front (arrows not at all): bash them, flank them, or lob a throw over the shield.",
		"Thrown weapons clear trees if you aim up; mountains stop everything.",
		"If a crowd forms, run: you outpace any single Theban.",
	],
}

const THEBES := {
	"title": "THEBES: the Sown Men",
	"goal": "You command the army of Thebes against one Spartan hero. Win by earning Kleos first: you get a lot for killing the hero (less each time) and for destroying the Spartan's Standards. Hold bronze mines for Bronze income, spend Bronze on tooth fields and on sowing units, and keep units at your mines so the Spartan cannot strip them.",
	"controls": [
		["Left click / drag", "Select units, or drag a box"],
		["Right click", "Move (or attack what is there)"],
		["A, then click", "Attack-move"],
		["S", "Stop"],
		["F", "Select all your units"],
		["B", "Build a tooth field (then click to place; right click cancels)"],
		["1 / 2 / 3 / 4", "Sow a Runner / Shieldwall / Brute / Worker from the selected field"],
		["Arrows / Ctrl+WASD / screen edge", "Pan the camera"],
		["Mouse wheel", "Zoom"],
		["Click minimap", "Jump the camera"],
		["Esc", "Clear selection; press again for this help"],
	],
	"tips": [
		"Bronze comes from Workers (key 4): they walk to your mines on their own, and each mine pays for 3. Protect them; the Spartan will hunt them.",
		"Do not spend everything on units at once. Fields cost Bronze too, and a big army without income stalls.",
		"A lone Spartan loses to a crowd, but chasing across the map loses to its speed. Corner them near a mine or a Standard.",
		"Destroy planted Standards: each one you kill is a big Kleos swing for Thebes.",
	],
}

var faction := 1
var _panel: PanelContainer

static func make(f: int) -> HelpOverlay:
	var h := HelpOverlay.new()
	h.faction = f
	return h

func _ready() -> void:
	layer = 60
	process_mode = Node.PROCESS_MODE_ALWAYS
	visible = false
	var data: Dictionary = THEBES if faction == 2 else SPARTA

	var dim := ColorRect.new()
	dim.color = Color(0.03, 0.02, 0.06, 0.78)
	dim.set_anchors_preset(Control.PRESET_FULL_RECT)
	add_child(dim)

	var center := CenterContainer.new()
	center.set_anchors_preset(Control.PRESET_FULL_RECT)
	add_child(center)

	_panel = PanelContainer.new()
	var sb := StyleBoxFlat.new()
	sb.bg_color = Color(0.1, 0.08, 0.13, 0.96)
	sb.border_color = Color(0.85, 0.7, 0.35)
	sb.set_border_width_all(2)
	sb.set_corner_radius_all(8)
	sb.set_content_margin_all(16)
	_panel.add_theme_stylebox_override("panel", sb)
	center.add_child(_panel)

	var col := VBoxContainer.new()
	col.custom_minimum_size = Vector2(760, 0)
	col.add_theme_constant_override("separation", 5)
	_panel.add_child(col)

	col.add_child(_label(data.title, 30, Color(0.95, 0.8, 0.4)))
	var goal := _label(data.goal, 16, Color(0.92, 0.92, 0.95))
	goal.autowrap_mode = TextServer.AUTOWRAP_WORD_SMART
	goal.custom_minimum_size = Vector2(760, 0)
	col.add_child(goal)

	col.add_child(_label("Controls", 20, Color(0.95, 0.8, 0.4)))
	var grid := GridContainer.new()
	grid.columns = 2
	grid.add_theme_constant_override("h_separation", 24)
	grid.add_theme_constant_override("v_separation", 2)
	col.add_child(grid)
	for row in data.controls:
		grid.add_child(_label(row[0], 14, Color(1, 0.9, 0.55)))
		grid.add_child(_label(row[1], 14, Color(0.88, 0.88, 0.92)))

	col.add_child(_label("Tips", 20, Color(0.95, 0.8, 0.4)))
	for t in data.tips:
		var l := _label("- " + t, 14, Color(0.85, 0.88, 0.92))
		l.autowrap_mode = TextServer.AUTOWRAP_WORD_SMART
		l.custom_minimum_size = Vector2(760, 0)
		col.add_child(l)

	var btns := HBoxContainer.new()
	btns.alignment = BoxContainer.ALIGNMENT_CENTER
	btns.add_theme_constant_override("separation", 20)
	col.add_child(btns)
	var resume := Button.new()
	resume.text = "Resume (Esc)"
	resume.custom_minimum_size = Vector2(200, 44)
	resume.pressed.connect(close)
	btns.add_child(resume)
	var quit := Button.new()
	quit.text = "Quit to menu"
	quit.custom_minimum_size = Vector2(200, 44)
	quit.pressed.connect(_quit)
	btns.add_child(quit)

func is_open() -> bool:
	return visible

func toggle() -> void:
	if visible:
		close()
	else:
		open()

func open() -> void:
	visible = true
	opened.emit()

func close() -> void:
	visible = false
	closed.emit()

func _quit() -> void:
	Input.mouse_mode = Input.MOUSE_MODE_VISIBLE
	get_tree().change_scene_to_file("res://scenes/main.tscn")

func _label(text: String, size: int, color: Color) -> Label:
	var l := Label.new()
	l.text = text
	l.add_theme_font_size_override("font_size", size)
	l.add_theme_color_override("font_color", color)
	l.mouse_filter = Control.MOUSE_FILTER_IGNORE
	return l
