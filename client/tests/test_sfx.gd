extends SceneTree
## Headless test for scripts/sfx.gd: every sound builds, is audible and not clipped to nothing.
##   godot --headless --path client --script tests/test_sfx.gd

const NAMES := ["hammer", "thebes_select", "thebes_order", "athens_select", "athens_order", "throw", "hit", "kill", "crumble", "plant", "gong", "hero_down", "respawn", "horn", "event_horn", "fanfare", "pick", "bell",
	"triumph", "roar", "daimon", "thunder", "quake", "godpower", "coins", "alarm", "whoosh", "thud", "swish", "tick", "buzz",
	"beast_hurt", "beast_die", "beast_roar", "beacon_lit", "step", "wind", "hoof", "bellow", "swarm", "torrent",
	"hydra_hiss", "hydra_sear", "hydra_regrow", "hydra_roar", "howl", "rain",
	"tower", "fireball", "fireburst", "wallbreak", "oink", "squeal", "gorgon", "petrify", "moan", "bones", "revel", "wildfire", "gale", "crackle", "blizzard",
	"ore", "anvil", "ignite", "snuff", "ship", "loss", "great_begun", "great_done", "plague", "truce", "oathbreak"]


func _initialize() -> void:
	var s: Node = load("res://scripts/sfx.gd").new()   # loaded here: it names the Net autoload, which is only known once the tree runs
	s._rng.seed = 1
	var failures := 0
	for n in NAMES:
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
	print("sfx: ", NAMES.size(), " sounds built, failures ", failures)
	quit(1 if failures > 0 else 0)
