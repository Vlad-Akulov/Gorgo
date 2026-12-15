class_name MapSiege
extends RefCounted
## Draws the siege of a city (Troy): wall ring, towers, gates, the palladion and a phase/countdown label,
## from `MapData.siege` and `MapData.siege_state(tick)`.  Placeholder art, flat vertex colours.
##
##   var node := MapSiege.build_node(data, tick)   # Node3D "Siege"; add_child it
##   MapSiege.apply(node, data, new_tick)          # redraws only when the stage changes, the label every call
##
## Geometry (all guesses, tune freely):
##  * Wall height: `siege.walls.height_m` from the map (Troy says 12 m); 4 m when the map gives none.
##    Thickness 3 m, base sunk 1 m below the terrain so it hugs slopes. The wall is a ribbon sampled every
##    ~6 m along the polygon, each sample at the terrain height there.
##  * Towers (8-sided prisms, radius 4.5 m, 1.35 x wall height) on every polygon corner and at least every 48 m.
##  * Gates: the opening is half of width_tiles * tile_m (24 m for 3 tiles) centred on the gate position
##    (which lies on the wall polygon, validated within 0.5 m; the arc and tangent come from the nearest edge). Two posts of 1.5 x wall height,
##    and a tall gold marker pole. Node "Gate_<id>" sits on the wall at the opening; meta json_position is the map's.
##  * Breach stages (stage key 1..3): a section of 25 / 50 / 75 percent of the wall length, centred on the
##    "weakest" gate (the first gate in the list, Scaean for Troy), is lowered to rubble (18 percent of the height)
##    with an 18 m taper back to full height. Fallen (key 4): the whole wall is rubble (9..18 percent), towers stubs.
##  * Siege camps are plots of class troy_camp in sites.json: MapSites draws them, not this file.

const STEP_M := 6.0
const THICKNESS_M := 3.0
const SINK_M := 1.0
const RUBBLE := 0.18
const TAPER_M := 18.0
const TOWER_EVERY_M := 48.0
const TOWER_R := 4.5
const TOWER_SIDES := 8
const TOWER_HEIGHT_X := 1.35
const GATE_OPEN_FRAC := 0.5
const STONE := Color(0.74, 0.70, 0.62)
const STONE_DARK := Color(0.52, 0.48, 0.42)
const RUBBLE_COL := Color(0.45, 0.40, 0.34)
const GOLD := Color(1.0, 0.8, 0.2)


## Which look the state has: 0 intact, 1..3 breach stages, 4 fallen.
static func stage_key(state: Dictionary) -> int:
	return 4 if state["phase"] == "fallen" else int(state["breach_stage"])


## Wall samples and gate openings of the map (independent of the tick).
## {samples: [{pos:Vector2, arc:float, ground:float, nrm:Vector2}], length, height, gates: [{id, arc, half, pos:Vector2,
##  tangent:Vector2, ground}], weak_arc}
static func layout(data: MapData) -> Dictionary:
	var poly: PackedVector2Array = data.siege["polygon"]
	var n := poly.size()
	var pts: Array[Vector2] = []
	var arcs: Array[float] = []
	var acc := 0.0
	for i in n:
		var a := poly[i]
		var b := poly[(i + 1) % n]
		var l := a.distance_to(b)
		var k := maxi(1, int(ceil(l / STEP_M)))
		for j in k:
			pts.append(a.lerp(b, float(j) / k))
			arcs.append(acc + l * float(j) / k)
		acc += l
	var samples: Array[Dictionary] = []
	for i in pts.size():
		var prev := pts[(i - 1 + pts.size()) % pts.size()]
		var nxt := pts[(i + 1) % pts.size()]
		var t := (nxt - prev).normalized()
		samples.append({"pos": pts[i], "arc": arcs[i], "ground": data.height_at(pts[i]), "nrm": Vector2(-t.y, t.x)})
	var gates: Array[Dictionary] = []
	for g in data.siege["gates"]:
		var nr := MapData.ring_nearest(poly, g["position"])
		var e := _tangent_at(poly, nr["arc"])
		gates.append({"id": g["id"], "arc": nr["arc"], "half": g["width_tiles"] * data.tile_m * GATE_OPEN_FRAC * 0.5,
			"pos": g["position"], "tangent": e, "ground": data.height_at(g["position"])})
	return {"samples": samples, "length": acc, "height": data.siege["wall_height_m"], "gates": gates,
		"weak_arc": gates[0]["arc"] if not gates.is_empty() else 0.0}


