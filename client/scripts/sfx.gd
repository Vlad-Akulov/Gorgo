extends Node
## Sound for the whole game. Blows, steps, tools and clicks are recordings, several takes of each, in assets/sounds
## (mixed by tools/assets/sounds/build.py; CREDITS.md there). The rest (horns, voices, weather, omens) is synthesised
## on first use from a few layers and cached as an AudioStreamWAV, as is anything whose recording is missing.
##
## Added as the autoload "Sfx". It listens to Net.event_received (fire, hit, kill, shrines, shop, god powers ...)
## and watches the world for things that make no event (beasts being hurt, Daimons arriving, beacons lighting,
## the Spartan's own footsteps). Sounds that happen somewhere are quieter the farther they are from where the
## camera looks (the camera itself for the shooter, the ground under the screen centre for the strategy views).
##
## F8 mutes everything; F9 / F10 lower / raise the volume.

const Circe := preload("res://scripts/circe.gd")
const RATE := 22050
const POOL := 24
const HEAR_M := 160.0           # beyond this distance a sound is not played
const MAX_TAKES := 8            # files looked for: <name>_0.ogg, <name>_1.ogg ...
const SAME_AT_ONCE := 3         # out in the world, no more of one sound than this rings at once
const WORLD_VOICES := 16        # ... nor more sounds than this in all: the rest of the pool is kept for your own
const VARY_DB := 1.5            # each playing is this much louder or softer, at most

const STEP_HEAR_M := 55.0       # the Minotaur's tread carries this far, through any wall

signal bull_stepped(at: Vector2)

## Line of sight from a listener to a sound (maze_view.gd `sees`), set by the Spartan's view: a sound in the world with
## a wall between is not played at all.
var sight := Callable()
var enabled := true
var master_db := -4.0

## Every sound _build knows. They are all made on a worker thread as the game starts: made when first played, each
## cost a frame 5 to 130 ms in the middle of a match (two seconds of work between them).
const NAMES := ["throw", "hit", "kill", "hurt", "rattle", "screech", "snatch", "snarl", "mark", "trap_arm", "trap_spikes", "trap_fire", "sling", "ballista", "tock", "growl", "drum", "bird",
	"cicada", "bash", "ready", "creak", "jump", "land", "clank", "twang", "heave", "crumble", "hoof", "bellow", "plant", "hammer", "gong", "thebes_select", "thebes_order", "athens_select",
	"athens_order", "hero_down", "respawn", "palladium", "event_horn", "horn", "lament", "fanfare", "pick", "bell", "triumph", "roar", "shimmer", "omen", "thunder", "quake", "torrent",
	"godpower", "coins", "alarm", "whoosh", "thud", "swish", "tick", "buzz", "beast_hurt", "beast_die", "beast_roar", "typhon_roar", "hydra_roar", "hydra_hiss", "hydra_sear", "hydra_regrow", "beacon_lit",
	"step", "howl", "rain", "tower", "fireball", "fireburst", "wallbreak", "oink", "squeal", "gorgon", "petrify", "moan", "bones", "revel", "wildfire", "gale", "ore", "anvil", "ignite",
	"snuff", "ship", "loss", "parry",
	"standard_dock", "standard_fall", "bless_ares", "bless_athena", "bless_apollo", "bless_hermes", "bless_artemis", "riddle", "riddle_lost",
	"village", "watchtower", "temple", "altar_gift", "race_stone", "race_touch", "race_won", "race_fail", "great_begun", "great_done", "crackle", "blizzard", "plague", "truce", "oathbreak", "wind"]
var _cache: Dictionary = {}
var _takes: Dictionary = {}       # name -> its recordings (empty: synthesised)
var _last_take: Dictionary = {}   # name -> the one heard last, so it is not heard twice running
var _placed: Array = []           # per player: whether what it last played has a place in the world
var _maker: Thread
var _synth: Node
var _stop_making := false
var _players: Array = []
var _next := 0
var _rng := RandomNumberGenerator.new()
var _ambience: AudioStreamPlayer
var _last_play: Dictionary = {}   # name -> msec, so a crowd cannot stack one sound 50 times in a frame
var _chimed := -100000            # msec of the last announcement sound
const CHIMES := ["event_horn", "triumph", "gong", "shimmer", "godpower", "bell", "great_begun", "great_done", "oathbreak", "palladium"]
const CHIME_GAP_MS := 2000
const BLESSINGS := ["bless_ares", "bless_athena", "bless_apollo", "bless_hermes", "bless_artemis"]  # in the order of Holy.GODS
const BUILDINGS := ["village", "watchtower", "temple"]  # by SiteKind (scenery.gd VILLAGE, TOWER, RUIN)
const GAP_MS := 45  # the least time between two of one sound; longer for the big ones below, so a crowd of them stays a sound
const GAPS := {"tower": 130, "fireball": 150, "fireburst": 180, "wallbreak": 400, "anvil": 800, "ignite": 800, "snuff": 800, "ore": 600, "ship": 1500, "loss": 800, "oink": 250}
var _prev_obj: Dictionary = {}    # objective id -> [kind, hp, hidden, flag]
var _last_tick := -1
var _step_t := 0.0
var _step_pos := Vector2.ZERO
var _was_airborne := false
var _bird_t := 4.0
var _growl_t := 1.0
var _drum_t := 0.0
var _winding: Dictionary = {}   # ids gathering themselves to rush, so each cries once
var _hoof_t := 0.0
var _bull_mode := 0             # the Minotaur's last mode (nav.h: 0 patrol, 1 track, 2 charge, 3 stunned)
var _docked: Dictionary = {}     # row ids of Standards already heard arriving at the dock
var _fireballs: Dictionary = {}  # projectile ids of the Hydra's fire in flight: they burst, where a javelin thuds
var _oink_t := 0.0
var _log := OS.get_environment("GORGO_SFX_LOG") != ""   # set it to print every sound played


func _ready() -> void:
	process_mode = Node.PROCESS_MODE_ALWAYS
	_rng.seed = 90210
	for i in POOL:
		var p := AudioStreamPlayer.new()
		add_child(p)
		_players.append(p)
	_limit_master()
	for n: String in NAMES:
		takes(n)
	_ambience = AudioStreamPlayer.new()
	add_child(_ambience)
	enabled = Settings.sound_on
	master_db = Settings.volume_db
	Net.event_received.connect(_on_event)
	Net.command_result.connect(_on_command_result)
	Net.world_updated.connect(_on_world)
	Net.new_match.connect(_forget_match)
	_synth = (get_script() as GDScript).new()  # its own: the noise generator is not to be shared between threads
	_synth._rng.seed = 90210
	_maker = Thread.new()
	_maker.start(_synth._make_all.bind(self), Thread.PRIORITY_LOW)


## Runs on the worker thread, on a synthesiser that is in no tree: hands each sound back to the one that plays them.
func _make_all(player: Node) -> void:
	for n: String in NAMES:
		if player._stop_making:
			break
		if takes(n).is_empty():
			player._keep.call_deferred(n, _build(n))


## A big fight adds many sounds together: keep the sum from breaking up.
func _limit_master() -> void:
	var master := AudioServer.get_bus_index("Master")
	for i in AudioServer.get_bus_effect_count(master):
		if AudioServer.get_bus_effect(master, i) is AudioEffectHardLimiter:
			return
	var limit := AudioEffectHardLimiter.new()
	limit.ceiling_db = -1.0
	AudioServer.add_bus_effect(master, limit)


static func sound_dir() -> String:
	return ProjectSettings.globalize_path("res://").path_join("../assets/sounds").simplify_path()


## The recordings of `name`, empty when it is one of the synthesised ones.
func takes(name: String) -> Array:
	if not _takes.has(name):
		var found: Array = []
		for i in MAX_TAKES:
			var path := sound_dir().path_join("%s_%d.ogg" % [name, i])
			if not FileAccess.file_exists(path):
				break
			found.append(AudioStreamOggVorbis.load_from_file(path))
		_takes[name] = found
	return _takes[name]


## A take of `name` other than the last one heard.
func _take(name: String) -> AudioStream:
	var all := takes(name)
	if all.is_empty():
		return _stream(name)
	var last := int(_last_take.get(name, -1))
	var i := _rng.randi() % all.size()
	if i == last and all.size() > 1:
		i = (i + 1 + _rng.randi() % (all.size() - 1)) % all.size()
	_last_take[name] = i
	return all[i]


## The player for a new sound, or -1 to let it go: a sound out in the world gives way in a crowd, your own never does.
func _voice(name: String, db: float, placed: bool) -> int:
	_placed.resize(POOL)
	var free := -1
	var same := 0
	var world := 0
	var quietest := -1
	for k in POOL:
		var i := (_next + k) % POOL
		var p := _players[i] as AudioStreamPlayer
		if not p.playing:
			if free < 0:
				free = i
			continue
		if _placed[i]:
			world += 1
			if str(p.get_meta("sfx", "")) == name:
				same += 1
			if quietest < 0 or p.volume_db < (_players[quietest] as AudioStreamPlayer).volume_db:
				quietest = i
	if placed and same >= SAME_AT_ONCE:
		return -1
	if placed and world >= WORLD_VOICES or free < 0:
		if quietest < 0:
			return _next if not placed else -1
		return quietest if not placed or db > (_players[quietest] as AudioStreamPlayer).volume_db else -1
	return free


func _keep(name: String, s: AudioStreamWAV) -> void:
	if not _cache.has(name):
		_cache[name] = s


func _unhandled_key_input(event: InputEvent) -> void:
	if not (event is InputEventKey) or not event.pressed or event.echo:
		return
	match event.keycode:
		KEY_F8:
			set_enabled(not enabled)
		KEY_F9:
			master_db = maxf(master_db - 3.0, -30.0)
		KEY_F10:
			master_db = minf(master_db + 3.0, 6.0)
		_:
			return
	Settings.sound_on = enabled
	Settings.volume_db = master_db
	Settings.save()


