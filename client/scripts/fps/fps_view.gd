extends Node3D
## The Spartan's first-person view: draws the replicated world, sends hero input.

const Scenery := preload("res://scripts/scenery.gd")
const Shade := preload("res://scripts/shade.gd")
const Sites := preload("res://scripts/sites.gd")
const GoldenArrow := preload("res://scripts/fps/golden_arrow.gd")
const FireFx := preload("res://scripts/fire_fx.gd")
const SiteProps := preload("res://scripts/site_props.gd")
const Deer := preload("res://scripts/deer.gd")
const Construction := preload("res://scripts/construction.gd")
const EYE_HEIGHT := 1.6
const PIG_EYE := 0.75  # as a pig (circe.gd)
const GodFx := preload("res://scripts/god_fx.gd")
var _god_fx: GodFx
const Circe := preload("res://scripts/circe.gd")
const JankyRoll := preload("res://scripts/janky_roll.gd")
const ARROW_SPINS := 1.0  # turns a second, when there is nothing to seek
const Gorgon := preload("res://scripts/gorgon.gd")
# First-person viewmodel: two models, animated apart (tools/assets/packs/viewmodel_fp.py is where these
# offsets come from; it is built for a 78 degree vertical FOV, -Z forward).
const SHIELD_REST := Vector3(-0.30, -0.17, -0.62)  # origin = centre of the aspis face; low and left of the crosshair
const SPEAR_REST := Vector3(0.34, -0.24, -0.55)   # origin = the grip (fist)
const VM_SCALE := 0.5  # of the authored size; the manifest refit would otherwise shrink them to a quarter and a fifth
const PRIM_REST := Vector3(0.32, -0.3, -0.75)     # primitive javelin, only if the spear model is missing
const MOUSE_SENS := 0.0025
const FLAG_HURT := 1
const FLAG_DEAD := 8
const FLAG_AIRBORNE := 16
const FLAG_GUARD := 32  # schema.h kFlagBashHeld (heroes)
const BTN_FIRE := 1
const BTN_JUMP := 2
const BTN_BASH := 4
const BTN_PLANT := 8
const FLAG_STRIKE := 0x08  # schema.h kFlagStrike (units)
const FLAG_WINDUP := 0x80  # schema.h kFlagWindup
const FLAG_CHILLED := 16   # units only: the same bits mean other things on the Spartan and on buildings
const FLAG_BURNING := 32
const FLASH_MS := 110
const STONE_CODE := 48  # weapons.h kStoneCode, kBoltCode
const BOLT_CODE := 56
const SURE_BOLT_CODE := 57  # weapons.h kSureBoltCode: it follows the hero
const BAR_FULL_M := 9.0  # health bars are full size from this far out
const BTN_NEXT := 128  # Tab: next weapon you own
const MINOTAUR_EVENT_ID := 0xFFF0  # kMinotaurEventId (sim.h)
const BTN_USE := 16  # F: enter or leave the Labyrinth at a gate (needs the server's --maze)

# event types, as numbered by the server
const EV_FIRE := 0
const EV_HIT := 1
const EV_KILL := 2
const EV_PLANTED := 3
const EV_STANDARD_LOST := 4

const Heading := preload("res://scripts/heading.gd")
const Typhon := preload("res://scripts/typhon.gd")
const HydraHeads := preload("res://scripts/hydra_heads.gd")
const FIRE_CODE := 64  # weapons.h kFireCode
var _camera: Camera3D
var _help: HelpOverlay
var _relations: RelationsMenu
var _shop: ShopScreen
var _money_label: Label  # in the top bar; SpartanHints fills it
var _intro: IntroBanner
var _viewmodel: Node3D
var _arrow: GoldenArrow
var _arrow_asked := false
var _pig := false
var _drunk := false
const Crowd := preload("res://scripts/crowd.gd")
var _crowd := Crowd.new()  # draws the units many at a time
var _entities: Dictionary = {}  # id -> {"node": Node3D, "target": Vector3, "yaw": float, "bar": MeshInstance3D, "max_hp": int}
var _fx: Array = []             # {"node", "ttl", "life", "vel", "grow"}
var _yaw := 0.0
var _pitch := 0.0
var _have_view := false
var _watching := false       # a spectator behind the Spartan's eyes: it moves nothing and sends nothing
var _watched_weapon := 0     # the weapon code last seen leaving the watched hero's hand (his purse is private)
var _eye := Vector3.ZERO
var _eased := Vector3.ZERO     # the eye smoothed, before the body's sway is added
var _feel_y := 0.0
var _fall_speed := 0.0         # fastest drop of the current jump
var _land := 0.0               # 1 at a hard landing, decays
var _lean := 0.0               # camera roll from sidestepping
var _combat: CombatFx
var _slump := 0.0              # 0 standing, 1 lying where he fell
var _vm_other: Node3D  # the bought weapon in hand, when it is not a spear
var _held := 0
var _vm_swing := 0.0
var _vm_swing_side := -1.0  # which side a sword cuts from next
var _my_shots := {}
var _recoil := 0.0
var _vm_shield: Node3D        # left hand and aspis (spartan_fp_shield), if it loaded
var _vm_spear: Node3D         # right hand and spear (spartan_fp_spear) or the primitive javelin
var _vm_spear_rest := SPEAR_REST
var _vm_prim: Node3D          # primitive javelin, used only when the spear model is missing
var _vm_throw := 0.0          # 1 at the moment of a throw, decays to 0
var _vm_bash := 0.0           # 1 at the start of a bash lunge
var _vm_bob := 0.0            # walk-cycle phase
var _vm_speed := 0.0          # smoothed horizontal speed, m/s
var _vm_sway := Vector2.ZERO  # lag from turning the view
var _vm_prev_yaw := 0.0
var _vm_prev_pitch := 0.0
var _vm_airborne := false
var _vm_dead := false
var _vm_bash_prev := false
var _bash_icon: BashCooldown
var _standard_icon: StandardIcon
var _prize_icon: PrizeIcon
var _way_home: Node3D
var _bash_cd := 0.0            # the predicted bash cooldown last seen, to tell when a bash really started
var _dashing := false
var _chill_mat: StandardMaterial3D
var _flash_mat: StandardMaterial3D
var _vm_guard := 0.0
var _vm_fire := false
var _vm_draw := 0.0  # how far the bow is drawn, for the hands (the bar under the crosshair is the server's word)
var _fov_kick := 0.0
var _args: Dictionary = {}
var _maze: MazeView
var _hades: HadesView  # the trial layer, only when the server runs it
var _minotaur: MonsterActor  # the Labyrinth's Minotaur, once the server shows it
var _bull_due := true       # it has yet to rise: the next time the hero lays eyes on it, it does
var _bull_fell_ms := -10000  # when it was last killed (a late snapshot must not stand it up again)
var _was_under := false
var _maze_light: OmniLight3D  # follows the camera inside the maze, where the sun does not reach
var _env: Environment
var _frames := 0
var _hitmarker := 0.0

# HUD
var _hp_bar: ProgressBar
var _hp_label: Label
var _hp_max := 100
var _tenders: Array[Dictionary] = []  # those turned to a fire last frame
var _fire_fx := FireFx.new()
var _me := Node3D.new()  # where his own hands would be seen from outside (never drawn)
var _scoop := 0.0  # seconds of sand-throwing left to show in his own hands
var _work_sites: Array = []  # mines, sawmills and farms in view, for the Workers' swing
var _carried := Vector4i.ZERO   # drachma, goods, pelts, adamantium held while last alive: what a death cost is the difference
var _fell_below := false        # died in the Labyrinth, where it costs more
var _cd_bar: ProgressBar
var _score_label: Label
var _clock_label: Label
var _center_label: Label
var _status_label: Label
var _steer_note: Label  # how to look when the mouse is not locked
var _cursor_out := false
var _doctrine_label: Label  # the Theban doctrine in force, and the way to break it
var _hurt_flash: ColorRect
var _hit_marker: Control
var _crosshair: Control
var _last_dead := false


func _ready() -> void:
	_watching = Net.watching()
	if _watching:
		Input.mouse_mode = Input.MOUSE_MODE_VISIBLE
	add_child(_crowd)
	var god_fx := GodFx.new()  # omens and strikes
	_god_fx = god_fx
	god_fx.setup(_gy, true)
	Sfx.bull_stepped.connect(func(at: Vector2) -> void: god_fx._jolt(at, 0.45, 18.0))  # the floor jumps when he is close
	add_child(god_fx)
	if Net.has_meta("args"):
		_args = Net.get_meta("args")
	_build_world()
	if not _args.has("nohud"):
		_build_hud()
	Net.world_updated.connect(_on_world)
	Net.event_received.connect(_on_event)
	Net.welcome_received.connect(func(_w: Dictionary) -> void: _load_map())
	Net.new_match.connect(_on_new_match)
	_maze = MazeView.new()
	_maze.name = "Maze"
	add_child(_maze)
	Sfx.sight = _maze.sees  # underground, nothing is heard through a wall but his tread
	Net.maze_received.connect(_maze.build)
	if not Net.maze.is_empty():
		_maze.build(Net.maze)
	Net.status_changed.connect(func(_s: Dictionary) -> void: _refresh_status())
	_load_map()
	_pitch = float(_args.get("pitch", 0.0))
	if not _args.has("shot") and not _watching:
		_grab()


func _build_world() -> void:
	var env := Environment.new()
	env.background_mode = Environment.BG_COLOR
	env.background_color = Color(0.55, 0.7, 0.85)
	env.ambient_light_source = Environment.AMBIENT_SOURCE_COLOR
	env.ambient_light_color = Color(0.7, 0.75, 0.85)
	env.ambient_light_energy = SceneLight.HERO_AMBIENT
	env.fog_enabled = not _args.has("nofog")
	env.fog_light_color = Color(0.7, 0.78, 0.88)
	env.fog_density = 0.004
	_env = env
	var we := WorldEnvironment.new()
	we.environment = env
	add_child(we)
	var sun := DirectionalLight3D.new()
	sun.rotation_degrees = Vector3(-50, -35, 0)
	sun.light_energy = SceneLight.HERO_SUN
	sun.shadow_enabled = true
	add_child(sun)

	_camera = Camera3D.new()
	_camera.fov = 78.0
	_camera.near = 0.05
	_camera.far = 600.0
	_camera.current = true
	add_child(_camera)
	_maze_light = OmniLight3D.new()
	_maze_light.omni_range = 20.0
	_maze_light.light_energy = 1.6
	_maze_light.light_color = Color(1.0, 0.82, 0.55)
	_maze_light.visible = false
	_camera.add_child(_maze_light)

	_viewmodel = Node3D.new()
	_camera.add_child(_viewmodel)
	_vm_spear = Models.instance("spartan_fp_spear")
	if _vm_spear != null:
		_vm_spear.name = "Spear"
		_vm_spear.scale = Vector3.ONE * VM_SCALE
		_vm_spear_rest = SPEAR_REST
	else:
		# primitive javelin stand-in
		_vm_spear = Node3D.new()
		_vm_spear.name = "SpearPrim"
		_vm_prim = _vm_spear
		var shaft := CylinderMesh.new()
		shaft.top_radius = 0.012
		shaft.bottom_radius = 0.016
		shaft.height = 1.3
		var js := FpsModels.part(shaft, Color(0.5, 0.36, 0.2), Vector3.ZERO)
		js.rotation.x = PI / 2.0
		_vm_spear.add_child(js)
		var tip := CylinderMesh.new()
		tip.top_radius = 0.0
		tip.bottom_radius = 0.035
		tip.height = 0.22
		var jt := FpsModels.part(tip, Color(0.85, 0.7, 0.3), Vector3(0, 0, -0.74), 0.2)
		jt.rotation.x = -PI / 2.0
		_vm_spear.add_child(jt)
		_vm_spear_rest = PRIM_REST
	_viewmodel.add_child(_vm_spear)
	_arrow = GoldenArrow.new()
	_viewmodel.add_child(_arrow)
	_vm_shield = Models.instance("spartan_fp_shield")
	if _vm_shield != null:
		_vm_shield.name = "Shield"
		_vm_shield.scale = Vector3.ONE * VM_SCALE
		# the side the Spartan sees: a red lining inside the bronze rim, and the boss
		for ring in [[0.158, Color(0.42, 0.1, 0.09), 0.050], [0.05, Color(0.66, 0.5, 0.24), 0.062]]:
			var disc := CylinderMesh.new()
			disc.top_radius = ring[0]
			disc.bottom_radius = ring[0]
			disc.height = 0.008
			disc.radial_segments = 14
			var face := FpsModels.part(disc, ring[1], Vector3(0, 0, ring[2]))
			face.rotation.x = PI / 2.0 - 0.12
			_vm_shield.add_child(face)
		_viewmodel.add_child(_vm_shield)
	# draw without shadows: a viewmodel never needs to shadow the world it is held in
	for n in [_vm_spear, _vm_shield]:
		if n == null:
			continue
		for mi in (n as Node3D).find_children("*", "MeshInstance3D", true, false):
			(mi as MeshInstance3D).cast_shadow = GeometryInstance3D.SHADOW_CASTING_SETTING_OFF


## Procedural first-person animation: walk bob, turn sway, throw (spear), bash lunge and block sway
## (shield), jump drop. The glbs have no animation tracks, so it is all transforms on the two nodes.
## Shows in the right hand what the Spartan has in it.
func _hold_weapon() -> void:
	var wcur := _watched_weapon if _watching else int(Net.world.get("me", {}).get("weapon", 0))
	var code := wcur  # the weapon code in hand (0 = javelin)
	if code == _held:
		return
	_held = code
	if _vm_other != null:
		_vm_other.queue_free()
	Sfx.play("ready", null, -6.0)
	_vm_other = WeaponView.make(code)
	if _vm_other != null:
		_viewmodel.add_child(_vm_other)
	_vm_spear.visible = _vm_other == null


