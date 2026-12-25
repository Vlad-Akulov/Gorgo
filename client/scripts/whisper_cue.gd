class_name WhisperCue
extends CanvasLayer
## The Gods' whispers in the Labyrinth (game/include/gorgo/game/gods.h, "Whispers"): a chime heard at a place, and a line
## saying which way it came from. It may point at a goal or at the Minotaur; the Gods decide, and the cue is the same.
## Objective rows of kind 11: [id, 11, x, y, time_left_pct, 0, 0].

static var _wav: AudioStreamWAV

var _label: Label
var _seen := {}
var _shown := 0.0


func _ready() -> void:
	layer = 65
	_label = UiKit.label("", UiKit.FONT_HEAD, Color(0.85, 0.9, 1.0))
	_label.set_anchors_preset(Control.PRESET_CENTER_BOTTOM)
	_label.grow_horizontal = Control.GROW_DIRECTION_BOTH
	_label.offset_top = -170
	_label.visible = false
	add_child(_label)


func _process(dt: float) -> void:
	_shown = maxf(0.0, _shown - dt)
	_label.visible = _shown > 0.0


## Call every frame with the world and the camera; new cue rows ring once.
func listen(world: Dictionary, cam: Camera3D, parent: Node3D) -> void:
	var live := {}  # only rows still there: a rematch hands the same ids out again
	for o in world.get("objectives", []):
		if int(o[1]) != 11:
			continue
		live[int(o[0])] = true
		if _seen.has(int(o[0])):
			continue
		var at := Vector3(float(o[2]), 1.6, float(o[3]))
		_ring(parent, at)
		if cam != null:
			var local := cam.global_transform.basis.inverse() * (at - cam.global_position)
			var a := rad_to_deg(atan2(local.x, -local.z))
			var where := "ahead" if absf(a) < 45.0 else ("to your right" if a >= 45.0 and a < 135.0 else ("to your left" if a <= -45.0 and a > -135.0 else "behind you"))
			_label.text = "A whisper %s: Athena's, or Apate's deceit..." % where
			_shown = 3.0
	_seen = live


func _ring(parent: Node3D, at: Vector3) -> void:
	if not Sfx.enabled:  # muted means muted: the line on screen still says where it came from
		return
	var p := AudioStreamPlayer3D.new()
	p.stream = _chime()
	p.volume_db = Sfx.master_db - Settings.DEFAULT_VOLUME_DB
	p.unit_size = 10.0
	p.max_distance = 60.0
	parent.add_child(p)
	p.global_position = at
	p.finished.connect(p.queue_free)
	p.play()


static func _chime() -> AudioStreamWAV:
	if _wav != null:
		return _wav
	var rate := 22050
	var n := int(rate * 0.8)
	var data := PackedByteArray()
	data.resize(n * 2)
	for i in n:
		var t := float(i) / rate
		var env := exp(-4.0 * t) * minf(1.0, t * 80.0)
		var v := (sin(TAU * 660.0 * t) + 0.6 * sin(TAU * 990.0 * t) + 0.3 * sin(TAU * 1320.0 * t)) * env * 0.35
		data.encode_s16(i * 2, int(clampf(v, -1.0, 1.0) * 32767.0))
	_wav = AudioStreamWAV.new()
	_wav.format = AudioStreamWAV.FORMAT_16_BITS
	_wav.mix_rate = rate
	_wav.stereo = false
	_wav.data = data
	return _wav
