class_name MapSites
extends RefCounted
## Reads maps/<name>/sites.json (docs/world-sites.md): building plots and cover objects.
## The file's source_sha256 (terrain/height/region/overlay) and map_json_sha256 are checked against
## map.json before use; a mismatch fills `errors`, leaves the lists empty and never crashes.
##
##   var s := MapSites.load_dir(map_dir)          # map_dir holds map.json and sites.json
##   if s.ok(): add_child(s.build_node(map_data))
##   s.plots_in_region("home_sparta"); s.cover_in_radius(Vector2(x, y), 40.0)
##
## Plots: {id, site, region, size, w, x, y, yaw, kind}; cover: {id, kind, x, y, w, d, h, yaw, cover, region, ctx}.
## yaw is degrees clockwise seen from above, 0 = local x along world +x (east), 90 = south.

const PLOT_COLORS := {
	"small": Color(0.95, 0.85, 0.30), "medium": Color(0.95, 0.55, 0.15), "large": Color(0.85, 0.15, 0.15),
}
const COVER_COLORS := {"half": Color(0.55, 0.85, 0.35), "full": Color(0.30, 0.22, 0.45)}
const PLOT_THICKNESS_M := 0.6
const GRID_M := 64.0

var errors: PackedStringArray = PackedStringArray()
var map_id: String = ""
var sites: Array = []
var plots: Array = []
var cover: Array = []

var _by_region: Dictionary = {}   ## region id -> Array of plots
var _grid: Dictionary = {}        ## Vector2i cell -> PackedInt32Array of cover indices


static func load_dir(dir: String) -> MapSites:
	var s := MapSites.new()
	s._load(dir)
	return s


func ok() -> bool:
	return errors.is_empty()


func _refuse(msg: String) -> void:
	errors.append(msg + "; refusing to load sites")
	sites = []
	plots = []
	cover = []
	_by_region = {}
	_grid = {}


func _load(dir: String) -> void:
	var sp := dir.path_join("sites.json")
	var mp := dir.path_join("map.json")
	if not FileAccess.file_exists(sp):
		errors.append("sites.json missing in %s" % dir)
		return
	var doc: Variant = JSON.parse_string(FileAccess.get_file_as_string(sp))
	if typeof(doc) != TYPE_DICTIONARY or int(doc.get("format", 0)) != 1:
		errors.append("sites.json unreadable or unsupported format")
		return
	var mj: Variant = JSON.parse_string(FileAccess.get_file_as_string(mp)) if FileAccess.file_exists(mp) else null
	if typeof(mj) != TYPE_DICTIONARY:
		errors.append("sites: map.json missing or unreadable, cannot verify sha256")
		return
	var src: Dictionary = doc.get("source_sha256", {})
	if src.is_empty():
		_refuse("sites.json has no source_sha256")
		return
	for k in src:
		var want := ""
		if mj.get("layers", {}).has(k):
			want = str(mj["layers"][k].get("sha256", ""))
		elif k == "overlay":
			# Crete's map.json does not list overlay.bin (roads_rivers.json does): hash the file itself,
			# and also the map.json entry when there is one
			var op := dir.path_join("overlay.bin")
			want = FileAccess.get_sha256(op) if FileAccess.file_exists(op) else ""
			if mj.has("overlay") and str(mj["overlay"].get("sha256", "")).to_lower() != want:
				want = ""
		if want == "" or want.to_lower() != str(src[k]).to_lower():
			_refuse("sites.json source_sha256.%s does not match map.json (sites %s, map %s)" % [k, str(src[k]), want])
			return
	var got := FileAccess.get_sha256(mp)
	if str(doc.get("map_json_sha256", "")).to_lower() != got:
		_refuse("sites.json map_json_sha256 %s does not match map.json %s" % [str(doc.get("map_json_sha256", "")), got])
		return
	map_id = str(doc.get("map_id", ""))
	sites = doc.get("sites", [])
	plots = doc.get("plots", [])
	cover = doc.get("cover", [])
	_index()


func _index() -> void:
	_by_region = {}
	for p in plots:
		var r := str(p.get("region", ""))
		if not _by_region.has(r):
			_by_region[r] = []
		_by_region[r].append(p)
	_grid = {}
	for i in cover.size():
		var c: Dictionary = cover[i]
		var cell := Vector2i(floori(float(c["x"]) / GRID_M), floori(float(c["y"]) / GRID_M))
		if not _grid.has(cell):
			_grid[cell] = PackedInt32Array()
		_grid[cell].append(i)