## Watch-fires and the forge's fire (fire_fx.gd): whoever is at one turns to it and works at it, himself included.
func _tend_fires(dt: float) -> void:
	for e: Dictionary in _tenders:
		e["tending"] = false
	_tenders.clear()
	var rows: Array = Net.world.get("objectives", [])
	var forges := _entities.values().filter(func(e: Dictionary) -> bool: return str(e.get("tag", "")) == "bld11")
	var wanted := false  # sorting out who is who is only worth it while a fire is being worked
	for o in rows:
		if int(o[1]) == 6 and _post_marks.has(int(o[0])):
			wanted = wanted or _fire_fx.wanted(_post_marks[int(o[0])], o)
	for e: Dictionary in forges:
		wanted = wanted or _fire_fx.forge_wanted(e["node"], e.get("hearth", false))
	var crew := []
	var bearers := []
	if wanted:
		_gather_crews(crew, bearers)
	for o in rows:
		var mark = _post_marks.get(int(o[0]))
		if int(o[1]) != 6 or mark == null:
			continue
		for c: Dictionary in _fire_fx.beacon(mark, o, crew, dt):
			if c.get("me", false):
				_scoop = 0.3
				continue
			var to: Vector3 = (mark as Node3D).position - (c.node as Node3D).position
			c.e["yaw"] = _ground_yaw(atan2(to.z, to.x))
			c.e["tending"] = true
			_tenders.append(c.e)
	for e: Dictionary in forges:
		_fire_fx.forge(e["node"], e.get("hearth", false), bearers, dt)


## Those who could be lighting or dousing (`crew`), and Corinth's porters, who carry the forge its fire.
func _gather_crews(crew: Array, bearers: Array) -> void:
	for e in _entities.values():
		var tag := str(e.get("tag", ""))
		if tag.begins_with("unit"):
			var bits := tag.split(" ")
			var kind := int(bits[0].trim_prefix("unit"))
			var owner := int(bits[bits.size() - 1])
			if not kind in [4, 7]:
				crew.append({"node": e["node"], "theban": owner != Models.ATHENS_PLAYER and owner != Models.MERCHANT_PLAYER, "e": e})
			elif owner == Models.MERCHANT_PLAYER:
				bearers.append(e["node"])
		elif tag == "hero" and (e["node"] as Node3D).visible:
			crew.append({"node": e["node"], "theban": false, "e": e})
	var hero: Array = Net.local_hero()
	if hero.size() > 7 and (int(hero[7]) & FLAG_DEAD) == 0:
		_me.position = Vector3(_eye.x, _eye.y - EYE_HEIGHT, _eye.z)
		crew.append({"node": _me, "theban": false, "me": true})


## His shield scoops the earth and flings it, over and over, while he is putting a watch-fire out.
func _scoop_hands(dt: float) -> void:
	_scoop = maxf(0.0, _scoop - dt)
	if _vm_shield == null or _scoop <= 0.0:
		return
	var phase := fmod(Time.get_ticks_msec() / 700.0, 1.0)
	var down := sin(PI * clampf(phase / 0.5, 0.0, 1.0))
	var fling := sin(PI * clampf((phase - 0.5) / 0.5, 0.0, 1.0))
	_vm_shield.position += Vector3(0.12 * fling + 0.06 * down, -0.22 * down + 0.2 * fling, -0.18 * fling)
	_vm_shield.rotation.x += -0.7 * down + 0.8 * fling


## R raises Apollo's arrow in the shield hand. A bash or block takes the hand back, and it lies still under the earth.
func _hold_arrow(dt: float) -> void:
	var asked := not _watching and Input.is_key_pressed(KEY_R) and not UiKit.covered(get_tree())
	var at := Vector2(_eye.x, _eye.z)
	var below := MazeView.inside(at.x) or HadesView.inside(at.x)
	var sought: Dictionary = Sites.sought(Net.world, Net.me_player, at) if asked and not below else {}
	if asked and not _arrow_asked:
		var said := "Apollo's arrow lies still down here" if below else ("Apollo's arrow finds nothing to seek, and spins" if sought.is_empty() else "Apollo's arrow seeks %s" % sought.name)
		WorldEventsHud.answer(said)
	_arrow_asked = asked
	var up: bool = asked and not below and not Input.is_mouse_button_pressed(MOUSE_BUTTON_RIGHT) and not Input.is_key_pressed(KEY_SHIFT)
	var bearing := 0.0
	if not sought.is_empty():
		bearing = wrapf(((sought.at as Vector2) - at).angle() - _yaw, -PI, PI)
	else:  # nowhere to be: round and round
		bearing = wrapf(Time.get_ticks_msec() / 1000.0 * TAU * ARROW_SPINS, -PI, PI)
	_arrow.point(up, bearing, dt)
	if _vm_shield != null:
		_vm_shield.visible = not _arrow.raised()


## Weight in the camera: a step in the run, a lean into a sidestep, a dip on landing that grows with the fall. It only
## moves the picture; where the Spartan is and where he aims stay the server's and the mouse's.
func _body_feel(dt: float) -> void:
	var hero: Array = Net.local_hero()
	if hero.size() <= 11 or _vm_dead or _args.has("shot") or dt <= 0.0:
		return
	var vel := Vector2(float(hero[10]), float(hero[11]))
	var air := (int(hero[7]) & FLAG_AIRBORNE) != 0
	var rise := (_eased.y - _feel_y) / dt
	_feel_y = _eased.y
	if air:
		_fall_speed = maxf(_fall_speed, -rise)
	elif _fall_speed > 0.0:
		_land = clampf(_fall_speed / 9.0, 0.3, 1.0)
		_fall_speed = 0.0
	_land = move_toward(_land, 0.0, dt * 4.0)
	var run := 0.0 if air else clampf(vel.length() / 12.0, 0.0, 1.0)
	var side := clampf(vel.dot(Vector2(-sin(_yaw), cos(_yaw))) / 12.0, -1.0, 1.0)  # to the right of where he looks
	_lean = lerpf(_lean, -side * 0.022, 1.0 - exp(-dt * 9.0))
	_camera.position.y += absf(sin(_vm_bob)) * 0.05 * run - sin(_land * PI) * 0.22
	_camera.rotation.z = _lean


func _animate_viewmodel(dt: float) -> void:
	if _vm_dead or _pig:  # (a pig holds nothing)
		_viewmodel.visible = false
		return
	_viewmodel.visible = true
	_hold_weapon()
	_hold_arrow(dt)
	var hero: Array = Net.local_hero()
	var spd := 0.0
	var air := false
	if hero.size() > 11:
		spd = Vector2(float(hero[10]), float(hero[11])).length()
		air = (int(hero[7]) & FLAG_AIRBORNE) != 0
	_vm_speed = lerpf(_vm_speed, spd, 1.0 - exp(-dt * 10.0))
	_vm_airborne = air
	_vm_bob += dt * (6.0 + _vm_speed * 0.6) * (1.0 if not air else 0.0)
	var walk := clampf(_vm_speed / 12.0, 0.0, 1.0) * (0.0 if air else 1.0)

	# turn sway: the arms lag a little behind the view and settle
	var dyaw := wrapf(_yaw - _vm_prev_yaw, -PI, PI)
	var dpitch := _pitch - _vm_prev_pitch
	_vm_prev_yaw = _yaw
	_vm_prev_pitch = _pitch
	if dt > 0.0:
		_vm_sway.x = lerpf(_vm_sway.x, clampf(dyaw / dt * 0.004, -0.06, 0.06), 1.0 - exp(-dt * 12.0))
		_vm_sway.y = lerpf(_vm_sway.y, clampf(dpitch / dt * 0.004, -0.05, 0.05), 1.0 - exp(-dt * 12.0))

	_vm_throw = move_toward(_vm_throw, 0.0, dt * 3.2)
	_vm_bash = move_toward(_vm_bash, 0.0, dt * 4.5)
	# --pose=idle|throw|swing|bash|guard|jump|walk freezes the viewmodel in one pose, for screenshots
	if _args.has("pose"):
		var pose := str(_args["pose"])
		_vm_throw = 0.45 if pose == "throw" else 0.0
		_vm_swing = 0.75 if pose == "swing" else 0.0
		_vm_bash = 0.5 if pose == "bash" else 0.0
		_vm_airborne = pose == "jump"
		if pose == "walk":
			_vm_bob = PI * 0.5
			walk = 1.0

	# Both pieces start from their rest offsets and are moved apart.
	var sp := _vm_spear_rest   # spear (right hand)
	var sh := SHIELD_REST      # shield (left hand)
	var sp_rot := Vector3.ZERO
	var sh_rot := Vector3.ZERO
	# walk bob: figure of eight, the hands a half-step apart
	sp.x += sin(_vm_bob) * 0.012 * walk + _vm_sway.x
	sp.y += absf(cos(_vm_bob)) * 0.016 * walk - 0.008 * walk + _vm_sway.y
	sp_rot.z += sin(_vm_bob) * 0.01 * walk
	sh.x += sin(_vm_bob + PI) * 0.010 * walk + _vm_sway.x * 0.8
	sh.y += absf(sin(_vm_bob)) * 0.014 * walk - 0.006 * walk + _vm_sway.y * 0.8
	sh_rot.z += sin(_vm_bob + PI) * 0.012 * walk
	# idle breathing
	var breath := sin(Time.get_ticks_msec() / 1000.0 * 1.6) * 0.003
	sp.y += breath
	sh.y += breath * 0.8
	# block sway: the shield leans slightly into the direction of travel
	sh_rot.y += _vm_sway.x * 1.2
	# throw (spear): draw back, then thrust forward and recover (t goes 1 -> 0)
	var t := _vm_throw
	if t > 0.0:
		var thrust := 0.0
		if t > 0.7:
			thrust = -(1.0 - t) / 0.3 * 0.12  # wind back first
		else:
			thrust = sin(t / 0.7 * PI) * 0.2  # then drive forward and return
		sp.z -= thrust
		sp.y += (0.05 if t > 0.7 else 0.07 * sin(t / 0.7 * PI))  # the arm rises into the throw
		sp_rot.x += (-0.12 if t > 0.7 else 0.16 * sin(t / 0.7 * PI))  # tip up as it is thrown
		sh.z += 0.02 * sin(clampf(1.0 - t, 0.0, 1.0) * PI)  # the off hand steadies
	# bash (shield): slam the aspis forward and across
	if _vm_bash > 0.0:
		var b := sin(_vm_bash * PI)
		sh.z -= b * 0.2
		sh.x -= b * 0.03  # forward and a touch left: never across the crosshair
		sh.y += b * 0.03
		sh_rot.y -= b * 0.3
		sh_rot.z += b * 0.08
		sp.z += b * 0.04  # the spear hand pulls back a touch
	# guard (held): the shield comes up in front, the spear drops back
	_vm_guard = move_toward(_vm_guard, 1.0 if _vm_bash_prev or str(_args.get("pose", "")) == "guard" else 0.0, dt * 8.0)
	var guard := _vm_guard * (1.0 - clampf(_vm_bash * 2.0, 0.0, 1.0))
	sh += Vector3(0.17, 0.11, 0.12) * guard
	sh_rot.y -= 0.25 * guard
	sp += Vector3(0.04, -0.08, 0.06) * guard
	# airborne: both trail slightly
	if _vm_airborne:
		sp.y -= 0.14
		sh.y -= 0.14
		sp_rot.x -= 0.08
		sh_rot.x -= 0.08
	_vm_spear.position = sp
	_vm_spear.rotation = sp_rot
	_vm_swing = move_toward(_vm_swing, 0.0, dt * (2.2 if _held / 8 == 3 else 3.6))  # a maul is slow to come back
	if _vm_other != null:
		var cut := _swing_pose(_held / 8)
		_vm_other.position = WeaponView.GRIP + (sp - _vm_spear_rest) + (cut[0] as Vector3)
		_vm_other.rotation = sp_rot + (cut[1] as Vector3)
		var arm := _vm_other.get_node("Arm") as Node3D
		arm.quaternion = _vm_other.quaternion.inverse() * Quaternion.from_euler(sp_rot)
		var drawing := _vm_fire and _held / 8 == 1 and not _vm_bash_prev
		if drawing and _vm_draw <= 0.0:
			Sfx.play("creak", null, -9.0)
		_vm_draw = move_toward(_vm_draw, 1.0 if drawing else 0.0, dt / 0.8 if drawing else dt * 10.0)  # weapons.h kBowFull
		_vm_other.position += Vector3(-0.12, 0.07, 0.1) * _vm_draw
	if _vm_shield != null:
		_vm_shield.position = sh
		_vm_shield.rotation = sh_rot


## [offset, turn] of the bought weapon through a swing, each cut its own shape: a maul comes down from overhead,
## a sword slashes flat from alternate sides, anything else chops down and across.
func _swing_pose(base: int) -> Array:
	if _vm_swing <= 0.0:
		return [Vector3.ZERO, Vector3.ZERO]
	var p := 1.0 - _vm_swing
	var out := sin(p * PI)
	match base:
		3:
			var down := sin(minf(p / 0.3, 1.0) * PI * 0.5) * (1.0 if p < 0.55 else _vm_swing / 0.45)  # slam, rest, lift
			return [Vector3(-0.24, -0.02, -0.18) * down, Vector3(-1.7, 0.0, 0.25) * down]
		4:
			var across := cos(p * PI) * _vm_swing_side  # from one side of the view to the other
			return [Vector3((across * 0.22 - 0.16) * out, 0.1 * out, -0.16 * out), Vector3(-0.5 * out, across * 0.9 * out, 1.35 * _vm_swing_side * out)]
	return [Vector3(-0.2, -0.04, -0.14) * out, Vector3(-1.1, 0.0, 0.7) * out]


func _load_map() -> void:
	var old := get_node_or_null("Map")
	if old != null:
		if old.get_meta("map", "") == Net.map_name:
			return
		remove_child(old)  # a new match on another map
		old.queue_free()
	var root := Net.repo_root()
	var path := root.path_join("maps/%s.json" % Net.map_name)
	if not FileAccess.file_exists(path):
		path = root.path_join("game/tests/data/test_arena.json")
	if ResourceLoader.exists("res://scripts/map_view.gd") and FileAccess.file_exists(path):
		var script: GDScript = load("res://scripts/map_view.gd")
		var mv: Node3D = script.new()
		_map_view = mv
		mv.name = "Map"
		mv.set_meta("map", Net.map_name)
		add_child(mv)
		mv.call("load_map", path)
		if _args.has("nowater") and mv.get_node_or_null("Water"):
			mv.get_node("Water").visible = false
		return
	# stand-in until the shared MapView exists: a plain checkered plain
	var ground := MeshInstance3D.new()
	ground.name = "Map"
	ground.set_meta("map", Net.map_name)
	var plane := PlaneMesh.new()
	plane.size = Vector2(256, 256)
	ground.mesh = plane
	ground.position = Vector3(128, 0, 128)
	var img := Image.create(64, 64, false, Image.FORMAT_RGB8)
	for y in 64:
		for x in 64:
			var c := Color(0.36, 0.45, 0.25) if ((x / 32 + y / 32) % 2 == 0) else Color(0.32, 0.41, 0.22)
			if x % 32 == 0 or y % 32 == 0:
				c = Color(0.25, 0.32, 0.18)
			img.set_pixel(x, y, c)
	var m := StandardMaterial3D.new()
	m.albedo_texture = ImageTexture.create_from_image(img)
	m.uv1_scale = Vector3(8, 8, 1)
	m.texture_filter = BaseMaterial3D.TEXTURE_FILTER_NEAREST
	ground.material_override = m
	add_child(ground)


