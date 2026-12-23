class_name HelpOverlay
extends CanvasLayer
# Escape help screen shared by every view (Spartan, Thebes, Gods, the merchants' seat). One table per seat above. It never pauses anything: the server keeps running behind it.
# Usage: var h := HelpOverlay.make(Net.FACTION_SPARTA); add_child(h); h.toggle()

signal opened
signal closed

const SPARTA := {
	"title": "SPARTA: the Hero",
	"goal": "You are one Spartan against the army of Thebes. Win by earning Kleos (glory) first: reach the Kleos goal shown at the top, or lead when the clock runs out. You earn Kleos by STRIPPING Theban silver mines (stand alone near one for 4 seconds: +3), by holding planted Standards (+1 every 5 seconds each), and by killing Thebans (Brutes are worth most) and their tooth fields. Thebes earns Kleos by killing you and by destroying your Standards, so do not wander into the crowd.",
	"controls": [
		["W A S D", "Move"],
		["Mouse", "Look (if it won't lock, move it off centre; arrows also turn)"],
		["Space", "Jump"],
		["Left click", "Use your weapon (a thrown one flies on an arc: aim a little high and lead moving targets)"],
		["Tab", "Next weapon you own"],
		["F1 F2 F3", "At the shop: buy this match's three weapons (they change every game)"],
		["Right click / Shift", "Shield bash; hold it to keep the shield up (stops stones and bolts); raise it just as one arrives to send it back"],
		["E", "Plant a Standard (max 2, 20 m apart)"],
		["F", "Go in or out of the Labyrinth at a gate"],
		["Q / R", "War cry (roots nearby Thebans, and breaks their Phalanx, Sappers or Hounds if it catches 3) / javelin volley"],
		["1-9 / L / T", "At the shop: buy upgrades / loot the till (from season 4) / sell goods"],
		["F4 / F5", "At the shop: sell beast pelts to Athens / to Thebes (their Tannery arms their spearmen with them)"],
		["F6 / F7", "At the shop: sell adamantium from the Labyrinth to Athens / to Thebes (their heaviest troops need it)"],
		["Death", "Dying spills half of the pelts and adamantium you carry"],
		["` (left of 1)", "Relations: friend, neutral or enemy toward each faction. Your weapons pass friends by."],
		["Who attacks you", "Enemies of yours do on sight. A neutral faction turns enemy when you hit it. A friendly city pays half again for goods."],
		["Esc", "This help (the game keeps running)"],
	],
	"tips": [
		"Look for a Theban mine (guards gather around them) and stand beside it, alone, until it is stripped.",
		"Plant a Standard, then go raiding: it earns Kleos while it stands.",
		"Brutes are soft at the back: a hit on the glowing plate does triple damage.",
		"Shieldwalls block javelins from the front (arrows not at all): one bash stuns them for 3 seconds with their back to you; you can also flank them or lob a throw over the shield.",
		"Thrown weapons clear trees if you aim up; mountains stop everything.",
		"If a crowd forms, run: you outpace any single Theban.",
	],
}

