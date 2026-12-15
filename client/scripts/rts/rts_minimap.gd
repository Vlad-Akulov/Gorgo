extends Control
# Minimap for the Theban view: terrain picture, dots for what we can see, and
# the camera's footprint. Click or drag to move the camera.

var view            # the RtsView node
var map_size := Vector2(256, 256)
var terrain_tex: Texture2D

func _init() -> void:
	custom_minimum_size = Vector2(200, 200)
	size = Vector2(200, 200)
	mouse_filter = Control.MOUSE_FILTER_STOP

func _to_px(world: Vector2) -> Vector2:
	return Vector2(world.x / map_size.x, world.y / map_size.y) * size

func _to_world(px: Vector2) -> Vector2:
	return Vector2(px.x / size.x, px.y / size.y) * map_size

func _gui_input(ev: InputEvent) -> void:
	var press: bool = ev is InputEventMouseButton and ev.pressed and ev.button_index == MOUSE_BUTTON_LEFT
	var drag: bool = ev is InputEventMouseMotion and (ev.button_mask & MOUSE_BUTTON_MASK_LEFT) != 0
	if (press or drag) and view:
		view.focus_on(_to_world(ev.position))
		accept_event()

func _process(_dt: float) -> void:
	queue_redraw()

func _draw() -> void:
	draw_rect(Rect2(Vector2.ZERO, size), Color(0.05, 0.05, 0.07))
	if terrain_tex:
		draw_texture_rect(terrain_tex, Rect2(Vector2.ZERO, size), false)
	if view == null:
		return
	for n in view.minimap_nodes():
		draw_circle(_to_px(n), 2.5, Color(0.95, 0.8, 0.2))
	for f in view.minimap_fields():
		draw_rect(Rect2(_to_px(f) - Vector2(3, 3), Vector2(6, 6)), Color(0.75, 0.45, 1.0))
	for u in view.minimap_units(true):
		draw_circle(_to_px(u), 1.8, Color(0.7, 0.95, 0.5))
	for e in view.minimap_enemies():
		draw_circle(_to_px(e), 3.0, Color(1.0, 0.25, 0.2))
	var poly: PackedVector2Array = view.camera_footprint()
	if poly.size() == 4:
		var px := PackedVector2Array()
		for p in poly:
			px.append(_to_px(p))
		px.append(px[0])
		draw_polyline(px, Color(1, 1, 1, 0.9), 1.5)
	draw_rect(Rect2(Vector2.ZERO, size), Color(0.85, 0.7, 0.35), false, 2.0)