# ---- HUD ----------------------------------------------------------------------

func _label(parent: Control, text: String, size: int, anchor: Control.LayoutPreset) -> Label:
	var l := Label.new()
	l.text = text
	l.add_theme_font_size_override("font_size", size)
	l.add_theme_color_override("font_outline_color", Color(0, 0, 0, 0.9))
	l.add_theme_constant_override("outline_size", 6)
	parent.add_child(l)
	l.set_anchors_and_offsets_preset(anchor)
	return l


# Offsets from the label's anchor. Setting `position` on a label already on screen counts from the top left corner
# instead, which put these lines off the screen.
func _place(l: Label, x: float, y: float, width: float) -> void:
	l.offset_left = x
	l.offset_right = x + width
	l.offset_top = y
	l.offset_bottom = y + l.get_minimum_size().y


func _build_hud() -> void:
	var layer := CanvasLayer.new()
	add_child(layer)
	var root := Control.new()
	root.set_anchors_and_offsets_preset(Control.PRESET_FULL_RECT)
	root.mouse_filter = Control.MOUSE_FILTER_IGNORE
	layer.add_child(root)

	_hurt_flash = ColorRect.new()
	_hurt_flash.color = Color(0.8, 0.0, 0.0, 0.0)
	_hurt_flash.set_anchors_and_offsets_preset(Control.PRESET_FULL_RECT)
	_hurt_flash.mouse_filter = Control.MOUSE_FILTER_IGNORE
	root.add_child(_hurt_flash)

	# crosshair: four ticks around the centre
	var cross := Control.new()
	cross.set_anchors_and_offsets_preset(Control.PRESET_CENTER)
	cross.mouse_filter = Control.MOUSE_FILTER_IGNORE
	root.add_child(cross)
	_crosshair = cross
	for r in [Rect2(-14, -1, 9, 2), Rect2(5, -1, 9, 2), Rect2(-1, -14, 2, 9), Rect2(-1, 5, 2, 9)]:
		var c := ColorRect.new()
		c.color = Color(1, 1, 1, 0.85)
		c.position = (r as Rect2).position
		c.size = (r as Rect2).size
		cross.add_child(c)
	_combat = CombatFx.new()
	_combat.camera = _camera
	root.add_child(_combat)
	_hit_marker = Control.new()
	_hit_marker.visible = false
	cross.add_child(_hit_marker)
	for sgn in [Vector2(1, 1), Vector2(-1, 1), Vector2(1, -1), Vector2(-1, -1)]:
		var l := Line2D.new()
		l.width = 2.5
		l.default_color = Color(1, 0.35, 0.2)
		l.add_point(Vector2(sgn.x * 7, sgn.y * 7))
		l.add_point(Vector2(sgn.x * 15, sgn.y * 15))
		_hit_marker.add_child(l)

	# javelin cooldown under the crosshair
	_cd_bar = ProgressBar.new()
	_cd_bar.show_percentage = false
	_cd_bar.custom_minimum_size = Vector2(90, 5)
	_cd_bar.size = Vector2(90, 5)
	_cd_bar.position = Vector2(-45, 28)
	_cd_bar.max_value = 255
	cross.add_child(_cd_bar)

	_bash_icon = BashCooldown.new()
	root.add_child(_bash_icon)
	_standard_icon = StandardIcon.new()
	root.add_child(_standard_icon)
	_prize_icon = PrizeIcon.new()
	root.add_child(_prize_icon)

	# bottom left: health
	var bl := Control.new()
	bl.set_anchors_and_offsets_preset(Control.PRESET_BOTTOM_LEFT)
	bl.mouse_filter = Control.MOUSE_FILTER_IGNORE
	root.add_child(bl)
	_hp_bar = ProgressBar.new()
	_hp_bar.show_percentage = false
	_hp_bar.max_value = 100
	_hp_bar.position = Vector2(24, -52)
	_hp_bar.size = Vector2(260, 22)
	var fill := StyleBoxFlat.new()
	fill.bg_color = Color(0.75, 0.12, 0.1)
	_hp_bar.add_theme_stylebox_override("fill", fill)
	bl.add_child(_hp_bar)
	_hp_label = Label.new()
	_hp_label.position = Vector2(30, -54)
	_hp_label.add_theme_font_size_override("font_size", 16)
	bl.add_child(_hp_label)

	# top bar (the standard layout shared with the strategy views): purse, score, clock
	_score_label = Label.new()
	_clock_label = Label.new()
	_money_label = Label.new()
	_money_label.add_theme_color_override("font_color", Color(1.0, 0.85, 0.3))
	root.add_child(UiKit.top_bar(_money_label, _score_label, _clock_label))
	var keys := UiKit.hint_line(Net.FACTION_SPECTATOR if _watching else Net.FACTION_SPARTA)
	if _watching:  # the map's camera keys do nothing from in here
		keys.text = "Through the Spartan's eyes  ·  V free camera  ·  Esc help"
	root.add_child(keys)

	_center_label = _label(root, "", 40, Control.PRESET_CENTER)
	_center_label.horizontal_alignment = HORIZONTAL_ALIGNMENT_CENTER
	_center_label.custom_minimum_size = Vector2(700, 0)
	_place(_center_label, -350, -130, 700)
	_steer_note = _label(root, "Cursor steering: move it off centre to turn (arrows too)", 14, Control.PRESET_BOTTOM_RIGHT)
	_place(_steer_note, -420, -62, 408)
	_steer_note.horizontal_alignment = HORIZONTAL_ALIGNMENT_RIGHT
	_steer_note.visible = false
	_status_label = _label(root, "", 16, Control.PRESET_TOP_RIGHT)
	_place(_status_label, -430, 58, 420)  # under the top bar
	_status_label.horizontal_alignment = HORIZONTAL_ALIGNMENT_RIGHT
	_status_label.autowrap_mode = TextServer.AUTOWRAP_WORD_SMART
	_refresh_status()
	_doctrine_label = _label(root, "", 16, Control.PRESET_TOP_RIGHT)  # a narrow column: news and reminders run down the middle
	_place(_doctrine_label, -340, 80, 328)
	_doctrine_label.horizontal_alignment = HORIZONTAL_ALIGNMENT_RIGHT
	_doctrine_label.autowrap_mode = TextServer.AUTOWRAP_WORD_SMART
	_doctrine_label.add_theme_color_override("font_color", Color(0.86, 0.68, 1.0))

	if _watching:
		_build_watch_hud(root)
		return

	# onboarding: objective box, prompts, markers, first-run banner, Esc help
	var hints := SpartanHints.new()
	hints.camera = _camera
	hints.money_label = _money_label
	root.add_child(hints)
	_help = HelpOverlay.make(Net.FACTION_SPARTA)
	add_child(_help)
	_relations = RelationsMenu.make(Net.FACTION_SPARTA, func() -> Dictionary: return Net.world.get("match", {}), Net.send_command)
	add_child(_relations)
	_relations.opened.connect(_on_cover.bind(true))
	_relations.closed.connect(_on_cover.bind(false))
	_shop = ShopScreen.new()
	add_child(_shop)
	_shop.opened.connect(_on_cover.bind(true))
	_shop.closed.connect(_on_cover.bind(false))
	MatchResult.cover_changed.connect(_on_cover)  # the result and server-gone cards have buttons to click
	_whisper = WhisperCue.new()
	add_child(_whisper)
	add_child(DealPopup.new())  # pacts: Enter takes one, \ passes
	if not _args.has("nointro"):
		_intro = IntroBanner.make("You are the Spartan.", [
			"Kleos: stand by a Theban mine to strip it, and plant Standards (order at the shop, E).",
			"Left click throws, right click bashes. Bash a Shieldwall to turn it, then throw.",
			"Hunt beasts for pelts and sell them at the Exchange (striped stalls, T).",
		])
		_intro.goal_for = Net.FACTION_SPARTA
		add_child(_intro)
		hints.intro = _intro
	if _args.has("help"):
		_help.open.call_deferred()


## What a spectator gets instead of the Spartan's prompts and panels: the help page and the way back.
func _build_watch_hud(root: Control) -> void:
	for own: Control in [_bash_icon, _standard_icon, _cd_bar]:  # his own cooldowns and orders, which are not sent
		own.visible = false
	_help = HelpOverlay.make(Net.FACTION_SPECTATOR)
	add_child(_help)
	MatchResult.cover_changed.connect(_on_cover)


func _refresh_status() -> void:
	if _status_label == null:
		return
	if Net.fake:
		_status_label.text = "demo: no server"
	else:
		# (cut off has its own card, match_result.gd)
		_status_label.text = "" if MatchResult.CUT_OFF.has(str(Net.status.get("problem", ""))) else Net.link_text("the spectator" if _watching else "the Spartan")


# ---- input ------------------------------------------------------------------------

func _input(event: InputEvent) -> void:
	if _watching:
		var k := event as InputEventKey
		if k != null and k.pressed and not k.echo and k.keycode == KEY_V and not _menu_up():
			get_viewport().set_input_as_handled()
			Net.set_meta("from_eyes", true)  # the map opens on him
			get_tree().change_scene_to_file.call_deferred("res://scenes/rts/rts_view.tscn")
		elif k != null and k.pressed and not k.echo and k.keycode == KEY_ESCAPE:
			_toggle_help()
			get_viewport().set_input_as_handled()
		return
	if event is InputEventMouseMotion and Input.mouse_mode == Input.MOUSE_MODE_CAPTURED and not Settings.cursor_look:
		var mm := event as InputEventMouseMotion
		_yaw = wrapf(_yaw + mm.relative.x * MOUSE_SENS * Settings.mouse_sens, 0.0, TAU)
		_pitch = clampf(_pitch - mm.relative.y * MOUSE_SENS * Settings.mouse_sens, -1.45, 1.45)
	elif event is InputEventMouseButton and (event as InputEventMouseButton).pressed and Input.mouse_mode != Input.MOUSE_MODE_CAPTURED and not _menu_up():
		_grab()
	elif event is InputEventKey and (event as InputEventKey).pressed and not (event as InputEventKey).echo and (event as InputEventKey).keycode == KEY_ESCAPE:
		_toggle_help()
		get_viewport().set_input_as_handled()


## Takes the mouse: locked to the window, or left free where it steers instead (CursorLook).
func _grab() -> void:
	Input.mouse_mode = Input.MOUSE_MODE_VISIBLE if _watching or Settings.cursor_look or MatchResult.is_up() else Input.MOUSE_MODE_CAPTURED


## True while the keys and buttons belong to the hero (not to a menu over the game).
func _playing() -> bool:
	if Settings.cursor_look:
		return not _menu_up() and get_window().has_focus()
	return Input.mouse_mode == Input.MOUSE_MODE_CAPTURED


func _notification(what: int) -> void:
	if what == NOTIFICATION_PREDELETE:
		_me.free()
	if what == NOTIFICATION_APPLICATION_FOCUS_IN and Input.mouse_mode == Input.MOUSE_MODE_CAPTURED:
		Input.mouse_mode = Input.MOUSE_MODE_VISIBLE  # the window system can drop the lock while we are away: take it again
		Input.mouse_mode = Input.MOUSE_MODE_CAPTURED
	elif what == NOTIFICATION_WM_MOUSE_EXIT:
		_cursor_out = true
	elif what == NOTIFICATION_WM_MOUSE_ENTER:
		_cursor_out = false


func _steer(dt: float) -> void:
	_steer_note.visible = not _watching and Settings.cursor_look and (_help == null or not _help.is_open())
	if _watching or not _playing() or _args.has("shot"):
		return
	var turn := CursorLook.key_turn()
	if Settings.cursor_look and not _cursor_out:
		var vp := get_viewport()
		turn += CursorLook.cursor_turn(vp.get_mouse_position(), vp.get_visible_rect().size)
	turn *= Settings.mouse_sens * dt
	_yaw = wrapf(_yaw + turn.x, 0.0, TAU)
	_pitch = clampf(_pitch + turn.y, -1.45, 1.45)


## A panel over the game has the mouse.
func _menu_up() -> bool:
	return (_help != null and _help.is_open()) or (_relations != null and _relations.is_open()) or (_shop != null and _shop.is_open()) or MatchResult.is_up()


## The relations panel and the trading screen need a free pointer; the lock comes back when they close.
func _on_cover(open: bool) -> void:
	if open:
		Input.mouse_mode = Input.MOUSE_MODE_VISIBLE
		if _intro != null and is_instance_valid(_intro):
			_intro.dismiss()
	elif not _args.has("shot") and not _menu_up() and is_inside_tree():
		_grab()


func _toggle_help() -> void:
	if _help == null:
		return
	_help.toggle()
	if _help.is_open():
		Input.mouse_mode = Input.MOUSE_MODE_VISIBLE
		if _intro != null and is_instance_valid(_intro):
			_intro.dismiss()
	elif not _args.has("shot"):
		_grab()


## Dionysus' revel is on: world_events.h kind 18, its last revel_s seconds (the warning comes first).
static func _revelling(w: Dictionary) -> bool:
	for row in w.get("objectives", []):
		if int(row[1]) == 12 and int(row[5]) == 18:
			return float(row[6]) <= 45.0
	return false


