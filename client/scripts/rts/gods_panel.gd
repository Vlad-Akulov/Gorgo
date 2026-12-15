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
]

var view
var armed := 0  # id of a targeted power waiting for a click, else 0
var devotion_label: Label
var curse_label: Label
var hint_label: Label
var buttons := {}
var _toast := 0.0

func _ready() -> void:
	layer = 11
	var panel := PanelContainer.new()
	var st := StyleBoxFlat.new()
	st.bg_color = Color(0.1, 0.07, 0.16, 0.9)
	st.border_color = Color(0.95, 0.85, 0.45)
	st.set_border_width_all(2)
	st.set_corner_radius_all(6)
	st.set_content_margin_all(8)
	panel.add_theme_stylebox_override("panel", st)
	panel.set_anchors_preset(Control.PRESET_BOTTOM_LEFT)
	panel.position = Vector2(12, -330)
	add_child(panel)
	var col := VBoxContainer.new()
	panel.add_child(col)
	devotion_label = _label("Devotion 0", 24, Color(0.98, 0.9, 0.5))
	col.add_child(devotion_label)
	curse_label = _label("", 14, Color(1, 0.6, 0.5))
	col.add_child(curse_label)
	for p in POWERS:
		var b := Button.new()
		b.custom_minimum_size = Vector2(300, 30)
		b.pressed.connect(_pick.bind(int(p.id)))
		b.tooltip_text = str(p.what)
		col.add_child(b)
		buttons[int(p.id)] = b
	hint_label = _label("Keys 1-6. Stall the match: if the clock runs out, the Gods win.", 13, Color(0.8, 0.8, 0.9))
	hint_label.autowrap_mode = TextServer.AUTOWRAP_WORD_SMART
	hint_label.custom_minimum_size = Vector2(300, 0)
	col.add_child(hint_label)

func _label(t: String, size: int, c: Color) -> Label:
	var l := Label.new()
	l.text = t
	l.add_theme_font_size_override("font_size", size)
	l.add_theme_color_override("font_color", c)
	return l

func _process(dt: float) -> void:
	if view == null:
		return
	var me: Dictionary = view.me()
	var dev := int(me.get("devotion", 0))
	devotion_label.text = "Devotion  %d" % dev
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
			hint_label.text = "Keys 1-6. Stall the match: if the clock runs out, the Gods win."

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
	if code >= KEY_1 and code <= KEY_6:
		_pick(code - KEY_0)
		return true
	if code == KEY_ESCAPE and armed != 0:
		armed = 0
		return true
	return false
