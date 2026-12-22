extends SceneTree
# Run: godot --headless --path client -s res://tests/test_cursor_look.gd
var _failed := 0
var _count := 0

func _check(ok: bool, what: String) -> void:
	_count += 1
	if not ok:
		_failed += 1
		print("FAIL: " + what)

func _init() -> void:
	var size := Vector2(1280, 720)
	_check(CursorLook.cursor_turn(size / 2.0, size) == Vector2.ZERO, "centre holds still")
	_check(CursorLook.cursor_turn(size / 2.0 + Vector2(20, -20), size) == Vector2.ZERO, "dead zone holds still")
	var right := CursorLook.cursor_turn(Vector2(1280, 360), size)
	_check(is_equal_approx(right.x, CursorLook.YAW_RATE) and right.y == 0.0, "right edge turns right at full rate")
	_check(CursorLook.cursor_turn(Vector2(640, 0), size).y > 0.0, "cursor up looks up")
	_check(CursorLook.cursor_turn(Vector2(440, 360), size).x < 0.0, "cursor left turns left")
	print("cursor look: %d checks, %d failed" % [_count, _failed])
	quit(1 if _failed else 0)
