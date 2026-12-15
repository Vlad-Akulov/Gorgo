class_name MapOverlay
extends RefCounted
## Simple marker/line overlays: region borders, home cities, sea lanes,
## monster slots and routes, generic features (proto0 mines, sanctuaries).

const FACTION_COLORS := {
	"sparta": Color(0.85, 0.15, 0.15), "thebes": Color(0.95, 0.75, 0.1),
	"athens": Color(0.2, 0.45, 0.95), "argo": Color(0.2, 0.8, 0.5),
}
const TIER_COLORS := {
	"legend": Color(0.7, 0.1, 0.8), "heroic": Color(1.0, 0.45, 0.1), "minor": Color(0.95, 0.9, 0.3),
}
const SEA_KINDS := ["sea"]

static func _unshaded(c: Color) -> StandardMaterial3D:
	var m := StandardMaterial3D.new()
	m.shading_mode = BaseMaterial3D.SHADING_MODE_UNSHADED
	m.albedo_color = c
	return m


## Builds everything. Returns a Node3D with named children: Borders, Cities,
## SeaLanes, Monsters, Features.
static func build(data: MapData) -> Node3D:
	var root := Node3D.new()
	root.name = "Overlay"
	root.add_child(build_borders(data))
	root.add_child(build_cities(data))
	root.add_child(build_sea_lanes(data))
	root.add_child(build_lane_alerts(data))
	root.add_child(build_harbors(data))
	root.add_child(build_monsters(data))
	root.add_child(build_features(data))
	return root


## Line list along tile edges where the region differs. Edges between two sea
## regions are skipped (noise). Returns the MeshInstance3D (null mesh if none).
static func border_segments(data: MapData) -> PackedVector3Array:
	var pts := PackedVector3Array()
	if data.region.is_empty():
		return pts
	var w := data.width
	var tm := data.tile_m
	var sea_idx := {}
	for r in data.regions:
		if r["kind"] in SEA_KINDS:
			sea_idx[r["index"]] = true
	for y in data.height:
		for x in w:
			var a: int = data.region[y * w + x]
			if x + 1 < w:
				var b: int = data.region[y * w + x + 1]
				if a != b and not (sea_idx.has(a) and sea_idx.has(b)):
					var hx := (x + 1) * tm
					pts.append(Vector3(hx, data.corner_height(x + 1, y) + 0.4, y * tm))
					pts.append(Vector3(hx, data.corner_height(x + 1, y + 1) + 0.4, (y + 1) * tm))
			if y + 1 < data.height:
				var c: int = data.region[(y + 1) * w + x]
				if a != c and not (sea_idx.has(a) and sea_idx.has(c)):
					var hz := (y + 1) * tm
					pts.append(Vector3(x * tm, data.corner_height(x, y + 1) + 0.4, hz))
					pts.append(Vector3((x + 1) * tm, data.corner_height(x + 1, y + 1) + 0.4, hz))
	return pts


static func _lines_instance(name: String, pts: PackedVector3Array, c: Color) -> MeshInstance3D:
	var mi := MeshInstance3D.new()
	mi.name = name
	if pts.size() >= 2:
		var arrays := []
		arrays.resize(Mesh.ARRAY_MAX)
		arrays[Mesh.ARRAY_VERTEX] = pts
		var mesh := ArrayMesh.new()
		mesh.add_surface_from_arrays(Mesh.PRIMITIVE_LINES, arrays)
		mesh.surface_set_material(0, _unshaded(c))
		mi.mesh = mesh
	return mi


static func build_borders(data: MapData) -> MeshInstance3D:
	return _lines_instance("Borders", border_segments(data), Color(1, 1, 1, 1))


## Surface position (height lifted above sea level) for a world point.
static func ground_pos(data: MapData, p: Vector2, lift: float = 0.0) -> Vector3:
	return Vector3(p.x, maxf(data.height_at(p), data.sea_level_m) + lift, p.y)


static func _marker(mesh: Mesh, c: Color, pos: Vector3, name: String) -> MeshInstance3D:
	var mi := MeshInstance3D.new()
	mi.name = name
	mi.mesh = mesh
	mi.material_override = _unshaded(c)
	mi.position = pos
	return mi