const ATHENS := {
	"title": "ATHENS: the City League",
	"goal": "You win by trade: every 2 Grain sold at the port or to Thebes and every Arm sold to Thebes is a Kleos, and the first to the goal wins. You make nothing from mines. Farms grow Grain while Workers you sent are at them, Traders carry it to your Workshop (which turns 2 Grain into an Arm) or to the port, and Hoplites need an Arm each. Thebes pay you for Arms and Grain; the Spartan hero raids all of it.",
	"controls": [
		["Left click / drag", "Select units, or drag a box"],
		["Right click", "Move (or attack what is there)"],
		["Right click a Trader", "Selected fighters escort it, yours or the other city's"],
		["A, then click", "Attack-move"],
		["S", "Stop"],
		["Click a yard, port, Trader or guard", "Its trade choices in a small panel: the same as the keys below (the Spartan too, for Relations)"],
		["Delete twice", "Remove the selected units (no refund)"],
		["Double-click a unit", "Select all of that kind on screen"],
		["Space", "Look where you are under attack"],
		["Click a Worker", "The build menu: Agora, Farm, Workshop, Tannery (or press B / V / N / K, then click a green spot)"],
		["1 / 2 / 3", "Raise a Worker / Trader / Slinger at an Agora"],
		["4", "Raise a Hoplite at a Workshop (costs 3 silver and 1 Arm)"],
		["Z / X", "Sell Thebes Arms at the fair price / dear"],
		["` (left of 1)", "Relations: an enemy is attacked on sight and trade with them is shut; neutrals turn enemy if hit; friends are never attacked"],
		[".", "Next idle Worker or Trader (also the Idle button)"],
		["Shift + place / right click", "A builder's next job, taken up when the one it is on is done"],
		["Trader: right click", "A Farm, post, the port, your Workshop or a Theban Sawmill: it runs that route. Shift + right click: the other end"],
		["Y", "Your Grain: feed the forge first, or ship it all to market"],
		["O", "Sign the pact between Thebes and Athens (both must); turning enemy then breaks it and costs you"],
		["I", "Hire a Merchant guard for 120 silver (two at most): yours to command, outside the population cap"],
		["P", "Offering at Delphi for 10 Kleos: 80 silver and the other city's goods (4 Arms for Thebes, 3 timber for Athens)"],
		["5", "Raise a Champion at a Workshop (4 silver and 1 adamantium, which only the Spartan can bring you)"],
		["Arrows / Ctrl+WASD / screen edge", "Pan the camera"],
		["Mouse wheel", "Zoom"],
		["Esc", "Clear selection; press again for this help"],
	],
	"tips": [
		"Workers do nothing until told: pick them and right click a Farm (three per Farm) or a building site.",
		"Send a Trader to your Farm: it takes Grain to the Workshop while it has room, then the port. To a Theban Sawmill: timber, for 2 Arms from 2 Grain.",
		"Thebes buy Arms by standing a unit at your Workshop, and Grain from your Farms. Keep them supplied and your silver follows.",
		"Hoplites guard the town; the Spartan hero hunts Traders and Farms first.",
	],
}