func _exit_tree() -> void:  # quitting mid-sound: the streams would be listed as leaked
	if _maker != null:
		_stop_making = true
		_maker.wait_to_finish()
		_maker = null
		_synth.free()
	for p in _players + [_ambience]:
		(p as AudioStreamPlayer).stop()
		(p as AudioStreamPlayer).stream = null


func set_enabled(on: bool) -> void:
	enabled = on
	if not enabled:
		_ambience.stop()
		for p in _players:
			(p as AudioStreamPlayer).stop()


## A new world counts its ticks from nothing and hands out the same ids again: what was remembered of the old one would
## sound things that never happened, and silence the birds and beasts for as long as the last match ran.
func _forget_match() -> void:
	_last_tick = -1
	_prev_obj.clear()
	_winding.clear()
	_fireballs.clear()
	_docked.clear()
	_bull_mode = 0
	_was_airborne = false
	_step_t = 0.0
	_hoof_t = 0.0
	_drum_t = 0.0
	_bird_t = 4.0
	_growl_t = 1.0
	_oink_t = 1.0
	_ambience.stop()  # the wind starts again with the next world


# ---- playing ------------------------------------------------------------------------------

## Play `name`; `at` is a world position (x, z in metres) or null for a sound with no place (the interface).
func play(name: String, at: Variant = null, gain_db := 0.0, pitch := 1.0) -> void:
	if not enabled:
		return
	var now := Time.get_ticks_msec()
	if now - int(_last_play.get(name, -10000)) < int(GAPS.get(name, GAP_MS)):
		return
	var db := gain_db + master_db
	if at is Vector2:
		var d := (at as Vector2).distance_to(_listener())
		if d > HEAR_M or not _in_sight(at):
			return
		db -= 20.0 * log(1.0 + d / 18.0) / log(10.0)
	if CHIMES.has(name):  # announcements do not talk over each other: the first is heard, the next is let go
		if now - _chimed < CHIME_GAP_MS:
			return
		_chimed = now
	var at_i := _voice(name, db, at is Vector2) if not _players.is_empty() else -1
	_last_play[name] = now
	if at_i < 0:
		return
	if _log:
		printerr("sfx ", name, " ", snappedf(db, 0.1), " dB")
	var p := _players[at_i] as AudioStreamPlayer
	_next = (at_i + 1) % POOL
	_placed[at_i] = at is Vector2
	p.set_meta("sfx", name)
	p.stream = _take(name)
	p.volume_db = db + VARY_DB * (2.0 * _rng.randf() - 1.0)
	p.pitch_scale = pitch * (0.94 + 0.12 * _rng.randf())
	p.play()


## Short of the source by a little, so a blow on a wall's own face is heard. (The surface is all in sight.)
func _in_sight(at: Vector2) -> bool:
	return not sight.is_valid() or bool(sight.call(_listener(), at.move_toward(_listener(), 0.7)))


## Where the player is listening: the camera for a first-person view, the ground the camera looks at otherwise.
func _listener() -> Vector2:
	var cam := get_viewport().get_camera_3d()
	if cam == null:
		return Vector2.ZERO
	var o := cam.global_position
	var f := -cam.global_basis.z
	if o.y > 6.0 and f.y < -0.2:   # high above the ground, looking down: the point it looks at
		var t := -o.y / f.y
		return Vector2(o.x + f.x * t, o.z + f.z * t)
	return Vector2(o.x, o.z)


# ---- events ------------------------------------------------------------------------------

func _event_name(v: Variant) -> String:
	if typeof(v) == TYPE_STRING:
		return str(v)
	var names := ["fire", "hit", "kill", "standard_planted", "standard_lost", "hero_died", "hero_respawned", "unit_sown", "match_over"]
	var i := int(v)
	return names[i] if i >= 0 and i < names.size() else ""


func _on_event(ev: Variant) -> void:
	if not (ev is Dictionary):
		return
	var t := _event_name(ev.get("type", ev.get("t", "")))
	var x := float(ev.get("x", 0))
	var y := float(ev.get("y", 0))
	var at: Variant = Vector2(x, y) if (x != 0.0 or y != 0.0) else null
	var value := int(ev.get("value", 0))
	match t:
		"fire": play(_shot_of(int(ev.get("a", 0))), at)
		"hit":
			var hero: Array = Net.local_hero()
			if hero.size() > 0 and int(ev.get("a", -1)) == int(hero[0]):
				play("hurt", null, -1.0)  # the Spartan's own wound sounds unlike anyone else's
			else:
				if value < 0:  # turned aside by the Palladium or a guarding tower: nothing was harmed
					play("clank", at, -4.0)
					return
				play("hit", at, -2.0)
				if _spartans_own(ev):
					play("mark", null, -9.0)  # your blow landed: heard at any range, unlike the thump out there
		"kill":
			play("kill", at)
			if _spartans_own(ev):
				play("mark", null, -5.0, 0.6)
			if value >= 100:
				play("crumble", at, -2.0)
			elif value == 10:  # UnitKind::Ballista: timber and bone coming apart
				play("crumble", at, -7.0, 1.4)
		"standard_planted": play("plant", at)
		"standard_lost":  # its owner hears it as a loss, wherever they are looking
			if int(ev.get("b", -1)) == Net.me_player:
				play("loss", null)
			else:
				play("gong", at)
		"hero_died": play("hero_down", at, 2.0)
		"hero_respawned": play("respawn", at)
		"unit_sown": play("horn", at, -6.0)
		"match_over":  # a fanfare for the winner (and for a watcher); the losers hear it go the other way
			var lost := value != 0 and value != int(Net.me_faction) and int(Net.me_faction) in [1, 2, 4, 5, 8]
			play("lament" if lost else "fanfare", null, 2.0)
		"mine_changed":  # (a watch-fire's cue too: value 1 lit, which the beacon itself sounds; 2 put out)
			if value == 2:
				play("snuff", at)
			elif value != 1:
				play("pick", at)
		"blessing": _for_side(ev, BLESSINGS[clampi(value, 0, 4)], at, -3.0)
		"riddle":  # solved by you, or taken from under you
			var mine := int(ev.get("b", -1)) == Net.me_player
			_for_side(ev, "riddle" if mine else "riddle_lost", at, -2.0)
		"scenery":  # the low four bits say which building; the rest of that event's kinds are sales
			if (value & 15) < BUILDINGS.size():
				_for_side(ev, BUILDINGS[value & 15], at, -4.0)
		"shrine_taken": play("bell", at, 1.0)
		"objective_done":
			var row: Array = _prev_obj.get(int(ev.get("a", 0)), [])
			if row.is_empty() or int(row[0]) != 3:  # the riddle stones have their own
				play("triumph", at)
		"war_cry": play("roar", at, 2.0)
		"god_power":
			var power := int(ev.get("a", 0))
			if value != 2:  # the omen gathers
				play("omen", at, 1.0)
			else:
				match power:
					11: play("thunder", at, 4.0)
					4, 15, 16, 19, 21, 23: play("quake", at, -1.0)  # (the densest sound: still the loudest at this gain)
					7: play("beast_roar", at, 3.0, 0.8)
					8: play("bellow", at, 4.0, 0.85)
					20: play("torrent", at, 1.0)
					_: play("godpower", at)
		"bought":  # your own purse only
			if int(ev.get("b", -1)) == Net.me_player:
				play("coins", null)
		"doctrine":  # heard by Thebes and by whoever it is aimed at; to anyone else it is only a line of news
			var id := int(ev.get("a", 0))
			var at_me: int = {1: Net.FACTION_SPARTA, 2: Net.FACTION_SPARTA, 3: Net.FACTION_SPARTA, 4: Net.FACTION_GODS, 5: Net.FACTION_MERCHANTS, 6: Net.FACTION_MERCHANTS, 8: Net.FACTION_THEBES}.get(id, -1)
			if int(Net.me_faction) == (Net.FACTION_ATHENS if id > 5 else Net.FACTION_THEBES) or (value == 1 and int(Net.me_faction) == at_me):
				play("horn" if value == 1 else "gong", null, -3.0 if value == 1 else -10.0)
		"arms_bought": play("coins", at)
		"guard_hired", "import_landed": play("coins", at)
		"offering": play("gong", null, -4.0)
		"pelts_sold": play("coins", at, 1.0)
		"adamant_sold": play("gong", null, -2.0)
		"tanned":
			if int(ev.get("b", -1)) == Net.me_player:
				play("pick", at, -2.0)
		"grain_delivered", "grain_sold":
			if int(ev.get("b", -1)) == Net.me_player:
				play("pick", null, -10.0)
		"raided":
			if int(ev.get("b", -1)) == Net.me_player:
				play("alarm", null)
		"port_sale", "goods_sold": play("coins", at)
		"shop_looted": play("alarm", at)
		"cart_seized":
			if int(Net.me_faction) == Net.FACTION_ATHENS:
				play("loss", null, -3.0)
		"loan":  # (a = 1 offered to you, 4 defaulted)
			var a := int(ev.get("a", 0))
			if int(ev.get("b", -1)) == Net.me_player and a == 1:
				play("bell", null, -10.0)
			elif int(ev.get("b", -1)) == Net.me_player and a == 4:
				play("loss", null, -3.0)
		"proj_launch":  # each weapon by its own sound
			# an enemy's shot setting out from where the Spartan stands is one he has just sent back
			var me: Array = Net.local_hero()
			if int(Net.me_faction) == Net.FACTION_SPARTA and at != null and me.size() > 2 and int(ev.get("b", 0)) / 8 >= 6 \
					and Vector2(float(me[1]), float(me[2])).distance_to(at) < 2.5:
				play("parry", null)
			match int(ev.get("b", 0)) / 8:
				6: play("sling", at, -1.0)      # a slinger's stone coming
				7: play("tower", at, 1.0)        # a tower's bolt
				8:                              # the Hydra's fire
					_fireballs[int(ev.get("a", 0))] = true
					play("fireball", at, 2.0)
				1: play("twang", at, -3.0)
				2: play("whoosh", at, -2.0, 0.65)
				_: play("whoosh", at, -3.0)
		"proj_land":
			if _fireballs.erase(int(ev.get("a", 0))):
				play("fireburst", at, 1.0)
				return
			match int(ev.get("b", 0)):
				0: play("thud", at, -5.0)       # into the ground
				1: play("tock", at)             # off rock or a trunk
				4: play("thud", at)
				8: play("thunder", at, -8.0)  # Zeus' Javelins
		"swing":
			match int(ev.get("b", 0)) / 8:
				3: play("heave", at, -1.0)
				4: play("swish", at, -4.0, 1.35)
				_: play("swish", at, -4.0, 0.85)
		"world_event":
			match int(ev.get("value", 0)):
				1: play("event_horn", null, 1.0)
				2:
					if int(ev.get("a", 0)) == 14:  # the rivers break out
						play("torrent", null, -1.0)
				3: play("triumph", at)
		"adamant": _adamant(int(ev.get("a", 0)), int(ev.get("b", -1)) == Net.me_player, value)
		"pact":  # the cities' shared pact (`b`: 1 offered, 2 signed, 3 met, 4 and 5 missed)
			if int(Net.me_faction) in [Net.FACTION_THEBES, Net.FACTION_ATHENS]:
				match int(ev.get("b", 0)):
					1, 2: play("bell", null, -10.0)
					3: play("triumph", null)
					4, 5: play("loss", null, -3.0)