static func _tangent_at(poly: PackedVector2Array, arc: float) -> Vector2:
	var acc := 0.0
	for i in poly.size():
		var a := poly[i]
		var b := poly[(i + 1) % poly.size()]
		var l := a.distance_to(b)
		if arc <= acc + l:
			return (b - a).normalized()
		acc += l
	return (poly[1] - poly[0]).normalized()


static func _circ(a: float, b: float, length: float) -> float:
	var d := absf(a - b)
	return minf(d, length - d)


static func in_gate(lay: Dictionary, arc: float, margin: float = 0.0) -> bool:
	for g in lay["gates"]:
		if _circ(arc, g["arc"], lay["length"]) < g["half"] + margin:
			return true
	return false


static func _rubble(idx: int) -> float:
	return RUBBLE * (0.5 + 0.5 * fposmod(sin(idx * 12.9898) * 43758.5453, 1.0))


## Fraction of full height (0..1) of the wall at arc length `arc` for a stage key.
static func height_factor(lay: Dictionary, key: int, arc: float, idx: int) -> float:
	if key >= 4:
		return _rubble(idx)
	if key <= 0:
		return 1.0
	var half: float = 0.125 * key * lay["length"]
	var d := _circ(arc, lay["weak_arc"], lay["length"])
	if d <= half:
		return _rubble(idx)
	if d < half + TAPER_M:
		return lerpf(_rubble(idx), 1.0, (d - half) / TAPER_M)
	return 1.0


## Sum of wall top heights above the terrain (metres) over all wall samples outside gate openings: the metric
## that must strictly decrease from stage to stage.
static func height_sum(data: MapData, lay: Dictionary, key: int) -> float:
	var s := 0.0
	var h: float = lay["height"]
	for i in lay["samples"].size():
		var sm: Dictionary = lay["samples"][i]
		if not in_gate(lay, sm["arc"]):
			s += h * height_factor(lay, key, sm["arc"], i)
	return s


# ------------------------------------------------------------ mesh helpers

class MeshBuf:
	var v := PackedVector3Array()
	var n := PackedVector3Array()
	var c := PackedColorArray()
	var idx := PackedInt32Array()

	func quad(a: Vector3, b: Vector3, cc: Vector3, d: Vector3, col: Color, hint: Vector3) -> void:
		var nn := (b - a).cross(d - a)
		if nn.length_squared() < 1e-9:
			nn = (cc - a).cross(d - a)
		nn = nn.normalized()
		if nn.dot(hint) < 0.0:
			nn = -nn  # lighting uses this normal: make it face the way the caller says
		var o := v.size()
		for p in [a, b, cc, d]:
			v.append(p)
			n.append(nn)
			c.append(col)
		idx.append_array(PackedInt32Array([o, o + 1, o + 2, o, o + 2, o + 3]))

	func box(center: Vector3, half: Vector3, yaw_dir: Vector2, col: Color) -> void:
		# axis-aligned in a frame whose x axis is yaw_dir (map xy), y up
		var ex := Vector3(yaw_dir.x, 0, yaw_dir.y) * half.x
		var ez := Vector3(-yaw_dir.y, 0, yaw_dir.x) * half.z
		var ey := Vector3(0, half.y, 0)
		for s in [-1.0, 1.0]:
			quad(center + ex * s - ez - ey, center + ex * s + ez - ey, center + ex * s + ez + ey, center + ex * s - ez + ey, col, ex * s)
			quad(center + ez * s - ex - ey, center + ez * s + ex - ey, center + ez * s + ex + ey, center + ez * s - ex + ey, col, ez * s)
		quad(center - ex - ez + ey, center + ex - ez + ey, center + ex + ez + ey, center - ex + ez + ey, col, Vector3.UP)

	## Upright tapered prism with a top cap; base centre `c` (y = bottom).
	func prism(c: Vector3, r0: float, r1: float, h: float, sides: int, col: Color) -> void:
		for i in sides:
			var a0 := TAU * i / sides
			var a1 := TAU * (i + 1) / sides
			var d0 := Vector3(cos(a0), 0, sin(a0))
			var d1 := Vector3(cos(a1), 0, sin(a1))
			quad(c + d0 * r0, c + d1 * r0, c + d1 * r1 + Vector3(0, h, 0), c + d0 * r1 + Vector3(0, h, 0), col, d0 + d1)
			quad(c + Vector3(0, h, 0), c + d1 * r1 + Vector3(0, h, 0), c + d0 * r1 + Vector3(0, h, 0), c + d0 * r1 + Vector3(0, h, 0), col.lightened(0.15), Vector3.UP)

	func mesh() -> ArrayMesh:
		var m := ArrayMesh.new()
		if v.is_empty():
			return m
		var arr := []
		arr.resize(Mesh.ARRAY_MAX)
		arr[Mesh.ARRAY_VERTEX] = v
		arr[Mesh.ARRAY_NORMAL] = n
		arr[Mesh.ARRAY_COLOR] = c
		arr[Mesh.ARRAY_INDEX] = idx
		m.add_surface_from_arrays(Mesh.PRIMITIVE_TRIANGLES, arr)
		return m


