class_name DealPopup
extends CanvasLayer
## Pacts, as the seats that can take them see them (docs/features/god-pacts.md). An offer shows the task and the boon; Enter
## takes it, \ passes (buttons work too). The box below it counts the tasks under way and lists the boons won.
## Rows: objective kind 9 = [id, 9, seat, pact_id, time_left_pct, state, done]; state 0 offered, 1 under way, 2 won, +4 = the Gods'.

const IconButton := preload("res://scripts/ui/icon_button.gd")
const Sites := preload("res://scripts/sites.gd")
## The words for a pact's terms. Tasks and boons number as PactTask and PactBoon in game/include/gorgo/game/gods.h.
const TASKS := [  # [symbol, text]
	["hounds", "Slay %d beasts or monsters"],
	["swords", "Slay %d enemy soldiers"],
	["offering", "Put out %d watch-fire(s): stand a fighter alone at a burning one (the Spartan holds R to find one)"],
	["maze", "Take %d treasure(s) in the Labyrinth (you are dropped in at once)"],
	["queue", "Keep a watch-fire burning for %d s (4 fighters standing by it light it)"],
	["goods", "Deliver %d goods with your Traders and Workers"],
	["flag", "Raze %d of the Spartan's Standard(s): keep a fighter beside it until it falls"],
	["pop", "Raise %d more people"],
	["arms", "Forge %d Arms at your Workshops"],
	["silver", "Earn %d silver from your cut at the counter"],
	["temple", "Athena: take the Palladium (the statue) and keep it for %d s"],
	["pact", "Hera: answer the Sphinx: step on the three riddle stones in their order (%d)"],
	["home", "Hermes: walk to %d village door(s), watch-tower(s) or fallen temple(s)"],
	["offering", "Apollo: win the blessing of his shrine (%d): a city sends a Trader with an offering, the Spartan stands there"],
	["flag", "Ares: plant %d Standard by a mine"],
	["home", "Have Workers or Traders stand at the south-west shrine (lower left of the map) until they have handed over %d wood"],
	["swords", "Walk %d living Brutes onto the stone altar south of Athens; it takes them. Brutes come from a Pit"],
	["moon", "Walk %d Pikemen to the shrine farthest from Athens and have them all stand there at once. You keep them"],
	["storm", "Walk %d hired blades (guards or cutthroats) to the shrine farthest from your counter. The shrine takes each one that arrives, for good"],
	["offering", "Stand at the shrine farthest from your camp for %d seconds without leaving (hold R to find it)"],
	["temple", "Send Workers or Traders to the shrine farthest from Athens. While they stand there they hand over %d Arms from your Workshops"],
	["exchange", "Walk hired guards or cutthroats to the shrine farthest from your counter and keep them there: they hand over %d silver. You keep them"],
	["pelt", "Stand at the shrine farthest from your camp until you have laid down %d pelts from your pack (hold R to find it)"],
	["swords", "Night raid (%d places, one life): walk into the middle of Thebes, then of Athens, then back to your camp, without dying (hold R to find the way)"],
	["hounds", "Slay the Calydonian Boar (%d): strike the last blow on the giant at the shrine farthest from your camp (hold R to find it)"],
	["moon", "Harmonia's Necklace (%d stops: one temple, then home): send one of yours to the marked temple to take the necklace, then walk that same one home to Thebes. If they fall, fetch it from that temple again"],
	["march", "Walk %d Drummers (from a Pit) to the shrine farthest from Thebes and have them all stand there at once"],
	["offering", "Torch race (%d places): one of yours takes the torch at the middle of Athens, runs it to the farthest shrine, then the shrine across the map, then home (if they fall, another picks it up)"],
	["temple", "Have someone of yours at all %d places at once: the Exchange counter, the middle of Thebes and the Spartan's camp"],
	["hounds", "Slay the Chimera (%d) at the shrine farthest from your counter: take plenty of hired blades, as one of yours must land the last blow"],
	["trident", "Isthmian Games (%d places): drive one cart to the shrine farthest from your counter, on to the shrine across the map, then back to the counter (if it is lost, start again)"]]
