extends CanvasLayer
## Shows the world events (server: world_events.h) to every seat: a banner under the top bar with the event, a
## line that says what happened and then what *your* seat can do about it, and the time left. Nothing floats over the
## middle of the view. The same text for every view, so it is an autoload.

const Holy := preload("res://scripts/holy.gd")
const Scenery := preload("res://scripts/scenery.gd")
const NAMES := {
	1: "ARES' WOLF PACK", 2: "SELENE'S MOONSTONE", 3: "FESTIVAL OF HESTIA", 5: "POSEIDON'S STORM",
	6: "ZEUS' DOWNPOUR", 8: "HERMES' FAIR", 10: "HECATE'S BLOOD MOON",
	12: "THE HECATOMB", 13: "POSEIDON'S TREMORS", 14: "POSEIDON'S WRATH", 15: "CIRCE'S DRAUGHT", 16: "ATHENA'S GORGON", 17: "HADES' RESTLESS DEAD", 18: "DIONYSUS' REVEL", 19: "PROMETHEUS' FIRE", 20: "BOREAS' WINTER",
	21: "APOLLO'S PLAGUE", 22: "ZEUS' OLYMPIC TRUCE",
}
const IconButton := preload("res://scripts/ui/icon_button.gd")
const SYMBOLS := {1: "hounds", 2: "moon", 3: "offering", 5: "storm", 6: "rain", 8: "exchange", 10: "moon", 12: "temple", 13: "quake", 14: "storm", 15: "hounds", 16: "moon", 17: "swords", 18: "grain", 19: "comet", 20: "storm", 21: "temple", 22: "offering"}
const COLORS := {
	1: Color(1.0, 0.45, 0.35), 2: Color(0.55, 0.9, 1.0), 3: Color(1.0, 0.85, 0.4), 5: Color(0.6, 0.7, 1.0),
	6: Color(0.55, 0.75, 0.95), 8: Color(1.0, 0.9, 0.55), 10: Color(1.0, 0.3, 0.3),
	12: Color(0.85, 0.75, 1.0), 13: Color(0.8, 0.65, 0.45), 14: Color(0.35, 0.65, 1.0),
	15: Color(1.0, 0.6, 0.75), 16: Color(0.75, 0.9, 0.35), 17: Color(0.82, 0.86, 0.8), 18: Color(0.85, 0.45, 0.9), 19: Color(1.0, 0.55, 0.15), 20: Color(0.75, 0.9, 1.0),
	21: Color(0.7, 0.85, 0.3), 22: Color(0.95, 0.95, 0.8),
}
const WHAT := {
	1: "Ares looses his wolves on the open country.",
	2: "A piece of Selene's moon, hard as adamant, has broken off and fallen. Whoever claims it takes a bar of adamantium.",
	3: "Hestia's feast: her hearth burns at every shrine, and they pay double.",
	5: "Poseidon's storm has shut the port: nothing sells there.",
	6: "Zeus sends rain: troops and beasts wade, but not the Spartan.",
	8: "Hermes holds a fair at the port: every sale there pays double.",
	10: "Hecate reddens the moon: beasts bite harder and pay a double bounty.",
	12: "A hecatomb: a hundred oxen go up in smoke and Olympus grows strong on it. God powers cost half.",
	13: "Poseidon shakes the earth: watch for the marked ground and get out of it.",
	14: "Poseidon splits the land: when the time runs out the marked ground becomes river, for the rest of the match. Cross at the fords.",
	15: "Circe has poisoned the wells: ten seconds after this began, everyone becomes a pig for twenty seconds and monsters close in to feed. Pigs cannot fight or work, only run.",
	16: "Athena's curse, the Gorgon, is waking. When the eye above opens, whatever is moving turns to stone.",
	17: "Hades lets the dead back to where they fell. Shadows stir at the places; in twelve seconds their shades rise and hunt the living for a minute.",
	18: "Dionysus pours for everyone: in ten seconds all are drunk for forty-five, staggering and swinging at whoever stands beside them, friend or foe.",
	19: "Fire has been stolen: in ten seconds the woods catch. It spreads, sparks fly near your people, and what burns is bare for the rest of the match.",
	20: "The north wind is coming: in twelve seconds, whoever is away from a building or a shrine freezes, for a minute.",
	21: "Apollo's arrows carry sickness: in ten seconds one in three of every side, and the Spartan, begin to waste away. Only another faction cures them, at a building of theirs (or Corinth's counter, or the Spartan's camp), and only while that faction holds you a friend (` sets it). The host earns Kleos.",
	22: "Zeus calls the Games: in ten seconds every weapon hangs for a minute and sales at the port and the posts pay double. Nothing attacks on its own. Whoever strikes anyway pays Kleos to the struck and loses the protection; those who keep the oath are rewarded at the end.",
}
## What happened, where the line above speaks of an army or of others: said to the lone Spartan.
const WHAT_SPARTA := {
	6: "Zeus sends rain: troops and beasts wade, but you do not.",
	19: "Fire has been stolen: in ten seconds the woods catch. It spreads, sparks fly near you, and what burns is bare for the rest of the match.",
	21: "Apollo's arrows carry sickness: in ten seconds you, and one in three of every army, begin to waste away. Only another faction cures you, at a building of theirs or Corinth's counter, and only while they hold you a friend (` sets it). The host earns Kleos.",
}
## What each kind of seat can do about it: [Spartan seats, Thebes, anyone else (Merchants, spectators), Athens].
const TIPS := {
	1: ["Hunt them for the bounty before they reach the roads.", "Keep Traders and workers away from the pack.", "Wolves threaten chariots and Traders; the Gods can rouse them further.", "Hold your Traders close; Pikemen can guard the road."],
	2: ["Be first to the crater: a bar of adamantium, Drachma and Kleos.", "Hold the crater with three units, no hero and no Athenians: a bar and silver.", "Sell to whoever wins it.", "Hold the crater with three units, no hero and no Thebans: a bar and silver."],
	3: ["Take shrines now: double Drachma and Kleos.", "The Spartan will race the shrines: set a trap.", "Watch who takes them: they will have money to spend.", "The hero will be busy at the shrines: a safe time to move Grain."],
	5: ["Keep your goods; the dock is shut until it passes.", "Traders wait at the port; hold them back or guard them.", "Ships and chariots cannot sell at the port.", "Feed the Workshop instead: Arms still sell to Thebes."],
	6: ["They are slow and you are not: raid now.", "Your troops wade: pull back or bunch up.", "Everyone wades: expect slow roads.", "Your Traders wade: guard them from the Spartan."],
	8: ["Sell at the port, or ambush the road to it.", "Run your Traders to the port, under guard.", "The port road is crowded: a fine place to strike.", "Run your Traders to the port, under guard."],
	10: ["Hunt beasts for double bounty, and watch your health.", "Keep workers and Traders away from beasts.", "Guard your chariots from the beasts.", "Keep your Traders away from beasts."],
	12: ["The Gods can do twice as much: keep moving.", "Spread your units: powers come cheap.", "The gods strike more often now: stay spread out.", "Spread your people: powers come cheap."],
	13: ["Get out of any marked circle.", "Move workers and troops out of marked ground.", "Keep your guards out of marked ground.", "Move workers and Traders out of marked ground."],
	14: ["Pick your side of the river now. A ford is the only way over, and every soldier must use one too.", "Get your army to the side you want it on. Fords are where your Traders can be ambushed.", "Your chariots must go round by the fords: guard them there.", "Get your people to the side you want them on. Guard the fords."],
	15: ["As a pig you can only run and jump. Keep moving until it wears off.", "Keep your pigs moving away from the monsters. Standing still gets them eaten.", "Run your chariots' pigs from the monsters.", "Keep your pigs moving away from the monsters. Standing still gets them eaten."],
	16: ["Stand still while the eye is open. Looking around is safe.", "When the eye stirs, select your people and press S: they hold, then carry on with their orders.", "When the eye stirs, select your guards and press S.", "When the eye stirs, select your people and press S: they hold, then carry on with their orders."],
	17: ["They are slow and you are not. A javelin or two puts one down.", "Pull your Workers and Traders back to your fighters before the shades rise.", "Your chariots outrun the shades: keep them moving.", "Pull your villagers and Traders back to your fighters before the shades rise."],
	18: ["Your feet wander. Their soldiers are beating each other: a good time to pick off the hurt.", "Spread your people out: only those standing apart are safe.", "Spread your guards out: only those standing apart are safe.", "Spread your people out: only those standing apart are safe."],
	19: ["Watch where you step. The woods you hid in will be gone.", "Move your people off any burning ground, and off the woods.", "Keep your chariots out of the woods.", "Move your people off any burning ground, and off the woods."],
	20: ["Stay by a shrine or a building until it passes.", "Bring your people home, or to a shrine, before it strikes.", "Bring chariots and guards to the counter: a chariot left running its route can freeze.", "Bring your people home, or to a shrine, before it strikes."],
	21: ["If you sicken, find a faction that holds you a friend and stand by their building.", "Make a friend (`), then walk your sick (tinted green) to their building. Theirs may come to yours.", "Make a friend (`) of a city, then send sick chariots (tinted green) to its building; or host theirs at your counter.", "Make a friend (`), then walk your sick (tinted green) to their building. Theirs may come to yours."],
	22: ["Sell while it pays double. A javelin now costs you Kleos, and frees every hand against you.", "Run every Trader you have. An attack order breaks the oath: worth it only for something big.", "Run your chariots: everything pays double. An attack order breaks the oath.", "Run every Trader you have. An attack order breaks the oath: worth it only for something big."],
}

