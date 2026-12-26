## Typhon, the Gods' Giant, as both views show him (docs/features/typhon.md): the sculpt, the storm about him, the
## mountain he heaves up and throws with its shadow where it will stand, and his voice. The view moves this node;
## `tell` it each objective row of his, and it does the rest.
extends Node3D

const Skinned := preload("res://scripts/skinned_monster.gd")

const STOMP := 1  # schema.h kTyphonStomp ..
const BROOD := 2
const ROCK := 3
const ROCK_ROW := 37         # schema.h kObjTyphonRock
const WIND_SHARE := 1.8 / 2.8  # gods.h typhon_rock_wind out of wind and flight together
const RISE_S := 1.4
const TILE_M := 8.0

var _body: Node3D
var _storm: Node3D
var _bolts: Array[MeshInstance3D] = []
var _rock: Node3D            # over his head, then in the air
var _shadow: MeshInstance3D
var _ground := Callable()    # (x, z) -> height
var _act := 0
var _done := 0.0             # how far the wind-up is, 0..1
var _struck := 0.0           # 1 as a blow lands, falling away
var _aim := Vector2.ZERO
var _rock_at := -1.0         # the mountain's share of the way, 0..1; below 0: none
var _flying := false
var _age := 0.0
var _roar := 0.0             # seconds of roar left
var _next_roar := 7.0
var _from := Vector3.INF


func _init(ground := Callable()) -> void:
	_ground = ground


func _ready() -> void:
	_body = Skinned.new("typhon")
	add_child(_body)
	_storm = Node3D.new()
	add_child(_storm)
	var cloud := SphereMesh.new()
	cloud.radius = 0.8
	cloud.height = 0.9
	cloud.radial_segments = 8
	cloud.rings = 4
	var dark := StandardMaterial3D.new()
	dark.shading_mode = BaseMaterial3D.SHADING_MODE_UNSHADED
	dark.transparency = BaseMaterial3D.TRANSPARENCY_ALPHA
	dark.albedo_color = Color(0.13, 0.12, 0.2, 0.3)
	cloud.material = dark
	for i in 36:  # ragged tatters of cloud, in clumps: a round one reads as a marker from above
		var puff := MeshInstance3D.new()
		puff.mesh = cloud
		puff.cast_shadow = GeometryInstance3D.SHADOW_CASTING_SETTING_OFF
		var clump := i / 4
		var a := TAU * clump / 9.0
		var r := 5.5 + 1.2 * float(clump % 3)
		puff.position = Vector3(cos(a) * r, 12.0 + 1.6 * sin(a * 3.0), sin(a) * r) + Vector3(randf_range(-1.4, 1.4), randf_range(-0.6, 0.6), randf_range(-1.4, 1.4))
		puff.scale = Vector3(randf_range(0.5, 1.6), randf_range(0.4, 0.8), randf_range(0.5, 1.6))
		puff.rotation.y = randf() * TAU
		_storm.add_child(puff)
	var white := StandardMaterial3D.new()
	white.shading_mode = BaseMaterial3D.SHADING_MODE_UNSHADED
	white.albedo_color = Color(0.75, 0.85, 1.0)
	for i in 4:  # two forked bolts, two strokes each
		var stroke := BoxMesh.new()
		stroke.size = Vector3(0.14, 3.4, 0.14)
		var bolt := MeshInstance3D.new()
		bolt.mesh = stroke
		bolt.material_override = white
		bolt.visible = false
		_storm.add_child(bolt)
		_bolts.append(bolt)
	_rock = (_body as Object).call("_load", "cyclops_rock") as Node3D
	if _rock == null:
		_rock = Node3D.new()
	_rock.top_level = true
	_rock.visible = false
	add_child(_rock)
	var square := PlaneMesh.new()
	square.size = Vector2(TILE_M, TILE_M)
	var shade := StandardMaterial3D.new()
	shade.shading_mode = BaseMaterial3D.SHADING_MODE_UNSHADED
	shade.transparency = BaseMaterial3D.TRANSPARENCY_ALPHA
	shade.albedo_color = Color(0.05, 0.02, 0.05, 0.0)
	_shadow = MeshInstance3D.new()
	_shadow.mesh = square
	_shadow.material_override = shade
	_shadow.top_level = true
	_shadow.visible = false
	add_child(_shadow)


