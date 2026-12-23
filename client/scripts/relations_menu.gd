class_name RelationsMenu
extends CanvasLayer
# Friend, neutral or enemy toward each other faction (docs/features/relations.md), the same panel in every seat.
# Opened with ` (the key left of 1) or its button; the server owns the settings and every seat's are public.
# Usage: var r := RelationsMenu.make(faction, func() -> Dictionary: return match, net.send_command); add_child(r)

signal opened
signal closed

const ORDER := [1, 2, 8, 5, 4]  # schema.h kRelationFactions
const NAMES := {1: "Sparta", 2: "Thebes", 8: "Athens", 5: "Corinth", 4: "The Gods"}
const STANCES := [1, 0, 2]  # friendly, neutral, enemy: the order of the buttons
const WORDS := {0: "neutral", 1: "friendly", 2: "enemy"}
const PRESENT := 0x8000
# What the three mean for this seat.
const HELP := {
	1: "Friendly: your javelins, blade and shield pass them by.\nNeutral and enemy: you aim by hand, so both let you strike.",
	2: "Enemy: your fighters and towers attack on sight, and trade with them is shut.\nAt war with each other, the cities also stop sharing sight.\nNeutral: they hold fire, and turn enemy if hit.\nFriendly: never attacked. A friendly city pays the Spartan more for what he brings.",
	8: "Enemy: your Hoplites attack on sight, and trade with them is shut.\nAt war with each other, the cities also stop sharing sight.\nNeutral: they hold fire, and turn enemy if hit.\nFriendly: never attacked. A friendly city pays the Spartan more for what he brings.",
	5: "Enemy: your guards attack on sight; they cannot hire guards or take your imports.\nNeutral: guards hold fire, and turn enemy if hit.\nFriendly: never attacked.",
	4: "Friendly: your powers pass over them.\nNeutral and enemy: your powers strike them.",
}

var faction := 0
var _match: Callable
var _send: Callable
var _rows := {}  # faction -> {"row", "buttons": {stance: Button}, "their"}
var _shade: ColorRect
var _empty: Label
var _opener: Button  # always on screen, in the bottom right corner


static func make(f: int, match_of: Callable, send: Callable) -> RelationsMenu:
	var r := RelationsMenu.new()
	r.faction = f
	r._match = match_of
	r._send = send
	return r


## What `from` holds toward `to` in a match dictionary: 0 neutral, 1 friendly, 2 enemy; -1 when either is not playing.
static func stance_of(m: Dictionary, from: int, to: int) -> int:
	var rows: Array = m.get("relations", [])
	var i := ORDER.find(from)
	var k := ORDER.find(to)
	if i < 0 or k < 0 or rows.size() <= maxi(i, k) or int(rows[i]) & PRESENT == 0 or int(rows[k]) & PRESENT == 0:
		return -1
	return (int(rows[i]) >> (2 * k)) & 3


