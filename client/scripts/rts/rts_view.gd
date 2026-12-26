extends Node3D
# The Theban (RTS) view of the shared world.
#
# Reads the world the server sends through the `Net` autoload, draws it from a
# top-down camera, and turns clicks into commands. The server decides what this
# player may see: anything it does not send is simply not drawn, and a dark
# overlay marks ground outside our units' sight.
#
# World units are metres. Sim (x, y) is Godot (x, 0, y).

const Sites := preload("res://scripts/sites.gd")
const Relic := preload("res://scripts/relic.gd")
const Scenery := preload("res://scripts/scenery.gd")
const Shade := preload("res://scripts/shade.gd")
const SiteProps := preload("res://scripts/site_props.gd")
const Deer := preload("res://scripts/deer.gd")
const HudScript := preload("res://scripts/rts/rts_hud.gd")
const Construction := preload("res://scripts/construction.gd")
const GodFx := preload("res://scripts/god_fx.gd")
var _god_fx: GodFx
const Circe := preload("res://scripts/circe.gd")
const JankyRoll := preload("res://scripts/janky_roll.gd")
const Gorgon := preload("res://scripts/gorgon.gd")
const OrderFlash := preload("res://scripts/rts/order_flash.gd")

const VISION_M := 45.0
## What a god's cast says to whoever is watching, by power id (game/src/gods.cpp). Both whispers read alike:
## which one it was is the Gods' secret.
const GOD_ACTS := {
	1: "Hephaestus lames everyone", 2: "Demeter blights the harvest: everyone earns less",
	3: "Hermes' market fever: shop prices are up", 4: "Poseidon shakes the earth", 5: "Artemis calls a beast",
	6: "Hypnos stills all work", 7: "Pan rouses the beasts", 8: "Poseidon wakes the Minotaur",
	10: "The Plynteria: the shrines are closed", 11: "Zeus takes aim: a bolt is falling",
	15: "Gaia looses Typhon", 16: "Gaia looses Typhon to hunt",
	19: "Gaia heaves the earth: a crag is rising", 20: "Achelous looses a river", 21: "Poseidon splits the mountain", 22: "Hecate turns the Labyrinth", 23: "Hades is opening the ground: clear the circle",
	17: "A whisper sounds in the Labyrinth", 18: "A whisper sounds in the Labyrinth",
}
const MAX_HP := {"farm": 500, "field": 500, "sawmill": 500, "standard": 500, "tower": 600, "hero": 100}
const KIND_RADIUS := {9: 0.5, 1: 0.4, 2: 0.55, 3: 0.8, 4: 0.4, 5: 0.4, 6: 0.5, 7: 0.45, 8: 0.5, 11: 0.4, 12: 0.45}
const OWN_COLOR := Color(0.62, 0.35, 0.85)
const ENEMY_COLOR := Color(0.85, 0.15, 0.12)
const StatusIcons := preload("res://scripts/status_icons.gd")
const ContextMenuScript := preload("res://scripts/rts/context_menu.gd")
const BUILD_RANGE_M := 30.0   # a new field must be this close to one of our fields or units
const MAX_FIELDS := 4
const MAX_AGORAS := 3   # AthensConfig::max_agoras (game/include/gorgo/game/athens.h)
const BUILD_CLEAR_M := 5.0  # no building goes up closer than this to another's middle
## Tiered economy: [bronze, wood] per building kind (2 tooth field, 4 sawmill, 5 barracks, 6 pit). Mirrors EconomyConfig in game/include/gorgo/game/sim.h.
const BUILD_COSTS := {2: [90, 30], 3: [120, 60, 1], 4: [80, 0], 5: [70, 60], 6: [90, 80], 7: [100, 0], 8: [160, 0], 9: [60, 30], 10: [90, 0], 11: [90, 70], 12: [80, 60], 13: [80, 60, 1]}
# The scarce economy, the server's default (game/src/economy.cpp): [silver, wood].
const SCARCE_BUILD := {2: [6, 3], 3: [8, 8, 1], 4: [4, 0], 5: [5, 4], 6: [9, 6], 7: [5, 0], 8: [10, 0], 9: [4, 3], 10: [6, 0], 11: [5, 4], 12: [5, 3], 13: [4, 4, 1]}
const SCARCE_UNIT := {1: [2, 0], 2: [1, 2], 3: [4, 3, 1], 4: [2, 0], 5: [3, 1], 6: [4, 2], 7: [2, 1], 9: [3, 0], 10: [2, 4, 1], 12: [5, 0]}
const RICH_UNIT := {1: [15, 0], 2: [30, 10], 3: [60, 20], 4: [12, 0], 5: [40, 13], 6: [70, 23], 7: [25, 0], 9: [70, 0], 10: [80, 26], 12: [80, 0]}
const BUILD_NAMES := {2: "tooth field", 3: "tower", 4: "sawmill", 5: "barracks", 6: "pit", 7: "farm", 8: "workshop", 9: "tannery", 10: "craftsman", 11: "cracked forge", 12: "library", 13: "house"}
const ATHENS_NAMES := {2: "agora", 7: "farm", 8: "workshop", 9: "tannery", 10: "craftsman", 12: "library", 13: "house"}
const Heading := preload("res://scripts/heading.gd")
const Typhon := preload("res://scripts/typhon.gd")
const Crowd := preload("res://scripts/crowd.gd")
const HydraHeads := preload("res://scripts/hydra_heads.gd")
var athens := false  # we are the Athens seat: same view, its own buildings and troops
const BUILD_TINT := {7: Color(0.55, 0.75, 0.3), 8: Color(0.8, 0.55, 0.25), 4: Color(0.62, 0.42, 0.22), 5: Color(0.85, 0.3, 0.25), 6: Color(0.35, 0.3, 0.4), 9: Color(0.6, 0.45, 0.3), 10: Color(0.55, 0.62, 0.72), 11: Color(0.8, 0.4, 0.2)}
const MAKES := {2: [1, 4, 7], 5: [2, 5], 6: [3, 6, 10], 8: [9, 3]}  # which troops each building raises (tiered economy)
var build_kind := 2
var tiered := false  # sticky: the Thebes start with wood only when the server runs the tiered economy

var net
var my_player := -1
var map_name := ""
var map_size := Vector2(256, 256)
var map_data := {}
var terrain_tex: ImageTexture
var map_view: Node3D

var cam: Camera3D
var focus := Vector3(128, 0, 128)
var zoom := 70.0
const PITCH := deg_to_rad(-58.0)

const FireFx := preload("res://scripts/fire_fx.gd")
var _tenders: Array[Dictionary] = []  # those turned to a fire last frame
var _fire_fx := FireFx.new()
var _work_sites: Array = []  # mines, sawmills and farms that stand: idle Workers beside them swing their tools
var ents := {}          # id -> {node, kind, group, owner, target, heading, hp, own, px, pz}
var selected := {}      # unit id -> true
var selected_field := 0
const FIRE_CODE := 64  # weapons.h kFireCode
const BOLT_CODE := 56  # weapons.h kBoltCode: a village tower's bolt
const SURE_BOLT_CODE := 57  # weapons.h kSureBoltCode
var _fireballs := {}  # projectile id -> the ball in the air
var rallies := {}  # building id -> where we told its new units to gather
var _rally_flag: Node3D
var _tripods: Array[Node3D] = []  # offerings burning at the cities' homes
var inspected := {}  # the thing clicked for its trade choices: {what, id or at, units} (context_menu.gd)
var raid_at := Vector2.ZERO   # where our people were last hit off screen (Space looks there)
var raid_ms := -100000
var _told_escort := false  # said once, the first time a Trader is hit
const RAID_QUIET_MS := 8000   # one warning per fight, not one per blow
var attack_armed := false
var defend_armed := false  # D was pressed: the next click is the spot to guard
var _double_click := false  # the press that began this click was the second of a pair
var drag_active := false
var drag_from := Vector2.ZERO
var drag_to := Vector2.ZERO
var hud
var lost_map: MazeMapHud  # our units cast into the Labyrinth are steered from here
var relations: RelationsMenu
var help_overlay: HelpOverlay
var intro_banner: IntroBanner
var fog_mat: ShaderMaterial
var asset_files := {}   # entity name -> absolute file path
var model_cache := {}   # entity name -> Node3D (template) or null
var _setup_done := false
var _world := {}
var _focused_once := false
var driver
var build_mode := false
var build_valid := false
var _build_ghost: Node3D
var _build_pos := Vector2.ZERO
var _mouse := Vector2.ZERO    # last pointer position seen in input events (also works for synthetic input)
var side_panel   # set for the Merchants and spectators, who have no town
var _build_pending := false   # the last command sent was a Build (to explain a refusal)

func _ready() -> void:
	var god_fx := GodFx.new()  # omens and strikes
	_god_fx = god_fx
	god_fx.setup(_gy, false)
	add_child(god_fx)
	setup()

# Called by the menu after instancing, or by _ready when run on its own.
func setup(p_map_name: String = "") -> void:
	if _setup_done:
		if p_map_name != "" and p_map_name != map_name:
			_load_map(p_map_name)
		return
	_setup_done = true
	net = get_node_or_null("/root/Net")
	_load_manifest()

	var env := WorldEnvironment.new()
	var e := Environment.new()
	e.background_mode = Environment.BG_COLOR
	e.background_color = Color(0.05, 0.05, 0.08)
	e.ambient_light_color = Color(0.75, 0.78, 0.9)
	e.ambient_light_source = Environment.AMBIENT_SOURCE_COLOR
	e.ambient_light_energy = SceneLight.MAP_AMBIENT
	env.environment = e
	add_child(env)
	var sun := DirectionalLight3D.new()
	sun.rotation_degrees = Vector3(-55, -35, 0)
	sun.light_energy = SceneLight.MAP_SUN
	sun.shadow_enabled = true
	sun.directional_shadow_max_distance = 150.0
	add_child(sun)

	add_child(_crowd)
	cam = Camera3D.new()
	cam.fov = 45
	cam.far = 1800
	cam.current = true
	add_child(cam)

	var seat_faction := int(net.me_faction) if net else Net.FACTION_THEBES
	athens = seat_faction == Net.FACTION_ATHENS
	if athens:
		tiered = true
	if seat_faction == Net.FACTION_SPECTATOR:  # (before the HUD, which sizes itself for the seat)
		side_panel = load("res://scripts/rts/spectator_panel.gd").new()  # no fog, no orders: a free camera over an all-bot match
	elif seat_faction == Net.FACTION_MERCHANTS:
		side_panel = load("res://scripts/rts/merchants_panel.gd").new()  # whole map, no Theban orders
	if side_panel != null:
		side_panel.view = self
		add_child(side_panel)
		for b in side_panel.find_children("*", "Button", true, false):
			(b as Button).focus_mode = Control.FOCUS_NONE  # a clicked button must not answer Space or Enter later, panel open or not
	if seat_faction != Net.FACTION_SPECTATOR:
		lost_map = MazeMapHud.new()
		add_child(lost_map)
		lost_map.takes_orders = true
		lost_map.ordered.connect(order_below)
	hud = HudScript.new()
	hud.view = self
	add_child(hud)

	help_overlay = HelpOverlay.make(seat_faction if (side_panel != null or athens) else Net.FACTION_THEBES)
	add_child(help_overlay)
	add_child(DealPopup.new())  # pacts: Enter takes one, \ passes
	if seat_faction != Net.FACTION_SPECTATOR:
		relations = RelationsMenu.make(seat_faction, match_state, func(cmd: Dictionary): net.send_command(cmd))
		add_child(relations)
	if side_panel != null:
		hud.bottom_panel.visible = false
	var _oa: Dictionary = Net.get_meta("args") if Net.has_meta("args") else {}
	if not _oa.has("nointro") and seat_faction != Net.FACTION_SPECTATOR:
		if seat_faction == Net.FACTION_MERCHANTS:
			intro_banner = IntroBanner.make("You run the Exchange. Every 6 Silver earned is a Kleos.", [
				"Shift+S keeps your ships sailing: they are your main earner.",
				"C raises a chariot. Click it, then right click a Farm or a trade post.",
			])
		elif athens:
			intro_banner = IntroBanner.make("You run Athens. Grain and Arms sold earn Kleos.", [
				"Right click your Farm with Workers to grow Grain.",
				"Press 2 for a Trader and right click your Farm with it: it sells the Grain.",
				"At the Workshop, 4 raises a Pikeman (1 Arm) to guard the town.",
			], 30.0)
		else:
			intro_banner = IntroBanner.make("You command Thebes.", [
				"Drag to select, right click to move. Right click Workers onto a silver mine.",
				"Click a Worker to build a Sawmill, then put Workers on it for wood.",
				"Kleos: light a watch-fire with 4 fighters, sign pacts with Athens (O), kill the hero.",
			], 30.0)
		intro_banner.top_y = 190.0
		intro_banner.goal_for = seat_faction
		if side_panel != null or seat_faction == Net.FACTION_MERCHANTS:
			intro_banner.left_width = 690.0  # the powers and the shop counter stay readable
		else:
			intro_banner.top_y = 50.0  # a town's first order is given in the field below it
		add_child(intro_banner)
	if _oa.has("help"):
		get_tree().create_timer(1.0).timeout.connect(help_overlay.open)

	_load_map(p_map_name if p_map_name != "" else "proto0")
	_build_fog()
	if net and net.has_meta("args") and (net.get_meta("args").has("script-rts") or net.get_meta("args").has("script-live") or net.get_meta("args").has("script-pop") or net.get_meta("args").has("script-newbie")):
		driver = load("res://scripts/rts/rts_driver.gd").new()
		driver.view = self
		add_child(driver)

	if net:
		net.world_updated.connect(func(): _on_world(net.render_world if "render_world" in net else net.world))
		net.event_received.connect(_on_event)
		net.welcome_received.connect(_on_welcome)
		net.new_match.connect(_on_new_match)
		if net.has_signal("command_result"):
			net.command_result.connect(_on_command_result)
		if net.has_signal("status_changed"):
			net.status_changed.connect(_on_status)
		if "me_player" in net:
			my_player = int(net.me_player)
		if "map_name" in net and str(net.map_name) != map_name:
			_load_map(str(net.map_name))
		if "world" in net and net.world is Dictionary and not net.world.is_empty():
			_on_world(net.world)
	else:
		hud.toast("No Net autoload: nothing to show")

# ---- map -------------------------------------------------------------------------------

func repo_root() -> String:
	return ProjectSettings.globalize_path("res://").path_join("..").simplify_path()

func _load_map(name: String) -> void:
	map_name = name
	var path := repo_root().path_join("maps").path_join(name + ".json")
	if not FileAccess.file_exists(path):
		hud.toast("Map not found: " + name)
		_fallback_ground()
		return
	var parsed = JSON.parse_string(FileAccess.get_file_as_string(path))
	if not (parsed is Dictionary):
		hud.toast("Bad map file")
		_fallback_ground()
		return
	map_data = parsed
	var ts := float(map_data.get("tile_size_m", 4.0))
	map_size = Vector2(float(map_data.get("width", 64)) * ts, float(map_data.get("height", 64)) * ts)
	focus = Vector3(map_size.x * 0.5, 0, map_size.y * 0.5)
	terrain_tex = _terrain_texture()
	hud.minimap.map_size = map_size
	hud.minimap.terrain_tex = terrain_tex
	hud.minimap.view = self
	hud.minimap.reset_fog()
	if map_view:
		map_view.queue_free()
		map_view = null
	# Prefer the shared terrain renderer when it exists.
	if ResourceLoader.exists("res://scripts/map_view.gd"):
		var script = load("res://scripts/map_view.gd")
		map_view = script.new()
		map_view.vegetation_scale = 0.55  # seen from above, full-size canopies would hide the units
		map_view.low_relief = true        # and nor should a mountain
		add_child(map_view)
		map_view.load_map(path)
		map_view.reshaped.connect(func() -> void:  # the Gods changed the ground: the minimap too
			map_data["terrain"] = Array(map_view.terrain)
			terrain_tex = _terrain_texture()
			hud.minimap.terrain_tex = terrain_tex)
	else:
		_fallback_ground()
	_build_fog()

func _terrain_colour(ch: String) -> Color:
	var info = map_data.get("legend", {}).get(ch, {})
	var name := str(info.get("name", "")).to_lower()
	if name.contains("water") or name.contains("river") or name.contains("sea"):
		return Color(0.18, 0.35, 0.65)
	if name.contains("mount") or name.contains("rock") or name.contains("cliff"):
		return Color(0.45, 0.43, 0.42)
	if name.contains("forest") or name.contains("wood"):
		return Color(0.15, 0.38, 0.18)
	if name.contains("sand") or name.contains("road") or name.contains("dirt"):
		return Color(0.7, 0.62, 0.42)
	if not bool(info.get("walkable", true)):
		return Color(0.35, 0.33, 0.33)
	return Color(0.38, 0.55, 0.28)

func _terrain_texture() -> ImageTexture:
	var rows: Array = map_data.get("terrain", [])
	var w := int(map_data.get("width", 0))
	var h := rows.size()
	if w <= 0 or h <= 0:
		return null
	var img := Image.create(w, h, false, Image.FORMAT_RGB8)
	for y in h:
		var row: String = rows[y]
		for x in min(w, row.length()):
			img.set_pixel(x, y, _terrain_colour(row[x]))
	return ImageTexture.create_from_image(img)

var _ground: MeshInstance3D

func _fallback_ground() -> void:
	if _ground:
		_ground.queue_free()
	_ground = MeshInstance3D.new()
	var plane := PlaneMesh.new()
	plane.size = map_size
	_ground.mesh = plane
	var m := StandardMaterial3D.new()
	m.albedo_color = Color(0.38, 0.55, 0.28)
	if terrain_tex:
		m.albedo_texture = terrain_tex
		m.texture_filter = BaseMaterial3D.TEXTURE_FILTER_NEAREST
	_ground.material_override = m
	_ground.position = Vector3(map_size.x * 0.5, -0.02, map_size.y * 0.5)
	add_child(_ground)

# ---- fog of war ------------------------------------------------------------------------

const FOG_SHADER := """
shader_type spatial;
render_mode unshaded, blend_mix, depth_draw_never, depth_test_disabled, cull_disabled, shadows_disabled;  // over everything: mountains rise above the sheet
uniform vec4 circles[96];
uniform int count = 0;
varying vec3 wp;
void vertex() { wp = (MODEL_MATRIX * vec4(VERTEX, 1.0)).xyz; }
void fragment() {
	float vis = 0.0;
	for (int i = 0; i < 96; i++) {
		if (i >= count) break;
		float d = distance(wp.xz, circles[i].xy);
		vis = max(vis, 1.0 - smoothstep(circles[i].z - 8.0, circles[i].z, d));
	}
	ALBEDO = vec3(0.01, 0.02, 0.08);
	ALPHA = 0.72 * (1.0 - vis);
}
"""

var _fog_mesh: MeshInstance3D

func _build_fog() -> void:
	if _fog_mesh:
		_fog_mesh.queue_free()
	_fog_mesh = MeshInstance3D.new()
	var plane := PlaneMesh.new()
	plane.size = map_size
	_fog_mesh.mesh = plane
	var sh := Shader.new()
	sh.code = FOG_SHADER
	fog_mat = ShaderMaterial.new()
	fog_mat.shader = sh
	fog_mat.render_priority = 10
	_fog_mesh.material_override = fog_mat
	_fog_mesh.position = Vector3(map_size.x * 0.5, 0.9, map_size.y * 0.5)
	_fog_mesh.cast_shadow = GeometryInstance3D.SHADOW_CASTING_SETTING_OFF
	add_child(_fog_mesh)

## Vision circles (x, y, radius in metres; sim coordinates) of everything of ours that sees.
## The main-view fog shader and the minimap fog both use these, so they always agree.
func vision_circles() -> PackedVector4Array:
	var circles := PackedVector4Array()
	for o in _world.get("objectives", []):  # a tower of ours being watched from (game/src/scenery.cpp)
		if int(o[1]) == Scenery.KIND and int(o[4]) == Net.me_player + 1:
			circles.append(Vector4(float(o[2]), float(o[3]), Scenery.VIEW_M, 0))
	for id in ents:
		var en = ents[id]
		if not en.own or not (en.group == "unit" or en.group == "field"):
			continue
		circles.append(Vector4(en.target.x, en.target.z, VISION_M, 0))
	return circles

