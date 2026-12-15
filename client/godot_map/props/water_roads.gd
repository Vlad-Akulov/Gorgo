class_name WaterRoads
extends RefCounted
## Rivers, roads, fords and cliffs of the asymmetric map: roads_rivers.json plus
## overlay.bin (one byte per tile: 0 none, 1 river, 2 road, 3 ford/bridge, 4 cliff).
## overlay.bin is checked against the sha256 in roads_rivers.json before use.
## Overlay data is gameplay (rivers and cliffs block feet); the flora drawn from
## it is cosmetic.

const NONE := 0
const RIVER := 1
const ROAD := 2
const FORD := 3
const CLIFF := 4

var errors: PackedStringArray = PackedStringArray()
var overlay: PackedByteArray = PackedByteArray()
var width: int = 0
var height: int = 0
var doc: Dictionary = {}


static func load_dir(dir: String, map: MapData) -> WaterRoads:
	var w := WaterRoads.new()
	w._load(dir, map)
	return w


func ok() -> bool:
	return errors.is_empty()


func at(tx: int, ty: int) -> int:
	if tx < 0 or ty < 0 or tx >= width or ty >= height:
		return NONE
	return overlay[ty * width + tx]


func _load(dir: String, map: MapData) -> void:
	var jp := dir.path_join("roads_rivers.json")
	if not FileAccess.file_exists(jp):
		errors.append("roads_rivers.json missing in %s" % dir)
		return
	var parsed: Variant = JSON.parse_string(FileAccess.get_file_as_string(jp))
	if typeof(parsed) != TYPE_DICTIONARY:
		errors.append("roads_rivers.json unreadable")
		return
	doc = parsed
	var info: Dictionary = doc.get("overlay", {})
	var fp := dir.path_join(str(info.get("file", "")))
	if str(info.get("file", "")).contains("..") or not FileAccess.file_exists(fp):
		errors.append("overlay file missing or unsafe")
		return
	var want := str(info.get("sha256", "")).to_lower()
	var got := FileAccess.get_sha256(fp)
	if want != got:
		errors.append("overlay.bin sha256 mismatch (roads_rivers.json %s, file %s); refusing to load" % [want, got])
		return
	overlay = FileAccess.get_file_as_bytes(fp)
	width = map.width
	height = map.height
	if overlay.size() != width * height:
		errors.append("overlay.bin has %d bytes, expected %d" % [overlay.size(), width * height])
		overlay = PackedByteArray()