static func _material() -> StandardMaterial3D:
	var m := StandardMaterial3D.new()
	m.vertex_color_use_as_albedo = true
	m.cull_mode = BaseMaterial3D.CULL_DISABLED
	m.roughness = 0.95
	return m


static func _stone_color(f: float, idx: int) -> Color:
	var jitter := 0.04 * sin(idx * 3.7)
	var c := RUBBLE_COL.lerp(STONE, smoothstep(0.25, 0.9, f))
	return Color(c.r + jitter, c.g + jitter, c.b + jitter)


## Wall ribbon mesh; returns {mesh, vertices, height_sum}.
static func build_wall(data: MapData, lay: Dictionary, key: int) -> Dictionary:
	var mb := MeshBuf.new()
	var sm: Array = lay["samples"]
	var h: float = lay["height"]
	var half_t := THICKNESS_M * 0.5
	var hsum := 0.0
	for i in sm.size():
		var a: Dictionary = sm[i]
		var b: Dictionary = sm[(i + 1) % sm.size()]
		var mid_arc: float = a["arc"] + 0.5 * a["pos"].distance_to(b["pos"])
		if in_gate(lay, mid_arc):
			continue
		var fa := height_factor(lay, key, a["arc"], i)
		var fb := height_factor(lay, key, b["arc"], (i + 1) % sm.size())
		hsum += h * fa
		var ta: float = a["ground"] + h * fa
		var tb: float = b["ground"] + h * fb
		var ba: float = a["ground"] - SINK_M
		var bb: float = b["ground"] - SINK_M
		var ao: Vector2 = a["pos"] + a["nrm"] * half_t
		var ai: Vector2 = a["pos"] - a["nrm"] * half_t
		var bo: Vector2 = b["pos"] + b["nrm"] * half_t
		var bi: Vector2 = b["pos"] - b["nrm"] * half_t
		var col := _stone_color(0.5 * (fa + fb), i)
		mb.quad(Vector3(ao.x, ba, ao.y), Vector3(bo.x, bb, bo.y), Vector3(bo.x, tb, bo.y), Vector3(ao.x, ta, ao.y), col, Vector3(a["nrm"].x, 0, a["nrm"].y))
		mb.quad(Vector3(bi.x, bb, bi.y), Vector3(ai.x, ba, ai.y), Vector3(ai.x, ta, ai.y), Vector3(bi.x, tb, bi.y), col, Vector3(-a["nrm"].x, 0, -a["nrm"].y))
		mb.quad(Vector3(ao.x, ta, ao.y), Vector3(bo.x, tb, bo.y), Vector3(bi.x, tb, bi.y), Vector3(ai.x, ta, ai.y), col.lightened(0.12), Vector3.UP)
	return {"mesh": mb.mesh(), "vertices": mb.v.size(), "height_sum": hsum}


static func _tower_points(data: MapData, lay: Dictionary) -> Array[float]:
	## arc lengths of towers: every polygon corner plus fill so no gap exceeds TOWER_EVERY_M
	var poly: PackedVector2Array = data.siege["polygon"]
	var out: Array[float] = []
	var acc := 0.0
	for i in poly.size():
		var l := poly[i].distance_to(poly[(i + 1) % poly.size()])
		var k := maxi(1, int(ceil(l / TOWER_EVERY_M)))
		for j in k:
			out.append(acc + l * float(j) / k)
		acc += l
	return out