## Well inside what our own units see.
func _in_sight(at: Vector3) -> bool:
	for c in vision_circles():
		if Vector2(at.x - c.x, at.z - c.y).length() < c.z - 3.0:
			return true
	return false

func _update_fog() -> void:
	_fog_mesh.visible = side_panel == null  # the Merchants and spectators see the whole map
	if side_panel != null:
		return
	var circles := vision_circles()
	if circles.size() > 96:
		circles.resize(96)
	if circles.is_empty():
		circles.append(Vector4(-1000, -1000, 1, 0))
	fog_mat.set_shader_parameter("circles", circles)
	fog_mat.set_shader_parameter("count", circles.size())

# ---- assets ----------------------------------------------------------------------------

func _load_manifest() -> void:
	var path := repo_root().path_join("assets").path_join("manifest.json")
	if not FileAccess.file_exists(path):
		return
	var parsed = JSON.parse_string(FileAccess.get_file_as_string(path))
	if parsed is Array:
		for entry in parsed:
			if entry is Dictionary and entry.has("entity") and entry.has("file"):
				asset_files[str(entry.entity)] = repo_root().path_join("assets").path_join(str(entry.file)) if not str(entry.file).begins_with("assets/") else repo_root().path_join(str(entry.file))

func _template(entity: String) -> Node3D:
	if model_cache.has(entity):
		return model_cache[entity]
	var node: Node3D = null
	var file: String = asset_files.get(entity, repo_root().path_join("assets/models/%s.glb" % entity))
	if FileAccess.file_exists(file):
		var doc := GLTFDocument.new()
		var state := GLTFState.new()
		if doc.append_from_file(file, state) == OK:
			node = doc.generate_scene(state)
	model_cache[entity] = node
	return node

func _make_model(entity: String, color: Color) -> Node3D:
	var m := Models.instance(entity)
	if m == null:
		m = Models.built(entity)
	if m:
		return m
	return _primitive(entity, color)

func _mat(color: Color, emission := 0.0) -> StandardMaterial3D:
	var m := StandardMaterial3D.new()
	m.albedo_color = color
	m.roughness = 0.8
	if emission > 0:
		m.emission_enabled = true
		m.emission = color
		m.emission_energy_multiplier = emission
	return m

func _part(mesh: Mesh, color: Color, pos: Vector3, rot := Vector3.ZERO) -> MeshInstance3D:
	var mi := MeshInstance3D.new()
	mi.mesh = mesh
	mi.material_override = _mat(color)
	mi.position = pos
	mi.rotation_degrees = rot
	return mi

# Stand-ins used until a real model for the entity exists. Models face -Z.
func _primitive(entity: String, color: Color) -> Node3D:
	var root := Node3D.new()
	match entity:
		"athens_farm":  # furrows of ripe grain
			var soil := BoxMesh.new(); soil.size = Vector3(5.2, 0.2, 5.2)
			root.add_child(_part(soil, Color(0.45, 0.3, 0.16), Vector3(0, 0.1, 0)))
			var sheaf := BoxMesh.new(); sheaf.size = Vector3(4.6, 0.7, 0.45)
			for i in 5:
				root.add_child(_part(sheaf, Color(0.93, 0.78, 0.25), Vector3(0, 0.55, -2.0 + float(i))))
		"athens_workshop":  # a whitewashed forge with a blue roof and a chimney
			var walls := BoxMesh.new(); walls.size = Vector3(4.2, 2.2, 3.4)
			root.add_child(_part(walls, Color(0.92, 0.88, 0.8), Vector3(0, 1.1, 0)))
			var roof := PrismMesh.new(); roof.size = Vector3(4.8, 1.4, 3.9)
			root.add_child(_part(roof, Color(0.25, 0.45, 0.75), Vector3(0, 2.9, 0)))
			var chimney := BoxMesh.new(); chimney.size = Vector3(0.6, 1.8, 0.6)
			root.add_child(_part(chimney, Color(0.35, 0.28, 0.25), Vector3(1.3, 3.3, 0.6)))
		"tannery":  # a shed with hides stretched on frames
			var shed := BoxMesh.new(); shed.size = Vector3(3.6, 1.6, 2.6)
			root.add_child(_part(shed, Color(0.45, 0.32, 0.2), Vector3(0, 0.8, 0.8)))
			var roof := PrismMesh.new(); roof.size = Vector3(4.0, 1.0, 3.0)
			root.add_child(_part(roof, Color(0.3, 0.2, 0.14), Vector3(0, 2.1, 0.8)))
			var hide := BoxMesh.new(); hide.size = Vector3(1.0, 1.4, 0.08)
			for i in 3:
				root.add_child(_part(hide, Color(0.8, 0.66, 0.45), Vector3(-1.4 + 1.4 * float(i), 1.1, -1.6), Vector3(-12, 0, 0)))
		"theban_runner":
			var c := CapsuleMesh.new(); c.radius = 0.28; c.height = 1.5
			root.add_child(_part(c, color, Vector3(0, 0.8, 0)))
			var spear := CylinderMesh.new(); spear.top_radius = 0.02; spear.bottom_radius = 0.03; spear.height = 2.0
			root.add_child(_part(spear, Color(0.7, 0.6, 0.4), Vector3(0.3, 1.0, -0.2), Vector3(70, 0, 0)))
		"theban_shieldwall":
			var c := CapsuleMesh.new(); c.radius = 0.4; c.height = 1.7
			root.add_child(_part(c, color, Vector3(0, 0.9, 0)))
			var s := BoxMesh.new(); s.size = Vector3(1.3, 1.6, 0.14)
			root.add_child(_part(s, Color(0.75, 0.55, 0.2), Vector3(0, 0.9, -0.5)))
		"theban_brute":
			var c := CapsuleMesh.new(); c.radius = 0.7; c.height = 2.6
			root.add_child(_part(c, color, Vector3(0, 1.3, 0)))
			var club := CylinderMesh.new(); club.top_radius = 0.22; club.bottom_radius = 0.08; club.height = 1.8
			root.add_child(_part(club, Color(0.4, 0.28, 0.18), Vector3(0.8, 1.6, -0.3), Vector3(30, 0, -25)))
		"spartan_hero":
			var c := CapsuleMesh.new(); c.radius = 0.45; c.height = 1.9
			root.add_child(_part(c, ENEMY_COLOR, Vector3(0, 1.0, 0)))
			var cape := CylinderMesh.new(); cape.top_radius = 0.3; cape.bottom_radius = 0.7; cape.height = 1.4
			root.add_child(_part(cape, Color(0.55, 0.05, 0.05), Vector3(0, 0.9, 0.35), Vector3(-10, 0, 0)))
		"lambda_standard":
			var pole := CylinderMesh.new(); pole.top_radius = 0.07; pole.bottom_radius = 0.1; pole.height = 4.5
			root.add_child(_part(pole, Color(0.5, 0.4, 0.3), Vector3(0, 2.25, 0)))
			var flag := BoxMesh.new(); flag.size = Vector3(1.6, 1.1, 0.05)
			root.add_child(_part(flag, ENEMY_COLOR, Vector3(0.85, 3.8, 0)))
		"tooth_field":
			var disc := CylinderMesh.new(); disc.top_radius = 2.6; disc.bottom_radius = 2.8; disc.height = 0.2
			root.add_child(_part(disc, Color(0.28, 0.2, 0.15), Vector3(0, 0.1, 0)))
			for i in 9:
				var a := TAU * i / 9.0
				var cone := CylinderMesh.new(); cone.top_radius = 0.0; cone.bottom_radius = 0.28; cone.height = 1.1 + 0.3 * (i % 3)
				root.add_child(_part(cone, Color(0.9, 0.88, 0.78), Vector3(cos(a) * 1.7, 0.7, sin(a) * 1.7)))
		"theban_tower":
			var shaft := CylinderMesh.new(); shaft.top_radius = 1.0; shaft.bottom_radius = 1.5; shaft.height = 6.0
			root.add_child(_part(shaft, Color(0.45, 0.4, 0.35), Vector3(0, 3.0, 0)))
			var top := CylinderMesh.new(); top.top_radius = 1.7; top.bottom_radius = 1.3; top.height = 1.0
			root.add_child(_part(top, color, Vector3(0, 6.5, 0)))
		"bronze_mine":
			for i in 5:
				var rock := BoxMesh.new(); rock.size = Vector3(1.2, 1.0 + 0.3 * (i % 3), 1.1)
				root.add_child(_part(rock, Color(0.8, 0.55, 0.2), Vector3(cos(i * 1.3) * 0.9, 0.5, sin(i * 1.3) * 0.9), Vector3(0, i * 37, 0)))
		_:
			var b := BoxMesh.new()
			root.add_child(_part(b, color, Vector3(0, 0.5, 0)))
	return root

# ---- world sync ------------------------------------------------------------------------

func me() -> Dictionary:
	var m = _world.get("me", {})
	return m if m is Dictionary else {}

func match_state() -> Dictionary:
	var m = _world.get("match", {})
	return m if m is Dictionary else {}

func _on_welcome(w) -> void:
	if not (w is Dictionary):
		return
	my_player = int(w.get("player", my_player))
	var m := str(w.get("map", ""))
	if m != "" and m != map_name:
		_load_map(m)

## A rematch: entity ids start again, so nothing from the last match may be reused, and nothing in it "dies".
func _on_new_match() -> void:
	for id in ents:
		ents[id].node.queue_free()
	ents.clear()
	selected.clear()
	selected_field = 0
	rallies.clear()
	for f in _fireballs.values():
		f.node.queue_free()
	_fireballs.clear()
	inspected = {}
	delphi_rests_until = 0
	for stand in _tripods:
		stand.queue_free()
	_tripods.clear()
	for k in _trade_marks:
		(_trade_marks[k] as Node3D).queue_free()
	_trade_marks.clear()
	cancel_build()
	attack_armed = false
	defend_armed = false
	drag_active = false
	raid_ms = -100000
	_clear_sighting()
	_focused_once = false  # look at our own base again
	if hud != null:
		hud.minimap.reset_fog()
	if side_panel != null:
		side_panel.forget_match()

func _on_command_result(r) -> void:
	var res := str(r.get("result", "ok")) if r is Dictionary else "ok"
	var seat := int(net.me_faction)
	match res:
		"cannot_afford" when Time.get_ticks_msec() - _offered_at < 1000: hud.toast("An offering costs %s%s" % [offering_price(), ", stacked at your Workshops" if athens else ""])
		"on_cooldown" when Time.get_ticks_msec() - _offered_at < 1000: hud.toast("Delphi is not ready for another offering yet")
		"cannot_afford" when seat == Net.FACTION_MERCHANTS and side_panel.sale_refused() != "": hud.toast(side_panel.sale_refused())
		"cannot_afford": hud.toast("Not enough Silver" if seat == Net.FACTION_MERCHANTS else "Not enough resources")
		"queue_full" when seat == Net.FACTION_MERCHANTS and side_panel.sale_full() != "": hud.toast(side_panel.sale_full())
		"queue_full" when Time.get_ticks_msec() - _job_sent_at < 2000 and ents.has(_job_sent): hud.toast(full_text(_job_sent))
		"not_allowed", "invalid" when Time.get_ticks_msec() - _signed_at < 1000 and pact_why() != "": hud.toast(pact_why())
		"out_of_reach" when Time.get_ticks_msec() - _hired_at < 1000: hud.toast("Walk one of your own up to them first")
		"not_allowed" when Time.get_ticks_msec() - _hired_at < 1000: hud.toast("Corinth is your enemy: nobody there will hire on with you")
		"queue_full" when Time.get_ticks_msec() - _doctrine_at < 1000: hud.toast(hud.doctrine_busy())
		"queue_full": hud.toast("Your city already keeps two hired blades" if Time.get_ticks_msec() - _hired_at < 1000 else "Queue is full")
		"population_cap": hud.toast("Population cap reached")
		"locked": hud.toast("Not unlocked yet")
		"out_of_reach": hud.toast("Send a unit to the Exchange first (G)")
		"shop_closed": hud.toast("The Exchange is shut")
		"on_cooldown" when side_panel != null: hud.toast("Too soon after the last festival: the port rests a minute between them")
		"on_cooldown": hud.toast("That is still resting")
		"not_allowed", "invalid":
			if side_panel != null and side_panel.has_method("refusal") and side_panel.refusal() != "":  # (the Merchants' counter sits here too)
				hud.toast(side_panel.refusal())
			elif _build_pending:
				hud.toast("Cannot build a %s there (too far, blocked, or too many)" % building_name(build_kind).to_lower())
			else:
				hud.toast("That cannot be done right now")
		"match_not_running": hud.toast("The match has not started")
	_build_pending = false

func _on_status(s) -> void:
	if not (s is Dictionary):
		return
	var seat_name: String = {Net.FACTION_MERCHANTS: "Corinth", Net.FACTION_ATHENS: "Athens"}.get(int(net.me_faction), "Thebes")
	var text: String = net.link_text(seat_name)
	if s.get("denied", null) != null and is_instance_valid(intro_banner):
		intro_banner.dismiss()  # no seat: the first steps would only hide the reason
	if text != "" and not MatchResult.CUT_OFF.has(str(s.get("problem", ""))):  # (cut off has its own card)
		hud.toast(text)

var _festival_dress: Node3D  # the Merchants' festival at the port
func _on_world(w) -> void:
	if not (w is Dictionary) or not is_inside_tree():  # one more may arrive while the view is being left
		return
	_world = w
	var seen := {}
	var swine := Circe.active(w)
	for row in w.get("units", []):
		var id := int(row[0])
		var known: Dictionary = ents.get(id, {})
		# (Not while it is struck, turning to stone or back from a pig: those are done over and over.)
		if not swine and known.has("row") and not known.get("swine", false) and UnitMotion.only_moved(known.row, row) and (int(row[6]) & 1) == 0 and (int(row[7]) & Gorgon.ORDER_STONE) == 0:
			known.target = Vector3(float(row[1]), _gy(float(row[1]), float(row[2])), float(row[2]))
			known.heading = float(row[4])
			seen[id] = true
			continue
		var kind := int(row[5])
		var owner := int(row[8])
		var own := my_player < 0 or owner == my_player
		var city := Models.ATHENS_COLOR if owner == Models.ATHENS_PLAYER else (OWN_COLOR if own else Color(0.55, 0.42, 0.66))
		if owner == Models.MERCHANT_PLAYER:
			city = Models.MERCHANT_COLOR
		if ents.has(id) and int(ents[id].get("owner", owner)) != owner:  # paid over: made again, in its new side's colours
			ents[id].node.queue_free()
			ents.erase(id)
			selected.erase(id)
		var fresh := not ents.has(id)
		var giant := (int(row[7]) & 0x08) != 0  # schema.h kOrderGiant: a Cyclops
		var e := _ensure(id, "unit", kind, "monster_cyclops" if giant else Models.unit_entity(kind, owner), city, own)
		e["owner"] = owner
		e["row"] = row
		e["swine"] = swine
		if fresh:
			Models.dress_unit(e.model, kind, owner)
		_set_state(e, Vector3(float(row[1]), _gy(float(row[1]), float(row[2])), float(row[2])), float(row[4]), int(row[3]), Models.UNIT_HP[kind - 1] * (5 if giant else 1), int(row[6]))
		e["strike"] = (int(row[6]) & 0x08) != 0  # schema.h kFlagStrike
		var precious := Models.precious(int(row[7]))
		e["posture"] = int(row[11]) if row.size() > 11 else 0  # 0 guard, 1 hold, 2 defend (schema.h)
		var order := int(row[7]) & 0x07  # 4: standing, but a Worker with a job or a Trader with a route
		# One sent at something out of its reach has the attack order and strikes at nothing: only a unit that the
		# server says is landing blows (schema.h kFlagAttacking) is seen to thrust.
		if order == 3 and (int(row[6]) & 0x02) == 0:
			order = 2
			e["order"] = 2
		else:
			e["order"] = 0 if order == 4 else order
		e["busy"] = order == 4
		e["stone"] = (int(row[7]) & Gorgon.ORDER_STONE) != 0
		e["trader"] = kind == 7
		e["loaded"] = (int(row[6]) & Models.FLAG_LOADED) != 0
		Circe.dress(e.node, [e.model], swine and float(row[1]) < 2048.0, city)
		Gorgon.petrify(e.model, (int(row[7]) & Gorgon.ORDER_STONE) != 0)
		Gorgon.sicken(e.model, row.size() > 9 and int(row[9]) != 0)
		Shade.dress(e.model, row.size() > 10 and int(row[10]) != 0)
		if kind == 4:
			Construction.builder(e.node, order == 4)  # only one told to build it holds a hammer
		e["idle"] = own and kind in [4, 7] and order == 0  # standing with nothing to do: it is waiting to be told
		if kind == 7:
			Models.set_load(e.node, Models.unit_entity(kind, owner), (int(row[6]) & Models.FLAG_LOADED) != 0, precious)
		if precious == "ore" or precious == "bar":
			_set_beam(e.node, Color(0.3, 0.65, 1.0))
		elif e.node.has_node("Beam"):
			e.node.get_node("Beam").free()
		seen[id] = true
	for row in w.get("buildings", []):
		var id := int(row[0])
		var bk := int(row[4])
		var own := int(row[5]) == 2 and (my_player < 0 or int(row[8]) == my_player)
		var is_field := bk == 2 or bk == 5 or bk == 6 or bk == 8   # raises troops
		var is_sawmill := bk == 4 or bk == 7 or bk == 9 or bk == 10 or bk == 11 or bk == 12 or bk == 13   # (a farm is a yard like the sawmill: workers stand at it)
		var stock: int = int(row[10]) if row.size() > 10 else 0
		var group := "field" if is_field else ("sawmill" if is_sawmill else ("tower" if bk == 3 else "standard"))
		var owner := int(row[8])
		var look := Models.building_model(bk, owner)
		var tint: Color = BUILD_TINT[bk] if (own and BUILD_TINT.has(bk)) else (OWN_COLOR if own or side_panel != null else ENEMY_COLOR)  # (to a watcher nobody is the enemy)
		if owner == Models.ATHENS_PLAYER and (bk == 2 or side_panel != null):
			tint = Models.ATHENS_COLOR
		var fresh := not ents.has(id)
		var e := _ensure(id, group, bk, look[0], tint, own)
		e["square"] = true  # buildings stand square to the map, as the server's walls do
		e["owner"] = owner
		if fresh:
			(e.model as Node3D).scale = Vector3.ONE * float(look[1])
			Models.dress(e.model, look[0])
		_set_state(e, Vector3(float(row[1]), _gy(float(row[1]), float(row[2])), float(row[2])), 0.0, int(row[3]), MAX_HP[group], int(row[7]))
		e.progress = float(row[6])
		e.queued = int(row[9])
		e["stock"] = stock
		if bk == 7 or bk == 8:
			Models.set_stock(e.node, bk, stock)
		if bk == 8:
			Models.set_logs(e.node, (int(row[7]) & Models.FLAG_LOADED) != 0)
		if bk == 11:
			Models.set_forge(e.node, (int(row[7]) & Models.FLAG_LOADED) != 0, stock)
			e["burning"] = (int(row[7]) & Models.FLAG_LOADED) != 0
		var raising: bool = (is_field or is_sawmill or bk == 3) and (int(row[7]) & 0x20) != 0   # still being built: progress is percent built
		if e.get("building", false) and not raising and own:  # ours just finished: say so where it stands
			hud.toast("%s is ready" % building_name(bk).capitalize())
			_burst(e.node.position, Color(1.0, 0.9, 0.5), 3.0)
			Sfx.play("plant", Vector2(float(row[1]), float(row[2])))
		e.building = raising
		Construction.update(e.model, int(e.progress), raising)
		if raising:
			_fill_bar(e.bar, e.progress / 100.0, Color(0.45, 0.65, 1.0))
		seen[id] = true
	for row in w.get("heroes", []):
		var id := int(row[0])
		var e := _ensure(id, "hero", 0, "spartan_hero", ENEMY_COLOR, false)
		_set_state(e, Vector3(float(row[1]), float(row[3]), float(row[2])), float(row[4]), int(row[6]), MAX_HP.hero, int(row[7]))
		e.dead = (int(row[7]) & 8) != 0
		e["stone"] = (int(row[7]) & Gorgon.HERO_STONE) != 0
		e["owner"] = int(row[9]) if row.size() > 9 else 0
		if e.dead and e.node.visible and _in_sight(e.node.position):
			JankyRoll.topple(self, e.anim, null)
		e.node.visible = not e.dead
		Circe.dress(e.node, [e.model], swine and float(row[1]) < 2048.0, Color(0.8, 0.15, 0.1))
		Gorgon.petrify(e.model, (int(row[7]) & Gorgon.HERO_STONE) != 0)
		Gorgon.sicken(e.model, row.size() > 12 and (int(row[12]) & Gorgon.HERO_SICK) != 0)
		seen[id] = true
	_update_sighting(w.get("heroes", []))
	for row in w.get("nodes", []):
		var id := int(row[0])
		var e := _ensure(id, "node", 0, "bronze_mine", Color(0.8, 0.55, 0.2), false)
		_set_state(e, Vector3(float(row[1]), _gy(float(row[1]), float(row[2])), float(row[2])), 0.0, 1, 1, 0)
		var owner := int(row[3]) if row.size() > 3 else 0
		var prog := int(row[4]) if row.size() > 4 else 0
		_update_mine(e, owner, prog)
		e["hands"] = int(row[5]) if row.size() > 5 else 0
		e["ore"] = row.size() > 6 and int(row[6]) != 0  # raw adamantium lying there
		Models.set_ore_mark(e.node, e["ore"])
		seen[id] = true
	_update_trade_marks(w)
	UnitMotion.places(w)
	for id in ents.keys():
		if not seen.has(id):
			_remove(id)
	_work_sites.clear()
	for site in ents.values():
		if site.group == "node" or (int(site.kind) in [4, 7, 10, 11] and site.group == "sawmill" and not site.get("building", false)) \
				or (site.get("building", false) and site.model.has_node("Works") and site.model.get_node("Works").is_in_group(Construction.GROUP)):
			_work_sites.append(site.node.position)
	_update_fog()
	if not _focused_once:
		# start looking at our own base
		for id in ents:
			if ents[id].group == "field" and ents[id].own:
				focus_on(Vector2(ents[id].target.x, ents[id].target.z + 14.0))
				zoom = 36.0
				if side_panel == null:
					_frame_the_work(ents[id].target)
				_focused_once = true
				break

