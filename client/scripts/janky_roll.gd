extends RefCounted
## The werewolf's dodge: it is already out of the way (the server moves it at once), and the body tumbles after in a
## few stiff poses, legs and all, like a toy thrown across. The server holds the beast's level at 1 while it rolls.

const TIME := 0.35
const POSES := 7.0
const MIDDLE := Vector3(0, 0.9, 0)  # turns about its belly, not its feet


static func way(from: Vector3, to: Vector3, basis: Basis) -> float:
	return -1.0 if (to - from).dot(basis.x) > 0.0 else 1.0


## Lays the roll over `node`, whose rotation is already set for this frame; `at` is where it would stand, and `from`
## where it stood when the roll began.
static func pose(node: Node3D, from: Vector3, at: Vector3, t: float, turn: float) -> void:
	var f := floorf(t / TIME * POSES) / POSES
	node.rotation.z += turn * TAU * f
	node.position = from.lerp(at, f) + Vector3.UP * sin(PI * f) * 0.6 + MIDDLE - node.basis * MIDDLE
