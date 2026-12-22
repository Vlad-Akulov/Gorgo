extends SceneTree
## Headless test for scripts/sfx.gd: every sound builds, is audible and not clipped to nothing.
##   godot --headless --path client --script tests/test_sfx.gd

const NAMES := ["thebes_select", "thebes_order", "athens_select", "athens_order", "throw", "hit", "kill", "crumble", "plant", "gong", "hero_down", "respawn", "horn", "event_horn", "fanfare", "pick", "bell",
	"triumph", "roar", "daimon", "thunder", "quake", "godpower", "coins", "alarm", "whoosh", "thud", "swish", "tick", "buzz",
	"beast_hurt", "beast_die", "beast_roar", "beacon_lit", "step", "wind"]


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
		if peak < 2000 or secs < 0.05:
			failures += 1
			print("FAIL: ", n, " peak ", peak, " secs ", secs)
	print("sfx: ", NAMES.size(), " sounds built, failures ", failures)
	quit(1 if failures > 0 else 0)
