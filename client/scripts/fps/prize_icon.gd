class_name PrizeIcon
extends Control
# The Spartan's HUD while he has Labyrinth Kleos to get home: the wreath, how much, and where it is paid.

const R := 30.0  # as StandardIcon, which it stands beside

var carried := 0


func _init() -> void:
	set_anchors_preset(Control.PRESET_CENTER_BOTTOM)
	offset_left = 176.0
	offset_right = 296.0
	offset_top = -126.0
	offset_bottom = -34.0
	mouse_filter = Control.MOUSE_FILTER_IGNORE
	visible = false


func show_state(kleos: int) -> void:
	carried = kleos
	visible = kleos > 0
	if visible:
		queue_redraw()  # it beats


func _draw() -> void:
	WayHome.draw_icon(self, Vector2(size.x * 0.5, R + 6.0), R, carried)
	var font := ThemeDB.fallback_font
	var number := str(carried)
	var mid := Vector2(0, R + 13.0)
	draw_string_outline(font, mid, number, HORIZONTAL_ALIGNMENT_CENTER, size.x, 22, 5, Color.BLACK)
	draw_string(font, mid, number, HORIZONTAL_ALIGNMENT_CENTER, size.x, 22, Color.WHITE)
	var at := Vector2(0, R * 2.0 + 24.0)
	draw_string_outline(font, at, "TO CAMP", HORIZONTAL_ALIGNMENT_CENTER, size.x, 14, 5, Color.BLACK)
	draw_string(font, at, "TO CAMP", HORIZONTAL_ALIGNMENT_CENTER, size.x, 14, WayHome.GOLD)
