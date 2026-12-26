extends Control
## Start screen. Command line (after `--`):
##   --fake             play a synthetic world, no server
##   --view=fps|rts|gods|merchants|spectate  skip the menu
##   --faction=1|2|5|8  seat to ask for (1 Sparta, 2 Thebes, 5 the Merchants, 8 Athens)
##   --shot=PATH        (fps view) save a screenshot after a moment and quit
##   --script-input     (fps view) drive the hero with scripted input, for screenshots

const FPS_SCENE := "res://scenes/fps/fps_view.tscn"
const RTS_SCENE := "res://scenes/rts/rts_view.tscn"
const POCKET_SCENE := "res://scenes/pocket/pocket_view.tscn"  # --view=pocket: the Argo pocket of a server started with --pocket-demo

var _args := {}


func _ready() -> void:
	for a in OS.get_cmdline_user_args():
		var kv := a.lstrip("-").split("=", true, 1)
		_args[kv[0]] = kv[1] if kv.size() > 1 else "1"
	Net.set_meta("args", _args)
	if _args.has("view"):
		_start(str(_args["view"]), _args.has("fake"))
		return
	Input.mouse_mode = Input.MOUSE_MODE_VISIBLE
	if Net.been_playing():  # out of a match: back to the choice of side
		_page = "sides"
	Net.start_lobby()
	get_viewport().size_changed.connect(_fit_columns)
	Net.seats_changed.connect(_on_seats)
	Net.status_changed.connect(_on_status)
	if _page == "":  # started to join someone (play --join): straight to the sides
		_page = "sides" if _args.has("join") else "title"
	_show(_page)


# One card per seat: [palette seat id for its colours, title, blurb, view to start, offline demo?]. Adding a seat is one row.
const MENU_SEATS := [
	[1, "Sparta: the hero", "First-person raids for glory. Needs the cities to buy what you hunt.", "fps", false],
	[2, "Thebes: the Sown Men", "Strategy army. Needs Athens for Arms, Sparta for pelts and adamantium.", "rts", false],
	[5, "Corinth", "Prices, cargo, caravans. Needs Sparta and the cities to buy and sell.", "merchants", false],
	[8, "Athens: the City League", "Farm and forge to win on trade. Needs Thebes to buy, Sparta for pelts.", "athens", false],
	[6, "Spectate", "No seat: the bots play and you see everything, with a free camera.", "spectate", false],
	[0, "Demo: Sparta, no server", "Try the Spartan offline against a scripted world.", "fps", true],
]

const DEFAULT_PORT := 7000
const JOIN_FILE := "user://join_address.txt"  # the last address joined, so it is typed once

static var _page := ""  # "title", "join" or "sides"; kept, so leaving a match comes back to the side choice

var _grid: GridContainer
var _address: LineEdit
var _seat_rows := {}  # faction -> [status label, Play button]
var _server_line: Label
var _have_seats := false
var _seats := {}


## The menu's three pages: the title (host, join), the address to join, and the choice of side. Each fits the window.
func _show(page: String) -> void:
	_page = page
	for child in get_children():
		child.queue_free()
	_grid = null
	_server_line = null
	_address = null
	_seat_rows.clear()
	var bg := ColorRect.new()
	bg.color = Color(0.05, 0.04, 0.08)
	bg.set_anchors_preset(Control.PRESET_FULL_RECT)
	add_child(bg)
	var margin := MarginContainer.new()
	margin.set_anchors_preset(Control.PRESET_FULL_RECT)
	for side in ["left", "right", "top", "bottom"]:
		margin.add_theme_constant_override("margin_" + side, 14)
	add_child(margin)
	var root := VBoxContainer.new()
	root.add_theme_constant_override("separation", 4)
	margin.add_child(root)
	var title := UiKit.label("GORGO", 40, UiKit.accent_text())
	title.horizontal_alignment = HORIZONTAL_ALIGNMENT_CENTER
	root.add_child(title)
	var sub := UiKit.label("one world, many ways to play it", UiKit.FONT_BODY, UiKit.MUTED)
	sub.horizontal_alignment = HORIZONTAL_ALIGNMENT_CENTER
	root.add_child(sub)
	match page:
		"title":
			_title_page(root)
		"join":
			_join_page(root)
		_:
			_sides_page(root)