# Plain markers for the neutral shop (striped stalls) and the shrines (green rings).
var _trade_marks := {}
var _town: Node3D  # the merchants' trading post at the shop spot

## `entity` (optional) shows that glb instead of the coloured pillar; a pillar remains the fallback.
func _trade_mark(key: String, color: Color, radius: float, height: float, pos: Vector2, entity := "", turns := true) -> void:
	if not _trade_marks.has(key) and entity != "":
		var model: Node3D
		if entity == "typhon":
			model = Typhon.new(_gy)
		elif entity in FpsModels.BEAST_MODELS or entity.begins_with("lernaean_hydra"):  # as the Spartan sees them: sized and moving
			model = FpsModels.make(entity, FpsModels.beast_placeholder)
		else:
			model = Models.instance(entity)
			if model == null:
				model = Models.built(entity)
		if model != null:
			model.set_meta("legs", LegRig.rig_beast(entity, model))  # (empty for all but the beasts)
			var holder := Node3D.new()
			holder.add_child(model)
			add_child(holder)
			_trade_marks[key] = holder
	if not _trade_marks.has(key):
		var m := CylinderMesh.new()
		m.top_radius = radius
		m.bottom_radius = radius
		m.height = height
		var n := _part(m, color, Vector3(0, height * 0.5, 0))
		n.material_override = _mat(color, 0.5)
		var root := Node3D.new()
		root.add_child(n)
		add_child(root)
		_trade_marks[key] = root
	var mark := _trade_marks[key] as Node3D
	var from := mark.position
	mark.position = Vector3(pos.x, _gy(pos.x, pos.y) if entity != "" else 0.0, pos.y)
	if entity == "":
		return
	if not mark.has_meta("heading"):
		mark.set_meta("heading", {})
	var way := Heading.step(mark.get_meta("heading"), mark.position, Time.get_ticks_msec())
	if turns and not is_nan(way):
		mark.rotation.y = way
	if turns and from.distance_to(mark.position) > 0.001 and from != Vector3.ZERO:  # it walks however short the step
		if mark.get_child(0).has_meta("legs"):
			var walked := float(mark.get_meta("walked", 0.0)) + from.distance_to(mark.position)
			mark.set_meta("walked", walked)
			LegRig.trot(mark.get_child(0).get_meta("legs"), walked, 1.0)


## A monster's health (the server sends it as a percentage), shown once it has been hurt.
## A monster seen from above strikes: it draws back while it gathers itself and jabs forward as its jaws close. The
## sculpted ones move their limbs by the same two words as in the Spartan's view.
func _beast_strikes(mark: Node3D, biting: bool, winding: bool) -> void:
	mark.set_meta("beast", true)
	var model := mark.get_child(0) as Node3D
	if not model.has_meta("rest"):
		model.set_meta("rest", model.position)
	if biting and not bool(mark.get_meta("biting", false)):
		var t := model.create_tween()
		t.tween_method(func(k: float) -> void:
			var jab := sin(PI * k)
			model.set_meta("lunge", jab)
			model.position = (model.get_meta("rest") as Vector3) + Vector3(0, 0.5 * jab, -1.2 * jab)
			model.rotation.x = -0.45 * jab, 0.0, 1.0, 0.4)
	mark.set_meta("biting", biting)
	model.set_meta("rear", 1.0 if winding else 0.0)

func _beast_falls(mark: Node3D) -> void:
	JankyRoll.topple(self, mark, mark.get_node_or_null("Health"))

## The werewolf's tumble (janky_roll.gd), on the model inside its mark, which has already jumped to where it lands.
func _roll(mark: Node3D, from: Vector3, rolling: bool) -> void:
	var begins := rolling and not bool(mark.get_meta("rolling", false)) and from != Vector3.INF
	mark.set_meta("rolling", rolling)
	if not begins:
		return
	var model := mark.get_child(0) as Node3D
	var rest := model.transform
	var back := from - mark.position
	var turn := JankyRoll.way(from, mark.position, model.global_basis)
	var tumble := model.create_tween()
	tumble.tween_method(func(t: float) -> void:
		model.transform = rest
		var at := model.position
		JankyRoll.pose(model, at + mark.basis.inverse() * back, at, t, turn), 0.0, JankyRoll.TIME, JankyRoll.TIME)
	tumble.tween_callback(func() -> void: model.transform = rest)


func _beast_bar(mark: Node3D, frac: float, alt: float) -> void:
	if not mark.has_node("Health"):
		var made := _make_bar("beast")
		made.name = "Health"
		mark.add_child(made)
	var bar := mark.get_node("Health") as Node3D
	bar.visible = frac < 0.999 and frac > 0.0
	bar.position.y = 5.2 + alt
	_fill_bar(bar, frac, _health_color(frac))

func _landmark(key: String, kind: String, pos: Vector2) -> void:
	if not _trade_marks.has(key):
		var n := Landmarks.make(kind)
		add_child(n)
		_trade_marks[key] = n
	(_trade_marks[key] as Node3D).position = Vector3(pos.x, _gy(pos.x, pos.y), pos.y)

func minimap_camp() -> Array:
	if not map_view.starts.has("sparta"):
		return []
	var s: Array = map_view.starts["sparta"]
	return [(Vector2(float(s[0]), float(s[1])) + Vector2(0.5, 0.5)) * map_view.tile_size]

func minimap_stars() -> Array:
	var out: Array = []
	for o in _world.get("objectives", []):
		if int(o[1]) == 26:
			out.append(Vector2(float(o[2]), float(o[3])))
	return out

## Where running events are, with their kinds (the minimap marks them, fog or not, as the banner names them).
func minimap_events() -> Array:
	var out: Array = []
	for o in _world.get("objectives", []):
		if int(o[1]) == 12 and SiteProps.PLACED.has(int(o[5])):
			out.append([Vector2(float(o[2]), float(o[3])), int(o[5])])
	return out

## Whoever we can see carrying adamantium.
func minimap_carriers() -> Array:
	var out: Array = []
	for id in ents:
		var e = ents[id]
		if e.group == "unit" and e.node.has_node("Beam"):
			out.append(Vector2(e.node.position.x, e.node.position.z))
	return out

## The Palladium, as [place, whose, state, how far through being taken]: standing or lying, or on the back of a soldier we can see (the row
## everyone gets has no place while it is carried).
func minimap_relic() -> Array:
	var out: Array = []
	for o in _world.get("objectives", []):
		var at := Vector2(float(o[2]), float(o[3]))
		if int(o[1]) == Relic.KIND and at != Vector2.ZERO:
			out.append([at, int(o[6]), int(o[5]), int(o[4])])
	return out

## Where our soldier has to take the Palladium; empty unless one of ours carries it.
func minimap_relic_drop() -> Array:
	var out: Array = []
	for o in _world.get("objectives", []):
		if int(o[1]) == Relic.DROP_KIND and int(o[6]) == Net.me_faction:
			out.append(Vector2(float(o[2]), float(o[3])))
	return out

## A flat ring and dot on the ground that beats slowly: the spot itself, seen from above.
func _relic_drop_mark() -> Node3D:
	var mark := Node3D.new()
	var mat := StandardMaterial3D.new()
	mat.shading_mode = BaseMaterial3D.SHADING_MODE_UNSHADED
	mat.albedo_color = Relic.DROP_COLOR
	var ring := TorusMesh.new()
	ring.inner_radius = 1.5
	ring.outer_radius = 1.9
	var dot := CylinderMesh.new()
	dot.top_radius = 0.45
	dot.bottom_radius = 0.45
	dot.height = 0.1
	for mesh: Mesh in [ring, dot]:
		var part := MeshInstance3D.new()
		part.mesh = mesh
		part.material_override = mat
		part.position.y = 0.25
		mark.add_child(part)
	var beat := mark.create_tween().set_loops()
	beat.tween_property(mark, "scale", Vector3(1.3, 1.0, 1.3), 0.7)
	beat.tween_property(mark, "scale", Vector3.ONE, 0.7)
	return mark

## A ring on the ground and a thin shaft of light over something worth hunting (the Palladium, adamantium on its way),
## so that it shows from above behind roofs and in a crowd.
func _set_beam(node: Node3D, color: Color) -> void:
	var beam := node.get_node_or_null("Beam") as Node3D
	if beam == null:
		beam = Node3D.new()
		beam.name = "Beam"
		node.add_child(beam)
		var mat := StandardMaterial3D.new()
		mat.shading_mode = BaseMaterial3D.SHADING_MODE_UNSHADED
		mat.transparency = BaseMaterial3D.TRANSPARENCY_ALPHA
		var ring := TorusMesh.new()
		ring.inner_radius = 1.2
		ring.outer_radius = 1.55
		var shaft := CylinderMesh.new()
		shaft.top_radius = 0.18
		shaft.bottom_radius = 0.18
		shaft.height = 9.0
		for part: Array in [[ring, 0.25], [shaft, 7.5]]:
			var mi := MeshInstance3D.new()
			mi.mesh = part[0]
			mi.material_override = mat
			mi.position.y = part[1]
			beam.add_child(mi)
	var mat := (beam.get_child(0) as MeshInstance3D).material_override as StandardMaterial3D
	mat.albedo_color = Color(color, 0.75)

## Ground the wildfire has alight.
func minimap_blaze() -> Array:
	var out: Array = []
	for o in _world.get("objectives", []):
		if int(o[1]) == GodFx.FIRE_KIND:
			out.append(Vector2(float(o[2]), float(o[3])))
	return out

## The middles of the tiles Poseidon is about to flood.
func minimap_works() -> Array:
	var out: Array = []
	for o in _world.get("objectives", []):
		if int(o[1]) == GodFx.WORK_KIND:
			out.append([Vector2(float(o[2]), float(o[3])), int(o[6]) & 63 == Net.me_player])  # another nation's work is not ours to pay
	return out


## The middles of the tiles Poseidon is about to flood.
func minimap_flood() -> Array:
	var out: Array = []
	for o in _world.get("objectives", []):
		if int(o[1]) == GodFx.FLOOD_KIND:
			out.append(Vector2(float(o[2]), float(o[3])))
	return out


## [where the Labyrinth's way up is, Kleos being carried home from it], or nothing without a Labyrinth.
func minimap_way_home() -> Array:
	for o in _world.get("objectives", []):
		if int(o[1]) == WayHome.KIND:
			return [Vector2(float(o[2]), float(o[3])), int(o[5])]
	return []


func minimap_gates() -> Array:
	var out: Array = []
	for p in Net.maze.get("portals", []):
		out.append(Vector2(float(p[0]), float(p[1])))
	return out

func _update_trade_marks(w: Dictionary) -> void:
	var gi := 0
	for p in Net.maze.get("portals", []):  # the Labyrinth's gates on the surface (the Minotaur's door)
		_landmark("gate%d" % gi, "gate", Vector2(float(p[0]), float(p[1])))
		gi += 1
	var shop = w.get("shop", null)
	if shop is Dictionary:
		if _town == null:
			_town = MerchantTown.new()
			add_child(_town)
		_town.position = Vector3(float(shop.get("x", 0)), _gy(float(shop.get("x", 0)), float(shop.get("y", 0))), float(shop.get("y", 0)))
	var live := {}
	for o in w.get("objectives", []):
		var at := Vector2(float(o[2]), float(o[3]))
		var key := "obj%d" % int(o[0])
		match int(o[1]):
			Relic.DROP_KIND:
				if not _trade_marks.has(key):
					_trade_marks[key] = _relic_drop_mark()
					add_child(_trade_marks[key])
				(_trade_marks[key] as Node3D).position = Vector3(at.x, _gy(at.x, at.y), at.y)
				(_trade_marks[key] as Node3D).visible = int(o[6]) == Net.me_faction
			WayHome.KIND:
				if not _trade_marks.has(key):
					_trade_marks[key] = WayHome.make(true)
					add_child(_trade_marks[key])
				(_trade_marks[key] as Node3D).position = Vector3(at.x, _gy(at.x, at.y), at.y)
				WayHome.update(_trade_marks[key], int(o[5]))
			39:  # a treasure to carry
				if not _trade_marks.has(key):
					_trade_marks[key] = Deer.treasure(int(o[5]))
					add_child(_trade_marks[key])
				(_trade_marks[key] as Node3D).position = Vector3(at.x, _gy(at.x, at.y), at.y)
				((_trade_marks[key] as Node3D).get_node("held") as Node3D).position.y = 2.4 if int(o[6]) != 0 else 0.0
			38:  # a heap of Midas' gold
				if not _trade_marks.has(key):
					_trade_marks[key] = SiteProps.gold_heap()
					add_child(_trade_marks[key])
				(_trade_marks[key] as Node3D).position = Vector3(at.x, _gy(at.x, at.y), at.y)
			1:
				var bk := FpsModels.beast_kind(o)
				var model: String = FpsModels.BEAST_MODELS[bk]
				var mark_key := "%s_%d" % [key, bk]
				var rolled_from := (_trade_marks[mark_key] as Node3D).position if _trade_marks.has(mark_key) else Vector3.INF
				_trade_mark(mark_key, Color(0.9, 0.3, 0.25), 0.3 if bk >= 10 else 0.8, 0.9 if bk >= 10 else 1.6, at, model, bk != 4 and not w.get("shoved", {}).has(int(o[0])))
				if bk >= Deer.KIND:
					Deer.dress((_trade_marks[mark_key] as Node3D).get_child(0) as Node3D, bk)
				if bk == 3:
					_roll(_trade_marks[mark_key], rolled_from, ((int(o[5]) >> 2) & 3) != 0)
				if bk == 10 or bk == 11:
					((_trade_marks[mark_key] as Node3D).get_child(0) as Node3D).set_meta("state", (int(o[5]) >> 2) & 3)
				elif bk == 8 or bk == 9:  # a flier rides at the height the server gives it
					((_trade_marks[mark_key] as Node3D).get_child(0) as Node3D).set_meta("alt", FpsModels.FLIGHT_HEIGHT[(int(o[5]) >> 2) & 3])
				key = "%s_%d" % [key, bk]
				if bk == 0 or bk == 5:  # a quest's quarry stands bigger
					(_trade_marks[key] as Node3D).scale = Vector3.ONE * Sites.quarry_size(w, at)
				_beast_strikes(_trade_marks[key], (int(o[5]) & 2) != 0, bk != 4 and (int(o[6]) & 8) != 0)
				if (_trade_marks[key] as Node3D).visible and (int(o[5]) & 1) != 0 and int(o[4]) <= 0:
					_beast_falls(_trade_marks[key])
				(_trade_marks[key] as Node3D).visible = (int(o[5]) & 1) == 0
				var up: float = FpsModels.FLIGHT_HEIGHT[(int(o[5]) >> 2) & 3] if bk == 8 or bk == 9 else 0.0
				if bk == 4:  # turned by the server, with a bar over each head
					var hydra := _trade_marks[key] as Node3D
					hydra.rotation.y = _yaw_for(float(int(o[5]) >> 2) / 64.0 * TAU)
					HydraHeads.apply(hydra.get_child(0) as Node3D, hydra, HydraHeads.read(w.get("objectives", [])), 1.3)
				else:
					_beast_bar(_trade_marks[key], int(o[4]) / 100.0, up)
			2:
				_trade_mark(key, Color(0.4, 0.9, 1.0), 0.5, 3.0, at, "objective_relic")
				var relic := _trade_marks[key] as Node3D
				var held := int(o[5])  # relic.gd: it rides over a bearer's head, and is out of sight on the Spartan
				var carried := held == Relic.HERO or held == Relic.BEARER
				(relic.get_child(0) as Node3D).scale = Vector3.ONE * (0.6 if carried else 1.0)
				(relic.get_child(0) as Node3D).position.y = 2.3 if carried else 0.0
				relic.visible = at != Vector2.ZERO  # (carried: the row everyone gets has no place)
				var side := int(o[6])
				var tint: Color = UiKit.PALETTES[side].border if side != 0 and UiKit.PALETTES.has(side) else Color(0.75, 0.95, 1.0)
				if int(o[4]) > 0:  # being taken: the ring at its foot beats red
					tint = Color(1.0, 0.2, 0.1) if (Time.get_ticks_msec() / 250) % 2 == 0 else Color(1.0, 0.85, 0.3)
				_set_beam(relic, tint)
			3:
				_trade_mark(key, Color(0.55, 0.55, 0.6), 1.0, 0.8, at, "objective_stone")
				var glow := (_trade_marks[key] as Node3D).find_child("Glow", true, false) as Node3D
				if glow:
					glow.visible = int(o[5]) == 1
			4:  # a trade post: its crates show the stock (o[5])
				_landmark(key, "post", at)
				Landmarks.set_post_stock(_trade_marks[key], int(o[5]))
			10:  # Typhon (no hero or unit can hurt him)
				_trade_mark(key, Color(1.0, 0.35, 0.2), 3.0, 12.0, at, "typhon", false)
				(_trade_marks[key] as Node3D).get_child(0).call("tell", o, w)
			33:  # a Standard not yet planted: at the dock, on his back, or lying where he fell
				var seen_building := int(o[5]) == 1 and _standard_in_sight(at)  # then its building row draws it
				if not seen_building:  # a planted one is known to all, however far from their own people
					if not _trade_marks.has(key):
						_trade_marks[key] = Models.banner(_make_model("lambda_standard", ENEMY_COLOR))
						add_child(_trade_marks[key])
					(_trade_marks[key] as Node3D).position = Vector3(at.x, _gy(at.x, at.y), at.y)
					Models.set_banner(_trade_marks[key], 2 if int(o[5]) == 1 else int(o[5]))
				elif _trade_marks.has(key):
					(_trade_marks[key] as Node3D).visible = false
			26:  # the Argo's star: a tall gold shaft, to be stood on or kept clear
				_trade_mark("obj%d" % int(o[0]), Color(1.0, 0.85, 0.3), 0.7, 12.0, at)
			Scenery.KIND:  # an old building with something to give (scenery.gd)
				if not _trade_marks.has(key):
					_trade_marks[key] = Scenery.make(int(o[5]))
					add_child(_trade_marks[key])
				(_trade_marks[key] as Node3D).position = Vector3(at.x, _gy(at.x, at.y), at.y)
				Scenery.update(_trade_marks[key], o)
			6:  # a Theban beacon: lit by four fighters standing at it, put out by a lone hero
				_landmark(key, "beacon", at)
				Landmarks.set_beacon(_trade_marks[key], int(o[5]) == 1, int(o[4]))
	for o in w.get("objectives", []):
		live["obj%d_%d" % [int(o[0]), FpsModels.beast_kind(o)]] = true
		live["obj%d" % int(o[0])] = true
	for k in _trade_marks.keys():  # summoned beasts come and go
		if k.begins_with("obj") and not live.has(k):
			var gone := _trade_marks[k] as Node3D
			if (gone.has_meta("beast") or gone.has_meta("stomping")) and gone.visible and _in_sight(gone.position):
				_beast_falls(gone)  # a summoned beast is struck off the list as it dies
			(_trade_marks[k] as Node3D).queue_free()
			_trade_marks.erase(k)
	var port = w.get("port", null)
	if port is Dictionary:  # the neutral port: a blue pillar Thebes traders walk to
		var at := Vector2(float(port.get("x", 0)), float(port.get("y", 0)))
		_landmark("port", "dock", at)
		Landmarks.place_dock(_trade_marks["port"], at, _gy(at.x, at.y), map_view)
		if _festival_dress == null:
			_festival_dress = Models.festival_dress()
			add_child(_festival_dress)
		_festival_dress.position = Vector3(at.x, _gy(at.x, at.y), at.y)
		_festival_dress.rotation.y = (_trade_marks["port"] as Node3D).rotation.y
		_festival_dress.visible = int((w.get("match", {}) as Dictionary).get("festival", 0)) > 0
	for r in w.get("shrines", []):
		var skey := "shrine%d" % int(r[0])
		_trade_mark(skey, Color(0.5, 1.0, 0.5) if int(r[4]) == 0 else Color(0.5, 0.5, 0.5), 0.9, 3.0, Vector2(float(r[1]), float(r[2])), "altar_shrine")
		Landmarks.seal(_trade_marks[skey], int(r[4]) != 0)