func _read_input() -> Dictionary:
	var mx := 0
	var my := 0
	var b := 0
	if _args.has("script-input"):
		# scripted: walk toward the enemy side and throw javelins, for screenshots
		var t := Time.get_ticks_msec() / 1000.0
		my = 127 if _frames < int(_args.get("walk", 20)) else 0
		mx = int(sin(t * 0.8) * 90.0) if _frames >= 20 else 0
		b = BTN_FIRE if int(t * 2.0) % 2 == 0 else 0
		if _frames == 3 and not _args.has("pose"):
			b |= BTN_PLANT
		return {"mx": mx, "my": my, "b": b}
	if _playing():
		if Input.is_key_pressed(KEY_W): my += 127
		if Input.is_key_pressed(KEY_S): my -= 127
		if Input.is_key_pressed(KEY_D): mx += 127
		if Input.is_key_pressed(KEY_A): mx -= 127
		if Input.is_mouse_button_pressed(MOUSE_BUTTON_LEFT): b |= BTN_FIRE
		if Input.is_key_pressed(KEY_SPACE): b |= BTN_JUMP
		if Input.is_mouse_button_pressed(MOUSE_BUTTON_RIGHT) or Input.is_key_pressed(KEY_SHIFT): b |= BTN_BASH
		if Input.is_key_pressed(KEY_E): b |= BTN_PLANT
		if Input.is_key_pressed(KEY_F): b |= BTN_USE
		if Input.is_key_pressed(KEY_TAB): b |= BTN_NEXT
	if _pig:
		b &= BTN_JUMP  # as the server has it, so that the prediction agrees
	if _drunk:  # the revel: his feet do not go quite where he tells them (what is sent is what is predicted)
		var sway := Vector2(mx, my).rotated(0.9 * sin(Time.get_ticks_msec() / 620.0))
		mx = clampi(roundi(sway.x), -127, 127)
		my = clampi(roundi(sway.y), -127, 127)
	return {"mx": mx, "my": my, "b": b}


## A spectator's eyes follow the watched hero's: where he looks, his shield, the blow he has just begun.
func _watch(dt: float) -> void:
	var hero: Array = Net.local_hero()
	if hero.size() <= 7:
		return
	var k := 1.0 - exp(-dt * 20.0)
	_yaw = wrapf(lerp_angle(_yaw, float(hero[4]), k), 0.0, TAU)
	_pitch = lerpf(_pitch, float(hero[5]), k)
	var guarding := (int(hero[7]) & FLAG_GUARD) != 0
	if guarding and not _vm_bash_prev:
		_vm_bash = 1.0
		Sfx.play("bash", null, -4.0)
	_vm_bash_prev = guarding


func _physics_process(_dt: float) -> void:
	if _watching:
		return  # nothing to send
	if not _have_view and not _args.has("nohud"):
		return  # wait for our hero: until then we do not know which way it faces
	var i := _read_input()
	var bash_down := (int(i["b"]) & BTN_BASH) != 0
	# The slam is shown when the bash happens, not on every press: a press on cooldown used to look like a bash that
	# failed to work.
	var me = Net.world.get("local", null)
	var slam := bash_down and not _vm_bash_prev
	var dash := false
	if me is Dictionary and me.has("bash"):
		slam = float(me["bash"]) > _bash_cd + 1.0
		_bash_cd = float(me["bash"])
		_bash_icon.set_left(_bash_cd)
		dash = bool(me["dash"]) and not _dashing
		_dashing = bool(me["dash"])
	if slam:  # holding it on raises the shield
		_vm_bash = 1.0
		Sfx.play("bash", null, -4.0)
	if dash:
		_fov_kick = 10.0
	_vm_bash_prev = bash_down
	_vm_fire = (int(i["b"]) & BTN_FIRE) != 0
	Net.send_input(int(i["mx"]), int(i["my"]), int(_yaw / TAU * 65536.0) & 0xFFFF, int(_pitch / (PI / 2.0) * 32767.0), int(i["b"]))


# ---- world ------------------------------------------------------------------------

static func _ground_yaw(sim_heading: float) -> float:
	# model faces -Z; sim heading 0 faces +x; positive turns toward +y (= +Z)
	return -sim_heading - PI / 2.0


func _on_world() -> void:
	if not is_inside_tree():  # one more may arrive while the view is being left
		return
	var w: Dictionary = Net.render_world  # remote entities, interpolated
	if _args.has("noents"):
		w = {}
	var seen: Dictionary = {}
	var swine := Circe.active(w)
	for u in w.get("units", []):
		var id := int(u[0])
		var known: Dictionary = _entities.get(id, {})
		# (Not while its health bar is up, which follows the camera, nor turning to stone or back from a pig.)
		if not swine and known.has("row") and not known.get("swine", false) and UnitMotion.only_moved(known["row"], u) and not (known["bar"] as Node3D).visible and (int(u[7]) & Gorgon.ORDER_STONE) == 0:
			known["target"] = Vector3(float(u[1]), _gy(float(u[1]), float(u[2])), float(u[2]))
			known["yaw"] = _ground_yaw(float(u[4]))
			seen[id] = true
			continue
		var kind := int(u[5])
		var owner := int(u[8])
		var giant := (int(u[7]) & 0x08) != 0  # schema.h kOrderGiant: a Cyclops
		var ent: String = "monster_cyclops" if giant else Models.unit_entity(kind, owner)
		var e := _ensure(id, "unit%d %s %d" % [kind, ent, owner], func() -> Node3D:
			var model: Node3D = FpsModels.make(ent, func() -> Node3D: return FpsModels.unit_placeholder(kind))
			var anim := UnitMotion.make_anim(ent, model)
			Models.dress_unit(model, kind, owner)  # (after: rigging the legs cuts new meshes)
			return anim)
		e["anim"] = e["node"]
		e["row"] = u
		e["swine"] = swine
		Circe.dress(e["node"], [(e["node"] as Node3D).get_child(0)], swine and float(u[1]) < 2048.0, Circe.band(owner))
		Gorgon.petrify((e["node"] as Node3D).get_child(0), (int(u[7]) & Gorgon.ORDER_STONE) != 0)
		Gorgon.sicken((e["node"] as Node3D).get_child(0), u.size() > 9 and int(u[9]) != 0)
		Shade.dress((e["node"] as Node3D).get_child(0), u.size() > 10 and int(u[10]) != 0)
		if kind == 7:
			Models.set_load(e["node"], ent, (int(u[6]) & Models.FLAG_LOADED) != 0, Models.precious(int(u[7])))
		e["max_hp"] = Models.UNIT_HP[clampi(kind - 1, 0, 11)] * (5 if giant else 1)
		e["busy"] = (int(u[7]) & 0x07) == 4
		e["order"] = (int(u[7]) & 0x07) % 4  # (4: standing at a job or route)
		if e["order"] == 3 and (int(u[6]) & 0x02) == 0:  # schema.h kFlagAttacking: no thrusts at what is out of reach
			e["order"] = 2
		e["stone"] = (int(u[7]) & Gorgon.ORDER_STONE) != 0
		e["trader"] = kind == 7
		e["loaded"] = (int(u[6]) & Models.FLAG_LOADED) != 0
		if kind == 4:
			Construction.builder(e["node"], (int(u[7]) & 0x07) == 4)
		e["hp_now"] = int(u[3])
		var winding := (int(u[6]) & FLAG_WINDUP) != 0
		if bool(e.get("winding", false)) and not winding and e.get("anim") != null:
			(e["anim"] as UnitAnim).trigger_attack()  # it has just sprung
		e["winding"] = winding
		e["chilled"] = (int(u[6]) & FLAG_CHILLED) != 0
		e["strike"] = (int(u[6]) & FLAG_STRIKE) != 0
		e["burning"] = (int(u[6]) & FLAG_BURNING) != 0
		_set_target(e, Vector3(float(u[1]), _gy(float(u[1]), float(u[2])), float(u[2])), float(u[4]), int(u[3]))
		seen[id] = true
	for b in w.get("buildings", []):
		var id := int(b[0])
		var kind := int(b[4])
		var look := Models.building_model(kind, int(b[8]))
		var e := _ensure(id, "bld%d" % kind, func() -> Node3D:
			var fallback: Callable = FpsModels.standard_placeholder if kind == 1 else (FpsModels.tower_placeholder if kind == 3 else FpsModels.tooth_field_placeholder)
			var node: Node3D = Models.built(look[0])
			if node == null:
				node = FpsModels.make(look[0], fallback)
			node.scale = Vector3.ONE * float(look[1])
			Models.dress(node, look[0])
			return node)
		e["max_hp"] = 600 if kind == 3 else 500
		if int(b[3]) < int(e.get("hp_seen", 0)):
			e["hurt_ms"] = Time.get_ticks_msec()
		e["hp_seen"] = int(b[3])
		_set_target(e, Vector3(float(b[1]), _gy(float(b[1]), float(b[2])), float(b[2])), 0.0, int(b[3]), false)
		if (kind == 7 or kind == 8) and b.size() > 10:
			Models.set_stock(e["node"], kind, int(b[10]))
		if kind == 8:
			Models.set_logs(e["node"], (int(b[7]) & Models.FLAG_LOADED) != 0)
		if kind == 11 and b.size() > 10:
			Models.set_forge(e["node"], (int(b[7]) & Models.FLAG_LOADED) != 0, int(b[10]))
			e["hearth"] = (int(b[7]) & Models.FLAG_LOADED) != 0
		Construction.update(e["node"], int(b[6]), kind != 1 and (int(b[7]) & 0x20) != 0)
		seen[id] = true
	for n in w.get("nodes", []):
		var id := int(n[0])
		var e := _ensure(id, "node", func() -> Node3D: return FpsModels.make("bronze_mine", FpsModels.mine_placeholder))
		_set_target(e, Vector3(float(n[1]), _gy(float(n[1]), float(n[2])), float(n[2])), 0.0, 0, false)
		seen[id] = true
	var my_id := -1
	var mine: Array = Net.local_hero()  # the camera is never delayed
	if mine.size() > 0:
		my_id = int(mine[0])
	for h in w.get("heroes", []):
		var id := int(h[0])
		if id == my_id:
			continue  # we are the camera
		var e := _ensure(id, "hero", func() -> Node3D: return FpsModels.make("spartan_hero", FpsModels.hero_placeholder))
		e["max_hp"] = 100
		_set_target(e, Vector3(float(h[1]), float(h[3]), float(h[2])), float(h[4]), int(h[6]), true)
		(e["node"] as Node3D).visible = (int(h[7]) & FLAG_DEAD) == 0
		var body: Array = (e["node"] as Node3D).get_children().filter(func(c: Node) -> bool: return c is Node3D and c != e["bar"] and c.name != Circe.NAME)
		Circe.dress(e["node"], body, Circe.active(w) and float(h[1]) < 2048.0, Color(0.8, 0.15, 0.1))
		seen[id] = true
	_update_objectives(w, seen)
	_update_maze(mine)
	for id in _entities.keys():
		if not seen.has(id):
			var gone: Dictionary = _entities[id]
			if gone.has("anim") and UnitMotion.looks_dead(gone):
				UnitMotion.retire(gone, self)  # falls instead of popping out
			elif gone["tag"] == "bld3" and Time.get_ticks_msec() - int(gone.get("hurt_ms", -100000)) < UnitMotion.RECENT_HURT_MS:
				_fall(gone)  # a tower pulled down, not one that only passed out of sight
			else:
				if str(gone["tag"]).begins_with("beast") and (gone["node"] as Node3D).visible:
					_topple(gone)  # a summoned beast is struck off the list as it dies
				(gone["node"] as Node3D).queue_free()
			_entities.erase(id)
	UnitMotion.places(w)
	_work_sites.clear()
	for site in _entities.values():
		if site.get("tag", "") in ["node", "bld4", "bld7", "bld10", "bld11"]:
			_work_sites.append(site["target"])
	_update_hud(mine)


## A destroyed tower: it leans and sinks in its own dust, as in the strategy view.
func _fall(e: Dictionary) -> void:
	var node := e["node"] as Node3D
	(e["bar"] as Node3D).visible = false
	for offset in [Vector3(-1.6, 1.0, 0.8), Vector3(1.4, 2.5, -0.6), Vector3(0.2, 4.0, 1.0)]:
		_flash(node.position + offset, 1.3, Color(0.62, 0.55, 0.45, 0.8), 0.9)
	var t := node.create_tween()
	t.set_parallel(true)
	t.tween_property(node, "position:y", node.position.y - 7.0, 1.4).set_ease(Tween.EASE_IN).set_trans(Tween.TRANS_QUAD)
	t.tween_property(node, "rotation:z", 0.2, 1.4)
	t.chain().tween_callback(node.queue_free)


## A rematch: entity ids start again, and last match's best health and carried goods say nothing about this one.
## Toward the middle of the map, where the things to do are. The server's own facing is east, which from home looks
## out past the edge. `given` is used where there is no map to measure.
func _inland_yaw(at: Vector3, given: float) -> float:
	if _map_view == null:
		return wrapf(given, 0.0, TAU)
	var mid: Vector2 = _map_view.call("world_size") * 0.5
	return fposmod(atan2(mid.y - at.z, mid.x - at.x), TAU)


func _on_new_match() -> void:
	_have_view = false  # a rematch starts him at home again, facing inland
	for id in _entities:
		(_entities[id]["node"] as Node3D).queue_free()
	_entities.clear()
	_hp_max = 100
	_carried = Vector4i.ZERO


## The Minotaur (a monster entity of kind 3). Every visit finds it whole: it heaves up out of the floor when the hero
## first sees it, and lies and sinks when it is slain.
func _update_minotaur(under: bool, hero: Vector2) -> void:
	if under and not _was_under:  # a new Labyrinth, a new bull
		_bull_due = true
		if _maze != null:
			_maze.forget_walls()
		if _minotaur != null:
			_minotaur.queue_free()
			_minotaur = null
	_was_under = under
	var row = null
	for mo in Net.world.get("monsters", []):
		if int(mo[6]) == 3:
			row = mo
	if row == null or Time.get_ticks_msec() - _bull_fell_ms < 1000:
		if _minotaur != null:
			_minotaur.visible = false  # out of sight of the server's snapshot
		return
	if _minotaur == null:
		_minotaur = MonsterActor.new().setup("minotaur", FpsModels.hero_placeholder)
		add_child(_minotaur)
		_minotaur.visible = false
	# nav.h Mode: 0 patrol, 1 track, 2 charge, 3 stunned. The monster animator knows patrol / chase / return.
	var nav_mode := int(row[4])  # (4: gathering at a wall he is about to smash)
	var at := Vector2(float(row[1]), float(row[2])) / 100.0
	_minotaur.apply_server_state(Vector3(at.x, 0, at.y), float(row[3]) * TAU / 65536.0,
		0 if nav_mode == 0 or nav_mode >= 3 else 1, (int(row[5]) & 1) != 0)
	_minotaur.anim.brace = 1.0 if nav_mode == 4 else 0.0
	if _maze != null:
		_maze.minotaur_wall(at, float(row[3]) * TAU / 65536.0, nav_mode)
		if nav_mode == 4:
			_bull_due = false  # he does not rise out of the floor once you have heard him at the wall
	if not _bull_due:
		_minotaur.visible = true
	elif under and (hero.distance_to(at) < 6.0 or (hero.distance_to(at) < 25.0 and _maze != null and _maze.sees(hero, at))):
		_bull_due = false
		_minotaur.visible = true
		_minotaur.rise()
		Sfx.play("bellow", at, 6.0)