## A column in the middle of the screen, for the pages that are a few choices.
func _middle(root: Control) -> VBoxContainer:
	var center := CenterContainer.new()
	center.size_flags_vertical = Control.SIZE_EXPAND_FILL
	root.add_child(center)
	var col := VBoxContainer.new()
	col.custom_minimum_size = Vector2(340, 0)
	col.add_theme_constant_override("separation", 10)
	center.add_child(col)
	return col


func _button(row: Control, text: String, act: Callable, size := Vector2(120, 36)) -> Button:
	var b := Button.new()
	b.text = text
	b.custom_minimum_size = size
	b.pressed.connect(act)
	row.add_child(b)
	return b


func _title_page(root: Control) -> void:
	var col := _middle(root)
	var big := Vector2(340, 52)
	var host := _button(col, "Host game", _host, big)
	if _args.has("join"):  # started without a server of its own
		host.disabled = true
		col.add_child(_note("To host, start the game without -Join."))
	_button(col, "Join game", _show.bind("join"), big)
	_button(col, "Settings", func() -> void: SettingsPanel.open(get_tree()), big)
	_button(col, "Quit", func() -> void: get_tree().quit(), big)


func _join_page(root: Control) -> void:
	var col := _middle(root)
	col.add_child(UiKit.label("Host's address", UiKit.FONT_HEAD, UiKit.accent_text()))
	_address = LineEdit.new()
	_address.placeholder_text = "for example 192.168.1.20"
	_address.text = str(_args.get("join", FileAccess.get_file_as_string(JOIN_FILE) if FileAccess.file_exists(JOIN_FILE) else ""))
	_address.custom_minimum_size = Vector2(340, 40)
	_address.text_submitted.connect(func(_t: String) -> void: _join())
	col.add_child(_address)
	_server_line = _note("The host sees it above their choice of side.")
	col.add_child(_server_line)
	_button(col, "Join", _join, Vector2(340, 44))
	_button(col, "Back", _show.bind("title"), Vector2(340, 36))
	_address.grab_focus.call_deferred()


func _note(text: String) -> Label:
	var l := UiKit.label(text, UiKit.FONT_SMALL, UiKit.MUTED)
	l.horizontal_alignment = HORIZONTAL_ALIGNMENT_CENTER
	l.autowrap_mode = TextServer.AUTOWRAP_WORD_SMART
	l.custom_minimum_size = Vector2(340, 0)
	return l


func _host() -> void:
	Net.use_server("127.0.0.1:%d" % int(_args.get("host-port", DEFAULT_PORT)))
	_have_seats = false
	_show("sides")


## "IP", "IP:PORT" or a computer's name, as the bridge wants it ("IP:PORT"); "" if it is none of these.
static func server_address(typed: String) -> String:
	var parts := typed.strip_edges().split(":")
	if parts.size() > 2 or parts[0] == "":
		return ""
	var port := DEFAULT_PORT
	if parts.size() == 2:
		if not parts[1].is_valid_int() or int(parts[1]) < 1 or int(parts[1]) > 65535:
			return ""
		port = int(parts[1])
	var ip := parts[0]
	if not ip.is_valid_ip_address():
		ip = IP.resolve_hostname(ip, IP.TYPE_IPV4) if not ip.replace(".", "").is_valid_int() else ""  # (not a mistyped IP)
	return "%s:%d" % [ip, port] if ip != "" else ""


