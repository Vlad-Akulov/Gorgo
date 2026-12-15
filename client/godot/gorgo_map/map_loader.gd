class_name GorgoMapLoader
extends RefCounted
## Reads maps/proto0.json (tile characters) and maps/crete_proto/map.json (raw
## byte layers) into GorgoMapData. Layer files are checked against the sha256
## in map.json and the map is REFUSED on any mismatch (docs/world-map.md).

var error: String = ""


## Returns null and sets `error` if the map cannot be trusted.
func load_map(path: String) -> GorgoMapData:
	error = ""
	var text := FileAccess.get_file_as_string(path)
	if text == "":
		return _fail("cannot read %s (%s)" % [path, error_string(FileAccess.get_open_error())])
	var parsed: Variant = JSON.parse_string(text)
	if typeof(parsed) != TYPE_DICTIONARY:
		return _fail("%s is not a JSON object" % path)
	var doc: Dictionary = parsed
	if int(doc.get("format", -1)) != 1:
		return _fail("%s: unsupported format %s" % [path, str(doc.get("format"))])
	if doc.has("layers"):
		return _load_layered(path, doc)
	if doc.has("terrain"):
		return _load_rows(path, doc)
	return _fail("%s: neither 'layers' nor 'terrain' present" % path)


func _fail(msg: String) -> GorgoMapData:
	error = msg
	push_error("GorgoMapLoader: " + msg)
	return null


# ---- prototype 0: strings of tile characters ---------------------------------

func _load_rows(path: String, doc: Dictionary) -> GorgoMapData:
	var w := int(doc.get("width", 0))
	var h := int(doc.get("height", 0))
	var rows: Array = doc["terrain"]
	var regions: Array = doc.get("regions", [])
	if w <= 0 or h <= 0 or w > 256 or h > 256:
		return _fail("%s: bad size %dx%d" % [path, w, h])
	if rows.size() != h:
		return _fail("%s: %d terrain rows, expected %d" % [path, rows.size(), h])
	if not regions.is_empty() and regions.size() != h:
		return _fail("%s: %d region rows, expected %d" % [path, regions.size(), h])
	var legend: Dictionary = doc["legend"]
	var chars := legend.keys()
	chars.sort()
	var m := GorgoMapData.new()
	m.kind = "proto0"
	m.name = str(doc.get("name", ""))
	m.map_seed = int(doc.get("seed", 0))
	m.width = w
	m.height = h
	m.tile_m = float(doc.get("tile_size_m", 4))
	m.raw = doc
	var char_to_id := {}
	for i in chars.size():
		char_to_id[chars[i]] = i
		m.terrain_names.append(str(legend[chars[i]].get("name", chars[i])))
		m.terrain_walkable.append(bool(legend[chars[i]].get("walkable", true)))
	m.terrain.resize(w * h)
	m.heights.resize(w * h)  # prototype 0 is flat
	m.region.resize(w * h)
	var region_ids := {}
	var region_keys: Array = doc.get("region_info", {}).keys()
	region_keys.sort()
	for i in region_keys.size():
		region_ids[region_keys[i]] = i
	for y in h:
		var row: String = rows[y]
		if row.length() != w:
			return _fail("%s: terrain row %d has %d chars, expected %d" % [path, y, row.length(), w])
		var rrow: String = regions[y] if not regions.is_empty() else ""
		if not regions.is_empty() and rrow.length() != w:
			return _fail("%s: region row %d has wrong length" % [path, y])
		for x in w:
			var c := row[x]
			if not char_to_id.has(c):
				return _fail("%s: unknown terrain char '%s' at %d,%d" % [path, c, x, y])
			m.terrain[y * w + x] = char_to_id[c]
			if not regions.is_empty():
				m.region[y * w + x] = region_ids.get(rrow[x], 0)
	for f in doc.get("features", []):
		m.features.append({
			"type": str(f["type"]),
			"pos": (Vector2(float(f["x"]), float(f["y"])) + Vector2(0.5, 0.5)) * m.tile_m,
			"region": str(f.get("region", "")),
			"ref": "",
		})
	for faction in doc.get("starts", {}):
		var s: Array = doc["starts"][faction]
		m.spawns[faction] = (Vector2(float(s[0]), float(s[1])) + Vector2(0.5, 0.5)) * m.tile_m
	return m


