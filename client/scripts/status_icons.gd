extends HFlowContainer
## One icon at the top left for every effect on this seat (a god's curse, an event, a shrine's blessing), in every view.
## Hover one to read it, or hold Alt to read them all (the Spartan's mouse is locked). docs/features/status-icons.md.

const IconButton := preload("res://scripts/ui/icon_button.gd")
const Circe := preload("res://scripts/circe.gd")
const Gorgon := preload("res://scripts/gorgon.gd")
const Holy := preload("res://scripts/holy.gd")
const Relic := preload("res://scripts/relic.gd")
const WORLD_EVENT := 12  # schema.h kObjWorldEvent; [id, 12, x, y, progress, kind, seconds left]
const FIRE := 30         # schema.h kObjFire: a tile alight
const FAVOUR_S := 60.0   # TradeConfig::favour_s
const ALL_GODS_S := 30.0  # TradeConfig::all_gods_s: the riddle's "every god at once"
const PALLADIUM := {  # relic.gd BOONS, said to the side that has it
	Relic.SPARTA: "While you carry it you heal 2 a second, once nothing has hurt you for 5 seconds. You drop it if you die.",
	Relic.THEBES: "Every soldier you raise comes as two, while there is room (not Brutes or Ballistas).",
	Relic.ATHENS: "None of your buildings or carts can be harmed.",
	Relic.CORINTH: "Everything you earn by trade is doubled.",
}
const BAD := Color(1.0, 0.6, 0.55)
const GOOD := Color(0.95, 0.85, 0.45)

var _buttons: Array[Button] = []
var _about := {}   # button -> what its pop-up says
static var favours := {}  # Favour -> the tick (ms) it runs out (the trading screen reads it too)
var _words: PanelContainer
var _words_text: Label


## A god spares a side far behind (game/src/relations.cpp): its curses on the whole map pass that side by.
static func spared(m: Dictionary, faction: int) -> bool:
	var key: String = {1: "sparta", 2: "thebes", 8: "athens", 5: "merchants"}.get(faction, "")
	if key == "":
		return false
	var mine := int(m.get(key, 0))
	var scores := [int(m.get("sparta", 0)), int(m.get("thebes", 0)), int(m.get("athens", 0)), int(m.get("merchants", 0))]
	var lead: int = scores.max()
	return lead - mine >= 40 and (mine <= int(scores.min()) or mine * 100 < lead * 50)  # GodConfig pity_*


