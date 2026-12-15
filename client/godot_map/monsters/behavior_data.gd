class_name BehaviorData
extends RefCounted
## Per-monster behaviour from assets/behavior/*.json (docs/monster-behavior.md).
## The client uses it for route speed and pause, so it follows the same mapping as
## the server: speed_cmps = round(speed_mps.patrol * 100), pause_ticks = round(pause_s * tick_hz).
## A [min, max] pause uses min: a randomised pause is a server decision the client
## cannot see, so the shortest one is the safe lower bound for display.

var entries: Dictionary = {}  # entity -> behaviour dict
var errors: PackedStringArray = PackedStringArray()


static func load_dir(assets_dir: String) -> BehaviorData:
	var b := BehaviorData.new()
	var dir := assets_dir.path_join("behavior")
	var da := DirAccess.open(dir)
	if da == null:
		return b  # no behaviour data: callers fall back to defaults
	for f in da.get_files():
		if not f.ends_with(".json"):
			continue
		var parsed: Variant = JSON.parse_string(FileAccess.get_file_as_string(dir.path_join(f)))
		if typeof(parsed) != TYPE_DICTIONARY:
			b.errors.append("%s unreadable" % f)
			continue
		for k in parsed:
			if b.entries.has(k):
				b.errors.append("%s: duplicate entity %s" % [f, k])
			b.entries[k] = parsed[k]
	return b


func has(entity: String) -> bool:
	return entries.has(entity)


func speed_cmps(entity: String, fallback: int) -> int:
	if not entries.has(entity):
		return fallback
	var v := roundi(float(entries[entity].get("speed_mps", {}).get("patrol", 0.0)) * 100.0)
	return v if v > 0 else fallback


func pause_ticks(entity: String, hz: int, fallback: int) -> int:
	if not entries.has(entity) or not entries[entity].has("pause_s"):
		return fallback
	var p: Variant = entries[entity]["pause_s"]
	var secs := float(p[0]) if typeof(p) == TYPE_ARRAY else float(p)
	return maxi(0, roundi(secs * hz))
