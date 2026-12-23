extends CanvasLayer
# How a match ended, the same card from every seat: who won and why, whether that was you, and how far each side got.
# It stands until the server starts the next match.

const SIDES := [["Sparta", "sparta", 1], ["Thebes", "thebes", 2], ["Athens", "athens", 8], ["Merchants", "merchants", 5]]  # name, key, faction
const NAMES := {1: "Sparta wins", 2: "Thebes win", 4: "The Gods win", 5: "The Merchants win", 8: "Athens wins"}
const FROM := ["deeds", "holdings", "trade", "pacts", "events"]  # schema.h KleosFrom
const GOLD := Color(1.0, 0.85, 0.4)
const RED := Color(1.0, 0.45, 0.35)

var _card: PanelContainer
var _title: Label
var _why: Label
var _rows: GridContainer
var _shown := ""  # what the card says, so it is rebuilt only when that changes


func _ready() -> void:
	layer = 19  # over the seat's HUD and the event banners, under the help page
	var center := CenterContainer.new()
	center.set_anchors_preset(Control.PRESET_FULL_RECT)
	center.mouse_filter = Control.MOUSE_FILTER_IGNORE
	add_child(center)
	_card = PanelContainer.new()
	_card.mouse_filter = Control.MOUSE_FILTER_IGNORE
	_card.visible = false
	center.add_child(_card)
	var pad := MarginContainer.new()
	for side in ["left", "right", "top", "bottom"]:
		pad.add_theme_constant_override("margin_" + side, 18)
	_card.add_child(pad)
	var col := VBoxContainer.new()
	col.add_theme_constant_override("separation", 10)
	pad.add_child(col)
	_title = _line(col, 52)
	_why = _line(col, 20)
	_rows = GridContainer.new()
	_rows.columns = 3
	_rows.add_theme_constant_override("h_separation", 16)
	col.add_child(_rows)
	_line(col, UiKit.FONT_SMALL).text = "The next match starts in a few seconds."
	Net.world_updated.connect(_refresh)


## "deeds 80 · trade 12 · events 6 (2 events won)": only what a side has.
static func breakdown(from: Array, events: int) -> String:
	var parts: PackedStringArray = []
	for k in mini(from.size(), FROM.size()):
		if int(from[k]) > 0:
			parts.append("%s %d" % [FROM[k], int(from[k])])
	var text := " · ".join(parts)
	if events > 0:
		text += "%s(%d %s won)" % ["  " if text != "" else "", events, "event" if events == 1 else "events"]
	return text


## The source most of a side's Kleos came from, "" with none.
static func biggest(from: Array) -> String:
	var best := -1
	for k in mini(from.size(), FROM.size()):
		if int(from[k]) > 0 and (best < 0 or int(from[k]) > int(from[best])):
			best = k
	return "" if best < 0 else FROM[best]


func _line(parent: Node, font_size: int) -> Label:
	var l := UiKit.label("", font_size, Color.WHITE)
	l.horizontal_alignment = HORIZONTAL_ALIGNMENT_CENTER
	parent.add_child(l)
	return l


func _refresh(_w: Variant = null) -> void:
	var m: Dictionary = Net.world.get("match", {})
	_card.visible = int(m.get("phase", 1)) == 2
	if not _card.visible:
		_shown = ""
		return
	var me := int(Net.me_faction)
	var says := "%s %d" % [str(m), me]
	if says == _shown:
		return
	_shown = says
	_card.add_theme_stylebox_override("panel", UiKit.panel_style(0.97))  # (the seat's colours, known once it has joined)
	var winner := int(m.get("winner", 0))
	var goal := int(m.get("goal", 0))
	var verdict: String = NAMES.get(winner, "A draw")
	var playing: bool = me in [1, 2, 4, 5, 8] and not Net.get_meta("argo", false)
	if playing and winner != 0:
		_title.text = "VICTORY" if winner == me else "DEFEAT"
		_title.add_theme_color_override("font_color", GOLD if winner == me else RED)
	else:
		_title.text = verdict.to_upper()
		_title.add_theme_color_override("font_color", GOLD)
	var reached := false
	for s in SIDES:
		if int(s[2]) == winner and goal > 0 and int(m.get(s[1], 0)) >= goal:
			reached = true
	var how := "first to %d Kleos" % goal if reached else ("the clock ran out" if int(m.get("left", 0)) <= 0 else "")
	_why.text = verdict + (": " + how if how != "" else "")
	var from: Array = m.get("from", [])
	var won: Array = m.get("events_won", [])
	for i in SIDES.size():
		if int(SIDES[i][2]) == winner and i < from.size() and biggest(from[i]) != "":
			_why.text += ", mostly from " + biggest(from[i])
	for c in _rows.get_children():
		_rows.remove_child(c)
		c.queue_free()
	for i in SIDES.size():
		var s: Array = SIDES[i]
		var score := int(m.get(s[1], 0))
		if score <= 0 and me != int(s[2]) and s[1] != "sparta" and s[1] != "thebes":
			continue  # a seat nobody took
		var col := GOLD if winner == int(s[2]) else Color.WHITE
		_rows.add_child(UiKit.label(str(s[0]) + (" (you)" if playing and me == int(s[2]) else ""), 20, col))
		var bar := ProgressBar.new()
		bar.custom_minimum_size = Vector2(300, 14)
		bar.size_flags_vertical = Control.SIZE_SHRINK_CENTER
		bar.show_percentage = false
		bar.max_value = maxi(goal, 1)
		bar.value = score
		_rows.add_child(bar)
		_rows.add_child(UiKit.label("%d Kleos" % score, 20, col))
		var detail := breakdown(from[i] if i < from.size() else [], int(won[i]) if i < won.size() else 0)
		if detail != "":  # a small line under the bar: where it came from
			_rows.add_child(Control.new())
			_rows.add_child(UiKit.label(detail, UiKit.FONT_SMALL, UiKit.MUTED))
			_rows.add_child(Control.new())
