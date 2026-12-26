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


## The Gods' Giant brings its whole weight down: a stiff rear back and a slam forward. `body` is its model; the walk
## (UnitMotion.stride) keeps the height and the roll, this takes the pitch.
static func stomp(body: Node3D) -> void:
	var t := body.create_tween()
	t.tween_property(body, "rotation:x", 0.35, 0.14)
	t.tween_property(body, "rotation:x", -0.55, 0.12).set_ease(Tween.EASE_IN)
	t.tween_property(body, "rotation:x", 0.0, 0.3)

## A slain monster hops, flops onto its side, lies a moment and sinks. A copy falls: the one it is copied from stays
## hidden for when it comes back. `bar` is left out of the copy.
static func topple(host: Node, node: Node3D, bar: Node) -> void:
	var body := node.duplicate() as Node3D
	body.visible = true
	if bar != null:
		var copied := body.get_node_or_null(node.get_path_to(bar)) as Node3D
		if copied != null:
			copied.visible = false
	if body.has_node("HeadBars"):
		(body.get_node("HeadBars") as Node3D).visible = false
	for mi in body.find_children("*", "MeshInstance3D", true, false):
		(mi as MeshInstance3D).material_overlay = null
	host.add_child(body)
	if node.is_inside_tree():
		body.global_transform = node.global_transform  # (it may hang under another node)
	var y := body.position.y
	var tw := body.create_tween()
	tw.tween_property(body, "position:y", y + 0.9, 0.18).set_trans(Tween.TRANS_QUAD).set_ease(Tween.EASE_OUT)
	tw.parallel().tween_property(body, "rotation:z", PI * 0.3, 0.18)
	tw.tween_property(body, "position:y", y, 0.22).set_trans(Tween.TRANS_QUAD).set_ease(Tween.EASE_IN)
	tw.parallel().tween_property(body, "rotation:z", PI * 0.5, 0.22)
	tw.tween_interval(1.6)
	tw.tween_property(body, "position:y", y - 2.5, 0.8)
	tw.tween_callback(body.queue_free)
