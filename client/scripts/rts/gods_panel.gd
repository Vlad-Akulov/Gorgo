extends CanvasLayer
# The Gods' control panel: Devotion, six power buttons (cost, cooldown), click-to-aim for the
# targeted ones. Sits on top of the RTS camera view (the Gods see the whole map).
# Mirrors game/src/gods.cpp's power table; the server is the authority on cost and cooldown.

const POWERS := [
	{"id": 1, "name": "Lame foot", "cost": 40, "aim": false, "what": "Slows every fighter and beast on the map"},
	{"id": 2, "name": "Bad harvest", "cost": 60, "aim": false, "what": "Halves what every side earns"},
	{"id": 3, "name": "Market fever", "cost": 40, "aim": false, "what": "Shop prices up"},
	{"id": 4, "name": "Earthquake", "cost": 80, "aim": true, "what": "Hurts and stuns at a point"},
	{"id": 5, "name": "Summon beast", "cost": 70, "aim": true, "what": "A hostile beast at a point"},
	{"id": 6, "name": "Stillness", "cost": 60, "aim": false, "what": "Nothing is raised, forged, sailed or recharged for a while"},
	{"id": 7, "name": "Rouse the beasts", "cost": 50, "aim": false, "what": "Dead beasts return; every beast hunts from farther"},
	{"id": 8, "name": "Wake the Minotaur", "cost": 90, "aim": false, "what": "It returns now, stronger (needs the Labyrinth)"},
	{"id": 9, "name": "Plague", "cost": 70, "aim": false, "what": "Every fighter and beast loses a quarter of its health"},
	{"id": 10, "name": "Seal the shrines", "cost": 50, "aim": false, "what": "Every shrine rests for a minute"},
	{"id": 11, "name": "Smite", "cost": 120, "aim": true, "what": "A thunderbolt kills everything in the marked circle 2.5 s after you cast"},
	{"id": 15, "name": "Giant: crush", "cost": 200, "aim": true, "what": "Late game (6 min in): a giant tramples whatever it finds for 30 s"},
	{"id": 16, "name": "Giant: hunt", "cost": 220, "aim": true, "what": "Late game (6 min in): a giant hunts whoever stands nearest your mark, then more of their side, for 30 s"},
	{"id": 19, "name": "Raise a crag", "cost": 60, "aim": true, "what": "A mountain bursts up on one tile and stays for the match"},
	{"id": 20, "name": "Loose a river", "cost": 100, "aim": true, "what": "Water runs from the nearest shore to the point and stays"},
	{"id": 21, "name": "Cleave a pass", "cost": 80, "aim": true, "what": "Aim at a mountain: a way opens through it"},
	{"id": 22, "name": "Turn the Labyrinth", "cost": 70, "aim": false, "what": "Shuts the runner in the room they are in for 10 s, or moves the hallways around them"},
	{"id": 23, "name": "Cast below", "cost": 140, "aim": true, "what": "4 s after you mark it, whoever is in the circle (any side, the Spartan too) falls into the Labyrinth"},
	{"id": 17, "name": "Whisper: guide", "cost": 25, "aim": false, "what": "A chime in the Labyrinth that points the runner at the nearest goal"},
	{"id": 18, "name": "Whisper: mislead", "cost": 25, "aim": false, "what": "The very same chime, pointing at the Minotaur, who hears it too"},
	{"id": 12, "name": "Send a Daimon", "cost": 40, "aim": true, "what": "A divine unit that heals the wounded around it (either side), restores its aura at shrines; the Spartan can kill it"},
]

## The server only says "invalid"; these say what the three shaping powers need (terraform.cpp).
const REFUSALS := {
	19: "No crag there: it needs open ground, clear of buildings, and must not cut anyone off",
	20: "No river there: aim near water, clear of buildings, and cut nobody off",
	21: "No pass there: aim at a thin ridge with open ground on both sides",
}

var _last_cast := 0
var _last_cast_at := -10000

