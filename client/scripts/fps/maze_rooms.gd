class_name MazeRooms
extends Node3D
## Gives each of the Labyrinth's 49 rooms its own look (maze_host.h RoomKind, one hex digit per room in the "maze"
## message), so a hero can tell rooms apart while the hallways move. Everything here lies flat on the floor, hangs from
## the ceiling or is painted on a wall: none of it has a hitbox, so none of it may stand where a hero walks.

enum { CHAMBER, DOOR, VAULT, DEN, SHRINE, TREASURE, FLOODED, GARDEN, OSSUARY, BULL, STARLIT, LAMPS, TRAP, KING, SOWN, BLOOD, RACE }

## A trap room's beat (maze_host.h): the floor glows from WARN to the end, the spikes are up just after 0.
const TRAP_BEAT := 100
const TRAP_WARN := 70
const TRAP_UP := 12
const TRAP_HALF := 3.5

const FLOOR := MazeView.FLOOR_TOP
const HALF := 5.45      # from a room's middle to just off its wall faces
const PANEL_AT := 3.6   # wall paintings sit this far either side of a wall's middle, clear of the hallway mouth
const KING_M := 2.0     # how near counts (maze_host.h)
const SOWN_M := 2.5
const PROMPT_M := 6.0   # this near a room's mark, the hero is told what standing there does
const BLOOD_M := 2.0
const STONE_M := 1.3
const STONE_GAP := 4.0
const LIGHTS := 4       # the compatibility renderer lights an object with few lamps: they follow the hero room to room

## Lamp colour per kind.
const GLOW := {VAULT: Color(1.0, 0.8, 0.35), DEN: Color(1.0, 0.3, 0.2), SHRINE: Color(0.45, 0.7, 1.0),
	TREASURE: Color(1.0, 0.75, 0.3), CHAMBER: Color(1.0, 0.45, 0.25), FLOODED: Color(0.3, 0.75, 0.9), GARDEN: Color(0.5, 0.95, 0.45),
	OSSUARY: Color(0.75, 0.8, 0.9), BULL: Color(1.0, 0.55, 0.35), STARLIT: Color(0.65, 0.7, 1.0), LAMPS: Color(1.0, 0.7, 0.35), TRAP: Color(1.0, 0.45, 0.3),
	KING: Color(1.0, 0.72, 0.15), SOWN: Color(0.6, 1.0, 0.55), BLOOD: Color(1.0, 0.18, 0.12), RACE: Color(0.55, 0.95, 0.9)}
## The objective rows the marks answer to (schema.h kObjKing, kObjSown, kObjBlood, kObjRace).
const MARKS := {31: KING, 32: SOWN, 35: BLOOD, 36: RACE}

var kinds := ""
var _lamps: Array[OmniLight3D] = []
var _lit: Array = []  # [room middle, colour]
var _cache := {}
var _traps := {}  # room -> {glow: a material per half, spikes, flames: a node per half, stage}
var _plates := {}  # a MARKS kind -> {ring: material, chest, row: its objective row, stones and beam for RACE}
var carries_gold := false


## Room middle in world metres.
static func middle(room: int) -> Vector3:
	@warning_ignore("integer_division")
	return Vector3(MazeView.SHIFT + 10.5 + 24.0 * (room % 7), 0, 10.5 + 24.0 * (room / 7))


func build(k: String) -> void:
	kinds = k
	for room in mini(k.length(), 49):
		var kind := "0123456789abcdefg".find(k[room])  # maze_host.h RoomKind
		if not GLOW.has(kind):
			continue
		var r := Node3D.new()
		r.name = "Room%d" % room
		r.position = middle(room)
		add_child(r)
		_lit.append([r.position, GLOW[kind]])
		_dress(r, kind, room)
	for i in LIGHTS:
		var l := OmniLight3D.new()
		l.omni_range = 11.0
		l.light_energy = 1.3
		l.visible = false
		add_child(l)
		_lamps.append(l)


## The rooms' marks (MARKS): [id, kind, x, y, held or time-left percent, state, extra] (schema.h says which).
func update_plates(objectives: Array) -> void:
	for o in objectives:
		var kind: int = MARKS.get(int(o[1]), -1)
		if not _plates.has(kind):
			continue
		var p: Dictionary = _plates[kind]
		var was: Array = p.row
		p.row = o
		if kind == RACE:
			_update_race(p, o, was)
			continue
		if kind == BLOOD and not was.is_empty() and int(o[5]) > int(was[5]):
			_sound("hurt", Vector2(float(o[2]), float(o[3])))
			_sound("coins", Vector2(float(o[2]), float(o[3])))
		(p.ring as StandardMaterial3D).albedo_color.a = 0.0 if int(o[4]) == 0 else 0.15 + 0.6 * float(o[4]) / 100.0
		if kind == KING:
			(p.chest as Node3D).visible = int(o[5]) == 0
			carries_gold = int(o[5]) == 2
			if not was.is_empty() and int(was[5]) == 0 and int(o[5]) != 0:
				_sound("bellow", Vector2(float(o[2]), float(o[3])))  # he has heard it go


