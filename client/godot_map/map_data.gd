class_name MapData
extends RefCounted
## Loads and validates a Gorgo map in either format and exposes one uniform API.
##
## Formats (see docs/world-map.md, docs/prototype.md):
##  * "grid":  maps/proto0.json, ASCII rows for terrain and regions.
##  * "layers": maps/<name>/map.json plus raw byte layers terrain.bin,
##    height.bin, region.bin (one byte per tile, row-major from the north-west)
##    whose sha256 is checked against map.json. A mismatch refuses the load.
##
## Coordinates: world metres, x east, y south, origin at the north-west corner.
## Godot space: X = x, Z = y, Y = height (up).

const FORMAT_GRID := "grid"
const FORMAT_LAYERS := "layers"

## Default terrain colours by terrain name (flat colours, placeholder art).
const TERRAIN_COLORS := {
	"deep_sea": Color(0.05, 0.16, 0.38),
	"shallow_sea": Color(0.12, 0.36, 0.58),
	"water": Color(0.12, 0.30, 0.55),
	"beach": Color(0.86, 0.80, 0.55),
	"plain": Color(0.45, 0.65, 0.28),
	"grass": Color(0.45, 0.65, 0.28),
	"forest": Color(0.12, 0.40, 0.17),
	"hill": Color(0.55, 0.48, 0.28),
	"mountain": Color(0.52, 0.52, 0.55),
}
const SEA_NAMES := ["deep_sea", "shallow_sea", "water"]

var format_kind: String = ""
var source_path: String = ""
var map_name: String = ""
var map_id: String = ""
var seed_value: int = 0
var width: int = 0            ## tiles
var height: int = 0           ## tiles
var tile_m: float = 1.0       ## metres per tile
var height_scale: float = 1.0 ## metres per height byte

var terrain := PackedByteArray()   ## terrain type id per tile
var _char_to_id := {}              ## legend character -> terrain type id (grid maps)

## Replaces the terrain from rows of legend characters (the Gods reshape the ground during a match).
func set_terrain_rows(rows: PackedStringArray) -> void:
	for y in height:
		for x in width:
			terrain[y * width + x] = _char_to_id[rows[y][x]]
var heights := PackedByteArray()   ## raw height bytes (empty => flat 0)
var region := PackedByteArray()    ## region index per tile (empty if none)

## Array of {id:int, name:String, walkable:bool, buildable:bool, sailable:bool, color:Color}
var terrain_types: Array[Dictionary] = []
## Array of {index:int, id:String, name:String, kind:String, center:Vector2, faction:String, goods:Dictionary, neighbors:Array}
var regions: Array[Dictionary] = []
## faction -> {region:String, capital:Vector2, harbor:Vector2}  (metres)
var homes: Dictionary = {}
## Array of {id:String, a:String, b:String, waypoints:Array[Vector2]}
var sea_lanes: Array[Dictionary] = []
## Array of {id, tier, species, home, position:Vector2 (or INF if roaming), route:Array[Vector2], closed:bool, layer}
var monsters: Array[Dictionary] = []
## Generic point features in metres: {type, position:Vector2, region:String}
var features: Array[Dictionary] = []
## A generated map lists the solid things standing on it: {entity, position:Vector2 (metres), yaw, scale}.
var props: Array[Dictionary] = []
var lists_props := false
var sea_level_m: float = 0.5
## Array of {id:String, region:String, position:Vector2, faces:String} (archipelago and later maps).
var harbors: Array[Dictionary] = []
## Raw `storms` object of the map (archipelago): tick_hz, season_ticks, seasons, schedule[]. Empty if none.
var storms: Dictionary = {}
## Parsed `siege` object (Troy), {} if the map has none; see _parse_siege() for the keys.
var siege: Dictionary = {}

## A gate counts as "on the wall" when it is within this many metres of the polygon (the generator
## places each gate exactly on a polygon edge, rounded to 0.1 m).
const SIEGE_GATE_TOLERANCE_M := 0.5
const SIEGE_PHASES := ["sieged", "breaching", "fallen"]