const SEATS := [[Net.FACTION_SPARTA, "Spartan"], [Net.FACTION_THEBES, "Thebes"], [Net.FACTION_ATHENS, "Athens"], [Net.FACTION_MERCHANTS, "Merchants"]]
var _deal_status: Label  # every seat's pacts, down the left: who is near a boon is whom to hinder
var _deal_box: PanelContainer
var _deal_buttons := {}   # pact id -> button; one seat's pacts show at a time
var _seat_tabs := {}      # faction -> button
var _deal_seat: int = Net.FACTION_SPARTA
var view
var _below: MazeMapHud  # the Gods see under the ground too: the Labyrinth, while a runner is in it
var selected_daimon := 0        # id of the Daimon the Gods picked (click one), 0 = none
var daimons := {}               # id -> {pos, hp, aura, mask}, refreshed from the world every frame
var _daimon_box: PanelContainer
var _daimon_title: Label
var _mask_buttons := []
var armed := 0  # id of a targeted power waiting for a click, else 0
var devotion_label: Label
var curse_label: Label
var hint_label: Label
var _src_button: Button
var _age := 0.0
var sources_label: Label
const FOLLOWER_RATE := 0.03  # Devotion per second per living Theban unit (GodConfig.per_follower_per_s)
const PRAYERS_MIN := 0.6     # ... and the least they pray while anyone is alive (GodConfig.prayers_min_per_s)
const GIANT_AFTER_S := 360   # no Giant before this much of the match (GodConfig.giant_after_s)
var buttons := {}
const KEY_OF := {1: "1", 2: "2", 3: "3", 4: "4", 5: "5", 6: "6", 7: "7", 8: "8", 9: "9", 10: "0", 11: "-", 12: "="}  # the rest are click only
var _toast := 0.0