const TRUCE_KEPT_KLEOS := 15  # WorldEventConfig::truce_kept_kleos
var _broke_truce := false
var active := 0  # the kind of the event now running, 0 = none
const SIDES := {1: "Sparta", 2: "Thebes", 5: "Corinth", 8: "Athens"}
const BEGUN := {18: "The revel has begun: keep clear of one another", 19: "The woods are burning: keep off the flames", 20: "The cold has come: stay by a building or a shrine", 21: "The sickness is here: seek a friend's hearth", 22: "The truce holds: weapons hang, and trade pays double"}
var _ambience: CanvasLayer  # its weather and light (event_ambience.gd)
var _banner: VBoxContainer
var _fires: Label  # the standing line while all the watch-fires burn
var _sites_said := {}
const Sites := preload("res://scripts/sites.gd")
const Relic := preload("res://scripts/relic.gd")
var _relic := []  # [state, faction, being taken] as last seen, to say when it changes
var fires_lit := false
var banners_up := false  # all three Standards planted: only the Spartan earns
var _claimed := {}  # planted Standards already spoken of
var _told_standard := false  # a city has been told how to take one
var _banner_state := -1  # where the Spartan's next Standard is, to say so when it changes
var _icon: Button    # the event's symbol; its pop-up says what it is and what your seat can do about it
var _about := {}     # what that pop-up says
var warning_up := false  # a god power's warning is on screen (god_fx.gd): only urgent news shows beside it
var warning_top := 130.0  # where that warning stands, clear of what is above it
var _cue: Label        # news: what another seat just did to you. Never more than one line; the next ones wait their turn
var _cue_t := 0.0
var _cue_rank := 0      # URGENT news is shown at once and nothing talks over it
var _cue_queue: Array = []  # [text, colour, rank]
var _said := {}         # text -> msec it was last taken up
var _sale_told := {}    # sale key -> msec its line was last started
var _sale_held := {}    # sale key -> what came in while it kept quiet
var _trade: Label       # one line under it for your own sales and purchases, which add up instead of piling up
var _trade_t := 0.0
var _trade_key := ""
var _trade_sum := 0
var _hydra_seen := 1  # 0 = it has been looked for and is not about; 1 = seen, or not looked yet
var _hydra_tick := 0
var _works := {}       # pact row id -> [state, ours, name]: every seat's tasks, as last seen
var _works_tick := -1
var _took_ms := -100000  # when "you took goods" was last said
var _stretch := {}       # what has been said about the end coming: "clock", and each side close to the goal

const CUE_SECS := 3.5
const CUE_MIN_SECS := 1.5  # news is read for at least this long before the next replaces it
const REPEAT_SECS := 30.0   # the same news is not told twice in this long (urgent news is)
const SALE_EVERY_SECS := 25.0
const URGENT := 2
const LAST_SECS := 120          # the clock warning
const CLOSE_PCT := 80           # a side this far to the goal is announced, once
const RACE := [["Sparta", "sparta", 1], ["Thebes", "thebes", 2], ["Athens", "athens", 8], ["Corinth", "merchants", 5]]
const DOCTRINE_NAMES := ["", "Phalanx", "Sappers", "Hounds", "First Fruits", "Smugglers"]
const STRATAGEM_NAMES := {6: "Megarian Decree", 7: "Public Porters", 8: "Arms Convoy"}  # Athens' (athens.h)


func _ready() -> void:
	layer = 18
	process_mode = Node.PROCESS_MODE_ALWAYS
	_ambience = preload("res://scripts/event_ambience.gd").new()
	add_child(_ambience)
	add_child(preload("res://scripts/gorgon.gd").new())
	add_child(preload("res://scripts/status_icons.gd").new())
	_banner = VBoxContainer.new()
	_banner.set_anchors_preset(Control.PRESET_CENTER_TOP)
	_banner.grow_horizontal = Control.GROW_DIRECTION_BOTH
	_banner.offset_top = 52
	_banner.mouse_filter = Control.MOUSE_FILTER_IGNORE
	_banner.visible = false
	add_child(_banner)
	_icon = IconButton.new("", func() -> Dictionary: return _about)
	_icon.size_flags_horizontal = Control.SIZE_SHRINK_CENTER
	_banner.add_child(_icon)
	_cue = _line(20, 136)
	_trade = _line(18, 166)
	_fires = _line(16, 48)
	_fires.add_theme_color_override("font_color", Color(1.0, 0.6, 0.25))
	Net.event_received.connect(_on_event)
	Net.world_updated.connect(_refresh)
	Net.world_updated.connect(_watch_the_end)
	Net.new_match.connect(_forget_match)


## This node outlives the match and the seat: nothing seen in one is news, or still on screen, in the next.
func _forget_match() -> void:
	active = 0
	warning_up = false  # (the view that would have taken its warning down may be gone)
	fires_lit = false
	banners_up = false
	_claimed.clear()
	_told_standard = false
	_banner_state = -1
	_relic = []
	_sites_said.clear()
	_stretch.clear()
	_works.clear()
	_works_tick = -1
	_hydra_seen = 1
	_hydra_tick = 0
	_took_ms = -100000
	_banner.visible = false
	_fires.visible = false
	clear_cues()


## The build towards a finish: who is close to winning, and when the clock is nearly out. Each is said once a match.
func _watch_the_end(_w: Variant = null) -> void:
	if Net.get_meta("argo", false):
		return
	for line: String in stretch_lines(Net.world.get("match", {}), int(Net.me_faction), _stretch):
		_say(line, Color(1.0, 0.85, 0.45), URGENT)