## Optional override of height_at(Vector2) -> float, for a host that has its own ground
## (the prototype client's MapView), so props stand on the surface that is actually drawn.
var height_override: Callable = Callable()

var errors: PackedStringArray = PackedStringArray()


# ---------------------------------------------------------------- loading

## Convenience: returns a MapData; check `ok()`/`errors`.
static func load_file(path: String) -> MapData:
	var m := MapData.new()
	m.load_path(path)
	return m


func ok() -> bool:
	return errors.is_empty()


func _fail(msg: String) -> bool:
	errors.append(msg)
	return false


func load_path(path: String) -> bool:
	errors = PackedStringArray()
	source_path = path
	var text := FileAccess.get_file_as_string(path)
	if text.is_empty():
		return _fail("cannot read %s (error %d)" % [path, FileAccess.get_open_error()])
	var json := JSON.new()
	if json.parse(text) != OK:
		return _fail("%s: JSON error line %d: %s" % [path, json.get_error_line(), json.get_error_message()])
	if typeof(json.data) != TYPE_DICTIONARY:
		return _fail("%s: top level is not an object" % path)
	return load_dict(json.data, path.get_base_dir())


## Parse an already decoded map document. base_dir is where layer files live.
func load_dict(d: Dictionary, base_dir: String = "") -> bool:
	errors = PackedStringArray()
	if int(d.get("format", 0)) != 1:
		return _fail("unsupported or missing format (expected 1)")
	map_name = str(d.get("name", ""))
	map_id = str(d.get("id", map_name))
	seed_value = int(d.get("seed", 0))
	props.clear()
	lists_props = d.has("props")
	for row in d.get("props", []):
		props.append({"entity": str(row[0]), "position": Vector2(float(row[1]), float(row[2])) / 100.0,
			"yaw": deg_to_rad(float(row[3])), "scale": float(row[4]) / 100.0})
	if d.has("layers"):
		format_kind = FORMAT_LAYERS
		if not _parse_layers(d, base_dir):
			return false
	elif d.has("terrain"):
		format_kind = FORMAT_GRID
		if not _parse_grid(d):
			return false
	else:
		return _fail("neither 'layers' nor 'terrain' present: unknown map format")
	validate()
	return ok()


func _make_type(id: int, name: String, walkable: bool, buildable: bool, sailable: bool) -> Dictionary:
	return {"id": id, "name": name, "walkable": walkable, "buildable": buildable,
		"sailable": sailable, "color": TERRAIN_COLORS.get(name, Color(1, 0, 1))}


static func _v2(a: Variant) -> Vector2:
	if typeof(a) == TYPE_ARRAY and a.size() >= 2:
		return Vector2(float(a[0]), float(a[1]))
	return Vector2(INF, INF)


# ---------------------------------------------------------------- grid format