## The middle ring fills as the start is held; then one stone at a time shines, dimming as its time runs out.
func _update_race(p: Dictionary, o: Array, was: Array) -> void:
	var at := Vector2(float(o[2]), float(o[3]))
	var state := int(o[5])
	var running := state >= 1 and state <= 9
	var left := float(o[4]) / 100.0
	(p.ring as StandardMaterial3D).albedo_color.a = 0.15 + 0.6 * left if state == 0 and left > 0.0 else 0.0
	var stones: Array = p.stones
	for i in 9:
		var m: StandardMaterial3D = stones[i]
		if m != null:
			m.emission_energy_multiplier = 1.6 if running and i == state - 1 else (0.5 if state == 10 else 0.0)
	var beam: Node3D = p.beam
	beam.visible = running
	if running:
		var i := state - 1
		beam.position = Vector3((i % 3 - 1) * STONE_GAP, 0, (i / 3 - 1) * STONE_GAP)
		beam.scale = Vector3(0.3 + 0.7 * left, 1, 0.3 + 0.7 * left)
	if was.is_empty():
		return
	var before := int(was[5])
	if state == 10 and before != 10:
		_sound("fanfare", at)
	elif running and state != before:
		_sound("bell", at)
	elif state == 0 and before >= 1 and before <= 9:
		_sound("buzz", at)


## What standing where the hero is would do, or nothing.
func prompt_at(x: float, y: float) -> String:
	for kind in _plates:
		var p: Dictionary = _plates[kind]
		var o: Array = p.row
		if o.is_empty() or Vector2(x - float(o[2]), y - float(o[3])).length() > PROMPT_M:
			continue
		if kind == KING and int(o[5]) == 0:
			return "Stand by the gold to take it\nThe bull will know where you are, and only the way out pays"
		if kind == BLOOD and int(o[5]) < 3:
			if int(o[6]) == 1:
				return "You are too weak to give any more"
			return "Stand on the altar\nAres takes a third of your health\nGift %d of 3, worth %d Drachma" % [int(o[5]) + 1, 40 * (int(o[5]) + 1)]
		if kind == RACE and int(o[5]) != 10:
			if int(o[5]) == 0:
				return "Stand in the middle to race Hermes\nTouch 8 lit stones in time\nfor 100 Drachma"
			return "%d of 8" % int(o[6])
		if kind == SOWN and int(o[5]) < 3 and int(o[6]) == 0:
			return "Stand in the middle to wake the dead\nWave %d of 3, worth %d Drachma" % [int(o[5]) + 1, 60 << int(o[5])]
	return ""


func _sound(name: String, at: Vector2) -> void:
	var sfx := get_node_or_null("/root/Sfx")  # (looked up: tool scripts load this class without the autoloads)
	if sfx != null:
		sfx.call("play", name, at, 4.0)


## The trap rows of the world's objectives (kind 25): [id, kind, x, y, phase, ...].
func update_traps(objectives: Array) -> void:
	for o in objectives:
		if int(o[1]) != 25:
			continue
		var room := clampi(roundi((float(o[2]) - MazeView.SHIFT - 10.5) / 24.0), 0, 6) + 7 * clampi(roundi((float(o[3]) - 10.5) / 24.0), 0, 6)
		if not _traps.has(room):
			continue
		var t: Dictionary = _traps[room]
		var phase := int(o[4])
		var fire := int(o[5]) != 0
		# Spikes strike the whole plate at 0; fire takes the west half at 0 and the east half midway.
		var beats := [phase, (phase + TRAP_BEAT / 2) % TRAP_BEAT] if fire else [phase, phase]
		for half in 2:
			var p: int = beats[half]
			var warn := clampf(float(p - TRAP_WARN) / float(TRAP_BEAT - TRAP_WARN), 0.0, 1.0)
			var glow: StandardMaterial3D = t.glow[half]
			glow.albedo_color.a = 0.75 if p < TRAP_UP else warn * 0.7
			(t.flames[half] as Node3D).visible = fire and p < TRAP_UP
		(t.spikes as Node3D).position.y = FLOOR if not fire and phase < TRAP_UP else FLOOR - 0.95
		_trap_sounds(room, fire, phase, Vector2(float(o[2]), float(o[3])))


