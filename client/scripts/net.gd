extends Node
## Connection to the local bridge (gorgo_client_bridge) and the latest world.
## Autoload name: Net. See client/README.md for the API and the message format.

signal world_updated
signal event_received(ev: Dictionary)
signal welcome_received(w: Dictionary)
signal new_match  # another match than the one we were in, or none (the menu is up): drop what belongs to the old one
signal status_changed(s: Dictionary)
signal seats_changed(seats: Dictionary)  # in the menu: faction number (as text) -> "bot", "player" or "held"
signal command_result(r: Dictionary)
signal command_sent(m: Dictionary)  # every order as it leaves, for the controls test
signal pocket_arena_received(a: Dictionary)
signal pocket_state_received(s: Dictionary)
signal maze_received(m: Dictionary)

const BRIDGE_VERSION := 40  # game/src/bridge/bridge_json.h kBridgeVersion
const BRIDGE_PORT := 7101  # we send here (override: --bridge-port=N)
const LISTEN_PORT := 7102  # the bridge sends here (override: --listen-port=N)

const FACTION_SPARTA := 1
const FACTION_THEBES := 2
const FACTION_ARGO := 3  # its own seat: only it may give the pocket orders
const RECV_BUFFER := 4 * 1024 * 1024  # a frame that stalls (a scene loading) must not drop events; the default is 64 KiB
const FACTION_GODS := 4
const FACTION_MERCHANTS := 5
const FACTION_SPECTATOR := 6
const FACTION_ATHENS := 8  # the second strategy seat: farms, grain, arms, trade

const InterpScript := preload("res://scripts/interp.gd")

var world: Dictionary = {}          # the newest world message, as received
## The world to draw: remote entities interpolated between snapshots a little in the past (see
## scripts/interp.gd). Same shape as `world`. Views should read this, not `world`, for positions.
var render_world: Dictionary = {}
## The Labyrinth layer's description from the bridge (walls, chamber, portals), empty when the server has none.
var maze: Dictionary = {}
var me_faction: int = 0
var me_player: int = -1
var map_name: String = "proto0"
var status: Dictionary = {"connected": false}
var fake: bool = false
var in_menu := false  # no seat: only watching who holds which (start_lobby)
var server_addr := ""  # "IP:PORT" chosen in the menu; "" leaves the bridge where it was started
var _lobby_t := 0.0
var tick_hz: int = 60
var pocket_arena: Dictionary = {}  # last arena message, for a view that starts late
var weapon_offers: Array = []  # weapon codes (WeaponNames) the shop sells this match, from the welcome
var match_seed: int = 0  # from the welcome; monster routes and other cosmetic detail derive from it
var match_seconds: int = 0  # the match length, from the welcome; 0 until it arrives
var hades := false  # the server runs the trial underworld (from the welcome)

var interp = InterpScript.new()
var show_debug := false
var _debug_label: Label
var _udp := PacketPeerUDP.new()
var _listening := false
var _fake_state := FakeWorld.new()


## Starts talking to the bridge on localhost. `faction` is the seat you want (1 Sparta, 2 Thebes);
## the bridge joins that seat (any seat, no --faction needed) and tells us in the welcome.
func start_real(faction: int = FACTION_SPARTA, bridge_host: String = "127.0.0.1") -> void:
	fake = false
	in_menu = false
	me_faction = faction
	UiKit.set_seat(get_tree().root, faction)
	_listen(bridge_host)
	# The bridge joins the seat we ask for (it needs no --faction); the welcome tells us what we got. The hello is repeated
	# with every "not connected" status, so it works whichever of Godot and the bridge starts first.
	_send({"t": "hello", "faction": faction})


## Whose game the bridge should play on. Repeated with every lobby message, in case the bridge was not up yet.
func use_server(addr: String) -> void:
	server_addr = addr
	if _listening:
		status = {"connected": false}
		_tell_server()
		_send({"t": "lobby"})


func _tell_server() -> void:
	if server_addr != "":
		_send({"t": "server", "addr": server_addr})


## Whether a seat has been taken (or the demo played) since the game was opened.
func been_playing() -> bool:
	return me_faction != 0 and (_listening or fake)


