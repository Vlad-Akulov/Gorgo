extends CanvasLayer
## The weather and light of a world event (world_events_hud.gd), for every seat: a faint tint over the world, things
## falling or rising through the air, a sound when it begins and, in rain, a bed of it. It sits under every HUD and
## draws no words. Nothing shows underground, where the sky cannot be seen.

## kind -> tint (alpha is its strength), what drifts, how many, its colour.
const LOOKS := {
	1: {"tint": Color(0.25, 0.18, 0.15, 0.08)},                                                                     # wolf pack
	2: {"tint": Color(0.2, 0.3, 0.6, 0.10), "drift": "glint", "n": 26, "col": Color(0.75, 0.95, 1.0)},              # fallen star
	3: {"tint": Color(1.0, 0.8, 0.3, 0.06), "drift": "fleck", "n": 60, "col": Color(1.0, 0.75, 0.35)},              # festival
	4: {"tint": Color(1.0, 0.65, 0.2, 0.06), "drift": "glint", "n": 34, "col": Color(1.0, 0.8, 0.35)},              # rich vein
	5: {"tint": Color(0.1, 0.15, 0.3, 0.20), "drift": "rain", "n": 160, "col": Color(0.75, 0.82, 1.0)},             # sea storm
	6: {"tint": Color(0.12, 0.18, 0.28, 0.22), "drift": "rain", "n": 300, "col": Color(0.8, 0.87, 1.0)},            # downpour
	7: {"tint": Color(0.2, 0.9, 0.5, 0.07), "drift": "rise", "n": 50, "col": Color(0.65, 1.0, 0.75)},               # springs
	8: {"tint": Color(1.0, 0.85, 0.4, 0.05), "drift": "glint", "n": 22, "col": Color(1.0, 0.9, 0.55)},              # market day
	9: {"tint": Color(1.0, 0.78, 0.2, 0.09), "drift": "fleck", "n": 55, "col": Color(0.95, 0.85, 0.35)},            # harvest
	10: {"tint": Color(0.55, 0.0, 0.05, 0.22)},                                                                     # blood moon
	11: {"tint": Color(1.0, 0.4, 0.1, 0.07), "drift": "rise", "n": 45, "col": Color(1.0, 0.55, 0.2)},               # games of Ares
	12: {"tint": Color(0.55, 0.35, 1.0, 0.09), "drift": "rise", "n": 40, "col": Color(0.9, 0.82, 1.0)},             # favor of Olympus
	13: {"tint": Color(0.45, 0.3, 0.15, 0.10), "drift": "fleck", "n": 40, "col": Color(0.55, 0.42, 0.28)},          # tremors
	14: {"tint": Color(0.05, 0.2, 0.45, 0.16), "drift": "rain", "n": 120, "col": Color(0.6, 0.8, 1.0)},             # Poseidon
	15: {"tint": Color(0.55, 0.15, 0.4, 0.14), "drift": "rise", "n": 50, "col": Color(1.0, 0.65, 0.85)},            # Circe
	16: {"tint": Color(0.2, 0.32, 0.12, 0.14), "drift": "fleck", "n": 30, "col": Color(0.6, 0.68, 0.5)},           # the Gorgon
	17: {"tint": Color(0.08, 0.14, 0.16, 0.26), "drift": "rise", "n": 35, "col": Color(0.75, 0.85, 0.8)},          # the restless dead
	18: {"tint": Color(0.5, 0.1, 0.55, 0.15), "drift": "fleck", "n": 60, "col": Color(0.85, 0.4, 0.75)},           # the revel
	19: {"tint": Color(0.7, 0.25, 0.02, 0.18), "drift": "rise", "n": 70, "col": Color(1.0, 0.5, 0.1)},              # wildfire
	20: {"tint": Color(0.7, 0.85, 1.0, 0.22), "drift": "rain", "n": 110, "col": Color(1.0, 1.0, 1.0)},              # winter
}
## The sound each begins with, after the event horn: name in sfx.gd, pitch.
const OPENS := {
	1: ["howl", 1.0], 2: ["daimon", 1.3], 3: ["bell", 1.2], 4: ["pick", 0.8], 5: ["thunder", 0.8], 6: ["thunder", 1.0],
	7: ["daimon", 1.0], 8: ["coins", 1.0], 9: ["bell", 0.8], 10: ["howl", 0.65], 11: ["horn", 1.25], 12: ["godpower", 1.2],
	13: ["quake", 1.0], 14: ["quake", 0.7], 15: ["daimon", 0.6], 16: ["daimon", 0.45], 17: ["howl", 0.5], 18: ["horn", 0.7], 19: ["quake", 1.4], 20: ["howl", 1.3],
}
const WET := [5, 6]
const FADE_S := 2.0

var kind := 0       # what is on screen now (it outlives the event by the fade)
var strength := 0.0
var _sky: Control
var _bits: Array = []   # [x, y, speed, phase], x and y as fractions of the window
var _rain: AudioStreamPlayer
var _open_in := 0.0
var _open_kind := 0
var _t := 0.0


