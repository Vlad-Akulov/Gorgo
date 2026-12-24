extends RefCounted
## Which way something that has no heading on the wire is going, read from where it has been. The views redraw every
## frame, so one frame's step is a few centimetres at a wander (fewer on a fast screen): the way is measured over
## STEP_M of ground instead, however many frames that takes.

const STEP_M := 0.15
const STILL_MS := 200  # no new step for this long: it is standing


## The yaw (models face -Z) once `pos` is STEP_M on from the last step taken, else NAN. `memo` keeps that step.
static func step(memo: Dictionary, pos: Vector3, now_ms: int) -> float:
	if not memo.has("trod"):
		memo["trod"] = pos
		return NAN
	var from: Vector3 = memo["trod"]
	var went := Vector2(pos.x - from.x, pos.z - from.z)
	if went.length() < STEP_M:
		return NAN
	memo["trod"] = pos
	memo["trod_ms"] = now_ms
	return atan2(-went.x, -went.y)


static func standing(memo: Dictionary, now_ms: int) -> bool:
	return now_ms - int(memo.get("trod_ms", -STILL_MS * 2)) > STILL_MS
