class_name DealPopup
extends CanvasLayer
## Pacts, as the seats that can take them see them (docs/features/god-pacts.md). An offer shows the task and the boon; Enter
## takes it, \ passes (buttons work too). The box below it counts the tasks under way and lists the boons won.
## Rows: objective kind 9 = [id, 9, seat, pact_id, time_left_pct, state, done]; state 0 offered, 1 under way, 2 won, +4 = the Gods'.

## The words for a pact's terms. Tasks and boons number as PactTask and PactBoon in game/include/gorgo/game/gods.h.
const TASKS := ["Slay %d beasts or monsters", "Slay %d enemy soldiers", "Put out %d beacon(s)", "Take %d treasure(s) in the Labyrinth (you are dropped in at once)",
	"Keep a beacon lit for %d s", "Deliver %d cargo", "Raze %d Standard(s)", "Raise %d more people", "Forge %d Arms", "Earn %d silver from your cut at the counter"]
const BOONS := [["Artemis' Hunt", "every shot looses %d more javelin or arrow, every cut is followed by another"], ["Ares' Wrath", "your blows and javelins do %d%% more damage"],
	["Athena's Aegis", "you take %d%% less damage"], ["Asclepius' Vigour", "you have %d%% more health"], ["Hestia's Hearth", "room for %d more people"],
	["Hermes' Road", "what the Spartan sells you earns you %d%% of its price back"], ["Ares' Banner", "your soldiers have %d%% more health"],
	["Hephaestus' Forge", "your Workshops work %d%% faster"], ["Poseidon's Tide", "your caravans and guards move %d%% faster"]]


## The terms packed into a pact row's y (game_server.cpp).
static func terms(o: Array) -> Dictionary:
	var v := int(round(float(o[3]) * 100.0))
	var task := v & 15
	var boon := (v >> 4) & 15
	var goal := (v >> 8) & 1023
	var amount := (v >> 18) & 255
	if task >= TASKS.size() or boon >= BOONS.size():
		return {}
	return {"seat": (v >> 26) & 15, "name": BOONS[boon][0], "task": TASKS[task] % goal, "goal": goal, "boon": BOONS[boon][1] % amount}


const CURSE := {Net.FACTION_SPARTA: "you are slowed", Net.FACTION_THEBES: "your income is halved for a while", Net.FACTION_ATHENS: "your income is halved for a while", Net.FACTION_MERCHANTS: "prices rise for a while"}
const TASK_S := 300.0  # GodConfig.deal_vow_s
const OFFER_S := 40.0  # GodConfig.deal_offer_s

var _panel: PanelContainer
var _title: Label
var _body: Label
var _tracker: Label
var _tracker_box: PanelContainer
var _stack: VBoxContainer
var _won_before := -1  # boons held last frame, and whether an offer stood: each change is heard
var _offered := false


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
	_tracker_box = PanelContainer.new()
	_tracker_box.add_theme_stylebox_override("panel", UiKit.panel_style(0.85))
	_tracker_box.size_flags_horizontal = Control.SIZE_SHRINK_END
	_tracker_box.visible = false
	stack.add_child(_tracker_box)
	_tracker = UiKit.label("", UiKit.FONT_SMALL, Color.WHITE)
	_tracker.autowrap_mode = TextServer.AUTOWRAP_WORD_SMART
	_tracker.custom_minimum_size = Vector2(290, 0)
	_tracker_box.add_child(_tracker)
	_panel = PanelContainer.new()
	_panel.add_theme_stylebox_override("panel", UiKit.panel_style(0.95))
	_panel.size_flags_horizontal = Control.SIZE_SHRINK_END
	_panel.visible = false
	stack.add_child(_panel)
	var col := VBoxContainer.new()
	_panel.add_child(col)
	_title = UiKit.label("", UiKit.FONT_SMALL, UiKit.accent_text())
	col.add_child(_title)
	_body = UiKit.label("", UiKit.FONT_SMALL, Color.WHITE)
	_body.autowrap_mode = TextServer.AUTOWRAP_WORD_SMART
	_body.custom_minimum_size = Vector2(290, 0)
	col.add_child(_body)
	var row := HBoxContainer.new()
	col.add_child(row)
	var yes := Button.new()
	yes.text = "Enter  Take it"
	yes.focus_mode = Control.FOCUS_NONE
	yes.pressed.connect(_reply.bind(true))
	row.add_child(yes)
	var no := Button.new()
	no.text = "\\  Pass"
	no.focus_mode = Control.FOCUS_NONE
	no.pressed.connect(_reply.bind(false))
	row.add_child(no)


func _process(_dt: float) -> void:
	var offer := []
	var lines := []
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
				lines.append("%s: %s\n   %d / %d, %d s left" % [p.name, p.task, mini(int(o[6]), int(p.goal)), p.goal, int(ceil(float(o[4]) / 100.0 * TASK_S))])
			2:
				won.append("%s: %s" % [p.name, p.boon])
	if not won.is_empty():
		lines.append("BOONS WON\n" + "\n".join(won))
	_tracker_box.visible = not lines.is_empty()
	_tracker.text = "\n".join(lines)
	_stack.position.y = _clear_of_maps()
	_clear_of_menus()
	var sfx := get_node_or_null("/root/Sfx")
	if sfx != null:
		if _won_before >= 0 and won.size() > _won_before:
			sfx.call("play", "triumph")
		elif not offer.is_empty() and not _offered:
			sfx.call("play", "bell", null, -10.0)
	_won_before = won.size()
	_offered = not offer.is_empty()
	_panel.visible = not offer.is_empty()
	if offer.is_empty():
		return
	var p := terms(offer)
	var gods := (int(offer[5]) & 4) != 0
	_title.text = "%s: %s  (%d s)" % ["THE GODS OFFER A PACT" if gods else "AN ORACLE'S PACT", p.name, int(ceil(float(offer[4]) / 100.0 * OFFER_S))]
	_body.text = "%s within %d minutes.\nFor the rest of the match %s." % [p.task, int(TASK_S / 60.0), p.boon]
	if gods:
		_body.text += "\nIf you take it and fail, %s." % CURSE.get(int(Net.me_faction), "you are cursed")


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


## The city's pop-up menus stand in the bottom right and reach high: the pacts move left of one rather than cover it.
func _clear_of_menus() -> void:
	var room := _stack.get_viewport_rect().size.x
	var right := room - 8.0
	for menu in get_tree().get_nodes_in_group("corner_menu"):
		var r: Rect2 = menu.get_global_rect()
		var here := Rect2(room - 8.0 - _stack.size.x, _stack.position.y, _stack.size.x, _stack.size.y)
		if menu.is_visible_in_tree() and r.intersects(here):
			right = minf(right, r.position.x - 8.0)
	_stack.offset_left = right - room
	_stack.offset_right = right - room