## Heard as well as seen (the plate is underfoot, out of view): a grinding as it arms, then the blow.
func _trap_sounds(room: int, fire: bool, phase: int, at: Vector2) -> void:
	var t: Dictionary = _traps[room]
	var beat := TRAP_BEAT / 2 if fire else TRAP_BEAT
	var now := 2 if phase % beat < TRAP_UP else (1 if phase % beat >= beat - (TRAP_BEAT - TRAP_WARN) else 0)
	if now == int(t.stage):
		return
	t.stage = now
	var sfx := get_node_or_null("/root/Sfx")  # (looked up: tool scripts load this class without the autoloads)
	if sfx != null and now > 0:
		var on_it: bool = (sfx.call("_listener") as Vector2).distance_to(at) < TRAP_HALF * 1.5  # then no pillar muffles it
		sfx.call("play", "trap_arm" if now == 1 else ("trap_fire" if fire else "trap_spikes"), null if on_it else at, 1.0)


## Spikes under a slab floor: the plate they rise through is framed in bronze, so the safe rim is plain to see.
func _trap(r: Node3D, room: int) -> void:
	_floor(r, _tex("slabs"), 10.9, 0.01)
	var side := TRAP_HALF * 2.0
	for i in 4:
		var turn := Basis(Vector3.UP, i * PI * 0.5)
		var bar := BoxMesh.new()
		bar.size = Vector3(side + 0.2, 0.05, 0.2)
		_mesh(r, bar, _mat(Color(0.55, 0.38, 0.16), 0.2)).transform = Transform3D(turn, turn * Vector3(0, FLOOR + 0.04, TRAP_HALF))
	var glow := []
	var flames := []
	for half in 2:  # west, east
		var plate := PlaneMesh.new()
		plate.size = Vector2(TRAP_HALF, side)
		var m := StandardMaterial3D.new()
		m.render_priority = 1  # after the painted floor, which also blends: each half's middle sits to one side of it
		m.albedo_color = Color(1.0, 0.15, 0.05, 0.0)
		m.transparency = BaseMaterial3D.TRANSPARENCY_ALPHA
		m.shading_mode = BaseMaterial3D.SHADING_MODE_UNSHADED
		_mesh(r, plate, m).position = Vector3((half - 0.5) * TRAP_HALF, FLOOR + 0.03, 0)
		glow.append(m)
		var f := Node3D.new()
		f.visible = false
		r.add_child(f)
		flames.append(f)
	var spikes := Node3D.new()
	spikes.position.y = FLOOR - 0.95
	r.add_child(spikes)
	var cone := CylinderMesh.new()
	cone.top_radius = 0.0
	cone.bottom_radius = 0.11
	cone.height = 0.9
	cone.radial_segments = 5
	var flame := CylinderMesh.new()
	flame.top_radius = 0.0
	flame.bottom_radius = 0.34
	flame.height = 1.7
	flame.radial_segments = 6
	var fire := StandardMaterial3D.new()
	fire.render_priority = 2  # over the glowing plate
	fire.albedo_color = Color(1.0, 0.55, 0.1, 0.8)
	fire.transparency = BaseMaterial3D.TRANSPARENCY_ALPHA
	fire.shading_mode = BaseMaterial3D.SHADING_MODE_UNSHADED
	var hole := CylinderMesh.new()
	hole.top_radius = 0.13
	hole.bottom_radius = 0.13
	hole.height = 0.02
	hole.radial_segments = 8
	for x in 6:
		for z in 6:
			var at := Vector3(-2.75 + 1.1 * x, 0, -2.75 + 1.1 * z)
			_mesh(r, hole, _mat(Color(0.06, 0.05, 0.05), 0.0)).position = at + Vector3(0, FLOOR + 0.025, 0)
			_mesh(spikes, cone, _mat(Color(0.75, 0.72, 0.66), 0.15)).position = at + Vector3(0, 0.45, 0)
			_mesh(flames[0 if x < 3 else 1], flame, fire).position = at + Vector3(0, FLOOR + 0.85, 0)
	_traps[room] = {"glow": glow, "spikes": spikes, "flames": flames, "stage": 0}


## The mark that fills in while the hero stands for it: dark until then.
func _ring(r: Node3D, radius: float, c: Color) -> StandardMaterial3D:
	var m := CylinderMesh.new()
	m.top_radius = radius
	m.bottom_radius = radius
	m.height = 0.02
	m.radial_segments = 32
	var mat := StandardMaterial3D.new()
	mat.render_priority = 1  # after the painted floor, which also blends
	mat.albedo_color = Color(c, 0.0)
	mat.transparency = BaseMaterial3D.TRANSPARENCY_ALPHA
	mat.shading_mode = BaseMaterial3D.SHADING_MODE_UNSHADED
	_mesh(r, m, mat).position.y = FLOOR + 0.03
	return mat


## Puts the lamps in the rooms nearest `at`.
func light_near(at: Vector3) -> void:
	if _lit.is_empty() or _lamps.is_empty() or at.x < MazeView.SHIFT * 0.5:
		return
	_lit.sort_custom(func(a: Array, b: Array) -> bool: return (a[0] as Vector3).distance_squared_to(at) < (b[0] as Vector3).distance_squared_to(at))
	for i in mini(_lamps.size(), _lit.size()):
		_lamps[i].position = (_lit[i][0] as Vector3) + Vector3(0, 3.6, 0)
		_lamps[i].light_color = _lit[i][1]
		_lamps[i].visible = true