## The menu is up: leave any seat and hear who holds which (seats_changed, status_changed).
func start_lobby() -> void:
	fake = false
	in_menu = true
	me_faction = 0
	me_player = -1
	match_seed = 0
	world = {}
	render_world = {}
	maze = {}
	status = {"connected": false}
	interp.clear()
	new_match.emit()
	UiKit.set_seat(get_tree().root, 0)
	_listen()
	_send({"t": "lobby"})


func _listen(bridge_host: String = "127.0.0.1") -> void:
	if not _listening:
		var args: Dictionary = get_meta("args", {})
		var listen_port := int(args.get("listen-port", LISTEN_PORT))
		var bridge_port := int(args.get("bridge-port", BRIDGE_PORT))
		var err := _udp.bind(listen_port, "127.0.0.1", RECV_BUFFER)
		if err != OK:
			push_warning("Net: cannot listen on %d (%s); is another client running?" % [listen_port, error_string(err)])
		_udp.set_dest_address(bridge_host, bridge_port)
		_listening = true


## No server: plays a synthetic world, or, if `path` is a JSON file holding an array of
## world messages, replays it in a loop. Your own input moves the fake hero.
func use_fake_world(path: String = "", faction: int = FACTION_SPARTA) -> void:
	fake = true
	me_faction = faction
	UiKit.set_seat(get_tree().root, faction)
	me_player = 0 if faction == FACTION_SPARTA else 1
	_fake_state.setup(path, faction, map_name)
	status = {"connected": true, "fake": true}
	status_changed.emit(status)
	var w := {"t": "welcome", "player": me_player, "faction": faction, "map": map_name, "tick_hz": 60, "kleos_goal": 150}
	welcome_received.emit(w)


func send_input(mx: int, my: int, yaw: int, pitch: int, buttons: int) -> void:
	## mx strafe right and my forward, -127..127; yaw 0..65535 (a full turn); pitch int16 (up is +);
	## buttons: 1 fire, 2 jump, 4 bash, 8 plant, 16 use, 128 next weapon.
	var m := {"t": "input", "mx": clampi(mx, -127, 127), "my": clampi(my, -127, 127), "yaw": yaw & 0xFFFF,
		"pitch": clampi(pitch, -32767, 32767), "b": buttons & 255}
	if fake:
		_fake_state.on_input(m)
	else:
		_send(m)


## Commands for the RTS side. `cmd` is {"type": "move"|"attack_move"|"stop"|"sow", "units": [ids],
## "x": m, "y": m, "building": id, "kind": 1..3}.
func send_command(cmd: Dictionary) -> void:
	var m := cmd.duplicate()
	m["t"] = "cmd"
	command_sent.emit(m)
	if fake:
		var res: String = _fake_state.on_command(m)
		if res != "":
			command_result.emit({"t": "cmd_result", "result": res})
	else:
		_send(m)


## A spectator holds no seat: the server sends it everything public and takes no orders from it.
func watching() -> bool:
	return me_faction == FACTION_SPECTATOR


## The hero of the local player as an Array (see README), or an empty array. Authoritative, newest.
## For a spectator it is the hero being watched, so that the Spartan's view shows what he sees.
func my_hero() -> Array:
	var heroes: Array = world.get("heroes", [])
	if watching():
		return heroes[0] if not heroes.is_empty() else []
	for h in heroes:
		if int(h[9]) == me_player:
			return h
	return []


## Orders for one Argo unit (0..3), replacing its queue; they run at the next Argo turn. Each order is
## {"k":"move","x":cx,"y":cy} | {"k":"attack","id":intruder_id} | {"k":"overwatch"}; at most 8. An empty array clears.
## Only the real server hosts a pocket (start the server with --pocket-demo).
func send_pocket_orders(unit: int, orders: Array) -> void:
	command_sent.emit({"t": "pocket_orders", "unit": unit, "orders": orders})
	if not fake:
		_send({"t": "pocket_orders", "unit": unit, "orders": orders})


## The local player's own hero for the camera: never delayed. Uses the bridge's predicted state when
## the world message has a "local" object ({x, y, z, seq, corr, alive}, metres; docs/bridge.md),
## otherwise the newest authoritative hero. Look direction is not predicted: aim with the mouse.
func local_hero() -> Array:
	var h := my_hero()
	if h.is_empty():
		return h
	var p: Variant = world.get("local", null)
	if typeof(p) == TYPE_DICTIONARY and bool(p.get("alive", true)):
		h = h.duplicate()
		var keys := {"x": 1, "y": 2, "z": 3}
		for k in keys:
			if p.has(k):
				h[keys[k]] = float(p[k])
	return h


