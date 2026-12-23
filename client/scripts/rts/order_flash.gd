## A building blinks and gets a ring round it for a moment: the order given onto it was taken (green: work, build, trade,
## a visit; red: attack).
extends Node3D

const SiteProps := preload("res://scripts/site_props.gd")
const WORK := Color(0.45, 1.0, 0.45)
const FIGHT := Color(1.0, 0.3, 0.2)


## `thing` is the building's model, or null for a place with none (the ring alone marks it).
static func on(parent: Node, at: Vector3, thing: Node3D, ground: Callable, color: Color) -> void:
	var f: Node3D = new()
	f.name = "OrderFlash"
	parent.add_child(f)
	f._run(Vector2(at.x, at.z), thing, ground, color)


func _run(at: Vector2, thing: Node3D, ground: Callable, color: Color) -> void:
	var meshes: Array[Node] = []
	var reach := 2.4
	if thing != null:
		meshes = thing.find_children("*", "MeshInstance3D", true, false)
		for m: MeshInstance3D in meshes:
			var box := m.global_transform * m.get_aabb()
			for corner in 8:
				var p := box.get_endpoint(corner)
				reach = maxf(reach, minf(6.0, Vector2(p.x, p.z).distance_to(at)))
	var ring := SiteProps._band(at, reach + 0.1, reach + 0.55, ground, Color(color, 1.0), 0.2)
	var ring_mat := ring.material_override as StandardMaterial3D
	ring_mat.transparency = BaseMaterial3D.TRANSPARENCY_ALPHA
	add_child(ring)
	var glow := SiteProps._mat(Color(color, 0.55))
	for m: MeshInstance3D in meshes:
		m.material_overlay = glow
	var t := create_tween()
	for beat in 2:
		t.tween_property(ring_mat, "albedo_color:a", 1.0, 0.04)
		t.parallel().tween_property(glow, "albedo_color:a", 0.6, 0.04)
		t.tween_property(ring_mat, "albedo_color:a", 0.15, 0.24)
		t.parallel().tween_property(glow, "albedo_color:a", 0.0, 0.24)
	t.tween_property(ring_mat, "albedo_color:a", 0.0, 0.15)
	t.tween_callback(func() -> void:
		for m in meshes:
			if is_instance_valid(m) and (m as MeshInstance3D).material_overlay == glow:
				(m as MeshInstance3D).material_overlay = null
		queue_free())