func _dress(r: Node3D, kind: int, room: int) -> void:
	var rng := RandomNumberGenerator.new()
	rng.seed = 7001 + room
	match kind:
		TRAP:
			_trap(r, room)
		KING:
			_floor(r, _tex("gold"), 10.0, 0.012)
			_panels(r, _tex("labrys"), Vector2(2.4, 3.0), 2.4)
			var chest := MazeView.make_hoard()
			r.add_child(chest)
			_plates[KING] = {"ring": _ring(r, KING_M, Color(1.0, 0.8, 0.2)), "chest": chest, "row": []}
		SOWN:  # turned earth, the dragon's teeth lying in it
			_floor(r, _tex("earth"), 10.0, 0.012)
			_panels(r, _tex("skulls"), Vector2(2.8, 2.8), 1.9)
			var tooth := CylinderMesh.new()
			tooth.top_radius = 0.0
			tooth.bottom_radius = 0.09
			tooth.height = 0.34
			tooth.radial_segments = 5
			for i in 40:
				var at := Vector3(-3.6 + 1.8 * (i % 5) + rng.randf_range(-0.3, 0.3), FLOOR + 0.1, -3.5 + 1.0 * (i / 5) + rng.randf_range(-0.2, 0.2))
				_mesh(r, tooth, _mat(Color(0.86, 0.83, 0.7), 0.1)).position = at
			_plates[SOWN] = {"ring": _ring(r, SOWN_M, Color(0.55, 1.0, 0.45)), "chest": null, "row": []}
		BLOOD:  # a bowl sunk flush in the floor, spears on the walls
			_floor(r, _tex("blood"), 10.9, 0.012)
			_panels(r, _tex("spears"), Vector2(2.6, 3.4), 2.1)
			_disc(r, Vector3(0, FLOOR + 0.016, 0), BLOOD_M + 0.15, Color(0.62, 0.45, 0.18), 0.15)
			_disc(r, Vector3(0, FLOOR + 0.022, 0), BLOOD_M - 0.25, Color(0.4, 0.02, 0.02), 0.35)
			for p in [Vector2(-3, -3), Vector2(3, -3), Vector2(-3, 3), Vector2(3, 3)]:
				_hanging_lamp(r, Vector3(p.x, 3.5, p.y), Color(1.0, 0.2, 0.1))
			_plates[BLOOD] = {"ring": _ring(r, BLOOD_M, Color(1.0, 0.5, 0.4)), "chest": null, "row": []}
		RACE:  # nine bronze stones flush in the floor, wings on the walls
			_floor(r, _tex("slabs"), 10.9, 0.01)
			_panels(r, _tex("wings"), Vector2(3.0, 2.0), 2.2)
			var stones := []
			for i in 9:
				var at := Vector3((i % 3 - 1) * STONE_GAP, FLOOR + 0.02, (i / 3 - 1) * STONE_GAP)
				_disc(r, at, STONE_M, Color(0.4, 0.3, 0.14), 0.0)
				var face := StandardMaterial3D.new()
				face.albedo_color = Color(0.66, 0.52, 0.26)
				face.emission_enabled = true
				face.emission = Color(0.55, 1.0, 0.85)
				face.emission_energy_multiplier = 0.0
				var disc := CylinderMesh.new()
				disc.top_radius = STONE_M - 0.22
				disc.bottom_radius = STONE_M - 0.22
				disc.height = 0.02
				_mesh(r, disc, face).position = at + Vector3(0, 0.008, 0)
				stones.append(face)
			var beam := Node3D.new()
			beam.visible = false
			r.add_child(beam)
			_beam(beam, 0.9, 0.5, Color(0.55, 1.0, 0.85, 0.22))
			var ring := _ring(r, STONE_M, Color(0.6, 1.0, 0.9))
			_plates[RACE] = {"ring": ring, "chest": null, "row": [], "stones": stones, "beam": beam}
		CHAMBER:
			_bull_hall(r, rng)
		FLOODED:
			_floor(r, _tex("water"), 10.9, 0.01)
			for i in 12:
				_disc(r, Vector3(rng.randf_range(-4.8, 4.8), FLOOR + 0.03, rng.randf_range(-4.8, 4.8)), rng.randf_range(0.18, 0.45), Color(0.2, 0.45, 0.2), 0.05)
			_panels(r, _tex("waves"), Vector2(2.6, 1.3), 1.5)
		GARDEN:
			_floor(r, _tex("moss"), 10.9, 0.01)
			for i in 70:  # ferns, ankle high
				_blade(r, Vector3(rng.randf_range(-5.2, 5.2), FLOOR, rng.randf_range(-5.2, 5.2)), rng)
			_panels(r, _tex("ivy"), Vector2(2.8, 4.6), 2.4)
		OSSUARY:
			_floor(r, _tex("slabs"), 10.9, 0.01)
			_panels(r, _tex("skulls"), Vector2(2.8, 2.8), 1.9)
		BULL:
			_floor(r, _tex("meander"), 9.0, 0.01)
			_panels(r, _tex("labrys"), Vector2(2.4, 3.0), 2.4)
		STARLIT:
			_floor(r, _tex("stars"), 8.0, 0.01)
			_disc(r, Vector3(0, 4.96, 0), 1.5, Color(0.5, 0.58, 0.95), 0.6)
			_beam(r, 2.0, 1.4, Color(0.65, 0.72, 1.0, 0.09))
		LAMPS:
			_floor(r, _tex("checker"), 9.0, 0.01)
			for p in [Vector2(-3, -3), Vector2(3, -3), Vector2(-3, 3), Vector2(3, 3)]:
				_hanging_lamp(r, Vector3(p.x, 3.4, p.y), Color(1.0, 0.65, 0.25))
		DEN:
			_floor(r, _tex("blood"), 9.0, 0.012)
			for i in 26:
				var bone := _mesh(r, _capsule(0.055, rng.randf_range(0.4, 0.9)), _mat(Color(0.82, 0.78, 0.66), 0.1))
				bone.position = Vector3(rng.randf_range(-4.6, 4.6), FLOOR + 0.06, rng.randf_range(-4.6, 4.6))
				bone.rotation = Vector3(PI * 0.5, rng.randf() * TAU, 0)
			_panels(r, _tex("claws"), Vector2(2.6, 2.6), 1.7)
		SHRINE:
			_floor(r, _tex("rings"), 10.0, 0.012)
			_panels(r, _tex("columns"), Vector2(2.6, 4.4), 2.3)
			for p in [Vector2(-2.6, 0), Vector2(2.6, 0)]:
				_hanging_lamp(r, Vector3(p.x, 3.6, p.y), Color(0.5, 0.75, 1.0))
		TREASURE:
			_floor(r, _tex("gold"), 10.0, 0.012)
			_panels(r, _tex("amphora"), Vector2(2.4, 3.0), 2.0)
		VAULT:
			_floor(r, _tex("thread"), 10.0, 0.012)