func _ready() -> void:
	layer = 11
	var panel := PanelContainer.new()
	panel.add_theme_stylebox_override("panel", UiKit.panel_style())
	panel.name = "SidePanel"  # the HUD keeps its messages clear of it
	panel.set_anchors_preset(Control.PRESET_BOTTOM_RIGHT)  # the minimap keeps the bottom left, like in the Thebes view
	panel.grow_horizontal = Control.GROW_DIRECTION_BEGIN
	panel.grow_vertical = Control.GROW_DIRECTION_BEGIN
	panel.offset_right = -12
	panel.offset_bottom = -28
	add_child(panel)
	add_child(UiKit.hint_line(Net.FACTION_GODS))
	_below = MazeMapHud.new()
	add_child(_below)
	_below.set_anchors_and_offsets_preset(Control.PRESET_TOP_LEFT)
	_below.position = Vector2(12, 90)
	var col := VBoxContainer.new()
	panel.add_child(col)
	devotion_label = _label("", 1, Color.WHITE)  # (the top bar shows Devotion)
	curse_label = _label("", 14, Color(1, 0.6, 0.5))
	col.add_child(curse_label)
	var grid := GridContainer.new()  # two columns: sixteen powers in one ran up over the top bar and hid the clock
	grid.columns = 2
	col.add_child(grid)
	for p in POWERS:
		var b := Button.new()
		b.custom_minimum_size = Vector2(250, 26)
		b.alignment = HORIZONTAL_ALIGNMENT_LEFT
		b.pressed.connect(_pick.bind(int(p.id)))
		b.tooltip_text = str(p.what)
		grid.add_child(b)
		buttons[int(p.id)] = b
	col.add_child(_label("PACTS  (30 Devotion; back if passed. You gain when one is taken and done)", UiKit.FONT_SMALL, UiKit.accent_text()))
	var tabs := HBoxContainer.new()
	col.add_child(tabs)
	for seat in SEATS:
		var tb := Button.new()
		tb.toggle_mode = true
		tb.text = seat[1]
		tb.pressed.connect(func() -> void: _deal_seat = int(seat[0]))
		tabs.add_child(tb)
		_seat_tabs[int(seat[0])] = tb
	var deals := GridContainer.new()
	deals.columns = 2
	col.add_child(deals)
	for id in DealPopup.PACTS:
		var db := Button.new()
		db.custom_minimum_size = Vector2(250, 24)
		db.text = str(DealPopup.PACTS[id].name)
		db.pressed.connect(func() -> void: Net.send_command({"type": "power", "id": int(id)}))
		deals.add_child(db)
		_deal_buttons[int(id)] = db
	_deal_box = PanelContainer.new()
	_deal_box.add_theme_stylebox_override("panel", UiKit.panel_style(0.85))
	_deal_box.set_anchors_preset(Control.PRESET_TOP_LEFT)
	_deal_box.mouse_filter = Control.MOUSE_FILTER_IGNORE
	_deal_box.visible = false
	add_child(_deal_box)
	_deal_status = _label("", UiKit.FONT_SMALL, Color.WHITE)
	_deal_box.add_child(_deal_status)
	_daimon_box = PanelContainer.new()
	_daimon_box.add_theme_stylebox_override("panel", UiKit.panel_style())
	_daimon_box.set_anchors_preset(Control.PRESET_CENTER_BOTTOM)
	_daimon_box.grow_horizontal = Control.GROW_DIRECTION_BOTH
	_daimon_box.grow_vertical = Control.GROW_DIRECTION_BEGIN
	_daimon_box.offset_bottom = -34
	_daimon_box.visible = false
	add_child(_daimon_box)
	var dcol := VBoxContainer.new()
	_daimon_box.add_child(dcol)
	_daimon_title = _label("", UiKit.FONT_SMALL, UiKit.accent_text())
	dcol.add_child(_daimon_title)
	var drow := HBoxContainer.new()
	dcol.add_child(drow)
	for spec in [[1, "Heal Thebans"], [2, "Heal the Spartan"], [4, "Heal Merchants"]]:
		var mb := Button.new()
		mb.toggle_mode = true
		mb.text = spec[1]
		mb.custom_minimum_size = Vector2(150, 34)
		mb.pressed.connect(_toggle_mask.bind(int(spec[0])))
		drow.add_child(mb)
		_mask_buttons.append([int(spec[0]), mb])
	dcol.add_child(_label("Right-click the map: send it there.   Click it again or Esc: let go.", UiKit.FONT_SMALL, UiKit.MUTED))
	hint_label = _label("Stall the match: if the clock runs out, the Gods win.", UiKit.FONT_SMALL, UiKit.MUTED)
	hint_label.autowrap_mode = TextServer.AUTOWRAP_WORD_SMART
	hint_label.custom_minimum_size = Vector2(320, 0)
	col.add_child(hint_label)
	sources_label = _label("", UiKit.FONT_SMALL, UiKit.accent_text())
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
	var runner := Vector2.ZERO
	for h in Net.world.get("heroes", []):
		if MazeView.inside(float(h[1])):
			runner = Vector2(float(h[1]), float(h[2]))
	_below.update_map(runner != Vector2.ZERO or MazeMapHud.any_below(Net.world), runner, Net.world)
	_refresh_daimon_box()
	hint_label.visible = _age < 20.0  # the one-line goal fades
	var me: Dictionary = view.me()
	var followers := followers_now()
	sources_label.text = "DEVOTION comes from:\n- Followers in Thebes and Athens: +%.2f/s each, never less than 0.6/s together (%d alive now: +%.2f/s)\n- Every unit raised +2, every unit lost -4\n- Half of what the Spartan earns at shrines, beasts, the relic, the riddle, the Minotaur\n- The Spartan dying: +15\n- A quarter of every shop sale" % [FOLLOWER_RATE, followers, prayer_rate()]
	if followers == 0:
		sources_label.text += "\nNo followers yet: the cities have no units, so only the Spartan's deeds pay (needs a Spartan and a Theban player or bot)."
	var dev := int(me.get("devotion", 0))
	var under_way := []
	var waiting := []
	var won := {}  # seat -> boons it has won
	var taken := {}  # pact ids their seat already holds or is at
	for o in Net.world.get("objectives", []):
		if int(o[1]) != 9 or not DealPopup.PACTS.has(int(o[3])):
			continue
		var p: Dictionary = DealPopup.PACTS[int(o[3])]
		var state := int(o[5]) & 3
		if state != 0:
			taken[int(o[3])] = true
		var who := ""
		for seat in SEATS:
			if int(seat[0]) == int(p.seat):
				who = seat[1]
		var mine := "  (yours)" if (int(o[5]) & 4) != 0 else ""
		match state:
			0:
				if mine != "":
					waiting.append("%s: %s, not yet answered" % [who, p.name])
			1:
				under_way.append("%s: %s  %d / %d, %d s%s" % [who, p.name, mini(int(o[6]), int(p.goal)), p.goal, int(float(o[4]) / 100.0 * DealPopup.TASK_S), mine])
			2:
				won[who] = int(won.get(who, 0)) + 1
	var lines := under_way + waiting
	if not won.is_empty():
		var tally := []
		for who in won:
			tally.append("%s %d" % [who, won[who]])
		lines.append("Boons won: " + ", ".join(tally))
	_deal_box.visible = not lines.is_empty()
	_deal_status.text = "PACTS\n" + "\n".join(lines)
	_deal_box.position = Vector2(12, _below.position.y + _below.size.y + 8 if _below.visible else 64.0)  # under the Labyrinth's map while that shows
	_deal_box.size = Vector2.ZERO  # (shrinks back when lines go)
	for f in _seat_tabs:
		(_seat_tabs[f] as Button).button_pressed = f == _deal_seat
	for id in _deal_buttons:
		var p: Dictionary = DealPopup.PACTS[id]
		var db := _deal_buttons[id] as Button
		db.visible = int(p.seat) == _deal_seat
		db.disabled = dev < 30 or taken.has(id)
		var why := "\nAlready theirs or under way." if taken.has(id) else ("\nNeeds 30 Devotion, you have %d." % dev if dev < 30 else "")
		db.tooltip_text = "Task: %s.\nBoon: %s.%s" % [p.task, p.boon, why]
	var cd: Array = me.get("cd", [])
	for p in POWERS:
		var left := int(cd[int(p.id) - 1]) if cd.size() >= int(p.id) else 0
		var b: Button = buttons[int(p.id)]
		var cost := int(p.cost) / 2 if WorldEventsHud.active == 12 else int(p.cost)  # the Favor of Olympus (world_events.h)
		var txt := "%s  %s  (%d)" % [KEY_OF.get(int(p.id), "   "), p.name, cost]
		var early := _giant_wait(int(p.id))  # the server refuses an early Giant: show the wait instead of a live button
		if early > 0:
			txt += "  in %d:%02d" % [early / 60, early % 60]
		if left > 0:
			txt += "  %ds" % left
		if armed == int(p.id):
			txt = "> " + txt + "  click the map"
		b.text = txt
		b.disabled = left > 0 or early > 0 or dev < cost
		var why := ""
		if early > 0:
			why = "\nThe Giants wake in %d:%02d." % [early / 60, early % 60]
		elif left > 0:
			why = "\nResting: %d s." % left
		elif dev < cost:
			why = "\nNeeds %d Devotion, you have %d." % [cost, dev]
		b.tooltip_text = str(p.what) + why
	var cur: Dictionary = view._world.get("curses", {}) if view._world is Dictionary else {}
	var parts := []
	if float(cur.get("lame", 0)) > 0: parts.append("Lame foot %ds" % ceili(float(cur.lame)))
	if float(cur.get("harvest", 0)) > 0: parts.append("bad harvest %ds" % ceili(float(cur.harvest)))
	if int(cur.get("market", 0)) > 0: parts.append("market fever %ds" % int(cur.market))
	if int(cur.get("stillness", 0)) > 0: parts.append("stillness %ds" % int(cur.stillness))
	curse_label.text = "Active: " + ", ".join(parts) if not parts.is_empty() else ""
	curse_label.visible = not parts.is_empty()
	if _toast > 0:
		_toast -= dt
		if _toast <= 0:
			hint_label.text = "Stall the match: if the clock runs out, the Gods win."