func _arc_mesh(radius: float, frac: float) -> ArrayMesh:
	# a flat ring segment from 12 o'clock clockwise, `frac` of a full turn
	var n := maxi(2, int(ceil(48.0 * frac)))
	var pts := PackedVector3Array()
	var idx := PackedInt32Array()
	for i in n + 1:
		var a := -PI / 2.0 + TAU * frac * float(i) / float(n)
		pts.append(Vector3(cos(a) * (radius - 0.35), 0.1, sin(a) * (radius - 0.35)))
		pts.append(Vector3(cos(a) * (radius + 0.35), 0.1, sin(a) * (radius + 0.35)))
	for i in n:
		var b := i * 2
		idx.append_array([b, b + 1, b + 2, b + 1, b + 3, b + 2])
	var arrays := []
	arrays.resize(Mesh.ARRAY_MAX)
	arrays[Mesh.ARRAY_VERTEX] = pts
	arrays[Mesh.ARRAY_INDEX] = idx
	var m := ArrayMesh.new()
	m.add_surface_from_arrays(Mesh.PRIMITIVE_TRIANGLES, arrays)
	return m

func _update_mine(e: Dictionary, owner: int, progress: int) -> void:
	# ownership ring: Theban-coloured if ours, grey if nobody's, enemy-coloured if Spartan
	if not e.has("own_ring"):
		var ring := MeshInstance3D.new()
		var torus := TorusMesh.new()
		torus.inner_radius = 3.1
		torus.outer_radius = 3.9
		ring.mesh = torus
		ring.scale = Vector3(1, 0.16, 1)
		ring.position.y = 0.1
		ring.cast_shadow = GeometryInstance3D.SHADOW_CASTING_SETTING_OFF
		e.node.add_child(ring)
		e["own_ring"] = ring
		e["own_owner"] = -1
		var arc := MeshInstance3D.new()
		arc.cast_shadow = GeometryInstance3D.SHADOW_CASTING_SETTING_OFF
		e.node.add_child(arc)
		e["arc"] = arc
		e["arc_prog"] = -1
	if e.own_owner != owner:
		e.own_owner = owner
		# low emission: a bright ring washes out to white on the pale ground and owned/unowned look alike
		var c := Color(0.25, 0.25, 0.3) if owner == 0 else (OWN_COLOR if owner == 2 else ENEMY_COLOR)
		e.own_ring.material_override = _mat(c, 0.35)
	if e.arc_prog != progress:
		e.arc_prog = progress
		var arc: MeshInstance3D = e.arc
		arc.visible = progress > 0
		if progress > 0:
			arc.mesh = _arc_mesh(4.6, clampf(float(progress) / 100.0, 0.02, 1.0))
			# claiming (nobody's mine) is ours-coloured; a raid on our mine is enemy-coloured
			arc.material_override = _mat(OWN_COLOR if owner == 0 else ENEMY_COLOR, 2.0)

func own_fields() -> Array:
	var out := []
	for id in ents:
		if ents[id].group == "field" and ents[id].own:
			out.append(id)
	return out

func is_tiered() -> bool:
	if not tiered and int(me().get("wood", 0)) > 0:
		tiered = true
	return tiered

## Athens only exists in the scarce economy's scale; Thebes show wood (the tiered economy) exactly when it is on.
func is_scarce() -> bool:
	return athens or is_tiered()

func coin() -> String:
	return "Silver" if is_scarce() else "Bronze"

const WORKER_ROOM := 3  # Workers a mine, Sawmill or Farm can use (sim_tuning.h, workers_per_sawmill and _farm)
const MAX_HOUSES := 12  # EconomyConfig::max_houses
const ELITE_ROOM := 6  # places past the cap kept for adamantium troops (scarce_elite_room in game/include/gorgo/game/sim.h)

## One of ours of this kind is going up and not finished.
func raising(bk: int) -> bool:
	for id in ents:
		var e = ents[id]
		if e.own and e.get("building", false) and int(e.kind) == bk:
			return true
	return false

## Is there a place in the city for one more of this kind?
func has_room(kind: int) -> bool:
	var cap: int = int(me().get("pop_cap", 0))
	return cap <= 0 or int(me().get("pop", 0)) < cap + (ELITE_ROOM if unit_price(kind).size() > 2 else 0)

## What a Theban pays for an Arm: fair, dear, or smuggled while Athens refuses (athens.h, economy.cpp).
func arm_price(policy: int) -> int:
	return ([4, 6, 8] if is_scarce() else [22, 33, 44])[clampi(policy, 0, 2)]

## [silver, wood] to raise one of this kind.
## A troop's price now: Hephaestus' forge halves the silver and wood (world event 25).
func unit_price(kind: int) -> Array:
	var p: Array = _list_price(kind).duplicate()
	for o in _world.get("objectives", []):
		if int(o[1]) == 12 and int(o[5]) == 25:
			p[0] = int(p[0]) * 50 / 100  # WorldEventConfig::forge_pct
			p[1] = int(p[1]) * 50 / 100
	return p

func _list_price(kind: int) -> Array:
	if not is_scarce():
		return [RICH_UNIT[kind][0], 0]
	if athens and (kind == 5 or kind == 7):
		return [3, 0]
	if athens and kind == 3:  # Athens' champion, raised at the Workshop
		return [4, 0, 1]
	return SCARCE_UNIT[kind]

## A city's way out of a dead end (Sim::free_build): the first Sawmill, or a tooth field with neither one nor a Worker.
func free_build(bk: int) -> bool:
	if me().is_empty() or not is_tiered() or count_own(bk) > 0:
		return false
	if bk == 4:
		return not athens
	return bk == 2 and not _own_units().any(func(id): return int(ents[id].kind) == 4)

func build_price(bk: int) -> Array:
	if free_build(bk):
		return [0, 0]
	if not is_scarce():
		return BUILD_COSTS[bk]
	if athens and (bk == 2 or bk == 9):
		return [6, 0]
	if athens and bk == 12:
		return [8, 0]
	if athens and bk == 13:
		return [8, 0, 1] if is_scarce() else [140, 0, 1]
	return SCARCE_BUILD[bk]

## A price as a button shows it: "3 silver 1 wood" or "90". (Not "3s": on a button that reads as three seconds.)
func price_text(p: Array) -> String:
	if not is_scarce():
		return str(p[0]) if int(p[1]) == 0 else "%d + %dw" % [p[0], p[1]]
	var text: String = "%d silver" % p[0] if int(p[1]) == 0 else "%d silver %d wood" % [p[0], p[1]]
	return text + (" %d adamant" % p[2] if p.size() > 2 else "")

## No units and no buildings left (only once we have had some: before the first world there is nothing either).
func wiped_out() -> bool:
	if not _focused_once:
		return false
	for id in ents:
		if ents[id].own and ents[id].group in ["unit", "field", "sawmill"]:
			return false
	return true

func count_own(bk: int) -> int:
	var n := 0
	for id in ents:
		if ents[id].own and int(ents[id].kind) == bk and ents[id].group in ["field", "sawmill"]:
			n += 1
	return n

## Why a building of this kind cannot be raised right now ("" = it can).
func build_blocked(bk: int) -> String:
	var cost: Array = build_price(bk)
	if bk != 2 and not is_tiered():
		return "Only the tiered economy has this building."
	if bk == 12 and count_own(12) >= 1:
		return "One Library is enough."
	if bk == 13 and count_own(13) >= MAX_HOUSES:
		return "That is as many houses as you may build."
	if bk == 13 and int(me().get("adamant", 0)) < 1:
		return "A house needs adamantium: the Spartan brings it out of the Labyrinth and sells it, or refine raw ore."
	if athens:
		if int(me().get("bronze", 0)) < cost[0]:
			return "Needs %d %s, you have %d." % [cost[0], coin(), int(me().get("bronze", 0))]
		if bk == 3 or bk == 4 or bk == 5 or bk == 6 or bk == 11:
			return "Athens build agoras (B), farms (V) and workshops (N)."
		if (bk == 2 and count_own(2) >= MAX_AGORAS) or (bk == 7 and count_own(7) >= 5) or (bk == 8 and count_own(8) >= 2) or (bk == 9 and count_own(9) >= 1) or (bk == 10 and count_own(10) >= 1):
			return "That is as many as you may build."
		return ""
	if bk == 7 or bk == 8 or bk == 10:
		return "Only Athens build that."
	if bk == 11 and count_own(11) >= 1:
		return "One forge is enough."
	if bk == 9 and count_own(9) >= 1:
		return "One tannery is enough."
	if bk == 2 and count_own(2) >= MAX_FIELDS:
		return "You already have %d tooth fields." % MAX_FIELDS
	if bk == 4 and count_own(4) >= 2:
		return "Two sawmills is the limit."
	if bk == 5 and not is_scarce() and int(me().get("shield_drill", 0)) == 0:
		return "Buy the Barracks blueprint at the Corinthian Exchange (G)."
	if bk == 6 and not is_scarce() and int(me().get("brute_drill", 0)) == 0:
		return "Buy the Pit blueprint at the Corinthian Exchange (G)."
	if (bk == 5 or bk == 6) and count_own(bk) >= 2:
		return "Two of these is the limit."
	if cost.size() > 2 and int(me().get("adamant", 0)) < cost[2]:
		return "A tower needs adamantium: the Spartan brings it out of the Labyrinth and sells it."
	if int(me().get("bronze", 0)) < cost[0]:
		return "Needs %d %s, you have %d." % [cost[0], coin(), int(me().get("bronze", 0))]
	if is_tiered() and int(me().get("wood", 0)) < cost[1]:
		return "Needs %d wood, you have %d (build a sawmill and keep workers there)." % [cost[1], int(me().get("wood", 0))]
	return ""

## The first selected Worker's node, or null: who has the build menu up.
## The Worker whose build menu to show: only when Workers alone are selected, so an army does not get it in the way.
func selected_builder() -> Node3D:
	var builder: Node3D = null
	for id in selected:
		if ents.has(id) and ents[id].group == "unit":
			if int(ents[id].kind) != 4:
				return null
			builder = ents[id].node
	return builder

func start_build(kind: int = 2) -> void:
	if build_mode:
		return
	var why := build_blocked(kind)
	if why != "":
		hud.toast(why)
		return
	build_kind = kind
	build_mode = true
	attack_armed = false
	defend_armed = false
	if _build_ghost != null and int(_build_ghost.get_meta("kind", -1)) != build_kind:  # the ghost is the thing being placed
		_build_ghost.queue_free()
		_build_ghost = null
	if _build_ghost == null:
		_build_ghost = Node3D.new()
		_build_ghost.set_meta("kind", build_kind)
		var look := Models.building_model(build_kind, Models.ATHENS_PLAYER if athens else -1)
		var m := _make_model(look[0], OWN_COLOR)
		m.scale = Vector3.ONE * float(look[1])
		_build_ghost.add_child(m)
		for mi in m.find_children("*", "MeshInstance3D", true, false):
			(mi as MeshInstance3D).transparency = 0.5
		var disc := MeshInstance3D.new()
		var cyl := CylinderMesh.new()
		cyl.top_radius = 3.3
		cyl.bottom_radius = 3.3
		cyl.height = 0.08
		disc.mesh = cyl
		disc.name = "disc"
		disc.position.y = 0.06
		disc.cast_shadow = GeometryInstance3D.SHADOW_CASTING_SETTING_OFF
		_build_ghost.add_child(disc)
		add_child(_build_ghost)
	_build_ghost.visible = true

func cancel_build() -> void:
	build_mode = false
	if _build_ghost:
		_build_ghost.visible = false

func _near_own(p: Vector2) -> bool:
	if map_view:  # home can always be rebuilt on, even with nothing left
		var city := "athens" if athens and map_view.starts.has("athens") else "thebes"
		if map_view.starts.has(city) and p.distance_to((Vector2(map_view.starts[city][0], map_view.starts[city][1]) + Vector2(0.5, 0.5)) * map_view.tile_size) <= BUILD_RANGE_M:
			return true
	for id in ents:
		var e = ents[id]
		if e.own and e.group in ["field", "sawmill", "tower", "unit"] and Vector2(e.target.x, e.target.z).distance_to(p) <= BUILD_RANGE_M:
			return true
	return false

## Is another building (anyone's) too close for a new one here?
func _on_building(p: Vector2) -> bool:
	for id in ents:
		var e = ents[id]
		if e.group in ["field", "sawmill", "tower", "standard"] and Vector2(e.target.x, e.target.z).distance_to(p) < BUILD_CLEAR_M:
			return true
	return false

func _update_build_ghost() -> void:
	if not build_mode or _build_ghost == null:
		return
	var g = ground_point(_mouse)
	if g == null:
		return
	_build_pos = Vector2(g.x, g.z)
	var walk := true
	if map_view and map_view.has_method("is_walkable"):
		walk = map_view.is_walkable(g.x, g.z)
	build_valid = walk and _near_own(_build_pos) and not _on_building(_build_pos) and build_blocked(build_kind) == ""
	var h := 0.0
	if map_view and map_view.has_method("height_at"):
		h = map_view.height_at(g.x, g.z)
	_build_ghost.position = Vector3(g.x, h, g.z)
	(_build_ghost.get_node("disc") as MeshInstance3D).material_override = _mat(Color(0.3, 1, 0.35) if build_valid else Color(1, 0.25, 0.2), 1.0)

## Why the ghost is red: the ground, the distance, what stands there, or what it costs.
func _site_why() -> String:
	var no := "Cannot build a %s there: " % building_name(build_kind).to_lower()
	if build_blocked(build_kind) != "":
		return build_blocked(build_kind)
	if map_view and map_view.has_method("is_walkable") and not map_view.is_walkable(_build_pos.x, _build_pos.y):
		return no + "nothing can stand on that ground."
	if not _near_own(_build_pos):
		return no + "too far from your people and buildings."
	if _on_building(_build_pos):
		return no + "too close to another building."
	return no.trim_suffix(": ") + "."

## `then` (Shift): the builders take this up after what they are raising, and another can be placed straight away.
func confirm_build(then := false) -> void:
	if not build_valid or net == null:
		hud.toast(_site_why() if net != null else "")
		return
	_build_pending = true
	net.send_command({"t": "cmd", "type": "build", "x": _build_pos.x, "y": _build_pos.y, "kind": build_kind})
	# The builders who were picked walk over to the site.
	var builders: Array = selected.keys().filter(func(id): return ents.has(id) and ents[id].group == "unit" and int(ents[id].kind) == 4)
	if not builders.is_empty():
		var order := {"t": "cmd", "type": "move", "units": builders.slice(0, 64), "x": _build_pos.x, "y": _build_pos.y}
		if then:
			order["then"] = 1
		net.send_command(order)
	else:
		hud.toast("No builder sent: pick Workers and right click the site")
	if not then:
		cancel_build()

## A town's first view: home and the work beside it (mines, or our Farm), all above the panel along the bottom, so that
## the first order can be given without moving the camera.
func _frame_the_work(home: Vector3) -> void:
	var box := Rect2(Vector2(home.x, home.z), Vector2.ZERO)
	for id in ents:
		var e = ents[id]
		var at := Vector2(e.target.x, e.target.z)
		var near: bool = at.distance_to(Vector2(home.x, home.z)) < 40.0
		if near and ((e.group == "node" and not athens) or (e.own and e.group in ["field", "sawmill"])):
			box = box.expand(at)
	zoom = clampf(maxf(box.size.y * 1.7, box.size.x * 1.1), 36.0, 60.0)
	focus_on(box.get_center() + Vector2(0, zoom * 0.16))

var _crowd := Crowd.new()  # draws the units many at a time

# The disc and rim under a unit are shared by all of a size and colour (and drawn together, crowd.gd).
var _shared := {}

func _disc_mesh(r: float) -> CylinderMesh:
	if not _shared.has(["disc", r]):
		var cyl := CylinderMesh.new()
		cyl.top_radius = r
		cyl.bottom_radius = r
		cyl.height = 0.05
		cyl.radial_segments = 32
		cyl.rings = 1
		_shared[["disc", r]] = cyl
	return _shared[["disc", r]]

func _rim_mesh(r: float) -> TorusMesh:
	if not _shared.has(["rim", r]):
		var band := TorusMesh.new()
		band.outer_radius = r
		band.inner_radius = r - 0.2
		band.rings = 32
		band.ring_segments = 6
		_shared[["rim", r]] = band
	return _shared[["rim", r]]

func _ring_mesh(r: float) -> TorusMesh:
	if not _shared.has(["ring", r]):
		var torus := TorusMesh.new()
		torus.inner_radius = r - 0.1
		torus.outer_radius = r
		torus.rings = 32
		torus.ring_segments = 6
		_shared[["ring", r]] = torus
	return _shared[["ring", r]]

func _flat(color: Color, unshaded: bool) -> StandardMaterial3D:
	if not _shared.has([color, unshaded]):
		var m := _mat(color, 0.0)
		if unshaded:
			m.shading_mode = BaseMaterial3D.SHADING_MODE_UNSHADED
		_shared[[color, unshaded]] = m
	return _shared[[color, unshaded]]