## Yours is heard wherever you are looking; another's only from near where it happened, and more softly.
func _for_side(ev: Dictionary, name: String, at: Variant, gain_db: float) -> void:
	if int(ev.get("b", -1)) == Net.me_player:
		play(name, null, gain_db)
	else:
		play(name, at, gain_db - 4.0)


## The raw ore's and the sacred fire's news (gorgo::game::OreStep), for whoever the line of news is for: the steps that
## are yours (`mine`), and those told to your side. Everyone else hears nothing of it.
func _adamant(step: int, mine: bool, value: int) -> void:
	var f := int(Net.me_faction)
	var told: bool = mine or (f == Net.FACTION_ATHENS and step <= 4) or (f == Net.FACTION_THEBES and step in [10, 11, 12, 16]) \
			or (f == value and step in [7, 15]) or (f == Net.FACTION_MERCHANTS and step == 17)
	if not told:
		return
	match step:
		1: play("ore", null, -5.0)          # raw ore out of the rock
		2: play("ore", null, -9.0, 0.8)     # it is at the Craftsman
		3, 13, 14: play("anvil", null, -3.0)  # a bar made
		4, 12, 15: play("loss", null, -2.0)
		5, 8: play("ship", null, -5.0)      # a ship is on its way
		6, 9: play("ship", null, -5.0, 1.3)  # it is in
		7: play("coins", null)
		10, 16: play("ignite", null, -4.0)
		11: play("snuff", null, -4.0)
		17: play("bell", null, -10.0)


## What a shot sounds like leaving: a javelin from a hand, a bolt from a Ballista, a heavier one from a tower.
func _shot_of(id: int) -> String:
	for u in Net.render_world.get("units", []):
		if int(u[0]) == id:
			return "ballista" if int(u[5]) == 10 else "throw"  # UnitKind::Ballista
	for b in Net.render_world.get("buildings", []):
		if int(b[0]) == id:
			return "tower" if int(b[4]) == 3 else "throw"  # BuildingKind::Tower
	return "throw"


func _spartans_own(ev: Dictionary) -> bool:
	return int(Net.me_faction) == Net.FACTION_SPARTA and int(ev.get("b", -1)) == Net.me_player


func _on_command_result(m: Dictionary) -> void:
	if str(m.get("result", "ok")) == "ok":
		play("tick", null, -8.0)
	else:
		play("buzz", null, -4.0)


# ---- watching the world ------------------------------------------------------------------

func _on_world() -> void:
	var w: Dictionary = Net.render_world
	if w.is_empty():
		return
	var tick := int(w.get("tick", 0))
	if tick == _last_tick:
		return
	var first := _last_tick < 0  # what already stands in the first world has not just happened
	var dt := 0.0 if _last_tick < 0 else float(tick - _last_tick) / float(maxi(Net.tick_hz, 1))
	_last_tick = tick
	_start_ambience()
	var seen: Dictionary = {}
	for o in w.get("objectives", []):
		var id := int(o[0])
		var kind := int(o[1])
		var at := Vector2(float(o[2]), float(o[3]))
		var hp := int(o[4])
		var hidden := (int(o[5]) & 1) != 0 if kind == 1 else int(o[5]) != 0
		seen[id] = true
		var prev: Array = _prev_obj.get(id, [])
		if kind == 33 and o.size() > 6:  # schema.h kObjBanner: o[5] 2 waiting at the dock, 4 fallen; o[6] whose
			var state := int(o[5])
			if state == 2 and not _docked.has(id):
				_docked[id] = true
				if not first:
					_for_side({"b": int(o[6])}, "standard_dock", at, -3.0)
			elif state == 4 and not first and (prev.is_empty() or int(prev[3]) != 4):
				_for_side({"b": int(o[6])}, "standard_fall", at, -1.0)
		if not prev.is_empty():
			match kind:
				1:   # a beast: hurt when its hp falls, gone when it hides
					if hidden and not bool(prev[2]):
						play("beast_die", at)
					elif hp < int(prev[1]) and not hidden:
						play("beast_hurt", at)
					# the Hydra's stumps (bit 16 = open) close two ways: heads grown back, or seared shut
					if o.size() > 6 and (int(o[6]) & 128) != 0 and not hidden and (int(prev[4]) & 16) != 0 and (int(o[6]) & 16) == 0:
						play("hydra_regrow" if hp > int(prev[1]) else "hydra_sear", at, 4.0)
				6:   # a beacon: the flag is 1 when lit
					if int(o[5]) == 1 and int(prev[3]) != 1:
						play("beacon_lit", at, 1.0)
				35:  # Ares' altar: o[5] counts the gifts, each dearer than the last
					if int(o[5]) > int(prev[3]):
						play("altar_gift", at, 0.0, 1.08 - 0.08 * int(o[5]))
				36:  # Hermes' race: o[5] the lit stone plus one (10: won, 0: dark), o[6] how many are touched
					var lit := int(o[5])
					var was := int(prev[3])
					if lit == 10 and was != 10:
						play("race_won", at)
					elif o.size() > 6 and int(o[6]) > int(prev[4]):
						play("race_touch", at, -2.0, 1.0 + 0.06 * int(o[6]))
					elif lit > 0 and was == 0:
						play("race_stone", at)
					elif lit == 0 and was > 0 and was < 10:
						play("race_fail", at)
				17:  # a Labyrinth shrine: it goes dark as it answers the Spartan
					if int(o[5]) == 1 and int(prev[3]) == 0:
						play("bell", at, 1.0)
		elif kind == 1 and int(w.get("tick", 0)) > 120 and not hidden:
			play("beast_roar", at)
		_prev_obj[id] = [kind, hp, hidden, int(o[5]), int(o[6]) if o.size() > 6 else 0]
	for id in _prev_obj.keys():
		if not seen.has(id):
			_prev_obj.erase(id)
	_footsteps(w, dt)
	_rush_cries(w)
	_voices(w, dt)
	_minotaur_sounds(Net.world.get("monsters", []), dt)


## A cry as something near the Spartan gathers itself to rush him: it may be coming from behind.
func _rush_cries(w: Dictionary) -> void:
	var l = w.get("local", null)
	if int(Net.me_faction) != Net.FACTION_SPARTA or not (l is Dictionary):
		return
	var me := Vector2(float(l.get("x", 0)), float(l.get("y", 0)))
	var now: Dictionary = {}
	for u in w.get("units", []):
		if (int(u[6]) & 0x80) != 0:  # schema.h kFlagWindup
			_cry(now, int(u[0]), Vector2(float(u[1]), float(u[2])), me, "snarl")
	for o in w.get("objectives", []):
		if int(o[1]) == 1 and o.size() > 6 and (int(o[6]) & 8) != 0:  # a beast, winding up
			var cry: String = {1: "snarl", 6: "rattle", 8: "screech", 10: "rattle"}.get(FpsModels.beast_kind(o), "beast_roar")
			_cry(now, int(o[0]), Vector2(float(o[2]), float(o[3])), me, cry)
		if int(o[1]) == 1 and o.size() > 6 and FpsModels.beast_kind(o) == 8 and (int(o[6]) & 16) != 0:  # a harpy with your purse
			_cry(now, -int(o[0]), Vector2(float(o[2]), float(o[3])), me, "snatch")
	_winding = now


func _cry(now: Dictionary, id: int, at: Vector2, me: Vector2, name: String) -> void:
	now[id] = true
	if not _winding.has(id) and at.distance_to(me) < 20.0:
		play(name, at, 2.0)


## The Minotaur is heard before it is seen: his tread alone comes through the walls, louder the nearer he is and quicker
## when he is after someone. His bellow, like everything else, needs a clear line (play()).
func _minotaur_sounds(monsters: Array, dt: float) -> void:
	for mo in monsters:
		if int(mo[6]) != 3:
			continue
		var at := Vector2(float(mo[1]), float(mo[2])) / 100.0
		var mode := int(mo[4])
		var hunting := mode == 1 or mode == 2
		if mode == 4:  # pawing at a wall he means to come through
			if _bull_mode != 4:
				play("bellow", at, 9.0, 0.8)
			_hoof_t += dt
			if _hoof_t >= 0.24:
				_hoof_t = 0.0
				_tread(at, 1.25)
			_bull_mode = mode
			continue
		if hunting and _bull_mode != 1 and _bull_mode != 2 and _bull_mode != 4:
			play("bellow", at, 5.0)
		elif mode == 2 and (_bull_mode == 1 or _bull_mode == 3):  # he was after you already, and now puts his head down: that is heard too
			play("bellow", at, 5.0, 1.35)
		_bull_mode = mode
		if (int(mo[5]) & 1) == 0:  # standing still
			_hoof_t = 0.0
			continue
		_hoof_t += dt
		if _hoof_t >= (0.34 if hunting else 0.68):
			_hoof_t = 0.0
			_tread(at, 1.0)