## Every effect on the seat `faction` / `player` now: [{id, symbol, title, body, secs, good}].
static func statuses(w: Dictionary, faction: int, player: int) -> Array:
	var out: Array = []
	if w.is_empty() or not faction in [Net.FACTION_SPARTA, Net.FACTION_THEBES, Net.FACTION_ATHENS, Net.FACTION_MERCHANTS]:
		return out
	var sparta := faction == Net.FACTION_SPARTA
	var add := func(id: String, symbol: String, title: String, body: String, secs := 0.0, good := false) -> void:
		out.append({"id": id, "symbol": symbol, "title": title, "body": body, "secs": ceili(secs), "good": good})
	var events := {}  # kind -> seconds left
	var burning := false
	var hero: Array = []
	if sparta:
		for h in w.get("heroes", []):
			if int(h[9]) == player:
				hero = h
	for o in w.get("objectives", []):
		# The Palladium's boon (relic.gd): the Spartan's while he carries it, a city's once it is home.
		if int(o[1]) == Relic.KIND and int(o[6]) == faction and int(o[5]) == (Relic.HERO if sparta else Relic.HOME):
			add.call("palladium", "palladium", "The Palladium", PALLADIUM[faction], 0.0, true)
		if int(o[1]) == WORLD_EVENT:
			events[int(o[5])] = int(o[6])
		elif int(o[1]) == FIRE and not hero.is_empty() and absf(float(o[2]) - float(hero[1])) <= 4.0 and absf(float(o[3]) - float(hero[2])) <= 4.0:
			burning = true
	var stone := 0
	var sick := 0
	for u in w.get("units", []):
		if u.size() > 9 and int(u[8]) == player:
			stone += int((int(u[7]) & Gorgon.ORDER_STONE) != 0)
			sick += int(int(u[9]) != 0)

	var curses: Dictionary = w.get("curses", {})
	if not spared(w.get("match", {}), faction):
		if float(curses.get("lame", 0.0)) > 0.0:
			add.call("lame", "march", "Hephaestus' Lame Foot", ("You walk" if sparta else "Your people walk") + " at about half pace. It is the purple ring on everyone's feet.", float(curses.lame))
		if float(curses.get("harvest", 0.0)) > 0.0:
			add.call("harvest", "grain", "Demeter's Bad Harvest", ("What you earn is halved." if sparta else "Your income is halved."), float(curses.harvest))
		if int(curses.get("market", 0)) > 0:
			add.call("market", "drachma", "Hermes' Market Fever", "Everything at the Exchange costs more.", float(curses.market))
		if not sparta and int(curses.get("stillness", 0)) > 0:  # (nothing of the Spartan's is held by it)
			add.call("stillness", "queue", "The Stillness of Hypnos", "Nothing of yours is raised, grown, forged or sailed.", float(curses.stillness))

	if hero.size() > 12:
		if (int(hero[7]) & Gorgon.HERO_STONE) != 0:
			add.call("stone", "plates", "Turned to stone", "You cannot move or act until it wears off.")
		if (int(hero[7]) & Gorgon.HERO_FREEZING) != 0:
			add.call("cold", "storm", "Freezing", "You are losing health. Keep moving, or get to a building or a shrine.")
		if (int(hero[12]) & Gorgon.HERO_SICK) != 0:
			add.call("plague", "health", "Apollo's plague", "You are losing health. Another faction's building cures you, if they hold you a friend.")
		if burning:
			add.call("fire", "comet", "In the fire", "You are burning. Step off the flames.")
	if stone > 0:
		add.call("stone", "plates", "%d turned to stone" % stone, "They cannot act and take double damage.")
	if sick > 0:
		add.call("plague", "health", "%d with the plague" % sick, "They waste away. Walk them to the buildings of a faction that is your friend.")

	if Circe.active(w):
		add.call("pig", "hounds", "Circe's draught", ("You are a pig: run and jump, nothing else. Keep away from the monsters." if sparta else "Your people are pigs: they can only walk. Keep them away from the monsters."), events.get(Circe.KIND, 0))
	if events.has(16) and events[16] <= 64:
		add.call("gaze", "moon", "Athena's Gorgon", "When the eye above opens, whatever is moving turns to stone. It is half open first: stop then.", events[16])
	if events.has(6):
		add.call("rain", "rain", "Zeus' Downpour", ("Beasts and troops wade. You do not." if sparta else "Your troops walk slowly."), events[6], sparta)
	if events.has(5) and faction != Net.FACTION_ATHENS:
		add.call("sea", "storm", "Poseidon's Storm", "The port is shut: nothing sells there.", events[5])
	if events.has(10):
		add.call("blood", "moon", "Hecate's Blood Moon", "Beasts bite harder and pay a bigger bounty.", events[10])
	if events.has(18) and events[18] <= 45 and not sparta:
		add.call("revel", "swords", "Dionysus' Revel", "Your people stagger and hit whoever is beside them.", events[18])
	if events.has(20) and events[20] <= 60 and not sparta:
		add.call("cold", "storm", "Boreas' Winter", "Standing still away from a building or a shrine freezes you.", events[20])
	if events.has(23):
		add.call("sleep", "moon", "Hypnos' sleep", "No tower shoots.", events[23], true)
	if events.has(24):
		add.call("sandals", "rain", "Hermes' sandals", "Troops and beasts run faster.", events[24], not sparta)
	if events.has(25) and not sparta:
		add.call("forge", "temple", "Hephaestus' forge", "Units cost half the silver and wood.", events[25], true)
	if events.has(22) and events[22] <= 60:
		add.call("truce", "temple", "The Olympic truce", "Strike nobody first, or pay for the broken oath. " + ("What you sell at the port and the posts pays double." if sparta else "Sales pay double."), events[22])
	return out