# ---- crete: map.json plus terrain.bin / height.bin / region.bin -------------

func _load_layered(path: String, doc: Dictionary) -> GorgoMapData:
	var dir := path.get_base_dir()
	var size: Array = doc.get("size_tiles", [])
	if size.size() != 2:
		return _fail("%s: size_tiles missing" % path)
	var w := int(size[0])
	var h := int(size[1])
	if w <= 0 or h <= 0:
		return _fail("%s: bad size" % path)
	var m := GorgoMapData.new()
	m.kind = "crete"
	m.name = str(doc.get("name", ""))
	m.map_seed = int(doc.get("seed", 0))
	m.width = w
	m.height = h
	m.tile_m = float(doc["tile_m"])
	m.raw = doc
	var layers: Dictionary = doc["layers"]
	var bytes := {}
	for lname in ["terrain", "height", "region"]:
		if not layers.has(lname):
			return _fail("%s: layer '%s' missing" % [path, lname])
		var info: Dictionary = layers[lname]
		var fpath := dir.path_join(str(info["file"]))
		var want := str(info.get("sha256", "")).to_lower()
		if want.length() != 64:
			return _fail("%s: layer '%s' has no sha256" % [path, lname])
		if not FileAccess.file_exists(fpath):
			return _fail("layer file %s is missing" % fpath)
		var got := FileAccess.get_sha256(fpath)
		if got != want:
			return _fail("layer '%s' sha256 mismatch (file %s, map.json %s); refusing the map" % [lname, got, want])
		var data := FileAccess.get_file_as_bytes(fpath)
		var bpt := int(info.get("bytes_per_tile", 1))
		if data.size() != w * h * bpt:
			return _fail("layer '%s' is %d bytes, expected %d" % [lname, data.size(), w * h * bpt])
		if bpt != 1:
			return _fail("layer '%s': only 1 byte per tile is supported" % lname)
		bytes[lname] = data
		m.verified_layers[lname] = got
	m.terrain = bytes["terrain"]
	m.region = bytes["region"]
	var hb: PackedByteArray = bytes["height"]
	m.heights.resize(w * h)
	for i in w * h:
		m.heights[i] = hb[i]
	var types: Array = doc["terrain_types"]
	m.terrain_names.resize(types.size())
	m.terrain_walkable.resize(types.size())
	for t in types:
		var id := int(t["id"])
		if id < 0 or id >= types.size():
			return _fail("terrain type id %d out of range" % id)
		m.terrain_names[id] = str(t["name"])
		m.terrain_walkable[id] = bool(t["walkable"])
	for i in w * h:
		if m.terrain[i] >= types.size():
			return _fail("terrain.bin has type %d at tile %d, unknown" % [m.terrain[i], i])
	var region_defs: Array = doc.get("regions", [])
	for i in w * h:
		if m.region[i] >= region_defs.size():
			return _fail("region.bin has index %d at tile %d, unknown" % [m.region[i], i])
	for r in region_defs:
		var c: Array = r["center"]
		var kind := str(r["kind"])
		if kind in ["sacred_polis", "polis", "mountain", "harbor"]:
			m.features.append({"type": kind, "pos": Vector2(float(c[0]), float(c[1])),
				"region": str(r["id"]), "ref": str(r["id"])})
	var homes: Dictionary = doc.get("homes", {})
	for faction in homes:
		var cap: Array = homes[faction]["capital"]
		m.spawns[faction] = Vector2(float(cap[0]), float(cap[1]))
		m.features.append({"type": "home_capital", "pos": m.spawns[faction],
			"region": str(homes[faction]["region"]), "ref": str(faction)})
	for mon in doc.get("monsters", []):
		# Roamers have a route, not a position; show them at the first waypoint
		# (the real start index is seeded and replicated, not part of the map).
		var p: Array = mon["position"] if mon.has("position") else mon["route"][0]
		m.features.append({"type": "monster", "pos": Vector2(float(p[0]), float(p[1])),
			"region": "", "ref": str(mon["species"])})
	var lab: Dictionary = doc.get("labyrinth", {})
	for e in lab.get("entrances", []):
		m.features.append({"type": "labyrinth_gate",
			"pos": Vector2(float(e["position"][0]), float(e["position"][1])),
			"region": "knossos", "ref": str(e["id"])})
	return m
