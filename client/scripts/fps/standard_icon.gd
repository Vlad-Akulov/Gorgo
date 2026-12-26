class_name StandardIcon
extends Control
# The Standard on the Spartan's HUD, beside the shield bash: a red banner on a bronze pole. It is dark until there is
# one to fetch, half lit while one is on its way or waiting, and lit while he carries it and E would plant it. The three
# pips under the cloth count the ones standing (sim.h Banner gives the stages).

const R := 30.0  # as BashCooldown, so the two stand level
const BRONZE := Color(0.86, 0.62, 0.22)
const DARK := Color(0.16, 0.13, 0.11, 0.85)
const LIT := Color(1.0, 0.86, 0.4)
const RED := Color(0.72, 0.16, 0.12)
const CARRIED := 3
const FALLEN := 4
const CAPTIONS := ["AT THE SHOP", "ON ITS WAY", "AT THE DOCK", "E: PLANT", "FALLEN"]

var standing := 0  # planted, 0..3
var stage := 0     # where the next one is


func _init() -> void:
	set_anchors_preset(Control.PRESET_CENTER_BOTTOM)
	offset_left = 46.0
	offset_right = 166.0
	offset_top = -126.0
	offset_bottom = -34.0
	mouse_filter = Control.MOUSE_FILTER_IGNORE


func show_state(planted: int, banner: int) -> void:
	if planted == standing and banner == stage:
		return
	standing = planted
	stage = clampi(banner, 0, CAPTIONS.size() - 1)
	queue_redraw()


func caption() -> String:
	return "ALL THREE UP" if standing >= 3 else CAPTIONS[stage]


func _draw() -> void:
	var c := Vector2(size.x * 0.5, R + 6.0)
	var held := stage == CARRIED
	var lit := held or standing >= 3
	var here := lit or stage != 0
	draw_circle(c, R + 4.0, Color(0, 0, 0, 0.6))
	draw_circle(c, R, BRONZE if held else DARK)
	draw_arc(c, R - 4.0, 0.0, TAU, 48, LIT if lit else Color(0.45, 0.38, 0.28), 2.0, true)
	# the pole, its spear point, and a swallow-tailed cloth
	var pole := Color(0.3, 0.18, 0.08) if held else (BRONZE if here else Color(0.6, 0.55, 0.5, 0.45))
	draw_line(c + Vector2(-10, -18), c + Vector2(-10, 19), pole, 3.0, true)
	draw_colored_polygon(PackedVector2Array([c + Vector2(-14, -18), c + Vector2(-10, -26), c + Vector2(-6, -18)]), pole)
	var cloth := RED if here else Color(0.6, 0.55, 0.5, 0.45)
	if stage == FALLEN:
		cloth = RED.darkened(0.45)
	draw_colored_polygon(PackedVector2Array([c + Vector2(-8, -16), c + Vector2(17, -16), c + Vector2(10, -7), c + Vector2(17, 2), c + Vector2(-8, 2)]), cloth)
	for i in 3:
		var pip := c + Vector2(-2.0 + 8.0 * i, 12.0)
		draw_circle(pip, 3.6, Color(0, 0, 0, 0.85))
		draw_circle(pip, 2.6, LIT if i < standing else Color(0.4, 0.36, 0.3))
	if lit:
		draw_arc(c, R + 4.0, 0.0, TAU, 48, LIT, 2.5, true)
	var font := ThemeDB.fallback_font
	var at := Vector2(0, R * 2.0 + 24.0)
	draw_string_outline(font, at, caption(), HORIZONTAL_ALIGNMENT_CENTER, size.x, 14, 5, Color.BLACK)
	draw_string(font, at, caption(), HORIZONTAL_ALIGNMENT_CENTER, size.x, 14, LIT if lit else Color(0.8, 0.8, 0.8))