## The lines due now for this `match` block; `said` remembers them and is cleared outside a running match.
static func stretch_lines(m: Dictionary, me: int, said: Dictionary) -> Array:
	var out: Array = []
	var goal := int(m.get("goal", 0))
	if int(m.get("phase", 0)) != 1 or goal <= 0:
		said.clear()
		return out
	var lead: Array = RACE[0]
	for s in RACE:
		var score := int(m.get(s[1], 0))
		if score > int(m.get(lead[1], 0)):
			lead = s
		if score * 100 >= goal * CLOSE_PCT and score < goal and not said.has(s[1]):
			said[s[1]] = true
			var mine := me == int(s[2])
			var verb := "are" if mine or int(s[2]) in [2, 5] else "is"
			out.append("%s %s %d Kleos from winning" % ["You" if mine else str(s[0]), verb, goal - score])
	var left := int(m.get("left", 0))
	if left > 0 and left <= LAST_SECS and not said.has("clock"):
		said["clock"] = true
		var top := int(m.get(lead[1], 0))
		var who := "you lead" if me == int(lead[2]) else "%s %s" % [lead[0], "lead" if int(lead[2]) in [2, 5] else "leads"]
		out.append("%s left: %s with %d of %d Kleos" % ["Two minutes" if left > 60 else "%d seconds" % left, who, top, goal])
	return out


func _line(size: int, top: int) -> Label:
	var l := UiKit.label("", size, Color.WHITE)
	UiKit.outlined(l, 8)
	l.set_anchors_preset(Control.PRESET_CENTER_TOP)
	l.grow_horizontal = Control.GROW_DIRECTION_BOTH
	l.offset_top = top
	l.horizontal_alignment = HORIZONTAL_ALIGNMENT_CENTER
	l.visible = false
	add_child(l)
	return l


func _seat_group() -> int:
	var f := int(Net.me_faction)
	if f == Net.FACTION_SPARTA:
		return 0
	if f == Net.FACTION_THEBES:
		return 1
	if f == Net.FACTION_ATHENS:
		return 3
	return 2


func _on_event(ev: Variant) -> void:
	if not (ev is Dictionary):
		return
	var shift := 0.0
	for l: Label in [_cue, _trade]:
		l.offset_left = shift
		l.offset_right = shift
	_on_cue(ev)
	if str(ev.get("type", "")) != "world_event":
		return
	var kind := int(ev.get("a", 0))
	var value := int(ev.get("value", 0))
	if not NAMES.has(kind):
		return
	match value:  # (its end mostly needs no words: the panel goes)
		2:
			if kind == 14:
				_say("The rivers have broken out: cross at the fords", COLORS[kind], URGENT)
			elif kind == 22 and SIDES.has(int(Net.me_faction)):
				_say("The truce is over: weapons are free again" + ("" if _broke_truce else ". You kept it: +%d Kleos" % TRUCE_KEPT_KLEOS), COLORS[kind], URGENT)
		1:
			_broke_truce = false
			_ambience.opening(kind)
		4:  # the oath of the truce is broken (`b`: by whom)
			var breaker := int(ev.get("b", 0))
			_broke_truce = _broke_truce or breaker == int(Net.me_faction)
			_say("%s broke the truce" % ("You" if breaker == int(Net.me_faction) else str(SIDES.get(breaker, ""))), Color(1.0, 0.35, 0.3), URGENT)
			Sfx.play("oathbreak", null, -1.0)
		3 when kind == 15:
			_say("You are a pig. RUN", COLORS[kind], URGENT)
		3 when kind in BEGUN:  # its warning is over (nobody has taken anything)
			var begun: String = BEGUN[kind]
			if kind == 18 and _seat_group() == 0:  # he has nobody to keep apart
				begun = "The revel has begun: your feet wander, keep clear of soldiers"
			_say(begun, COLORS[kind], URGENT)
		3 when kind == 2:
			var side := int(ev.get("b", 0))
			var yours := side == int(Net.me_faction)
			_say("Selene's moonstone is yours" if yours else "Selene's moonstone is taken by %s" % str(SIDES.get(side, "")), COLORS[kind], 1 if yours else 0)


