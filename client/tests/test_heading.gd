extends SceneTree
## Headless test: a beast turns the way it walks at any frame rate, and not for jitter on the spot.
##   godot --headless --path client --script tests/test_heading.gd

const Heading := preload("res://scripts/heading.gd")


func _initialize() -> void:
	var failures := 0
	for fps in [30, 60, 144, 360]:
		for speed in [1.5, 2.5, 6.0]:  # m/s: a slow walker, a wander, a chase
			var memo := {}
			var yaw := 0.0
			for f in fps * 2:  # two seconds going east
				var got := Heading.step(memo, Vector3(speed * f / fps, 0, 0), f * 1000 / fps)
				if not is_nan(got):
					yaw = got
			if absf(angle_difference(yaw, -PI / 2.0)) > 0.01 or Heading.standing(memo, 2000):
				failures += 1
				print("FAIL: ", speed, " m/s at ", fps, " frames a second, yaw ", yaw)
	var still := {}
	for f in 100:
		if not is_nan(Heading.step(still, Vector3(0.02 * (f % 2), 0.3 * f, 0), f * 16)):
			failures += 1
	if not Heading.standing(still, 1600):
		failures += 1
	print("heading: failures ", failures)
	quit(1 if failures > 0 else 0)
