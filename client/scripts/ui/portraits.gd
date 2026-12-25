extends RefCounted
## Button pictures of units and buildings (docs/features/icon-menus.md). Units are ready-made pictures of the models
## the battlefield draws (tools/make_unit_icons.gd), buildings are drawn icons: neither is rendered on the player's
## machine, where a studio once drew from a camera left inside the model and showed only scraps of each soldier.

const SIZE := 128
const STUDIO := 256  # drawn large with room to spare, then cut down to what is there and centred
const ROOM := 2.0    # how much wider the studio's view is than the model

static var _cache := {}  # "entity:owner" -> Texture2D


static func unit(kind: int, owner: int) -> Texture2D:
	var key := "u%d:%d" % [kind, owner]
	if not _cache.has(key):
		var ready := unit_path(kind, owner)
		_cache[key] = load(ready) if ResourceLoader.exists(ready) else render_unit(kind, owner)
	return _cache[key]


static func unit_path(kind: int, owner: int) -> String:
	return "res://assets/icons_units/%s_%d.png" % ["athens" if owner == Models.ATHENS_PLAYER else "thebes", kind]


## The unit's model drawn in a studio: how tools/make_unit_icons.gd makes the pictures.
static func render_unit(kind: int, owner: int) -> ImageTexture:
	var entity := Models.unit_entity(kind, owner)
	var node := Models.instance(entity)
	if node == null:
		node = Models.built(entity)
	if node == null:
		return null
	Models.dress_unit(node, kind, owner)
	if node.has_method("pose"):
		node.pose(0.0, 0.0, 0.0, 0.0, 0.0, 0.0, 0.0, 0.0, false)  # standing, arms where the march has them
	# The pikeman's pike is twice the man: fitted whole, he would be a speck, so its top runs out of the picture.
	return _studio(node, 2.5 if entity == "athenian_hoplite" else INF)


static func building(kind: int, owner: int) -> Texture2D:
	var key := "b%d:%d" % [kind, owner]
	if not _cache.has(key):
		var entity := str(Models.building_model(kind, owner)[0])
		var drawn := "res://assets/icons_buildings/%s.svg" % entity  # (tools/make_building_icons.py)
		if ResourceLoader.exists(drawn):
			_cache[key] = load(drawn)
			return _cache[key]
		var node := Models.instance(entity)
		if node == null:
			node = Models.built(entity)
		if node == null:
			return null
		Models.dress(node, entity)
		_cache[key] = _studio(node)
	return _cache[key]


## A little studio of its own: the model, one light and an orthographic camera fitted to it, drawn a single time.
static func _studio(model: Node3D, tallest := INF) -> ImageTexture:
	var view := SubViewport.new()
	view.size = Vector2i(STUDIO, STUDIO)
	view.own_world_3d = true
	view.transparent_bg = true
	view.msaa_3d = Viewport.MSAA_4X
	view.render_target_update_mode = SubViewport.UPDATE_ONCE
	var env := Environment.new()
	env.ambient_light_source = Environment.AMBIENT_SOURCE_COLOR
	env.ambient_light_color = Color(1.0, 1.0, 1.0)
	env.ambient_light_energy = 1.25
	var world := WorldEnvironment.new()
	world.environment = env
	view.add_child(world)
	var sun := DirectionalLight3D.new()
	sun.rotation_degrees = Vector3(-35, 150, 0)  # from over the camera's shoulder: models face -Z
	sun.light_energy = 1.1
	view.add_child(sun)
	var box := _bounds(model)
	var whole := box.size.y
	box.size.y = minf(whole, tallest)
	# The model is moved so that its middle is where the camera looks.
	var stand := Node3D.new()
	stand.position = -box.get_center()
	stand.add_child(model)
	view.add_child(stand)
	box.position += stand.position
	var camera := Camera3D.new()
	camera.projection = Camera3D.PROJECTION_ORTHOGONAL
	view.add_child(camera)
	var from := Basis(Vector3.UP, deg_to_rad(28.0)) * Vector3(0, 0.28, -1).normalized()
	camera.transform = Transform3D(Basis(), from * 20.0).looking_at(Vector3.ZERO)
	var reach := 0.01
	var to_camera := camera.transform.affine_inverse()
	for i in 8:
		var p := to_camera * box.get_endpoint(i)
		reach = maxf(reach, maxf(absf(p.x), absf(p.y)))
	camera.size = reach * 2.0 * ROOM
	var picture := ImageTexture.create_from_image(Image.create_empty(SIZE, SIZE, false, Image.FORMAT_RGBA8))
	# How many pixels the tallest part wanted covers: what stands higher (the pike) runs out of the picture.
	var most := INF if whole <= tallest else tallest / camera.size * STUDIO
	_develop(view, picture, most)
	return picture


## Waits for the studio to draw, cuts its picture down to what was drawn, centres that and takes the studio down. Going
## by the pixels keeps the picture centred however a machine's renderer happens to place the model.
static func _develop(view: SubViewport, picture: ImageTexture, most: float) -> void:
	var tree := Engine.get_main_loop() as SceneTree
	# (deferred: the first buttons are made while the window is still setting up its children)
	tree.root.add_child.call_deferred(view)
	if DisplayServer.get_name() == "headless":
		return
	await tree.process_frame
	await tree.process_frame
	await RenderingServer.frame_post_draw
	if not is_instance_valid(view):
		return
	var shot := view.get_texture().get_image()
	view.queue_free()
	if shot == null or shot.is_empty():
		return
	shot.convert(Image.FORMAT_RGBA8)
	var framed := centred(shot, most)
	if framed != null:
		picture.update(framed)


## What is drawn in `shot`, cut out and set in the middle of a square picture, filling it but for a thin margin. Null if
## nothing is drawn. Only the lowest `most` pixels of it are kept.
static func centred(shot: Image, most := INF) -> Image:
	var used := shot.get_used_rect()
	if used.size.x <= 0 or used.size.y <= 0:
		return null
	if used.size.y > most:
		var cut := used.size.y - int(most)
		used.position.y += cut
		used.size.y -= cut
	var side := int(ceil(maxi(used.size.x, used.size.y) * 1.06))
	var square := Image.create_empty(side, side, false, Image.FORMAT_RGBA8)
	square.blit_rect(shot, used, (Vector2i(side, side) - used.size) / 2)
	square.resize(SIZE, SIZE, Image.INTERPOLATE_LANCZOS)
	return square


## The box round what shows of the model, worked out before it is in the tree.
static func _bounds(model: Node3D) -> AABB:
	var box := AABB()
	var first := true
	for m in model.find_children("*", "MeshInstance3D", true, false):
		var mi := m as MeshInstance3D
		var xf := Transform3D.IDENTITY
		var shown := mi.mesh != null
		var at: Node = mi
		while at is Node3D:
			xf = (at as Node3D).transform * xf
			shown = shown and (at as Node3D).visible
			at = at.get_parent()
		if not shown:
			continue
		var b: AABB = xf * mi.get_aabb()
		box = b if first else box.merge(b)
		first = false
	return box


## At quit (a studio still drawing hangs under the window, which frees it; freeing it here, mid-teardown, crashes).
static func release() -> void:
	_cache.clear()