func _parse_grid(d: Dictionary) -> bool:
	width = int(d.get("width", 0))
	height = int(d.get("height", 0))
	tile_m = float(d.get("tile_size_m", 0))
	if width <= 0 or height <= 0 or tile_m <= 0.0:
		return _fail("grid: width/height/tile_size_m must be positive")
	var rows: Array = d["terrain"]
	if rows.size() != height:
		return _fail("grid: terrain has %d rows, expected %d" % [rows.size(), height])
	# legend char -> type id, in sorted char order so ids are deterministic
	var legend: Dictionary = d.get("legend", {})
	if legend.is_empty():
		return _fail("grid: missing legend")
	var chars: Array = legend.keys()
	chars.sort()
	var char_to_id := {}
	terrain_types.clear()
	for i in chars.size():
		var e: Dictionary = legend[chars[i]]
		var walk := bool(e.get("walkable", true))
		terrain_types.append(_make_type(i, str(e.get("name", chars[i])), walk, walk, false))
		char_to_id[chars[i]] = i
	_char_to_id = char_to_id
	terrain.resize(width * height)
	for y in height:
		var row := str(rows[y])
		if row.length() != width:
			return _fail("grid: terrain row %d has %d chars, expected %d" % [y, row.length(), width])
		for x in width:
			var ch := row[x]
			if not char_to_id.has(ch):
				return _fail("grid: terrain char '%s' at (%d,%d) not in legend" % [ch, x, y])
			terrain[y * width + x] = char_to_id[ch]
	heights = PackedByteArray()  # prototype 0 is flat
	height_scale = 1.0
	# regions
	regions.clear()
	region = PackedByteArray()
	if d.has("regions"):
		var info: Dictionary = d.get("region_info", {})
		var rchars: Array = info.keys()
		rchars.sort()
		var rchar_to_idx := {}
		for i in rchars.size():
			var ri: Dictionary = info[rchars[i]]
			regions.append({"index": i, "id": str(rchars[i]), "name": str(ri.get("name", rchars[i])),
				"kind": str(ri.get("kind", "")), "center": Vector2.ZERO, "faction": "",
				"goods": {}, "neighbors": []})
			rchar_to_idx[rchars[i]] = i
		var rrows: Array = d["regions"]
		if rrows.size() != height:
			return _fail("grid: regions has %d rows, expected %d" % [rrows.size(), height])
		region.resize(width * height)
		var sums: Array[Vector2] = []
		var counts: Array[int] = []
		sums.resize(regions.size())
		counts.resize(regions.size())
		sums.fill(Vector2.ZERO)
		counts.fill(0)
		for y in height:
			var rrow := str(rrows[y])
			if rrow.length() != width:
				return _fail("grid: regions row %d has %d chars, expected %d" % [y, rrow.length(), width])
			for x in width:
				var rc := rrow[x]
				if not rchar_to_idx.has(rc):
					return _fail("grid: region char '%s' at (%d,%d) not in region_info" % [rc, x, y])
				var idx: int = rchar_to_idx[rc]
				region[y * width + x] = idx
				sums[idx] += Vector2(x + 0.5, y + 0.5) * tile_m
				counts[idx] += 1
		for i in regions.size():
			if counts[i] > 0:
				regions[i]["center"] = sums[i] / counts[i]
	# starts -> homes (tile coords -> metres)
	homes.clear()
	var starts: Dictionary = d.get("starts", {})
	for f in starts:
		var t := _v2(starts[f])
		var p := (t + Vector2(0.5, 0.5)) * tile_m
		homes[f] = {"region": "", "capital": p, "harbor": p}
	features.clear()
	for fe in d.get("features", []):
		var fp := (Vector2(float(fe.get("x", 0)), float(fe.get("y", 0))) + Vector2(0.5, 0.5)) * tile_m
		features.append({"type": str(fe.get("type", "")), "position": fp, "region": str(fe.get("region", ""))})
	sea_lanes.clear()
	monsters.clear()
	harbors.clear()
	storms = {}
	return true


# ---------------------------------------------------------------- layers format

