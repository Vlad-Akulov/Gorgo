class_name CombatFx
extends Control
## What the Spartan needs to know in a fight and cannot see: where a blow came from, that a kill was his, and that a
## shield ate his throw.

const ARC_S := 1.1

var camera: Camera3D
var _hurts: Array = []  # [world Vector2 of the attacker, seconds left]
var _kill_t := 0.0
var _block_t := 0.0


func _ready() -> void:
	mouse_filter = Control.MOUSE_FILTER_IGNORE
	set_anchors_and_offsets_preset(Control.PRESET_FULL_RECT)


func hurt_from(at: Vector2) -> void:
	_hurts.append([at, ARC_S])
	if _hurts.size() > 4:
		_hurts.pop_front()
	queue_redraw()


func kill() -> void:
	_kill_t = 0.45
	queue_redraw()


func blocked() -> void:
	_block_t = 1.2
	queue_redraw()


## Angle on screen of a world point seen from the camera: 0 = dead ahead (top), clockwise.
static func bearing(cam: Camera3D, at: Vector2) -> float:
	var fwd := -cam.global_basis.z
	var to := at - Vector2(cam.global_position.x, cam.global_position.z)
	return Vector2(fwd.x, fwd.z).angle_to(to)  # x east, z south: a positive angle is to the right


func _process(dt: float) -> void:
	if _hurts.is_empty() and _kill_t <= 0.0 and _block_t <= 0.0:
		return
	_kill_t -= dt
	_block_t -= dt
	for h in _hurts:
		h[1] -= dt
	_hurts = _hurts.filter(func(h): return h[1] > 0.0)
	queue_redraw()


func _draw() -> void:
	if camera == null:
		return
	var c := size * 0.5
	for h in _hurts:
		var a := bearing(camera, h[0]) - PI * 0.5  # draw_arc's zero points right
		var alpha := clampf(h[1] / 0.5, 0.0, 1.0)
		draw_arc(c, 118.0, a - 0.38, a + 0.38, 20, Color(0.05, 0.0, 0.0, 0.6 * alpha), 16.0)
		draw_arc(c, 118.0, a - 0.36, a + 0.36, 20, Color(1.0, 0.18, 0.1, 0.95 * alpha), 10.0)
	if _kill_t > 0.0:
		var r := 16.0 + (0.45 - _kill_t) * 30.0
		for d in [Vector2(1, 1), Vector2(-1, 1), Vector2(1, -1), Vector2(-1, -1)]:
			draw_line(c + d * r, c + d * (r + 11.0), Color(0.05, 0.03, 0.0), 7.0)
			draw_line(c + d * r, c + d * (r + 10.0), Color(1.0, 0.82, 0.25), 4.0)
	if _block_t > 0.0:
		var font := ThemeDB.fallback_font
		var at := c + Vector2(-200, 58)
		var col := Color(0.8, 0.88, 1.0, clampf(_block_t / 0.4, 0.0, 1.0))
		draw_string_outline(font, at, "SHIELD: bash it or get behind", HORIZONTAL_ALIGNMENT_CENTER, 400, 18, 6, Color(0, 0, 0, col.a))
		draw_string(font, at, "SHIELD: bash it or get behind", HORIZONTAL_ALIGNMENT_CENTER, 400, 18, col)