func _send(m: Dictionary) -> void:
	if _listening:
		_udp.put_packet(JSON.stringify(m).to_utf8_buffer())


func _exit_tree() -> void:  # quitting
	load("res://scripts/release_caches.gd").all()


## Closing the game window is leaving on purpose: give the seat up now, or the server holds it for a "lost" player.
func _notification(what: int) -> void:
	if what == NOTIFICATION_WM_CLOSE_REQUEST and _listening and not fake:
		_send({"t": "lobby"})


## The screens are laid out for 1280 x 720: a smaller window shrinks them to fit instead of cutting panels off. `asked` is
## the Menu size the player picked: a bigger one is given only as far as 1280 x 720 of it still fits.
static func ui_scale(window: Vector2, asked := 1.0) -> float:
	return clampf(minf(window.x / 1280.0, window.y / 720.0), 0.4, asked)


func fit_window() -> void:
	var root := get_tree().root
	var settings := root.get_node_or_null("Settings")  # (not there yet while this node starts; it calls again once read)
	var factor := ui_scale(Vector2(root.size), 1.0 if settings == null else float(settings.menu_size))
	if not is_equal_approx(root.content_scale_factor, factor):  # (setting it says the size changed, which calls this)
		root.content_scale_factor = factor


func _ready() -> void:
	get_tree().root.size_changed.connect(fit_window)
	fit_window()
	UiKit.install(get_tree().root)  # one theme for every screen
	var layer := CanvasLayer.new()
	layer.layer = 100
	_debug_label = Label.new()
	_debug_label.position = Vector2(8, 80)
	_debug_label.add_theme_font_size_override("font_size", 14)
	_debug_label.add_theme_color_override("font_color", Color(0.8, 1, 0.8))
	_debug_label.add_theme_color_override("font_outline_color", Color(0, 0, 0))
	_debug_label.add_theme_constant_override("outline_size", 4)
	_debug_label.visible = false
	layer.add_child(_debug_label)
	add_child(layer)
	if "--netdebug" in OS.get_cmdline_user_args():
		show_debug = true
		_debug_label.visible = true


## Seconds on a steady local clock (used to timestamp snapshots).
static func clock() -> float:
	return float(Time.get_ticks_usec()) / 1000000.0


func _unhandled_input(event: InputEvent) -> void:
	# Ctrl+F3: a bare F3 buys the third weapon at the shop.
	if event is InputEventKey and event.pressed and not event.echo and event.keycode == KEY_F3 and event.ctrl_pressed:
		show_debug = not show_debug
		_debug_label.visible = show_debug


func _process(delta: float) -> void:
	if show_debug:
		_debug_label.text = "net  interp delay %3.0f ms   snapshots %4.1f /s   jitter %4.1f ms   buffer %d" % [
			interp.current_delay() * 1000.0, interp.rate(), interp.jitter * 1000.0, interp.depth()]
	if fake:
		var out := _fake_state.step(delta)
		for ev in out.events:
			event_received.emit(ev)
		world = out.world
		render_world = world   # the fake world is already smooth (it runs every frame)
		world_updated.emit()
		return
	if not _listening:
		return
	if in_menu:  # repeated, so it works whichever of Godot and the bridge starts first
		_lobby_t -= delta
		if _lobby_t <= 0.0:
			_lobby_t = 1.0
			_tell_server()
			_send({"t": "lobby"})
	while _udp.get_available_packet_count() > 0:
		var text := _udp.get_packet().get_string_from_utf8()
		var parsed: Variant = JSON.parse_string(text)
		if typeof(parsed) != TYPE_DICTIONARY:
			continue
		_handle(parsed)
	if not interp.snaps.is_empty():
		render_world = interp.compute(clock())
		world_updated.emit()   # every frame: views redraw from render_world