## The Minotaur's own hall: bull heads on the walls, fire bowls hung high and the bones of those who came before.
func _bull_hall(r: Node3D, rng: RandomNumberGenerator) -> void:
	var q := QuadMesh.new()
	q.size = Vector2(3.4, 3.4)
	for side in 4:
		var turn := Basis(Vector3.UP, side * PI * 0.5)
		for along in [-6.2, 6.2]:
			var mi := _mesh(r, q, _painted(_tex("bull")))
			mi.transform = Transform3D(turn, turn * Vector3(along, 2.5, -(HALF + 4.0)))
			_hanging_lamp(r, turn * Vector3(along * 0.62, 3.3, -7.6), Color(1.0, 0.42, 0.12))
	for i in 90:  # bones strewn toward the walls, ankle high
		var long := i % 6 != 0
		var mesh: Mesh = _capsule(0.05, rng.randf_range(0.35, 0.8)) if long else _capsule(0.15, 0.32)
		var bone := _mesh(r, mesh, _mat(Color(0.8, 0.75, 0.62), 0.08))
		var out := rng.randf_range(4.5, 8.8)
		var across := rng.randf_range(-8.8, 8.8)
		bone.position = Basis(Vector3.UP, (i % 4) * PI * 0.5) * Vector3(across, FLOOR + (0.06 if long else 0.14), -out)
		bone.rotation = Vector3(PI * 0.5, rng.randf() * TAU, 0)


func _mat(c: Color, glow := 0.0) -> StandardMaterial3D:
	var key := "%s %f" % [c.to_html(), glow]
	if not _cache.has(key):
		var m := StandardMaterial3D.new()
		m.albedo_color = c
		m.roughness = 0.9
		if glow > 0.0:
			m.emission_enabled = true
			m.emission = Color(c, 1.0)
			m.emission_energy_multiplier = glow
		_cache[key] = m
	return _cache[key]


func _painted(tex: Texture2D) -> StandardMaterial3D:
	var key := "tex %d" % tex.get_instance_id()
	if not _cache.has(key):
		var m := StandardMaterial3D.new()
		m.albedo_texture = tex
		m.transparency = BaseMaterial3D.TRANSPARENCY_ALPHA_DEPTH_PRE_PASS
		m.texture_filter = BaseMaterial3D.TEXTURE_FILTER_LINEAR_WITH_MIPMAPS
		m.emission_enabled = true  # faint, so a painting still reads in a dark room
		m.emission_texture = tex
		m.emission = Color.BLACK
		m.emission_operator = BaseMaterial3D.EMISSION_OP_ADD
		m.emission_energy_multiplier = 0.22
		m.roughness = 0.9
		_cache[key] = m
	return _cache[key]


