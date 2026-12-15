class_name MapScatter
extends RefCounted
## Reads maps/<name>/scatter.bin (cosmetic, client-only decoration: never
## replicated, never part of match state). Verified against the sha256 in
## kinds.json before use. Records: {kind: String, group: String, pos: Vector2 (m), yaw: float, scale: float}.

var errors: PackedStringArray = PackedStringArray()
var records: Array = []


static func load_dir(dir: String) -> MapScatter:
	var s := MapScatter.new()
	s._load(dir)
	return s


func ok() -> bool:
	return errors.is_empty()


func _load(dir: String) -> void:
	var kinds_path := dir.path_join("kinds.json")
	var bin_path := dir.path_join("scatter.bin")
	if not FileAccess.file_exists(kinds_path) or not FileAccess.file_exists(bin_path):
		errors.append("scatter files missing in %s" % dir)
		return
	var kinds: Variant = JSON.parse_string(FileAccess.get_file_as_string(kinds_path))
	if typeof(kinds) != TYPE_DICTIONARY:
		errors.append("kinds.json unreadable")
		return
	var want := str(kinds.get("scatter_sha256", "")).to_lower()
	var got := FileAccess.get_sha256(bin_path)
	if want != got:
		errors.append("scatter.bin sha256 mismatch (kinds.json %s, file %s); refusing to load" % [want, got])
		return
	var data := FileAccess.get_file_as_bytes(bin_path)
	if data.size() < 28 or data.slice(0, 4).get_string_from_ascii() != "GSCT":
		errors.append("scatter.bin: bad header")
		return
	var n_kinds := data.decode_u16(6)
	var n := data.decode_u32(8)
	if data.size() != 28 + n * 7 or n != int(kinds.get("records", -1)):
		errors.append("scatter.bin: size or record count does not match kinds.json")
		return
	var defs: Array = kinds["kinds"]
	if defs.size() != n_kinds:
		errors.append("scatter.bin: kind count mismatch")
		return
	records.resize(n)
	for i in n:
		var o := 28 + i * 7
		var k := data[o]
		if k >= defs.size():
			errors.append("scatter.bin: record %d has unknown kind %d" % [i, k])
			records.clear()
			return
		records[i] = {
			"kind": str(defs[k]["name"]), "group": str(defs[k]["group"]),
			"pos": Vector2(data.decode_u16(o + 1), data.decode_u16(o + 3)) * 0.1,
			"yaw": data[o + 5] / 256.0 * TAU, "scale": data[o + 6] / 128.0,
		}