## One footfall of his, by distance alone: walls do not stop it.
func _tread(at: Vector2, pitch: float) -> void:
	var d := at.distance_to(_listener())
	if d > STEP_HEAR_M:
		return
	var far := clampf((d - 3.0) / (STEP_HEAR_M - 3.0), 0.0, 1.0)
	var db := lerpf(9.0, -22.0, sqrt(far))
	play("hoof", null, db, 0.72 * pitch)
	play("thud", null, db - 3.0, 0.5)  # the floor under it
	bull_stepped.emit(at)


## What is near has a voice: beasts growl now and then, a drummer drums, and the open country has its birds.
func _voices(w: Dictionary, dt: float) -> void:
	var here := _listener()
	_ambience.volume_db = -80.0 if here.x >= 4000.0 else -22.0 + master_db  # no wind under the ground
	_bird_t -= dt
	if _bird_t <= 0.0:
		_bird_t = _rng.randf_range(5.0, 13.0)
		if here.x < 4000.0:  # not in the Labyrinth (kMazeWorldX)
			play("bird" if _rng.randf() < 0.6 else "cicada", null, -19.0, _rng.randf_range(0.8, 1.2))
	_oink_t -= dt
	if _oink_t <= 0.0:
		_oink_t = _rng.randf_range(0.7, 2.0)
		if Circe.active(w):  # one pig at a time, from among those near
			var near: Array = []
			for u in w.get("units", []):
				var at := Vector2(float(u[1]), float(u[2]))
				if at.distance_to(here) < 45.0:
					near.append(at)
			if not near.is_empty():
				play("oink" if _rng.randf() < 0.85 else "squeal", near[_rng.randi() % near.size()], -2.0, _rng.randf_range(0.85, 1.25))
	_growl_t -= dt
	if _growl_t <= 0.0:
		_growl_t = _rng.randf_range(2.5, 5.0)
		for o in w.get("objectives", []):
			var at := Vector2(float(o[2]), float(o[3]))
			if int(o[1]) == 1 and (int(o[5]) & 1) == 0 and o.size() > 6 and (int(o[6]) & 128) != 0 and at.distance_to(here) < 45.0:
				play("hydra_hiss", at, 3.0, _rng.randf_range(0.9, 1.1))  # five mouths: heard from farther than a beast
				break
			if int(o[1]) == 1 and (int(o[5]) & 1) == 0 and at.distance_to(here) < 30.0:
				var bony: bool = o.size() > 6 and FpsModels.beast_kind(o) == 10  # the Spartoi, and the restless dead
				play("bones" if bony else "growl", at, 0.0, _rng.randf_range(0.8, 1.15))
				break
	_drum_t -= dt
	if _drum_t <= 0.0:
		_drum_t = 0.6
		for u in w.get("units", []):
			var at := Vector2(float(u[1]), float(u[2]))
			if int(u[5]) == 6 and at.distance_to(here) < 45.0:  # UnitKind::Drummer
				play("drum", at, 2.0)
				break


## The Spartan's own steps, from the predicted position the bridge sends as `local`.
func _footsteps(w: Dictionary, dt: float) -> void:
	var l = w.get("local", null)
	if not (l is Dictionary) or not bool(l.get("alive", false)):
		return
	var p := Vector2(float(l.get("x", 0)), float(l.get("y", 0)))
	var hero: Array = Net.local_hero()  # (the flag knows the ground under him; z alone is height above the sea)
	var airborne := hero.size() > 7 and (int(hero[7]) & 16) != 0
	if airborne != _was_airborne:
		_was_airborne = airborne
		play("jump" if airborne else "land", null, -9.0 if airborne else -5.0)
	var speed := p.distance_to(_step_pos) / maxf(dt, 0.001) if dt > 0.0 else 0.0
	_step_pos = p
	if speed > 14.0 or speed < 1.0 or airborne:
		_step_t = 0.0
		return
	_step_t += dt
	if _step_t >= 0.5 - clampf(speed / 40.0, 0.0, 0.18):
		_step_t = 0.0
		play("step", null, -10.0)


func _start_ambience() -> void:
	if _ambience.playing or not enabled:
		return
	_ambience.stream = _stream("wind")
	_ambience.volume_db = -22.0 + master_db
	_ambience.play()


# ---- synthesis ---------------------------------------------------------------------------

func _stream(name: String) -> AudioStreamWAV:
	if _cache.has(name):
		return _cache[name]
	var s := _build(name)
	_cache[name] = s
	return s