func _parse_layers(d: Dictionary, base_dir: String) -> bool:
	var st: Array = d.get("size_tiles", [])
	if st.size() != 2:
		return _fail("layers: size_tiles missing")
	width = int(st[0])
	height = int(st[1])
	tile_m = float(d.get("tile_m", 0))
	if width <= 0 or height <= 0 or tile_m <= 0.0:
		return _fail("layers: size_tiles/tile_m must be positive")
	var sm: Array = d.get("size_m", [])
	if sm.size() == 2 and (not is_equal_approx(float(sm[0]), width * tile_m) or not is_equal_approx(float(sm[1]), height * tile_m)):
		return _fail("layers: size_m does not equal size_tiles * tile_m")
	height_scale = float(d.get("height_scale_m", 1.0))
	terrain_types.clear()
	for t in d.get("terrain_types", []):
		terrain_types.append(_make_type(int(t["id"]), str(t["name"]), bool(t.get("walkable", true)),
			bool(t.get("buildable", false)), bool(t.get("sailable", false))))
	var layers: Dictionary = d["layers"]
	var n := width * height
	var loaded := {}
	for key in ["terrain", "height", "region"]:
		if not layers.has(key):
			return _fail("layers: missing layer '%s'" % key)
		var info: Dictionary = layers[key]
		if int(info.get("bytes_per_tile", 1)) != 1:
			return _fail("layers.%s: only bytes_per_tile 1 is supported" % key)
		var rel := str(info.get("file", ""))
		if rel.is_empty() or rel.contains("..") or rel.is_absolute_path():
			return _fail("layers.%s: unsafe or empty file name '%s'" % [key, rel])
		var p := base_dir.path_join(rel)
		if not FileAccess.file_exists(p):
			return _fail("layers.%s: file not found: %s" % [key, p])
		var bytes := FileAccess.get_file_as_bytes(p)
		if bytes.size() != n:
			return _fail("layers.%s: %s has %d bytes, expected %d" % [key, rel, bytes.size(), n])
		var want := str(info.get("sha256", "")).to_lower()
		if want.is_empty():
			return _fail("layers.%s: no sha256 in map.json; refusing to load" % key)
		var got := FileAccess.get_sha256(p)
		if got != want:
			return _fail("layers.%s: sha256 mismatch for %s (map.json %s, file %s); refusing to load" % [key, rel, want, got])
		loaded[key] = bytes
	terrain = loaded["terrain"]
	heights = loaded["height"]
	region = loaded["region"]
	regions.clear()
	for r in d.get("regions", []):
		var goods: Dictionary = r.get("goods", {})
		regions.append({"index": int(r["index"]), "id": str(r["id"]), "name": str(r.get("name", r["id"])),
			"kind": str(r.get("kind", "")), "center": _v2(r.get("center")), "faction": str(r.get("faction", "")),
			"goods": goods, "neighbors": r.get("neighbors", [])})
	homes.clear()
	var hd: Dictionary = d.get("homes", {})
	for f in hd:
		var h: Dictionary = hd[f]
		homes[f] = {"region": str(h.get("region", "")), "capital": _v2(h.get("capital")), "harbor": _v2(h.get("harbor"))}
	sea_lanes.clear()
	for l in d.get("sea_lanes", []):
		var wps: Array[Vector2] = []
		for w in l.get("waypoints", []):
			wps.append(_v2(w))
		sea_lanes.append({"id": str(l.get("id", "")), "a": str(l.get("a", "")), "b": str(l.get("b", "")), "waypoints": wps})
	harbors.clear()
	for h in d.get("harbors", []):
		harbors.append({"id": str(h.get("id", "")), "region": str(h.get("region", "")),
			"position": _v2(h.get("position")), "faces": str(h.get("faces", ""))})
	storms = d["storms"] if typeof(d.get("storms")) == TYPE_DICTIONARY else {}
	monsters = _parse_monsters(d.get("monsters", []))
	features.clear()
	siege = {}
	if typeof(d.get("siege")) == TYPE_DICTIONARY:
		_parse_siege(d["siege"])
	return true


## The `monsters` array of a map (or of a bare monster list such as game/tests/data/arena_monsters.json) as typed dictionaries.
static func _parse_monsters(arr: Array) -> Array[Dictionary]:
	var out: Array[Dictionary] = []
	for m in arr:
		var route: Array[Vector2] = []
		for w in m.get("route", []):
			route.append(_v2(w))
		var pos := _v2(m["position"]) if m.has("position") else Vector2(INF, INF)
		out.append({"id": str(m.get("id", "")), "tier": str(m.get("tier", "")), "species": str(m.get("species", "")),
			"behavior": str(m.get("behavior", "")),
			"home": str(m.get("home", "")), "position": pos, "route": route,
			"seed": str(m.get("seed", "")),
			"closed": bool(m.get("route_closed", false)), "layer": str(m.get("layer", "surface"))})
	return out