func _join() -> void:
	var addr := server_address(_address.text)
	if addr == "":
		_server_line.text = "That is not an address. Type the numbers the host sees, such as 192.168.1.20."
		return
	var file := FileAccess.open(JOIN_FILE, FileAccess.WRITE)
	if file != null:
		file.store_string(_address.text.strip_edges())
	Net.use_server(addr)
	_have_seats = false
	_show("sides")


## Who is hosting, for the top of the side choice.
func _whose_game() -> String:
	if Net.server_addr != "" and not Net.server_addr.begins_with("127.0.0.1:"):
		return "Joining %s" % Net.server_addr.trim_suffix(":%d" % DEFAULT_PORT)
	if _args.has("join"):
		return "Joining %s" % str(_args["join"])
	var at := str(_args.get("hosting", ""))
	return "You are hosting. Friends join at %s" % at.replace(",", " or ") if at.contains(".") else "Your own game"


func _sides_page(root: Control) -> void:
	var whose := UiKit.label(_whose_game(), UiKit.FONT_BODY, UiKit.accent_text())
	whose.horizontal_alignment = HORIZONTAL_ALIGNMENT_CENTER
	root.add_child(whose)
	_server_line = UiKit.label("", UiKit.FONT_SMALL, UiKit.MUTED)
	_server_line.horizontal_alignment = HORIZONTAL_ALIGNMENT_CENTER
	root.add_child(_server_line)
	var scroll := ScrollContainer.new()
	scroll.size_flags_vertical = Control.SIZE_EXPAND_FILL
	scroll.horizontal_scroll_mode = ScrollContainer.SCROLL_MODE_DISABLED
	root.add_child(scroll)
	_grid = GridContainer.new()
	_grid.size_flags_horizontal = Control.SIZE_EXPAND_FILL
	_grid.add_theme_constant_override("h_separation", 14)
	_grid.add_theme_constant_override("v_separation", 8)
	scroll.add_child(_grid)
	for row in MENU_SEATS:
		_grid.add_child(_card(int(row[0]), str(row[1]), str(row[2]), str(row[3]), bool(row[4])))
	var foot := HBoxContainer.new()
	foot.add_theme_constant_override("separation", 20)
	root.add_child(foot)
	_button(foot, "Back", _show.bind("title"))
	var hint := UiKit.label("Esc opens the help for your seat once you are in a match.", UiKit.FONT_SMALL, UiKit.MUTED)
	hint.size_flags_horizontal = Control.SIZE_EXPAND_FILL
	foot.add_child(hint)
	_button(foot, "Settings", func() -> void: SettingsPanel.open(get_tree()))
	_button(foot, "Quit", func() -> void: get_tree().quit())
	_fit_columns()
	if _have_seats:
		_on_seats(_seats)
	else:
		_on_status(Net.status)


func _fit_columns() -> void:
	if _grid != null:
		_grid.columns = 2 if get_viewport().get_visible_rect().size.x >= 860.0 else 1