func _build(name: String) -> AudioStreamWAV:
	var b: PackedFloat32Array
	match name:
		"throw":     # a javelin leaving the hand: a short rising whoosh
			b = _buf(0.28)
			_noise(b, 0.0, 0.26, 0.5, 0.25, 9.0, 0.05)
			_tone(b, 0.0, 0.1, 380.0, 220.0, 0.25, 0, 14.0)
		"hit":       # flesh and wood: a low thump with a crack on top
			b = _buf(0.3)
			_tone(b, 0.0, 0.22, 150.0, 55.0, 0.8, 0, 14.0)
			_noise(b, 0.0, 0.1, 0.6, 0.55, 28.0, 0.0)
		"kill":
			b = _buf(0.55)
			_tone(b, 0.0, 0.45, 200.0, 45.0, 0.8, 0, 7.0)
			_noise(b, 0.0, 0.3, 0.5, 0.4, 12.0, 0.0)
			_tone(b, 0.05, 0.4, 90.0, 40.0, 0.5, 1, 6.0)
		"hurt":      # a blow landing on you: a grunt and a dull knock
			b = _buf(0.28)
			_tone(b, 0.0, 0.2, 190.0, 110.0, 0.6, 1, 11.0)
			_noise(b, 0.0, 0.07, 0.7, 0.2, 30.0, 0.0)
		"rattle":    # the manticore's quills standing up: a quickening dry rattle
			b = _buf(0.7)
			for i in 10:
				_noise(b, 0.07 * i - 0.0022 * i * i, 0.04, 0.55, 0.7, 40.0, 0.0)
		"screech":   # a harpy about to stoop on you
			b = _buf(0.45)
			_tone(b, 0.0, 0.4, 1500.0, 800.0, 0.35, 1, 4.0)
			_noise(b, 0.0, 0.35, 0.25, 0.8, 5.0, 0.02)
		"snatch":    # coins gone: a jingle and a cackle
			b = _buf(0.7)
			for i in 4:
				_tone(b, 0.06 * i, 0.12, 1900.0 + 240.0 * (i % 2), 1800.0, 0.35, 0, 30.0)
			for i in 3:
				_tone(b, 0.3 + 0.11 * i, 0.09, 1100.0, 750.0, 0.3, 1, 12.0)
		"snarl":     # someone about to spring: a short rising shout
			b = _buf(0.35)
			_tone(b, 0.0, 0.3, 160.0, 300.0, 0.6, 1, 5.0)
			_noise(b, 0.0, 0.25, 0.4, 0.3, 8.0, 0.04)
		"mark":      # your own blow landing: a small dry tick
			b = _buf(0.08)
			_tone(b, 0.0, 0.07, 1500.0, 1100.0, 0.5, 0, 45.0)
			_noise(b, 0.0, 0.015, 0.4, 0.8, 80.0, 0.0)
		"trap_arm":   # stone grinding on stone under the floor, then a catch
			b = _buf(0.6)
			_noise(b, 0.0, 0.5, 0.45, 0.12, 2.0, 0.08)
			_tone(b, 0.0, 0.45, 70.0, 95.0, 0.35, 1, 2.0)
			_noise(b, 0.45, 0.05, 0.8, 0.7, 50.0, 0.0)
		"trap_spikes":  # iron leaving its sheaths
			b = _buf(0.4)
			_noise(b, 0.0, 0.14, 0.8, 0.85, 20.0, 0.0)
			_tone(b, 0.02, 0.35, 1250.0, 1180.0, 0.35, 0, 10.0)
			_tone(b, 0.02, 0.3, 1870.0, 1800.0, 0.2, 0, 13.0)
		"trap_fire":    # a rush of flame
			b = _buf(0.7)
			_noise(b, 0.0, 0.65, 0.8, 0.22, 3.0, 0.07)
			_noise(b, 0.0, 0.5, 0.35, 0.6, 6.0, 0.03)
		"sling":     # a sling's whirr and snap
			b = _buf(0.3)
			_noise(b, 0.0, 0.2, 0.4, 0.5, 4.0, 0.12)
			_noise(b, 0.2, 0.05, 0.7, 0.8, 50.0, 0.0)
		"ballista":  # a heavy string let go
			b = _buf(0.45)
			_tone(b, 0.0, 0.35, 110.0, 80.0, 0.7, 1, 9.0)
			_noise(b, 0.0, 0.06, 0.7, 0.3, 40.0, 0.0)
		"tock":      # a point on stone
			b = _buf(0.12)
			_tone(b, 0.0, 0.08, 620.0, 380.0, 0.4, 0, 40.0)
			_noise(b, 0.0, 0.03, 0.6, 0.6, 60.0, 0.0)
		"growl":     # a beast, somewhere near
			b = _buf(0.8)
			_tone(b, 0.0, 0.75, 75.0, 55.0, 0.5, 1, 2.5)
			_tone(b, 0.0, 0.75, 81.0, 62.0, 0.35, 2, 2.5)
			_noise(b, 0.0, 0.7, 0.25, 0.1, 2.0, 0.1)
		"drum":      # the Theban war drum
			b = _buf(0.4)
			_tone(b, 0.0, 0.35, 85.0, 58.0, 0.9, 0, 9.0)
			_noise(b, 0.0, 0.05, 0.4, 0.25, 40.0, 0.0)
		"bird":      # two chirps
			b = _buf(0.45)
			_tone(b, 0.0, 0.09, 2600.0, 3400.0, 0.35, 0, 12.0)
			_tone(b, 0.17, 0.12, 3200.0, 2500.0, 0.3, 0, 10.0)
		"cicada":    # a dry buzz that swells and goes
			b = _buf(1.6)
			_noise(b, 0.0, 1.6, 0.25, 0.9, 0.0, 0.6)
			for i in b.size():
				var t := float(i) / RATE
				b[i] *= sin(PI * t / 1.6) * (0.55 + 0.45 * signf(sin(TAU * 38.0 * t)))
		"bash":      # the aspis driven forward
			b = _buf(0.28)
			_noise(b, 0.0, 0.2, 0.5, 0.22, 10.0, 0.05)
			_tone(b, 0.05, 0.18, 150.0, 80.0, 0.5, 0, 18.0)
		"ready":     # another weapon to hand
			b = _buf(0.2)
			_noise(b, 0.0, 0.08, 0.4, 0.6, 30.0, 0.01)
			_tone(b, 0.06, 0.1, 900.0, 700.0, 0.2, 0, 30.0)
		"creak":     # a bow being drawn
			b = _buf(0.7)
			_tone(b, 0.0, 0.65, 90.0, 190.0, 0.22, 2, 1.0)
			_noise(b, 0.0, 0.65, 0.2, 0.3, 1.0, 0.3)
		"jump":      # sandals pushing off
			b = _buf(0.16)
			_noise(b, 0.0, 0.14, 0.5, 0.18, 16.0, 0.02)
			_tone(b, 0.0, 0.12, 120.0, 210.0, 0.25, 0, 18.0)
		"land":      # coming down under arms: a thump and the chink of bronze
			b = _buf(0.3)
			_tone(b, 0.0, 0.2, 100.0, 48.0, 0.7, 0, 16.0)
			_noise(b, 0.0, 0.09, 0.5, 0.2, 30.0, 0.0)
			_bell(b, 0.03, 1900.0, 0.12, 30.0)
		"clank", "parry":     # a javelin off a shield
			b = _buf(0.45)
			_bell(b, 0.0, 780.0, 0.6, 9.0)
			_noise(b, 0.0, 0.04, 0.6, 0.7, 45.0, 0.0)
		"twang":     # a bowstring
			b = _buf(0.3)
			_tone(b, 0.0, 0.25, 240.0, 215.0, 0.55, 1, 14.0)
			_noise(b, 0.0, 0.03, 0.4, 0.6, 40.0, 0.0)
		"heave":     # a maul coming round and down
			b = _buf(0.45)
			_noise(b, 0.0, 0.3, 0.6, 0.12, 6.0, 0.08)
			_tone(b, 0.18, 0.25, 110.0, 45.0, 0.7, 0, 12.0)
		"crumble":   # a building falling: long rumbling noise
			b = _buf(1.0)
			_noise(b, 0.0, 0.95, 0.9, 0.08, 3.0, 0.02)
			_tone(b, 0.0, 0.8, 70.0, 38.0, 0.6, 0, 3.0)
		"hoof":      # something very heavy setting a foot down
			b = _buf(0.35)
			_tone(b, 0.0, 0.3, 75.0, 32.0, 0.9, 0, 11.0)
			_noise(b, 0.0, 0.06, 0.5, 0.25, 45.0, 0.0)
		"bellow":    # a bull's voice in a stone hall
			b = _buf(1.5)
			_tone(b, 0.0, 1.3, 130.0, 62.0, 0.6, 1, 1.6)
			_tone(b, 0.05, 1.3, 196.0, 90.0, 0.35, 1, 2.0)
			_noise(b, 0.0, 1.4, 0.4, 0.08, 2.0, 0.1)
		"plant":     # a standard driven into the ground, a bronze clank
			b = _buf(0.7)
			_tone(b, 0.0, 0.12, 120.0, 60.0, 0.8, 0, 25.0)
			_bell(b, 0.02, 520.0, 0.5, 5.0)
		"hammer":    # a mallet on timber: a knock with a little iron in it
			b = _buf(0.18)
			_tone(b, 0.0, 0.1, 240.0, 150.0, 0.6, 0, 34.0)
			_noise(b, 0.0, 0.04, 0.55, 0.6, 70.0, 0.0)
			_bell(b, 0.0, 1150.0, 0.12, 30.0)
		"gong":
			b = _buf(1.4)
			_bell(b, 0.0, 150.0, 0.7, 2.4)
			_bell(b, 0.0, 227.0, 0.4, 2.8)
		"thebes_select":  # a skin drum, once
			b = _buf(0.22)
			_tone(b, 0.0, 0.2, 110.0, 72.0, 0.7, 0, 16.0)
			_noise(b, 0.0, 0.05, 0.25, 0.4, 40.0, 0.0)
		"thebes_order":   # twice
			b = _buf(0.34)
			for i in 2:
				_tone(b, 0.13 * i, 0.18, 120.0 - 25.0 * i, 70.0 - 10.0 * i, 0.7, 0, 16.0)
				_noise(b, 0.13 * i, 0.04, 0.25, 0.4, 40.0, 0.0)
		"athens_select":  # a plucked lyre string
			b = _buf(0.4)
			_tone(b, 0.0, 0.38, 587.0, 587.0, 0.4, 1, 11.0)
			_tone(b, 0.0, 0.3, 1174.0, 1174.0, 0.15, 0, 14.0)
		"athens_order":   # two strings, rising
			b = _buf(0.5)
			_tone(b, 0.0, 0.3, 587.0, 587.0, 0.4, 1, 12.0)
			_tone(b, 0.11, 0.36, 880.0, 880.0, 0.4, 1, 10.0)
		"hero_down":
			b = _buf(1.0)
			_tone(b, 0.0, 0.9, 330.0, 70.0, 0.6, 1, 3.2)
			_noise(b, 0.0, 0.2, 0.4, 0.3, 12.0, 0.0)
		"respawn":
			b = _buf(0.9)
			for i in 4:
				_bell(b, 0.09 * i, 440.0 * pow(1.26, i), 0.35, 5.0)
		"palladium":  # Athena's image moves: a low bronze knell under three rising, shimmering notes
			b = _buf(1.6)
			_tone(b, 0.0, 1.5, 98.0, 98.0, 0.35, 0, 2.0)
			_tone(b, 0.0, 0.7, 392.0, 392.0, 0.3, 0, 3.5)
			_tone(b, 0.22, 0.7, 523.0, 523.0, 0.3, 0, 3.5)
			_tone(b, 0.44, 1.1, 659.0, 664.0, 0.35, 0, 2.5)
			_tone(b, 0.46, 1.1, 1318.0, 1330.0, 0.1, 0, 3.0)
		"event_horn":  # something is happening on the map: two rising horn calls
			b = _buf(1.1)
			_tone(b, 0.0, 0.45, 131.0, 147.0, 0.5, 1, 2.5)
			_tone(b, 0.5, 0.55, 165.0, 196.0, 0.5, 1, 2.2)
			_tone(b, 0.5, 0.55, 330.0, 392.0, 0.15, 0, 3.0)
		"horn":      # a low war horn
			b = _buf(0.9)
			_tone(b, 0.0, 0.85, 98.0, 110.0, 0.5, 1, 2.2)
			_tone(b, 0.0, 0.85, 196.0, 220.0, 0.2, 1, 2.6)
		"lament":    # the match is lost: three falling horn notes
			b = _buf(1.8)
			var low := [262.0, 220.0, 165.0]
			for i in low.size():
				_tone(b, 0.35 * i, 0.5 if i < 2 else 1.0, low[i], low[i] * 0.97, 0.5, 1, 2.0)
		"fanfare":
			b = _buf(2.0)
			var notes := [392.0, 392.0, 523.0, 659.0, 784.0]
			var starts := [0.0, 0.25, 0.5, 0.8, 1.15]
			for i in notes.size():
				_tone(b, starts[i], 0.5 if i < 4 else 0.8, notes[i], notes[i], 0.35, 1, 2.2)
				_tone(b, starts[i], 0.5 if i < 4 else 0.8, notes[i] * 2.0, notes[i] * 2.0, 0.12, 0, 3.0)
		"pick":      # a pick on rock: two quick clinks
			b = _buf(0.35)
			for i in 2:
				_tone(b, 0.12 * i, 0.08, 1600.0, 900.0, 0.5, 0, 40.0)
				_noise(b, 0.12 * i, 0.05, 0.5, 0.7, 50.0, 0.0)
		"bell":
			b = _buf(1.6)
			_bell(b, 0.0, 660.0, 0.5, 2.6)
			_bell(b, 0.0, 990.0, 0.3, 3.0)
			_bell(b, 0.0, 1320.0, 0.15, 3.4)
		"triumph":
			b = _buf(1.1)
			for i in 4:
				_bell(b, 0.1 * i, 523.0 * pow(1.2599, i), 0.35, 4.0)
		"roar":      # a war cry: growling noise under a falling saw
			b = _buf(1.2)
			_noise(b, 0.0, 1.0, 0.5, 0.12, 2.5, 0.08)
			_tone(b, 0.0, 1.0, 180.0, 90.0, 0.5, 1, 2.0)
			_tone(b, 0.0, 1.0, 94.0, 70.0, 0.4, 1, 2.0)
		"shimmer":   # a rising chime, for the moonstone
			b = _buf(1.2)
			for i in 5:
				_bell(b, 0.07 * i, 784.0 * pow(1.1225, i), 0.22, 3.5)
		"omen":      # the sky swelling: a low rumble that climbs for the length of the warning
			b = _buf(2.5)
			_tone(b, 0.0, 2.4, 40.0, 130.0, 0.6, 0, 0.4)
			_tone(b, 0.0, 2.4, 61.0, 196.0, 0.3, 1, 0.5)
			_noise(b, 0.0, 2.4, 0.45, 0.05, 0.3, 1.8)
		"thunder":
			b = _buf(1.6)
			_noise(b, 0.0, 1.5, 0.9, 0.06, 2.0, 0.05)
			_noise(b, 0.0, 0.08, 0.9, 0.8, 40.0, 0.0)
		"quake":
			b = _buf(1.8)
			_noise(b, 0.0, 1.7, 0.8, 0.04, 1.6, 0.2)
			_tone(b, 0.0, 1.7, 45.0, 30.0, 0.8, 0, 1.4)
		"torrent":   # a river breaking loose: water rushing in and on
			b = _buf(2.4)
			_noise(b, 0.0, 2.3, 0.8, 0.22, 0.9, 0.7)
			_noise(b, 0.2, 2.0, 0.5, 0.05, 1.0, 0.4)
		"godpower":
			b = _buf(1.4)
			_tone(b, 0.0, 1.2, 220.0, 880.0, 0.3, 0, 2.2)
			_tone(b, 0.0, 1.2, 330.0, 1320.0, 0.2, 0, 2.6)
			_noise(b, 0.0, 0.9, 0.2, 0.4, 3.0, 0.3)
		"coins":
			b = _buf(0.5)
			for i in 3:
				_tone(b, 0.07 * i, 0.12, 2400.0 + 300.0 * i, 2400.0 + 300.0 * i, 0.3, 0, 22.0)
				_tone(b, 0.07 * i, 0.12, 3600.0 + 400.0 * i, 3600.0 + 400.0 * i, 0.15, 0, 26.0)
		"alarm":
			b = _buf(0.7)
			for i in 3:
				_tone(b, 0.22 * i, 0.16, 880.0, 880.0, 0.35, 2, 6.0)
		"whoosh":
			b = _buf(0.5)
			_noise(b, 0.0, 0.5, 0.45, 0.15, 3.5, 0.2)
		"thud":
			b = _buf(0.4)
			_tone(b, 0.0, 0.3, 90.0, 40.0, 0.9, 0, 10.0)
			_noise(b, 0.0, 0.2, 0.5, 0.15, 14.0, 0.0)
		"swish":
			b = _buf(0.22)
			_noise(b, 0.0, 0.2, 0.5, 0.4, 10.0, 0.03)
		"tick":
			b = _buf(0.06)
			_tone(b, 0.0, 0.05, 1100.0, 1100.0, 0.4, 0, 60.0)
		"buzz":
			b = _buf(0.22)
			_tone(b, 0.0, 0.2, 140.0, 120.0, 0.45, 2, 6.0)
		"beast_hurt":
			b = _buf(0.4)
			_tone(b, 0.0, 0.3, 420.0, 240.0, 0.5, 1, 8.0)
			_noise(b, 0.0, 0.2, 0.3, 0.35, 10.0, 0.0)
		"beast_die":
			b = _buf(0.8)
			_tone(b, 0.0, 0.7, 330.0, 70.0, 0.55, 1, 4.0)
			_noise(b, 0.0, 0.4, 0.3, 0.2, 6.0, 0.0)
		"beast_roar":
			b = _buf(0.9)
			_noise(b, 0.0, 0.8, 0.45, 0.1, 3.0, 0.1)
			_tone(b, 0.0, 0.8, 150.0, 100.0, 0.5, 1, 2.5)
		"typhon_roar":  # Typhon: a bellow from under the earth, a hundred hissing throats and a rumble of storm
			b = _buf(2.2)
			_tone(b, 0.0, 1.9, 72.0, 38.0, 0.7, 1, 1.1)
			_tone(b, 0.1, 1.7, 110.0, 55.0, 0.45, 1, 1.3)
			_tone(b, 0.2, 1.2, 233.0, 150.0, 0.2, 1, 2.0)
			_noise(b, 0.0, 2.1, 0.4, 0.06, 1.2, 0.15)
			for i in 4:
				_noise(b, 0.15 + 0.35 * i, 0.6, 0.22, 0.75, 3.0, 0.25)
		"hydra_roar":   # its waking: a long low bellow with hissing over it, heard across the land
			b = _buf(2.6)
			_tone(b, 0.0, 2.2, 95.0, 52.0, 0.6, 1, 1.2)
			_tone(b, 0.15, 2.0, 141.0, 80.0, 0.35, 1, 1.4)
			_noise(b, 0.0, 2.4, 0.3, 0.12, 1.5, 0.2)
			for i in 3:
				_noise(b, 0.5 + 0.45 * i, 0.7, 0.25, 0.7, 3.0, 0.3)
		"hydra_hiss":   # several heads at once: overlapping hisses over a low gurgle
			b = _buf(1.4)
			for i in 3:
				_noise(b, 0.18 * i, 0.8, 0.28, 0.75 - 0.12 * i, 3.0, 0.15)
			_tone(b, 0.0, 1.2, 75.0, 55.0, 0.35, 1, 2.0)
		"hydra_sear":   # bronze on a raw neck: a sharp sizzle that dies away
			b = _buf(0.9)
			_noise(b, 0.0, 0.85, 0.8, 0.9, 4.0, 0.01)
			_noise(b, 0.0, 0.2, 0.5, 0.3, 14.0, 0.0)
		"hydra_regrow":  # wet, rising: the necks knit and the heads wake
			b = _buf(1.2)
			for i in 4:
				_tone(b, 0.12 * i, 0.3, 90.0 + 35.0 * i, 220.0 + 70.0 * i, 0.35, 0, 7.0)
				_noise(b, 0.12 * i, 0.18, 0.25, 0.08, 12.0, 0.02)
			_noise(b, 0.5, 0.6, 0.3, 0.7, 4.0, 0.1)
		"beacon_lit":
			b = _buf(1.0)
			_noise(b, 0.0, 0.9, 0.5, 0.06, 2.2, 0.35)
			_tone(b, 0.0, 0.7, 150.0, 300.0, 0.3, 0, 3.0)
			_bell(b, 0.3, 880.0, 0.25, 4.0)
		"step":
			b = _buf(0.12)
			_noise(b, 0.0, 0.1, 0.5, 0.2, 30.0, 0.0)
			_tone(b, 0.0, 0.08, 90.0, 60.0, 0.4, 0, 30.0)
		"howl":      # a wolf, far off: a rising call that holds and falls
			b = _buf(1.6)
			_tone(b, 0.0, 0.45, 290.0, 520.0, 0.35, 0, 0.6)
			_tone(b, 0.43, 0.7, 520.0, 500.0, 0.4, 0, 0.3)
			_tone(b, 1.1, 0.45, 500.0, 330.0, 0.3, 0, 2.5)
		"rain":      # a loopable bed: hiss and patter
			b = _buf(3.0)
			_noise(b, 0.0, 3.0, 0.45, 0.55, 0.0, 0.0)
			for i in 260:
				_noise(b, _rng.randf() * 2.95, 0.015, 0.35, 0.8, 180.0, 0.0)
			return _wav(b, true)
		"tower":     # a tower's great bow: a heavier string than the Ballista's, the frame's knock, the bolt tearing off
			b = _buf(0.6)
			_tone(b, 0.0, 0.4, 165.0, 62.0, 0.65, 1, 8.0)
			_noise(b, 0.0, 0.05, 0.8, 0.65, 45.0, 0.0)
			_noise(b, 0.04, 0.5, 0.35, 0.4, 7.0, 0.06)
			_bell(b, 0.0, 420.0, 0.12, 22.0)
		"fireball":  # a gout of fire spat: a rush with crackling in it
			b = _buf(0.8)
			_noise(b, 0.0, 0.75, 0.6, 0.14, 3.0, 0.1)
			_tone(b, 0.0, 0.5, 120.0, 60.0, 0.3, 1, 5.0)
			_crackle(b, 0.05, 0.6, 16, 0.4)
		"fireburst":  # and bursting where it lands
			b = _buf(0.7)
			_tone(b, 0.0, 0.3, 100.0, 40.0, 0.7, 0, 11.0)
			_noise(b, 0.0, 0.6, 0.7, 0.2, 6.0, 0.0)
			_crackle(b, 0.08, 0.55, 14, 0.4)
		"wallbreak":  # horns through a stone wall: the crack, the weight behind it, and blocks tumbling
			b = _buf(1.6)
			_noise(b, 0.0, 0.12, 0.9, 0.75, 25.0, 0.0)
			_tone(b, 0.0, 0.9, 72.0, 30.0, 0.8, 0, 4.0)
			_noise(b, 0.0, 1.2, 0.55, 0.07, 2.5, 0.0)
			for i in 14:
				var t := 0.08 + 0.085 * i + 0.04 * _rng.randf()
				_tone(b, t, 0.08, _rng.randf_range(180.0, 420.0), 110.0, 0.4 * (1.0 - i / 18.0), 0, 40.0)
				_noise(b, t, 0.05, 0.5 * (1.0 - i / 18.0), 0.4, 50.0, 0.0)
		"oink":      # two short grunts
			b = _buf(0.34)
			for i in 2:
				_tone(b, 0.15 * i, 0.12, 190.0, 130.0, 0.5, 2, 12.0)
				_noise(b, 0.15 * i, 0.1, 0.45, 0.2, 18.0, 0.01)
		"squeal":    # a pig that has seen what is coming
			b = _buf(0.9)
			var from := [620.0, 1100.0, 1450.0, 1150.0]
			var to := [1100.0, 1450.0, 1150.0, 780.0]
			for i in from.size():
				_tone(b, 0.17 * i, 0.19, from[i], to[i], 0.3, 1, 1.5)
				_tone(b, 0.17 * i, 0.19, from[i] * 1.04, to[i] * 1.04, 0.2, 2, 2.0)
			_noise(b, 0.0, 0.75, 0.15, 0.7, 2.0, 0.1)
		"gorgon":    # snakes, many of them, over one cold low note
			b = _buf(1.8)
			for i in 6:
				_noise(b, 0.13 * i, 0.75, 0.2, 0.82 - 0.05 * i, 3.5, 0.18)
			_bell(b, 0.1, 104.0, 0.45, 1.8)
			_tone(b, 0.0, 1.6, 62.0, 55.0, 0.3, 1, 1.0)
		"petrify":   # flesh to stone: grinding that slows to a dead knock
			b = _buf(1.2)
			_noise(b, 0.0, 0.8, 0.65, 0.1, 1.5, 0.15)
			_crackle(b, 0.0, 0.75, 30, 0.35)
			_tone(b, 0.8, 0.35, 90.0, 38.0, 0.8, 0, 9.0)
			_noise(b, 0.8, 0.07, 0.7, 0.45, 40.0, 0.0)
		"moan":      # the dead getting up: hollow voices out of step, and bones
			b = _buf(2.4)
			_tone(b, 0.0, 1.9, 118.0, 86.0, 0.3, 1, 0.8)
			_tone(b, 0.25, 1.9, 146.0, 104.0, 0.22, 1, 0.9)
			_tone(b, 0.5, 1.7, 97.0, 70.0, 0.28, 0, 0.8)
			_noise(b, 0.0, 2.2, 0.22, 0.06, 0.8, 0.8)
			for i in 9:
				_noise(b, 0.3 + 0.17 * i + 0.08 * _rng.randf(), 0.03, 0.4, 0.5, 70.0, 0.0)
		"bones":     # one of the dead, near: a dry clatter
			b = _buf(0.5)
			for i in 7:
				var t := 0.06 * i + 0.02 * _rng.randf()
				_tone(b, t, 0.04, _rng.randf_range(700.0, 1300.0), 500.0, 0.3, 0, 70.0)
				_noise(b, t, 0.02, 0.45, 0.6, 100.0, 0.0)
		"revel":     # a reed pipe lurching over a skin drum
			b = _buf(1.8)
			var tune := [392.0, 523.0, 466.0, 587.0, 523.0, 349.0]
			for i in tune.size():
				_tone(b, 0.23 * i + 0.03 * (i % 2), 0.26, tune[i], tune[i] * 0.96, 0.22, 2, 3.0)
				_tone(b, 0.23 * i, 0.14, 110.0, 70.0, 0.6 if i % 3 == 0 else 0.35, 0, 18.0)
		"wildfire":  # a great fire catching: a rising rush full of snaps
			b = _buf(2.4)
			_noise(b, 0.0, 2.3, 0.7, 0.12, 0.8, 0.9)
			_noise(b, 0.3, 2.0, 0.3, 0.5, 1.2, 0.5)
			_tone(b, 0.0, 1.8, 50.0, 80.0, 0.35, 1, 0.9)
			_crackle(b, 0.2, 2.1, 60, 0.5)
		"gale":      # the north wind coming down: a swell with a thin whistle
			b = _buf(2.6)
			_noise(b, 0.0, 2.5, 0.75, 0.09, 0.7, 1.0)
			_noise(b, 0.2, 2.2, 0.3, 0.55, 1.0, 1.1)
			_tone(b, 0.5, 1.0, 640.0, 980.0, 0.09, 0, 0.8)
			_tone(b, 1.45, 1.0, 980.0, 700.0, 0.08, 0, 1.8)
		"ore":       # something rare struck out of the rock: a clink that keeps ringing
			b = _buf(1.2)
			_noise(b, 0.0, 0.04, 0.6, 0.7, 60.0, 0.0)
			_bell(b, 0.0, 1180.0, 0.4, 5.0)
			_bell(b, 0.14, 1570.0, 0.25, 5.0)
		"anvil":     # a bar beaten out: three blows of a hammer on the anvil
			b = _buf(1.3)
			for i in 3:
				_noise(b, 0.2 * i, 0.03, 0.55, 0.7, 80.0, 0.0)
				_bell(b, 0.2 * i, 830.0, 0.25 + 0.08 * i, 14.0 if i < 2 else 5.0)
		"ignite":    # the sacred fire taking hold
			b = _buf(1.2)
			_noise(b, 0.0, 1.1, 0.65, 0.1, 2.5, 0.12)
			_tone(b, 0.0, 0.6, 90.0, 170.0, 0.3, 0, 4.0)
			_crackle(b, 0.1, 1.0, 20, 0.4)
			_bell(b, 0.15, 660.0, 0.15, 4.0)
		"snuff":     # and going out: a hiss that sinks
			b = _buf(1.0)
			_noise(b, 0.0, 0.5, 0.55, 0.7, 5.0, 0.0)
			_noise(b, 0.1, 0.85, 0.4, 0.15, 4.0, 0.05)
			_tone(b, 0.0, 0.7, 220.0, 70.0, 0.25, 0, 4.0)
		"ship":      # a ship's conch across the water
			b = _buf(1.5)
			_tone(b, 0.0, 0.6, 147.0, 150.0, 0.45, 1, 1.5)
			_tone(b, 0.55, 0.9, 196.0, 192.0, 0.45, 1, 2.0)
			_noise(b, 0.0, 1.4, 0.12, 0.1, 1.0, 0.2)
		"loss":      # something of yours gone: two low strokes, the second lower
			b = _buf(1.5)
			_bell(b, 0.0, 246.0, 0.5, 4.0)
			_bell(b, 0.35, 185.0, 0.55, 3.0)
		"great_begun":  # a city sets out on a great work: slow drums and a climbing call
			b = _buf(2.2)
			for i in 3:
				_tone(b, 0.42 * i, 0.3, 92.0, 55.0, 0.75, 0, 11.0)
				_noise(b, 0.42 * i, 0.05, 0.3, 0.3, 40.0, 0.0)
			_tone(b, 0.2, 0.7, 147.0, 147.0, 0.3, 1, 2.0)
			_tone(b, 0.85, 1.2, 220.0, 220.0, 0.35, 1, 1.8)
		"great_done":  # and finishes it: the gong, then horns and bronze together
			b = _buf(2.6)
			_bell(b, 0.0, 110.0, 0.5, 1.8)
			var call := [220.0, 277.0, 330.0]
			for i in call.size():
				_tone(b, 0.35 + 0.22 * i, 1.6 - 0.22 * i, call[i], call[i], 0.22, 1, 1.4)
				_bell(b, 0.35 + 0.22 * i, call[i] * 4.0, 0.12, 4.0)
		"crackle":   # a loopable bed: a fire burning out in the country
			b = _buf(4.0)
			_noise(b, 0.0, 4.0, 0.35, 0.06, 0.0, 0.0)
			_crackle(b, 0.0, 3.9, 110, 0.55)
			return _wav(b, true)
		"blizzard":  # a loopable bed: a hard wind that rises and drops
			b = _buf(6.0)
			_noise(b, 0.0, 6.0, 0.55, 0.12, 0.0, 0.0)
			_noise(b, 0.0, 6.0, 0.14, 0.6, 0.0, 0.0)
			for i in b.size():
				var t := float(i) / RATE
				b[i] *= 0.6 + 0.3 * sin(TAU * t / 3.0) + 0.1 * sin(TAU * t / 1.5 + 2.0)
			return _wav(b, true)
		"plague":    # a sour low drone, and people coughing
			b = _buf(2.4)
			_tone(b, 0.0, 2.3, 73.0, 69.0, 0.35, 1, 0.6)
			_tone(b, 0.0, 2.3, 104.0, 97.0, 0.2, 1, 0.7)
			for i in [0.35, 0.55, 1.25, 1.75, 1.92]:
				_noise(b, i, 0.13, 0.7, 0.25, 25.0, 0.01)
				_tone(b, i, 0.1, 210.0, 120.0, 0.25, 1, 20.0)
		"truce":     # the Games proclaimed: three clear pipes over a struck bronze
			b = _buf(2.2)
			var peace := [392.0, 494.0, 587.0]
			for i in peace.size():
				_tone(b, 0.28 * i, 1.8 - 0.28 * i, peace[i], peace[i], 0.2, 1, 1.3)
			_bell(b, 0.0, 294.0, 0.3, 2.5)
			_bell(b, 0.84, 784.0, 0.2, 3.0)
		"oathbreak":  # a cracked gong, and a harsh horn
			b = _buf(1.6)
			_bell(b, 0.0, 147.0, 0.55, 3.0)
			_bell(b, 0.0, 156.0, 0.5, 3.2)
			_noise(b, 0.0, 0.2, 0.6, 0.6, 18.0, 0.0)
			_tone(b, 0.15, 0.8, 233.0, 175.0, 0.35, 2, 2.5)
		"standard_dock":  # the Standard ashore: a crate set down and two calls of a bronze horn
			b = _buf(1.3)
			_tone(b, 0.0, 0.2, 110.0, 55.0, 0.7, 0, 16.0)
			_noise(b, 0.0, 0.08, 0.5, 0.3, 35.0, 0.0)
			_tone(b, 0.18, 0.3, 196.0, 196.0, 0.4, 1, 3.0)
			_tone(b, 0.5, 0.7, 294.0, 294.0, 0.45, 1, 2.5)
		"standard_fall":  # the pole striking the ground, and its bronze ringing lower
			b = _buf(1.2)
			_noise(b, 0.0, 0.12, 0.7, 0.4, 25.0, 0.0)
			_tone(b, 0.0, 0.25, 120.0, 50.0, 0.7, 0, 14.0)
			_bell(b, 0.03, 620.0, 0.4, 7.0)
			_bell(b, 0.24, 415.0, 0.35, 5.0)
		"bless_ares":    # two war-drum strokes and blades crossed
			b = _buf(1.1)
			for i in 2:
				_tone(b, 0.25 + 0.2 * i, 0.3, 95.0, 55.0, 0.8, 0, 11.0)
			_noise(b, 0.65, 0.06, 0.5, 0.8, 50.0, 0.0)
			_bell(b, 0.65, 1040.0, 0.3, 7.0)
		"bless_athena":  # her owl, then a clear note of bronze
			b = _buf(1.5)
			_tone(b, 0.25, 0.18, 420.0, 390.0, 0.45, 0, 4.0)
			_tone(b, 0.5, 0.35, 420.0, 360.0, 0.45, 0, 4.0)
			_bell(b, 0.85, 784.0, 0.3, 5.0)
		"bless_apollo":  # a run up his lyre
			b = _buf(1.4)
			var strings := [392.0, 494.0, 587.0, 784.0]
			for i in strings.size():
				_tone(b, 0.25 + 0.11 * i, 0.6, strings[i], strings[i], 0.65, 1, 7.0)
		"bless_hermes":  # winged sandals: quick beats climbing
			b = _buf(1.0)
			for i in 7:
				_noise(b, 0.25 + 0.065 * i, 0.05, 0.4, 0.3 + 0.08 * i, 30.0, 0.01)
				_tone(b, 0.25 + 0.065 * i, 0.08, 500.0 + 110.0 * i, 600.0 + 110.0 * i, 0.22, 0, 20.0)
		"bless_artemis":  # a hunting horn's call and a bowstring
			b = _buf(1.4)
			_tone(b, 0.25, 0.25, 349.0, 349.0, 0.7, 1, 2.5)
			_tone(b, 0.5, 0.6, 523.0, 520.0, 0.75, 1, 2.5)
			_tone(b, 1.1, 0.2, 240.0, 215.0, 0.7, 1, 16.0)
		"riddle":        # stone turning in the lock, then three notes up
			b = _buf(1.6)
			_noise(b, 0.0, 0.45, 0.45, 0.12, 2.0, 0.08)
			for i in 3:
				_bell(b, 0.4 + 0.18 * i, 440.0 * pow(1.335, i), 0.3, 4.0)
		"riddle_lost":   # the same stone, and the notes going down without you
			b = _buf(1.4)
			_noise(b, 0.0, 0.45, 0.45, 0.1, 2.0, 0.08)
			for i in 3:
				_tone(b, 0.4 + 0.2 * i, 0.35, 392.0 * pow(0.794, i), 370.0 * pow(0.794, i), 0.4, 0, 6.0)
		"village":       # a knock at a wooden door and a friendly pluck
			b = _buf(0.8)
			for i in 2:
				_tone(b, 0.13 * i, 0.09, 230.0, 160.0, 0.6, 0, 35.0)
				_noise(b, 0.13 * i, 0.03, 0.4, 0.4, 70.0, 0.0)
			_tone(b, 0.32, 0.4, 523.0, 523.0, 0.3, 1, 9.0)
			_tone(b, 0.42, 0.36, 659.0, 659.0, 0.3, 1, 9.0)
		"watchtower":    # a ladder creaking and the lookout's short pipe
			b = _buf(0.9)
			_tone(b, 0.0, 0.35, 120.0, 175.0, 0.25, 2, 2.0)
			_noise(b, 0.0, 0.35, 0.2, 0.3, 2.0, 0.1)
			_tone(b, 0.38, 0.14, 740.0, 740.0, 0.3, 1, 3.0)
			_tone(b, 0.54, 0.32, 988.0, 988.0, 0.3, 1, 4.0)
		"temple":        # one soft stroke in an empty hall, with its echo
			b = _buf(1.8)
			_bell(b, 0.0, 349.0, 0.35, 3.0)
			_bell(b, 0.28, 349.0, 0.12, 4.0)
			_noise(b, 0.0, 1.5, 0.08, 0.06, 1.5, 0.5)
		"altar_gift":    # Ares takes it: a heart beating twice under a dark stroke of bronze
			b = _buf(1.3)
			for i in 2:
				_tone(b, 0.2 * i, 0.18, 80.0, 48.0, 0.8, 0, 18.0)
			_bell(b, 0.42, 196.0, 0.45, 4.0)
		"race_stone":    # a stone lights
			b = _buf(0.3)
			_tone(b, 0.0, 0.28, 880.0, 1320.0, 0.35, 0, 9.0)
		"race_touch":    # touched in time
			b = _buf(0.18)
			_tone(b, 0.0, 0.16, 660.0, 990.0, 0.4, 1, 18.0)
			_noise(b, 0.0, 0.02, 0.35, 0.7, 80.0, 0.0)
		"race_won":      # Hermes pleased: a quick run to a high bell
			b = _buf(1.2)
			for i in 5:
				_tone(b, 0.07 * i, 0.12, 523.0 * pow(1.189, i), 523.0 * pow(1.189, i), 0.3, 1, 8.0)
			_bell(b, 0.36, 1319.0, 0.3, 5.0)
		"race_fail":     # the light goes out: two dull falling notes
			b = _buf(0.6)
			_tone(b, 0.0, 0.25, 260.0, 220.0, 0.75, 1, 8.0)
			_tone(b, 0.2, 0.35, 180.0, 130.0, 0.75, 1, 7.0)
		"wind":      # a loopable bed: slow-moving low noise
			b = _buf(6.0)
			_noise(b, 0.0, 6.0, 0.7, 0.03, 0.0, 0.0)
			# swell it with two slow sines and make the ends meet
			var n := b.size()
			for i in n:
				var t := float(i) / RATE
				var m := 0.6 + 0.25 * sin(TAU * t / 6.0) + 0.15 * sin(TAU * t / 3.0 + 1.0)
				b[i] *= m
			return _wav(b, true)
		_:
			b = _buf(0.1)
	return _wav(b, false)