const BOONS := [  # [symbol, name, text]
	["bow", "Artemis' Hunt", "every shot looses %d more javelin or arrow, every cut is followed by another"],
	["swords", "Ares' Wrath", "your blows and javelins do %d%% more damage"],
	["phalanx", "Athena's Aegis", "you take %d%% less damage (not from bolts, gods or disasters)"],
	["health", "Asclepius' Vigour", "you have %d%% more health"],
	["home", "Hestia's Hearth", "room for %d more people"],
	["march", "Hermes' Road", "what you sell at the port and the posts pays %d%% more"],
	["flag", "Ares' Banner", "your soldiers have %d%% more health"],
	["workshop", "Hephaestus' Forge", "your Workshops work %d%% faster"],
	["trident", "Poseidon's Tide", "your caravans and guards move %d%% faster"],
	["exchange", "Hades' Commission", "Hades has a work built: a new trade post by that shrine, and for it he lets your dead go, so each one who falls gives back what they cost"],
	["bow", "Ares' Sure Bolts", "your ballistas reach twice as far and their bolts follow the Spartan"],
	["march", "Hermes' Sandals", "everyone of yours walks a third faster"],
	["hounds", "Hephaestus' Cyclopes", "two Cyclopes stand guard for you, each worth five of your blades"],
	["comet", "Atlas' Bargain", "you give up half your health for good, and your weapons hit twice as hard"],
	["temple", "Athena's Long Walls", "a wall of rock with four gates rises round your city"],
	["moon", "Thanatos in Chains", "Death is bound as Sisyphus left him: each hired blade comes back once, soon after it falls (never a Cyclops)"],
	["offering", "Heracles' Nemean Hide", "arrows, slung stones, bolts and fireballs do you a third of the harm"],
	["storm", "Zeus' Javelins", "lightning bursts where every javelin or arrow of yours lands, through any shield"],
	["pop", "Ares' Dragon Teeth", "every enemy soldier your city kills rises again as a shade that fights for you"],
	["goods", "Demeter's Bounty", "your Farms grow with no Workers and your Workshops forge with no Grain"],
	["silver", "Hermes' Monopoly", "whenever either city sells at the port or a post, you are paid half as much again as they are"],
	["flag", "Athena's Homecoming", "dying no longer costs you drachma, goods, pelts or adamantium"],
	["health", "Artemis' Favour", "every man or beast you kill heals you"],
	["moon", "Hephaestus' Necklace", "a bar of adamantium comes to you every minute and a half"],
	["home", "Apollo's Walls", "your buildings take half damage, as the walls that rose to Amphion's lyre"],
	["offering", "Prometheus' Fire", "your soldiers' blows set enemy soldiers alight"],
	["silver", "Apollo's Tribute", "you are paid 10 silver every 10 seconds"],
	["march", "Athena's Bridle", "your hired blades move half again as fast"],
	["trident", "Poseidon's Crown", "your carts take only a third of the harm"]]


const FIRST_GREAT_WORK := 9  # PactBoon::Builders: from here on a boon has no size


## The terms packed into a pact row's y (game_server.cpp).
static func terms(o: Array) -> Dictionary:
	var v := int(round(float(o[3]) * 100.0))
	var task := v & 31
	var boon := (v >> 5) & 31
	var goal := (v >> 10) & 1023
	var amount := (v >> 20) & 255
	if task >= TASKS.size() or boon >= BOONS.size():
		return {}
	var text := str(BOONS[boon][2])
	return {"task_id": v & 31, "seat": (v >> 28) & 15, "name": BOONS[boon][1], "task": TASKS[task][1] % goal, "goal": goal, "boon": text % amount if "%d" in text else text,
			"task_symbol": TASKS[task][0], "boon_symbol": BOONS[boon][0],
			"amount": "" if boon >= FIRST_GREAT_WORK else ("+%d%%" if "%%" in text else "+%d") % amount}


const CURSE := {Net.FACTION_SPARTA: "you are slowed", Net.FACTION_THEBES: "your income is halved for a while", Net.FACTION_ATHENS: "your income is halved for a while", Net.FACTION_MERCHANTS: "prices rise for a while"}
const TASK_S := 300.0  # GodConfig.deal_vow_s
const SACRIFICE := 16  # PactTask::Sacrifice and Tithe: the units walked there are taken
const NECKLACE := 25  # PactTask::Necklace
const TITHE := 18
const FIRST_WORK_TASK := 15  # from here on a task has a place to go
const WORK_KIND := 29  # its row: [id, 29, x, y, progress, task, seat]
const LONG_TASK := 16  # the sacrifice: no time limit short of the match's end (WorldEventConfig.sacrifice_vow_s)
const LONG_TASK_S := 3600.0
const FIRST_QUEST := 23  # PactTask::NightRaid: from here on a task is a quest
const QUEST_S := 600.0  # WorldEventConfig.quest_vow_s
const OFFER_S := 40.0  # GodConfig.deal_offer_s