## Home capitals as tall cones in faction colour (+ harbour as a small cube);
## non-home polis/knossos regions as small grey cylinders at their centre.
static func build_cities(data: MapData) -> Node3D:
	var root := Node3D.new()
	root.name = "Cities"
	var s := data.tile_m
	var homed := {}
	for f in data.homes:
		var hm: Dictionary = data.homes[f]
		var c: Color = FACTION_COLORS.get(f, Color.WHITE)
		var cone := CylinderMesh.new()
		cone.top_radius = 0.0
		cone.bottom_radius = s * 1.5
		cone.height = s * 5.0
		root.add_child(_marker(cone, c, ground_pos(data, hm["capital"], cone.height * 0.5), "Home_" + f))
		if data.harbors.is_empty() and is_finite(hm["harbor"].x):
			var cube := BoxMesh.new()
			cube.size = Vector3.ONE * s * 1.2
			root.add_child(_marker(cube, c.darkened(0.3), ground_pos(data, hm["harbor"], cube.size.y * 0.5), "Harbor_" + f))
		homed[hm["region"]] = true
	for r in data.regions:
		if homed.has(r["id"]):
			continue
		if r["kind"] in ["sacred_polis", "neutral_polis", "port", "neutral_city", "legend_island", "shrine"]:
			var cyl := CylinderMesh.new()
			cyl.top_radius = s * 1.2
			cyl.bottom_radius = s * 1.2
			cyl.height = s * 2.5 if r["kind"] != "sacred_polis" else s * 4.0
			var col := Color(0.9, 0.85, 0.75) if r["kind"] == "sacred_polis" else Color(0.7, 0.7, 0.72)
			root.add_child(_marker(cyl, col, ground_pos(data, r["center"], cyl.height * 0.5), "City_" + r["id"]))
	return root


const LANE_Y := 3.0          ## lane polylines float this far above sea level
const LANE_COLOR := Color(0.3, 0.9, 1.0)
const LANE_ANNOUNCED_COLOR := Color(1.0, 0.55, 0.1)

## Lane polylines on the water (Lane_<id>, with waypoint dots).
static func build_sea_lanes(data: MapData) -> Node3D:
	var root := Node3D.new()
	root.name = "SeaLanes"
	var y := data.sea_level_m + LANE_Y
	for l in data.sea_lanes:
		var wps: Array = l["waypoints"]
		var pts := PackedVector3Array()
		for i in range(wps.size() - 1):
			pts.append(Vector3(wps[i].x, y, wps[i].y))
			pts.append(Vector3(wps[i + 1].x, y, wps[i + 1].y))
		var lane := _lines_instance("Lane_" + l["id"], pts, LANE_COLOR)
		root.add_child(lane)
		if lane.mesh != null:
			lane.set_meta("mat", lane.mesh.surface_get_material(0))
		# waypoint dots so lanes read at overview zoom
		var dots := Node3D.new()
		dots.name = "Dots"
		var sph := SphereMesh.new()
		sph.radius = data.tile_m * 0.35
		sph.height = sph.radius * 2.0
		for w in wps:
			dots.add_child(_marker(sph, LANE_COLOR, Vector3(w.x, y, w.y), "Dot"))
		lane.add_child(dots)
	return root


## "Announce_<id>" markers (an X over the lane's middle waypoint), hidden until apply_season marks the lane.
static func build_lane_alerts(data: MapData) -> Node3D:
	var root := Node3D.new()
	root.name = "LaneAlerts"
	var y := data.sea_level_m + LANE_Y
	for l in data.sea_lanes:
		var wps: Array = l["waypoints"]
		if not wps.is_empty():
			var mid: Vector2 = wps[wps.size() / 2]
			var x := Node3D.new()
			x.name = "Announce_" + l["id"]
			x.visible = false
			var bar := BoxMesh.new()
			bar.size = Vector3(data.tile_m * 5.0, data.tile_m * 0.4, data.tile_m * 0.8)
			var b1 := _marker(bar, LANE_ANNOUNCED_COLOR, Vector3.ZERO, "A")
			b1.rotation.y = PI * 0.25
			var b2 := _marker(bar, LANE_ANNOUNCED_COLOR, Vector3.ZERO, "B")
			b2.rotation.y = -PI * 0.25
			x.add_child(b1)
			x.add_child(b2)
			x.position = Vector3(mid.x, y + data.tile_m, mid.y)
			root.add_child(x)
	return root