## Seconds until a Giant may be sent (0 for every other power, and once it may).
func _giant_wait(id: int) -> int:
	if id != 15 and id != 16 or view.net == null or int(view.net.match_seconds) <= 0:
		return 0
	var m: Dictionary = view._world.get("match", {}) if view._world is Dictionary else {}
	if not m.has("left"):
		return 0
	return maxi(0, GIANT_AFTER_S - (int(view.net.match_seconds) - int(m.left)))

func forget_match() -> void:  # a rematch: an aimed power or a picked Daimon belonged to the old one
	armed = 0
	selected_daimon = 0
	daimons.clear()

func _refresh_daimon_box() -> void:
	var frame := Engine.get_process_frames()
	for id in daimons.keys():
		if frame - int(daimons[id].frame) > 30:  # gone from the world
			daimons.erase(id)
	if selected_daimon != 0 and not daimons.has(selected_daimon):
		selected_daimon = 0
	_daimon_box.visible = selected_daimon != 0
	if selected_daimon == 0:
		return
	var d: Dictionary = daimons[selected_daimon]
	_daimon_title.text = "Daimon  health %d%%   aura %d" % [int(d.hp), int(d.aura)]
	for mb in _mask_buttons:
		(mb[1] as Button).button_pressed = (int(d.mask) & int(mb[0])) != 0