func _mesh(r: Node3D, mesh: Mesh, mat: Material) -> MeshInstance3D:
	var mi := MeshInstance3D.new()
	mi.mesh = mesh
	mi.material_override = mat
	mi.visibility_range_end = 70.0
	r.add_child(mi)
	return mi


func _capsule(radius: float, height: float) -> CapsuleMesh:
	var m := CapsuleMesh.new()
	m.radius = radius
	m.height = height
	m.radial_segments = 6
	m.rings = 2
	return m


func _floor(r: Node3D, tex: Texture2D, side: float, lift: float) -> void:
	var p := PlaneMesh.new()
	p.size = Vector2(side, side)
	_mesh(r, p, _painted(tex)).position.y = FLOOR + lift


## Two paintings on each wall, either side of where a hallway may open.
func _panels(r: Node3D, tex: Texture2D, size: Vector2, height: float) -> void:
	var q := QuadMesh.new()
	q.size = size
	for side in 4:
		var turn := Basis(Vector3.UP, side * PI * 0.5)
		for along in [-PANEL_AT, PANEL_AT]:
			var mi := _mesh(r, q, _painted(tex))
			mi.transform = Transform3D(turn, turn * Vector3(along, height, -HALF))


func _disc(r: Node3D, at: Vector3, radius: float, c: Color, glow: float) -> void:
	var m := CylinderMesh.new()
	m.top_radius = radius
	m.bottom_radius = radius
	m.height = 0.02
	m.radial_segments = 16
	_mesh(r, m, _mat(c, glow)).position = at


func _blade(r: Node3D, at: Vector3, rng: RandomNumberGenerator) -> void:
	var m := PrismMesh.new()
	m.size = Vector3(0.14, rng.randf_range(0.2, 0.45), 0.02)
	var mi := _mesh(r, m, _mat(Color(0.22, 0.5, 0.18), 0.15))
	mi.position = at + Vector3(0, m.size.y * 0.45, 0)
	mi.rotation = Vector3(rng.randf_range(-0.5, 0.5), rng.randf() * TAU, rng.randf_range(-0.5, 0.5))


func _beam(r: Node3D, bottom: float, top: float, c: Color) -> void:
	var m := CylinderMesh.new()
	m.top_radius = top
	m.bottom_radius = bottom
	m.height = 5.0
	m.cap_top = false
	m.cap_bottom = false
	var mat := StandardMaterial3D.new()
	mat.albedo_color = c
	mat.transparency = BaseMaterial3D.TRANSPARENCY_ALPHA
	mat.shading_mode = BaseMaterial3D.SHADING_MODE_UNSHADED
	mat.cull_mode = BaseMaterial3D.CULL_DISABLED
	_mesh(r, m, mat).position.y = 2.5


func _hanging_lamp(r: Node3D, at: Vector3, flame: Color) -> void:
	var chain := CylinderMesh.new()
	chain.top_radius = 0.02
	chain.bottom_radius = 0.02
	chain.height = 5.0 - at.y
	_mesh(r, chain, _mat(Color(0.35, 0.25, 0.12))).position = at + Vector3(0, chain.height * 0.5, 0)
	var bowl := CylinderMesh.new()
	bowl.top_radius = 0.34
	bowl.bottom_radius = 0.12
	bowl.height = 0.22
	_mesh(r, bowl, _mat(Color(0.55, 0.38, 0.16), 0.1)).position = at
	var fire := SphereMesh.new()
	fire.radius = 0.17
	fire.height = 0.46
	_mesh(r, fire, _mat(flame, 0.8)).position = at + Vector3(0, 0.28, 0)


# ---- paintings, drawn once in code --------------------------------------------

static var _textures := {}

static func _tex(name: String) -> Texture2D:
	if _textures.has(name):
		return _textures[name]
	var n := 128
	var img := Image.create(n, n, false, Image.FORMAT_RGBA8)
	var rng := RandomNumberGenerator.new()
	rng.seed = name.hash()
	for y in n:
		for x in n:
			img.set_pixel(x, y, _paint(name, (x + 0.5) / n * 2.0 - 1.0, (y + 0.5) / n * 2.0 - 1.0, x, y, rng))
	img.generate_mipmaps()
	_textures[name] = ImageTexture.create_from_image(img)
	return _textures[name]