func _on_cue(ev: Dictionary) -> void:
	if Net.get_meta("argo", false):
		return  # these speak to the Spartan and the cities
	var t := str(ev.get("type", ""))
	var a := int(ev.get("a", 0))
	var value := int(ev.get("value", 0))
	var mine: bool = int(ev.get("b", -1)) == Net.me_player
	var f := int(Net.me_faction)
	var gold := Color(1.0, 0.85, 0.45)
	var red := Color(1.0, 0.45, 0.35)
	match t:
		"hit":
			if mine and value < 0:
				_say("The Palladium protects Athens", gold)
		"standard_lost":  # `b` whose it was, the value who took it
			var by := str(SIDES.get(value, "someone"))
			if mine:
				_say("Your Standard was taken by %s" % by, red, URGENT)
			elif f == value:
				_say("You took the Spartan's Standard: +10 Kleos", gold, URGENT)
			else:
				_say("%s took one of the Spartan's Standards" % by, UiKit.MUTED)
		"shop_looted":
			if f == Net.FACTION_MERCHANTS:
				_say("The Spartan robbed your till: the counter is shut for a while", red, URGENT)
		"doctrine_result":
			if mine and a == 6:
				_say("The Megarian Decree has lapsed: %d chariot%s turned away" % [value, "" if value == 1 else "s"], gold, URGENT)
			elif mine and a == 7:
				_say("The Public Porters are done: they carried %d Grain" % value, gold, URGENT)
			if mine and a >= 1 and a < DOCTRINE_NAMES.size():
				_say(doctrine_result(a, value), gold if (value > 0 or a == 5) else UiKit.MUTED, URGENT)
		"doctrine":
			if STRATAGEM_NAMES.has(a):
				_stratagem(a, value, mine, f, gold, red)
				return
			if a < 1 or a >= DOCTRINE_NAMES.size():
				return
			if value == 2:
				if f == Net.FACTION_SPARTA:
					_say("Your war cry breaks the Theban %s!" % DOCTRINE_NAMES[a], gold, URGENT)
				elif mine:
					_say("The hero's war cry breaks your %s!" % DOCTRINE_NAMES[a], red, URGENT)
				else:
					_say("The Spartan breaks the Theban %s" % DOCTRINE_NAMES[a], UiKit.MUTED)
				return
			if value != 1:
				if f != Net.FACTION_THEBES:  # Thebes hear what it achieved instead
					_say("The Theban %s has run out" % DOCTRINE_NAMES[a], UiKit.MUTED)
				return
			var text := "Thebes take up %s" % DOCTRINE_NAMES[a]
			var against_me := false
			match a:
				1:
					if f == Net.FACTION_SPARTA:
						text += ": your blows bite a third less"
						against_me = true
				2:
					if f == Net.FACTION_SPARTA:
						text += ": your Standards fall more than twice as fast"
						against_me = true
				3:
					if f == Net.FACTION_SPARTA:
						text += ": their troops run faster"
						against_me = true
				4:
					if f == Net.FACTION_GODS:
						text += ": your bad harvest is undone"
						against_me = true
				5:
					if f == Net.FACTION_MERCHANTS:
						text += ": they slip past your markup and embargo"
						against_me = true
			_say(text, red if against_me else gold)
		"grain_delivered":
			if mine:
				_sale("grain", "Your Trader brought %d Grain to the Workshop", value)
		"grain_sold":
			if mine:
				_sale("grain_sold", "A Theban chariot bought Grain: +%d silver", value)
		"kleos_goal":  # Thebes scored for growing: buildings and Brutes are news, the rest shows in the score
			if a >= 100 or a == 3 or a == 10:
				var what: String = {102: "a Tooth field", 103: "a Tower", 104: "a Sawmill", 105: "a Barracks", 106: "a Pit", 109: "a Tannery", 111: "a Forge", 112: "a Library", 3: "a Brute", 10: "a Ballista"}.get(a, "a building")
				var points := "%s%s" % [str(value / 2), ".5" if value % 2 == 1 else ""]
				if f == Net.FACTION_THEBES:
					_say("%s: +%s Kleos" % [what.substr(2), points], gold)
				else:
					_say("Thebes raise %s: +%s Kleos" % [what, points], UiKit.MUTED)
		"timber_sold":
			if mine:
				_sale("timber", "Athens bought your timber: +%d silver", value)
			elif f == Net.FACTION_ATHENS:
				_sale("timber_bought", "Theban timber bought for %d silver", value)
		"rations_in":
			if mine:
				_say("Grain is in: your people heal for %d s" % value, gold)
			elif f == Net.FACTION_ATHENS:
				_sale("rations", "Thebes are eating your Grain", 0)
		"guard_hired":
			if value < 0 and f == Net.FACTION_MERCHANTS:
				_say("A city paid one of your blades to change sides", gold)
			elif mine:
				_say("A hired blade is yours: right click a Trader to have them walk with it", gold)
			elif f == Net.FACTION_MERCHANTS:
				_say("A city hired one of your blades (+%d Silver)" % value, gold)
		"adamant":
			_adamant(a, value, mine, f, gold, red)
		"import_landed":
			var what := "%d Arms" % value if a == 1 else "%d timber" % value  # (timber is stacked at the Workshops)
			if mine:
				_say("A Corinthian ship brought you %s" % what, gold)
			elif f == Net.FACTION_MERCHANTS:
				_say("Your ship landed %s for %s: +8 Kleos" % [what, "Thebes" if a == 1 else "Athens"], gold)
		"blessing":
			if mine:
				_say("%s blesses you for a minute: %s" % [Holy.god(value), Holy.gift(value, f == Net.FACTION_SPARTA)], gold)
		"fire_spoils":
			if mine:
				var got: String = {Net.FACTION_SPARTA: "a burning brand: your javelins set alight for %d s", Net.FACTION_ATHENS: "Athens sing of it: +%d Kleos", Net.FACTION_MERCHANTS: "you sell the ash: +%d Silver"}.get(f, "")
				if got != "":
					_say("The watch-fire is out. " + got % value, gold)
		"riddle":
			var ours := mine or int(ev.get("b", -1)) == Net.me_player
			_say("The riddle stones answer %s with %s" % ["you" if ours else "a rival", Holy.answer(value)], gold if ours else red)
		"scenery":
			if mine:
				_say(Scenery.got(value, f), gold)
				if f == Net.FACTION_SPARTA and value & 15 == Scenery.TOWER:  # he has no map: say what the view shows
					get_tree().create_timer(0.7).timeout.connect(_tower_report.bind(Vector2(float(ev.get("x", 0)), float(ev.get("y", 0))), gold))
		"offering":
			if mine:
				_say("Delphi accepts your offering: +%d Kleos" % value, gold)
			elif f == Net.FACTION_THEBES or f == Net.FACTION_ATHENS:
				_say("%s made an offering at Delphi: +%d Kleos" % ["Athens" if f == Net.FACTION_THEBES else "Thebes", value], gold)
			else:
				_say("A city made an offering at Delphi: the silver on its tripod is yours if you get there", gold)
		"voyage":
			var whom: String = {Net.FACTION_SPARTA: "Sparta", Net.FACTION_THEBES: "Thebes", Net.FACTION_ATHENS: "Athens", Net.FACTION_MERCHANTS: "Corinth"}.get(int(ev.get("b", 0)), "nobody")
			var ours := f == int(ev.get("b", 0))
			match a:
				1:
					var where := _which_way(Vector2(float(ev.get("x", 0)), float(ev.get("y", 0))))
					if ours:
						_say("The Argo's star has risen %s, and they sail for you: its Kleos is yours if they hold it" % where, gold)
					else:
						_say("The Argo's star has risen %s. They sail for %s: stand on it to keep them off" % [where, whom], gold)
				2: _say("The Argo took the star: +%d Kleos to %s" % [value, "you" if ours else whom], gold if ours else red)
				3: _say("The Argo's star is lost%s" % (": nothing for you this time" if ours else ""), gold)
		"harbour_fee":
			if f == Net.FACTION_THEBES or f == Net.FACTION_ATHENS:
				_say("Corinth now keeps %d%% of what your Traders sell at the port" % value, gold)
		"loan":
			var corinth := f == Net.FACTION_MERCHANTS
			if a == 1 and mine:
				_say("Corinth offer you a loan of %d Silver: the coin by your orders, or ignore it" % value, gold)
			elif a == 2 and corinth:
				_say("Your loan is taken: %d Silver to come back" % value, gold)
			elif a == 3 and (mine or corinth):
				_say("Your debt to Corinth is paid" if mine else "A loan is paid back: +%d Kleos" % value, gold)
			elif a == 4 and f == Net.FACTION_SPARTA:
				_say("A city defaulted on Corinth: 3 Drachma for each of its people you kill, up to 5", gold)
			elif a == 4 and (mine or corinth):
				_say("You defaulted: Corinth take your Silver until %d is paid" % value if mine else "A city defaulted: their Silver is yours until %d is paid" % value, red if mine else gold, URGENT)
		"cart_seized":
			if f == Net.FACTION_THEBES:
				_say("Your fighters seized an Athenian cart's load", gold)
			elif f == Net.FACTION_ATHENS:
				_say("Thebes seized a cart's load on the road: escort your Traders", red, URGENT)
		"relation":
			_relation(a, int(ev.get("b", 0)), value, f)
		"festival":
			if f == Net.FACTION_MERCHANTS:
				_say("Your festival is on: every 2 loads the cities bring to the port are a Kleos" if a == 1 else "The festival is over: %d loads were brought" % value, gold)
			elif f == Net.FACTION_THEBES or f == Net.FACTION_ATHENS:
				_say("Corinth holds a festival: your Traders' loads sell for double at the port for %d s, and feed Corinth's Kleos" % value if a == 1 else "The festival is over", gold)
		"pact":
			if f == Net.FACTION_THEBES or f == Net.FACTION_ATHENS:
				var us := 2 if f == Net.FACTION_THEBES else 8
				var cost := "%s held it up and paid %s" % ["You" if (int(ev.get("b", 0)) == 4) == (us == 2) else ("Thebes" if int(ev.get("b", 0)) == 4 else "Athens"), "the other city"]
				match int(ev.get("b", 0)):
					1: _say("A pact is on offer between the cities: press O to sign", gold)
					2: _say("Both cities signed: the pact's clock is running", gold)
					3: _say("Pact met: +%d Kleos to Thebes and to Athens" % value, gold)
					4, 5: _say("Pact missed. %s" % cost, red)
					6: _say("The pact offer between the cities has lapsed", UiKit.MUTED)
		"arms_policy":
			if f == Net.FACTION_THEBES:
				_say(["Athens sells you Arms at the fair price again: %d silver" % value, "Athens raises the price of Arms to %d silver: your doctrines cost more" % value][clampi(a, 0, 1)], gold if a == 0 else red, URGENT)
			elif f == Net.FACTION_ATHENS:
				_say(["You sell Thebes Arms at the fair price", "You raise the price of Arms to Thebes"][clampi(a, 0, 1)], gold)
		"arms_bought":
			if mine:
				_sale("arms", "Bought Arms: %d silver", value)
			elif f == Net.FACTION_ATHENS and a != 0:  # a = 0: smuggled at the Exchange, Athens sees none of it
				_sale("arms_sold", "Thebes bought Arms: +%d silver", value)
		"port_sale":
			if mine:
				_sale("port", "Your %s sold at the port: +%%d silver" % ("chariot" if f == Net.FACTION_MERCHANTS else "Trader"), value)
		"goods_sold":  # the value says which: paid to the Spartan (`b`), 0 = he took it from a post, below 0 = a Trader (`b`'s) bought from the warehouse
			if value > 0:
				if mine:
					_sale("goods", "Goods sold: +%d Drachma", value)
				elif f == Net.FACTION_MERCHANTS and a == 0:
					_sale("to_warehouse", "The Spartan sold goods into your warehouse", 0)
			elif value == 0:
				if mine and Time.get_ticks_msec() - _took_ms > 20000:  # once per visit: a post fills again while you stand there
					_took_ms = Time.get_ticks_msec()
					_say("You took goods from the trade post: sell them at the Exchange or to a Theban Trader", gold)
			elif mine:
				_sale("bought", "Your %s bought goods at the Exchange for %%d silver" % ("chariot" if f == Net.FACTION_MERCHANTS else "Trader"), -value)
			elif f == Net.FACTION_MERCHANTS:
				_sale("warehouse", "A Theban Trader bought from your warehouse: +%d Silver", -value)
		"pelts_sold":  # `b` is the buying city's faction
			var city := "Athens" if int(ev.get("b", 0)) == Net.FACTION_ATHENS else "Thebes"
			var them := f == int(ev.get("b", 0))
			_say("The Spartan sold %d %s to %s" % [a, "pelt" if a == 1 else "pelts", "you: your Tannery can work them" if them else city + ", to arm its spearmen"] + ("  (+%d Drachma)" % value if f == Net.FACTION_SPARTA else ""), gold if them or f == Net.FACTION_SPARTA else red)
		"adamant_sold":
			var buyer := "Athens" if int(ev.get("b", 0)) == Net.FACTION_ATHENS else "Thebes"
			var ours := f == int(ev.get("b", 0))
			_say("The Spartan sold adamantium to %s" % ("you: raise your heaviest troops" if ours else buyer) + ("  (+%d Drachma)" % value if f == Net.FACTION_SPARTA else ""), gold if ours or f == Net.FACTION_SPARTA else red)
		"tanned":
			if mine and value == 0:
				_say("Tannery: a spare hide became a shield (+1 Arm)", gold)
			elif mine:
				_say("Tannery: your spearmen have %s" % ("thicker leather (less damage)" if value % 2 == 1 else "marching sandals (faster)"), gold)
			elif f == Net.FACTION_SPARTA and value > 0:
				_say("A Tannery has armed a city's spearmen", red)
		"raided":
			if mine:
				_say(raid_line(f, int(ev.get("dx", 0)), value), red, URGENT)


