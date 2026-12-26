extends CanvasLayer
# How a match ended, the same card from every seat: who won and why, whether that was you, and how far each side got.
# It stands until the server starts the next match, or the player goes to the menu by its button. A second card
# says when the server is gone (the host closed the game, or the connection dropped), with the same way to the menu.

const SIDES := [["Sparta", "sparta", 1], ["Thebes", "thebes", 2], ["Athens", "athens", 8], ["Corinth", "merchants", 5]]  # name, key, faction
const NAMES := {1: "Sparta wins", 2: "Thebes win", 5: "Corinth wins", 8: "Athens wins"}
const FROM := ["deeds", "holdings", "trade", "pacts", "events"]  # schema.h KleosFrom
const GOLD := Color(1.0, 0.85, 0.4)
const RED := Color(1.0, 0.45, 0.35)
const RESULT_SECS := 10.0  # game_server.h result_screen_seconds
const CUT_OFF := {"host_closed": ["The host closed the game", "If they host again, you will rejoin by yourself."],
	"lost": ["Lost the server", "Reconnecting..."]}

signal cover_changed(up: bool)  # a card with buttons came up or went: a seat that locks the mouse lets it go

var _card: PanelContainer
var _title: Label
var _why: Label
var _rows: GridContainer
var _shown := ""  # what the card says, so it is rebuilt only when that changes
var _next: Label
var _log_line: Label  # debug (play.bat -Debug): where this match's Kleos log went
var _next_at := 0  # when the next match is due (ms), by this screen's count
var _link: PanelContainer
var _link_title: Label
var _link_line: Label
var _up := false


func _ready() -> void:
	layer = 19  # over the seat's HUD and the event banners, under the help page
	_card = _panel()
	var col := _column(_card)
	_title = _line(col, 52)
	_why = _line(col, 20)
	_rows = GridContainer.new()
	_rows.columns = 3
	_rows.add_theme_constant_override("h_separation", 16)
	col.add_child(_rows)
	_next = _line(col, UiKit.FONT_SMALL)
	_log_line = Label.new()  # (a plain one: UiKit's colours "kleos" wherever it reads it, the file's name included)
	_log_line.add_theme_font_size_override("font_size", UiKit.FONT_SMALL)
	_log_line.horizontal_alignment = HORIZONTAL_ALIGNMENT_CENTER
	col.add_child(_log_line)
	_log_line.visible = false
	_button(col, "Menu (change side or quit)")
	_link = _panel()
	col = _column(_link)
	_link_title = _line(col, 30)
	_link_line = _line(col, 18)
	_button(col, "Quit to menu")
	Net.world_updated.connect(_refresh)
	Net.status_changed.connect(_on_status)
	Net.new_match.connect(func() -> void:  # no world comes to the menu to take the cards down
		_card.visible = false
		_shown = ""
		if Net.in_menu:
			_link.visible = false
		_cover())


func is_up() -> bool:
	return _up


func _panel() -> PanelContainer:
	var center := CenterContainer.new()
	center.set_anchors_preset(Control.PRESET_FULL_RECT)
	center.mouse_filter = Control.MOUSE_FILTER_IGNORE
	add_child(center)
	var panel := PanelContainer.new()
	panel.visible = false
	center.add_child(panel)
	return panel


func _column(panel: PanelContainer) -> VBoxContainer:
	var pad := MarginContainer.new()
	for side in ["left", "right", "top", "bottom"]:
		pad.add_theme_constant_override("margin_" + side, 18)
	panel.add_child(pad)
	var col := VBoxContainer.new()
	col.add_theme_constant_override("separation", 10)
	pad.add_child(col)
	return col


## The menu is where a side is chosen and where the game is quit; leaving for it keeps the server running.
func _button(parent: Node, words: String) -> void:
	var b := Button.new()
	b.text = words
	b.custom_minimum_size = Vector2(200, 44)
	b.size_flags_horizontal = Control.SIZE_SHRINK_CENTER
	b.focus_mode = Control.FOCUS_NONE  # Space and Enter stay the game's
	b.pressed.connect(_to_menu)
	parent.add_child(b)


func _to_menu() -> void:
	Input.mouse_mode = Input.MOUSE_MODE_VISIBLE
	get_tree().change_scene_to_file("res://scenes/main.tscn")  # (the menu gives up the seat, and new_match takes the cards down)


## The seat's colours (known once it has joined), the buttons in them so that they read as buttons.
func _dress(panel: PanelContainer) -> void:
	panel.add_theme_stylebox_override("panel", UiKit.panel_style(0.97))
	var pal := UiKit.pal()
	for b in panel.find_children("*", "Button", true, false):
		b.add_theme_stylebox_override("normal", UiKit._button_box(pal.button, pal.border, int(pal.radius)))
		b.add_theme_stylebox_override("hover", UiKit._button_box((pal.button as Color).lightened(0.2), pal.border, int(pal.radius)))


func _cover() -> void:
	var up := _card.visible or _link.visible
	if up != _up:
		_up = up
		cover_changed.emit(up)


func _on_status(status: Dictionary) -> void:
	var problem := str(status.get("problem", ""))
	var cut: bool = CUT_OFF.has(problem) and not Net.in_menu and not Net.fake
	_link.visible = cut
	if cut:
		_card.visible = false  # nothing is coming to follow the result
		_shown = ""
		_dress(_link)
		_link_title.text = CUT_OFF[problem][0]
		_link_line.text = CUT_OFF[problem][1]
	_cover()


func _process(_dt: float) -> void:
	if not _card.visible:
		return
	var left := ceili((_next_at - Time.get_ticks_msec()) / 1000.0)
	_next.text = "The next match starts in %d s" % left if left > 0 else "The next match is starting..."
	if not _log_line.visible and left <= RESULT_SECS - 1:  # (a second's grace for the server to write it)
		var said := kleos_log_line(str((Net.get_meta("args", {}) as Dictionary).get("kleos-logs", "")))
		_log_line.text = said
		_log_line.visible = said != ""


## The newest log in `dir` (their names are date and time, so the last by name), "" when not debugging.
static func kleos_log_line(dir: String) -> String:
	if dir == "":
		return ""
	var newest := ""
	for f in DirAccess.get_files_at(dir):
		if f.begins_with("kleos_") and f.ends_with(".txt") and f > newest:
			newest = f
	return "" if newest == "" else "Debug log saved: " + dir.path_join(newest)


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
	var over := int(m.get("phase", 1)) == 2 and not _link.visible
	if over and not _card.visible:
		_next_at = Time.get_ticks_msec() + int(RESULT_SECS * 1000.0)
	_card.visible = over
	_cover()
	if not over:
		_shown = ""
		_log_line.visible = false
		return
	var me := int(Net.me_faction)
	var says := "%s %d" % [str(m), me]
	if says == _shown:
		return
	_shown = says
	_dress(_card)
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
