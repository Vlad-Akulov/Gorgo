class_name HelpOverlay
extends CanvasLayer
# Escape help screen shared by every view (Spartan, Thebes, the merchants' seat). One table per seat above. It never pauses anything: the server keeps running behind it.
# Usage: var h := HelpOverlay.make(Net.FACTION_SPARTA); add_child(h); h.toggle()

signal opened
signal closed

const SPARTA := {
	"title": "SPARTA: the Hero",
	"goal": "Be first to the Kleos goal, or have the most when the clock runs out. Kleos come from planted Standards, shard vaults in the Labyrinth, razed buildings, stripped mines and dead soldiers.",
	"controls": [
		["W A S D / Space", "Move / jump"],
		["Mouse", "Look (if it won't lock, hold it off centre; arrows also turn)"],
		["Left click", "Use your weapon; thrown ones arc, so aim a little high"],
		["Right click / Shift", "Bash (in mid-air it dashes you forward); hold to block, raise just in time to send shots back"],
		["Tab", "Next weapon you own"],
		["R (hold)", "Apollo's golden arrow: to your waiting Standard or where a pact or event sends you, else a trade post"],
		["E", "Plant the Standard you carry. Order one at the shop, fetch it at the dock; three up and only you score"],
		["F", "Go in or out of the Labyrinth at a gate"],
		["T", "Trade: at the Exchange sell, buy upgrades (or the number on the tile) and weapons with the mouse; posts, the dock and Traders buy goods"],
		["1-4 while fallen", "Stand up: home, port, Exchange, map edge"],
		["` (left of 1)", "Relations: friend, neutral or enemy toward each faction"],
		["Enter / \\", "Take or pass a pact (hold Alt to read pact and event icons)"],
		["Esc", "This help (the game keeps running)"],
	],
	"tips": [
		"Towers guard their town: your throws harm it, or them, only from within 30 m of a tower that can see you.",
		"The Palladium (the relic): it cannot be taken in the first 5 minutes. While you carry it you slowly heal out of a fight. Keep it, or give it to a city at the Exchange; each gets its own boon.",
		"Cities want your pelts and adamantium. While one is after yours it may turn friend: its fighters let you by and it pays half again. What you sell arms it.",
		"Labyrinth Kleos is paid at your camp: every way out climbs to the one wreath (lit for all to see), and death on the road loses it. Sidestep the charge.",
		"Corinth running away with it? Stand on their port for 10 s: their ships stop paying, and 50 Kleos ahead of you they lose Kleos to you.",
		"Brutes are soft at the back. Nothing you throw gets past a Shieldwall or its aura: go in and bash it. Pikemen have no shield.",
		"Put out a watch-fire by standing alone in its ring: it leaves you a burning brand. With all three lit, only Thebes score.",
		"The Hydra: cut off all five heads, and bash each stump up close so it stays off.",
	],
}