func _handle(m: Dictionary) -> void:
	# Packets about the seat just left are still on their way when the menu comes up: keeping them would show the old
	# seat's world (and its "you") on the next screen.
	if in_menu and str(m.get("t", "")) not in ["status", "seats"]:
		return
	match str(m.get("t", "")):
		"world":
			# The changed ground comes as objective rows of kind 14, hundreds of them in a late match. Kept apart, so
			# they are not blended and searched through every frame with the things that move.
			var ground := []
			var others := []
			for o: Array in m.get("objectives", []):
				(ground if int(o[1]) == 14 else others).append(o)
			m["objectives"] = others
			m["ground"] = ground
			world = m
			var counter: Variant = m.get("shop", null)
			if counter is Dictionary and counter.has("offers"):
				weapon_offers = counter.offers  # the welcome's list, until the Spartan rerolls it
			interp.tick_hz = float(tick_hz)
			interp.push(m, clock())
		"events":
			for ev in m.get("list", []):
				event_received.emit(ev)
		"welcome":
			me_player = int(m.get("player", -1))
			me_faction = _faction_of(m.get("faction", 0))
			map_name = str(m.get("map", map_name))
			tick_hz = int(m.get("tick_hz", 60))
			var seed_now := int(m.get("seed", 0))
			if match_seed != 0 and seed_now != match_seed:
				interp.clear()
				world = {}
				render_world = {}
				new_match.emit()
			match_seed = seed_now
			weapon_offers = m.get("weapons", [])
			hades = int(m.get("hades", 0)) == 1
			match_seconds = int(m.get("match_seconds", 0))
			interp.tick_hz = float(tick_hz)  # (the bridge repeats the welcome every second: do not clear here)
			welcome_received.emit(m)
		"status":
			status = m
			if not in_menu and not bool(m.get("connected", false)):
				interp.clear()  # the server restarted the match or we lost it: old snapshots are of another world
				_send({"t": "hello", "faction": me_faction})  # (re)ask the bridge for our seat; it joins it, or switches to it
			status_changed.emit(m)
		"seats":
			if in_menu:
				seats_changed.emit(m.get("seats", {}))
		"cmd_result":
			command_result.emit(m)
		"maze":
			maze = m
			maze_received.emit(m)
		"pocket_arena":
			pocket_arena = m
			pocket_arena_received.emit(m)
		"pocket_state":
			pocket_state_received.emit(m)


static func _faction_of(v: Variant) -> int:
	if typeof(v) == TYPE_STRING:
		var s := str(v).to_lower()
		return FACTION_SPARTA if s == "sparta" else (FACTION_THEBES if s == "thebes" else (FACTION_MERCHANTS if s == "merchants" else (FACTION_SPECTATOR if s == "spectator" else (FACTION_ATHENS if s == "athens" else (FACTION_ARGO if s == "argo" else 0)))))
	return int(v)


## Why the game is not running, in words for the player ("" when it is). `seat` names the seat asked for.
func link_text(seat: String) -> String:
	if fake:
		return ""
	if status.has("t") and int(status.get("v", 0)) != BRIDGE_VERSION:
		return "The bridge and this client are different versions: pull, rebuild and restart"
	var denied: Variant = status.get("denied", null)
	if denied == "seat_taken":
		return "Seat taken: someone else is playing %s" % seat
	if denied == "seat_held":
		return "%s is held for a player who lost connection. Retrying..." % (seat.left(1).to_upper() + seat.substr(1))
	if bool(status.get("connected", false)):
		return ""
	match str(status.get("problem", "")):
		"no_answer":
			return "No answer from the server. Is it running? Retrying..."
		"wrong_version":
			return "The server is a different version of the game: pull and rebuild both"
		"lost":
			return "Lost the server. Reconnecting..."
		"host_closed":
			return "The host closed the game"
		"server_full":
			return "The server is full. Retrying..."
	return "Connecting to the server..." if status.has("t") else "Waiting for the bridge (start it with tools/play.sh)..."


## Absolute path of the repository's top folder (where maps/ and assets/ live).
static func repo_root() -> String:
	return ProjectSettings.globalize_path("res://").path_join("..").simplify_path()