## His row [id, 10, x, y, left, act, percent] and the world it came in.
func tell(o: Array, w: Dictionary) -> void:
	var act := int(o[5])
	if _age < 0.1:
		_roar = 1.8
		_voice("typhon_roar", 8.0)
	if act != _act:
		if act == 0:
			_struck = 1.0
			if _act == STOMP:
				_voice("quake", 2.0)
		else:
			_voice("typhon_roar" if act != STOMP else "growl", 4.0 if act != STOMP else 6.0)
			if act == BROOD:
				_roar = 1.2
		_act = act
	_done = float(o[6]) / 100.0
	var mark: Array = []
	for row in w.get("objectives", []):
		if int(row[1]) == ROCK_ROW:
			mark = row
	if mark.is_empty():
		if _rock_at >= 0.0 and _flying:
			_voice("wallbreak", 8.0)  # down it comes
		_rock_at = -1.0
		_flying = false
		return
	_aim = Vector2(float(mark[2]), float(mark[3]))
	_rock_at = float(mark[4]) / 100.0
	_flying = int(mark[5]) != 0


func _voice(what: String, gain: float) -> void:
	var sfx := get_node_or_null("/root/Sfx")
	if sfx != null and is_inside_tree():
		sfx.call("play", what, Vector2(global_position.x, global_position.z), gain)


func _high(at: Vector2) -> float:
	return float(_ground.call(at.x, at.y)) if _ground.is_valid() else 0.0


func _process(dt: float) -> void:
	_age += dt
	_struck = maxf(0.0, _struck - dt * 2.5)
	_roar = maxf(0.0, _roar - dt)
	_next_roar -= dt
	if _next_roar <= 0.0 and _act == 0:
		_next_roar = randf_range(6.0, 10.0)
		_roar = 1.3
		_voice("typhon_roar", 5.0)
	var here := global_position
	var went := Vector2.ZERO if _from == Vector3.INF else Vector2(here.x - _from.x, here.z - _from.z)
	_from = here
	# He faces where he goes, and where he means to throw.
	var look := went if went.length() > 0.01 else Vector2.ZERO
	if _act == ROCK:
		look = _aim - Vector2(here.x, here.z)
	if look != Vector2.ZERO:
		_body.rotation.y = lerp_angle(_body.rotation.y, atan2(-look.x, -look.y), 1.0 - exp(-5.0 * dt))
	_body.position.y = -13.0 * pow(maxf(0.0, 1.0 - _age / RISE_S), 2.0)  # up out of the earth
	_body.set_meta("rear", _done if _act != 0 else 0.0)
	_body.set_meta("lunge", _struck)
	_body.set_meta("act", _act)
	_body.set_meta("roar", clampf(_roar * 2.0, 0.0, 1.0))
	_storm.rotation.y += dt * 0.9
	var flash := fmod(_age, 1.7) < 0.14
	for i in _bolts.size():
		var bolt := _bolts[i]
		if flash and not bolt.visible:
			if i % 2 == 0:
				var a := randf() * TAU
				bolt.position = Vector3(cos(a) * 5.0, 10.0, sin(a) * 5.0)
				bolt.rotation.z = randf_range(0.3, 0.6)
			else:
				bolt.position = _bolts[i - 1].position + Vector3(0.3, -2.9, 0.0)
				bolt.rotation.z = -randf_range(0.3, 0.6)
		bolt.visible = flash
	# The mountain: torn up over his head, then through the air, its shadow gathering where it will stand.
	_rock.visible = _rock_at >= 0.0
	_shadow.visible = _rock_at >= 0.0
	if _rock_at < 0.0:
		return
	var overhead := here + Vector3(0, 15.0, 0)
	var land := Vector3(_aim.x, _high(_aim), _aim.y)
	var size := 2.6
	if _flying:
		var t := clampf((_rock_at - WIND_SHARE) / (1.0 - WIND_SHARE), 0.0, 1.0)
		_rock.global_position = overhead.lerp(land, t) + Vector3(0, sin(t * PI) * 9.0, 0)
		_rock.rotate_x(dt * 3.0)
	else:
		var t := clampf(_rock_at / WIND_SHARE, 0.0, 1.0)
		_rock.global_position = here.lerp(overhead, smoothstep(0.25, 0.8, t)) + Vector3(0, 0.5, 0)
		size = lerpf(0.8, 2.6, t)
	_rock.scale = Vector3.ONE * size
	_shadow.global_position = land + Vector3(0, 0.15, 0)
	(_shadow.material_override as StandardMaterial3D).albedo_color.a = 0.15 + 0.55 * _rock_at