## Monsters from any JSON file with a `monsters` array (to give a map without any, like the server's test arena, a roster).
static func monsters_from_file(path: String) -> Array[Dictionary]:
	var parsed: Variant = JSON.parse_string(FileAccess.get_file_as_string(path))
	if typeof(parsed) != TYPE_DICTIONARY or typeof(parsed.get("monsters")) != TYPE_ARRAY:
		return []
	return _parse_monsters(parsed["monsters"])


# ---------------------------------------------------------------- siege

## Typed copy of the raw `siege` object:
## {city, region, center:Vector2, polygon:PackedVector2Array (open: the closing edge last->first is implied),
##  wall_height_m, gates:Array[{id,name,position,approach:Vector2,facing_deg,width_tiles,tiles:Array[Vector2i]}],
##  tick_hz, season_ticks, seasons:Array[String], fall_tick, breach_ticks:Array[int], prize_kleos, prize_relic}
func _parse_siege(sd: Dictionary) -> void:
	var walls: Dictionary = sd.get("walls", {}) if typeof(sd.get("walls")) == TYPE_DICTIONARY else {}
	var poly := PackedVector2Array()
	for p in walls.get("polygon", []):
		poly.append(_v2(p))
	if poly.size() > 1 and poly[0].is_equal_approx(poly[poly.size() - 1]):
		poly.remove_at(poly.size() - 1)  # an explicitly closed ring is stored open
	var gates: Array[Dictionary] = []
	for g in sd.get("gates", []):
		var tiles: Array[Vector2i] = []
		for t in g.get("tiles", []):
			tiles.append(Vector2i(int(t[0]), int(t[1])))
		gates.append({"id": str(g.get("id", "")), "name": str(g.get("name", "")), "position": _v2(g.get("position")),
			"approach": _v2(g.get("approach")), "facing_deg": float(g.get("facing_deg", 0.0)),
			"width_tiles": int(g.get("width_tiles", 0)), "tiles": tiles})
	var tm: Dictionary = sd.get("timer", {}) if typeof(sd.get("timer")) == TYPE_DICTIONARY else {}
	var br: Array[int] = []
	for t in tm.get("breach_stages_tick", []):
		br.append(int(t))
	var seasons: Array[String] = []
	for t in tm.get("seasons", []):
		seasons.append(str(t))
	var prize: Dictionary = sd.get("prize", {}) if typeof(sd.get("prize")) == TYPE_DICTIONARY else {}
	siege = {"city": str(sd.get("city", "")), "region": str(sd.get("region", "")), "center": _v2(sd.get("center")),
		"polygon": poly, "wall_height_m": float(walls.get("height_m", 4.0)), "gates": gates,
		"tick_hz": int(tm.get("tick_hz", 0)), "season_ticks": int(tm.get("season_ticks", 0)), "seasons": seasons,
		"fall_after_seasons": int(tm.get("fall_after_seasons", 0)),
		"fall_tick": int(tm.get("fall_tick", 0)), "breach_ticks": br,
		"prize_kleos": int(prize.get("kleos", 0)), "prize_relic": str(prize.get("relic", ""))}


func has_siege() -> bool:
	return not siege.is_empty()


## Nearest point of the closed polygon ring to p: {dist: metres, arc: arc length from point 0 to it, point: Vector2}.
static func ring_nearest(poly: PackedVector2Array, p: Vector2) -> Dictionary:
	var best := {"dist": INF, "arc": 0.0, "point": p}
	var acc := 0.0
	for i in poly.size():
		var a := poly[i]
		var b := poly[(i + 1) % poly.size()]
		var ab := b - a
		var l2 := ab.length_squared()
		var t := clampf((p - a).dot(ab) / l2, 0.0, 1.0) if l2 > 0.0 else 0.0
		var q := a + ab * t
		var d := p.distance_to(q)
		if d < best["dist"]:
			best = {"dist": d, "arc": acc + ab.length() * t, "point": q}
		acc += ab.length()
	return best