var _panel: PanelContainer  # the offer
var _task_icon: Button
var _boon_icon: Button
var _words: PanelContainer  # the Spartan's mouse is locked: hold Alt to read it all
var _words_text: Label
var _tracker: VBoxContainer  # tasks under way, then the boons won
var _tasks: VBoxContainer
var _won: HFlowContainer
var _stack: VBoxContainer
var _about := {}  # button -> what its pop-up says
var _won_before := -1  # boons held last frame, and whether an offer stood: each change is heard
var _offered := false
var _great_before := 0
var _sites := {}  # task icon -> where on the map its great work is done


func _ready() -> void:
	layer = 50  # under the Relations panel and the Esc help, which cover its buttons
	var stack := VBoxContainer.new()  # down the right side, out of the middle of the view
	stack.set_anchors_preset(Control.PRESET_TOP_RIGHT)
	stack.grow_horizontal = Control.GROW_DIRECTION_BEGIN
	stack.offset_top = 150  # (below the cities' own pact line)
	stack.offset_left = -8
	stack.offset_right = -8
	stack.mouse_filter = Control.MOUSE_FILTER_IGNORE
	add_child(stack)
	_stack = stack
	_tracker = VBoxContainer.new()
	_tracker.size_flags_horizontal = Control.SIZE_SHRINK_END
	_tracker.mouse_filter = Control.MOUSE_FILTER_IGNORE
	stack.add_child(_tracker)
	_tasks = VBoxContainer.new()
	_tracker.add_child(_tasks)
	_won = HFlowContainer.new()
	_won.custom_minimum_size.x = 4 * 72
	_won.alignment = FlowContainer.ALIGNMENT_END
	_won.mouse_filter = Control.MOUSE_FILTER_IGNORE
	_tracker.add_child(_won)
	_panel = PanelContainer.new()
	_panel.add_theme_stylebox_override("panel", UiKit.panel_style(0.95))
	_panel.size_flags_horizontal = Control.SIZE_SHRINK_END
	_panel.visible = false
	stack.add_child(_panel)
	var row := HBoxContainer.new()
	_panel.add_child(row)
	_task_icon = _icon(row)
	_boon_icon = _icon(row)
	for spec in [["Enter", "yes", true, "Take the pact"], ["\\", "no", false, "Pass"]]:
		var b := _icon(row)
		b.set_key(spec[0])
		b.set_symbol(spec[1])
		b.pressed.connect(_reply.bind(spec[2]))
		_about[b] = {"title": spec[3], "key": spec[0]}
	_words = PanelContainer.new()
	_words.add_theme_stylebox_override("panel", UiKit.panel_style(0.95))
	_words.size_flags_horizontal = Control.SIZE_SHRINK_END
	_words.visible = false
	stack.add_child(_words)
	_words_text = UiKit.label("", UiKit.FONT_SMALL, Color.WHITE)
	_words_text.autowrap_mode = TextServer.AUTOWRAP_WORD_SMART
	_words_text.custom_minimum_size = Vector2(290, 0)
	_words.add_child(_words_text)


## How long a row's task is given once taken.
static func _window(o: Array) -> float:
	var task := int(round(float(o[3]) * 100.0)) & 31
	return LONG_TASK_S if task == LONG_TASK else (QUEST_S if task >= FIRST_QUEST else TASK_S)


## The time left on a task, in words; nothing for one that has no real limit.
static func _left(s: int) -> String:
	return "" if s > int(QUEST_S) else ", %d s left" % s


func _icon(row: Control) -> Button:
	var b := IconButton.new()
	b.about = func() -> Dictionary: return _about.get(b, {})
	row.add_child(b)
	return b