const THEBES := {
	"title": "THEBES: the Sown Men",
	"goal": "You command the army of Thebes against one Spartan hero. Win by earning Kleos first: you get a lot for killing the hero (less each time) and for destroying the Spartan's Standards. Growing scores too: a finished building is 1 to 5 (the first three of each kind), a unit half a point up to 3 for a Brute, a mine you keep a unit at 1 every 100 s after the build-up, a lit watch-fire 1 every 20 s. Replacing what you lost pays nothing. Hold silver mines, cut wood at a Sawmill, spend both on tooth fields and on sowing units, and keep units at your mines so the Spartan cannot strip them. You do not forge Arms: Athens does. Buy them and spend them on doctrines that counter whatever is hurting you.",
	"controls": [
		["Left click / drag", "Select units, or drag a box"],
		["Right click", "Move (or attack what is there)"],
		["Right click a Trader", "Selected fighters escort it, yours or the other city's"],
		["Click a yard, port, Trader or guard", "Its trade choices in a small panel: the same as the keys below (the Spartan too, for Relations)"],
		["` (left of 1)", "Relations: an enemy is attacked on sight and trade with them is shut; neutrals turn enemy if hit; friends are never attacked"],
		["J", "Athenian Grain your Traders buy: sell it at the port, or feed it to the army (fed Thebans heal)"],
		["O", "Sign the pact between Thebes and Athens (both must); turning enemy then breaks it and costs you"],
		["I", "Hire a Merchant guard for 120 silver (two at most): yours to command, outside the population cap"],
		["P", "Offering at Delphi for 10 Kleos: 80 silver and the other city's goods (4 Arms for Thebes, 3 timber for Athens)"],
		["A, then click", "Attack-move"],
		["S", "Stop"],
		["Delete twice", "Remove the selected units (no refund)"],
		["F", "Select all your units"],
		["Double-click a unit", "Select all of that kind on screen"],
		["Space", "Look where you are under attack"],
		[".", "Next idle Worker or Trader (also the Idle button)"],
		["Shift + place / right click", "A builder's next job, taken up when the one it is on is done"],
		["Trader: right click", "A post, the port, the Exchange or an Athenian Farm: it runs that route. Shift + right click: the other end"],
		["Click a Worker", "The build menu: tooth field, Sawmill, Barracks, Pit, Tannery (or press B / V / N / M / K, then click to place)"],
		["1 / 4 / 7", "Sow a Runner / Worker / Trader at a tooth field (a Trader waits until you give it a route)"],
		["2 / 5", "Raise a Shieldwall / Slinger at a Barracks (the Slinger after the build-up)"],
		["3 / 6", "Raise a Brute / Drummer at a Pit (a Brute needs adamantium; the Drummer comes after the build-up)"],
		["G", "Send the selected units to the shop (drills and upgrades)"],
		["H", "Send the selected units to Athens' workshop to buy Arms"],
		["Z / X / C / T / R", "Counter doctrine for 2 Arms: Phalanx (ranged harm), Sappers (Standards), Hounds (mine raids), Hecatomb (the Gods), Smugglers (the Merchants)"],
		["Arrows / Ctrl+WASD / screen edge", "Pan the camera"],
		["Mouse wheel", "Zoom"],
		["Click minimap", "Jump the camera; right click there sends the selected units (to a job or a route too)"],
		["Esc", "Clear selection; press again for this help"],
	],
	"tips": [
		"Silver and wood come from Workers (key 4) you send: right click a mine or Sawmill with them (3 each), or a site to build it. Protect them.",
		"Do not spend everything on units at once. Fields cost silver too, and a big army without income stalls.",
		"A lone Spartan loses to a crowd, but chasing across the map loses to its speed. Corner them near a mine or a Standard.",
		"Destroy planted Standards: each one you kill is a big Kleos swing for Thebes.",
		"Watch the Scouts line: it names the doctrine that answers the hero, the Gods or the Merchants right now.",
		"The hero's war cry breaks a Phalanx, Sappers or Hounds if it catches 3 of your units: do not bunch up around them.",
		"Out of Arms? Keep one unit standing at Athens' Workshop: it buys one whenever the Workshop has stock and you have 4 silver.",
	],
}

const GODS := {
	"title": "THE GODS: stall the match",
	"goal": "You are the gods of the world. You have no army and no hero: you see the whole map and spend Devotion on powers that fall on every side, or feed the monsters. Devotion comes from the two cities' followers (a trickle for every living unit, a lump for each one sown, a loss for each one killed) and from a share of what the Spartan earns from shrines, beasts, the relic, the riddle and the Minotaur. If the clock runs out and nobody reached the Kleos goal, the Gods win.",
	"controls": [
		["1 - 9, 0, -, =", "Cast Lame foot / Bad harvest / Market fever / Earthquake / Summon beast / Stillness / Rouse the beasts / Wake the Minotaur / Plague / Seal the shrines / Smite / Send a Daimon"],
		["Click a power", "Same as its key, and the way to cast the ones without one"],
		["No key", "The Giants, Whispers, crag, river, pass, Turn the Labyrinth and Cast below are click only"],
		["Left click (aiming)", "Choose the point for Earthquake, Summon, Smite, Cast below, either Giant, a Daimon, or where to reshape the ground (crag, river, pass)"],
		["Pact buttons", "Offer a player a task for a lasting boon; missing it curses them"],
		["V", "Where your Devotion comes from"],
		["` (left of 1)", "Relations: your powers pass over friends and strike everyone else"],
		["Esc", "Cancel aiming; press again for this help"],
		["Arrows / Ctrl+WASD / screen edge", "Pan the camera"],
		["Mouse wheel", "Zoom"],
		["Click minimap", "Jump the camera; right click there sends the selected units (to a job or a route too)"],
	],
	"tips": [
		"Every curse falls on every side, so pick the one that hurts the leader most. Aimed powers hit whoever stands in the mark.",
		"Earthquake needs a crowd. Summon beast works best near the Spartan's route.",
		"Devotion is capped, so spend it; powers rest for a while after each use.",
		"More Devotion comes from a dead Spartan, a tithe of every shop sale and a share of the Minotaur's bounty. Rouse the beasts and Wake the Minotaur put the monsters between the Spartan and his money.",
		"Powers gather for a few seconds before they strike. Smite kills all in its circle, so aim where he is going.",
	],
}

