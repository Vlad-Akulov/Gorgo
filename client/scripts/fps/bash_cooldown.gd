class_name BashCooldown
extends Control
# The shield bash on the Spartan's HUD: an aspis above the controls line that is dark while the bash recharges, fills
# back round like a clock, and lights up when it is ready. The seconds left come from the predicted hero, which
# replays the server's own cooldown, so a bash on the ground and the dash from one in the air read the same.

const PERIOD := 2.5  # seconds, kBashPeriod in game/include/gorgo/game/sim.h
const R := 30.0
const BRONZE := Color(0.86, 0.62, 0.22)
const DARK := Color(0.16, 0.13, 0.11, 0.85)
const LIT := Color(1.0, 0.86, 0.4)
const RED := Color(0.72, 0.16, 0.12)

var left := 0.0
var _flash := 0.0  # a ring that spreads the moment it comes back


func _init() -> void:
	set_anchors_preset(Control.PRESET_CENTER_BOTTOM)
	offset_left = -60.0
	offset_right = 60.0
	offset_top = -126.0
	offset_bottom = -34.0
	mouse_filter = Control.MOUSE_FILTER_IGNORE


func set_left(seconds: float) -> void:
	if left > 0.0 and seconds <= 0.0:
		_flash = 1.0
	left = maxf(seconds, 0.0)
	queue_redraw()


func ready_to_bash() -> bool:
	return left <= 0.0


func _process(dt: float) -> void:
	if _flash > 0.0:
		_flash = maxf(0.0, _flash - dt * 3.0)
		queue_redraw()


func _draw() -> void:
	var c := Vector2(size.x * 0.5, R + 6.0)
	var full := ready_to_bash()
	draw_circle(c, R + 4.0, Color(0, 0, 0, 0.6))
	draw_circle(c, R, BRONZE if full else DARK)
	if not full:  # what has come back so far, clockwise from the top
		var done := clampf(1.0 - left / PERIOD, 0.0, 1.0)
		if done > 0.01:
			var wedge := PackedVector2Array([c])
			for i in 33:
				var a := -PI * 0.5 + TAU * done * float(i) / 32.0
				wedge.append(c + Vector2(cos(a), sin(a)) * R)
			draw_colored_polygon(wedge, Color(BRONZE, 0.55))
	draw_arc(c, R - 4.0, 0.0, TAU, 48, LIT if full else Color(0.45, 0.38, 0.28), 2.0, true)
	# the lambda of Lacedaemon
	draw_polyline(PackedVector2Array([c + Vector2(-12, 14), c + Vector2(0, -15), c + Vector2(12, 14)]), RED if full else Color(0.6, 0.55, 0.5, 0.45), 6.0, true)
	if full:
		draw_arc(c, R + 4.0, 0.0, TAU, 48, LIT, 2.5, true)
	if _flash > 0.0:
		draw_arc(c, R + 4.0 + (1.0 - _flash) * 14.0, 0.0, TAU, 48, Color(LIT, _flash), 3.0, true)
	var font := ThemeDB.fallback_font
	if not full:
		var secs := "%.1f" % left
		draw_string_outline(font, c + Vector2(-30, 7), secs, HORIZONTAL_ALIGNMENT_CENTER, 60, 20, 6, Color.BLACK)
		draw_string(font, c + Vector2(-30, 7), secs, HORIZONTAL_ALIGNMENT_CENTER, 60, 20, Color.WHITE)
	var caption := "BASH READY" if full else "BASH"
	draw_string_outline(font, Vector2(0, R * 2.0 + 24.0), caption, HORIZONTAL_ALIGNMENT_CENTER, size.x, 14, 5, Color.BLACK)
	draw_string(font, Vector2(0, R * 2.0 + 24.0), caption, HORIZONTAL_ALIGNMENT_CENTER, size.x, 14, LIT if full else Color(0.8, 0.8, 0.8))