func _validate_siege() -> void:
	if siege.is_empty():
		return
	var size := size_m()
	var poly: PackedVector2Array = siege["polygon"]
	if poly.size() < 3:
		_fail("siege: wall polygon needs at least 3 points, has %d" % poly.size())
	else:
		var area := 0.0
		for i in poly.size():
			var a := poly[i]
			var b := poly[(i + 1) % poly.size()]
			if not _in_world(a, size):
				_fail("siege: wall point %s outside the map" % str(a))
			if a.is_equal_approx(b):
				_fail("siege: wall has a zero-length edge at point %d" % i)
			area += a.cross(b)
		if absf(area) < 1.0:
			_fail("siege: wall polygon has no area")
	if not _in_world(siege["center"], size):
		_fail("siege: city centre outside the map")
	if siege["wall_height_m"] <= 0.0:
		_fail("siege: wall height must be positive")
	var ids := {}
	if siege["gates"].is_empty():
		_fail("siege: no gates")
	for g in siege["gates"]:
		if g["id"].is_empty() or ids.has(g["id"]):
			_fail("siege: gate id '%s' empty or duplicated" % g["id"])
		ids[g["id"]] = true
		if g["width_tiles"] <= 0:
			_fail("siege: gate %s width_tiles must be positive" % g["id"])
		if not _in_world(g["position"], size) or not _in_world(g["approach"], size):
			_fail("siege: gate %s outside the map" % g["id"])
		elif poly.size() >= 3 and ring_nearest(poly, g["position"])["dist"] > SIEGE_GATE_TOLERANCE_M:
			_fail("siege: gate %s is %.1f m from the wall polygon (max %.1f)" % [
				g["id"], ring_nearest(poly, g["position"])["dist"], SIEGE_GATE_TOLERANCE_M])
	var br: Array = siege["breach_ticks"]
	if siege["tick_hz"] <= 0 or siege["season_ticks"] <= 0:
		_fail("siege: tick_hz and season_ticks must be positive")
	if siege["seasons"].is_empty():
		_fail("siege: no season names")
	if br.size() != 3:
		_fail("siege: expected 3 breach stage ticks, got %d" % br.size())
	else:
		if br[0] <= 0 or br[1] <= br[0] or br[2] <= br[1]:
			_fail("siege: breach stage ticks %s are not strictly increasing and positive" % str(br))
		if siege["fall_tick"] <= br[2]:
			_fail("siege: fall_tick %d must be after the last breach stage %d" % [siege["fall_tick"], br[2]])
	if siege["fall_after_seasons"] > 0 and siege["fall_tick"] != siege["fall_after_seasons"] * siege["season_ticks"]:
		_fail("siege: fall_tick %d != fall_after_seasons * season_ticks" % siege["fall_tick"])


## Siege state at a sim tick, from the timer alone (no wall clock). Keys: phase ("sieged" before the first breach
## stage, "breaching" from it until fall_tick, "fallen" from fall_tick on), breach_stage 0..3 (3 once fallen),
## wall_integrity (1.0, 0.75, 0.5, 0.25 for stages 0..3, 0.0 fallen), season (index into the season names, wraps),
## season_number (absolute, from 0), ticks_to_fall (0 once fallen), tick (clamped to >= 0). {} without siege.
func siege_state(tick: int) -> Dictionary:
	if siege.is_empty():
		return {}
	tick = maxi(tick, 0)
	var stage := 0
	for t in siege["breach_ticks"]:
		if tick >= t:
			stage += 1
	var fallen: bool = tick >= siege["fall_tick"]
	if fallen:
		stage = 3
	var sn: int = tick / siege["season_ticks"]
	return {"phase": "fallen" if fallen else ("breaching" if stage > 0 else "sieged"),
		"breach_stage": stage, "wall_integrity": 0.0 if fallen else 1.0 - 0.25 * stage,
		"season": sn % siege["seasons"].size(), "season_number": sn,
		"ticks_to_fall": 0 if fallen else siege["fall_tick"] - tick, "tick": tick}