const SPECTATOR := {
	"title": "SPECTATING",
	"goal": "Bots play the match and you see all of it: no fog, every unit, hero, shrine and trade route. You cannot command anything.",
	"controls": [
		["1 / 2 / 3 / 4 / 5", "Jump to the Spartan hero / the Theban base / the Exchange / the dock / Athens"],
		["F", "Follow the Spartan hero"],
		["Arrows / Ctrl+WASD / screen edge", "Pan the camera"],
		["Wheel", "Zoom"],
		["Click minimap", "Jump the camera"],
		["M", "Whole map"],
		["Esc", "This help"],
	],
	"tips": [
		"When a match ends a new one starts by itself.",
	],
}

const MERCHANTS := {
	"title": "THE MERCHANTS",
	"goal": "You run the Corinthian shop. Every sale across your counter pays you a cut, cargo ships earn a profit, and you buy the Spartan's beast goods cheap and resell them to Theban Traders. Every 20 Silver of profit is a Kleos: reach the goal ahead of both sides and you win.",
	"controls": [
		["Click the port, the Exchange, a caravan or a guard", "Its choices in a small panel: the same as the keys below"],
		["S", "Send a cargo ship to the port"],
		["Z / X", "Send a ship for goods instead: Arms for Thebes or timber for Athens (100 Silver, 8 Kleos for you, no Silver back)"],
		["C", "Raise a caravan: your own Trader, which works the posts and the port by itself (up to 3)"],
		["G", "Hire a guard: a tough, fairly quick unit (9 m/s, heroes run 12) that attacks your enemies on sight (` sets them). Click it, then right-click to move it, or A and click to attack-move. Each living guard also cuts a Spartan loot."],
		["V", "Hold a festival (100 Silver, and more each time): for 90 s the cities' Grain sells for double at the port, and every 2 brought is a Kleos for you"],
		["1 - 5", "Raise that price by 10%; with Shift, lower it (50% to 200%). The - and + buttons do the same"],
		["Space", "Look where your caravans or guards are under attack"],
		["` (left of 1)", "Relations: your guards attack enemies on sight; neutrals turn enemy if hit. Enemy cities get no hired guards or imports"],
		["B", "Boycott: pick goods to withhold. It costs you sales but starves a side"],
		["Arrows / wheel", "Pan and zoom"],
		["Click minimap", "Jump the camera"],
		["Esc", "This help"],
	],
	"tips": [
		"Raise the price of what the leader needs; lower it to keep the trailing side buying.",
		"A boycott of the Spartan's upgrades or of Theban drills is strong early and costly late.",
		"Guards are your answer to the Spartan: park them at the counter, or send them after a thief. Keep them alive and they pay for themselves once the till is full and the loot season (4) arrives.",
		"Goods: the Spartan sells you goods at the shop; Theban Traders at the shop buy them from your warehouse at your goods price.",
	],
}

const ARGO := {
	"title": "ARGO: the Pocket",
	"goal": "Your crew fights in turns inside the pocket while the world outside runs in real time. Between turns you have a short window to give orders; they all run at the next turn. Hold the star for 2 turns in a row with no intruder within 3 cells: its guardians, or anyone from outside who does not belong to the seat you sail for (Q). A star won is Kleos for that seat, and another rises soon after.",
	"controls": [
		["1 / 2 / 3", "Order type: move / attack / overwatch"],
		["Left click a unit, or Tab", "Select it"],
		["Left click the board", "Give the selected unit that order"],
		["Right click", "Clear the selected unit's orders"],
		["Arrows", "Pan the board"],
		["Esc", "This help (the game keeps running)"],
	],
	"tips": [
		"Each unit gets 8 AP a turn: a cell of movement costs 1, an attack or overwatch costs 2.",
		"Standing by cover makes you harder to hit.",
		"Overwatch fires at the first enemy it sees moving, until your next turn.",
	],
}

