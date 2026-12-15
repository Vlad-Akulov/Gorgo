extends Node3D
## Demo: loads a map, shows terrain + overlay, orbit camera.
## Controls: left-drag orbit, wheel zoom, right/middle-drag or WASD pan,
## 1 proto0, 2 Crete, 3 Troy, 4 Arcadia, 5 Archipelago, N next map, O overlay, H height x4, L Labyrinth (under Knossos),
## M monsters, G building sites and cover, [ and ] (or the slider) storm season (Archipelago), K storms off, T cycle the Troy siege (tick 0, 50 / 75 / 90 percent, fall).
## CLI (after --): --map=<path to proto0.json or map.json>  --shot=<out.png> (then quits)  --labyrinth (start in the Labyrinth view)
##   --tick=N (siege tick, Troy)  --sites  --nooverlay  --season=N  --cam=x,y,dist[,yaw,pitch]  (look at world point x,y metres from dist metres; angles in radians)

const MAPS := {
	KEY_1: "../maps/proto0.json",
	KEY_2: "../maps/crete_proto/map.json",
	KEY_3: "../maps/troy_proto/map.json",
	KEY_4: "../maps/arcadia_proto/map.json",
	KEY_5: "../maps/archipelago_proto/map.json",
}
const MAP_ORDER := [KEY_1, KEY_2, KEY_3, KEY_4, KEY_5]

var data: MapData
var terrain_node: Node3D
var world: MapWorld
var tick := 0
var tick_accum := 0.0
var start_in_labyrinth := false
var overlay_node: Node3D
var cam: Camera3D
var target := Vector3.ZERO
var yaw := 0.6
var pitch := -0.9
var dist := 300.0
var exaggeration := 1.0
var shot_path := ""
var label: Label
var season_slider: HSlider
var show_sites := false
var hide_overlay := false
var season := -1
var siege_tick := 0
var siege_step := 0
var cam_override: Array = []
var current_key := KEY_2


static func resolve(rel: String) -> String:
	if rel.is_absolute_path():
		return rel
	return ProjectSettings.globalize_path("res://").path_join(rel).simplify_path()


func _ready() -> void:
	var path := MAPS[KEY_2]
	for a in OS.get_cmdline_user_args():
		if a.begins_with("--map="):
			path = a.substr(6)
		elif a.begins_with("--shot="):
			shot_path = a.substr(7)
		elif a == "--labyrinth":
			start_in_labyrinth = true
		elif a == "--nooverlay":
			hide_overlay = true
		elif a == "--sites":
			show_sites = true
		elif a.begins_with("--tick="):
			siege_tick = int(a.substr(7))
		elif a.begins_with("--season="):
			season = int(a.substr(9))
		elif a.begins_with("--cam="):
			for v in a.substr(6).split(","):
				cam_override.append(float(v))
	var env := WorldEnvironment.new()
	var e := Environment.new()
	e.background_mode = Environment.BG_COLOR
	e.background_color = Color(0.55, 0.7, 0.9)
	e.ambient_light_source = Environment.AMBIENT_SOURCE_COLOR
	e.ambient_light_color = Color(0.7, 0.7, 0.75)
	env.environment = e
	add_child(env)
	var sun := DirectionalLight3D.new()
	sun.rotation_degrees = Vector3(-55, -30, 0)
	add_child(sun)
	cam = Camera3D.new()
	cam.near = 2.0
	cam.far = 20000.0
	add_child(cam)
	var layer := CanvasLayer.new()
	label = Label.new()
	label.position = Vector2(8, 8)
	layer.add_child(label)
	season_slider = HSlider.new()
	season_slider.min_value = -1
	season_slider.max_value = 15
	season_slider.step = 1
	season_slider.value = season
	season_slider.position = Vector2(8, 96)
	season_slider.custom_minimum_size = Vector2(260, 20)
	season_slider.focus_mode = Control.FOCUS_NONE
	season_slider.value_changed.connect(func(v: float) -> void: _set_season(int(v)))
	layer.add_child(season_slider)
	add_child(layer)
	_load(path)
	if shot_path != "":
		await get_tree().process_frame
		await get_tree().process_frame
		await get_tree().process_frame
		get_viewport().get_texture().get_image().save_png(shot_path)
		get_tree().quit()


func _load(path: String) -> void:
	if world:
		world.queue_free()
	var map_path := resolve(path)
	world = MapWorld.new()
	world.exaggeration = exaggeration
	add_child(world)
	var assets := map_path.get_base_dir().path_join("../../assets").simplify_path()
	if map_path.ends_with("proto0.json"):
		assets = map_path.get_base_dir().path_join("../assets").simplify_path()
	world.load_map(map_path, assets, 1, 0, tick)
	data = world.data
	if not data.ok():
		label.text = "LOAD FAILED:\n" + "\n".join(data.errors)
		push_error(label.text)
		return
	if not world.errors.is_empty():
		push_warning("map loaded with problems: " + "; ".join(world.errors))
	if start_in_labyrinth and world.labyrinth_node != null:
		world.show_labyrinth(true)
	world.show_sites = show_sites
	world.season = season
	world.add_siege(siege_tick)
	overlay_node = world.add_overlay()
	overlay_node.visible = not hide_overlay
	var s := data.size_m()
	target = Vector3(s.x * 0.5, 0, s.y * 0.5)
	dist = maxf(s.x, s.y) * 0.8
	if cam_override.size() >= 3:
		target = Vector3(cam_override[0], 0, cam_override[1])
		dist = cam_override[2]
		if cam_override.size() >= 5:
			yaw = cam_override[3]
			pitch = cam_override[4]
	season_slider.visible = data.season_count() > 0
	_update_label()
	_update_cam()


