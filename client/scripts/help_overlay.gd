class_name HelpOverlay
extends CanvasLayer
# Escape help screen shared by every view (Spartan, Thebes, Gods, the merchants' seat). One table per seat above. It never pauses anything: the server keeps running behind it.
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
		["Q / R", "War cry (roots nearby Thebans) / javelin volley"],
		["1-9 / L / T", "At the shop: buy upgrades / loot the till (from season 4) / sell goods"],
		["Esc", "This help (the game keeps running)"],
	],
	"tips": [
		"Look for a Theban mine (guards gather around them) and stand beside it, alone, until it is stripped.",
		"Plant a Standard, then go raiding: it earns Kleos while it stands.",
		"Shieldwalls block javelins from the front (arrows not at all): bash them, flank them, or lob a throw over the shield.",
		"Thrown weapons clear trees if you aim up; mountains stop everything.",
		"If a crowd forms, run: you outpace any single Theban.",
	],
}

const ATHENS := {
	"title": "ATHENS: the City League",
	"goal": "You win by trade: every 5 Grain sold at the port or to Thebes and every 2 Arms sold to Thebes is a Kleos, and the first to the goal wins. You make nothing from mines. Farms grow Grain when Workers stand at them, Traders carry it to your Workshop (which turns 2 Grain into an Arm) or to the port, and Hoplites need an Arm each. Thebes pay you for Arms and Grain; the Spartan hero raids all of it.",
	"controls": [
		["Left click / drag", "Select units, or drag a box"],
		["Right click", "Move (or attack what is there)"],
		["A, then click", "Attack-move"],
		["S", "Stop"],
		["B / V / N", "Build an Agora / a Farm / a Workshop (then click a green spot)"],
		["1 / 2 / 3", "Raise a Worker / Trader / Slinger at an Agora"],
		["4", "Raise a Hoplite at a Workshop (costs 70 Bronze and 1 Arm)"],
		["Arrows / Ctrl+WASD / screen edge", "Pan the camera"],
		["Mouse wheel", "Zoom"],
		["Esc", "Clear selection; press again for this help"],
	],
	"tips": [
		"Workers walk to a Farm on their own, three per Farm. More workers at a Farm means Grain faster.",
		"Idle Traders do the loop by themselves: Farm, then Workshop while it has room, then the port. Send one to a Farm to start it sooner.",
		"Thebes buy Arms by standing a unit at your Workshop, and Grain from your Farms. Keep them supplied and your Bronze follows.",
		"Hoplites guard the town; the Spartan hero hunts Traders and Farms first.",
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
		["5 / 6 / 7", "Sow a Slinger / Drummer (after the build-up) / Trader (carries the Spartan's goods to the port)"],
		["G", "Send the selected units to the shop (drills and upgrades)"],
		["H", "Send the selected units to Athens' workshop to buy Arms"],
		["Z / X / C", "Counter doctrine for 2 Arms: Phalanx (vs ranged harm), Sappers (vs Standards), Hounds (vs mine raids). The Scouts line says which"],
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

const GODS := {
	"title": "THE GODS: stall the match",
	"goal": "You are the gods of the world. You have no army and no hero: you see the whole map and spend Devotion on powers that slow the Spartan, wreck Thebes or feed the monsters. Devotion comes from Theban followers (a trickle for every living unit, a lump for each one sown, a loss for each one killed) and from a share of what the Spartan earns from shrines, beasts, the relic, the riddle and the Minotaur. If the clock runs out and nobody reached the Kleos goal, the Gods win.",
	"controls": [
		["1 - 9, 0, -, =", "Cast Lame foot / Bad harvest / Market fever / Earthquake / Summon beast / Stillness / Rouse the beasts / Wake the Minotaur / Plague / Seal the shrines / Smite / Send a Daimon"],
		["Click a power", "Same as the key; Earthquake, Summon and Daimon then wait for a click on the map"],
		["Left click (aiming)", "Choose the point for Earthquake, Summon, Smite or a Daimon"],
		["Esc", "Cancel aiming; press again for this help"],
		["Arrows / Ctrl+WASD / screen edge", "Pan the camera"],
		["Mouse wheel", "Zoom"],
		["Click minimap", "Jump the camera"],
	],
	"tips": [
		"Curse whoever is ahead: Lame foot and Market fever hurt the Spartan, Bad harvest and Stillness hurt Thebes.",
		"Earthquake needs a crowd. Summon beast works best near the Spartan's route.",
		"Devotion is capped, so spend it; powers rest for a while after each use.",
		"More Devotion comes from a dead Spartan, a tithe of every shop sale and a share of the Minotaur's bounty. Rouse the beasts and Wake the Minotaur put the monsters between the Spartan and his money.",
		"Smite lands after a short warning, so aim where he is going, not where he is.",
	],
}

const SPECTATOR := {
	"title": "SPECTATING",
	"goal": "Four bots play the match and you see all of it: no fog, every unit, hero, shrine and trade route. You cannot command anything.",
	"controls": [
		["1 / 2 / 3 / 4 / 5", "Jump to the Spartan hero / the Theban base / the Exchange / the dock / Odysseus"],
		["F", "Follow the Spartan hero"],
		["Arrows / Ctrl+WASD / screen edge", "Pan the camera"],
		["Wheel", "Zoom"],
		["Esc", "This help"],
	],
	"tips": [
		"When a match ends a new one starts by itself.",
	],
}

const ODYSSEUS := {
	"title": "ODYSSEUS, THE INFILTRATOR",
	"goal": "You are as fast as the Spartan but frail, with no weapons. Slip into Theban villages and sabotage their buildings, knife beasts, rob Traders and pray at shrines. Thebes must spot you and pin you down with several units.",
	"controls": [
		["WASD / mouse", "Move and look"],
		["Space", "Jump"],
		["Q", "Veil: for 5 s only units within 4 m see you (you move at half speed) and a ghost of you walks off to fool the Theban player. 40 s to rest."],
		["Left click", "Knife a beast within 3 m. A beast that has not noticed you (or any, while veiled) takes triple damage."],
		["Hold F", "Next to a Theban building: sabotage it (3 s). Next to a loaded Trader (Theban or Merchant caravan): steal its goods (2 s). At the shop counter: rob the till (2 s). At a ready shrine: pray (2.5 s) for Drachma, Devotion for the Gods and a rested Veil."],
		["F at a gate", "Enter or leave the Labyrinth"],
		["Esc", "This help"],
	],
	"tips": [
		"Several Theban units around you slow you down; keep moving and keep away from towers.",
		"Use the Veil to cross open ground, then stand at a building while the ghost draws the hunters away.",
	],
}

const MERCHANTS := {
	"title": "THE MERCHANTS",
	"goal": "You run the Corinthian shop. Every sale across your counter pays you a cut, cargo ships earn a profit, and you buy the Spartan's beast goods cheap and resell them to Theban Traders. Every 20 Silver of profit is a Kleos: reach the goal ahead of both sides and you win.",
	"controls": [
		["S", "Send a cargo ship to the port"],
		["G", "Hire a guard: a tough, fairly quick unit (9 m/s, heroes run 12) that attacks any hero it sees. Click it, then right-click to move it, or A and click to attack-move. Each living guard also cuts a Spartan loot."],
		["+ / -", "Raise or lower a markup (50% to 200%)"],
		["Toggle a good", "Withhold it: a boycott costs you sales but starves a side"],
		["Arrows / wheel", "Pan and zoom"],
		["Esc", "This help"],
	],
	"tips": [
		"Raise the price of what the leader needs; lower it to keep the trailing side buying.",
		"A boycott of the Spartan's upgrades or of Theban drills is strong early and costly late.",
		"Guards are your answer to the infiltrator and the Spartan: park them at the counter, or send them after a thief. Keep them alive and they pay for themselves once the till is full and the loot season (4) arrives.",
		"Goods: the Spartan sells you goods at the shop; Theban Traders at the shop buy them from your warehouse at your goods price.",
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
	var data: Dictionary = {1: SPARTA, 2: THEBES, 4: GODS, 5: MERCHANTS, 6: SPECTATOR, 7: ODYSSEUS, 8: ATHENS}.get(faction, SPARTA)

	var dim := ColorRect.new()
	dim.color = Color(0.03, 0.02, 0.06, 0.78)
	dim.set_anchors_preset(Control.PRESET_FULL_RECT)
	add_child(dim)

	var center := CenterContainer.new()
	center.set_anchors_preset(Control.PRESET_FULL_RECT)
	add_child(center)

	_panel = PanelContainer.new()
	var sb := UiKit.panel_style(0.96)
	sb.set_content_margin_all(16)
	_panel.add_theme_stylebox_override("panel", sb)
	center.add_child(_panel)

	var col := VBoxContainer.new()
	col.custom_minimum_size = Vector2(760, 0)
	col.add_theme_constant_override("separation", 5)
	_panel.add_child(col)

	col.add_child(_label(data.title, 30, UiKit.accent_text()))
	var goal := _label(data.goal, 16, Color(0.92, 0.92, 0.95))
	goal.autowrap_mode = TextServer.AUTOWRAP_WORD_SMART
	goal.custom_minimum_size = Vector2(760, 0)
	col.add_child(goal)

	col.add_child(_label("Controls", 20, UiKit.accent_text()))
	var grid := GridContainer.new()
	grid.columns = 2
	grid.add_theme_constant_override("h_separation", 24)
	grid.add_theme_constant_override("v_separation", 2)
	col.add_child(grid)
	for row in data.controls:
		grid.add_child(_label(row[0], 14, Color(1, 0.9, 0.55)))
		grid.add_child(_label(row[1], 14, Color(0.88, 0.88, 0.92)))

	col.add_child(_label("Tips", 20, UiKit.accent_text()))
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
