class_name InfiltratorHints
extends Control
## Odysseus' own onboarding layer for the first-person view (the Spartan's is spartan_hints.gd): what he can do and where, the
## Veil timer, prompts for the thing in reach, and markers for the nearest village building and shrine. Written by reading
## the bridge JSON (docs/bridge.md); not yet run under Godot.
## Hero reserved byte (game_server.cpp, infiltrator): high nibble Veil rest (15 = just used), low nibble Veil time left (15 = full).

const VEIL_COOLDOWN := 40.0
const VEIL_TIME := 5.0
const SWAY_REACH := 6.0
const STEP_COOLDOWN := 10.0  # InfiltratorConfig::step_cooldown_s
const SABOTAGE_REACH := 3.5
const STEAL_REACH := 3.0
const PRAY_REACH := 6.0
const SHOP_REACH := 7.5
const BUILDING_COL := Color(1.0, 0.45, 0.3)
const SHRINE_COL := Color(0.6, 0.85, 1.0)
const GOLD := Color(1.0, 0.85, 0.3)

var camera: Camera3D
var money_label: Label
var _objective: Label
var _abilities: Label
var _step_rest := 0.0  # Shade Step rest, tracked here (the server enforces the real one)
var _weapon: Label
var _prompt: Label
var _marks: Array = []
var _age := 0.0


func _ready() -> void:
	set_anchors_and_offsets_preset(Control.PRESET_FULL_RECT)
	mouse_filter = Control.MOUSE_FILTER_IGNORE
	var panel := PanelContainer.new()
	panel.add_theme_stylebox_override("panel", UiKit.panel_style(0.72))
	panel.position = Vector2(14, 64)
	panel.mouse_filter = Control.MOUSE_FILTER_IGNORE
	add_child(panel)
	_objective = Label.new()
	_objective.add_theme_font_size_override("font_size", 14)
	_objective.text = "Hold F at a Theban building: sabotage (3 s)\nHold F at a loaded Trader: steal goods (2 s)\nHold F at the shop counter: rob the till (2 s)\nHold F at a shrine: pray (2.5 s)\nLeft click: knife a beast\nQ: Veil (hide, leave a ghost)\nThree Theban units near you pin you down\nEsc: help"
	panel.add_child(_objective)
	_abilities = _hud_label(Vector2(24, 560), 17, Color(0.95, 0.95, 1.0))
	_weapon = _hud_label(Vector2(24, 596), 18, Color(0.85, 1.0, 0.85))
	_weapon.text = "Knife: left click (beasts only)"
	_prompt = Label.new()
	_prompt.set_anchors_preset(Control.PRESET_CENTER)
	_prompt.position = Vector2(-300, 90)
	_prompt.custom_minimum_size = Vector2(600, 0)
	_prompt.horizontal_alignment = HORIZONTAL_ALIGNMENT_CENTER
	_prompt.add_theme_font_size_override("font_size", 24)
	_prompt.add_theme_color_override("font_color", GOLD)
	_prompt.add_theme_color_override("font_outline_color", Color.BLACK)
	_prompt.add_theme_constant_override("outline_size", 7)
	_prompt.mouse_filter = Control.MOUSE_FILTER_IGNORE
	add_child(_prompt)


func _hud_label(pos: Vector2, size: int, col: Color) -> Label:
	var l := Label.new()
	l.position = pos
	l.add_theme_font_size_override("font_size", size)
	l.add_theme_color_override("font_color", col)
	l.add_theme_color_override("font_outline_color", Color.BLACK)
	l.add_theme_constant_override("outline_size", 5)
	l.mouse_filter = Control.MOUSE_FILTER_IGNORE
	add_child(l)
	return l