func _power(id: int) -> Dictionary:  # by id, not by place in the list: the Daimon (12) sits last and there is no 13 or 14
	for p in POWERS:
		if int(p.id) == id:
			return p
	return {}

func _pick(id: int) -> void:
	var info := _power(id)
	if info.is_empty():
		return
	if bool(info.aim):
		armed = 0 if armed == id else id
		if armed != 0:
			view.hud.toast("%s: click the map (Esc cancels)" % info.name)
		return
	armed = 0
	_cast(id, Vector2.ZERO)

func _cast(id: int, at: Vector2) -> void:
	if view.net == null:
		return
	view.net.send_command({"t": "cmd", "type": "power", "id": id, "x": at.x, "y": at.y})
	_last_cast = id
	_last_cast_at = Time.get_ticks_msec()
	view.hud.toast("%s!" % _power(id).get("name", ""))

## Why the ground would not change, when the cast just refused was one that reshapes it ("" otherwise).
func refusal() -> String:
	if Time.get_ticks_msec() - _last_cast_at > 1500:
		return ""
	return REFUSALS.get(_last_cast, "")

## Called by the view while it draws a Daimon row: remembers where it stands and whom it heals.
func daimon_seen(id: int, pos: Vector2, hp: int, aura: int, mask: int) -> void:
	daimons[id] = {"pos": pos, "hp": hp, "aura": aura, "mask": mask, "frame": Engine.get_process_frames()}

func _toggle_mask(bit: int) -> void:
	if selected_daimon == 0 or not daimons.has(selected_daimon) or view.net == null:
		return
	var mask: int = int(daimons[selected_daimon].mask) ^ bit
	view.net.send_command({"t": "cmd", "type": "power", "id": 14, "daimon": selected_daimon, "x": mask, "y": 0})
	daimons[selected_daimon].mask = mask  # (the next snapshot confirms it)

func _daimon_at(screen: Vector2) -> int:
	var g = view.ground_point(screen)
	if g == null:
		return 0
	var best := 0
	var best_d := 5.0
	for id in daimons:
		var d := Vector2(g.x, g.z).distance_to(daimons[id].pos)
		if d < best_d:
			best_d = d
			best = id
	return best

## Right click with a Daimon picked: it walks there.
func consume_right_click(screen: Vector2) -> bool:
	if selected_daimon == 0 or not daimons.has(selected_daimon) or view.net == null:
		return false
	var g = view.ground_point(screen)
	if g == null:
		return false
	view.net.send_command({"t": "cmd", "type": "power", "id": 13, "daimon": selected_daimon, "x": g.x, "y": g.z})
	return true

## Called by the view for a left click; true if the click was used to aim a power or to pick a Daimon.
func consume_click(screen: Vector2) -> bool:
	if armed == 0:
		var pick := _daimon_at(screen)
		if pick != 0:
			selected_daimon = 0 if pick == selected_daimon else pick
			return true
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
		var b: Button = buttons.get(id)
		if b != null and b.disabled:  # say what the greyed button says, not the server's bare refusal
			view.hud.toast(b.tooltip_text.get_slice("\n", 1))
		else:
			_pick(id)
		return true
	if code == KEY_ESCAPE and armed != 0:
		armed = 0
		return true
	if code == KEY_ESCAPE and selected_daimon != 0:
		selected_daimon = 0
		return true
	return false

## Living units of the two cities: the Gods' followers.
## What the followers pay a second (gods.cpp tick_gods).
func prayer_rate() -> float:
	var followers := followers_now()
	return maxf(followers * FOLLOWER_RATE, PRAYERS_MIN) if followers > 0 else 0.0


func followers_now() -> int:
	var n := 0
	var w = view._world
	if w is Dictionary:
		for u in w.get("units", []):
			if int(u[3]) > 0 and int(u[5]) != 8:  # (hp, and not a hired Guard)
				n += 1
	return n