const ATHENS := {
	"title": "ATHENS: the City League",
	"goal": "Be first to the Kleos goal, or have the most when the clock runs out. Sell Grain and Arms: 4 Grain are 5 Kleos, an Arm sold to Thebes 4. Workshops turn 2 Grain into an Arm, and each Pikeman takes one.",
	"controls": [
		["Left click / drag", "Select a unit, or drag a box; double-click: all of that kind"],
		["Right click", "Move, attack or set to work. On a Trader: fighters escort it"],
		["Building, right click", "Rally point: its new units gather there (on the building: clear)"],
		["A, then click", "Attack-move (S: stop)"],
		["E / D, then click", "Soldiers hold where they stand / defend the clicked spot"],
		["Click a Worker", "Build menu (B Agora, V Farm, N Workshop, K Tannery, M Craftsman, L Library, W House)"],
		["1 / 2 / 3", "Raise Worker / Trader / Slinger at an Agora"],
		["4 / 5", "Workshop: Pikeman (1 Arm) / Champion (1 adamantium)"],
		["6", "Agora: Priest, whose slowing field nothing dodges"],
		["Z X C", "At your Library (L): Megarian Decree, Public Porters, Arms Convoy"],
		["Z / X", "With a Workshop picked: sell Thebes Arms at the fair price / dear"],
		["Y", "Your Grain: feed the forge first, or ship it all"],
		["P", "Delphi offering: 25 silver and 3 timber for 10 Kleos"],
		["Trader: right click", "Sets its route; Shift + right click the other end"],
		["Shift + place / click", "Queue a builder's next job"],
		[".", "Next idle Worker or Trader"],
		["Space", "Look where you are under attack"],
		["Delete twice", "Remove the selected units (no refund)"],
		["Click a building, port, guard", "Its trade choices in a panel (same as the keys)"],
		["` (left of 1)", "Relations: friend, neutral or enemy toward each faction"],
		["Enter / \\", "Take or pass an offered pact: a task for a lasting boon"],
		["O", "Sign the pact between the two cities (both must)"],
		["I", "Hire a mercenary (12 silver); Shift+I a cutthroat (7); two at most"],
		["Click Corinth's blade", "With a unit of yours beside them: pay them over"],
		["Arrows / Ctrl+WASD / edge", "Pan the camera (wheel zooms)"],
		["Click minimap", "Jump there; right click sends the selected units"],
		["Esc", "Clear the selection; again for this help"],
	],
	"tips": [
		"The Palladium (the relic): send a soldier to carry it home and no Athenian building or cart can be harmed. Guard it.",
		"Corinth running away with it? Keep 4+ fighters on their port: their ships stop paying, and 50 Kleos ahead of you they lose Kleos to you.",
		"Trader on a trade post, then Shift + right click another post or the Exchange: the road pays free silver.",
		"The hero hunts Traders and Farms first: keep Pikemen by them. With all three watch-fires lit, only Thebes score: put one out.",
		"Adamantium: Workers at your Craftsman refine raw ore (a Theban or Corinthian brings it), a bar for each of you.",
	],
}

const THEBES := {
	"title": "THEBES: the Sown Men",
	"goal": "Be first to the Kleos goal, or have the most at time. Early on: watch-fires (4+ fighters), pacts with Athens (O), the Delphi offering (P) and killing the hero. With all three fires lit, nobody else earns Kleos.",
	"controls": [
		["Left click / drag", "Select a unit, or drag a box; double-click: all of that kind"],
		["Right click", "Move, attack or set to work. On a Trader: fighters escort it"],
		["Building, right click", "Rally point: its new units gather there (on the building: clear)"],
		["A, then click", "Attack-move (S: stop)"],
		["E / D, then click", "Soldiers hold where they stand / defend the clicked spot"],
		["Click a Worker", "Build menu (B field, V Sawmill, N Barracks, M Pit, K Tannery, U Tower, Y Cracked forge, L Library, W House)"],
		["1 / 4 / 7", "Sow Runner / Worker / Trader at a tooth field"],
		["2 / 5", "Shieldwall / Slinger at a Barracks"],
		["3 / 6 / 8", "Brute / Drummer / Ballista at a Pit (Brute and Ballista need adamantium)"],
		["F", "Select all your units"],
		["H / G", "Send units to buy Arms at Athens / to the Exchange"],
		["Z X C T R", "At your Library (L): a doctrine for 2 Arms, the Scouts say which"],
		["J", "Grain your Traders buy: sell it, or feed the army"],
		["P", "Delphi offering: 25 silver and 4 Arms for 10 Kleos"],
		["Trader: right click", "Sets its route; Shift + right click the other end"],
		["Shift + place / click", "Queue a builder's next job"],
		[".", "Next idle Worker or Trader"],
		["Space", "Look where you are under attack"],
		["Delete twice", "Remove the selected units (no refund)"],
		["Click a building, port, guard", "Its trade choices in a panel (same as the keys)"],
		["` (left of 1)", "Relations: friend, neutral or enemy toward each faction"],
		["Enter / \\", "Take or pass an offered pact: a task for a lasting boon"],
		["O", "Sign the pact between the two cities (both must)"],
		["I", "Hire a mercenary (12 silver); Shift+I a cutthroat (7); two at most"],
		["Click Corinth's blade", "With a unit of yours beside them: pay them over"],
		["Arrows / Ctrl+WASD / edge", "Pan the camera (wheel zooms)"],
		["Click minimap", "Jump there; right click sends the selected units"],
		["Esc", "Clear the selection; again for this help"],
	],
	"tips": [
		"The Palladium (the relic): send a soldier to carry it home and every soldier you raise comes as two. Guard it.",
		"Corinth running away with it? Keep 4+ fighters on their port: their ships stop paying, and 50 Kleos ahead of you they lose Kleos to you.",
		"Corner the hero near a mine or a Standard; without Drummers, chasing him loses to his speed.",
		"Out of Arms? Keep one unit standing at Athens' Workshop: it buys one when there is stock and silver.",
		"Adamantium (Brutes, Ballistas, Towers): a Trader takes a mine's raw ore to Athens' Craftsman, or to your cracked forge. There, Q asks Corinth for the sacred fire and Workers smelt.",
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
		["V", "See through the Spartan's eyes; V again for the free camera"],
		["Esc", "This help"],
	],
	"tips": [
		"When a match ends a new one starts by itself.",
	],
}