func _minotaur_falls() -> void:
	if _minotaur == null:
		return
	var at := Vector2(_minotaur.position.x, _minotaur.position.z)
	_minotaur.visible = true
	_minotaur.fall()
	_minotaur = null
	_bull_due = true
	_bull_fell_ms = Time.get_ticks_msec()
	Sfx.play("bellow", at, 6.0, 0.6)


## The Labyrinth: the Minotaur, the gate prompt, and the lighting that suits being underground.
func _update_maze(mine: Array) -> void:
	var hx := 0.0
	var hy := 0.0
	if mine.size() > 2:
		hx = float(mine[1])
		hy = float(mine[2])
	var under := MazeView.inside(hx)
	_update_minotaur(under, Vector2(hx, hy))
	_maze_light.visible = under
	if _maze != null:
		_maze.settle_gates(_gy)
	_env.ambient_light_energy = 0.1 if under else SceneLight.HERO_AMBIENT
	_env.background_color = Color(0.02, 0.02, 0.03) if under else Color(0.55, 0.7, 0.85)
	_env.fog_enabled = under or not _args.has("nofog")
	_env.fog_density = 0.03 if under else 0.004
	_env.fog_light_color = Color(0.05, 0.04, 0.03) if under else Color(0.7, 0.78, 0.88)
	if _maze != null:
		_maze.update_traps(Net.world.get("objectives", []))
		_maze.update_hero(hx, hy, not _args.has("nohud") and mine.size() > 2, int(Net.world.get("me", {}).get("below_cd", 0)))
	if _hades == null and Net.hades:
		_hades = HadesView.new()
		add_child(_hades)
	if _hades != null:
		_hades.update(Net.world, Vector2(hx, hy), _gy, get_process_delta_time(), not _args.has("nohud") and mine.size() > 2)
	if HadesView.inside(hx):
		_env.ambient_light_energy = 1.1
		_env.background_color = Color(0.03, 0.03, 0.06)
		_env.fog_light_color = Color(0.06, 0.08, 0.12)
		_env.fog_density = 0.012


func _ensure(id: int, tag: String, make: Callable) -> Dictionary:
	if _entities.has(id) and _entities[id]["tag"] == tag:
		return _entities[id]
	if _entities.has(id):
		(_entities[id]["node"] as Node3D).queue_free()
	var node: Node3D = make.call()
	add_child(node)
	if tag.begins_with("unit"):  # (the body only: the health bar below draws itself)
		for child: Node3D in node.get_children():
			_crowd.add(child)
	# A dark backing at full width and the health left on top of it. The billboard ignores node scale, so the
	# health is shown by resizing the quad itself (_set_bar).
	var bar := _bar_quad(Color(0.08, 0.05, 0.05), 10)
	bar.visible = false
	var fill := _bar_quad(Color(0.9, 0.15, 0.1), 11)
	fill.name = "Fill"
	bar.add_child(fill)
	node.add_child(bar)
	var e := {"node": node, "tag": tag, "target": Vector3.ZERO, "yaw": 0.0, "bar": bar, "max_hp": 1, "fresh": true}
	_entities[id] = e
	return e


func _set_target(e: Dictionary, pos: Vector3, heading: float, hp: int, rotate: bool = true) -> void:
	e["target"] = pos
	if rotate:
		e["yaw"] = _ground_yaw(heading)
	var node := e["node"] as Node3D
	if e["fresh"]:
		node.position = pos
		node.rotation.y = e["yaw"]
		e["fresh"] = false
	if hp < int(e.get("seen_hp", hp)):
		e["flash_until"] = Time.get_ticks_msec() + FLASH_MS
	e["seen_hp"] = hp
	var bar := e["bar"] as MeshInstance3D
	var frac := clampf(float(hp) / float(e["max_hp"]), 0.0, 1.0)
	bar.visible = frac < 0.999 and hp > 0
	if not bar.visible:
		return  # most are unhurt: no work for a bar nobody sees
	var near := 1.0  # up close a bar stops growing on screen (it used to stretch across the whole view)
	if _camera != null:
		near = clampf(_camera.position.distance_to(pos) / BAR_FULL_M, 0.2, 1.0)
	var size := Vector3(maxf(frac, 0.02), (3.0 if e["tag"].begins_with("bld") else 1.5) * near, 0.12 * near)
	if e.get("bar_size") != size:  # resizing a quad rebuilds its mesh
		e["bar_size"] = size
		_set_bar(bar, size.x, size.y, size.z)
	bar.position = Vector3(0, 6.0 if e["tag"] == "bld1" else (3.2 if e["tag"].begins_with("bld") else (3.8 if str(e["tag"]).begins_with("beast4") else (3.5 if bool(e.get("rigged", false)) and not str(e["tag"]).begins_with("beast10") else 2.7))), 0)  # (the Hydra stands tall)
	bar.rotation.y = -node.rotation.y


static func _bar_quad(color: Color, priority: int) -> MeshInstance3D:
	var quad := QuadMesh.new()
	quad.size = Vector2(1.0, 0.12)
	var m := StandardMaterial3D.new()
	m.shading_mode = BaseMaterial3D.SHADING_MODE_UNSHADED
	m.billboard_mode = BaseMaterial3D.BILLBOARD_ENABLED
	m.transparency = BaseMaterial3D.TRANSPARENCY_ALPHA  # so that render_priority orders the two quads
	m.albedo_color = color
	m.no_depth_test = true
	m.render_priority = priority
	var bar := MeshInstance3D.new()
	bar.mesh = quad
	bar.material_override = m
	bar.cast_shadow = GeometryInstance3D.SHADOW_CASTING_SETTING_OFF
	return bar


## `bar` is the backing; its child holds the health, shrinking toward the left.
static func _set_bar(bar: MeshInstance3D, frac: float, width: float, tall: float = 0.12) -> void:
	(bar.mesh as QuadMesh).size = Vector2(width, tall)
	var fill := (bar.get_node("Fill") as MeshInstance3D).mesh as QuadMesh
	fill.size = Vector2(width * frac, tall)
	fill.center_offset.x = -width * (1.0 - frac) / 2.0


## A struck body blinks white, so a hit reads even at the far end of a throw.
## A beast standing over its prey turns to it (it used to bite facing wherever it last walked).
func _face_prey(e: Dictionary, pos: Vector3, w: Dictionary, reach := 6.0) -> void:
	var best := reach
	var at := Vector2(pos.x, pos.z)
	var prey := Vector2.INF
	for u in w.get("units", []):
		var p := Vector2(float(u[1]), float(u[2]))
		if p.distance_to(at) < best:
			best = p.distance_to(at)
			prey = p
	var me = w.get("local", null)
	if me is Dictionary:
		var p := Vector2(float(me.get("x", 0)), float(me.get("y", 0)))
		if p.distance_to(at) < best:
			prey = p
	if prey != Vector2.INF:
		e["yaw"] = atan2(-(prey.x - at.x), -(prey.y - at.y))


## A slain beast flops over and sinks into the ground instead of blinking out (janky_roll.gd).
func _topple(e: Dictionary) -> void:
	JankyRoll.topple(self, e["node"], e["bar"])


## The body's overlay: the white blink of a blow, else the frost of a chilling weapon. A burning one carries flames.
func _flash_body(e: Dictionary, on: bool) -> void:
	_set_flames(e, bool(e.get("burning", false)))
	var want := 1 if on else (2 if bool(e.get("chilled", false)) else 0)
	if int(e.get("overlay", 0)) == want:
		return
	e["overlay"] = want
	if _chill_mat == null:
		_chill_mat = StandardMaterial3D.new()
		_chill_mat.shading_mode = BaseMaterial3D.SHADING_MODE_UNSHADED
		_chill_mat.transparency = BaseMaterial3D.TRANSPARENCY_ALPHA
		_chill_mat.albedo_color = Color(0.3, 0.65, 1.0, 0.6)
	if _flash_mat == null:
		_flash_mat = StandardMaterial3D.new()
		_flash_mat.shading_mode = BaseMaterial3D.SHADING_MODE_UNSHADED
		_flash_mat.transparency = BaseMaterial3D.TRANSPARENCY_ALPHA
		_flash_mat.albedo_color = Color(1.0, 0.95, 0.85, 0.75)
	var bar := e["bar"] as Node
	for mi in (e["node"] as Node3D).find_children("*", "MeshInstance3D", true, false):
		if mi != bar and mi.get_parent() != bar and mi.get_parent().name != "HeadBars":
			(mi as MeshInstance3D).material_overlay = _flash_mat if want == 1 else (_chill_mat if want == 2 else null)


func _set_flames(e: Dictionary, on: bool) -> void:
	var node := e["node"] as Node3D
	var fire := e.get("fire") as Node3D
	if not on:
		if fire != null:
			fire.visible = false
		return
	if fire == null:
		fire = Node3D.new()
		var mat := StandardMaterial3D.new()
		mat.shading_mode = BaseMaterial3D.SHADING_MODE_UNSHADED
		mat.albedo_color = Color(1.0, 0.45, 0.05)
		var girth := 0.4  # how far out the flames stand, so that a broad body does not hide them
		for mi in node.find_children("*", "MeshInstance3D", true, false):
			if mi != e["bar"] and mi.get_parent() != e["bar"]:
				var box := (mi as MeshInstance3D).get_aabb()
				girth = maxf(girth, minf(minf(box.size.x, box.size.z) * 0.55, 1.1))
		for i in 5:
			var cone := CylinderMesh.new()
			cone.top_radius = 0.0
			cone.bottom_radius = 0.16
			cone.height = 0.55
			cone.radial_segments = 5
			cone.material = mat
			var tongue := MeshInstance3D.new()
			tongue.mesh = cone
			tongue.cast_shadow = GeometryInstance3D.SHADOW_CASTING_SETTING_OFF
			var a := TAU * float(i) / 5.0
			tongue.position = Vector3(cos(a) * girth, 0.55 + 0.25 * float(i % 3), sin(a) * girth)
			fire.add_child(tongue)
		node.add_child(fire)
		e["fire"] = fire
	fire.visible = true
	var t := Time.get_ticks_msec() * 0.018
	for i in fire.get_child_count():
		(fire.get_child(i) as Node3D).scale = Vector3.ONE * (0.8 + 0.4 * absf(sin(t + float(i) * 1.7)))


var _town: Node3D  # the merchants' trading post at the shop spot
var _port_mark: Node3D
var _festival_dress: Node3D  # the Merchants' festival at the port
var _post_marks := {}   # trade post id -> its model


var _shrine_nodes := {}
## Beasts, the relic and the riddle stones: [id, kind, x, y, progress, aux0, aux1] (docs/prototype.md).
var _whisper: WhisperCue


func _make_star() -> Node3D:
	var mesh := CylinderMesh.new()
	mesh.top_radius = 0.35
	mesh.bottom_radius = 0.7
	mesh.height = 30.0
	var mat := StandardMaterial3D.new()
	mat.albedo_color = Color(1.0, 0.85, 0.3, 0.55)
	mat.transparency = BaseMaterial3D.TRANSPARENCY_ALPHA
	mat.shading_mode = BaseMaterial3D.SHADING_MODE_UNSHADED
	mesh.material = mat
	var shaft := MeshInstance3D.new()
	shaft.mesh = mesh
	shaft.position.y = 15.0
	var holder := Node3D.new()
	holder.add_child(shaft)
	return holder