static func build_towers(data: MapData, lay: Dictionary, key: int) -> Dictionary:
	var mb := MeshBuf.new()
	var h: float = lay["height"]
	var poly: PackedVector2Array = data.siege["polygon"]
	var count := 0
	var arcs := _tower_points(data, lay)
	for i in arcs.size():
		var arc: float = arcs[i]
		if in_gate(lay, arc, TOWER_R + 3.0):
			continue
		var p := _point_at(poly, arc)
		var f := height_factor(lay, key, arc, 1000 + i)
		var g := data.height_at(p)
		var top := g + h * TOWER_HEIGHT_X * maxf(f, 0.12)
		var base := g - SINK_M
		var col := _stone_color(f, i).darkened(0.12)
		for s in TOWER_SIDES:
			var a0 := TAU * s / TOWER_SIDES
			var a1 := TAU * (s + 1) / TOWER_SIDES
			var p0 := p + Vector2(cos(a0), sin(a0)) * TOWER_R
			var p1 := p + Vector2(cos(a1), sin(a1)) * TOWER_R
			mb.quad(Vector3(p0.x, base, p0.y), Vector3(p1.x, base, p1.y), Vector3(p1.x, top, p1.y), Vector3(p0.x, top, p0.y), col, Vector3(p0.x + p1.x - 2.0 * p.x, 0, p0.y + p1.y - 2.0 * p.y))
			mb.quad(Vector3(p.x, top, p.y), Vector3(p1.x, top, p1.y), Vector3(p0.x, top, p0.y), Vector3(p0.x, top, p0.y), STONE_DARK, Vector3.UP)
		count += 1
	return {"mesh": mb.mesh(), "vertices": mb.v.size(), "count": count}


static func _point_at(poly: PackedVector2Array, arc: float) -> Vector2:
	var acc := 0.0
	for i in poly.size():
		var a := poly[i]
		var b := poly[(i + 1) % poly.size()]
		var l := a.distance_to(b)
		if arc <= acc + l:
			return a.lerp(b, (arc - acc) / l if l > 0.0 else 0.0)
		acc += l
	return poly[0]


static func _mesh_node(name: String, m: ArrayMesh) -> MeshInstance3D:
	var mi := MeshInstance3D.new()
	mi.name = name
	mi.mesh = m
	mi.material_override = _material()
	return mi


static func _build_gate(data: MapData, lay: Dictionary, g: Dictionary, raw: Dictionary, key: int) -> Node3D:
	var node := Node3D.new()
	node.name = "Gate_" + str(g["id"])
	var p: Vector2 = g["pos"]
	node.position = Vector3(p.x, g["ground"], p.y)
	node.set_meta("gate_id", g["id"])
	node.set_meta("json_position", raw["position"])
	node.set_meta("opening_m", g["half"] * 2.0)
	var h: float = lay["height"]
	var post_h := h * 1.5 * (0.3 if key >= 4 else 1.0)
	var mb := MeshBuf.new()
	var t: Vector2 = g["tangent"]
	for s in [-1.0, 1.0]:
		var off: Vector2 = t * (g["half"] + 2.0) * s
		var base: float = data.height_at(p + off) - g["ground"]
		mb.box(Vector3(off.x, base + post_h * 0.5 - SINK_M * 0.5, off.y), Vector3(2.5, post_h * 0.5 + SINK_M * 0.5, 2.5), t, STONE_DARK)
	# lintel only while the wall stands
	if key == 0:
		mb.box(Vector3(0, post_h - 1.5, 0), Vector3(g["half"] + 4.5, 1.5, 1.5), t, STONE_DARK)
	node.add_child(_mesh_node("Posts", mb.mesh()))
	# marker: gold pole with a blocky ball on top, tall enough to read from far away
	var gm := MeshBuf.new()
	gm.prism(Vector3.ZERO, 0.9, 0.7, 40.0, 8, GOLD)
	gm.prism(Vector3(0, 40.0, 0), 3.0, 3.0, 6.0, 8, GOLD)
	var marker := _mesh_node("Marker", gm.mesh())
	marker.material_override = _gold_material()
	node.add_child(marker)
	return node


