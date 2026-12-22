class_name CursorLook
## Looking without a locked mouse. Under WSL (and some remote desktops) Godot's capture is not honoured: the cursor
## walks out of the window and the view barely turns. Here the cursor stays free and steers: the further it is from the
## middle of the window, the faster the view turns. The arrow keys turn too.

const DEAD := 0.08          # this close to the middle (in half-heights) holds still
const YAW_RATE := 3.2       # radians a second at full deflection
const PITCH_RATE := 1.8
const KEY_YAW_RATE := 2.6
const KEY_PITCH_RATE := 1.5


## True where the lock is known not to work.
static func needed_here() -> bool:
	return OS.has_environment("WSL_DISTRO_NAME") or OS.has_environment("WSL_INTEROP")


## Turn (yaw, pitch up) in radians a second for a cursor at `mouse` in a window of `size`.
static func cursor_turn(mouse: Vector2, size: Vector2) -> Vector2:
	var off := (mouse - size / 2.0) / (size.y / 2.0)
	return Vector2(_curve(off.x) * YAW_RATE, -_curve(off.y) * PITCH_RATE)


static func _curve(v: float) -> float:
	var t := clampf((absf(v) - DEAD) / (1.0 - DEAD), 0.0, 1.0)
	return signf(v) * pow(t, 1.5)


static func key_turn() -> Vector2:
	return Vector2(
		(float(Input.is_key_pressed(KEY_RIGHT)) - float(Input.is_key_pressed(KEY_LEFT))) * KEY_YAW_RATE,
		(float(Input.is_key_pressed(KEY_UP)) - float(Input.is_key_pressed(KEY_DOWN))) * KEY_PITCH_RATE)