func _ready() -> void:
	layer = -1  # over the world, under every HUD
	process_mode = Node.PROCESS_MODE_ALWAYS
	_sky = Control.new()
	_sky.set_anchors_preset(Control.PRESET_FULL_RECT)
	_sky.mouse_filter = Control.MOUSE_FILTER_IGNORE
	_sky.draw.connect(_draw_sky)
	add_child(_sky)
	_rain = AudioStreamPlayer.new()
	add_child(_rain)


## An event has just begun: its own sound, a beat after the horn.
func opening(event_kind: int) -> void:
	_open_kind = event_kind
	_open_in = 2.1  # (after the horn and clear of the gap sfx.gd leaves between announcements)


## The kind that should be showing: the running one, unless there is no world, the match is over, or there
## is no sky (the Argo, the Labyrinth).
func _wanted() -> int:
	if Net.render_world.is_empty() or Net.get_meta("argo", false) or int((Net.render_world.get("match", {}) as Dictionary).get("phase", 1)) == 2:
		return 0
	var cam := get_viewport().get_camera_3d()
	if cam != null and MazeView.inside(cam.global_position.x):
		return 0
	var k := int(get_parent().get("active"))
	return k if LOOKS.has(k) else 0


func _process(dt: float) -> void:
	_t += dt
	var want := _wanted()
	if want != 0 and want != kind and strength <= 0.0:
		kind = want
		_scatter(int(LOOKS[kind].get("n", 0)))
	strength = move_toward(strength, 1.0 if want == kind and kind != 0 else 0.0, dt / FADE_S)
	if strength <= 0.0:
		kind = 0
	if _open_in > 0.0:
		_open_in -= dt
		if _open_in <= 0.0 and _wanted() == _open_kind and OPENS.has(_open_kind):
			Sfx.play(str(OPENS[_open_kind][0]), null, -2.0, float(OPENS[_open_kind][1]))
	_sound()
	_sky.visible = strength > 0.0
	if _sky.visible:
		_sky.queue_redraw()


func _sound() -> void:
	var on := Sfx.enabled and strength > 0.0 and WET.has(kind)
	if not on:
		if _rain.playing:
			_rain.stop()
		return
	_rain.volume_db = lerpf(-40.0, -13.0 if kind == 6 else -16.0, strength) + Sfx.master_db
	if not _rain.playing:
		_rain.stream = Sfx._stream("rain")
		_rain.play()


func _scatter(n: int) -> void:
	_bits.clear()
	var rng := RandomNumberGenerator.new()
	rng.seed = 7 + kind
	for i in n:
		_bits.append([rng.randf(), rng.randf(), rng.randf_range(0.6, 1.4), rng.randf() * TAU])


func _draw_sky() -> void:
	if kind == 0:
		return
	var look: Dictionary = LOOKS[kind]
	var size := _sky.size
	var tint: Color = look["tint"]
	tint.a *= strength
	_sky.draw_rect(Rect2(Vector2.ZERO, size), tint)
	var drift := str(look.get("drift", ""))
	if drift == "":
		return
	var col: Color = look["col"]
	var k := size.y / 900.0
	for b in _bits:
		var sp: float = b[2]
		var ph: float = b[3]
		var x: float = b[0]
		var y: float = b[1]
		match drift:
			"rain":
				var p := Vector2(fposmod(x - _t * 0.12 * sp, 1.0) * size.x, fposmod(y + _t * 1.5 * sp, 1.0) * size.y)
				_sky.draw_line(p, p + Vector2(-4.0, 34.0) * sp * k, Color(col, 0.38 * strength), 1.4)
			"rise":
				var p := Vector2((x + 0.008 * sin(_t * 1.7 + ph)) * size.x, fposmod(y - _t * 0.07 * sp, 1.0) * size.y)
				_sky.draw_circle(p, 2.6 * sp * k, Color(col, strength * (0.35 + 0.3 * sin(_t * 3.0 + ph))))
			"fleck":
				var p := Vector2(fposmod(x + _t * 0.03 * sp + 0.02 * sin(_t * 2.0 + ph), 1.0) * size.x, fposmod(y + _t * 0.09 * sp, 1.0) * size.y)
				var d := Vector2.from_angle(_t * 2.0 * sp + ph) * 4.0 * sp * k
				_sky.draw_line(p - d, p + d, Color(col, 0.7 * strength), 3.0 * k)
			"glint":
				var lit := pow(maxf(0.0, sin(_t * 2.0 * sp + ph)), 6.0)
				var p := Vector2(x * size.x, y * size.y)
				var r := 9.0 * sp * k * lit
				_sky.draw_line(p - Vector2(r, 0), p + Vector2(r, 0), Color(col, lit * strength), 1.5)
				_sky.draw_line(p - Vector2(0, r), p + Vector2(0, r), Color(col, lit * strength), 1.5)