## A dead Trader's news: who did it and what went with it.
static func raid_line(seat: int, by: int, cargo: int) -> String:
	var who := "Your chariot" if seat == Net.FACTION_MERCHANTS else "Your Trader"
	var how: String = {Net.FACTION_SPARTA: "was cut down by the Spartan", Net.FACTION_THEBES: "was cut down by Thebes", Net.FACTION_ATHENS: "was cut down by Athens", Net.FACTION_MERCHANTS: "was cut down by Corinth"}.get(by, "was killed in the wild")
	return "%s %s: %s" % [who, how, "%d cargo lost" % cargo if cargo > 0 else "it carried nothing"]


## One line of news at a time. Urgent news shows at once. Ordinary news waits its turn (the latest two). News about
## other people (rank 0) shows only if the line is free, and is otherwise dropped.
## The steps of a raw ore's journey (gorgo::game::OreStep): each says who it is waiting on.
func _adamant(step: int, value: int, mine: bool, f: int, gold: Color, red: Color) -> void:
	var athens := f == Net.FACTION_ATHENS
	match step:
		1:
			if mine:
				_say("Your miners dug up raw adamantium: it goes to Athens' Craftsman, or to your cracked forge (Y) for Corinth's sacred fire", gold)
			elif athens:
				_say("Thebes dug up raw adamantium: it needs your Craftsman (M) and their Trader", gold)
		2:
			if athens:
				_say("Raw adamantium is at your Craftsman: put Workers on it", gold)
			elif mine:
				_say("Your ore is at the Craftsman: waiting on Athens' Workers", gold)
		3:
			if athens:
				_say("Ore refined: +1 adamantium for you, and one for %s" % ("Thebes" if value == Net.FACTION_THEBES else "Corinth"), gold)
			elif mine:
				_say("Athens refined your ore: +1 adamantium", gold)
		4:
			if mine and value < 0:
				_say("Your chariot died carrying your bar: it is lost", red)
			elif mine:
				_say("Your Trader died carrying raw adamantium: it is lost", red)
			elif athens:
				_say("A raw ore on its way to you was lost with its Trader", red)
		5:
			if mine:
				_say("A ship is bringing raw adamantium to the dock: about 30 s", gold)
		6:
			if mine:
				_say("Raw adamantium is at the dock: send a chariot to Athens' Craftsman", gold)
		7:
			if mine:
				_say("Sold a bar of adamantium to %s" % ("Thebes" if value == Net.FACTION_THEBES else "Athens"), gold)
			elif f == value:
				_say("Corinth sold you a bar of adamantium for 10 silver", gold)
		8:
			if mine:
				_say("A ship is bringing the sacred fire to the dock: about 30 s", gold)
		17:
			if f == Net.FACTION_MERCHANTS:
				_say("Thebes ask for the sacred fire: order it with L at your shop", gold)
		9:
			if mine:
				_say("The sacred fire is at the dock: right click Thebes' forge with a chariot (they must have built one)", gold)
		10:
			if mine:
				_say("Your chariot took the sacred fire: get it to Thebes' forge", gold)
			elif f == Net.FACTION_THEBES:
				_say("Corinth is bringing you the sacred fire: store raw ore in your forge", gold)
		11:
			if mine:
				_say("The sacred fire went out", red)
			elif f == Net.FACTION_THEBES:
				_say("The sacred fire went out: ore not yet smelted stays in your forge", red)
		12:
			if mine:
				_say("Your chariot died, and the sacred fire with it", red)
			elif f == Net.FACTION_THEBES:
				_say("The sacred fire was lost on the way", red)
		13:
			if mine and value == Net.FACTION_THEBES:
				_say("Smelted over the sacred fire: +1 adamantium", gold)
			elif mine:
				_say("Thebes smelted over your fire: your chariot brings the bars home when it goes out", gold)
		14:
			if mine:
				_say("Your bar is home: +1 adamantium", gold)
		16:
			if f == Net.FACTION_THEBES:
				_say("The sacred fire burns in your forge: put Workers on it", gold)
			else:
				_say("The fire is in Thebes' forge: your chariot waits for the bars", gold)
		15:
			if mine:
				_say("You took a bar of adamantium from a Corinthian chariot", gold)
			elif f == value:
				_say("Your bar was taken along with its chariot", red)