func _ensure(id: int, group: String, kind: int, entity: String, color: Color, own: bool) -> Dictionary:
	if ents.has(id):
		return ents[id]
	var node := Node3D.new()
	var model := _make_model(entity, color)
	if group == "unit":
		model.scale = Vector3.ONE * 1.3  # readable from the strategy camera
	var anim: UnitAnim = null
	if group == "unit" or group == "hero":
		anim = UnitMotion.make_anim(entity, model)  # walk, attack and death animation around the model
		node.add_child(anim)
	else:
		node.add_child(model)
	add_child(node)
	if group == "unit" or group == "field" or group == "standard" or group == "hero":
		var disc := MeshInstance3D.new()
		var dr := (float(KIND_RADIUS.get(kind, 0.5)) + 0.25) if group == "unit" else (3.1 if group == "field" else 1.3)
		disc.mesh = _disc_mesh(dr)
		disc.material_override = _flat(color.darkened(0.15), false)
		disc.position.y = 0.04
		disc.cast_shadow = GeometryInstance3D.SHADOW_CASTING_SETTING_OFF
		node.add_child(disc)
		if group == "unit":
			_crowd.add(disc)
	if group == "unit":  # a bright, unlit rim in the seat's colour: the models alone blend into the grass
		var rim := MeshInstance3D.new()
		rim.mesh = _rim_mesh(float(KIND_RADIUS.get(kind, 0.5)) + 0.35)
		rim.scale = Vector3(1, 0.1, 1)
		rim.position.y = 0.07
		rim.material_override = _flat(color.lightened(0.45), true)
		rim.cast_shadow = GeometryInstance3D.SHADOW_CASTING_SETTING_OFF
		node.add_child(rim)
		_crowd.add(rim)
		_crowd.add(anim)
	var ring := MeshInstance3D.new()
	var r := 0.9 if group == "unit" else (3.4 if group == "field" else 1.6)
	if group == "unit":
		r = float(KIND_RADIUS.get(kind, 0.5)) + 0.45
	ring.mesh = _ring_mesh(r)
	ring.scale = Vector3(1, 0.1, 1)
	ring.position.y = 0.06
	if not _shared.has("ring"):
		_shared["ring"] = _mat(Color(0.5, 1, 0.45), 1.5)
	ring.material_override = _shared["ring"]
	ring.visible = false
	node.add_child(ring)
	if group == "unit":
		_crowd.add(ring)
	var bar := _make_bar(group)
	node.add_child(bar)
	var e := {"node": node, "model": model, "ring": ring, "bar": bar, "kind": kind, "group": group, "own": own,
		"target": Vector3.ZERO, "heading": 0.0, "hp": 0, "max_hp": 1, "first": true, "progress": 0.0, "queued": 0, "dead": false, "radius": r, "damaged": false, "anim": anim, "order": 0}
	e["color"] = color
	ents[id] = e
	return e

func _make_bar(group: String) -> Node3D:
	var bar := Node3D.new()
	var h := 3.0
	match group:
		"field": h = 3.2
		"standard": h = 5.2
		"hero": h = 2.7
		"unit": h = 2.2
	bar.position.y = h
	var size := Vector2(4.0, 0.55) if group == "beast" else (Vector2(2.4, 0.38) if group in ["unit", "hero"] else Vector2(3.2, 0.45))  # read from high up
	var back := MeshInstance3D.new()
	var q := QuadMesh.new(); q.size = size
	back.mesh = q
	var bm := StandardMaterial3D.new()
	bm.shading_mode = BaseMaterial3D.SHADING_MODE_UNSHADED
	bm.albedo_color = Color(0, 0, 0, 0.8)
	bm.transparency = BaseMaterial3D.TRANSPARENCY_ALPHA
	bm.billboard_mode = BaseMaterial3D.BILLBOARD_ENABLED
	bm.no_depth_test = true
	back.material_override = bm
	bar.add_child(back)
	var fill := MeshInstance3D.new()
	var q2 := QuadMesh.new(); q2.size = size - Vector2(0.06, 0.06)
	fill.mesh = q2
	var fm := StandardMaterial3D.new()
	fm.shading_mode = BaseMaterial3D.SHADING_MODE_UNSHADED
	fm.albedo_color = Color(0.3, 0.9, 0.3)
	fm.billboard_mode = BaseMaterial3D.BILLBOARD_ENABLED
	fm.no_depth_test = true
	fm.transparency = BaseMaterial3D.TRANSPARENCY_ALPHA  # drawn with the backing, so render_priority puts it on top
	fm.render_priority = 1
	fill.material_override = fm
	fill.name = "fill"
	bar.add_child(fill)
	bar.set_meta("fill", fill)
	bar.set_meta("width", size.x - 0.06)
	bar.visible = false
	return bar

## Shortens a bar toward the left. A billboard ignores its node's scale, so the quad itself is resized.
func _fill_bar(bar: Node3D, frac: float, color: Color) -> void:
	var fill: MeshInstance3D = bar.get_meta("fill")
	var full := float(bar.get_meta("width"))
	frac = clampf(frac, 0.02, 1.0)
	var want := Color(color.r, color.g, color.b, frac)
	if bar.get_meta("shown", Color.TRANSPARENT) == want:
		return  # (resizing a quad rebuilds its mesh, and most bars do not change)
	bar.set_meta("shown", want)
	var quad := fill.mesh as QuadMesh
	quad.size.x = full * frac
	quad.center_offset.x = -full * (1.0 - frac) / 2.0
	(fill.material_override as StandardMaterial3D).albedo_color = color

func _gy(x: float, y: float) -> float:
	return map_view.height_at(x, y) if map_view else 0.0


func _set_state(e: Dictionary, pos: Vector3, heading: float, hp: int, max_hp: int, flags: int) -> void:
	e.target = pos
	e.heading = heading
	e.hp = hp
	e.max_hp = max_hp
	e.flags = flags
	if e.first:
		e.first = false
		e.node.position = pos
		e.node.rotation.y = 0.0 if e.has("square") else _yaw_for(heading)
	var frac := clampf(float(hp) / float(max_hp), 0.0, 1.0)
	_fill_bar(e.bar, frac, _health_color(frac))
	e.damaged = frac < 0.999
	if (flags & 1) != 0:
		e["hit_ms"] = Time.get_ticks_msec()
		_flash(e)
		if e.get("own", false):
			_raid_warning(e, pos)
			if not _told_escort and hud != null and side_panel == null and e.group == "unit" and int(e.kind) == 7:
				_told_escort = true
				hud.toast("Your Trader is raided: select fighters and right click the Trader to escort it")

func _health_color(frac: float) -> Color:
	return Color(0.3, 0.9, 0.3).lerp(Color(0.95, 0.2, 0.15), 1.0 - frac)

## The town is bigger than the screen: say so when something of ours is hit where the player is not looking.
func _raid_warning(e: Dictionary, pos: Vector3) -> void:
	if cam == null or hud == null or Time.get_ticks_msec() - raid_ms < RAID_QUIET_MS or not _on_map(pos) or cam.is_position_in_frustum(pos):
		return
	raid_ms = Time.get_ticks_msec()
	raid_at = Vector2(pos.x, pos.z)
	hud.alarm("Your %s under attack  (Space to look)" % ("units are" if e.group == "unit" else "buildings are"))
	Sfx.play("alarm")

func _yaw_for(h: float) -> float:
	# models face -Z; sim heading is atan2(dy, dx) over (x, z)
	return atan2(-cos(h), -sin(h))

func _flash(e: Dictionary) -> void:
	var model: Node3D = e.model
	if model.has_meta("flash") and model.get_meta("flash") > Time.get_ticks_msec():
		return
	model.set_meta("flash", Time.get_ticks_msec() + 120)
	# the pulse must come back to the model's own size (units are drawn at 1.3, several buildings have their own scale)
	if not model.has_meta("size"):
		model.set_meta("size", model.scale)
	var size: Vector3 = model.get_meta("size")
	var t := create_tween()
	model.scale = size * 1.12
	t.tween_property(model, "scale", size, 0.12)

func _remove(id: int) -> void:
	var e = ents[id]
	# one of ours that was just being struck is gone: ours is never only lost to the fog, so this is news
	if e.group in ["field", "sawmill", "tower", "standard"] and e.own and hud != null and Time.get_ticks_msec() - int(e.get("hit_ms", -100000)) < 700:
		hud.alarm("Your %s was destroyed" % building_name(int(e.kind)))
		Sfx.play("loss", null, -3.0)
	if e.group == "unit" and e.own:
		_burst(e.node.position, Color(0.8, 0.5, 1.0), 1.4)
	elif e.group == "standard":
		_burst(e.node.position, Color(1, 0.4, 0.2), 2.5)
	# (Another's unit out of our sight has only been lost from view, as when a war ends a city's shared sight.)
	if e.group == "unit" and UnitMotion.looks_dead(e) and (e.own or _in_sight(e.target)):
		UnitMotion.retire(e, self)  # lingers and falls instead of popping out
	elif e.group in ["field", "sawmill", "tower"] and Time.get_ticks_msec() - int(e.get("hit_ms", -100000)) < 700:
		_crumble(e.node)  # destroyed, not just lost to the fog: it sinks in a cloud of dust
	else:
		e.node.queue_free()
	ents.erase(id)
	selected.erase(id)
	if selected_field == id:
		selected_field = 0

# ---- events and effects ----------------------------------------------------------------

## A destroyed building: dust, then it leans and sinks into the ground.
func _crumble(node: Node3D) -> void:
	for offset in [Vector3(-1.6, 0, 0.8), Vector3(1.4, 0, -0.6), Vector3(0.2, 0, 1.6)]:
		_burst(node.position + offset, Color(0.62, 0.55, 0.45), 4.0)
	var t := node.create_tween()
	t.set_parallel(true)
	t.tween_property(node, "position:y", node.position.y - 4.0, 1.2).set_ease(Tween.EASE_IN).set_trans(Tween.TRANS_QUAD)
	t.tween_property(node, "rotation:z", 0.22, 1.2)
	t.chain().tween_callback(node.queue_free)

func _event_xy(ev: Dictionary) -> Vector3:
	var p = ev.get("pos", null)
	if p is Array and p.size() >= 2:
		return Vector3(float(p[0]), 0.8, float(p[1]))
	return Vector3(float(ev.get("x", 0)), 0.8, float(ev.get("y", 0)))

## A shot that leaves from the Spartan's hand: he is seen to throw it.
func _hero_throws(from: Vector2) -> void:
	for id in ents:
		var e = ents[id]
		if e.group == "hero" and e.anim != null and from.distance_to(Vector2(e.target.x, e.target.z)) < 2.0:
			(e.anim as UnitAnim).trigger_attack()

func _on_event(ev) -> void:
	if not (ev is Dictionary):
		return
	var t := str(ev.get("type", ev.get("t", ""))).to_lower()
	var p := _event_xy(ev)
	if t == "proj_launch":
		_hero_throws(Vector2(p.x, p.z))
		var code := int(ev.get("b", 0))
		if code == FIRE_CODE:
			_fireball(ev)
		elif code == BOLT_CODE or code == SURE_BOLT_CODE:
			_bolt(ev, 6.0 if code == BOLT_CODE else 1.0)  # sim_tuning.h kTowerMuzzle, kBallistaMuzzle
		return
	if t == "proj_land":
		if int(ev.get("b", 0)) == 8:
			_god_fx.thunder(Vector2(p.x, p.z))
		var ball: Dictionary = _fireballs.get(int(ev.get("a", 0)), {})
		if not ball.is_empty():
			_fireballs.erase(int(ev.get("a", 0)))
			ball.node.queue_free()
			if ball.has("bolt"):
				return
			_burst(p, Color(1.0, 0.45, 0.05), 1.6)  # the ground it burns (objectives.h kFireBurst)
		return
	if t == "mine_changed":
		var owner := int(ev.get("b", 0))
		var fire := int(ev.get("value", 0))  # 0 a mine; the watch-fires send the same: 1 lit, 2 put out
		var theban := int(Net.me_faction) == Net.FACTION_THEBES
		if fire == 0:
			if not theban:
				hud.toast("A silver mine was claimed by Thebes" if owner == 2 else "A silver mine was stripped by the Spartan")
			elif owner == 2:
				hud.toast("You claimed a silver mine")
			else:
				hud.alarm("The Spartan stripped your silver mine")
		elif fire == 1:
			hud.toast("You lit a watch-fire" if theban else "Thebes lit a watch-fire")
		elif theban:
			hud.alarm("Your watch-fire is out: bring 4 fighters to light it again")
		else:
			hud.toast("A watch-fire was put out")
		_burst(p, OWN_COLOR if owner == 2 else ENEMY_COLOR, 3.0)
	elif t == "offering":
		_tripod(Vector3(p.x - 9.0, _gy(p.x - 9.0, p.z - 11.0), p.z - 11.0))
	elif t == "god_power":
		var power := int(ev.get("a", 0))
		if int(ev.get("value", 0)) == 2:
			return  # it strikes (god_fx.gd shows it); the cast was already announced
		var act: String = GOD_ACTS.get(power, "The gods act")
		if power in [1, 2, 3, 6] and StatusIcons.spared(match_state(), int(Net.me_faction)):  # a curse on everyone passes a side far behind by
			act += ". Your side is spared: you are far behind"
		hud.toast(act)
	elif t.contains("fire"):
		_javelin(p, ev)
	elif t.contains("hit"):
		_burst(p, Color(1, 0.85, 0.4), 0.7)
	elif t.contains("kill"):
		if ents.has(int(ev.get("a", 0))):
			UnitMotion.killed(ents[int(ev.get("a", 0))])
		_burst(p, Color(1, 0.4, 0.3), 1.6)
	elif t.contains("plant") or t.contains("standard"):
		_burst(p, Color(1, 0.3, 0.2), 3.0)
	elif t.contains("hero"):
		_burst(p, Color(1, 0.9, 0.3), 2.5)
	elif t.contains("sown"):
		_burst(p, Color(0.8, 0.6, 1.0), 2.0)

const TRIPOD_S := 120.0  # as long as Delphi rests (AthensConfig::offering_rest_s): while it burns, no second offering

## The bronze tripod a city sets up for its offering: it burns at home until Delphi will take another.
func _tripod(at: Vector3) -> void:
	var stand := Node3D.new()
	stand.name = "Tripod"
	stand.position = at
	var bronze := _mat(Color(0.72, 0.48, 0.2), 0.15)
	var part := func(mesh: Mesh, pos: Vector3, tilt: Vector3, mat: Material) -> void:
		var mi := MeshInstance3D.new()
		mi.mesh = mesh
		mi.position = pos
		mi.rotation = tilt
		mi.material_override = mat
		stand.add_child(mi)
	var leg := CylinderMesh.new()
	leg.top_radius = 0.09
	leg.bottom_radius = 0.14
	leg.height = 2.3
	for i in 3:
		var a := TAU * i / 3.0
		var out := Vector3(cos(a), 0, sin(a))
		part.call(leg, out * 0.5 + Vector3(0, 1.1, 0), Vector3(-out.z, 0, out.x) * 0.24, bronze)
	var bowl := CylinderMesh.new()
	bowl.top_radius = 0.85
	bowl.bottom_radius = 0.4
	bowl.height = 0.5
	part.call(bowl, Vector3(0, 2.35, 0), Vector3.ZERO, bronze)
	var flame := CylinderMesh.new()
	flame.top_radius = 0.0
	flame.bottom_radius = 0.45
	flame.height = 1.2
	part.call(flame, Vector3(0, 3.15, 0), Vector3.ZERO, _mat(Color(1.0, 0.6, 0.15), 2.5))
	var step := CylinderMesh.new()
	step.top_radius = 1.1
	step.bottom_radius = 1.25
	step.height = 0.3
	part.call(step, Vector3(0, 0.15, 0), Vector3.ZERO, _mat(Color(0.86, 0.84, 0.78), 0.0))
	add_child(stand)
	_tripods.append(stand)
	_burst(at, Color(1.0, 0.8, 0.3), 6.0)
	var out_at := create_tween()
	out_at.tween_interval(TRIPOD_S)
	out_at.tween_callback(func():
		_tripods.erase(stand)
		stand.queue_free())

func _burst(pos: Vector3, color: Color, size: float) -> void:
	var mi := MeshInstance3D.new()
	var s := SphereMesh.new(); s.radius = 0.5; s.height = 1.0
	mi.mesh = s
	var m := _mat(color, 2.0)
	m.transparency = BaseMaterial3D.TRANSPARENCY_ALPHA
	mi.material_override = m
	mi.position = pos + Vector3(0, 0.6, 0)
	mi.scale = Vector3.ONE * 0.2
	add_child(mi)
	var t := create_tween()
	t.set_parallel(true)
	t.tween_property(mi, "scale", Vector3.ONE * size, 0.35)
	t.tween_property(m, "albedo_color:a", 0.0, 0.35)
	t.chain().tween_callback(mi.queue_free)

## A tower's or ballista's bolt in flight: what hurts the Spartan from far off has to be seen leaving.
func _bolt(ev: Dictionary, muzzle: float) -> void:
	var at := _event_xy(ev)
	var value := int(ev.get("value", 0))
	var speed := float(value & 0xFFFF) / 10.0
	var pitch := deg_to_rad(float((value >> 16) - 900) / 10.0)
	var d := Vector2(float(ev.get("dx", 1.0)), float(ev.get("dy", 0.0)))
	var mi := MeshInstance3D.new()
	var shaft := BoxMesh.new()
	shaft.size = Vector3(0.22, 0.22, 2.0)  # seen from far overhead
	mi.mesh = shaft
	mi.material_override = _mat(Color(0.95, 0.68, 0.25), 0.8)
	mi.position = Vector3(at.x, _gy(at.x, at.z) + muzzle, at.z)
	var v := Vector3(d.x * cos(pitch) * speed, sin(pitch) * speed, d.y * cos(pitch) * speed)
	add_child(mi)
	mi.look_at(mi.position + v)
	_fireballs[int(ev.get("a", 0))] = {"node": mi, "v": v, "left": 2.0, "bolt": true, "g": 5.0}  # weapons.h kBolt

## The Hydra's fireball in flight, so that an army can see it coming (the Spartan's view draws its own).
func _fireball(ev: Dictionary) -> void:
	var at := _event_xy(ev)
	var value := int(ev.get("value", 0))
	var speed := float(value & 0xFFFF) / 10.0
	var pitch := deg_to_rad(float((value >> 16) - 900) / 10.0)
	var d := Vector2(float(ev.get("dx", 1.0)), float(ev.get("dy", 0.0)))
	var mi := MeshInstance3D.new()
	var ball := SphereMesh.new()
	ball.radius = 0.6  # larger than in the Spartan's view: seen from far overhead
	ball.height = 1.2
	mi.mesh = ball
	mi.material_override = _mat(Color(1.0, 0.55, 0.05), 3.0)
	mi.position = Vector3(at.x, _gy(at.x, at.z) + 2.0, at.z)
	add_child(mi)
	_fireballs[int(ev.get("a", 0))] = {"node": mi, "v": Vector3(d.x * cos(pitch) * speed, sin(pitch) * speed, d.y * cos(pitch) * speed), "left": 4.0}

func _fly_fireballs(dt: float) -> void:
	for id in _fireballs.keys():
		var f: Dictionary = _fireballs[id]
		f.v.y -= float(f.get("g", 2.0)) * dt  # weapons.h kFireShot
		f.node.position += f.v * dt
		if f.has("bolt"):
			f.node.look_at(f.node.position + f.v)
		f.left -= dt
		if f.left <= 0:  # its landing went unheard
			f.node.queue_free()
			_fireballs.erase(id)

func _javelin(from: Vector3, ev: Dictionary) -> void:
	var dir := Vector3(float(ev.get("dx", ev.get("dir_x", 1.0))), 0, float(ev.get("dy", ev.get("dir_y", 0.0))))
	if dir.length() < 0.01:
		return
	dir = dir.normalized()
	var length := float(ev.get("value", 3000)) / 100.0
	var mi := MeshInstance3D.new()
	var b := BoxMesh.new(); b.size = Vector3(0.08, 0.08, length)
	mi.mesh = b
	var m := _mat(Color(1, 0.9, 0.6), 3.0)
	m.transparency = BaseMaterial3D.TRANSPARENCY_ALPHA
	mi.material_override = m
	mi.position = from + dir * (length * 0.5)
	mi.look_at_from_position(mi.position, mi.position + dir, Vector3.UP)
	add_child(mi)
	var t := create_tween()
	t.tween_property(m, "albedo_color:a", 0.0, 0.25)
	t.tween_callback(mi.queue_free)