## A seat card in that seat's own colours: name, blurb, a Play button.
func _card(seat: int, title: String, blurb: String, view: String, fake: bool) -> Control:
	var pal: Dictionary = UiKit.PALETTES.get(seat, UiKit.PALETTES[0])
	var card := PanelContainer.new()
	card.size_flags_horizontal = Control.SIZE_EXPAND_FILL
	card.custom_minimum_size = Vector2(380, 0)
	var sb := StyleBoxFlat.new()
	sb.bg_color = pal.bg
	sb.border_color = pal.border
	sb.set_border_width_all(int(pal.width))
	sb.set_corner_radius_all(int(pal.radius))
	sb.set_content_margin_all(8)
	card.add_theme_stylebox_override("panel", sb)
	var col := VBoxContainer.new()
	col.add_theme_constant_override("separation", 3)
	card.add_child(col)
	col.add_child(UiKit.label(title, UiKit.FONT_HEAD, pal.text))
	var desc := UiKit.label(blurb, UiKit.FONT_SMALL, UiKit.MUTED)
	desc.autowrap_mode = TextServer.AUTOWRAP_WORD_SMART
	desc.size_flags_vertical = Control.SIZE_EXPAND_FILL
	desc.custom_minimum_size = Vector2(0, 32)
	col.add_child(desc)
	var b := Button.new()
	b.text = "Play"
	b.custom_minimum_size = Vector2(0, 30)
	var btn: Color = pal.button
	b.add_theme_stylebox_override("normal", UiKit._button_box(btn, (pal.border as Color).darkened(0.3), int(pal.radius)))
	b.add_theme_stylebox_override("hover", UiKit._button_box(btn.lightened(0.2), pal.border, int(pal.radius)))
	b.add_theme_stylebox_override("pressed", UiKit._button_box(btn.lightened(0.35), pal.text, int(pal.radius)))
	b.pressed.connect(func() -> void: _start(view, fake))
	var foot := HBoxContainer.new()
	var state := UiKit.label("", UiKit.FONT_SMALL, UiKit.MUTED)
	state.custom_minimum_size = Vector2(190, 0)
	foot.add_child(state)
	b.size_flags_horizontal = Control.SIZE_EXPAND_FILL
	foot.add_child(b)
	col.add_child(foot)
	if not fake and view != "spectate":
		_seat_rows[_faction_for(view)] = [state, b]
	return card


func _on_seats(seats: Dictionary) -> void:
	_have_seats = true
	_seats = seats
	if _grid == null:
		return
	_server_line.text = "Server found. Pick a seat."
	for faction in _seat_rows:
		var label: Label = _seat_rows[faction][0]
		var button: Button = _seat_rows[faction][1]
		var held := str(seats.get(str(faction), ""))
		label.text = {"bot": "Open (a bot plays it)", "player": "Taken by a player", "held": "Held for a lost player"}.get(held, "")
		label.add_theme_color_override("font_color", Color(0.6, 0.9, 0.6) if held == "bot" else Color(1.0, 0.7, 0.4))
		button.disabled = held == "player"  # a held seat stays open to try: it may be yours


func _on_status(_s: Dictionary) -> void:
	var fine: bool = Net.status.get("problem", null) == null and int(Net.status.get("v", 0)) == Net.BRIDGE_VERSION
	if _have_seats and fine:
		return
	_have_seats = false
	if _grid == null:
		return
	var why := Net.link_text("")
	if why == "" or why.begins_with("Connecting"):
		why = "Looking for the server..."
	_server_line.text = why
	for faction in _seat_rows:  # nothing known: offer every seat
		(_seat_rows[faction][0] as Label).text = ""
		(_seat_rows[faction][1] as Button).disabled = false


func _start(view: String, fake: bool) -> void:
	var scene := FPS_SCENE if view == "fps" else (POCKET_SCENE if view == "pocket" else RTS_SCENE)
	var faction := _faction_for(view)
	if _args.has("faction"):
		faction = int(_args["faction"])
	if not ResourceLoader.exists(scene):
		push_warning("%s is not available yet" % scene)
		return
	Net.set_meta("pocket_real", view == "pocket" and not fake)
	Net.set_meta("argo", view == "pocket")  # for the screens that advise or rank seats out in the world
	if fake:
		Net.use_fake_world(str(_args.get("replay", "")), faction)
	else:
		Net.start_real(faction)
	if view == "pocket":
		UiKit.set_seat(get_tree().root, 3)   # the Argo seat has its own look
	get_tree().change_scene_to_file.call_deferred(scene)


static func _faction_for(view: String) -> int:
	return int({"thebes": Net.FACTION_THEBES, "rts": Net.FACTION_THEBES, "merchants": Net.FACTION_MERCHANTS,
		"spectate": Net.FACTION_SPECTATOR, "athens": Net.FACTION_ATHENS, "pocket": Net.FACTION_ARGO}.get(view, Net.FACTION_SPARTA))