func _process(_dt: float) -> void:
	var offer := []
	var under := []  # [terms, done, seconds left]
	var won := []
	for o in Net.world.get("objectives", []):
		if int(o[1]) != 9 or int(o[2]) != Net.me_player:
			continue
		var p := terms(o)
		if p.is_empty():
			continue
		match int(o[5]) & 3:
			0:
				offer = o
			1:
				under.append([p, mini(int(o[6]), int(p.goal)), int(ceil(float(o[4]) / 100.0 * _window(o)))])
			2:
				won.append(p)
	var words: PackedStringArray = []
	var plain: PackedStringArray = []  # shown to every seat without being asked: a great work must not be misread
	while _tasks.get_child_count() < under.size():
		var row := HBoxContainer.new()
		row.alignment = BoxContainer.ALIGNMENT_END
		_tasks.add_child(row)
		var first := _icon(row)
		first.pressed.connect(_show_site.bind(first))
		_icon(row)
	for i in _tasks.get_child_count():
		var row := _tasks.get_child(i) as Control
		row.visible = i < under.size()
		if not row.visible:
			continue
		var p: Dictionary = under[i][0]
		var task := row.get_child(0) as Button
		var boon := row.get_child(1) as Button
		task.set_symbol(p.task_symbol)
		task.set_key("%d s" % under[i][2] if under[i][2] <= int(QUEST_S) else "")
		# (The necklace's "1/2" read as two trips to the temple: its line of words says which leg they are on.)
		task.set_badge("" if int(p.task_id) == NECKLACE else "%d/%d" % [under[i][1], p.goal])
		boon.set_symbol(p.boon_symbol)
		boon.set_badge(p.amount)
		boon.self_modulate = Color(1, 1, 1, 0.65)  # not won yet
		var site := _site(int(p.task_id))
		_sites[task] = site
		var look := " Click to look at the place." if site != Vector2.ZERO and get_parent().has_method("focus_on") else ""
		var count := "" if int(p.task_id) == NECKLACE else ": %d of %d" % [under[i][1], p.goal]
		_about[task] = {"title": "Task", "body": "%s%s%s.%s" % [p.task, count, _left(under[i][2]), look]}
		if int(p.task_id) == SACRIFICE:
			plain.append("Sacrifice %d/%d: walk living Brutes onto the altar south of Athens. Deleting them does not count.%s" % [under[i][1], p.goal, " Click the sword to look." if look != "" else ""])
		elif int(p.task_id) == NECKLACE:
			plain.append("Your unit has the necklace: walk it home to Thebes." if under[i][1] > 0 else "The necklace is at the marked temple: send one unit to take it. One trip.")
		elif int(p.task_id) == TITHE:
			plain.append("Given %d/%d: walk hired blades to the shrine farthest from your counter.%s" % [under[i][1], p.goal, " Click the storm to look." if look != "" else ""])
		_about[boon] = {"title": p.name, "body": "When the task is done: %s." % p.boon}
		words.append("%s: %s\n   %d / %d%s" % [p.name, p.task, under[i][1], p.goal, _left(under[i][2])])
	while _won.get_child_count() < won.size():
		_icon(_won)
	for i in _won.get_child_count():
		var b := _won.get_child(i) as Button
		b.visible = i < won.size()
		if b.visible:
			b.set_symbol(won[i].boon_symbol)
			b.set_badge(won[i].amount)
			_about[b] = {"title": won[i].name, "body": "Won: %s." % won[i].boon}
			words.append("Won, %s: %s" % [won[i].name, won[i].boon])
	_tracker.visible = not under.is_empty() or not won.is_empty()
	_won.visible = not won.is_empty()
	_stack.position.y = _clear_of_maps()
	_clear_of_menus()
	var great_won := won.filter(func(b): return b.amount == "").size()  # (a great work has no size)
	var sfx := get_node_or_null("/root/Sfx")
	if sfx != null:
		if _won_before >= 0 and won.size() > _won_before:
			sfx.call("play", "great_done" if great_won > _great_before else "triumph")
		elif not offer.is_empty() and not _offered:
			sfx.call("play", "bell", null, -10.0)
	_won_before = won.size()
	_great_before = great_won
	_offered = not offer.is_empty()
	_panel.visible = not offer.is_empty()
	if not offer.is_empty():
		var p := terms(offer)
		var gods := (int(offer[5]) & 4) != 0
		var left := int(ceil(float(offer[4]) / 100.0 * OFFER_S))
		var hint := " Hold R: Apollo's arrow points the way." if int(Net.me_faction) == Net.FACTION_SPARTA and ((int(round(float(offer[3]) * 100.0)) & 31) in Sites.ARROW_TASKS or (int(round(float(offer[3]) * 100.0)) & 31) >= FIRST_QUEST) else ""
		var body: String = "%s. There is no time limit." % p.task if _window(offer) == LONG_TASK_S else "%s within %d minutes." % [p.task, int(_window(offer) / 60.0)]
		var why: String = "If you take it and fail, %s." % CURSE.get(int(Net.me_faction), "you are cursed") if gods else ""
		_task_icon.set_symbol(p.task_symbol)
		_task_icon.set_badge("" if int(p.task_id) == NECKLACE else str(p.goal))
		_task_icon.set_key("%d s" % left)  # (to answer in)
		_boon_icon.set_symbol(p.boon_symbol)
		_boon_icon.set_badge(p.amount)
		var from := "A quest" if (int(round(float(offer[3]) * 100.0)) & 31) >= FIRST_QUEST else "A great work" if ((int(round(float(offer[3]) * 100.0)) >> 5) & 31) >= FIRST_GREAT_WORK else ("The Gods' pact" if gods else "An oracle's pact")
		body += hint
		_about[_task_icon] = {"title": "%s: the task" % from, "body": body, "why": why}
		_about[_boon_icon] = {"title": p.name, "body": "For the rest of the match %s." % p.boon}
		var all := "%s  (%d s)\n%s\nFor the rest of the match %s.%s\nEnter takes it, \\ passes." % [p.name, left, body, p.boon, "\n" + why if why != "" else ""]
		words.insert(0, all)
		if int(p.task_id) >= FIRST_WORK_TASK:
			plain.insert(0, all)
	var spartan := int(Net.me_faction) == Net.FACTION_SPARTA
	var asked := spartan and not words.is_empty() and Input.is_key_pressed(KEY_ALT)
	_words.visible = asked or not plain.is_empty()
	if spartan:
		for s: Dictionary in Sites.spartan(Net.world, Net.me_player):
			if str(s.key).begins_with("work"):
				words.append("It is %s." % WorldEventsHud.whereabouts(s.at))
	_words_text.text = "\n".join(words if asked else plain)