# ---- frame update ----------------------------------------------------------------------

## Watch-fires and the forge's fire (fire_fx.gd): whoever is at one turns to it and works at it.
func _tend_fires(dt: float) -> void:
	for e: Dictionary in _tenders:
		e["tending"] = false
	_tenders.clear()
	var rows: Array = net.render_world.get("objectives", []) if net != null else []
	var forges := ents.values().filter(func(e: Dictionary) -> bool: return e.group == "sawmill" and int(e.kind) == 11)
	var wanted := false  # sorting out who is who is only worth it while a fire is being worked
	for o in rows:
		if int(o[1]) == 6 and _trade_marks.has("obj%d" % int(o[0])):
			wanted = wanted or _fire_fx.wanted(_trade_marks["obj%d" % int(o[0])], o)
	for e: Dictionary in forges:
		wanted = wanted or _fire_fx.forge_wanted(e.node, e.get("burning", false))
	var crew := []
	var bearers := []
	if wanted:
		_gather_crews(crew, bearers)
	for o in rows:
		if int(o[1]) != 6:
			continue
		var mark = _trade_marks.get("obj%d" % int(o[0]))
		if mark == null:
			continue
		for c: Dictionary in _fire_fx.beacon(mark, o, crew, dt):
			var to: Vector3 = (mark as Node3D).position - (c.node as Node3D).position
			c.e.heading = atan2(to.z, to.x)
			c.e["tending"] = true
			_tenders.append(c.e)
	for e: Dictionary in forges:
		_fire_fx.forge(e.node, e.get("burning", false), bearers, dt)


## Those who could be lighting or dousing (`crew`), and Corinth's porters, who carry the forge its fire.
func _gather_crews(crew: Array, bearers: Array) -> void:
	for e in ents.values():
		if e.group == "unit":
			if not int(e.kind) in [4, 7]:
				crew.append({"node": e.node, "theban": _side_of(e) == Net.FACTION_THEBES and int(e.get("owner", 0)) != Models.MERCHANT_PLAYER, "e": e})
			elif int(e.get("owner", 0)) == Models.MERCHANT_PLAYER:
				bearers.append(e.node)
		elif e.group == "hero" and e.node.visible:
			crew.append({"node": e.node, "theban": false, "e": e})


func _process(dt: float) -> void:
	if cam == null:
		return
	_pan(dt)
	_apply_camera()
	_fly_fireballs(dt)
	if lost_map != null and net != null:
		lost_map.only_owner = net.me_player
		# Top right for the cities (their panels are on the left), top left for the Merchants (their counter is on the right).
		var at_left: bool = int(net.me_faction) == Net.FACTION_MERCHANTS
		lost_map.position = Vector2(12.0 if at_left else get_viewport().get_visible_rect().size.x - MazeMapHud.PX - 24.0, 90.0)
		lost_map.update_map(net.world)
	_tend_fires(dt)
	var k := 1.0 - exp(-60.0 * dt)  # Net.render_world is already interpolated
	var standing := 0 if (athens or side_panel != null) else clampi(int(me().get("doctrine", 0)), 0, 5)
	for id in ents:
		var e = ents[id]
		var n: Node3D = e.node
		# (Writing a node's place, even the same one, has the engine redo everything under it: not for one standing still.)
		if not n.position.is_equal_approx(e.target):
			n.position = n.position.lerp(e.target, k)
		if e.group == "unit" or e.group == "hero":
			var yaw := _yaw_for(e.heading)
			if absf(angle_difference(n.rotation.y, yaw)) > 0.001:
				n.rotation.y = lerp_angle(n.rotation.y, yaw, 1.0 - exp(-12.0 * dt))
		if e.group == "unit" or e.group == "hero":
			UnitMotion.drive(e, dt, int(e.order), int(e.hp), e.get("tending", false) or (int(e.kind) == 4 and e.get("busy", false) and UnitMotion.at_work(n, _work_sites)))
		e.ring.visible = selected.has(id) or (e.group == "field" and selected_field == id) or (e.group == "sawmill" and int(inspected.get("id", 0)) == id)
		if e.group == "unit" and e.own:
			_doctrine_mark(e, standing)
		e.bar.visible = e.damaged or selected.has(id) or e.get("building", false) or (e.group == "node" and int(e.get("arc_prog", 0)) > 0)
	_update_build_ghost()
	_update_rally_flag()
	if hud and hud.minimap:
		hud.minimap.view = self

# A coloured ring under every one of our units while a doctrine holds, so it can be seen working on the field.
const DOCTRINE_COLORS := [Color.WHITE, Color(1.0, 0.72, 0.2), Color(1.0, 0.4, 0.15), Color(0.25, 0.95, 0.75), Color(0.95, 0.95, 1.0), Color(0.75, 0.45, 1.0)]
var _doctrine_mats := {}

func _doctrine_mark(e: Dictionary, id: int) -> void:
	var mark: MeshInstance3D = e.get("doctrine_mark")
	if id == 0:
		if mark != null:
			mark.visible = false
		return
	if mark == null:
		mark = MeshInstance3D.new()
		var torus := TorusMesh.new()
		torus.inner_radius = e.radius * 1.15
		torus.outer_radius = e.radius * 1.5
		torus.rings = 12
		torus.ring_segments = 4
		mark.mesh = torus
		mark.position.y = 0.08
		mark.cast_shadow = GeometryInstance3D.SHADOW_CASTING_SETTING_OFF
		e.node.add_child(mark)
		e["doctrine_mark"] = mark
	if not _doctrine_mats.has(id):
		var mat := StandardMaterial3D.new()
		mat.shading_mode = BaseMaterial3D.SHADING_MODE_UNSHADED
		mat.albedo_color = DOCTRINE_COLORS[id]
		_doctrine_mats[id] = mat
	mark.material_override = _doctrine_mats[id]
	mark.visible = true

func _pan(dt: float) -> void:
	if UiKit.covered(get_tree()):
		drag_active = false  # the release goes to the panel: no selection box is left hanging
		return
	# Arrow keys and screen edges pan. A and S are commands (attack-move, stop),
	# so WASD is not used for the camera; hold Ctrl to pan with WASD anyway.
	var dir := Vector2.ZERO
	var ctrl := Input.is_key_pressed(KEY_CTRL)
	if Input.is_key_pressed(KEY_UP) or (ctrl and Input.is_key_pressed(KEY_W)): dir.y -= 1
	if Input.is_key_pressed(KEY_DOWN) or (ctrl and Input.is_key_pressed(KEY_S)): dir.y += 1
	if Input.is_key_pressed(KEY_LEFT) or (ctrl and Input.is_key_pressed(KEY_A)): dir.x -= 1
	if Input.is_key_pressed(KEY_RIGHT) or (ctrl and Input.is_key_pressed(KEY_D)): dir.x += 1
	var vp := get_viewport()
	if vp and Settings.edge_scroll and DisplayServer.window_is_focused() and not drag_active:
		var mp := vp.get_mouse_position()
		var sz := vp.get_visible_rect().size
		if mp.x >= 0 and mp.y >= 0 and mp.x <= sz.x and mp.y <= sz.y:
			if mp.x < 6: dir.x -= 1
			if mp.x > sz.x - 6: dir.x += 1
			if mp.y < 6: dir.y -= 1
			if mp.y > sz.y - 6: dir.y += 1
	if dir != Vector2.ZERO:
		focus += Vector3(dir.x, 0, dir.y).normalized() * zoom * 0.9 * Settings.pan_speed * dt
		focus.x = clampf(focus.x, 0, map_size.x)
		focus.z = clampf(focus.z, 0, map_size.y)

func _apply_camera() -> void:
	var back := Vector3(0, -sin(PITCH), cos(PITCH)) * zoom   # behind and above
	cam.position = focus + back
	cam.near = maxf(0.05, zoom * 0.05)  # depth is precise where the near plane allows: far out, the sea showed through the land in stripes
	cam.look_at(focus, Vector3.UP)

func focus_on(world: Vector2) -> void:
	focus = Vector3(clampf(world.x, 0, map_size.x), 0, clampf(world.y, 0, map_size.y))

# ---- queries used by the HUD ----------------------------------------------------------

## Every watch-fire, while all of them burn (only Thebes score until one is put out); else none.
func minimap_fires() -> Array:
	var out := []
	var total := 0
	for o in _world.get("objectives", []):
		if int(o[1]) == 6:
			total += 1
			if int(o[5]) == 1:
				out.append(Vector2(float(o[2]), float(o[3])))
	return out if total > 0 and out.size() == total else []

## Mines with a raw ore waiting to be picked up.
func minimap_ore() -> Array:
	var out := []
	for e in ents.values():
		if e.group == "node" and e.get("ore", false):
			out.append(Vector2(e.node.position.x, e.node.position.z))
	return out

func minimap_nodes() -> Array:
	return _positions("node", false, false)

func minimap_fields() -> Array:
	return _positions("field", true, true)

func minimap_units(own_only: bool) -> Array:
	return _positions("unit", own_only, true)

## [position, colour, is a building] for every unit and field that is not ours, for seats that see the whole map.
func minimap_others() -> Array:
	var out := []
	if side_panel == null:
		return out
	for id in ents:
		var e = ents[id]
		if not e.own and e.group in ["unit", "field", "sawmill"] and _on_map(e.target):
			out.append([Vector2(e.target.x, e.target.z), (e["color"] as Color).lightened(0.25), e.group != "unit"])
	return out

## Every trader and caravan (unit kind 7), whoever owns it.
func minimap_traders() -> Array:
	var out := []
	for id in ents:
		var e = ents[id]
		if e.group == "unit" and int(e.kind) == 7 and _on_map(e.target):
			out.append(Vector2(e.target.x, e.target.z))
	return out

func minimap_enemies() -> Array:
	var out := _positions("hero", false, false)
	out.append_array(_positions("standard", false, false))
	for o in _world.get("objectives", []):  # planted Standards out of sight: everyone is told where they stand
		if int(o[1]) == 33 and int(o[5]) == 1 and not _standard_in_sight(Vector2(float(o[2]), float(o[3]))):
			out.append(Vector2(float(o[2]), float(o[3])))
	return out

func _standard_in_sight(at: Vector2) -> bool:
	for p in _positions("standard", false, false):
		if (p as Vector2).distance_to(at) < 1.0:
			return true
	return false


func _positions(group: String, own_only: bool, own_value: bool) -> Array:
	var out := []
	for id in ents:
		var e = ents[id]
		if e.group == group and (not own_only or e.own == own_value) and _on_map(e.target):
			out.append(Vector2(e.target.x, e.target.z))
	return out

## The Labyrinth lies far east of the map: what is down there has no place on the minimap, nor anywhere to look at.
func _on_map(at: Vector3) -> bool:
	return at.x < map_size.x

func camera_footprint() -> PackedVector2Array:
	var poly := PackedVector2Array()
	if cam == null:
		return poly
	var sz := get_viewport().get_visible_rect().size
	for c in [Vector2(0, 0), Vector2(sz.x, 0), Vector2(sz.x, sz.y), Vector2(0, sz.y)]:
		var g = ground_point(c)
		if g == null:
			return PackedVector2Array()
		poly.append(Vector2(clampf(g.x, 0, map_size.x), clampf(g.z, 0, map_size.y)))
	return poly

func selection_counts() -> Dictionary:
	var d := {}
	for id in selected:
		if ents.has(id):
			var k: int = ents[id].kind
			d[k] = d.get(k, 0) + 1
	return d

## The building that raises this troop kind: the selected one if it can, else the first of yours that can (tiered economy).
## A mine's, Sawmill's or Farm's name, and the Workers it has of the three it can use.
func job_name(id: int) -> String:
	var e = ents[id]
	return "Mine" if e.group == "node" else building_name(int(e.kind))

func job_hands(id: int) -> int:
	return int(ents[id].get("hands", 0)) if ents[id].group == "node" else int(ents[id].queued)

func full_text(id: int) -> String:
	return "%s is full (%d/%d)" % [job_name(id), WORKER_ROOM, WORKER_ROOM]

## The building that raises a troop in the tiered economy (the other half of MAKES, per seat).
func raised_at(kind: int) -> int:
	if athens:
		return 8 if kind in [9, 3] else 2
	return 5 if kind in [2, 5] else (6 if kind in [3, 6, 10] else 2)

## A building's name as this seat knows it, capitalised for the start of a label.
func building_name(bk: int) -> String:
	var n: String = (ATHENS_NAMES if athens else BUILD_NAMES).get(bk, "building")
	return n.left(1).to_upper() + n.substr(1)

func field_for(kind: int) -> Dictionary:
	if not is_tiered():
		return active_field()
	var best := 0
	for id in ents:
		var e = ents[id]
		if e.group != "field" or not e.own or e.get("building", false) or not ((MAKES.get(int(e.kind), []) as Array).has(kind) or (athens and int(e.kind) == 2 and kind in [5, 12])):
			continue
		if id == selected_field:
			best = id
			break
		if best == 0:
			best = id
	if best == 0:
		return {}
	var e2 = ents[best]
	return {"id": best, "queued": e2.queued, "progress": e2.progress, "hp": e2.hp, "building": false, "bk": int(e2.kind), "stock": int(e2.get("stock", 0))}

func active_field() -> Dictionary:
	var id := selected_field
	if id == 0 or not ents.has(id):
		id = 0
		for i in ents:
			if ents[i].group == "field" and ents[i].own and not ents[i].get("building", false):
				id = i
				break
	if id == 0:
		return {}
	var e = ents[id]
	return {"id": id, "queued": e.queued, "progress": e.progress, "hp": e.hp, "building": e.get("building", false), "bk": int(e.kind)}

# ---- picking and selection --------------------------------------------------------------

func ground_point(screen: Vector2):
	var from := cam.project_ray_origin(screen)
	var d := cam.project_ray_normal(screen)
	if map_view != null and map_view.has_method("ground_point_from_ray"):
		var hit = map_view.ground_point_from_ray(from, d)  # where the ground drawn is, hills and all
		if hit != null and hit.y > 0.0:
			return hit
	if absf(d.y) < 1e-4:
		return null
	var t := -from.y / d.y
	if t < 0:
		return null
	return from + d * t

func drag_rect() -> Rect2:
	return Rect2(drag_from, drag_to - drag_from).abs()

func _own_units() -> Array:
	var out := []
	for id in ents:
		if ents[id].group == "unit" and ents[id].own:
			out.append(id)
	return out

## Workers and Traders of ours with nothing to do (Corinth's are its chariots; a watcher has none).
func idle_hands() -> Array:
	if side_panel != null and not is_merchants():
		return []
	var out := _own_units().filter(func(id): return ents[id].get("idle", false))
	out.sort()
	return out

var _last_idle := 0

## "." goes round the idle ones: select the next and look at it.
func select_next_idle() -> void:
	var idle := idle_hands()
	if idle.is_empty():
		hud.toast("No chariot is idle" if is_merchants() else "No Worker or Trader is idle")
		return
	var next: int = idle[0]
	for id in idle:
		if id > _last_idle:
			next = id
			break
	_last_idle = next
	selected.clear()
	selected_field = 0
	inspected = {}
	selected[next] = true
	focus_on(Vector2(ents[next].target.x, ents[next].target.z + zoom * 0.3))

func select_all_own() -> void:
	selected.clear()
	selected_field = 0
	for id in _own_units():
		selected[id] = true

func _pick_at(screen: Vector2) -> int:
	var g = ground_point(screen)
	if g == null:
		return 0
	var best := 0
	var best_d := 1e9
	for id in ents:
		var e = ents[id]
		if not e.own or not (e.group == "unit" or e.group == "field"):
			continue
		var reach: float = e.radius + (0.6 if e.group == "unit" else 0.0)
		var d := Vector2(e.node.position.x - g.x, e.node.position.z - g.z).length()
		if d < reach and d < best_d:
			best = id
			best_d = d
	return best

# Each city answers in its own voice: Thebes with drums, Athens with a lyre.
func _voice(what: String) -> void:
	if side_panel == null:
		Sfx.play("%s_%s" % ["athens" if athens else "thebes", what], null, -6.0)

## Double-click: every unit of that kind of ours that is on screen.
func _select_kind(screen: Vector2) -> void:
	var id := _pick_at(screen)
	if id == 0 or ents[id].group != "unit":
		_click_select(screen, false)
		return
	selected.clear()
	selected_field = 0
	for other in _own_units():
		if int(ents[other].kind) == int(ents[id].kind) and cam.is_position_in_frustum(ents[other].node.position):
			selected[other] = true

## Where the clicked thing stands, or null once it is gone or no longer what is selected.
func inspected_at():
	if inspected.is_empty():
		return null
	if not inspected.has("id"):
		return inspected.at
	var id: int = inspected.id
	if not ents.has(id) or (ents[id].group == "unit" and ents[id].own and (selected.size() != 1 or not selected.has(id))):
		return null
	return ents[id].node.position

const PLACES := {2: "home", 4: "sawmill", 7: "farm", 8: "workshop", 10: "craftsman", 11: "forge", 12: "library"}  # building kinds with a trade choice of their own

## The thing under the cursor that is not one of ours to select: a yard, a rival's building, the Spartan, the port
## or the Exchange. Empty when there is nothing there.
func _pick_place(screen: Vector2) -> Dictionary:
	var g = ground_point(screen)
	if g == null:
		return {}
	var at := Vector2(g.x, g.z)
	var best := {}
	var best_d := 1e9
	for id in ents:
		var e = ents[id]
		var what := ""
		var reach := 3.2
		if e.group == "hero" and e.node.visible:
			what = "spartan"
			reach = 1.6
		elif side_panel == null and e.group == "unit" and not e.own and int(e.kind) in [8, 11] and int(e.get("owner", -1)) == Models.MERCHANT_PLAYER:
			what = "blade"  # one of Corinth's, who can be paid to change sides
			reach = 1.6
		elif e.group in ["field", "sawmill"] and PLACES.has(int(e.kind)):
			if e.own:
				what = PLACES[int(e.kind)]
			elif int(e.kind) in [4, 7, 8, 10] or (int(e.kind) == 11 and is_merchants()):
				what = "their_" + str(PLACES[int(e.kind)])
		elif e.group == "node" and side_panel == null and not athens:
			what = "mine"
			reach = 4.0
		var d := Vector2(e.node.position.x, e.node.position.z).distance_to(at)
		if what != "" and d < reach and d < best_d:
			best = {"what": what, "id": id}
			best_d = d
	if not best.is_empty():
		return best
	for r in _world.get("shrines", []):
		var s := Vector2(float(r[1]), float(r[2]))
		if s.distance_to(at) <= 4.0:
			return {"what": "shrine", "at": Vector3(s.x, _gy(s.x, s.y), s.y), "god": int(r[5])}
	for o in _world.get("objectives", []):
		var s := Vector2(float(o[2]), float(o[3]))
		if int(o[1]) == Scenery.KIND and int(o[5]) != Scenery.VILLAGE and s.distance_to(at) <= (Scenery.TOWER_M if int(o[5]) == Scenery.TOWER else Scenery.MOUTH_M if int(o[5]) == Scenery.MOUTH else Scenery.RUIN_M):
			return {"what": "scenery", "at": Vector3(s.x, _gy(s.x, s.y), s.y), "kind": int(o[5])}
	for h in Scenery.houses(map_view):
		if h.distance_to(at) <= Scenery.DOOR_M:
			return {"what": "scenery", "at": Vector3(h.x, _gy(h.x, h.y), h.y), "kind": Scenery.VILLAGE}
	for f in map_view.features:
		var tile: float = map_view.tile_size
		var gap := Vector2(float(f.get("x", 0)) + 0.5, float(f.get("y", 0)) + 0.5) * tile
		if str(f.get("type", "")) == "chokepoint" and gap.distance_to(at) <= Scenery.GATE_M:
			return {"what": "scenery", "at": Vector3(gap.x, _gy(gap.x, gap.y), gap.y), "kind": Scenery.GATE}
	for o in _world.get("objectives", []):
		var s := Vector2(float(o[2]), float(o[3]))
		if int(o[1]) in [3, 6] and s.distance_to(at) <= (2.5 if int(o[1]) == 3 else 5.0):
			return {"what": "stone" if int(o[1]) == 3 else "beacon", "at": Vector3(s.x, _gy(s.x, s.y), s.y), "order": int(o[4]), "answer": int(o[6]) >> 1}
	for spot in [["port", _world.get("port", null), 12.0], ["exchange", _world.get("shop", null), 8.0]]:
		if spot[1] is Dictionary:
			var p := Vector2(float(spot[1].get("x", 0)), float(spot[1].get("y", 0)))
			var docked: bool = spot[0] == "port" and _trade_marks.has("port") and Landmarks.on_dock(_trade_marks["port"], at)
			if p.distance_to(at) <= float(spot[2]) or docked:
				return {"what": spot[0], "at": Vector3(p.x, _gy(p.x, p.y), p.y)}
	return {}