func _buf(seconds: float) -> PackedFloat32Array:
	var b := PackedFloat32Array()
	b.resize(int(RATE * seconds))
	return b


## A pitched tone from `t0` for `dur` seconds, its frequency sweeping f0 to f1. shape 0 sine, 1 saw-ish (soft), 2 square-ish.
## `decay` is the exponential fall per second; a short attack avoids clicks.
func _tone(b: PackedFloat32Array, t0: float, dur: float, f0: float, f1: float, amp: float, shape: int, decay: float) -> void:
	var start := int(t0 * RATE)
	var n := int(dur * RATE)
	var phase := 0.0
	for i in n:
		var k := start + i
		if k >= b.size():
			break
		var u := float(i) / maxf(n - 1, 1)
		var f := lerpf(f0, f1, u)
		phase += f / RATE
		var ph := phase - floorf(phase)
		var v := sin(TAU * ph)
		if shape == 1:
			v = 0.6 * v + 0.4 * (2.0 * ph - 1.0) * 0.8
		elif shape == 2:
			v = 0.5 * v + 0.5 * (1.0 if ph < 0.5 else -1.0) * 0.6
		var env := exp(-decay * float(i) / RATE) * minf(1.0, float(i) / (RATE * 0.004)) * minf(1.0, float(n - i) / (RATE * 0.01))
		b[k] += v * amp * env