func _say(text: String, col: Color, rank := 1) -> void:
	if col == UiKit.MUTED and rank < URGENT:
		rank = 0
	var now := Time.get_ticks_msec()
	if rank < URGENT and now - int(_said.get(text, -1000000)) < int(REPEAT_SECS * 1000.0):
		return
	var age := CUE_SECS - _cue_t
	var busy := warning_up or (_cue_t > 0.0 and (_cue_rank == URGENT or age < CUE_MIN_SECS))
	if rank == 0 and (warning_up or _cue_t > 0.0):
		return
	_said[text] = now
	if rank < URGENT and busy:
		if _cue_queue.size() >= 2:
			_cue_queue.pop_front()  # old news: the latest two are worth waiting for
		_cue_queue.append([text, col, rank])
		return
	_cue.text = text
	_cue.add_theme_color_override("font_color", col)
	_cue.modulate.a = 1.0
	_cue.visible = true
	_cue_rank = rank
	_cue_t = CUE_SECS


## Why a key just pressed did nothing. Said on every press: the usual rule against repeats would leave the second unanswered.
func answer(text: String) -> void:
	_said.erase(text)
	_say(text, UiKit.MUTED.lerp(Color.WHITE, 0.6))


## A sale or purchase line. A second one of the same kind while the first shows adds to its number.
func _sale(key: String, fmt: String, amount: int) -> void:
	var now := Time.get_ticks_msec()
	if not (_trade_t > 0.0 and key == _trade_key):  # routine: each kind is told at most now and then, with the total
		if now - int(_sale_told.get(key, -1000000)) < int(SALE_EVERY_SECS * 1000.0):
			_sale_held[key] = int(_sale_held.get(key, 0)) + amount
			return
		amount += int(_sale_held.get(key, 0))
		_sale_held.erase(key)
		_sale_told[key] = now
	_trade_sum = amount + (_trade_sum if _trade_t > 0.0 and key == _trade_key else 0)
	_trade_key = key
	_trade.text = fmt % _trade_sum if fmt.contains("%d") else fmt
	_trade.add_theme_color_override("font_color", Color(1.0, 0.85, 0.45))
	_trade.modulate.a = 1.0
	_trade.visible = true
	_trade_t = CUE_SECS


func cue_text() -> String:
	return "\n".join([_cue.text if _cue_t > 0.0 else "", _trade.text if _trade_t > 0.0 else ""]).strip_edges()


func clear_cues() -> void:
	_cue_t = 0.0
	_trade_t = 0.0
	_cue_queue.clear()
	_said.clear()
	_sale_told.clear()
	_sale_held.clear()
	_cue.visible = false
	_trade.visible = false


func _process(dt: float) -> void:
	if _cue_t > 0.0:
		_cue_t -= dt
		_cue.modulate.a = clampf(_cue_t / 0.6, 0.0, 1.0)
		if _cue_t <= 0.0:
			_cue.visible = false
	if _cue_t <= 0.0 and not warning_up and not _cue_queue.is_empty():
		var next: Array = _cue_queue.pop_front()
		_said.erase(next[0])
		_say(next[0], next[1], next[2])
	_icon.hold_open(_banner.visible and _seat_group() == 0 and Input.is_key_pressed(KEY_ALT))
	if _trade_t > 0.0:
		_trade_t -= dt
		_trade.modulate.a = clampf(_trade_t / 0.6, 0.0, 1.0)
		if _trade_t <= 0.0:
			_trade.visible = false
	_stack_top()
	# A god's warning has the top of the view: ordinary news steps out of its way, urgent news moves under it.
	if warning_up:
		_trade.modulate.a = 0.0
		if _cue_rank < URGENT:
			_cue.modulate.a = 0.0


## One thing under another down the middle of the top: the bar (and a town's first orders), the watch-fire line, the
## event's symbol, a god's warning (god_fx.gd), then the news.
func _stack_top() -> void:
	var y := 44.0
	for c: Control in get_tree().get_nodes_in_group("top_middle"):
		if c.is_visible_in_tree():
			y = maxf(y, c.get_global_rect().end.y)
	y += 4.0
	_fires.offset_top = y
	if _fires.visible:
		y += _fires.get_combined_minimum_size().y
	_banner.offset_top = y
	if _banner.visible:
		y += _banner.get_combined_minimum_size().y
	warning_top = maxf(130.0, y + 4.0)
	_cue.offset_top = warning_top + 40.0 if warning_up else maxf(136.0, y + 8.0)
	_trade.offset_top = _cue.offset_top + 30.0


## The Hydra's waking is news to every seat: a roar, and one line saying which way it lies.
func _watch_hydra(w: Dictionary) -> void:
	if w.is_empty():
		return
	var tick := int(w.get("tick", 0))
	if tick < _hydra_tick:  # a new match
		_hydra_seen = 1
		_hydra_tick = tick
		return
	_hydra_tick = tick
	var at: Variant = null
	for o in w.get("objectives", []):
		if int(o[1]) == 1 and o.size() > 6 and (int(o[6]) & 128) != 0:
			at = Vector2(float(o[2]), float(o[3]))
	if at == null:
		if not (w.get("objectives", []) as Array).is_empty():
			_hydra_seen = 0
		return
	if _hydra_seen == 1:
		return
	_hydra_seen = 1
	Sfx.play("hydra_roar", null, 3.0)
	_say("The Hydra has woken %s." % _which_way(at), Color(0.6, 1.0, 0.55), URGENT)


## Which way and near what: for a Spartan, who has no map to look on.
func whereabouts(at: Vector2) -> String:
	var path := ProjectSettings.globalize_path("res://").path_join("../maps/%s.json" % str(Net.map_name))
	var map = JSON.parse_string(FileAccess.get_file_as_string(path)) if FileAccess.file_exists(path) else null
	return "%s, %s" % [_which_way(at), Sites.near(at, Net.world, map if map is Dictionary else {})]


## Say once, as each place he is sent to appears, which light to walk toward.
func _watch_sites(w: Dictionary) -> void:
	if int(Net.me_faction) != Net.FACTION_SPARTA or w.is_empty() or get_viewport().get_camera_3d() == null:
		return
	var live := {}
	for s: Dictionary in Sites.spartan(w, Net.me_player):
		var key := str(s.key)
		live[key] = true
		if _sites_said.has(key):
			continue
		if key.begins_with("work"):
			_say("Your great work's shrine is %s. Hold R: Apollo's arrow points the way" % whereabouts(s.at), Color(1.0, 0.8, 0.35), URGENT)
		elif key.begins_with("star"):
			_say("The moonstone fell %s. Hold R: Apollo's arrow points to it" % whereabouts(s.at), Color(0.85, 0.92, 1.0), URGENT)
		elif key.begins_with("fire") and not fires_lit:  # (with all of them lit, the standing line says it)
			_say("A watch-fire burns %s (hold R)" % whereabouts(s.at), Color(1.0, 0.55, 0.35))
	_sites_said = live


## From the Spartan's own eyes; on the map (north is up) for everyone else.
## From a climbed tower: where the most soldiers are, out past what he could see on foot.
func _tower_report(tower: Vector2, color: Color) -> void:
	var best := Vector2.ZERO
	var most := 0
	var units: Array = Net.world.get("units", [])
	for u in units:
		var at := Vector2(float(u[1]), float(u[2]))
		if at.distance_to(tower) > 220.0:  # SceneryConfig::spartan_view_m
			continue
		var n := 0
		for v in units:
			n += 1 if at.distance_to(Vector2(float(v[1]), float(v[2]))) <= 20.0 else 0
		if n > most:
			most = n
			best = at
	_say("Nobody moves in sight of the tower" if most == 0 else "From the tower: %d of their people %s, %d m off" % [most, _which_way(best), roundi(best.distance_to(tower))], color)