func _update_label() -> void:
	var t := "%s  %dx%d tiles of %s m  (%s)\n1-5 / N switch map, O overlay, H height x4, G sites, [ ] season, drag to orbit" % [
		data.map_name, data.width, data.height, data.tile_m, data.format_kind]
	if world.sites != null:
		t += "\nsites %s: %d plots, %d cover" % ["ON" if show_sites else "off", world.sites.plots.size(), world.sites.cover.size()]
	if data.season_count() > 0:
		t += "\nstorm season %s: cut %s, announced %s" % [
			"none" if season < 0 else str(season), ",".join(data.cut_lanes(season)), ",".join(data.announced_cut_lanes(season))]
	if data.has_siege():
		var st := data.siege_state(siege_tick)
		t += "\nsiege tick %d: %s, breach %d, walls %d%%, falls in %d ticks (T cycles)" % [
			siege_tick, st["phase"], st["breach_stage"], roundi(st["wall_integrity"] * 100.0), st["ticks_to_fall"]]
	if not world.errors.is_empty():
		t += "\nPROBLEMS: " + "; ".join(world.errors)
	label.text = t


func _set_season(i: int) -> void:
	season = clampi(i, -1, maxi(data.season_count() - 1, -1)) if data != null else i
	if world:
		world.set_season(season)
	if season_slider and int(season_slider.value) != season:
		season_slider.set_value_no_signal(season)
	if data != null:
		_update_label()


func _update_cam() -> void:
	var dir := Vector3(cos(pitch) * sin(yaw), -sin(pitch), cos(pitch) * cos(yaw))
	cam.position = target + dir * dist
	cam.look_at(target, Vector3.UP)


func _unhandled_input(ev: InputEvent) -> void:
	if ev is InputEventMouseMotion:
		var mm := ev as InputEventMouseMotion
		if mm.button_mask & MOUSE_BUTTON_MASK_LEFT:
			yaw -= mm.relative.x * 0.005
			pitch = clampf(pitch - mm.relative.y * 0.005, -1.5, -0.05)
		elif mm.button_mask & (MOUSE_BUTTON_MASK_RIGHT | MOUSE_BUTTON_MASK_MIDDLE):
			var right := cam.global_transform.basis.x
			var fwd := Vector3(-sin(yaw), 0, -cos(yaw))
			target += (-right * mm.relative.x + fwd * mm.relative.y) * dist * 0.002
		_update_cam()
	elif ev is InputEventMouseButton and ev.pressed:
		if ev.button_index == MOUSE_BUTTON_WHEEL_UP:
			dist *= 0.9
		elif ev.button_index == MOUSE_BUTTON_WHEEL_DOWN:
			dist *= 1.1
		_update_cam()
	elif ev is InputEventKey and ev.pressed and not ev.echo:
		if MAPS.has(ev.keycode):
			current_key = ev.keycode
			_load(MAPS[ev.keycode])
		elif ev.keycode == KEY_N:
			current_key = MAP_ORDER[(MAP_ORDER.find(current_key) + 1) % MAP_ORDER.size()]
			_load(MAPS[current_key])
		elif ev.keycode == KEY_G and world:
			show_sites = not show_sites
			world.show_sites = show_sites
			_update_label()
		elif ev.keycode == KEY_T and world and data.has_siege():
			var ticks: Array[int] = [0]
			for b in data.siege["breach_ticks"]:
				ticks.append(b)
			ticks.append(data.siege["fall_tick"])
			siege_step = (siege_step + 1) % ticks.size()
			siege_tick = ticks[siege_step]
			world.set_siege_tick(siege_tick)
			_update_label()
		elif ev.keycode == KEY_BRACKETRIGHT:
			_set_season(season + 1)
		elif ev.keycode == KEY_BRACKETLEFT:
			_set_season(season - 1)
		elif ev.keycode == KEY_K:
			_set_season(-1)
		elif ev.keycode == KEY_O and overlay_node:
			overlay_node.visible = not overlay_node.visible
		elif ev.keycode == KEY_L and world and world.labyrinth_node:
			world.show_labyrinth(not world.labyrinth_node.visible)
		elif ev.keycode == KEY_M and world and world.monsters_node:
			world.monsters_node.visible = not world.monsters_node.visible
		elif ev.keycode == KEY_H:
			exaggeration = 4.0 if exaggeration == 1.0 else 1.0
			_load(data.source_path)


func _process(delta: float) -> void:
	tick_accum += delta
	while tick_accum >= 0.05:  # 20 Hz sim ticks drive the roaming monsters
		tick_accum -= 0.05
		tick += 1
		if world:
			world.set_tick(tick)
	var v := Vector3.ZERO
	var fwd := Vector3(-sin(yaw), 0, -cos(yaw))
	var right := Vector3(fwd.z * -1.0, 0, fwd.x)
	if Input.is_key_pressed(KEY_W): v += fwd
	if Input.is_key_pressed(KEY_S): v -= fwd
	if Input.is_key_pressed(KEY_D): v += right
	if Input.is_key_pressed(KEY_A): v -= right
	if v != Vector3.ZERO:
		target += v.normalized() * dist * 0.5 * delta
		_update_cam()