static func _gold_material() -> StandardMaterial3D:
	var m := _material()
	m.emission_enabled = true
	m.emission = GOLD * 0.4
	return m


static func _build_palladion(data: MapData) -> Node3D:
	var node := Node3D.new()
	node.name = "Palladion"
	var c: Vector2 = data.siege["center"]
	node.position = Vector3(c.x, data.height_at(c), c.y)
	var mb := MeshBuf.new()
	mb.box(Vector3(0, 1.5, 0), Vector3(4, 2.5, 4), Vector2(1, 0), STONE)
	var gb := MeshBuf.new()
	gb.prism(Vector3(0, 4, 0), 2.0, 1.0, 9.0, 8, GOLD)
	gb.prism(Vector3(0, 13, 0), 1.6, 1.0, 3.0, 8, GOLD)
	node.add_child(_mesh_node("Pedestal", mb.mesh()))
	var fig := _mesh_node("Statue", gb.mesh())
	fig.material_override = _gold_material()
	node.add_child(fig)
	return node


static func label_text(data: MapData, state: Dictionary) -> String:
	var sec_names: Array = data.siege["seasons"]
	var hz: int = data.siege["tick_hz"]
	var secs: int = int(ceil(float(state["ticks_to_fall"]) / hz))
	var first := "%s: %s" % [str(data.siege["city"]).to_upper(), str(state["phase"]).to_upper()]
	if state["phase"] == "breaching":
		first += " (breach %d/3)" % state["breach_stage"]
	var sname := str(sec_names[state["season"]]).capitalize()
	var l2 := "walls %d%%  %s" % [roundi(state["wall_integrity"] * 100.0), sname]
	var l3 := "%s goes to the strongest" % str(data.siege["prize_relic"]).capitalize() if state["phase"] == "fallen" \
		else "falls in %d:%02d" % [secs / 60, secs % 60]
	return "%s\n%s\n%s" % [first, l2, l3]


## Builds the whole siege node for a tick. Meta: "stage_key", "wall_vertices", "wall_height_sum", "tower_count".
static func build_node(data: MapData, tick: int = 0) -> Node3D:
	var root := Node3D.new()
	root.name = "Siege"
	if not data.has_siege() or not data.ok():
		return root
	var lbl := Label3D.new()
	lbl.name = "Label"
	lbl.billboard = BaseMaterial3D.BILLBOARD_ENABLED
	lbl.no_depth_test = true
	lbl.font_size = 72
	lbl.outline_size = 24
	lbl.pixel_size = 0.14
	lbl.modulate = Color(1, 0.95, 0.8)
	var c: Vector2 = data.siege["center"]
	lbl.position = Vector3(c.x, data.height_at(c) + 90.0, c.y)
	root.add_child(lbl)
	var pal := _build_palladion(data)
	root.add_child(pal)
	apply(root, data, tick, true)
	return root


static func apply(root: Node3D, data: MapData, tick: int, force: bool = false) -> void:
	if not data.has_siege():
		return
	var state := data.siege_state(tick)
	var key := stage_key(state)
	root.set_meta("state", state)
	(root.get_node("Label") as Label3D).text = label_text(data, state)
	if not force and root.has_meta("stage_key") and root.get_meta("stage_key") == key:
		return
	root.set_meta("stage_key", key)
	for n in ["Wall", "Towers"]:
		var old := root.get_node_or_null(n)
		if old != null:
			root.remove_child(old)
			old.free()
	for ch in root.get_children():
		if ch.name.begins_with("Gate_"):
			root.remove_child(ch)
			ch.free()
	var lay := layout(data)
	var w := build_wall(data, lay, key)
	root.add_child(_mesh_node("Wall", w["mesh"]))
	var t := build_towers(data, lay, key)
	root.add_child(_mesh_node("Towers", t["mesh"]))
	for i in lay["gates"].size():
		root.add_child(_build_gate(data, lay, lay["gates"][i], data.siege["gates"][i], key))
	root.set_meta("wall_vertices", w["vertices"])
	root.set_meta("wall_height_sum", w["height_sum"])
	root.set_meta("tower_count", t["count"])