func _select_box(r: Rect2, additive: bool) -> void:
	inspected = {}
	if not additive:
		selected.clear()
	var found := false
	for id in _own_units():
		var p := cam.unproject_position(ents[id].node.position + Vector3(0, 0.8, 0))
		if r.has_point(p):
			selected[id] = true
			found = true
	if found:
		selected_field = 0
		_voice("select")

func _click_select(screen: Vector2, additive: bool) -> void:
	var id := _pick_at(screen)
	var errand := selected.keys()  # who was in hand when a place was clicked
	inspected = {}
	if id == 0:
		if not additive:
			selected.clear()
			selected_field = 0
			inspected = _pick_place(screen)
			if not inspected.is_empty():
				inspected["units"] = errand
		return
	var e = ents[id]
	if e.group == "field":
		selected.clear()
		selected_field = id
		if PLACES.has(int(e.kind)):
			inspected = {"what": PLACES[int(e.kind)], "id": id, "units": errand}
	else:
		if not additive:
			selected.clear()
		selected_field = 0
		selected[id] = true
		if int(e.kind) in [7, 8, 11]:
			inspected = {"what": "trader" if int(e.kind) == 7 else "guard", "id": id}
		_voice("select")

func _unhandled_input(ev: InputEvent) -> void:
	if cam == null:
		return
	if UiKit.covered(get_tree()):  # only Esc, which closes the help
		if ev is InputEventKey and ev.pressed and not ev.echo and ev.keycode == KEY_ESCAPE and help_overlay.is_open():
			help_overlay.close()
		return
	if side_panel != null and ev is InputEventKey and ev.pressed and not ev.echo and not ev.ctrl_pressed and side_panel.key(ev.keycode):  # (Ctrl+WASD pans)
		return
	if side_panel != null and ev is InputEventMouseButton and ev.pressed and ev.button_index == MOUSE_BUTTON_LEFT and side_panel.consume_click(ev.position):
		return
	if side_panel != null and ev is InputEventMouseButton and ev.pressed and ev.button_index == MOUSE_BUTTON_RIGHT and side_panel.has_method("consume_right_click") and side_panel.consume_right_click(ev.position):
		return
	if ev is InputEventKey and ev.pressed and not ev.echo and ev.keycode == KEY_ESCAPE:
		# Esc: close help, else cancel what is active, else open help
		if build_mode or attack_armed or defend_armed or not selected.is_empty() or selected_field != 0 or not inspected.is_empty():
			cancel_build()
			attack_armed = false
			defend_armed = false
			selected.clear()
			selected_field = 0
			inspected = {}
		else:
			help_overlay.open()
			if is_instance_valid(intro_banner):
				intro_banner.dismiss()
		return
	if ev is InputEventMouseMotion or ev is InputEventMouseButton:
		_mouse = ev.position
	if ev is InputEventMouseButton:
		var mb: InputEventMouseButton = ev
		if mb.button_index == MOUSE_BUTTON_WHEEL_UP and mb.pressed:
			zoom = clampf(zoom * 0.9, 14.0, 640.0)
		elif mb.button_index == MOUSE_BUTTON_WHEEL_DOWN and mb.pressed:
			zoom = clampf(zoom * 1.1, 18.0, 640.0)
		elif mb.button_index == MOUSE_BUTTON_LEFT and build_mode:
			if mb.pressed:
				_update_build_ghost()
				confirm_build(mb.shift_pressed)
		elif mb.button_index == MOUSE_BUTTON_LEFT:
			if mb.pressed:
				_double_click = mb.double_click
				drag_active = true
				drag_from = mb.position
				drag_to = mb.position
			elif drag_active:
				drag_active = false
				drag_to = mb.position  # the release position is authoritative (a fast drag may have no motion event in between)
				var r := drag_rect()
				if defend_armed and r.size.length() < 6:
					defend_at(mb.position)
					defend_armed = false
				elif attack_armed and r.size.length() < 6:
					issue_at(mb.position, "attack_move")
					attack_armed = false
					defend_armed = false
				elif r.size.length() < 6:
					if _double_click:
						_select_kind(mb.position)
					else:
						_click_select(mb.position, mb.shift_pressed)
				else:
					_select_box(r, mb.shift_pressed)
		elif mb.button_index == MOUSE_BUTTON_RIGHT and mb.pressed:
			if build_mode:
				cancel_build()
			elif attack_armed or defend_armed:
				attack_armed = false
				defend_armed = false
			elif not escort_at(mb.position):
				issue_at(mb.position, "move", mb.shift_pressed)
	elif ev is InputEventMouseMotion and drag_active:
		drag_to = ev.position
	elif ev is InputEventKey and ev.pressed and not ev.echo and not ev.ctrl_pressed:
		# The Merchants and spectators have no town: only the keys that command a guard or move the eye.
		if side_panel != null and not (ev.keycode in [KEY_A, KEY_S, KEY_E, KEY_D, KEY_F, KEY_SPACE] or (ev.keycode == KEY_PERIOD and is_merchants())):
			return
		match ev.keycode:
			KEY_A: arm_attack()
			KEY_S: command("stop", Vector2.ZERO)
			KEY_E: hold_position()
			KEY_D: arm_defend()
			KEY_DELETE, KEY_BACKSPACE: disband()
			KEY_F: select_all_own()
			KEY_PERIOD: select_next_idle()
			KEY_SPACE:
				if Time.get_ticks_msec() - raid_ms < 30000:
					focus_on(raid_at)
			KEY_B: start_build(2)
			KEY_V: start_build(7 if athens else 4)
			KEY_N: start_build(8 if athens else 5)
			KEY_M: start_build(10 if athens else 6)
			KEY_Y when not athens and side_panel == null: start_build(11)
			KEY_K: start_build(9)
			KEY_U: start_build(3)
			KEY_L: start_build(12)
			KEY_W when not ev.ctrl_pressed: start_build(13)
			KEY_ESCAPE:
				cancel_build()
				attack_armed = false
				defend_armed = false
				selected.clear()
				selected_field = 0
			KEY_1: sow(4 if athens else 1)   # Athens: 1 Worker, 2 Trader, 3 Slinger, 4 Pikeman (UnitKind Hoplite), 6 Priest
			KEY_2: sow(7 if athens else 2)
			KEY_3: sow(5 if athens else 3)
			KEY_4: sow(9 if athens else 4)
			KEY_5: sow(3 if athens else 5)
			KEY_6: sow(12 if athens else 6)
			KEY_7: sow(7)
			KEY_8:
				if not athens: sow(10)
			KEY_G: send_to_shop()
			KEY_Z: _athens_key(1) if athens else _library_key(doctrine.bind(1))
			KEY_X: _athens_key(2) if athens else _library_key(doctrine.bind(2))
			KEY_C: _library_key(stratagem.bind(3) if athens else doctrine.bind(3))
			KEY_T:
				if not athens: _library_key(doctrine.bind(4))
			KEY_R:
				if not athens: _library_key(doctrine.bind(5))
			KEY_H: send_to_workshop()
			KEY_Y:
				if athens: market_policy()
			KEY_J:
				if not athens: rations_policy()
			KEY_O: sign_pact()
			KEY_I: hire_guard(ev.shift_pressed)
			KEY_P: make_offering()
			KEY_Q: ask_fire()

# ---- shop -------------------------------------------------------------------------------

func shop_pos() -> Vector2:
	var shop = _world.get("shop", null)
	if shop is Dictionary:
		return Vector2(float(shop.get("x", 0)), float(shop.get("y", 0)))
	return Vector2(-1e9, -1e9)

func unit_near_shop() -> bool:
	var sp := shop_pos()
	for id in ents:
		var e = ents[id]
		if e.own and e.group == "unit" and Vector2(e.target.x, e.target.z).distance_to(sp) <= 8.0:
			return true
	return false

## Whether our Traders sell Athenian Grain at the port or bring it home to feed the army.
func rations_policy() -> void:
	if net != null and not athens and is_scarce():
		net.send_command({"t": "cmd", "type": "trade", "act": 23 if int(match_state().get("rations", 0)) == 1 else 24})

## Z and X for Athens: the two prices of Arms while a Workshop is picked, else the Library's first two stratagems.
func _athens_key(n: int) -> void:
	if str(inspected.get("what", "")) == "workshop":
		arms_policy(n)
	else:
		_library_key(stratagem.bind(n))

## An Athenian stratagem (1 Megarian Decree, 2 Public Porters, 3 Arms Convoy); the server checks the rest.
## Thebes ask Corinth for the sacred fire (again takes it back), with the cracked forge picked.
func ask_fire() -> void:
	if athens or net == null or side_panel != null or inspected.get("what", "") != "forge":
		return
	net.send_command({"t": "cmd", "type": "trade", "act": 36})

func stratagem(id: int) -> void:
	if not athens or net == null:
		return
	_doctrine_at = Time.get_ticks_msec()
	net.send_command({"t": "cmd", "type": "trade", "act": 5 + id})

## The city's own orders are given at its Library: a key for one works while the Library is picked, like a troop key at
## its building.
func _library_key(order: Callable) -> void:
	if not is_scarce() or str(inspected.get("what", "")) == "library":
		order.call()
	elif count_own(12) == 0:
		hud.toast("That is done at a Library: click a Worker and build one (L).")
	else:
		hud.toast("Click your Library first.")

## Athens: whether our own Grain goes to the forge or to market.
func market_policy() -> void:
	if net != null and athens and is_scarce():
		net.send_command({"t": "cmd", "type": "trade", "act": 27 if int(match_state().get("market_first", 0)) == 1 else 28})

## Sign the pact on offer between the two cities.
var _doctrine_at := -10000  # when a doctrine was last asked for (ms), so that a refusal can say what stands in the way
var _signed_at := -10000  # when O was last pressed (ms), so that a refusal can say why nothing was signed
var _hired_at := -10000  # when I was last pressed (ms), so that a refusal can say what was full

## Why a city cannot hire a blade from the Merchants now, "" if it can (the key, the button and the menu all say this).
func hire_why(knife := false) -> String:
	if _at_war(Net.FACTION_MERCHANTS):
		return "Corinth is your enemy: nobody there will hire on with you."
	var have := 0
	for id in ents:
		var e = ents[id]
		if e.own and e.group == "unit" and int(e.kind) in [8, 11]:
			have += 1
	if have >= ContextMenuScript.MAX_HIRED:
		return "Your city already keeps two hired blades."
	var cost: int = ContextMenuScript.KNIFE_COST if knife else ContextMenuScript.HIRE_COST
	if int(me().get("bronze", 0)) < cost:
		return "A %s costs %d Silver, you have %d." % ["cutthroat" if knife else "mercenary", cost, int(me().get("bronze", 0))]
	return ""

## A city hires one of the Merchants' guards: its own to command, outside the population cap.
func hire_guard(knife := false) -> void:
	if net != null and is_scarce() and side_panel == null and int(net.me_faction) != Net.FACTION_MERCHANTS:
		var why := hire_why(knife)
		if why != "":
			hud.toast(why)
			return
		_hired_at = Time.get_ticks_msec()
		var cmd := {"t": "cmd", "type": "trade", "act": 33}
		if knife:
			cmd["a"] = 1
		net.send_command(cmd)

## A city pays one of the Merchants' own blades to change sides.
func poach(id: int) -> void:
	if net != null:
		_hired_at = Time.get_ticks_msec()
		net.send_command({"t": "cmd", "type": "trade", "act": 35, "a": id})

var _job_sent := 0             # the mine, Sawmill or Farm Workers were last sent to,
var _job_sent_at := -10000     # and when (ms)
var _offered_at := -10000      # when P was last pressed (ms), so that a refusal can say what Delphi wants
var delphi_rests_until := 0    # ms: when Delphi will take another of our offerings

## Late Silver and the other city's goods, given for Kleos (docs/features/offering.md).
func make_offering() -> void:
	if net != null and is_scarce() and side_panel == null:
		_offered_at = Time.get_ticks_msec()
		net.send_command({"t": "cmd", "type": "trade", "act": 34})

## What an offering costs this city, in words.
func offering_price() -> String:
	return "25 Silver + %s" % ("3 timber" if athens else "4 Arms")

## Why O would sign nothing now, "" if there is a pact to sign.
func pact_why() -> String:
	var m := match_state()
	var bits := int(m.get("pact", 0))
	if bits & 3 == 0:
		return "No pact is on offer: the next comes in %d s." % int(m.get("pact_left", 0))
	if bits & 3 != 1:
		return "The pact is already under way."
	if bits & (16 if athens else 8):
		return "Already signed: waiting for %s." % ("Thebes" if athens else "Athens")
	if int(m.get("arms_policy", 0)) == 2:
		return "No pacts between enemies (` Relations)."
	return ""

func sign_pact() -> void:
	if net != null and is_scarce() and side_panel == null:
		_signed_at = Time.get_ticks_msec()
		net.send_command({"t": "cmd", "type": "trade", "act": 31})

## Take the loan Corinth offers, or pay off what is owed.
func answer_loan() -> void:
	if net != null and is_scarce() and side_panel == null:
		net.send_command({"t": "cmd", "type": "trade", "act": 37})

func send_to_shop() -> void:
	if net == null or shop_pos().x < -1e8:
		return
	if selected.is_empty():
		hud.toast("Select a unit first")
		return
	command("move", shop_pos())
	_order_flash(Vector3(shop_pos().x, _gy(shop_pos().x, shop_pos().y), shop_pos().y), OrderFlash.WORK)

## Sends the selection to Athens' workshop, where a unit standing by buys Arms (both strategy seats share sight).
func send_to_workshop() -> void:
	if net == null or athens:
		return
	if selected.is_empty():
		hud.toast("Select a unit first")
		return
	if int(match_state().get("arms_policy", 0)) == 2:  # Athens refuses: smuggled through the Exchange
		send_to_shop()
		return
	for id in ents:
		var e = ents[id]
		if e.group == "field" and int(e.kind) == 8 and not e.own:
			command("move", Vector2(e.target.x + 3.0, e.target.z))
			_order_flash(e.node.position, OrderFlash.WORK)
			return
	hud.toast("No Athenian workshop stands")

func buy(item: int) -> void:
	if net != null:
		net.send_command({"t": "cmd", "type": "buy", "item": item})

# ---- commands -------------------------------------------------------------------------

## The picked soldiers (not Workers or Traders): the ones who take Hold and Defend.
func picked_fighters() -> Array:
	return selected.keys().filter(func(id): return ents.has(id) and ents[id].group == "unit" and not int(ents[id].kind) in [4, 7])

func arm_attack() -> void:
	defend_armed = false
	attack_armed = true

func arm_defend() -> void:
	if picked_fighters().is_empty():
		return
	attack_armed = false
	defend_armed = true

func hold_position() -> void:
	var ids := picked_fighters()
	if ids.is_empty() or net == null:
		return
	_voice("order")
	_send_to_units({"t": "cmd", "type": "hold"}, ids)

## Soldiers go to the clicked spot and guard around it.
func defend_at(screen: Vector2) -> void:
	var g = ground_point(screen)
	if g != null:
		defend(Vector2(g.x, g.z))

func defend(spot: Vector2) -> void:
	var ids := picked_fighters()
	if ids.is_empty() or net == null:
		return
	_voice("order")
	_send_to_units({"t": "cmd", "type": "defend", "x": spot.x, "y": spot.y}, ids)
	var at := Vector3(spot.x, _gy(spot.x, spot.y), spot.y)
	_order_flash(at, OrderFlash.WORK)
	_burst(Vector3(spot.x, 0, spot.y), Color(0.5, 0.75, 1.0), 0.8)

## Where the work is, if Workers are picked and the click is on a job for them. Else null.
func job_at(screen: Vector2) -> Variant:
	return _spot_under(screen, _job_spots())

## The place to trade at, if Traders are picked and the click is on one. Else null.
func stop_at(screen: Vector2) -> Variant:
	return _spot_under(screen, _stop_spots())

## Jobs for the picked Workers (none if none are picked): a mine (Thebes), one of our Sawmills or Farms, or a building
## of ours still going up.
func _job_spots(anyone := false) -> Array:
	var spots := []
	if not anyone and not _picked(4):
		return spots
	for id in ents:
		var e = ents[id]
		var site: bool = e.own and e.group in ["field", "sawmill"] and (e.get("building", false) or int(e.kind) in [4, 7, 10, 11])
		if site or (e.group == "node" and not athens):
			spots.append(e.node.position)
	return spots

## Places for the picked Traders: a post, the port, the Exchange, the Farms, forges and Sawmills that trade with this
## city, or home (Thebes, for Grain to eat).
func _stop_spots() -> Array:
	var spots := []
	if not _picked(7):
		return spots
	for o in _world.get("objectives", []):
		if int(o[1]) == 4:
			spots.append(Vector3(float(o[2]), _gy(float(o[2]), float(o[3])), float(o[3])))
	for r in _world.get("shrines", []):
		spots.append(Vector3(float(r[1]), _gy(float(r[1]), float(r[2])), float(r[2])))
	for key in ["port", "shop"]:
		var p = _world.get(key, null)
		if p is Dictionary:
			spots.append(Vector3(float(p.x), _gy(float(p.x), float(p.y)), float(p.y)))
	for id in ents:
		var e = ents[id]
		if e.group == "node" and e.get("ore", false) and not athens and not is_merchants():
			spots.append(e.node.position)
		if not e.group in ["field", "sawmill"] or e.get("building", false):
			continue
		var k := int(e.kind)
		var fits: bool = (e.own and k in [7, 8]) or (not e.own and k == 4) if athens else (not e.own and k == 7) or (e.own and k == 2)
		if is_merchants():  # a caravan fetches what the cities sell: Athenian Grain, Theban timber
			fits = k == 7 or (k == 4 and e.group == "sawmill")
		if k == 10 and not athens:  # the ore run
			fits = true
		if k == 11 and not athens and (e.own or is_merchants()):  # Traders bring it ore, caravans the sacred fire
			fits = true
		if fits:
			spots.append(e.node.position)
	return spots

func _spot_near(world: Vector2, spots: Array, reach: float) -> Variant:
	var best = null
	for at in spots:
		var d := Vector2(at.x, at.z).distance_to(world)
		if d <= reach:
			best = at
			reach = d
	return best

func _picked(kind: int) -> bool:
	return selected.keys().any(func(id): return ents.has(id) and ents[id].group == "unit" and int(ents[id].kind) == kind)

## The spot under the cursor. Judged on screen, so a click on the model itself counts, not only on the ground at its foot.
func _spot_under(screen: Vector2, spots: Array) -> Variant:
	var best = null
	var best_d := 1e9
	for at in spots:
		var up: Vector3 = at + Vector3(0, 1.0, 0)
		if cam.is_position_behind(up):
			continue
		var mid := cam.unproject_position(up)
		var d := mid.distance_to(screen)
		if d < mid.distance_to(cam.unproject_position(up + cam.global_basis.x * 3.5)) and d < best_d:
			best = at
			best_d = d
	return best

## Right-click on a city's Trader with fighters selected: they walk with it and fight whoever comes at it.
func escort_at(screen: Vector2) -> bool:
	return escort(_pick_at(screen))