# ---------------------------------------------------------------- validation

## Appends to `errors`; returns true when clean. Called by load_dict.
func validate() -> bool:
	var before := errors.size()
	if terrain.size() != width * height:
		_fail("terrain size %d != %d" % [terrain.size(), width * height])
		return false
	var ids := {}
	for t in terrain_types:
		if ids.has(t["id"]):
			_fail("duplicate terrain type id %d" % t["id"])
		ids[t["id"]] = true
	var bad := 0
	for b in terrain:
		if not ids.has(b):
			bad += 1
	if bad > 0:
		_fail("%d tiles use undefined terrain ids" % bad)
	if not heights.is_empty() and heights.size() != terrain.size():
		_fail("height layer size mismatch")
	if not region.is_empty():
		if region.size() != terrain.size():
			_fail("region layer size mismatch")
		var badr := 0
		for b in region:
			if b >= regions.size():
				badr += 1
		if badr > 0:
			_fail("%d tiles use region index >= %d" % [badr, regions.size()])
	var by_idx := {}
	for r in regions:
		if by_idx.has(r["index"]):
			_fail("duplicate region index %d" % r["index"])
		by_idx[r["index"]] = true
		if r["index"] != regions.find(r):
			_fail("regions out of order at index %d" % r["index"])
	var size := size_m()
	_validate_siege()
	for h in harbors:
		if not _in_world(h["position"], size):
			_fail("harbor %s outside the map" % h["id"])
	if not storms.is_empty():
		var lane_ids := {}
		for l in sea_lanes:
			lane_ids[l["id"]] = true
		for e in storms.get("schedule", []):
			for lid in e.get("cut", []):
				if not lane_ids.has(str(lid)):
					_fail("storm season %s cuts unknown lane %s" % [str(e.get("season")), str(lid)])
	for f in homes:
		for k in ["capital", "harbor"]:
			if k == "harbor" and not is_finite(homes[f][k].x):
				continue  # inland home (Troy, Arcadia): no harbour, stored as INF
			if not _in_world(homes[f][k], size):
				_fail("home %s %s %s outside the map" % [f, k, str(homes[f][k])])
	for fe in features:
		if not _in_world(fe["position"], size):
			_fail("feature %s outside the map" % fe["type"])
	for l in sea_lanes:
		for w in l["waypoints"]:
			if not _in_world(w, size):
				_fail("sea lane %s waypoint %s outside the map" % [l["id"], str(w)])
	for m in monsters:
		if is_finite(m["position"].x) and not _in_world(m["position"], size):
			_fail("monster %s outside the map" % m["id"])
		for w in m["route"]:
			if not _in_world(w, size):
				_fail("monster %s route point %s outside the map" % [m["id"], str(w)])
	return errors.size() == before


func _in_world(p: Vector2, size: Vector2) -> bool:
	return is_finite(p.x) and is_finite(p.y) and p.x >= 0.0 and p.y >= 0.0 and p.x <= size.x and p.y <= size.y


# ---------------------------------------------------------------- storms

## Number of seasons in the storm schedule (0 if the map has no storms).
func season_count() -> int:
	return (storms.get("schedule", []) as Array).size()


## Lane ids cut (impassable) during season `i`. The schedule wraps (i mod season_count);
## i < 0 means "no season selected": nothing is cut.
func cut_lanes(i: int) -> PackedStringArray:
	var out := PackedStringArray()
	var n := season_count()
	if i < 0 or n == 0:
		return out
	for lid in (storms["schedule"] as Array)[i % n].get("cut", []):
		out.append(str(lid))
	return out