func _update_objectives(w: Dictionary, seen: Dictionary) -> void:
	if _whisper != null:
		_whisper.listen(w, _camera, self)
	var port = w.get("port", null)
	if port is Dictionary:  # the neutral port: a blue pillar
		if _port_mark == null:
			_port_mark = Landmarks.make("dock")
			add_child(_port_mark)
		var at := Vector2(float(port.get("x", 0)), float(port.get("y", 0)))
		Landmarks.place_dock(_port_mark, at, _gy(at.x, at.y), _map_view)
		if _festival_dress == null:
			_festival_dress = Models.festival_dress()
			add_child(_festival_dress)
		_festival_dress.position = Vector3(at.x, _gy(at.x, at.y), at.y)
		_festival_dress.rotation.y = _port_mark.rotation.y
		_festival_dress.visible = int((w.get("match", {}) as Dictionary).get("festival", 0)) > 0
	for r in w.get("shrines", []):  # shrines: the altar model, dimmed while sealed
		var sid := int(r[0])
		if not _shrine_nodes.has(sid):
			var sn := FpsModels.make("altar_shrine", FpsModels.stone_placeholder.bind(true))
			add_child(sn)
			_shrine_nodes[sid] = sn
		var shrine := _shrine_nodes[sid] as Node3D
		shrine.position = Vector3(float(r[1]), _gy(float(r[1]), float(r[2])), float(r[2]))
		Landmarks.seal(shrine, int(r[4]) != 0)
	var shop = w.get("shop", null)
	if shop is Dictionary:
		if _town == null:
			_town = MerchantTown.new()
			add_child(_town)
		_town.position = Vector3(float(shop.get("x", 0)), _gy(float(shop.get("x", 0)), float(shop.get("y", 0))), float(shop.get("y", 0)))
	for o in w.get("objectives", []):
		var id := int(o[0])
		var kind := int(o[1])
		var pos := Vector3(float(o[2]), _gy(float(o[2]), float(o[3])), float(o[3]))  # on the ground: a hill lifts it (beasts stood at 0 and waded into hills)
		var e: Dictionary
		match kind:
			39:  # a treasure to carry
				var what := int(o[5])
				e = _ensure(id, "treasure%d" % what, func() -> Node3D: return Deer.treasure(what))
				((e["node"] as Node3D).get_node("held") as Node3D).position.y = 2.4 if int(o[6]) != 0 else 0.0
				_set_target(e, pos, 0.0, 0, false)
				seen[id] = true
			38:  # a heap of Midas' gold
				e = _ensure(id, "gold", func() -> Node3D: return SiteProps.gold_heap())
				(e["node"] as Node3D).position = pos
				_set_target(e, pos, 0.0, 0, false)
				seen[id] = true
			1:
				var bk := FpsModels.beast_kind(o)
				if HadesView.inside(pos.x):
					e = _ensure(id, "cerberus", HadesView.make_hound)
				else:
					var model: String = FpsModels.BEAST_MODELS[bk]
					var kept: Dictionary = _entities.get(id, {})  # a head lost or grown swaps the model; it keeps facing the same way
					e = _ensure(id, "beast%d_%s" % [bk, model], func() -> Node3D:
						var body := FpsModels.make(model, FpsModels.beast_placeholder)
						body.set_meta("legs", LegRig.rig_beast(model, body))
						return body)
					if bk >= Deer.KIND:
						Deer.dress(e["node"], bk)
					e["rigged"] = bk >= 4  # it strikes with its own necks, tail or breath, without tipping over
					if e["fresh"] and str(kept.get("tag", "")).begins_with("beast"):
						for k in ["yaw", "seen_hp", "winding", "trod", "trod_ms"]:
							if kept.has(k):
								e[k] = kept[k]
				e["max_hp"] = 100  # beasts send their health as a percentage
				if bk == 0 or bk == 5:  # a quest's quarry stands bigger
					(e["node"] as Node3D).scale = Vector3.ONE * Sites.quarry_size(w, Vector2(float(o[2]), float(o[3])))
				e["span"] = FpsModels.BEAST_SPANS.get(bk, Vector2.ZERO)
				if (bk == 8 or bk == 9) and ((int(o[5]) >> 2) & 3) != 0:
					e["span"] = Vector2.ZERO  # on the wing
				if e["span"] != Vector2.ZERO:  # over a dip its ends rest on the banks, not in them
					var ahead := Vector3(-sin(e["yaw"]), 0, -cos(e["yaw"])) * (e["span"] as Vector2).x
					pos.y = maxf(pos.y, (_gy(pos.x + ahead.x, pos.z + ahead.z) + _gy(pos.x - ahead.x, pos.z - ahead.z)) * 0.5)
				# a monster gathering or striking keeps its aim: shouldered back by the Spartan, it must not turn its back
				var rolling := bk == 3 and ((int(o[5]) >> 2) & 3) != 0  # the werewolf has just got out of a throw's way
				if rolling and not bool(e.get("rolling", false)):
					e["roll_t"] = 0.0
					e["roll_from"] = (e["node"] as Node3D).position
					e["roll_way"] = JankyRoll.way(e["roll_from"], pos, (e["node"] as Node3D).basis)
				e["rolling"] = rolling
				var holding := rolling or bk > 4 and ((int(o[6]) & 8) != 0 or (int(o[5]) & 2) != 0)
				var now := Time.get_ticks_msec()
				var way := Heading.step(e, pos, now)
				if bk == 4:  # the server turns it: its heads must hang where they are struck
					way = NAN
					e["yaw"] = _ground_yaw(float(int(o[5]) >> 2) / 64.0 * TAU)
				if not is_nan(way) and not holding and not w.get("shoved", {}).has(id):
					e["yaw"] = way
				var still := Heading.standing(e, now)
				_set_target(e, pos, 0.0, int(o[4]), false)
				if bk == 10 or bk == 11:  # the Spartos: in the air, or lying as bones
					(e["node"] as Node3D).set_meta("state", (int(o[5]) >> 2) & 3)
				elif bk == 8 or bk == 9:  # a flier: its height, and its health bar with it
					var up: float = FpsModels.FLIGHT_HEIGHT[(int(o[5]) >> 2) & 3]
					(e["node"] as Node3D).set_meta("alt", up)
					(e["bar"] as Node3D).position.y = up + 2.8
				if (e["node"] as Node3D).visible and (int(o[5]) & 1) != 0 and int(o[4]) <= 0:
					_topple(e)  # killed where it could be seen
				(e["node"] as Node3D).visible = (int(o[5]) & 1) == 0
				var biting := (int(o[5]) & 2) != 0
				if biting and not bool(e.get("biting", false)):
					e["bite_t"] = 0.0
				e["biting"] = biting
				# a monster's aim is fixed as it gathers itself, so it must not be seen turning after that
				if (int(o[6]) & 1) != 0 and still and bk != 4 and not (bk > 4 and (bool(e.get("winding", false)) or bool(e.get("biting", false)))):
					_face_prey(e, pos, w)
				# the manticore backs away as it shoots: it keeps its face to whoever it is shooting at
				if bk == 6 and (int(o[6]) & 1) != 0 and not (bool(e.get("winding", false)) or bool(e.get("biting", false))):
					_face_prey(e, pos, w, 15.0)
				var winding := (int(o[6]) & 8) != 0 and bk != 4  # gathering to rush: rears back like a charging unit
				if bool(e.get("winding", false)) and not winding and e.get("anim") != null:
					(e["anim"] as UnitAnim).trigger_attack()
				e["winding"] = winding
				e["winded"] = bk != 8 and bk != 4 and (int(o[6]) & 16) != 0  # the Hydra's bit is its open stumps
				if bk == 8:  # the harpy's bit says it is making off with something
					(e["node"] as Node3D).set_meta("laden", (int(o[6]) & 16) != 0)
				e["burning"] = (int(o[6]) & 32) != 0
				e["chilled"] = (int(o[6]) & 64) != 0
				if bk == 4:  # a bar over each head instead of one over the whole beast
					HydraHeads.apply(e["node"] as Node3D, e["node"] as Node3D, HydraHeads.read(w.get("objectives", [])), 0.8)
					(e["bar"] as Node3D).visible = false
			2:
				e = _ensure(id, "relic", func() -> Node3D: return FpsModels.make("objective_relic", FpsModels.relic_placeholder))
				var held := int(o[5])  # relic.gd: on a city's bearer it rides over his head; on the Spartan it is out of sight
				_set_target(e, pos + Vector3(0, 2.3 if held == 2 else 0.0, 0), 0.0, 100, false)
				(e["node"] as Node3D).scale = Vector3.ONE * (0.45 if held == 2 else 1.0)
				(e["node"] as Node3D).visible = held != 1 and Vector2(pos.x, pos.z) != Vector2.ZERO  # (carried: no place in that row)
			Scenery.KIND:  # an old building with something to give (scenery.gd)
				if not _post_marks.has(id):
					_post_marks[id] = Scenery.make(int(o[5]))
					add_child(_post_marks[id])
				(_post_marks[id] as Node3D).position = pos
				Scenery.update(_post_marks[id], o)
				seen[id] = true
				continue
			4:  # a trade post: crates show the stock
				if not _post_marks.has(id):
					_post_marks[id] = Landmarks.make("post")
					add_child(_post_marks[id])
				(_post_marks[id] as Node3D).position = pos  # (pos.y is already the ground's height there)
				Landmarks.set_post_stock(_post_marks[id], int(o[5]))
				seen[id] = true
				continue
			6:  # a Theban beacon: stand in it alone to put it out
				if not _post_marks.has(id):
					_post_marks[id] = Landmarks.make("beacon")
					add_child(_post_marks[id])
				(_post_marks[id] as Node3D).position = pos  # (pos.y is already the ground's height there)
				Landmarks.set_beacon(_post_marks[id], int(o[5]) == 1, int(o[4]))
				seen[id] = true
				continue
			10:  # Typhon, not to be fought
				e = _ensure(id, "giant", func() -> Node3D: return Typhon.new(_gy))
				_set_target(e, pos, 0.0, 100, false)
				(e["node"] as Node3D).call("tell", o, w)
			15:  # the Labyrinth's way out: a ring of light and its prize; gone while it rests
				if _maze != null:
					_maze.set_exit(Vector3(pos.x, 0, pos.z), int(o[5]) == 0)
				continue
			33:  # a Standard not yet planted: waiting at the dock or lying where he fell (his own on his back he cannot see)
				if int(o[5]) == 1:
					continue  # (planted: its building row draws it)
				e = _ensure(id, "banner", func() -> Node3D: return Models.banner(FpsModels.make("lambda_standard", FpsModels.standard_placeholder)))
				_set_target(e, pos, 0.0, 100, false)
				Models.set_banner(e["node"], int(o[5]))
				if int(o[5]) == 3:
					(e["node"] as Node3D).visible = false
			26:  # the Argo's star: a gold shaft of light on the ground it hangs over
				e = _ensure(id, "argostar", _make_star)
				_set_target(e, pos, 0.0, 100, false)
			17:  # a shrine room: stand by the altar to be healed; the light is out while it rests
				e = _ensure(id, "mazealtar", func() -> Node3D: return MazeView.make_altar())
				_set_target(e, pos, 0.0, 100, false)
				((e["node"] as Node3D).find_child("Lit", true, false) as Node3D).visible = int(o[5]) == 0
			18:  # a treasure room: gone once taken
				e = _ensure(id, "mazehoard", func() -> Node3D: return MazeView.make_hoard())
				_set_target(e, pos, 0.0, 100, false)
				(e["node"] as Node3D).visible = int(o[5]) == 0
			7, 8:  # Labyrinth goals: a glowing pillar (gold shard vault, red heart); gone once taken
				e = _ensure(id, "mazegoal%d" % kind, func() -> Node3D: return FpsModels.goal_pillar(Color(1.0, 0.85, 0.3) if kind == 7 else Color(1.0, 0.3, 0.25)))
				_set_target(e, pos, 0.0, 100, false)
				(e["node"] as Node3D).visible = int(o[5]) == 0
			3:
				var lit := int(o[5]) == 1
				e = _ensure(id, "stone%d" % (1 if lit else 0), func() -> Node3D: return FpsModels.make("objective_stone", FpsModels.stone_placeholder.bind(lit)))
				_set_target(e, pos, 0.0, 100, false)
				var glow := (e["node"] as Node3D).find_child("Glow", true, false) as Node3D
				if glow:
					glow.visible = lit
		seen[id] = true


func _update_hud(mine: Array) -> void:
	if _args.has("nohud"):
		return
	var w: Dictionary = Net.world
	var me: Dictionary = w.get("me", {})
	var mt: Dictionary = w.get("match", {})
	var goal := int(mt.get("goal", 150))
	_score_label.text = UiKit.score_line(mt, Net.FACTION_SPECTATOR if _watching else Net.FACTION_SPARTA, 0)  # (the clock line names the goal)
	var left := int(mt.get("left", 0))
	_clock_label.text = "%d:%02d     first to %d Kleos" % [left / 60, left % 60, goal]
	var banners := int(me.get("standards", 0))  # bits 0-1 planted, bits 2-4 where the next one is (sim.h Banner)
	_standard_icon.show_state(banners & 3, (banners >> 2) & 7)
	_update_way_home()
	_doctrine_label.text = doctrine_warning(int(mt.get("doctrine", 0)))
	var hp := 0
	var flags := 0
	var cd := 0
	if mine.size() > 0:
		hp = int(mine[6])
		flags = int(mine[7])
		cd = int(mine[8])
	_hp_max = maxi(_hp_max, hp)  # the server sends no maximum: the most health seen is it (a hero spawns at full)
	_hp_bar.max_value = maxi(_hp_max, 1)
	_hp_bar.value = hp
	_hp_label.text = "%d" % hp
	_cd_bar.value = 255 - cd
	var dead := (flags & FLAG_DEAD) != 0 or (mine.size() > 0 and hp <= 0)
	if not dead and mine.size() > 0:
		_carried = Vector4i(int(me.get("drachma", 0)), int(me.get("goods", 0)), int(me.get("pelts", 0)), int(me.get("adamant", 0)))
		_fell_below = mine.size() > 2 and MazeView.inside(float(mine[1]))
	if (flags & FLAG_HURT) != 0:
		_hurt_flash.color.a = 0.35
	if int(mt.get("phase", 1)) == 2:
		_center_label.text = ""  # the result card (MatchResult) says it
	elif dead and _watching:
		_center_label.text = "THE SPARTAN HAS FALLEN"
	elif dead:
		var rs := float(me.get("respawn_ds", 0)) / 10.0
		var lost := []  # dying costs most of what he carries, and some Kleos: say how much went
		var drachma := _carried.x - int(me.get("drachma", 0))
		var goods := _carried.y - int(me.get("goods", 0))
		var pelts := _carried.z - int(me.get("pelts", 0))
		var bars := _carried.w - int(me.get("adamant", 0))
		if drachma > 0: lost.append("%d drachma" % drachma)
		if goods > 0: lost.append("%d goods" % goods)
		if pelts > 0: lost.append("%d %s" % [pelts, "pelt" if pelts == 1 else "pelts"])
		if bars > 0: lost.append("%d adamantium" % bars)
		lost.append("up to %d Kleos" % (40 if _fell_below else 20))  # (sim_tuning.h kDeathKleos, ...Below)
		_center_label.text = "FALLEN%s\nreturning in %.1f\nyou lost %s" % [" IN THE LABYRINTH" if _fell_below else "", rs, ", ".join(lost)]
	elif int(mt.get("phase", 1)) == 0:
		_center_label.text = "waiting to begin"
	else:
		_center_label.text = ""
	if mine.size() > 0:
		_pig = Circe.active(Net.world) and float(mine[1]) < 2048.0
		_drunk = float(mine[1]) < 2048.0 and _revelling(Net.world)
		var target := Vector3(float(mine[1]), float(mine[3]) + (0.4 if dead else PIG_EYE if _pig else EYE_HEIGHT), float(mine[2]))
		if not _have_view:
			_eye = target
			_yaw = _inland_yaw(target, float(mine[4]))
			_have_view = true
		else:
			_eye = target  # smoothed in _process
		if _last_dead and not dead and not _watching:
			_yaw = _inland_yaw(target, float(mine[4]))
		_last_dead = dead
		_vm_dead = dead


