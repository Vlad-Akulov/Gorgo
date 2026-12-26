extends SceneTree
## Headless test for scripts/sfx.gd: every sound builds, is audible and not clipped to nothing.
##   godot --headless --path client --script tests/test_sfx.gd



func _initialize() -> void:
	var s: Node = load("res://scripts/sfx.gd").new()   # loaded here: it names the Net autoload, which is only known once the tree runs
	s._rng.seed = 1
	var failures := 0
	# Every sound _build knows must be in NAMES, or it is made mid-match, on the frame that first plays it.
	var source := (s.get_script() as GDScript).source_code
	var body := source.substr(source.find("func _build("), source.find("func _buf(") - source.find("func _build("))
	var label := RegEx.create_from_string('(?m)^\t\t("[a-z_0-9]+"(?:, *"[a-z_0-9]+")*):')
	var word := RegEx.create_from_string('[a-z_0-9]+')
	for m in label.search_all(body):
		for w_ in word.search_all(m.get_string(1)):
			if not w_.get_string() in s.NAMES:
				failures += 1
				print("FAIL: ", w_.get_string(), " is not in sfx.gd NAMES")
	for n in s.NAMES:
		var w: AudioStreamWAV = s._stream(n)
		var peak := 0
		var d := w.data
		for i in range(0, d.size(), 2):
			peak = maxi(peak, absi(d.decode_s16(i)))
		var secs := float(d.size() / 2) / float(w.mix_rate)
		var sum := 0.0
		for i in range(0, mini(d.size(), int(0.4 * w.mix_rate) * 2), 2):
			sum += pow(d.decode_s16(i) / 32767.0, 2)
		if OS.get_environment("SFX_LEVELS") != "":
			print("level ", n, " peak ", snappedf(peak / 32767.0, 0.01), " rms ", snappedf(sqrt(sum / (mini(d.size(), int(0.4 * w.mix_rate) * 2) / 2)), 0.001))
		if peak < 2000 or secs < 0.05:
			failures += 1
			print("FAIL: ", n, " peak ", peak, " secs ", secs)
	# The Minotaur: silent standing still, hooves as it walks, one bellow as it starts after someone.
	root.add_child(s)
	await process_frame
	s._minotaur_sounds([[1, 0, 0, 0, 0, 0, 3]], 1.0)
	var quiet: bool = not s._last_play.has("hoof")
	s._minotaur_sounds([[1, 0, 0, 0, 0, 1, 3]], 1.0)
	s._minotaur_sounds([[1, 0, 0, 0, 2, 1, 3]], 1.0)
	if not quiet or not s._last_play.has("hoof") or not s._last_play.has("bellow"):
		failures += 1
		print("FAIL: the Minotaur's sounds ", s._last_play.keys())
	# The Hydra: heads growing back and stumps seared shut each have their own sound.
	var net: Node = root.get_node("Net")
	var tick := 1
	for step in [[60, 128 | 16, "", 4], [80, 128, "hydra_regrow", 0], [60, 128 | 16, "", 4], [60, 128, "hydra_sear", 0]]:
		tick += 1
		s._last_play.clear()
		net.render_world = {"tick": tick, "objectives": [[7, 1, 0.0, 0.0, step[0], 0, step[1]]], "units": []}
		s._on_world()
		if step[2] != "" and not s._last_play.has(step[2]):
			failures += 1
			print("FAIL: the Hydra's ", step[2], " did not sound: ", s._last_play.keys())
	# The sacred fire's news sounds for the side its line is for, and nobody else; the Hydra's fire bursts where it lands.
	net.me_faction = net.FACTION_THEBES
	for step in [[10, "ignite"], [11, "snuff"], [8, ""]]:
		s._last_play.clear()
		s._on_event({"type": "adamant", "a": step[0], "b": 250, "value": 0})
		if s._last_play.keys() != ([step[1]] if step[1] != "" else []):
			failures += 1
			print("FAIL: ore step ", step[0], " to Thebes sounded ", s._last_play.keys())
	s._last_play.clear()
	s._on_event({"type": "proj_launch", "a": 91, "b": 8 * 8})
	s._on_event({"type": "proj_land", "a": 91, "b": 0})
	s._on_event({"type": "proj_land", "a": 92, "b": 0})
	if not s._last_play.has("fireburst") or not s._last_play.has("thud"):
		failures += 1
		print("FAIL: fire and javelin landing ", s._last_play.keys())
	# The newer features: yours and another's, the watch-fire put out, the Standard's row, the Labyrinth's two rooms.
	net.me_player = 1
	for step in [[{"type": "blessing", "b": 1, "value": 2}, "bless_apollo"], [{"type": "riddle", "b": 1, "value": 0}, "riddle"],
			[{"type": "riddle", "b": 2, "value": 0}, "riddle_lost"], [{"type": "scenery", "b": 1, "value": 1 | (8 << 4)}, "watchtower"],
			[{"type": "scenery", "b": 1, "value": 5}, ""], [{"type": "mine_changed", "value": 2}, "snuff"], [{"type": "mine_changed", "value": 1}, ""]]:
		s._last_play.clear()
		s._chimed = -100000
		s._on_event(step[0])
		if s._last_play.keys() != ([step[1]] if step[1] != "" else []):
			failures += 1
			print("FAIL: ", step[0], " sounded ", s._last_play.keys())
	s._forget_match()
	var rows := [  # [objective rows of one world, what it should sound]
		[[], ""], [[[9, 33, 0.0, 0.0, 0, 2, 1]], "standard_dock"], [[[9, 33, 0.0, 0.0, 0, 3, 1]], ""], [[[9, 33, 0.0, 0.0, 0, 4, 1]], "standard_fall"],
		[[[5, 35, 0.0, 0.0, 0, 0, 0], [6, 36, 0.0, 0.0, 0, 0, 0]], ""], [[[5, 35, 0.0, 0.0, 0, 1, 0], [6, 36, 0.0, 0.0, 0, 0, 0]], "altar_gift"],
		[[[6, 36, 0.0, 0.0, 0, 3, 0]], "race_stone"], [[[6, 36, 0.0, 0.0, 0, 5, 1]], "race_touch"], [[[6, 36, 0.0, 0.0, 0, 0, 0]], "race_fail"],
		[[[6, 36, 0.0, 0.0, 0, 10, 8]], "race_won"]]
	for step in rows:
		tick += 1
		s._last_play.clear()
		net.render_world = {"tick": tick, "objectives": step[0], "units": []}
		s._on_world()
		var heard: Array = s._last_play.keys().filter(func(n: String) -> bool: return n.begins_with("standard") or n.begins_with("race") or n.begins_with("altar"))
		if heard != ([step[1]] if step[1] != "" else []):
			failures += 1
			print("FAIL: rows ", step[0], " sounded ", heard)
	# Recordings: what is heard all match has several takes, none is heard twice running, and a crowd stays a sound.
	for n in ["land", "step", "jump", "throw", "hit", "mark", "hurt", "kill", "bash", "clank"]:
		if s.takes(n).size() < 5:
			failures += 1
			print("FAIL: ", n, " has ", s.takes(n).size(), " takes")
	for n in s.NAMES:
		for take: AudioStream in s.takes(n):
			if take == null or take.get_length() < 0.05 or take.get_length() > 4.0:
				failures += 1
				print("FAIL: a take of ", n, " is missing, too short or too long")
	var before: AudioStream = null
	for i in 40:
		var now: AudioStream = s._take("land")
		if now == before:
			failures += 1
			print("FAIL: the same landing twice running")
			break
		before = now
	for i in 12:
		s._last_play.clear()
		s.play("hit", Vector2(1, 1))
	var ringing: int = s._players.filter(func(p: AudioStreamPlayer) -> bool: return p.playing and str(p.get_meta("sfx", "")) == "hit").size()
	if ringing > s.SAME_AT_ONCE:
		failures += 1
		print("FAIL: ", ringing, " of one sound at once")
	s._last_play.clear()
	s.play("land")
	if not s._players.any(func(p: AudioStreamPlayer) -> bool: return str(p.get_meta("sfx", "")) == "land"):
		failures += 1
		print("FAIL: your own sound gave way to the crowd")
	print("sfx: ", s.NAMES.size(), " sounds built, failures ", failures)
	quit(1 if failures > 0 else 0)