const TEXT_W := 1060  # wide, so the longer seats' pages stay short enough for a 720 window
var faction := 1
var _panel: PanelContainer
var _center: CenterContainer

static func make(f: int) -> HelpOverlay:
	var h := HelpOverlay.new()
	h.faction = f
	return h

func _ready() -> void:
	layer = 60
	process_mode = Node.PROCESS_MODE_ALWAYS
	visible = false
	var data: Dictionary = {1: SPARTA, 2: THEBES, 3: ARGO, 4: GODS, 5: MERCHANTS, 6: SPECTATOR, 8: ATHENS}.get(faction, SPARTA)

	var dim := ColorRect.new()
	dim.color = Color(0.03, 0.02, 0.06, 0.78)
	dim.set_anchors_preset(Control.PRESET_FULL_RECT)
	add_child(dim)

	var center := CenterContainer.new()  # sized by _fit, not anchored: it is scaled down to fit small windows
	_center = center
	add_child(center)

	_panel = PanelContainer.new()
	var sb := UiKit.panel_style(0.96)
	sb.set_content_margin_all(16)
	_panel.add_theme_stylebox_override("panel", sb)
	center.add_child(_panel)

	var col := VBoxContainer.new()
	col.custom_minimum_size = Vector2(TEXT_W, 0)
	col.add_theme_constant_override("separation", 5)
	_panel.add_child(col)

	col.add_child(_label(data.title, 30, UiKit.accent_text()))
	var goal := _label(data.goal, 16, Color(0.92, 0.92, 0.95))
	goal.autowrap_mode = TextServer.AUTOWRAP_WORD_SMART
	goal.custom_minimum_size = Vector2(TEXT_W, 0)
	col.add_child(goal)

	col.add_child(_label("Controls", 20, UiKit.accent_text()))
	var grid := GridContainer.new()
	grid.columns = 2
	grid.add_theme_constant_override("h_separation", 24)
	grid.add_theme_constant_override("v_separation", 2)
	col.add_child(grid)
	for row in data.controls + [["F8 / F9 / F10", "Sound off and on / quieter / louder"]]:
		grid.add_child(_label(row[0], 14, Color(1, 0.9, 0.55)))
		var what := _label(row[1], 14, Color(0.88, 0.88, 0.92))
		what.autowrap_mode = TextServer.AUTOWRAP_WORD_SMART
		what.custom_minimum_size = Vector2(TEXT_W - 260, 0)
		grid.add_child(what)

	col.add_child(_label("Tips", 20, UiKit.accent_text()))
	for t in data.tips:
		var l := _label("- " + t, 14, Color(0.85, 0.88, 0.92))
		l.autowrap_mode = TextServer.AUTOWRAP_WORD_SMART
		l.custom_minimum_size = Vector2(TEXT_W, 0)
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
	var settings := Button.new()
	settings.text = "Settings"
	settings.custom_minimum_size = Vector2(200, 44)
	settings.pressed.connect(func() -> void: SettingsPanel.open(get_tree()))
	btns.add_child(settings)
	var quit := Button.new()
	quit.text = "Quit to menu"
	quit.custom_minimum_size = Vector2(200, 44)
	quit.pressed.connect(_quit)
	btns.add_child(quit)
	_panel.minimum_size_changed.connect(_fit)
	get_viewport().size_changed.connect(_fit)
	_fit()

## The whole page on screen, Resume button included: full size where it fits, scaled down where it does not.
func _fit() -> void:
	var win := get_viewport().get_visible_rect().size
	var need := _panel.get_combined_minimum_size() + Vector2(16, 16)
	var f := minf(1.0, minf(win.x / need.x, win.y / need.y))
	_center.scale = Vector2(f, f)
	_center.position = Vector2.ZERO
	_center.size = win / f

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
