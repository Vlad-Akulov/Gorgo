extends RefCounted
## Button pictures of units and buildings, rendered once each from the same models the battlefield draws, so a picture
## always matches the thing it stands for (docs/features/icon-menus.md).

const SIZE := 128

static var _cache := {}  # "entity:owner" -> SubViewport


static func unit(kind: int, owner: int) -> Texture2D:
	var key := "u%d:%d" % [kind, owner]
	if not _cache.has(key):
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
		_cache[key] = _studio(node, 2.5 if entity == "athenian_hoplite" else INF)
	return (_cache[key] as SubViewport).get_texture()


static func building(kind: int, owner: int) -> Texture2D:
	var key := "b%d:%d" % [kind, owner]
	if not _cache.has(key):
		var entity := str(Models.building_model(kind, owner)[0])
		var node := Models.instance(entity)
		if node == null:
			node = Models.built(entity)
		if node == null:
			return null
		Models.dress(node, entity)
		_cache[key] = _studio(node)
	return (_cache[key] as SubViewport).get_texture()


## A little studio of its own: the model, one light and an orthographic camera fitted to it, drawn a single time.
static func _studio(model: Node3D, tallest := INF) -> SubViewport:
	var view := SubViewport.new()
	view.size = Vector2i(SIZE, SIZE)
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
	view.add_child(model)
	var camera := Camera3D.new()
	camera.projection = Camera3D.PROJECTION_ORTHOGONAL
	view.add_child(camera)
	var box := _bounds(model)
	box.size.y = minf(box.size.y, tallest)
	var from := Basis(Vector3.UP, deg_to_rad(28.0)) * Vector3(0, 0.28, -1).normalized()
	camera.transform = Transform3D(Basis(), box.get_center() + from * 20.0).looking_at(box.get_center())
	# The largest reach of the box across the picture, so nothing is cut off and nothing is smaller than it must be.
	var reach := 0.01
	var to_camera := camera.transform.affine_inverse()
	for i in 8:
		var p := to_camera * box.get_endpoint(i)
		reach = maxf(reach, maxf(absf(p.x), absf(p.y)))
	camera.size = reach * 1.92  # (the reach is to a corner of the box, a little past the model)
	# (deferred: the first buttons are made while the window is still setting up its children)
	(Engine.get_main_loop() as SceneTree).root.add_child.call_deferred(view)
	return view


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


## At quit: the studios hang under the window, which frees them itself (freeing them here, mid-teardown, crashes).
static func release() -> void:
	_cache.clear()