const MERCHANTS := {
	"title": "CORINTH",
	"goal": "You run the Exchange: every sale pays you a cut and ships earn a profit. Every 6 Silver of profit is a Kleos. Be first to the goal, or have the most when the clock runs out.",
	"controls": [
		["1 - 5 / Shift", "Raise / lower that price by 10% (5: harbour fee)"],
		["S", "Ship: 80 out, 110 back, +10 per good aboard, +2 per good reaching port meanwhile"],
		["Shift + S", "Standing order: ships sail by themselves (again to stop)"],
		["S with units selected", "Stop them instead"],
		["Z / X", "Ship Arms to Thebes / timber to Athens: 100 Silver, 8 Kleos"],
		["C", "Raise a chariot (up to 3), then send it: right click a Farm, post or Sawmill, and it runs that route"],
		[".", "Select the next idle chariot"],
		["Right click a chariot", "With blades selected: they ride with it and keep up"],
		["G / H", "Hire a mercenary / a cutthroat, as many as you can pay for; they cut the hero's loot"],
		["V", "Festival: city loads sell double at the port, and earn you Kleos"],
		["O", "Order raw adamantium (4 Silver), then right click Athens' Craftsman with a chariot"],
		["L", "Order the sacred fire (4 Silver), then right click Thebes' forge with a chariot (?: Thebes ask)"],
		["N / M", "Sell a bar of adamantium to Thebes / Athens (10 Silver)"],
		["Click a loan (the two sheets)", "Lend a city 10 Silver; 13 come back, +3 Kleos (after 2 minutes)"],
		["B", "Boycott a good: costs you sales, starves a side"],
		["Click a hired blade", "Select it; right click moves, A attack-moves, E holds, D defends a spot"],
		["Click port, Exchange, chariot", "Its choices in a small panel"],
		["Space", "Look where you are under attack"],
		["` (left of 1)", "Relations: friend, neutral or enemy toward each faction"],
		["Enter / \\", "Take or pass an offered pact: a task for a lasting boon"],
		["Arrows / Ctrl+WASD / edge", "Pan the camera (wheel zooms)"],
		["Click minimap", "Jump the camera"],
		["Esc", "This help"],
	],
	"tips": [
		"The Palladium (the relic): send a guard to carry it to the Exchange and your trading gains double. Guard it.",
		"Rivals on your port stop your ships, harbour fee and chariot sales there. Put as many blades on it as they have fighters (the hero counts as 4).",
		"Under 80 Silver with no ship at sea, one still sails, on credit.",
		"A ship takes up to 8 warehouse goods, 10 Silver each. No ship profits more than 90. Thebes buy the same goods at your price (4).",
		"Guards attack your enemies on sight and can put out watch-fires. Enemy cities get no hired guards or imports.",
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
		["Q", "Pick whom the next star is won for"],
		["Esc", "This help (the game keeps running)"],
	],
	"tips": [
		"Each unit gets 8 AP a turn: a cell of movement costs 1, an attack or overwatch costs 2.",
		"Standing by cover makes you harder to hit.",
		"Overwatch fires at the first enemy it sees moving, until your next turn.",
	],
}

const TradeInfo := preload("res://scripts/trade_info.gd")