func _process(dt: float) -> void:
	_age += dt
	_step_rest = maxf(0.0, _step_rest - dt)
	if Input.is_key_pressed(KEY_R) and _step_rest <= 0.0:
		_step_rest = STEP_COOLDOWN
	_objective.get_parent().visible = _age < 30.0
	var w: Dictionary = Net.world
	var me: Dictionary = w.get("me", {})
	var hero: Array = Net.local_hero()
	_marks.clear()
	if money_label != null:
		money_label.text = "Your Kleos %d / %d     Drachma %d     Goods %d" % [int(me.get("kleos", 0)), int(w.get("match", {}).get("goal", 180)), int(me.get("drachma", 0)), int(me.get("goods", 0))]
	if hero.size() < 8:
		_prompt.text = ""
		queue_redraw()
		return
	if int(hero[7]) & 8 != 0 or int(hero[6]) <= 0:
		_prompt.text = "Caught. Back in %d" % int(ceil(float(me.get("respawn_ds", 0)) / 10.0))
		queue_redraw()
		return
	var packed := int(hero[12]) if hero.size() > 12 else 0
	var rest := (packed >> 4) & 15
	var left := packed & 15
	if left > 0:
		_abilities.text = "Q  Veil ACTIVE  %d s" % ceili(left / 15.0 * VEIL_TIME)
	elif rest > 0:
		_abilities.text = "Q  Veil resting  %d s" % ceili(rest / 15.0 * VEIL_COOLDOWN)
	else:
		_abilities.text = "Q  Veil ready"
	_abilities.text += "\nR  Shade Step ready (hop 22 m ahead)" if _step_rest <= 0.0 else "\nR  Shade Step resting  %d s" % ceili(_step_rest)
	var hp := Vector2(float(hero[1]), float(hero[2]))
	var prompt := ""
	var near_b := 1e9
	var near_b_pos := Vector2.ZERO
	for b in w.get("buildings", []):
		if int(b[5]) != 2 or int(b[3]) <= 0:
			continue
		var d := hp.distance_to(Vector2(float(b[1]), float(b[2])))
		if d < near_b:
			near_b = d
			near_b_pos = Vector2(float(b[1]), float(b[2]))
	var near_t := 1e9
	var near_soldier := 1e9
	for u in w.get("units", []):
		if int(u[3]) <= 0:
			continue
		var ud := hp.distance_to(Vector2(float(u[1]), float(u[2])))
		if int(u[5]) == 7:
			near_t = minf(near_t, ud)
		elif int(u[5]) in [1, 2, 3, 5]:  # runner, shieldwall, brute, slinger: the Sway turns some of them
			near_soldier = minf(near_soldier, ud)
	var near_s := 1e9
	var near_s_pos := Vector2.ZERO
	for r in w.get("shrines", []):
		if int(r[4]) != 0:
			continue  # resting
		var d := hp.distance_to(Vector2(float(r[1]), float(r[2])))
		if d < near_s:
			near_s = d
			near_s_pos = Vector2(float(r[1]), float(r[2]))
	var shop = w.get("shop", null)
	var near_shop := 1e9
	var shop_pos := Vector2.ZERO
	if shop is Dictionary and int(shop.get("open", 0)) != 0 and int(shop.get("till", 0)) > 0:
		shop_pos = Vector2(float(shop.get("x", 0)), float(shop.get("y", 0)))
		near_shop = hp.distance_to(shop_pos)
	if near_b <= SABOTAGE_REACH:
		prompt = "Hold F: sabotage this building"
	elif near_t <= STEAL_REACH:
		prompt = "Hold F: steal the Trader's goods"
	elif near_shop <= SHOP_REACH:
		prompt = "Hold F: rob the till (the Merchants' guards will come)"
	elif near_s <= PRAY_REACH:
		prompt = "Hold F: pray at the shrine"
	elif near_soldier <= SWAY_REACH:
		prompt = "Hold F: sway the soldiers (some turn on Thebes for a while)"
	_prompt.text = prompt
	if near_b < 1e8 and near_b > SABOTAGE_REACH:
		_marks.append([Vector3(near_b_pos.x, 3.0, near_b_pos.y), BUILDING_COL, "SABOTAGE  %dm" % int(near_b)])
	if near_shop < 1e8 and near_shop > SHOP_REACH:
		_marks.append([Vector3(shop_pos.x, 3.0, shop_pos.y), GOLD, "THE TILL  %dm" % int(near_shop)])
	if near_s < 1e8 and near_s > PRAY_REACH:
		_marks.append([Vector3(near_s_pos.x, 2.5, near_s_pos.y), SHRINE_COL, "SHRINE  %dm" % int(near_s)])
	queue_redraw()


func _draw() -> void:
	if camera == null:
		return
	for m in _marks:
		_marker(m[0], m[1], m[2])


func _marker(p: Vector3, col: Color, text: String) -> void:
	var sz := get_viewport_rect().size
	var behind := camera.is_position_behind(p)
	var sp := camera.unproject_position(p)
	var margin := 48.0
	var font := ThemeDB.fallback_font
	if not behind and sp.x > margin and sp.x < sz.x - margin and sp.y > margin and sp.y < sz.y - margin:
		var pts := PackedVector2Array([sp + Vector2(0, -14), sp + Vector2(10, 0), sp + Vector2(0, 14), sp + Vector2(-10, 0)])
		draw_colored_polygon(pts, col)
		draw_string_outline(font, sp + Vector2(-50, -22), text, HORIZONTAL_ALIGNMENT_CENTER, 100, 14, 5, Color.BLACK)
		draw_string(font, sp + Vector2(-50, -22), text, HORIZONTAL_ALIGNMENT_CENTER, 100, 14, col)
		return
	var dir := sp - sz * 0.5
	if behind:
		dir = -dir
	if dir.length() < 1.0:
		dir = Vector2(0, 1)
	dir = dir.normalized()
	var half := sz * 0.5 - Vector2(margin, margin)
	var k := minf(half.x / maxf(absf(dir.x), 0.001), half.y / maxf(absf(dir.y), 0.001))
	var pos := sz * 0.5 + dir * k
	var side := Vector2(-dir.y, dir.x)
	draw_colored_polygon(PackedVector2Array([pos + dir * 18, pos - dir * 10 + side * 14, pos - dir * 10 - side * 14]), col)
	var tp := pos - dir * 34 - Vector2(50, -5)
	tp.x = clampf(tp.x, 4.0, sz.x - 104.0)
	draw_string_outline(font, tp, text, HORIZONTAL_ALIGNMENT_CENTER, 100, 14, 5, Color.BLACK)
	draw_string(font, tp, text, HORIZONTAL_ALIGNMENT_CENTER, 100, 14, col)