## All plots whose region is `id` (the plot's `region`, which is its site's region).
func plots_in_region(id: String) -> Array:
	return _by_region.get(id, [])


## Cover objects whose centre is within `r` metres of `pos` (world x, y), nearest first is not guaranteed.
func cover_in_radius(pos: Vector2, r: float) -> Array:
	var out: Array = []
	if r < 0.0:
		return out
	var c0 := Vector2i(floori((pos.x - r) / GRID_M), floori((pos.y - r) / GRID_M))
	var c1 := Vector2i(floori((pos.x + r) / GRID_M), floori((pos.y + r) / GRID_M))
	var r2 := r * r
	for cy in range(c0.y, c1.y + 1):
		for cx in range(c0.x, c1.x + 1):
			var ids: PackedInt32Array = _grid.get(Vector2i(cx, cy), PackedInt32Array())
			for i in ids:
				var c: Dictionary = cover[i]
				var dx := float(c["x"]) - pos.x
				var dy := float(c["y"]) - pos.y
				if dx * dx + dy * dy <= r2:
					out.append(c)
	return out


# ---------------------------------------------------------------- drawing

static func _material() -> StandardMaterial3D:
	var m := StandardMaterial3D.new()
	m.vertex_color_use_as_albedo = true
	m.roughness = 1.0
	return m


## One MultiMeshInstance3D for plots ("Plots") and one for cover ("Cover") under a Node3D "Sites".
func build_node(data: MapData) -> Node3D:
	var root := Node3D.new()
	root.name = "Sites"
	root.add_child(_multimesh("Plots", plots.size(), func(i: int) -> Transform3D: return plot_xform(data, plots[i]),
		func(i: int) -> Color: return PLOT_COLORS.get(str(plots[i].get("size", "")), Color.WHITE)))
	root.add_child(_multimesh("Cover", cover.size(), func(i: int) -> Transform3D: return cover_xform(data, cover[i]),
		func(i: int) -> Color: return COVER_COLORS.get(str(cover[i].get("cover", "")), Color.WHITE)))
	return root


static func _box_xform(pos: Vector2, y: float, size: Vector3, yaw_deg: float) -> Transform3D:
	# yaw is clockwise seen from above (0 = east, 90 = south); Godot's +Y rotation is counter-clockwise
	return Transform3D(Basis(Vector3.UP, -deg_to_rad(yaw_deg)) * Basis.from_scale(size), Vector3(pos.x, y, pos.y))


## Transform of the unit box that draws a plot: a flat slab w x 0.6 x w resting on the highest ground under it.
func plot_xform(data: MapData, p: Dictionary) -> Transform3D:
	var w := float(p["w"])
	var pos := Vector2(float(p["x"]), float(p["y"]))
	return _box_xform(pos, _max_height(data, pos, w * 0.5) + PLOT_THICKNESS_M * 0.5,
		Vector3(w, PLOT_THICKNESS_M, w), float(p.get("yaw", 0)))


## Transform of the unit box that draws a cover object: w along yaw, h up, d across.
func cover_xform(data: MapData, c: Dictionary) -> Transform3D:
	var pos := Vector2(float(c["x"]), float(c["y"]))
	var ch := float(c["h"])
	return _box_xform(pos, _max_height(data, pos, minf(float(c["w"]), 4.0) * 0.5) + ch * 0.5,
		Vector3(float(c["w"]), ch, float(c["d"])), float(c.get("yaw", 0)))


func _max_height(data: MapData, pos: Vector2, half: float) -> float:
	var h := maxf(data.height_at(pos), data.sea_level_m)
	for o in [Vector2(half, half), Vector2(-half, half), Vector2(half, -half), Vector2(-half, -half)]:
		h = maxf(h, data.height_at(pos + o))
	return h


func _multimesh(node_name: String, count: int, xf: Callable, col: Callable) -> MultiMeshInstance3D:
	var mm := MultiMesh.new()
	mm.transform_format = MultiMesh.TRANSFORM_3D
	mm.use_colors = true
	var box := BoxMesh.new()
	box.size = Vector3.ONE
	box.material = _material()
	mm.mesh = box
	mm.instance_count = count
	for i in count:
		mm.set_instance_transform(i, xf.call(i))
		mm.set_instance_color(i, col.call(i))
	var mi := MultiMeshInstance3D.new()
	mi.name = node_name
	mi.multimesh = mm
	return mi