func _ready() -> void:
	layer = 55  # over the seat's HUD, under the Esc help
	process_mode = Node.PROCESS_MODE_ALWAYS
	add_to_group(UiKit.COVER)
	_opener = Button.new()
	_opener.text = "` Relations"
	_opener.focus_mode = Control.FOCUS_NONE
	_opener.add_theme_font_size_override("font_size", UiKit.FONT_SMALL)
	_opener.set_anchors_preset(Control.PRESET_BOTTOM_RIGHT)
	_opener.grow_horizontal = Control.GROW_DIRECTION_BEGIN
	_opener.grow_vertical = Control.GROW_DIRECTION_BEGIN
	_opener.offset_right = -6
	_opener.offset_bottom = -6
	_opener.offset_left = -6
	_opener.offset_top = -6
	_opener.pressed.connect(toggle)
	add_child(_opener)
	_shade = ColorRect.new()
	_shade.visible = false
	_shade.color = Color(0, 0, 0, 0.45)
	_shade.set_anchors_preset(Control.PRESET_FULL_RECT)
	add_child(_shade)
	var centre := CenterContainer.new()
	centre.set_anchors_preset(Control.PRESET_FULL_RECT)
	_shade.add_child(centre)
	var panel := PanelContainer.new()
	panel.add_theme_stylebox_override("panel", UiKit.panel_style())
	centre.add_child(panel)
	var col := VBoxContainer.new()
	col.add_theme_constant_override("separation", 10)
	panel.add_child(col)
	col.add_child(UiKit.label("Relations", UiKit.FONT_HEAD, UiKit.accent_text()))
	_empty = UiKit.label("No other faction is in this match.", UiKit.FONT_BODY, UiKit.MUTED)
	col.add_child(_empty)
	for other: int in ORDER:
		if other == faction:
			continue
		var row := HBoxContainer.new()
		row.add_theme_constant_override("separation", 8)
		var who := UiKit.label(str(NAMES[other]), UiKit.FONT_BODY, UiKit.TEXT)
		who.custom_minimum_size.x = 110
		row.add_child(who)
		var buttons := {}
		for s: int in STANCES:
			var b := Button.new()
			b.text = str(WORDS[s]).capitalize()
			b.toggle_mode = true
			b.focus_mode = Control.FOCUS_NONE
			b.custom_minimum_size = Vector2(104, 34)
			b.pressed.connect(choose.bind(other, s))
			row.add_child(b)
			buttons[s] = b
		var their := UiKit.label("", UiKit.FONT_SMALL, UiKit.MUTED)
		their.custom_minimum_size.x = 170
		row.add_child(their)
		col.add_child(row)
		_rows[other] = {"row": row, "buttons": buttons, "their": their}
	col.add_child(UiKit.label(str(HELP.get(faction, "")), UiKit.FONT_SMALL, UiKit.MUTED))
	var done := Button.new()
	done.text = "Close  ( ` or Esc )"
	done.focus_mode = Control.FOCUS_NONE
	done.pressed.connect(close)
	col.add_child(done)


func choose(other: int, stance: int) -> void:
	_send.call({"t": "cmd", "type": "relation", "faction": other, "stance": stance})
	refresh()  # (the buttons show what the server says, not the click)


func refresh() -> void:
	var m: Dictionary = _match.call()
	var any := false
	for other: int in _rows:
		var row: Dictionary = _rows[other]
		var mine := stance_of(m, faction, other)
		(row.row as Control).visible = mine >= 0
		any = any or mine >= 0
		if mine < 0:
			continue
		for s: int in row.buttons:
			(row.buttons[s] as Button).set_pressed_no_signal(s == mine)
		var theirs := stance_of(m, other, faction)
		var l := row.their as Label
		l.text = "to you: %s" % WORDS[theirs]
		l.add_theme_color_override("font_color", Color("ff7060") if theirs == 2 else (Color("8fd68f") if theirs == 1 else UiKit.MUTED))
	_empty.visible = not any


func is_open() -> bool:
	return _shade != null and _shade.visible


func toggle() -> void:
	if is_open():
		close()
	else:
		open()


func open() -> void:
	if is_open():
		return
	_shade.visible = true
	refresh()
	opened.emit()


func close() -> void:
	if not is_open():
		return
	_shade.visible = false
	closed.emit()


func _process(_dt: float) -> void:
	if is_open():
		refresh()


# While it is open every key is its own: nothing behind it takes an order.
func _input(event: InputEvent) -> void:
	var k := event as InputEventKey
	if k == null or not k.pressed:
		return
	if is_key(k):
		if not k.echo and (is_open() or not UiKit.covered(get_tree())):  # not under the Esc help
			toggle()
		get_viewport().set_input_as_handled()
	elif is_open():
		if k.keycode == KEY_ESCAPE:
			close()
		get_viewport().set_input_as_handled()


static func is_key(k: InputEventKey) -> bool:
	return k.keycode == KEY_QUOTELEFT or k.physical_keycode == KEY_QUOTELEFT

