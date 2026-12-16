extends CanvasLayer
# The Gods' control panel: Devotion, six power buttons (cost, cooldown), click-to-aim for the
# targeted ones. Sits on top of the RTS camera view (the Gods see the whole map).
# Mirrors game/src/gods.cpp's power table; the server is the authority on cost and cooldown.

const POWERS := [
	{"id": 1, "name": "Lame foot", "cost": 40, "aim": false, "what": "Slows the Spartan"},
	{"id": 2, "name": "Bad harvest", "cost": 60, "aim": false, "what": "Halves Thebes income"},
	{"id": 3, "name": "Market fever", "cost": 40, "aim": false, "what": "Shop prices up"},
	{"id": 4, "name": "Earthquake", "cost": 80, "aim": true, "what": "Hurts and stuns at a point"},
	{"id": 5, "name": "Summon beast", "cost": 70, "aim": true, "what": "A hostile beast at a point"},
	{"id": 6, "name": "Stillness", "cost": 60, "aim": false, "what": "Tooth fields stop sowing"},
	{"id": 7, "name": "Rouse the beasts", "cost": 50, "aim": false, "what": "Dead beasts return; every beast hunts from farther"},
	{"id": 8, "name": "Wake the Minotaur", "cost": 90, "aim": false, "what": "It returns now, stronger (needs the Labyrinth)"},
	{"id": 9, "name": "Plague", "cost": 70, "aim": false, "what": "Every Theban unit loses a quarter of its health"},
	{"id": 10, "name": "Seal the shrines", "cost": 50, "aim": false, "what": "Every shrine rests for a minute"},
	{"id": 11, "name": "Smite", "cost": 60, "aim": true, "what": "A bolt lands at the point after a short warning"},
	{"id": 12, "name": "Send a Daimon", "cost": 40, "aim": true, "what": "A divine unit that heals the wounded around it (either side), restores its aura at shrines; the Spartan can kill it"},
]

var view
var armed := 0  # id of a targeted power waiting for a click, else 0
var devotion_label: Label
var curse_label: Label
var hint_label: Label
var _src_button: Button
var _age := 0.0
var sources_label: Label
const FOLLOWER_RATE := 0.03  # Devotion per second per living Theban unit (GodConfig.per_follower_per_s)
var buttons := {}
var _toast := 0.0

func _ready() -> void:
	layer = 11
	var panel := PanelContainer.new()
	panel.add_theme_stylebox_override("panel", UiKit.panel_style())
	panel.set_anchors_preset(Control.PRESET_BOTTOM_RIGHT)  # the minimap keeps the bottom left, like in the Thebes view
	panel.grow_horizontal = Control.GROW_DIRECTION_BEGIN
	panel.grow_vertical = Control.GROW_DIRECTION_BEGIN
	panel.offset_right = -12
	panel.offset_bottom = -28
	add_child(panel)
	add_child(UiKit.hint_line(Net.FACTION_GODS))
	var col := VBoxContainer.new()
	panel.add_child(col)
	devotion_label = _label("", 1, Color.WHITE)  # (the top bar shows Devotion)
	curse_label = _label("", 14, Color(1, 0.6, 0.5))
	col.add_child(curse_label)
	for p in POWERS:
		var b := Button.new()
		b.custom_minimum_size = Vector2(320, 26)
		b.pressed.connect(_pick.bind(int(p.id)))
		b.tooltip_text = str(p.what)
		col.add_child(b)
		buttons[int(p.id)] = b
	hint_label = _label("Stall the match: if the clock runs out, the Gods win.", UiKit.FONT_SMALL, UiKit.MUTED)
	hint_label.autowrap_mode = TextServer.AUTOWRAP_WORD_SMART
	hint_label.custom_minimum_size = Vector2(320, 0)
	col.add_child(hint_label)
	sources_label = _label("", UiKit.FONT_SMALL, UiKit.GOLD_TEXT)
	sources_label.autowrap_mode = TextServer.AUTOWRAP_WORD_SMART
	sources_label.custom_minimum_size = Vector2(320, 0)
	col.add_child(sources_label)
	sources_label.visible = false  # the long list hides behind V (it was a wall of text)
	var src_btn := Button.new()
	src_btn.text = "V  Where Devotion comes from"
	src_btn.toggle_mode = true
	src_btn.toggled.connect(func(on: bool) -> void: sources_label.visible = on)
	col.add_child(src_btn)
	_src_button = src_btn
	hint_label.visible = true