## Storm season `season` (wraps; < 0 = none): lanes cut that season are hidden, lanes announced as cut in the
## next season are drawn orange with an X. Everything else is cyan.
static func apply_season(overlay: Node3D, data: MapData, season: int) -> void:
	var lanes := overlay.get_node_or_null("SeaLanes")
	var alerts := overlay.get_node_or_null("LaneAlerts")
	if lanes == null or alerts == null:
		return
	var cut := data.cut_lanes(season)
	var ann := data.announced_cut_lanes(season)
	for l in data.sea_lanes:
		var lane := lanes.get_node_or_null("Lane_" + l["id"]) as MeshInstance3D
		if lane == null:
			continue
		var id: String = l["id"]
		lane.visible = not (id in cut)
		var c := LANE_ANNOUNCED_COLOR if id in ann else LANE_COLOR
		if lane.has_meta("mat"):
			(lane.get_meta("mat") as StandardMaterial3D).albedo_color = c
		for d in lane.get_node("Dots").get_children():
			(d as MeshInstance3D).material_override.albedo_color = c
		var xm := alerts.get_node_or_null("Announce_" + id)
		if xm != null:
			xm.visible = (id in ann) and not (id in cut)


## Every harbour of `data.harbors` as a small box in the colour of its home faction (grey when neutral).
static func build_harbors(data: MapData) -> Node3D:
	var root := Node3D.new()
	root.name = "Harbors"
	var home_color := {}
	for f in data.homes:
		home_color[data.homes[f]["region"]] = FACTION_COLORS.get(f, Color.WHITE)
	for h in data.harbors:
		var cube := BoxMesh.new()
		cube.size = Vector3.ONE * data.tile_m * 1.2
		var c: Color = home_color.get(h["region"], Color(0.8, 0.8, 0.85))
		root.add_child(_marker(cube, c.darkened(0.2), ground_pos(data, h["position"], cube.size.y * 0.5), "Harbor_" + h["id"]))
	return root


## Monster slots: a sphere at the fixed position, or at the first route point
## (roamers) plus a route polyline in the tier colour.
static func build_monsters(data: MapData) -> Node3D:
	var root := Node3D.new()
	root.name = "Monsters"
	var s := data.tile_m
	for m in data.monsters:
		var c: Color = TIER_COLORS.get(m["tier"], Color.WHITE)
		var pos: Vector2 = m["position"]
		var route: Array = m["route"]
		if not is_finite(pos.x) and not route.is_empty():
			pos = route[0]
		if not is_finite(pos.x):
			continue
		var sph := SphereMesh.new()
		var r := s * (2.0 if m["tier"] != "minor" else 1.2)
		sph.radius = r
		sph.height = r * 2.0
		var lift := r + (0.0 if m["layer"] != "sea" else 0.0)
		root.add_child(_marker(sph, c, ground_pos(data, pos, lift), "Monster_" + m["id"]))
		if route.size() >= 2:
			var pts := PackedVector3Array()
			var cnt := route.size() if m["closed"] else route.size() - 1
			for i in cnt:
				var a: Vector2 = route[i]
				var b: Vector2 = route[(i + 1) % route.size()]
				pts.append(ground_pos(data, a, 1.0))
				pts.append(ground_pos(data, b, 1.0))
			root.add_child(_lines_instance("Route_" + m["id"], pts, c))
	return root


## Generic point features (proto0: chokepoint, bronze_mine, sanctuary) and
## faction starts are already in `homes`.
static func build_features(data: MapData) -> Node3D:
	var root := Node3D.new()
	root.name = "Features"
	var colors := {"chokepoint": Color(1, 0.2, 0.2), "bronze_mine": Color(0.8, 0.5, 0.2), "sanctuary": Color(0.9, 0.9, 1.0)}
	var i := 0
	for fe in data.features:
		var b := BoxMesh.new()
		b.size = Vector3.ONE * data.tile_m * 1.5
		root.add_child(_marker(b, colors.get(fe["type"], Color.WHITE), ground_pos(data, fe["position"], b.size.y * 0.5), "%s_%d" % [fe["type"], i]))
		i += 1
	return root