func _on_event(ev: Dictionary) -> void:
	if not is_inside_tree():  # one more may arrive while the view is being left
		return
	var t := _event_type(ev.get("type", -1))
	var pos := Vector3(float(ev.get("x", 0)), 1.0, float(ev.get("y", 0)))
	var etype := str(ev.get("type", ""))
	if etype == "objective_done" and int(ev.get("a", 0)) == MINOTAUR_EVENT_ID:
		_minotaur_falls()
	if etype == "proj_launch":
		_proj_launch(ev)
		var lh: Array = Net.local_hero()
		if lh.size() > 2 and Vector2(float(lh[1]), float(lh[2])).distance_to(Vector2(pos.x, pos.z)) < 2.0:
			_my_shots[int(ev.get("a", 0))] = true
		return
	if etype == "proj_land":
		if _my_shots.erase(int(ev.get("a", 0))) and int(ev.get("b", 0)) == 3:
			Sfx.play("clank")
			if _combat != null:
				_combat.blocked()
		_proj_land(ev)
		return
	if etype == "swing":
		_swing(ev)
		return
	if etype == "kill" and _entities.has(int(ev.get("a", 0))):
		UnitMotion.killed(_entities[int(ev.get("a", 0))])
	var mine := int(ev.get("b", -1)) == Net.me_player
	match t:
		EV_FIRE:
			_shot(ev, pos)
		EV_HIT:
			_flash(pos, 0.35, Color(1.0, 0.6, 0.2), 0.15)
			if mine:
				_hitmarker = 0.18
			var lh: Array = Net.local_hero()
			if lh.size() > 2 and int(ev.get("a", -1)) == int(lh[0]):
				_hurt_by(Vector2(float(lh[1]), float(lh[2])))
		EV_KILL:
			_burst(pos)
			if mine and _combat != null:
				_combat.kill()
		EV_PLANTED:
			_ring(pos)
		EV_STANDARD_LOST:
			_burst(pos)


## An instant shot: a javelin in the Labyrinth. On the surface everything thrown is a real projectile, drawn from its own
## proj_launch event, and the "fire" event is only there for the far views and the Argo disc.
func _shot(ev: Dictionary, pos: Vector3) -> void:
	var lh: Array = Net.local_hero()
	var own := lh.size() > 2 and int(ev.get("a", -1)) == int(lh[0])
	if own:
		_recoil = 1.0
		_vm_throw = 1.0
	if not MazeView.inside(pos.x):
		return
	var d := Vector2(float(ev.get("dx", 1)), float(ev.get("dy", 0))).normalized()
	var from := Vector3(pos.x, _gy(pos.x, pos.z) + 1.6, pos.z)
	var to := from + Vector3(d.x, 0, d.y) * (float(ev.get("value", 0)) / 100.0)
	if own:
		from = _camera.global_position + _camera.global_basis * Vector3(0.3, -0.25, -0.8)
	var length := from.distance_to(to)
	if length < 0.5:
		return
	if own:  # flat and straight, as far as the server says it got
		var code := int(Net.world.get("me", {}).get("weapon", 0))
		var shot := _thrown(code)
		var node := shot["node"] as MeshInstance3D
		node.position = from
		node.look_at_from_position(from, to, Vector3.UP)
		shot["pv"] = (to - from).normalized() * float(MAZE_THROW_SPEED[clampi(WeaponNames.base_of(code), 0, 2)])
		shot["g"] = 0.0
		shot["left"] = length
		_maze_shots += 1
		_proj[-_maze_shots] = shot
		return
	var mesh := BoxMesh.new()
	mesh.size = Vector3(0.14, 0.14, 0.9)
	var f := _fx_node(mesh, Color(1.0, 0.5, 0.2), length / 45.0)
	var n := f["node"] as MeshInstance3D
	n.position = from
	n.look_at_from_position(from, to, Vector3.UP)
	f["vel"] = (to - from).normalized() * 45.0
	f["flat"] = true


## Something hurt the Spartan: find who, point at them, and have them visibly strike.
func _hurt_by(me: Vector2) -> void:
	var best = null
	var best_d := 7.0  # a blow comes from close by
	for id in _entities:
		var e: Dictionary = _entities[id]
		var tag := str(e["tag"])
		if not (tag.begins_with("unit") or tag.begins_with("beast") or tag == "giant") or not (e["node"] as Node3D).visible:
			continue
		var at: Vector3 = e["target"]
		var dd := me.distance_to(Vector2(at.x, at.z))
		if dd < best_d:
			best_d = dd
			best = e
	var from = null
	if best != null:
		from = Vector2(best["target"].x, best["target"].z)
		if best.get("anim") != null:
			(best["anim"] as UnitAnim).trigger_attack()
	if from == null and _minotaur != null and _minotaur.visible and me.distance_to(Vector2(_minotaur.position.x, _minotaur.position.z)) < 9.0:
		from = Vector2(_minotaur.position.x, _minotaur.position.z)
	elif from != null and best == null and _minotaur.anim != null and _minotaur.anim._attack_t < 0.0:
		_minotaur.anim.trigger_attack()  # it gored him: it is seen to
	if from != null and _combat != null:
		_combat.hurt_from(from)


## The bridge names event types ("fire", "hit", ...); the fake world uses the numbers.
## A long body follows the ground under it: nose to tail and flank to flank (two-legged ones have no span and stay
## upright). Added to whatever lean the frame has already given it.
func _lie_on_slope(e: Dictionary, node: Node3D, dt: float) -> void:
	var span: Vector2 = e["span"]  # half its length, half its width
	var want := Vector2.ZERO
	if span != Vector2.ZERO:
		var at := node.position
		var ahead := Vector3(-sin(node.rotation.y), 0, -cos(node.rotation.y)) * span.x
		var right := Vector3(cos(node.rotation.y), 0, -sin(node.rotation.y)) * span.y
		want.x = atan2(_gy(at.x + ahead.x, at.z + ahead.z) - _gy(at.x - ahead.x, at.z - ahead.z), 2.0 * span.x)
		want.y = atan2(_gy(at.x + right.x, at.z + right.z) - _gy(at.x - right.x, at.z - right.z), 2.0 * span.y)
		want = want.clampf(-0.6, 0.6)
	var slope: Vector2 = (e.get("slope", want) as Vector2).lerp(want, 1.0 - exp(-dt * 10.0))
	e["slope"] = slope
	if not e.has("winding"):  # (a winding body's lean was set afresh just above)
		node.rotation.x = 0.0
		node.rotation.z = 0.0
	node.rotation.x += slope.x
	node.rotation.z += slope.y


## The Labyrinth's way up, on the ground, and what he has to get home from it.
func _update_way_home() -> void:
	var carried := 0
	for o in Net.world.get("objectives", []):
		if int(o[1]) != WayHome.KIND:
			continue
		if _way_home == null:
			_way_home = WayHome.make()
			add_child(_way_home)
		_way_home.position = Vector3(float(o[2]), _gy(float(o[2]), float(o[3])), float(o[3]))
		carried = int(o[5])
		WayHome.update(_way_home, carried)
	_prize_icon.show_state(carried)


func _gy(x: float, y: float) -> float:
	return _map_view.call("height_at", x, y) if _map_view != null else 0.0


# ---- thrown weapons -----------------------------------------------------------------

var _map_view: Node3D = null
var _proj: Dictionary = {}   # projectile id -> {"node", "vel", "g", "age"}
var _maze_shots := 0           # our throws in the Labyrinth, which have no projectile id: they count down from -1
const MAZE_THROW_SPEED := [62.0, 88.0, 40.0]  # javelin, bow, axe (weapons.cpp)


func _proj_launch(ev: Dictionary) -> void:
	var code := int(ev.get("b", 0))
	var value := int(ev.get("value", 0))
	var speed := float(value & 0xFFFF) / 10.0
	var pitch := deg_to_rad(float((value >> 16) - 900) / 10.0)
	var d := Vector2(float(ev.get("dx", 1)), float(ev.get("dy", 0)))
	var base := WeaponNames.base_of(code)
	if code == STONE_CODE or code == BOLT_CODE or code == SURE_BOLT_CODE or code == FIRE_CODE:
		_enemy_launch(ev, code, d, speed, pitch)
		return
	var f := _thrown(code)
	var n := f["node"] as MeshInstance3D
	n.position = Vector3(float(ev.get("x", 0)), _gy(float(ev.get("x", 0)), float(ev.get("y", 0))) + 1.5, float(ev.get("y", 0)))
	var thrower: Array = Net.local_hero()
	if thrower.size() > 3 and Vector2(float(thrower[1]), float(thrower[2])).distance_to(Vector2(n.position.x, n.position.z)) < 2.0:
		n.position.y = float(thrower[3]) + 1.5  # our own throw leaves from our height, jumping included
		if _watching and base <= 2:  # javelin, bow or throwing axe
			_watched_weapon = code
	f["pv"] = Vector3(d.x * cos(pitch) * speed, sin(pitch) * speed, d.y * cos(pitch) * speed)
	f["g"] = float(WeaponNames.GRAVITY[base])
	_proj[int(ev.get("a", 0))] = f


## The javelin, arrow or axe of weapon `code`, in its effect's colour, not yet placed or sent on its way.
func _thrown(code: int) -> Dictionary:
	var base := WeaponNames.base_of(code)
	var mesh := BoxMesh.new()
	mesh.size = Vector3(0.07, 0.07, 1.7) if base == 0 else (Vector3(0.04, 0.04, 0.9) if base == 1 else Vector3(0.5, 0.12, 0.5))
	if base == 2:  # an axe: the haft, with the blade below added to it
		mesh.size = Vector3(0.07, 0.8, 0.07)
	var f := _fx_node(mesh, Color(0.95, 0.85, 0.55) if base != 2 else Color(0.7, 0.7, 0.75), 6.0)
	var n := f["node"] as MeshInstance3D
	var mat := n.material_override as StandardMaterial3D
	mat.albedo_color = Color(0.95, 0.85, 0.55) if base != 2 else Color(0.55, 0.38, 0.2)
	f["grow"] = 0.0
	f["proj"] = true
	var e := WeaponNames.effect_of(code)
	if e == 3:
		mat.albedo_color = Color(1.0, 0.5, 0.15)
	elif e == 4:
		mat.albedo_color = Color(0.55, 0.85, 1.0)
	elif e == 6:
		mat.albedo_color = Color(0.75, 0.6, 1.0)
	elif e == 7:
		mat.albedo_color = Color(0.85, 0.15, 0.2)
	f["spin"] = e == 1 and base != 2
	if base == 2:
		var head := BoxMesh.new()
		head.size = Vector3(0.05, 0.3, 0.36)
		n.add_child(FpsModels.part(head, Color(0.8, 0.82, 0.86), Vector3(0, 0.3, -0.16), 0.0))
		if e in [3, 4, 6, 7]:
			(n.get_child(0) as MeshInstance3D).material_override = FpsModels.mat(WeaponView.GLOW[e], 0.55)
		mat.albedo_color = Color(0.55, 0.38, 0.2)
		f["tumble"] = 0.0
	return f


## A sling stone or a tower's bolt on its way: big and bright enough to see coming and step out of.
func _enemy_launch(ev: Dictionary, code: int, d: Vector2, speed: float, pitch: float) -> void:
	var mesh: Mesh
	if code == STONE_CODE or code == FIRE_CODE:
		var ball := SphereMesh.new()
		ball.radius = 0.16 if code == STONE_CODE else 0.34
		ball.height = ball.radius * 2.0
		ball.radial_segments = 8
		ball.rings = 4
		mesh = ball
	else:
		var rod := BoxMesh.new()
		rod.size = Vector3(0.1, 0.1, 1.3)
		mesh = rod
	var f := _fx_node(mesh, Color(1.0, 0.42, 0.2) if code == STONE_CODE else (Color(1.0, 0.55, 0.05) if code == FIRE_CODE else Color(1.0, 0.75, 0.3)), 6.0)
	f["fire"] = code == FIRE_CODE
	var n := f["node"] as MeshInstance3D
	var x := float(ev.get("x", 0))
	var y := float(ev.get("y", 0))
	n.position = Vector3(x, _gy(x, y) + (1.5 if code == STONE_CODE else (2.0 if code == FIRE_CODE else 6.0)), y)
	var me: Array = Net.local_hero()
	if me.size() > 3 and Vector2(float(me[1]), float(me[2])).distance_to(Vector2(x, y)) < 2.0:
		n.position.y = float(me[3]) + 1.1  # sent back off our shield, not thrown down from a tower
	f["grow"] = 0.0
	f["proj"] = true
	f["from"] = Vector2(x, y)
	f["pv"] = Vector3(d.x * cos(pitch) * speed, sin(pitch) * speed, d.y * cos(pitch) * speed)
	f["g"] = 9.0 if code == STONE_CODE else (2.0 if code == FIRE_CODE else (0.0 if code == SURE_BOLT_CODE else 5.0))  # weapons.h kStone, kFireShot, kBolt
	f["seek"] = code == SURE_BOLT_CODE
	f["spin"] = false
	_proj[int(ev.get("a", 0))] = f


func _proj_land(ev: Dictionary) -> void:
	var id := int(ev.get("a", 0))
	var what := int(ev.get("b", 0))
	if (what == 6 or what == 7) and _proj.has(id) and _combat != null:  # an enemy shot reached us: say where it came from
		var lh: Array = Net.local_hero()
		if lh.size() > 2 and Vector2(float(lh[1]), float(lh[2])).distance_to(Vector2(float(ev.get("x", 0)), float(ev.get("y", 0)))) < 4.0:
			if what == 6:
				Sfx.play("clank")
				_combat.blocked()
			else:
				_combat.hurt_from(_proj[id]["from"])
	if _proj.has(id):
		if bool(_proj[id].get("fire", false)) and what != 6 and what != 7:  # it bursts where it lands (on him, the hurt says it)
			_flash(Vector3(float(ev.get("x", 0)), maxf(float(ev.get("value", 0)) / 100.0, _gy(float(ev.get("x", 0)), float(ev.get("y", 0))) + 0.3), float(ev.get("y", 0))), 0.6, Color(1.0, 0.45, 0.05, 0.85), 0.35)
		_proj[id]["ttl"] = 0.0
		_proj.erase(id)
	var pos := Vector3(float(ev.get("x", 0)), float(ev.get("value", 0)) / 100.0, float(ev.get("y", 0)))
	if what == 8:
		_god_fx.thunder(Vector2(pos.x, pos.z))
	match what:
		6, 3:
			_flash(pos, 0.4, Color(0.8, 0.85, 1.0), 0.2)   # blocked by a shield: a pale spark
		1:
			_flash(pos, 0.25, Color(0.6, 0.55, 0.45), 0.25)  # stuck in a tree or rock
		0:
			_flash(Vector3(pos.x, 0.2, pos.z), 0.2, Color(0.5, 0.4, 0.3), 0.3)