const TEXT_W := 1220  # wide, with long tables in two columns, so every seat's page is full size in a 720 window
const KEY_W := 175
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
	add_to_group(UiKit.COVER)
	var data: Dictionary = {1: SPARTA, 2: THEBES, 3: ARGO, 5: MERCHANTS, 6: SPECTATOR, 8: ATHENS}.get(faction, SPARTA)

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

	var tabs := HBoxContainer.new()
	tabs.add_theme_constant_override("separation", 8)
	col.add_child(tabs)
	var page := VBoxContainer.new()  # how this seat plays
	page.add_theme_constant_override("separation", 5)
	col.add_child(page)
	var trading := _trading_page()
	col.add_child(trading)
	var group := ButtonGroup.new()
	for name: String in ["Controls", "Trading"]:
		var tab := Button.new()
		tab.text = name
		tab.toggle_mode = true
		tab.button_group = group
		tab.add_theme_color_override("font_pressed_color", UiKit.accent_text())
		tab.add_theme_color_override("font_color", UiKit.MUTED)
		tab.focus_mode = Control.FOCUS_NONE
		tab.button_pressed = name == "Controls"
		tab.custom_minimum_size = Vector2(160, 32)
		var on_trading := name == "Trading"
		tab.pressed.connect(func() -> void:
			page.visible = not on_trading
			trading.visible = on_trading)
		tabs.add_child(tab)

	var goal := _label(data.goal, 16, Color(0.92, 0.92, 0.95))
	goal.autowrap_mode = TextServer.AUTOWRAP_WORD_SMART
	goal.custom_minimum_size = Vector2(TEXT_W, 0)
	page.add_child(goal)

	page.add_child(_label("Controls", 20, UiKit.accent_text()))
	var rows: Array = data.controls + [["F8 / F9 / F10", "Sound off and on / quieter / louder"]]
	var across := 2 if rows.size() > 12 else 1
	var grid := GridContainer.new()
	grid.columns = 2 * across
	grid.add_theme_constant_override("h_separation", 12)
	grid.add_theme_constant_override("v_separation", 2)
	page.add_child(grid)
	var down := ceili(rows.size() / float(across))
	for i in down:  # read down the first column, then the second
		for c in across:
			var row: Array = rows[c * down + i] if c * down + i < rows.size() else ["", ""]
			var key := _label(row[0], 14, Color(1, 0.9, 0.55))
			key.custom_minimum_size = Vector2(KEY_W, 0)
			grid.add_child(key)
			var what := _label(row[1], 14, Color(0.88, 0.88, 0.92))
			what.autowrap_mode = TextServer.AUTOWRAP_WORD_SMART
			what.custom_minimum_size = Vector2((TEXT_W - across * (KEY_W + 24)) / across, 0)
			grid.add_child(what)

	page.add_child(_label("Tips", 20, UiKit.accent_text()))
	for t in data.tips:
		var l := _label("- " + t, 14, Color(0.85, 0.88, 0.92))
		l.autowrap_mode = TextServer.AUTOWRAP_WORD_SMART
		l.custom_minimum_size = Vector2(TEXT_W, 0)
		page.add_child(l)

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

## Every trade in the game: what goes where, who does it and what changes hands.
func _trading_page() -> VBoxContainer:
	var page := VBoxContainer.new()
	page.add_theme_constant_override("separation", 5)
	page.visible = false
	for part: Array in [[TradeInfo.ROUTES_TITLE, TradeInfo.ROUTES], [TradeInfo.OTHER_TITLE, TradeInfo.OTHER]]:
		page.add_child(_label(part[0], 18, UiKit.accent_text()))
		var grid := GridContainer.new()
		grid.columns = 3
		grid.add_theme_constant_override("h_separation", 12)
		grid.add_theme_constant_override("v_separation", 2)
		page.add_child(grid)
		for row: Array in part[1]:
			for i in 3:
				var cell := _label(row[i], 14, [Color(1, 0.9, 0.55), Color(0.75, 0.82, 0.92), Color(0.9, 0.9, 0.93)][i])
				cell.autowrap_mode = TextServer.AUTOWRAP_WORD_SMART
				cell.custom_minimum_size = Vector2([330, 140, TEXT_W - 494][i], 0)
				grid.add_child(cell)
	for t: String in TradeInfo.NOTES:
		var l := _label("- " + t, 14, Color(0.85, 0.88, 0.92))
		l.autowrap_mode = TextServer.AUTOWRAP_WORD_SMART
		l.custom_minimum_size = Vector2(TEXT_W, 0)
		page.add_child(l)
	return page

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