## One pixel of a painting; u and v run -1..1 across it (v downwards).
static func _paint(name: String, u: float, v: float, x: int, y: int, rng: RandomNumberGenerator) -> Color:
	var clear := Color(0, 0, 0, 0)
	var d := Vector2(u, v).length()
	var grain := rng.randf_range(-0.05, 0.05)
	match name:
		"water":
			var w := sin(u * 9.0 + sin(v * 7.0) * 1.6) * sin(v * 8.0 + sin(u * 5.0) * 1.4)
			return Color(0.06, 0.22, 0.3, 0.82).lerp(Color(0.35, 0.7, 0.78, 0.9), clampf(w * w * w * 2.0, 0.0, 1.0))
		"moss":
			var patch := sin(u * 5.3 + sin(v * 4.1) * 2.0) + sin(v * 6.7 + u * 2.3)
			return Color(0.16, 0.3 + grain * 2.0, 0.1, clampf(patch + grain * 6.0, 0.0, 0.92))
		"earth":
			if maxf(absf(u), absf(v)) > 0.94:
				return Color(0.45, 0.32, 0.18)
			var furrow := 0.5 + 0.5 * sin(v * 22.0 + sin(u * 3.0) * 0.6)
			return Color(0.13, 0.08, 0.05).lerp(Color(0.34, 0.22, 0.13), furrow).lightened(grain)
		"slabs":
			var seam := x % 32 < 2 or (y + (x / 32) * 16) % 32 < 2
			return Color(0.2, 0.2, 0.22) if seam else Color(0.47 + grain, 0.46 + grain, 0.45 + grain)
		"checker":
			var odd := (x / 16 + y / 16) % 2 == 0
			var c := Color(0.55, 0.3, 0.18) if odd else Color(0.78, 0.66, 0.45)
			return Color(0.25, 0.16, 0.1) if maxf(absf(u), absf(v)) > 0.92 else c.lightened(grain)
		"meander":
			var ring := int(maxf(absf(u), absf(v)) * 10.0)
			var key := (ring == 8 or ring == 5) and not (absf(u) < absf(v) and x % 14 < 4)
			if ring == 9 or key:
				return Color(0.12, 0.09, 0.08)
			return Color(0.62, 0.24, 0.16).lightened(grain) if ring < 3 else Color(0.8, 0.7, 0.52).lightened(grain)
		"stars":
			var star := rng.randf() < 0.008 or (absf(d - 0.55) < 0.015) or (absf(d - 0.92) < 0.025)
			return Color(0.95, 0.93, 0.8) if star and d < 0.96 else (Color(0.08, 0.1, 0.24) if d < 0.96 else clear)
		"blood":
			var splat := 0.8 - d + 0.25 * sin(atan2(v, u) * 7.0) * sin(atan2(v, u) * 3.0 + 1.0)
			return Color(0.25 + grain, 0.04, 0.03, clampf(splat * 2.0, 0.0, 0.85))
		"rings":
			if d > 0.98:
				return clear
			var band := int(d * 8.0)
			var spoke := absf(sin(atan2(v, u) * 8.0)) < 0.25 and band >= 4 and band < 7
			return (Color(0.9, 0.88, 0.78) if spoke or band % 3 == 0 else Color(0.2, 0.34, 0.62)).lightened(grain)
		"gold":
			var edge := maxf(absf(u), absf(v))
			var tile := Color(0.45, 0.13, 0.12) if (x / 8 + y / 8) % 2 == 0 else Color(0.3, 0.08, 0.1)
			return Color(0.92, 0.72, 0.22) if (edge > 0.86 and edge < 0.95) or absf(absf(u) + absf(v) - 0.8) < 0.03 else tile.lightened(grain)
		"thread":  # Ariadne's thread, coiled
			var coil := fmod(d * 7.0 - atan2(v, u) / TAU + 8.0, 1.0)
			return Color(0.9, 0.15, 0.2, 0.95) if coil < 0.14 and d < 0.95 else clear
		"waves":
			for k in 3:
				if absf(v - (-0.5 + 0.5 * k) - 0.18 * sin(u * 9.0 + k)) < 0.09:
					return Color(0.3, 0.68, 0.82)
			return clear
		"ivy":
			for k in 4:
				var cx := -0.75 + 0.5 * k
				var reach := -0.1 + 0.9 * absf(sin(k * 2.7))
				var stem := cx + 0.07 * sin(v * 9.0 + k)
				if v < reach:
					if absf(u - stem) < 0.025:
						return Color(0.2, 0.3, 0.1)
					var leaf := Vector2(u - stem - 0.09 * signf(sin(v * 22.0 + k)), fmod(v + 1.0, 0.16) - 0.08)
					if leaf.length() < 0.075:
						return Color(0.22, 0.48 + grain * 2.0, 0.16)
			return clear
		"skulls":
			var cell := Vector2(fmod(u + 1.0, 0.667) - 0.333, fmod(v + 1.0, 0.667) - 0.333)
			var head := (cell - Vector2(0, -0.04)).length() < 0.19 or (absf(cell.x) < 0.11 and cell.y > 0.0 and cell.y < 0.22)
			var hole := (Vector2(absf(cell.x), cell.y) - Vector2(0.08, -0.03)).length() < 0.055 or (absf(cell.x) < 0.02 and absf(cell.y - 0.08) < 0.03)
			if head and not hole:
				return Color(0.84 + grain, 0.8 + grain, 0.68)
			return Color(0.09, 0.07, 0.06) if maxf(absf(cell.x), absf(cell.y)) < 0.3 else Color(0.34, 0.29, 0.24)
		"labrys":
			if maxf(absf(u), absf(v)) > 0.9:
				return Color(0.16, 0.1, 0.07)
			var haft := absf(u) < 0.045 and v > -0.62 and v < 0.75
			var a := Vector2(absf(u), v + 0.28)
			var blade := a.x < 0.62 and a.x > 0.03 and absf(a.y) < 0.1 + a.x * 0.55 and (a - Vector2(0.95, 0)).length() > 0.34
			if haft or blade:
				return Color(0.93, 0.76, 0.35)
			return Color(0.55 + grain, 0.16, 0.11)
		"bull":  # a horned head in black on a red roundel
			if d > 0.98:
				return clear
			if d > 0.88:
				return Color(0.72, 0.56, 0.24).lightened(grain)
			var au := absf(u)
			var head := Vector2(au / 0.3, (v - 0.14) / 0.36).length() < 1.0 or (au < 0.17 and v > 0.2 and v < 0.66)
			var horn := absf((Vector2(au, v) - Vector2(0.2, -0.5)).length() - 0.44) < 0.085 * clampf(1.3 - au, 0.2, 1.0) and v > -0.55 and au > 0.2
			var ear := Vector2(au - 0.36, (v + 0.04) * 1.8).length() < 0.13
			var eye := Vector2(au - 0.13, v - 0.06).length() < 0.055
			if eye:
				return Color(1.0, 0.72, 0.2)
			if head or horn or ear:
				return Color(0.07, 0.05, 0.05)
			return Color(0.5 + grain, 0.13, 0.09)
		"spears":  # two crossed behind a round shield
			var au := absf(u)
			if d < 0.34:
				return Color(0.72, 0.56, 0.24).lightened(grain) if d > 0.26 or d < 0.08 else Color(0.55, 0.1, 0.07).lightened(grain)
			if absf(au - absf(v) * 0.75) < 0.028 and absf(v) < 0.95:
				return Color(0.45, 0.3, 0.16)
			if v < -0.68 and absf(au + v * 0.75) < 0.09 * (v + 0.98) / 0.3 and v > -0.98:
				return Color(0.82, 0.8, 0.76)
			return clear
		"wings":  # a pair, either side of a winged staff
			var au := absf(u)
			if au < 0.04 and v > -0.7 and v < 0.85:
				return Color(0.9, 0.74, 0.34)
			for k in 4:
				var along := (au - 0.1) / (0.85 - 0.12 * k)
				if along > 0.0 and along < 1.0 and absf(v - (-0.45 + 0.22 * k) + 0.35 * along) < 0.085 * (1.0 - along * 0.7):
					return Color(0.9 + grain, 0.92 + grain, 0.86)
			return clear
		"claws":
			for k in 4:
				var line := u + 0.45 - 0.3 * k + 0.35 * v
				if absf(line) < 0.05 * (1.0 - absf(v)) and absf(v) < 0.85:
					return Color(0.06, 0.02, 0.02)
				if absf(line - 0.05) < 0.02 and absf(v) < 0.7:
					return Color(0.75, 0.68, 0.55)
			return clear
		"columns":
			var au := absf(absf(u) - 0.55)
			if v < -0.78 and au < 0.3:
				return Color(0.1, 0.1, 0.12) if v < -0.86 else Color(0.75, 0.2, 0.15)
			if au < 0.19 - 0.06 * clampf((v + 0.7) / 1.6, 0.0, 1.0) and v > -0.78 and v < 0.9:
				return Color(0.7, 0.19, 0.13).lightened(0.2 * maxf(0.0, 1.0 - au * 12.0))
			if v >= 0.9 and au < 0.24:
				return Color(0.75, 0.68, 0.55)
			return clear
		"amphora":
			var w := 0.0
			if v > -0.55 and v < 0.75:
				w = 0.52 * sin(clampf((v + 0.55) / 1.3, 0.04, 0.96) * PI * 0.92)
			if v <= -0.55 and v > -0.85:
				w = 0.15
			if v <= -0.85 and v > -0.92:
				w = 0.24
			if absf(u) < w:
				return Color(0.12, 0.08, 0.07) if absf(v - 0.05) < 0.16 and int((u + 1.0) * 14.0) % 2 == 0 else Color(0.72, 0.36, 0.16)
			var handle := absf((Vector2(absf(u), v) - Vector2(0.24, -0.5)).length() - 0.22) < 0.035 and absf(u) > 0.15
			return Color(0.72, 0.36, 0.16) if handle else clear
	return clear