func _swing(ev: Dictionary) -> void:
	var d := Vector2(float(ev.get("dx", 1)), float(ev.get("dy", 0))).normalized()
	var reach := absf(float(ev.get("value", 200))) / 100.0
	var all_round := float(ev.get("value", 200)) < 0.0  # a third sword cut, a slam, a spinning weapon
	var pos := Vector3(float(ev.get("x", 0)), 0.0, float(ev.get("y", 0)))
	var code := int(ev.get("b", 0))
	var base := WeaponNames.base_of(code)
	var lh: Array = Net.local_hero()
	if lh.size() > 0 and int(lh[0]) == int(ev.get("a", -1)):
		if _watching:
			_watched_weapon = code
		if _vm_other != null:
			_vm_swing = 1.0
			_vm_swing_side = -_vm_swing_side
		else:
			_vm_throw = 0.7  # the spear: a thrust
		_fov_kick = 6.0
		_recoil = 0.6
		pos.y = float(lh[3]) if lh.size() > 3 else 0.0
	else:
		pos.y = _gy(pos.x, pos.z)
	var col := Color(1.0, 0.95, 0.8, 0.55)
	match WeaponNames.effect_of(code):
		3: col = Color(1.0, 0.5, 0.2, 0.65)
		4: col = Color(0.6, 0.85, 1.0, 0.65)
		6: col = Color(0.75, 0.6, 1.0, 0.65)
		7: col = Color(0.85, 0.2, 0.25, 0.65)
	_sweep(pos, d, reach, TAU if all_round else deg_to_rad(float(WeaponNames.ARC_DEG[base])), base, col)


## The blow drawn over exactly the ground it covers: a sword's flat cut, a maul's crescent on the earth, a spear's
## streak out to its point; a ring when it sweeps all round.
func _sweep(pos: Vector3, d: Vector2, reach: float, arc: float, base: int, col: Color) -> void:
	var st := SurfaceTool.new()
	st.begin(Mesh.PRIMITIVE_TRIANGLES)
	var mid := atan2(d.y, d.x)
	if base == 5 and arc < TAU:  # a thrust: two crossed blades of light, thick at the hand and sharp at the point
		var side := Vector3(-d.y, 0, d.x)
		var ahead := Vector3(d.x, 0, d.y)
		for across: Vector3 in [side * 0.11, Vector3(0, 0.11, 0)]:
			for v: Vector3 in [ahead * 1.2 + across, ahead * reach, ahead * 1.2 - across]:
				st.add_vertex(v)
	else:
		var steps := maxi(8, int(arc * 8.0))
		for i in steps:
			var a0 := mid - arc * 0.5 + arc * i / steps
			var a1 := mid - arc * 0.5 + arc * (i + 1) / steps
			var out0 := Vector3(cos(a0), 0, sin(a0))
			var out1 := Vector3(cos(a1), 0, sin(a1))
			for v: Vector3 in [out0 * reach * 0.72, out0 * reach, out1 * reach, out0 * reach * 0.72, out1 * reach, out1 * reach * 0.72]:
				st.add_vertex(v)
	var f := _fx_node(st.commit(), col, 0.22)
	var n := f["node"] as MeshInstance3D
	(n.material_override as StandardMaterial3D).cull_mode = BaseMaterial3D.CULL_DISABLED
	n.position = pos + Vector3(0, 0.15 if base == 3 else 1.05, 0)


func _step_projectiles(dt: float) -> void:
	for id in _proj.keys():
		var f: Dictionary = _proj[id]
		var n := f["node"] as MeshInstance3D
		var v: Vector3 = f["pv"]
		v.y -= float(f["g"]) * dt
		if bool(f.get("seek", false)):  # it turns after us, as the server's does
			var me: Array = Net.local_hero()
			if me.size() > 3:
				v = (Vector3(float(me[1]), float(me[3]) + 1.1, float(me[2])) - n.position).normalized() * 36.0
		f["pv"] = v
		n.position += v * dt
		if bool(f.get("fire", false)):  # a tail of flame, so it reads as fire and shows which way it comes
			var ember := SphereMesh.new()
			ember.radius = 0.2
			ember.height = 0.4
			var puff := _fx_node(ember, Color(1.0, randf_range(0.25, 0.5), 0.02, 0.8), 0.28)
			(puff["node"] as Node3D).position = n.position + Vector3(randf_range(-0.12, 0.12), randf_range(-0.05, 0.15), randf_range(-0.12, 0.12))
		if v.length() > 0.1:
			if f.has("tumble"):  # end over end along its flight
				f["tumble"] = float(f["tumble"]) - 16.0 * dt
				n.look_at(n.position + v, Vector3.UP)
				n.rotate_object_local(Vector3.BACK, 0.6)  # canted, so the thrower sees the blade and not just its edge
				n.rotate_object_local(Vector3.RIGHT, f["tumble"])
			elif bool(f.get("spin", false)):
				n.rotation.z += 18.0 * dt
			else:
				n.look_at(n.position + v, Vector3.UP)
		f["ttl"] = 6.0
		if f.has("left"):
			f["left"] = float(f["left"]) - v.length() * dt
		if n.position.y < -0.5 or float(f.get("left", 1.0)) <= 0.0:
			f["ttl"] = 0.0
			_proj.erase(id)


func _event_type(v: Variant) -> int:
	if typeof(v) == TYPE_STRING:
		var names := ["fire", "hit", "kill", "standard_planted", "standard_lost", "hero_died", "hero_respawned", "unit_sown", "match_over"]
		return names.find(str(v))
	return int(v)


func _fx_node(mesh: Mesh, color: Color, life: float) -> Dictionary:
	var mi := MeshInstance3D.new()
	mi.mesh = mesh
	var m := StandardMaterial3D.new()
	m.shading_mode = BaseMaterial3D.SHADING_MODE_UNSHADED
	m.albedo_color = color
	m.transparency = BaseMaterial3D.TRANSPARENCY_ALPHA
	mi.material_override = m
	add_child(mi)
	var f := {"node": mi, "ttl": life, "life": life, "vel": Vector3.ZERO, "grow": 0.0}
	_fx.append(f)
	return f


func _flash(pos: Vector3, radius: float, color: Color, life: float) -> void:
	var s := SphereMesh.new()
	s.radius = radius
	s.height = radius * 2.0
	var f := _fx_node(s, color, life)
	(f["node"] as Node3D).position = pos
	f["grow"] = 3.0


func _burst(pos: Vector3) -> void:
	_flash(pos, 0.6, Color(1.0, 0.5, 0.15), 0.3)
	for i in 10:
		var s := SphereMesh.new()
		s.radius = 0.1
		s.height = 0.2
		var f := _fx_node(s, Color(0.9, 0.2, 0.1), 0.6)
		(f["node"] as Node3D).position = pos
		f["vel"] = Vector3(randf_range(-4, 4), randf_range(2, 7), randf_range(-4, 4))


func _ring(pos: Vector3) -> void:
	var c := CylinderMesh.new()
	c.top_radius = 1.2
	c.bottom_radius = 1.2
	c.height = 6.0
	var f := _fx_node(c, Color(1.0, 0.85, 0.4, 0.5), 0.8)
	(f["node"] as Node3D).position = Vector3(pos.x, 3.0, pos.z)


func _process(dt: float) -> void:
	_frames += 1
	_steer(dt)
	if _watching:
		_watch(dt)
	_step_projectiles(dt)
	# entity smoothing toward the latest snapshot
	var k := 1.0 - exp(-dt * 90.0)  # Net.render_world is already interpolated; this only absorbs frame noise
	for id in _entities:
		var e: Dictionary = _entities[id]
		var node := e["node"] as Node3D
		var from := node.position
		# (Writing a node's place, even the same one, has the engine redo everything under it: not for one standing still.)
		if not node.position.is_equal_approx(e["target"]):
			node.position = node.position.lerp(e["target"], k)
		if node.has_meta("legs"):  # a beast walks on its legs instead of gliding
			var went := Vector2(node.position.x - from.x, node.position.z - from.z).length()
			e["walked"] = float(e.get("walked", 0.0)) + went
			e["gait"] = move_toward(float(e.get("gait", 0.0)), 1.0 if went > 0.4 * dt else 0.0, dt * 5.0)
			LegRig.trot(node.get_meta("legs"), e["walked"], e["gait"])
		if absf(angle_difference(node.rotation.y, e["yaw"])) > 0.001:
			node.rotation.y = lerp_angle(node.rotation.y, e["yaw"], k)
		if e.has("flash_until") or e.has("burning"):
			_flash_body(e, Time.get_ticks_msec() < int(e.get("flash_until", 0)))
		if e.has("winding"):  # gathering itself: it draws up tall, leaning back and shaking, then springs
			var rear := 1.0 if e["winding"] else 0.0
			e["rear"] = move_toward(float(e.get("rear", 0.0)), rear, dt * (6.0 if e["winding"] else 12.0))
			var flinch := clampf(float(int(e.get("flash_until", 0)) - Time.get_ticks_msec()) / float(FLASH_MS), 0.0, 1.0)
			var lunge := 0.0  # the bite: head down and forward, then back
			if e.has("bite_t"):
				e["bite_t"] = float(e["bite_t"]) + dt
				lunge = sin(PI * clampf(float(e["bite_t"]) / 0.35, 0.0, 1.0))
			node.set_meta("lunge", lunge)  # the Hydra strikes with its necks (hydra_rig.gd)
			node.set_meta("rear", e["rear"])
			var lean := 0.4 * float(e["rear"]) + 0.3 * flinch - (0.0 if bool(e.get("rigged", false)) else 0.35 * lunge)  # (head-on a lean barely shows: height and shake do the telling)
			if not is_equal_approx(node.rotation.x, lean):
				node.rotation.x = lean
			if not e.has("tall"):
				e["tall"] = node.scale.y
			var tall := float(e["tall"]) * (1.0 + 0.22 * float(e["rear"]))
			if not is_equal_approx(node.scale.y, tall):
				node.scale.y = tall
			var shake := sin(Time.get_ticks_msec() * 0.045) * 0.09 * float(e["rear"])
			var list := shake + (0.3 if e.get("winded", false) else 0.0)  # winded: listing, spent
			if not is_equal_approx(node.rotation.z, list):
				node.rotation.z = list
		if e.has("span"):
			_lie_on_slope(e, node, dt)
		if e.has("roll_t"):
			e["roll_t"] = float(e["roll_t"]) + dt
			if float(e["roll_t"]) < JankyRoll.TIME:
				JankyRoll.pose(node, e["roll_from"], e["target"], e["roll_t"], e["roll_way"])
			else:
				e.erase("roll_t")
				node.position = e["target"]
		if e.has("anim") and e["anim"] != null:
			UnitMotion.drive(e, dt, int(e.get("order", 0)), int(e.get("hp_now", 1)), e.get("tending", false) or (e.get("busy", false) and str(e.get("tag", "")).begins_with("unit4 ") and UnitMotion.at_work(node, _work_sites)))
	for f in _fx:
		f["ttl"] -= dt
		var n := f["node"] as MeshInstance3D
		var a := clampf(f["ttl"] / f["life"], 0.0, 1.0)
		var mat := n.material_override as StandardMaterial3D
		mat.albedo_color.a = a * (0.6 if f["grow"] == 0.0 and f["vel"] == Vector3.ZERO and n.mesh is CylinderMesh else 1.0)
		if f["grow"] > 0.0:
			n.scale += Vector3.ONE * f["grow"] * dt
		if f["vel"] != Vector3.ZERO:
			if not f.get("flat", false):
				f["vel"].y -= 18.0 * dt
			n.position += f["vel"] * dt
	for i in range(_fx.size() - 1, -1, -1):
		if _fx[i]["ttl"] <= 0.0:
			(_fx[i]["node"] as Node3D).queue_free()
			_fx.remove_at(i)

	# camera
	if _have_view:
		_eased = _eased.lerp(_eye, 1.0 - exp(-dt * 40.0)) if _frames > 2 else _eye
		_camera.position = _eased
	_camera.rotation_order = EULER_ORDER_YXZ
	_camera.rotation = Vector3(_pitch, -_yaw - PI / 2.0, 0.0)
	if _drunk:
		_camera.rotation.z += 0.13 * sin(Time.get_ticks_msec() / 800.0)
	_body_feel(dt)
	_slump = move_toward(_slump, 1.0, dt * 2.2) if _vm_dead else 0.0  # he goes down, and is up again at once on return
	_crosshair.visible = not _vm_dead and not _watching
	if _slump > 0.0:  # sink toward the ground, never into it
		var floor_y := _gy(_camera.position.x, _camera.position.z) + 0.45
		_camera.position.y = lerpf(_camera.position.y, minf(floor_y, _camera.position.y), _slump * _slump)
		_camera.rotation.z += 0.3 * _slump * _slump
	if _args.has("cam"):
		var c: PackedStringArray = str(_args["cam"]).split(",")
		_camera.position = Vector3(float(c[0]), float(c[1]), float(c[2]))
	_fov_kick = move_toward(_fov_kick, 0.0, dt * 40.0)
	_camera.fov = 78.0 + _fov_kick
	_recoil = move_toward(_recoil, 0.0, dt * 7.0)
	_tend_fires(dt)
	_animate_viewmodel(dt)
	_scoop_hands(dt)
	_hitmarker = maxf(0.0, _hitmarker - dt)
	if _hurt_flash:
		_hurt_flash.color.a = move_toward(_hurt_flash.color.a, 0.0, dt * 1.5)
		_hit_marker.visible = _hitmarker > 0.0

	if _args.has("shot") and _frames == int(_args.get("frames", 150)):
		_save_shot(str(_args["shot"]))


func _save_shot(path: String) -> void:
	var img := get_viewport().get_texture().get_image()
	img.save_png(path)
	print("saved ", path, " ", img.get_size(), " cam ", _camera.global_position, " rot ", _camera.rotation, " eye ", _eye, " have ", _have_view, " map ", get_node_or_null("Map"))
	get_tree().quit()


## What the Spartan is told while the Thebes hold a doctrine (0 = none).
static func doctrine_warning(id: int) -> String:
	const WHAT := ["", "Thebes hold a Phalanx: your blows do 35% less to them.", "Thebes muster Sappers: your Standards fall more than twice as fast.",
		"Thebes loose the Hounds: they move 30% faster.", "Thebes offer the First Fruits: the Gods' curse is off them.", "Thebes use Smugglers: Corinth cannot squeeze them."]
	if id < 1 or id >= WHAT.size():
		return ""
	return WHAT[id]