func _which_way(at: Vector2) -> String:
	var cam := get_viewport().get_camera_3d()
	if _seat_group() == 0 and cam != null:
		var to := at - Vector2(cam.global_position.x, cam.global_position.z)
		var fwd := Vector2(-cam.global_basis.z.x, -cam.global_basis.z.z)
		var turn := fwd.angle_to(to)  # positive = clockwise seen from above
		if absf(turn) < PI / 4.0:
			return "ahead of you"
		if absf(turn) > PI * 3.0 / 4.0:
			return "behind you"
		return "to your right" if turn > 0.0 else "to your left"
	var d := at - _map_middle()
	var names := ["east", "south-east", "south", "south-west", "west", "north-west", "north", "north-east"]
	return "in the " + names[posmod(roundi(d.angle() / (PI / 4.0)), 8)]


func _map_middle() -> Vector2:
	var path := ProjectSettings.globalize_path("res://").path_join("../maps/%s.json" % str(Net.map_name))
	var data = JSON.parse_string(FileAccess.get_file_as_string(path)) if FileAccess.file_exists(path) else null
	if not (data is Dictionary):
		return Vector2(256, 256)
	return Vector2(float(data.get("width", 64)), float(data.get("height", 64))) * float(data.get("tile_size_m", 8.0)) / 2.0


## A ring's advice for the Merchants, whose caravans can hold one too.


## All of Thebes' watch-fires burning at once stops everyone else scoring, so every seat is told when it starts, where to
## go while it lasts, and when it ends.
## A seat is told how its own tasks end, and when another side takes up a great work and when it gets it: some of
## them are turned on the rest. (Boons number as PactBoon; the great works are 9 to 20.)
const WORKS := {9: ["Hades' Commission", "their dead now refund their cost"], 10: ["Ares' Sure Bolts", "their ballistas reach twice as far and their bolts follow the Spartan"],
	11: ["Hermes' Sandals", "everyone of theirs walks faster"], 12: ["Hephaestus' Cyclopes", "two Cyclopes now stand guard for them"],
	13: ["Atlas' Bargain", "the Spartan's weapons hit twice as hard, at half the health"],
	14: ["Athena's Long Walls", "a wall with four gates rises round their city"], 15: ["Thanatos in Chains", "their hired blades come back after they fall"],
	16: ["Heracles' Nemean Hide", "arrows, slung stones, bolts and fireballs do the Spartan a third of the harm"],
	17: ["Zeus' Javelins", "lightning bursts where the Spartan's javelins and arrows land, through any shield"],
	18: ["Ares' Dragon Teeth", "every soldier they kill rises as a shade of theirs"], 19: ["Demeter's Bounty", "their Farms and Workshops now work by themselves"],
	20: ["Hermes' Monopoly", "every sale the cities make now pays them too"]}
const SURE_BOLTS_SPARTA := "their ballistas reach twice as far and their bolts follow you. Your shield still stops them"


func _watch_works(w: Dictionary) -> void:
	if w.is_empty() or Net.get_meta("argo", false):
		return
	var tick := int(w.get("tick", 0))
	var first := _works_tick < 0 or tick < _works_tick  # just joined, or a new match: what is already there is not news
	_works_tick = tick
	if first:
		_works.clear()
	var live := {}
	for o in w.get("objectives", []):
		if int(o[1]) != 9:
			continue
		var p := DealPopup.terms(o)
		if p.is_empty():
			continue
		var id := int(o[0])
		var boon := (int(round(float(o[3]) * 100.0)) >> 5) & 31
		var state := int(o[5]) & 3
		var own := int(o[2]) == Net.me_player
		var was := int((_works.get(id, [-1]) as Array)[0])
		live[id] = true
		_works[id] = [state, own, str(p.name)]
		if first or state == was:
			continue
		if own:
			if state == 2:
				_say("Your task is done: %s is yours for the rest of the match" % p.name, Color(1.0, 0.85, 0.45), URGENT)
			continue
		if state == 0 or not WORKS.has(boon):
			continue
		var side := str(SIDES.get(int(p.seat), ""))
		if state == 1:
			Sfx.play("great_begun", null, -3.0)
			_say("%s has taken up a great work: %s" % [side, WORKS[boon][0]], Color(1.0, 0.8, 0.35))
		else:
			Sfx.play("great_done", null, -1.0)
			var effect: String = SURE_BOLTS_SPARTA if boon == 10 and int(Net.me_faction) == Net.FACTION_SPARTA else WORKS[boon][1]
			_say("%s has finished %s: %s" % [side, WORKS[boon][0], effect], Color(1.0, 0.45, 0.35), URGENT)
	for id in _works.keys():  # a task under way that is gone without being done: its time ran out
		var seen: Array = _works[id]
		if not live.has(id):
			if seen[0] == 1 and seen[1] and int((Net.world.get("match", {}) as Dictionary).get("phase", 1)) != 2:
				Sfx.play("loss", null, -3.0)
				_say("Time is up: %s is lost" % seen[2], Color(1.0, 0.45, 0.35), URGENT)
			_works.erase(id)


func _watch_standards(objectives: Array) -> void:
	var f := int(Net.me_faction)
	var up := 0
	for o in objectives:
		if int(o[1]) == 33 and int(o[5]) == 1:
			up += 1
	if (up >= 3) != banners_up:
		banners_up = up >= 3
		if banners_up:
			Sfx.play("event_horn", null, 3.0)
			_say("ALL THREE STANDARDS STAND: only you earn Kleos until one is taken" if f == Net.FACTION_SPARTA else "ALL THREE STANDARDS STAND: only Sparta earns Kleos until one is taken", Color(1.0, 0.45, 0.3), URGENT)
		else:
			_say("A Standard is down: everyone earns Kleos again", Color(1.0, 0.85, 0.45), URGENT)
	if f != Net.FACTION_SPARTA:
		if up > 0 and not _told_standard and f in [Net.FACTION_THEBES, Net.FACTION_ATHENS, Net.FACTION_MERCHANTS]:
			_told_standard = true
			_say("The Spartan has planted a Standard: hold its ground for 6 s without him there to take it (+10 Kleos)", Color(1.0, 0.75, 0.5), URGENT)
		return
	for o in objectives:
		if int(o[1]) == 33 and int(o[5]) == 1 and not _claimed.has(int(o[0])):
			_claimed[int(o[0])] = true
			var held := (int(o[6]) >> 4) & 3
			if held > 0:
				_say(["", "Your Standard holds the mine: half its silver stops, and you are paid", "Your Standard holds the trade post: Traders passing pay you a toll", "Your Standard stands over a town: they pay you tribute"][held], Color(1.0, 0.75, 0.5))
	var me = Net.world.get("me", null)
	if not me is Dictionary:
		return
	var state := (int(me.get("standards", 0)) >> 2) & 7
	if state != _banner_state and _banner_state >= 0 and state > 0:
		_say(["", "Your Standard is on its way to the dock", "Your Standard has landed at the dock (hold R to find it)", "You take up your Standard: E plants it", "Your Standard lies where you fell"][state], Color(1.0, 0.75, 0.5))
	_banner_state = state