## A synthetic match so views can be built and screenshotted without a server.
class FakeWorld:
	var hero := Vector2(36, 130)
	var yaw := 0.0
	var pitch := 0.0
	var z := 0.0
	var vz := 0.0
	var buttons := 0
	var prev_buttons := 0
	var mx := 0
	var my := 0
	var t := 0.0
	var tick := 0
	var cooldown := 0.0
	var faction := 1
	var units: Array = []  # {id, pos, hp, kind, phase}
	var standards: Array = []
	var next_id := 100
	var replay: Array = []
	var replay_i := 0.0
	var events: Array = []
	var kleos_s := 12
	var kleos_t := 7

	var thebes_start := Vector2(130, 26)
	var mines: Array = []
	var bronze := 400.0
	var extra_fields: Array = []  # {id, pos, built}: fields raised with the Build command

	func setup(path: String, f: int, map: String) -> void:
		faction = f
		replay = []
		# lay the fake match out on the real map, so it fits what MapView draws
		var mp := Net.repo_root().path_join("maps/%s.json" % map)
		if FileAccess.file_exists(mp):
			var m: Variant = JSON.parse_string(FileAccess.get_file_as_string(mp))
			if typeof(m) == TYPE_DICTIONARY:
				var ts: float = float(m.get("tile_size_m", 4.0))
				var st: Dictionary = m.get("starts", {})
				if st.has("sparta"):
					hero = Vector2((float(st["sparta"][0]) + 0.5) * ts, (float(st["sparta"][1]) + 0.5) * ts)
				if st.has("thebes"):
					thebes_start = Vector2((float(st["thebes"][0]) + 0.5) * ts, (float(st["thebes"][1]) + 0.5) * ts)
				mines.clear()
				for ft in m.get("features", []):
					if str(ft.get("type", "")) == "bronze_mine" and mines.size() < 6:
						mines.append(Vector2((float(ft["x"]) + 0.5) * ts, (float(ft["y"]) + 0.5) * ts))
		yaw = -PI / 2.0 if hero.y > thebes_start.y else PI / 2.0
		if path != "" and FileAccess.file_exists(path):
			var parsed: Variant = JSON.parse_string(FileAccess.get_file_as_string(path))
			if typeof(parsed) == TYPE_ARRAY:
				replay = parsed
		units.clear()
		for i in 9:
			var kind := 1 if i < 5 else (2 if i < 8 else 3)
			units.append({"id": 10 + i, "pos": hero.lerp(thebes_start, 0.35) + Vector2((i % 3) * 3.0 - 3.0, (i / 3) * 3.0), "hp": [40, 200, 400, 40][kind - 1], "kind": kind, "phase": i * 0.7})

	func on_input(m: Dictionary) -> void:
		mx = int(m["mx"])
		my = int(m["my"])
		yaw = float(int(m["yaw"])) / 65536.0 * TAU
		pitch = float(int(m["pitch"])) / 32767.0 * (PI / 2.0)
		buttons = int(m["b"])

	const POP_CAP := 12  # small on purpose, so the cap shows up offline

	## Returns a command result name worth reporting ("" for ok).
	func on_command(m: Dictionary) -> String:
		# the fake world understands Build and Sow only, so the placement and cap UI can be shown offline
		var ty := str(m.get("type", ""))
		if ty == "build" and bronze >= 90.0 and extra_fields.size() < 2:
			bronze -= 90.0
			extra_fields.append({"id": next_id, "pos": Vector2(float(m["x"]), float(m["y"])), "built": 0.0})
			next_id += 1
		elif ty == "sow":
			var kind := clampi(int(m.get("kind", 1)), 1, 4)
			var cost: int = [15, 30, 60, 12][kind - 1]
			if units.size() >= POP_CAP:
				return "population_cap"
			if bronze < float(cost):
				return "cannot_afford"
			bronze -= float(cost)
			units.append({"id": next_id, "pos": hero.lerp(thebes_start, 0.4) + Vector2(randf() * 6.0, randf() * 6.0), "hp": [40, 200, 400, 40][kind - 1], "kind": kind, "phase": randf() * 3.0})
			next_id += 1
		return ""

	func step(dt: float) -> Dictionary:
		t += dt
		tick += 1
		events = []
		if replay.size() > 0:
			replay_i += dt * 60.0
			return {"world": replay[int(replay_i) % replay.size()], "events": []}
		# hero movement
		var fwd := Vector2(cos(yaw), sin(yaw))
		var right := Vector2(-fwd.y, fwd.x)
		var wish := fwd * (my / 127.0) + right * (mx / 127.0)
		if wish.length() > 1.0:
			wish = wish.normalized()
		hero += wish * 12.0 * dt
		hero = hero.clamp(Vector2(2, 2), Vector2(250, 250))
		if z <= 0.0 and (buttons & 2) and not (prev_buttons & 2):
			vz = 7.5
		if z > 0.0 or vz > 0.0:
			vz -= 22.0 * dt
			z += vz * dt
			if z <= 0.0:
				z = 0.0
				vz = 0.0
		cooldown = maxf(0.0, cooldown - dt)
		if (buttons & 1) and cooldown <= 0.0:
			cooldown = 0.55
			var dir := fwd
			var best := 45.0
			var hit := -1
			for i in units.size():
				var v: Vector2 = units[i].pos - hero
				var along := v.dot(dir)
				if along > 0.0 and along < best and absf(v.x * dir.y - v.y * dir.x) < 1.0:
					best = along
					hit = i
			events.append({"type": 0, "a": 1, "b": 0, "x": hero.x, "y": hero.y, "dx": dir.x, "dy": dir.y, "value": int(best * 100.0)})
			if hit >= 0:
				units[hit].hp -= 50
				events.append({"type": 1, "a": units[hit].id, "b": 0, "x": units[hit].pos.x, "y": units[hit].pos.y, "dx": 0, "dy": 0, "value": 50})
				if units[hit].hp <= 0:
					events.append({"type": 2, "a": units[hit].id, "b": 0, "x": units[hit].pos.x, "y": units[hit].pos.y, "dx": 0, "dy": 0, "value": units[hit].kind})
					kleos_s += 1 if units[hit].kind == 1 else 2
					units[hit].hp = [40, 200, 400, 40][units[hit].kind - 1]
					units[hit].pos = hero.lerp(thebes_start, 0.5) + Vector2(randf() * 20.0 - 10.0, 0)
		if (buttons & 8) and not (prev_buttons & 8) and standards.size() < 2:
			var id := next_id
			next_id += 1
			standards.append({"id": id, "pos": hero + fwd * 1.5})
			events.append({"type": 3, "a": id, "b": 0, "x": hero.x, "y": hero.y, "dx": 0, "dy": 0, "value": 0})
		prev_buttons = buttons
		# the fake Thebans mill about and advance slowly toward the hero
		var us: Array = []
		for u in units:
			var d: Vector2 = hero - u.pos
			if d.length() > 6.0:
				u.pos += d.normalized() * [6.0, 3.5, 2.5, 3.0][u.kind - 1] * dt * 0.5
			us.append([u.id, u.pos.x, u.pos.y, u.hp, atan2(d.y, d.x), u.kind, 4, 3, 1])
		var bs: Array = [
			[2, thebes_start.x - 8.0, thebes_start.y + 6.0, 500, 2, 2, 40, 0, 1, 2],
			[3, thebes_start.x + 8.0, thebes_start.y + 6.0, 500, 2, 2, 0, 0, 1, 0],
		]
		for s in standards:
			bs.append([s.id, s.pos.x, s.pos.y, 400, 1, 1, 0, 0, 0, 0])
		for f in extra_fields:
			f.built = minf(100.0, f.built + dt * 10.0)  # 10 s to raise
			bs.append([f.id, f.pos.x, f.pos.y, 500, 2, 2, int(f.built), 0x20 if f.built < 100.0 else 0, 1, 0])
		bronze += dt * 9.0
		var nodes: Array = []
		for i in mines.size():
			# [id, x, y, owner, progress]: the first two are Theban, the next is being claimed, the rest are nobody's
			var owner := 2 if i < 2 else 0
			var prog := int(fposmod(t * 12.0, 100.0)) if i == 2 else 0
			nodes.append([4 + i, mines[i].x, mines[i].y, owner, prog])
		var h := [1, hero.x, hero.y, z, yaw, pitch, 100, 4 if (mx != 0 or my != 0) else 0, int(cooldown / 0.55 * 255.0), 0, 0, 0]
		var w := {
			"t": "world", "tick": tick,
			"me": {"bronze": int(bronze), "income": 9.0, "kleos": kleos_s, "faction": faction, "seat": 0, "hero_alive": 1, "respawn_ds": 0, "standards": standards.size(), "pop": units.size(), "pop_cap": POP_CAP},
			"match": {"sparta": kleos_s, "thebes": kleos_t, "left": maxi(0, 600 - int(t)), "phase": 1, "winner": 0, "goal": 150},
			"units": us, "heroes": [h], "buildings": bs,
			"nodes": nodes,
		}
		return {"world": w, "events": events}