func escort(id: int) -> bool:
	if (side_panel != null and not is_merchants()) or net == null or not ents.has(id) or ents[id].group != "unit" or int(ents[id].kind) != 7:
		return false
	if is_merchants() and not ents[id].own:  # Corinth's blades ride with Corinth's chariots only
		return false
	var ids := []
	for u in selected:
		if ents.has(u) and ents[u].own and not int(ents[u].kind) in [4, 7]:
			ids.append(u)
	if ids.is_empty():
		return false
	_send_to_units({"t": "cmd", "type": "escort", "id": id}, ids)
	_voice("order")
	hud.toast("They ride with the chariot and keep up with it" if is_merchants() else "Escorting the Trader: they follow it and fight whoever comes at it")
	return true

## The Theban forge: an order onto it, from a caravan, is the fire run (from a Theban Trader, the ore run).
func _fire_spot(at: Vector3) -> bool:
	for e in ents.values():
		if not e.own and e.group == "sawmill" and int(e.kind) == 11 and e.node.position == at:
			return is_merchants()
	return false

## A Craftsman, or a mine with raw ore in it: an order onto either is the ore run.
func _ore_spot(at: Vector3) -> bool:
	for e in ents.values():
		if e.node.position == at and ((e.group == "node" and e.get("ore", false)) or (e.group == "sawmill" and int(e.kind) in [10, 11])):
			return true
	return false

## Whether an ore run has somewhere to end: our own finished forge, or an Athenian Craftsman open to us. (A mine can be
## clicked with neither, and the server then gives the Trader no run.)
func _ore_has_home() -> bool:
	for e in ents.values():
		if e.group != "sawmill" or e.get("building", false):
			continue
		if (int(e.kind) == 11 and e.own) or (int(e.kind) == 10 and not _at_war(_side_of(e))):
			return true
	return false

func issue_at(screen: Vector2, type: String, then := false) -> void:
	var g = ground_point(screen)
	if g == null:
		return
	if selected.is_empty() and _rally_field() != 0:
		set_rally(selected_field, screen, g)
		return
	var beast = monster_at(screen)
	var foe = _spot_under(screen, _foe_spots())
	if beast == null:
		beast = enemy_at(screen)
	if beast != null:  # fighters ordered onto a monster or an enemy: the server takes the spot it stands on to mean it
		g = beast
		foe = beast
	_order(g, job_at(screen), stop_at(screen), type, then, foe, _spot_under(screen, _visit_spots()))

## Our picked building, if it is one that raises troops: a right click then says where they gather. Else 0.
func _rally_field() -> int:
	if not ents.has(selected_field):
		return 0
	var e = ents[selected_field]
	return selected_field if e.own and e.group == "field" and MAKES.has(int(e.kind)) else 0

## Right click with a building picked: its new units walk to the spot; on a mine, Sawmill or Farm a new Worker goes to
## work there. A click on the building itself takes the rally point away.
func set_rally(id: int, screen: Vector2, g: Vector3) -> void:
	var at: Vector3 = ents[id].node.position
	var own := cam.unproject_position(at)
	if screen.distance_to(own) <= maxf(14.0, own.distance_to(cam.unproject_position(at + cam.global_basis.x * ents[id].radius))):
		g = at
		rallies.erase(id)
		hud.toast("Rally point cleared")
	else:
		var job = _spot_under(screen, _job_spots(true))
		if job != null:
			g = job
		rallies[id] = Vector2(g.x, g.z)
		hud.toast("New units from here will gather there. Right click the building to clear it.")
	net.send_command({"t": "cmd", "type": "rally", "building": id, "x": g.x, "y": g.z})

## The flag on the ground, only while its building is picked.
func _update_rally_flag() -> void:
	var id := _rally_field()
	if id == 0 or not rallies.has(id):
		if _rally_flag != null:
			_rally_flag.visible = false
		return
	if _rally_flag == null:
		_rally_flag = Node3D.new()
		var pole := MeshInstance3D.new()
		var stick := CylinderMesh.new()
		stick.top_radius = 0.09
		stick.bottom_radius = 0.09
		stick.height = 3.0
		pole.mesh = stick
		pole.position.y = 1.5
		var cloth := MeshInstance3D.new()
		var sheet := BoxMesh.new()
		sheet.size = Vector3(1.3, 0.8, 0.08)
		cloth.mesh = sheet
		cloth.position = Vector3(0.72, 2.6, 0)
		for part in [pole, cloth]:
			var mat := StandardMaterial3D.new()
			mat.shading_mode = BaseMaterial3D.SHADING_MODE_UNSHADED
			mat.albedo_color = Color(0.92, 0.9, 0.84) if part == pole else Color(0.95, 0.72, 0.2)
			part.material_override = mat
			_rally_flag.add_child(part)
		add_child(_rally_flag)
	var p: Vector2 = rallies[id]
	_rally_flag.position = Vector3(p.x, _gy(p.x, p.y), p.y)
	_rally_flag.scale = Vector3.ONE * clampf(zoom / 50.0, 1.0, 5.0)  # still seen from high up
	_rally_flag.visible = true

## The monster under the cursor when fighters are picked, else null. Judged on screen: a click on its head or wings
## counts, though the ground behind the cursor there is some way past its feet.
func monster_at(screen: Vector2) -> Variant:
	if not _picked_fighters():
		return null
	var best = null
	var best_d := 1e9
	for o in _world.get("objectives", []):
		if int(o[1]) != 1 or (int(o[5]) & 1) != 0 or float(o[2]) >= map_size.x:
			continue
		var foot := Vector3(float(o[2]), _gy(float(o[2]), float(o[3])), float(o[3]))
		var lift: float = FpsModels.FLIGHT_HEIGHT[(int(o[5]) >> 2) & 3] if FpsModels.beast_kind(o) >= 8 else 0.0
		for up in [0.5, 1.8, 3.2]:
			var at: Vector3 = foot + Vector3(0, up + lift, 0)
			if cam.is_position_behind(at):
				continue
			var mid := cam.unproject_position(at)
			var d := mid.distance_to(screen)
			if d < mid.distance_to(cam.unproject_position(at + cam.global_basis.x * 2.0)) and d < best_d:
				best = foot
				best_d = d
	return best

## The enemy unit or Spartan under the cursor when fighters are picked, else null: where the server last had it.
func enemy_at(screen: Vector2) -> Variant:
	if not _picked_fighters():
		return null
	var best = null
	var best_d := 1e9
	for id in ents:
		var e = ents[id]
		if e.own or not e.group in ["unit", "hero"] or not e.node.visible or e.dead or e.target.x >= map_size.x:
			continue
		var side := 1 if e.group == "hero" else (Net.FACTION_MERCHANTS if int(e.get("owner", 0)) == Models.MERCHANT_PLAYER else _side_of(e))
		if not _at_war(side):
			continue
		for up in [0.4, 1.4]:
			var at: Vector3 = e.node.position + Vector3(0, up, 0)
			if cam.is_position_behind(at):
				continue
			var mid := cam.unproject_position(at)
			var d := mid.distance_to(screen)
			if d < mid.distance_to(cam.unproject_position(at + cam.global_basis.x * 1.0)) and d < best_d:
				best = e.target
				best_d = d
	return best

## The same order given on the minimap: a click near a job or a place to trade at (it is a small map) means that one.
func issue_on_map(world: Vector2, reach: float, type: String, then := false) -> void:
	var at := Vector3(world.x, _gy(world.x, world.y), world.y)
	_order(at, _spot_near(world, _job_spots(), reach), _spot_near(world, _stop_spots(), reach), type, then,
			_spot_near(world, _foe_spots(), reach), _spot_near(world, _visit_spots(), reach))

func _picked_fighters() -> bool:
	return selected.keys().any(func(id): return ents.has(id) and ents[id].group == "unit" and not int(ents[id].kind) in [4, 7])

## Which side a building is (schema.h faction numbers).
func _side_of(e: Dictionary) -> int:
	if e.group == "standard":
		return 1
	return Net.FACTION_ATHENS if int(e.get("owner", 0)) == Models.ATHENS_PLAYER else Net.FACTION_THEBES

func _at_war(side: int) -> bool:
	var mine := int(net.me_faction) if net != null else 0
	return side != mine and (RelationsMenu.stance_of(match_state(), mine, side) == 2 or RelationsMenu.stance_of(match_state(), side, mine) == 2)

## Buildings the picked fighters will tear into once ordered there (none for anyone at peace with us).
func _foe_spots() -> Array:
	var spots := []
	if not _picked_fighters():
		return spots
	for id in ents:
		var e = ents[id]
		if not e.own and e.group in ["field", "sawmill", "tower", "standard"] and _at_war(_side_of(e)):
			spots.append(e.node.position)
	return spots

## Whether an enemy building or cart that the Palladium shelters stands where this order goes.
func _sheltered_at(spot: Vector2) -> bool:
	if athens or not _world.get("objectives", []).any(func(o: Array) -> bool: return int(o[1]) == Relic.KIND and int(o[5]) == Relic.HOME and int(o[6]) == Relic.ATHENS):
		return false
	for id in ents:
		var e = ents[id]
		var shelters: bool = e.group in ["field", "sawmill", "tower"] or (e.group == "unit" and int(e.kind) == 7)
		if shelters and not e.own and _side_of(e) == Net.FACTION_ATHENS and Vector2(e.node.position.x, e.node.position.z).distance_to(spot) <= 5.0 and _at_war(Net.FACTION_ATHENS):
			return true
	return false


## Places worth standing by: the Exchange's shop, and for Thebes a Workshop that sells them Arms.
func _visit_spots() -> Array:
	var spots := []
	if side_panel != null or selected.is_empty() or _picked(7):
		return spots
	if shop_pos().x > -1e8:
		spots.append(Vector3(shop_pos().x, _gy(shop_pos().x, shop_pos().y), shop_pos().y))
	if not athens and int(match_state().get("arms_policy", 0)) != 2:
		for id in ents:
			var e = ents[id]
			if not e.own and e.group == "field" and int(e.kind) == 8 and not e.get("building", false) and not _at_war(Net.FACTION_ATHENS):
				spots.append(e.node.position)
	return spots

func is_merchants() -> bool:
	return net != null and int(net.me_faction) == Net.FACTION_MERCHANTS

## Whether the other city has shut this place to our Traders.
func _shut(spot: Vector3) -> bool:
	for id in ents:
		var e = ents[id]
		if not e.own and e.group in ["field", "sawmill"] and e.node.position == spot:
			return _at_war(_side_of(e)) or _no_timber(e)
	return false

## A Theban Sawmill that will not sell to the seat looking.
func _no_timber(e: Dictionary) -> bool:
	var bit := 2 if is_merchants() else (1 if athens else 0)
	return e.group == "sawmill" and int(e.kind) == 4 and _side_of(e) == Net.FACTION_THEBES and int(match_state().get("timber_barred", 0)) & bit != 0

## Shows that the building (or post, port, shop) at `spot` took the order.
func _order_flash(spot: Vector3, color: Color) -> void:
	var thing: Node3D = null
	for id in ents:
		var e = ents[id]
		if e.group in ["field", "sawmill", "tower", "standard", "node"] and Vector2(e.node.position.x, e.node.position.z).distance_to(Vector2(spot.x, spot.z)) < 1.0:
			thing = e.model
	if thing == null:
		for mark in _trade_marks.values() + ([_town] if _town != null else []):
			if Vector2(mark.position.x, mark.position.z).distance_to(Vector2(spot.x, spot.z)) < 1.0:
				thing = mark
	OrderFlash.on(self, spot, thing, _gy, color)

func _order(g: Vector3, site: Variant, stop: Variant, type: String, then: bool, foe: Variant = null, visit: Variant = null) -> void:
	if not selected.is_empty():
		_voice("order")
	if site != null:  # Workers picked and a mine, Sawmill, Farm or building site clicked: that is their job
		g = site
		for id in ents:  # remembered, so that a "full" answer can say what was
			var e = ents[id]
			if e.group in ["node", "sawmill"] and e.node.position == site:
				_job_sent = id
				_job_sent_at = Time.get_ticks_msec()
	if stop != null:  # Traders picked and a place to trade at clicked: that is their route (Shift: its other end)
		g = stop
		if _fire_spot(stop):
			hud.toast("Fire run set: the chariot takes each sacred fire to this forge")
		elif _ore_spot(stop):  # the ore run has no other end to set
			hud.toast("Ore run set: each raw ore goes there" if _ore_has_home() else "Nowhere to take the ore yet: build a cracked forge (Y) or wait for Athens' Craftsman")
		elif is_merchants() and Vector2(stop.x, stop.z).distance_to(shop_pos()) < 1.0 and int(me().get("warehouse", 0)) == 0:
			hud.toast("Your warehouse is empty: the chariot waits here until the Spartan sells you goods. A Farm or a trade post pays now")
		else:
			hud.toast("Route changed: it works between those two" if then else "Trade route set. Shift + right click another place to set its other end")
	if stop != null and _shut(stop):
		hud.toast("Shut to your Traders: you are enemies, or Thebes will not sell you timber")
		stop = null
	command(type, Vector2(g.x, g.z), then)
	# Athens with the Palladium: fighters sent at their buildings or carts go, but hold their blows. Its knell says why.
	if site == null and stop == null and _picked_fighters() and _sheltered_at(Vector2(g.x, g.z)):
		foe = null
		Sfx.play("palladium", null, -4.0)
	if net != null:
		if site != null:
			_order_flash(site, OrderFlash.WORK)
		if stop != null and stop != site:
			_order_flash(stop, OrderFlash.WORK)
		if site == null and stop == null:
			if foe != null:
				_order_flash(foe, OrderFlash.FIGHT)
			elif visit != null:
				_order_flash(visit, OrderFlash.WORK)
	_burst(Vector3(g.x, 0, g.z), Color(0.5, 1, 0.5) if type == "move" else Color(1, 0.5, 0.3), 0.8)

## An order from the Labyrinth map: for the selected units down there, or for all of ours if none is picked.
func order_below(world: Vector2, attack: bool) -> void:
	if net == null:
		return
	var mine: Array = []
	var picked: Array = []
	for u in net.world.get("units", []):
		if int(u[8]) == net.me_player and MazeView.inside(float(u[1])):
			mine.append(int(u[0]))
			if selected.has(int(u[0])):
				picked.append(int(u[0]))
	var ids := picked if not picked.is_empty() else mine
	if ids.is_empty():
		return
	_voice("order")
	_send_to_units({"t": "cmd", "type": "attack_move" if attack else "move", "x": world.x, "y": world.y}, ids)

func command(type: String, target: Vector2, then := false) -> void:
	var ids := []
	for id in selected:
		if ents.has(id):
			ids.append(id)
	if ids.is_empty() or net == null:
		return
	var order := {"t": "cmd", "type": type, "x": target.x, "y": target.y}
	if then:
		order["then"] = 1
	_send_to_units(order, ids)

## One order takes 64 units (kMaxCommandUnits): a bigger army is sent it in parts, so that none of it is left behind.
func _send_to_units(order: Dictionary, ids: Array) -> void:
	for i in range(0, ids.size(), 64):
		var part := order.duplicate()
		part["units"] = ids.slice(i, i + 64)
		net.send_command(part)

var _disband_ms := -100000  # when Delete was first pressed
var _disband_ids := []

const BRUTE_KIND := 3  # UnitKind::Brute (schema.h)

## Whether our sacrifice pact is under way (deal_popup.gd reads the same rows).
func _owes_brutes() -> bool:
	return _world.get("objectives", []).any(func(o: Array) -> bool:
		return int(o[1]) == 9 and int(o[2]) == Net.me_player and int(o[5]) & 3 == 1 and int(DealPopup.terms(o).get("task_id", 0)) == DealPopup.SACRIFICE)

## Delete sends the selected units home for good. It takes two presses, on the same units, within 3 seconds.
func disband() -> void:
	var ids := []
	for id in selected:
		if ents.has(id) and ents[id].own and ids.size() < 64:
			ids.append(id)
	if ids.is_empty() or net == null:
		return
	ids.sort()
	if ids != _disband_ids or Time.get_ticks_msec() - _disband_ms > 3000:
		_disband_ids = ids
		_disband_ms = Time.get_ticks_msec()
		var note := "Press Delete again to remove %d unit%s (no refund)" % [ids.size(), "" if ids.size() == 1 else "s"]
		if _owes_brutes() and _world.get("units", []).any(func(u: Array) -> bool: return int(u[0]) in ids and int(u[5]) == BRUTE_KIND):
			hud.alarm("Deleting a Brute does NOT sacrifice it. Walk it, alive, onto the altar south of Athens.")
		hud.toast(note)
		return
	_disband_ids = []
	net.send_command({"t": "cmd", "type": "disband", "units": ids})

## Athens' price of Arms to Thebes (1 fair, 2 dear, 3 none); the server holds the pause between changes.
## Thebes' say over who buys their timber (kTimberAct in athens.h).
func timber_sales(act: int) -> void:
	if net != null:
		net.send_command({"t": "cmd", "type": "trade", "act": act})

func arms_policy(id: int) -> void:
	if net != null:
		net.send_command({"t": "cmd", "type": "trade", "act": 10 + id})

## A Theban counter doctrine (1 Phalanx, 2 Sappers, 3 Hounds, 4 Hecatomb, 5 Smugglers); the server checks the Arms and the rest period.
func doctrine(id: int) -> void:
	if athens or net == null:
		return
	if int(me().get("arms", 0)) < 2:
		hud.toast("A doctrine takes 2 Arms: press H to buy them at Athens' workshop")
		return
	_doctrine_at = Time.get_ticks_msec()
	net.send_command({"t": "cmd", "type": "trade", "act": id})

func sow(kind: int) -> void:
	if net == null:
		return
	var why: String = hud.sow_why(kind)
	if why != "":
		hud.toast(why)
		return
	var f := field_for(kind)
	net.send_command({"t": "cmd", "type": "sow", "building": f.id, "kind": kind})

# ---- where the hero was last spotted (Thebes) -----------------------------------------
# The server only tells Thebes of the hero while their people can see him. The last place is kept on the ground and the
# minimap for a while, and dropped early once our people can see that spot and he is not on it.

const SIGHTING_S := 60.0
var sighting := Vector2.ZERO   # where he was last seen
var sighting_ms := -1          # when (Time ticks), -1 = nothing to show
var sighting_hidden := false   # he is out of sight now, so the mark shows
var _sighting_mark: Node3D

func _update_sighting(heroes: Array) -> void:
	if net == null or int(net.me_faction) != Net.FACTION_THEBES:
		return  # the others are told where he is all the time, or are not hunting him
	for row in heroes:
		if (int(row[7]) & 8) != 0:  # fallen: there is nobody to look for
			_clear_sighting()
			return
		if float(row[1]) >= map_size.x:
			break  # down in the Labyrinth: the mark stays where he was last seen above
		sighting = Vector2(float(row[1]), float(row[2]))
		sighting_ms = Time.get_ticks_msec()
		sighting_hidden = false
		if _sighting_mark != null:
			_sighting_mark.visible = false
		return
	if sighting_ms < 0:
		return
	var age := (Time.get_ticks_msec() - sighting_ms) / 1000.0
	var watched: bool = hud != null and hud.minimap != null and hud.minimap.is_visible_now(sighting)
	if age > SIGHTING_S or (watched and age > 3.0):
		_clear_sighting()
		return
	sighting_hidden = true
	if _sighting_mark == null:
		_make_sighting_mark()
	_sighting_mark.visible = true
	_sighting_mark.position = Vector3(sighting.x, _gy(sighting.x, sighting.y) + 0.15, sighting.y)

func _clear_sighting() -> void:
	sighting_ms = -1
	sighting_hidden = false
	if _sighting_mark != null:
		_sighting_mark.visible = false

func _make_sighting_mark() -> void:
	_sighting_mark = Node3D.new()
	var ring := MeshInstance3D.new()
	var torus := TorusMesh.new()
	torus.inner_radius = 1.6
	torus.outer_radius = 2.0
	ring.mesh = torus
	var mat := StandardMaterial3D.new()
	mat.shading_mode = BaseMaterial3D.SHADING_MODE_UNSHADED
	mat.albedo_color = Color(1.0, 0.3, 0.22)
	ring.material_override = mat
	_sighting_mark.add_child(ring)
	add_child(_sighting_mark)