## Filtered noise. `lp` 0..1 is the one-pole low-pass coefficient (small = dull and rumbling, near 1 = hissy);
## `swell` > 0 fades it in over that many seconds, like a gust.
func _noise(b: PackedFloat32Array, t0: float, dur: float, amp: float, lp: float, decay: float, swell: float) -> void:
	var start := int(t0 * RATE)
	var n := int(dur * RATE)
	var y := 0.0
	for i in n:
		var k := start + i
		if k >= b.size():
			break
		y += (_rng.randf() * 2.0 - 1.0 - y) * lp
		var t := float(i) / RATE
		var env := exp(-decay * t) * minf(1.0, float(i) / (RATE * 0.003)) * minf(1.0, float(n - i) / (RATE * 0.02))
		if swell > 0.0:
			env *= minf(1.0, t / swell)
		b[k] += y * amp * env * (1.0 + 2.5 * (1.0 - lp))


## `n` small snaps of burning wood (or grit) scattered over `span` seconds from `t0`.
func _crackle(b: PackedFloat32Array, t0: float, span: float, n: int, amp: float) -> void:
	for i in n:
		_noise(b, t0 + _rng.randf() * span, 0.012, amp * _rng.randf_range(0.4, 1.0), 0.6, 200.0, 0.0)


## A struck bell or bar: a fundamental and inharmonic partials, ringing out.
func _bell(b: PackedFloat32Array, t0: float, f: float, amp: float, decay: float) -> void:
	_tone(b, t0, 1.6, f, f, amp, 0, decay)
	_tone(b, t0, 1.2, f * 2.76, f * 2.76, amp * 0.4, 0, decay * 1.6)
	_tone(b, t0, 0.9, f * 5.4, f * 5.4, amp * 0.18, 0, decay * 2.4)


func _wav(b: PackedFloat32Array, loop: bool) -> AudioStreamWAV:
	var peak := 0.001
	for v in b:
		peak = maxf(peak, absf(v))
	var gain := 0.9 / peak if peak > 0.9 else 1.0
	var data := PackedByteArray()
	data.resize(b.size() * 2)
	for i in b.size():
		data.encode_s16(i * 2, int(clampf(b[i] * gain, -1.0, 1.0) * 32767.0))
	var w := AudioStreamWAV.new()
	w.format = AudioStreamWAV.FORMAT_16_BITS
	w.mix_rate = RATE
	w.stereo = false
	w.data = data
	if loop:
		w.loop_mode = AudioStreamWAV.LOOP_FORWARD
		w.loop_begin = 0
		w.loop_end = b.size()
	return w