## Where this seat's great work of `task` is being done, or zero.
func _site(task: int) -> Vector2:
	for o in Net.world.get("objectives", []):
		if int(o[1]) == WORK_KIND and int(o[5]) == task and int(o[6]) & 63 == Net.me_player:
			return Vector2(float(o[2]), float(o[3]))
	return Vector2.ZERO


## A click on a great work's task takes the city's camera there.
func _show_site(icon: Button) -> void:
	var at: Vector2 = _sites.get(icon, Vector2.ZERO)
	if at != Vector2.ZERO and get_parent().has_method("focus_on"):
		get_parent().call("focus_on", at)


## While an offer stands, Enter and \ answer it and go no further.
func _input(event: InputEvent) -> void:
	var k := event as InputEventKey
	if k == null or not _panel.visible or UiKit.covered(get_tree()) or not (k.keycode in [KEY_ENTER, KEY_KP_ENTER, KEY_BACKSLASH]):
		return
	if k.pressed and not k.echo:
		_reply(k.keycode != KEY_BACKSLASH)
	get_viewport().set_input_as_handled()


func _reply(accept: bool) -> void:
	Net.send_command({"type": "power", "id": 200 if accept else 201})


## How far down the pacts start: under the Labyrinth's map while one shows on this side, so they never cover it.
func _clear_of_maps() -> float:
	var top := 150.0
	for map in get_tree().get_nodes_in_group("maze_map"):
		var r: Rect2 = map.get_global_rect()
		if map.is_visible_in_tree() and r.end.x > _stack.get_global_rect().position.x:
			top = maxf(top, r.end.y + 8.0)
	return top


## The panels in the bottom right reach high: the pacts move up clear of one, and only when there is no room left of it
## (moving left puts them over the news down the middle).
func _clear_of_menus() -> void:
	var room := _stack.get_viewport_rect().size.x
	var right := room - 8.0
	for menu in get_tree().get_nodes_in_group("corner_menu"):
		var r: Rect2 = menu.get_global_rect()
		var here := Rect2(room - 8.0 - _stack.size.x, _stack.position.y, _stack.size.x, _stack.size.y)
		if menu.is_visible_in_tree() and r.intersects(here):
			var lifted := r.position.y - 8.0 - _stack.size.y
			if lifted >= 52.0 and _clear_of_maps() <= 150.0:
				_stack.position.y = minf(_stack.position.y, lifted)
			else:
				right = minf(right, r.position.x - 8.0)
	_stack.offset_left = right - room
	_stack.offset_right = right - room