static func favour_status(favour: int, faction: int, secs: float) -> Dictionary:
	var gift := Holy.gift(favour, faction == Net.FACTION_SPARTA)
	return {"id": "favour%d" % favour, "symbol": "offering", "title": "%s%s blessing" % [Holy.god(favour), "'" if Holy.god(favour).ends_with("s") else "'s"], "body": gift.substr(0, 1).to_upper() + gift.substr(1) + ".",
		"secs": ceili(secs), "good": true}


func _ready() -> void:
	mouse_filter = Control.MOUSE_FILTER_IGNORE
	offset_left = 14
	_words = PanelContainer.new()
	_words.visible = false
	_words.top_level = true
	_words.mouse_filter = Control.MOUSE_FILTER_IGNORE
	add_child(_words)
	_words_text = UiKit.label("", UiKit.FONT_SMALL, Color.WHITE)
	_words_text.autowrap_mode = TextServer.AUTOWRAP_WORD_SMART
	_words_text.custom_minimum_size = Vector2(340, 0)
	_words.add_child(_words_text)
	Net.event_received.connect(_on_event)
	Net.new_match.connect(func() -> void: favours.clear())


func _on_event(ev: Variant) -> void:
	if ev is Dictionary and str(ev.get("type", "")) == "blessing" and int(ev.get("b", -1)) == int(Net.me_player):
		favours[int(ev.get("value", 0))] = Time.get_ticks_msec() + int(FAVOUR_S * 1000.0)
	elif ev is Dictionary and str(ev.get("type", "")) == "riddle" and int(ev.get("value", -1)) == 2 and int(ev.get("b", -1)) == int(Net.me_player):
		for god in Holy.GIFTS_SPARTA.size():  # holy.gd ANSWERS 2: all of them, with no blessing news of their own
			favours[god] = maxi(int(favours.get(god, 0)), Time.get_ticks_msec() + int(ALL_GODS_S * 1000.0))


static func favoured(god: int) -> bool:
	return Time.get_ticks_msec() < int(favours.get(god, 0))


func _process(_dt: float) -> void:
	var now := Time.get_ticks_msec()
	var list := statuses(Net.world, int(Net.me_faction), int(Net.me_player))
	for f: int in favours.keys():
		if now >= int(favours[f]):
			favours.erase(f)
		else:
			list.append(favour_status(f, int(Net.me_faction), (int(favours[f]) - now) / 1000.0))
	while _buttons.size() < list.size():
		var b := IconButton.new()
		b.about = func() -> Dictionary: return _about.get(b, {})
		add_child(b)
		_buttons.append(b)
	var lines: Array[String] = []
	for i in _buttons.size():
		var b := _buttons[i]
		b.visible = i < list.size()
		if not b.visible:
			continue
		var s: Dictionary = list[i]
		b.set_symbol(s.symbol)
		b.set_badge("%d" % s.secs if s.secs > 0 else "")
		b.self_modulate = GOOD if s.good else BAD
		_about[b] = {"title": s.title, "body": s.body}
		lines.append("%s\n%s" % [s.title, s.body])
	# In one row with the seat's own tiles in the top left corner, or below the Spartan's notes there. The row wraps
	# short of the middle of the screen, where an event's icon hangs.
	var left := 14.0
	var top := 56.0
	for c: Control in get_tree().get_nodes_in_group("top_left"):
		if not c.is_visible_in_tree():
			continue
		if c is IconButton:
			left = maxf(left, c.get_global_rect().end.x + 4.0)
			top = c.get_global_rect().position.y
		else:
			top = maxf(top, c.get_global_rect().end.y + 6.0)
	position = Vector2(left, top)
	custom_minimum_size.x = maxf(IconButton.SIDE, get_viewport_rect().size.x * 0.5 - 44.0 - left)
	size.x = custom_minimum_size.x
	_words.visible = not lines.is_empty() and Input.is_key_pressed(KEY_ALT)
	if _words.visible:
		_words.add_theme_stylebox_override("panel", UiKit.panel_style(0.95))
		_words_text.text = "\n\n".join(lines)
		_words.reset_size()
		_words.global_position = Vector2(14, minf(top + size.y + 6.0, get_viewport_rect().size.y - _words.size.y - 8.0))  # many at once: over the icons, not off the screen