func _label(t: String, size: int, c: Color) -> Label:
	var l := Label.new()
	l.text = t
	l.add_theme_font_size_override("font_size", size)
	l.add_theme_color_override("font_color", c)
	return l

func _process(dt: float) -> void:
	if view == null:
		return
	_age += dt
	hint_label.visible = _age < 20.0  # the one-line goal fades
	var me: Dictionary = view.me()
	var followers := followers_now()
	sources_label.text = "DEVOTION comes from:\n- Thebes' followers: +%.2f/s each (%d alive now: +%.2f/s)\n- Every unit raised +2, every unit lost -4\n- Half of what the Spartan earns at shrines, beasts, the relic, the riddle, the Minotaur\n- The Spartan dying: +15\n- A quarter of every shop sale" % [FOLLOWER_RATE, followers, followers * FOLLOWER_RATE]
	if followers == 0:
		sources_label.text += "\nNo followers yet: Thebes has no units, so only the Spartan's deeds pay (needs a Spartan and a Theban player or bot)."
	var dev := int(me.get("devotion", 0))
	var cd: Array = me.get("cd", [])
	for p in POWERS:
		var left := int(cd[int(p.id) - 1]) if cd.size() >= int(p.id) else 0
		var b: Button = buttons[int(p.id)]
		var txt := "%d  %s  (%d)" % [int(p.id), p.name, int(p.cost)]
		if left > 0:
			txt += "  %ds" % left
		if armed == int(p.id):
			txt = "> " + txt + "  click the map"
		b.text = txt
		b.disabled = left > 0 or dev < int(p.cost)
	var cur: Dictionary = view._world.get("curses", {}) if view._world is Dictionary else {}
	var parts := []
	if float(cur.get("lame", 0)) > 0: parts.append("Spartan lame %ds" % ceili(float(cur.lame)))
	if float(cur.get("harvest", 0)) > 0: parts.append("bad harvest %ds" % ceili(float(cur.harvest)))
	if int(cur.get("market", 0)) > 0: parts.append("market fever %ds" % int(cur.market))
	if int(cur.get("stillness", 0)) > 0: parts.append("stillness %ds" % int(cur.stillness))
	curse_label.text = "Active: " + ", ".join(parts) if not parts.is_empty() else ""
	if _toast > 0:
		_toast -= dt
		if _toast <= 0:
			hint_label.text = "Stall the match: if the clock runs out, the Gods win."

func _pick(id: int) -> void:
	var info: Dictionary = POWERS[id - 1]
	if bool(info.aim):
		armed = 0 if armed == id else id
		return
	armed = 0
	_cast(id, Vector2.ZERO)

func _cast(id: int, at: Vector2) -> void:
	if view.net == null:
		return
	view.net.send_command({"t": "cmd", "type": "power", "id": id, "x": at.x, "y": at.y})
	view.hud.toast("%s!" % POWERS[id - 1].name)

## Called by the view for a left click; true if the click was used to aim a power.
func consume_click(screen: Vector2) -> bool:
	if armed == 0:
		return false
	var g = view.ground_point(screen)
	if g != null:
		_cast(armed, Vector2(g.x, g.z))
	armed = 0
	return true

func key(code: int) -> bool:
	if code == KEY_V:
		_src_button.button_pressed = not _src_button.button_pressed
		return true
	var id := 0
	if code >= KEY_1 and code <= KEY_9:
		id = code - KEY_0
	elif code == KEY_0:
		id = 10
	elif code == KEY_MINUS:
		id = 11
	elif code == KEY_EQUAL:
		id = 12
	if id > 0:
		_pick(id)
		return true
	if code == KEY_ESCAPE and armed != 0:
		armed = 0
		return true
	return false

## Living Theban units: the Gods' followers.
func followers_now() -> int:
	var n := 0
	var w = view._world
	if w is Dictionary:
		for u in w.get("units", []):
			if int(u[3]) > 0:
				n += 1
	return n