## News of the Palladium: who has it now, what that gives them, and a warning while yours is being taken.
func _watch_relic(objectives: Array) -> void:
	var rows := objectives.filter(func(o: Array) -> bool: return int(o[1]) == Relic.KIND)
	if rows.is_empty():
		return
	var o: Array = rows[0]
	var now := [int(o[5]), int(o[6]), int(o[4]) > 0]
	var was: Array = _relic
	_relic = now
	if was.is_empty() or was == now:
		return
	var f := int(Net.me_faction)
	var state: int = now[0]
	var side: int = now[1]
	var mine: bool = side == f
	var who: String = Relic.SIDES.get(side, "Somebody")
	if state == was[0] and side == was[1]:
		if now[2] and mine and state == Relic.HOME:
			Sfx.play("palladium", null, 2.0)
			_say("Someone is taking your Palladium: get a fighter to it", Color(1.0, 0.45, 0.35), URGENT)
		return
	Sfx.play("palladium", null, 0.0)
	if state == Relic.LOOSE and was[1] == f and was[0] != Relic.LOOSE:
		_say("You have lost the Palladium: it lies free", Color(1.0, 0.45, 0.35), URGENT)
		return
	var boon: String = Relic.BOONS.get(side, "")
	var col := Color(0.55, 0.95, 1.0) if mine or state == Relic.LOOSE else Color(1.0, 0.55, 0.4)
	match state:
		Relic.LOOSE:
			_say("The Palladium lies free: %s" % ("walk over it to take it" if f == Net.FACTION_SPARTA else "send someone to pick it up"), col, URGENT)
		Relic.HERO:
			_say(("The Palladium is yours: %s. Keep it, or give it to a city at the Exchange" if mine else "The Spartan has the Palladium: %s. Cut him down to free it") % boon, col, URGENT)
		Relic.BEARER:
			_say("Your soldier has the Palladium: bring it home, and %s" % boon if mine else "%s are carrying the Palladium home: cut down the bearer to stop them" % who, col, URGENT)
		Relic.HOME:
			_say("The Palladium is in your keeping: %s. Guard it" % boon if mine else "%s hold the Palladium: %s. Stand at it unguarded to take it" % [who, boon], col, URGENT)


func _watch_fires(w: Dictionary) -> void:
	var objectives: Array = w.get("objectives", [])
	if objectives.is_empty():
		return
	var lit: Array = []
	var total := 0
	for o in objectives:
		if int(o[1]) == 6:
			total += 1
			if int(o[5]) == 1:
				lit.append(Vector2(float(o[2]), float(o[3])))
	_watch_standards(objectives)
	_watch_relic(objectives)
	var all := total > 0 and lit.size() == total
	var f := int(Net.me_faction)
	if all != fires_lit:
		fires_lit = all
		if all:
			Sfx.play("event_horn", null, 3.0)
			_say("ALL THE WATCH-FIRES BURN: only you earn Kleos until one is put out" if f == Net.FACTION_THEBES else "ALL THE WATCH-FIRES BURN: only Thebes earn Kleos until one is put out", Color(1.0, 0.55, 0.2), URGENT)
		else:
			Sfx.play("lament" if f == Net.FACTION_THEBES else "fanfare", null)  # no cheering for the side that lost it
			_say("A watch-fire is out: everyone earns Kleos again", Color(1.0, 0.85, 0.45), URGENT)
	_fires.visible = all
	if not all:
		return
	var here := _map_middle()
	var cam := get_viewport().get_camera_3d()
	if cam != null:
		here = Vector2(cam.global_position.x, cam.global_position.z)
	var near: Vector2 = lit[0]
	for at: Vector2 in lit:
		if here.distance_to(at) < here.distance_to(near):
			near = at
	var how := "Hold all three with your fighters."
	if f == Net.FACTION_SPARTA:
		how = "Stand alone at one for 5 s (hold R to find it). Nearest: %s." % whereabouts(near)
	elif f in [Net.FACTION_ATHENS, Net.FACTION_MERCHANTS]:
		how = "Put fighters at one with no Theban near it. They are marked on your map."
	elif f != Net.FACTION_THEBES:
		how = "They are marked on the map."
	_fires.text = "Only Thebes are scoring. " + how


func _refresh() -> void:
	var w: Dictionary = Net.render_world
	_watch_hydra(w)
	_watch_fires(w)
	_watch_works(w)
	_watch_sites(w)
	var shown := false
	active = 0
	for o in w.get("objectives", []):
		if int(o[1]) != 12:
			continue
		var kind := int(o[5])
		if not NAMES.has(kind):
			continue
		shown = true
		active = kind
		var spartan := _seat_group() == 0
		_icon.set_symbol(SYMBOLS[kind])
		_icon.set_key("Alt" if spartan else "")
		_icon.set_badge("%d s" % int(o[6]))
		_icon.self_modulate = (COLORS[kind] as Color).lightened(0.3)
		var tip := str((TIPS[kind] as Array)[_seat_group()])
		var body: String = WHAT_SPARTA[kind] if spartan and WHAT_SPARTA.has(kind) else WHAT[kind]
		if spartan and kind == Sites.STAR_EVENT:
			body += " It fell %s: hold R and Apollo's arrow points to it." % whereabouts(Vector2(float(o[2]), float(o[3])))
		elif spartan and kind in [5, 8] and Net.world.get("port", null) is Dictionary:
			body += " The port lies %s." % _which_way(Vector2(float(Net.world.port.x), float(Net.world.port.y)))
		if not Net.get_meta("argo", false):  # the advice is for seats out in the world
			body += "\n\n" + tip
		_about = {"title": str(NAMES[kind]).capitalize(), "body": body}
		break
	_banner.visible = shown


## An Athenian stratagem begins (value 1) or ends.
func _stratagem(id: int, value: int, mine: bool, f: int, gold: Color, red: Color) -> void:
	if value != 1:
		if id == 6 and f == Net.FACTION_MERCHANTS:
			_say("The Megarian Decree has lapsed: the port is yours again", gold)
		return
	if mine:
		_say(STRATAGEM_NAMES[id] + (": sent to Thebes" if id == 8 else " is in force"), gold, URGENT)
	elif id == 6 and f == Net.FACTION_MERCHANTS:
		_say("Athens pass the Megarian Decree: the port is shut to you for 60 s", red, URGENT)
	elif id == 8 and f == Net.FACTION_THEBES:
		_say("Athens' Arms convoy arrives: enough for a doctrine", gold, URGENT)
	elif id == 6:
		_say("Athens shut the port to Corinth", UiKit.MUTED)


## What a doctrine that has just ended did for Thebes (`value` as in Event::Type::DoctrineResult).
static func doctrine_result(id: int, value: int) -> String:
	match id:
		1:
			return "Phalanx ended: it turned aside %d damage from the hero" % value if value > 0 else "Phalanx ended unused: the hero never struck your units"
		2:
			return "Sappers ended: %d extra damage to his Standards" % value if value > 0 else "Sappers ended unused: no Standard was struck"
		3:
			return "Hounds ended: he still raided %d mine%s" % [value, "" if value == 1 else "s"] if value > 0 else "Hounds ended: no mine was raided while they ran"
		4:
			return "First Fruits ended: %d s of the Gods' curse lifted" % value if value > 0 else "First Fruits ended: there was no curse to lift"
		5:
			return "Smugglers ended: Corinth's prices are back"
	return ""


## `who` changed what they hold toward `toward` (factions). Value: 0 neutral, 1 friendly, 2 enemy; +4 when a blow did it.
func _relation(who: int, toward: int, value: int, f: int) -> void:
	var red := Color("ff7060")
	var gold := Color("ffd060")
	var stance := value & 3
	var by_blow := value & 4 != 0
	var them: String = str(RelationsMenu.NAMES.get(who if toward == f else toward, "They"))
	if toward == f:
		if by_blow:
			_say(("%s: you drew blood, and are now their enemy" if stance == 2 else "You hit %s, who hold you a friend") % them, red)
		else:
			_say(["%s are neutral toward you again", "%s hold you a friend", "%s declare you an enemy"][clampi(stance, 0, 2)] % them, red if stance == 2 else gold, URGENT if stance == 2 else 0)
	elif who == f and by_blow:
		_say(("%s hit you and are now your enemy (` to change)" if stance == 2 else "%s hit you, and you hold them a friend (` to change)") % them, red, URGENT)