## Lane ids announced during season `i` as cut in the next one (announce_ahead_seasons >= 1).
func announced_cut_lanes(i: int) -> PackedStringArray:
	if i < 0 or season_count() == 0 or int(storms.get("announce_ahead_seasons", 0)) < 1:
		return PackedStringArray()
	return cut_lanes(i + 1)


# ---------------------------------------------------------------- queries

func size_m() -> Vector2:
	return Vector2(width * tile_m, height * tile_m)


func in_bounds(t: Vector2i) -> bool:
	return t.x >= 0 and t.y >= 0 and t.x < width and t.y < height


func tile_index(t: Vector2i) -> int:
	return t.y * width + t.x


## World metres (x east, y south) -> tile coordinate (floor). May be out of bounds.
func world_to_tile(p: Vector2) -> Vector2i:
	return Vector2i(floori(p.x / tile_m), floori(p.y / tile_m))


## North-west corner of a tile in world metres.
func tile_to_world(t: Vector2i) -> Vector2:
	return Vector2(t.x, t.y) * tile_m


func tile_center(t: Vector2i) -> Vector2:
	return (Vector2(t.x, t.y) + Vector2(0.5, 0.5)) * tile_m


## World (x, y) metres plus height -> Godot position (X=x, Y=up, Z=y).
func to_godot(p: Vector2, h: float = 0.0) -> Vector3:
	return Vector3(p.x, h, p.y)


func from_godot(v: Vector3) -> Vector2:
	return Vector2(v.x, v.z)


func terrain_id_at(t: Vector2i) -> int:
	return terrain[tile_index(t)] if in_bounds(t) else -1


func terrain_type_at(t: Vector2i) -> Dictionary:
	var id := terrain_id_at(t)
	for tt in terrain_types:
		if tt["id"] == id:
			return tt
	return {}


func region_at(t: Vector2i) -> Dictionary:
	if region.is_empty() or not in_bounds(t):
		return {}
	var i := region[tile_index(t)]
	return regions[i] if i < regions.size() else {}


func is_walkable(t: Vector2i) -> bool:
	var tt := terrain_type_at(t)
	return not tt.is_empty() and tt["walkable"]


func is_sea_id(id: int) -> bool:
	for tt in terrain_types:
		if tt["id"] == id:
			return tt["name"] in SEA_NAMES
	return false


## Height of a tile in metres (0 if flat map or out of bounds).
func tile_height(t: Vector2i) -> float:
	if heights.is_empty() or not in_bounds(t):
		return 0.0
	return heights[tile_index(t)] * height_scale


## Height of the grid corner (cx, cy), 0..width / 0..height: mean of the up to
## four tiles touching it. The terrain mesh uses exactly these values.
func corner_height(cx: int, cy: int) -> float:
	if heights.is_empty():
		return 0.0
	var s := 0.0
	var n := 0
	for dy in [-1, 0]:
		for dx in [-1, 0]:
			var t := Vector2i(cx + dx, cy + dy)
			if in_bounds(t):
				s += tile_height(t)
				n += 1
	return s / n if n > 0 else 0.0


## Bilinear terrain height (metres) at a world position; clamps to the map.
func height_at(p: Vector2) -> float:
	if height_override.is_valid():
		return height_override.call(p)
	if heights.is_empty():
		return 0.0
	var gx := clampf(p.x / tile_m, 0.0, float(width))
	var gy := clampf(p.y / tile_m, 0.0, float(height))
	var x0 := mini(int(floor(gx)), width - 1)
	var y0 := mini(int(floor(gy)), height - 1)
	var fx := gx - x0
	var fy := gy - y0
	var h00 := corner_height(x0, y0)
	var h10 := corner_height(x0 + 1, y0)
	var h01 := corner_height(x0, y0 + 1)
	var h11 := corner_height(x0 + 1, y0 + 1)
	return lerpf(lerpf(h00, h10, fx), lerpf(h01, h11, fx), fy)


func find_region(id: String) -> Dictionary:
	for r in regions:
		if r["id"] == id:
			return r
	return {}
