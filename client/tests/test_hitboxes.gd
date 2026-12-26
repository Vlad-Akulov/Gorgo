extends SceneTree
## What blocks a walker (game/include/gorgo/game/shapes.inc) is where the model is drawn, between the knee and the
## head: nothing drawn there sticks out more than UNDER past its shape, and no shape reaches more than OVER past the
## drawing. A failure names the model, how far off it is and where.

const UNDER := 0.25  # metres a drawn thing may stick out of what blocks
const OVER := 0.25   # metres a shape may reach past the drawing
const TALL := 2.5    # combat.cpp's kShotHeight: no shape stops a shot higher than this
const OFF := 0.25    # metres the height in shapes.inc may differ from the drawn one
## Where the pieces are too many for boxes to follow: metres allowed instead of UNDER.
const LOOSE := {"b6": 0.55, "exchange": 0.45}
## Building kind, owner tag (1 Thebes, 4 Athens) for each set of PART rows. Kind 0 is the mine.
const BUILDINGS := [[1, 1], [2, 4], [3, 1], [3, 4], [4, 1], [5, 1], [6, 1], [8, 1], [9, 1], [10, 1], [11, 1], [12, 1], [12, 4]]

var fails := 0


func _initialize() -> void:
	var shapes := {}  # model -> [[cx, cz, hx, hz, r]]
	var parts := {}   # [kind, athens] -> [[cx, cz, hx, hz, 0]]
	var text := FileAccess.get_file_as_string(ProjectSettings.globalize_path("res://").path_join("../game/include/gorgo/game/shapes.inc"))
	for line in text.split("\n"):
		if line.begins_with("SHAPE(\""):
			var f := line.trim_prefix("SHAPE(").trim_suffix(")").split(",")
			var name := f[0].strip_edges().trim_prefix("\"").trim_suffix("\"")
			shapes.get_or_add(name, []).append(_numbers(f.slice(1)))
		elif line.begins_with("PART(") or line.begins_with("FIXTURE("):
			var n := _numbers(line.get_slice("(", 1).trim_suffix(")").split(","))
			parts.get_or_add([int(n[0]), int(n[1])], []).append(n.slice(2, 6) + [0.0] + n.slice(6))
	_check(shapes.size() >= 12 and parts.size() >= 12, "shapes.inc was read")
	for name in PropPlacer.SOLID:
		_check(shapes.has(name), "%s is solid and has a shape" % name)
	for name in shapes:
		# A trunk is what blocks of a tree: the crown is over his head, or meant to be walked under.
		var high := 1.0 if name.begins_with("oak") or name.begins_with("olive") or name.begins_with("pine") else Footprint.HIGH
		_compare(name, Models.instance(name), 1.0, shapes[name], high)
	for b in BUILDINGS:
		var look := Models.building_model(b[0], b[1])
		var node: Node3D = Models.built(look[0])
		if node == null:
			node = Models.instance(look[0])
		var athens := 1 if b[1] == 4 else 0
		var rows: Array = parts.get([b[0], athens], parts.get([b[0], 0], []))
		_compare("b%d %s" % [b[0], look[0]], node, float(look[1]), rows, Footprint.HIGH)
	_compare("b0 bronze_mine", Models.instance("bronze_mine"), 1.0, parts.get([0, 0], []), Footprint.HIGH)
	# The fixtures (PART kinds 20 to 25); the den and the fair's stalls are placed by hand.
	var town: Node3D = load("res://scripts/merchant_town.gd").new()
	town._ready()  # (it builds itself there, and nothing is running yet to call it)
	var land: Variant = load("res://scripts/landmarks.gd")
	var fixtures := {20: ["shrine", Models.instance("altar_shrine")], 21: ["trade post", land.make("post")], 22: ["watch-fire", land.make("beacon")],
		23: ["riddle stone", Models.built("objective_stone")], 24: ["exchange", town], 25: ["gate", Models.instance("labyrinth_gate_bronze")]}
	for kind in fixtures:
		_compare(fixtures[kind][0], fixtures[kind][1], 1.0, parts.get([kind, 0], []), Footprint.HIGH)
	var camp: Node3D = load("res://scripts/spartan_camp.gd").build(Vector2.ZERO, false)
	_compare("Spartan camp", camp, 1.0, parts.get([28, 0], []), Footprint.HIGH)
	print("hitboxes: %d failed" % fails)
	quit(1 if fails > 0 else 0)


func _numbers(fields: Array) -> Array:
	return fields.map(func(s: String) -> float: return s.strip_edges().trim_suffix("f").to_float())


func _check(ok: bool, what: String) -> void:
	if not ok:
		fails += 1
		print("FAIL ", what)


## How far `p` is from the nearest of the rounded boxes (0 inside one).
func _past(p: Vector2, rows: Array) -> float:
	var best := 1.0e9
	for s in rows:
		var d := (p - Vector2(s[0], s[1])).abs() - Vector2(s[2], s[3])
		best = minf(best, maxf(0.0, d.max(Vector2.ZERO).length() - s[4]))
	return best


func _compare(name: String, node: Node3D, scale: float, rows: Array, high: float) -> void:
	if node == null or rows.is_empty():
		_check(false, "%s has a model and a shape" % name)
		return
	node.scale *= scale
	var holder := Node3D.new()
	holder.add_child(node)
	var cells := Footprint.of(holder, Footprint.LOW, high)
	# A shot is stopped only as high as the thing is drawn: the last number of a SHAPE or FIXTURE row.
	var shot_rows := rows.filter(func(r: Array) -> bool: return r.size() > 5)
	if not shot_rows.is_empty():
		var tops := Footprint.tops(holder, TALL)
		for r in shot_rows:
			var drawn := Footprint.height_in(tops, r)
			_check(absf(drawn - float(r[5])) <= OFF, "%s: stops shots up to %.1f m but is drawn to %.1f m, near (%.2f, %.2f)" % [name, r[5], drawn, r[0], r[1]])
	holder.free()
	var under := 0.0
	var at := Vector2.ZERO
	var near := {}  # the drawn cells, and those within OVER of one
	var reach := int(ceil(OVER / Footprint.CELL))
	for c: Vector2i in cells:
		var p := Footprint.centre(c)
		var d := _past(p, rows)
		if d > under:
			under = d
			at = p
		for y in range(-reach, reach + 1):
			for x in range(-reach, reach + 1):
				near[c + Vector2i(x, y)] = true
	var bare := 0  # cells that block with nothing drawn near
	var where := Vector2.ZERO
	for s in rows:
		var half := Vector2(s[2] + s[4], s[3] + s[4])
		var from := Vector2i(((Vector2(s[0], s[1]) - half) / Footprint.CELL).floor())
		var to := Vector2i(((Vector2(s[0], s[1]) + half) / Footprint.CELL).floor())
		for y in range(from.y, to.y + 1):
			for x in range(from.x, to.x + 1):
				var c := Vector2i(x, y)
				if not near.has(c) and _past(Footprint.centre(c), [s]) <= 0.0:
					bare += 1
					where = Footprint.centre(c)
	var allowed: float = LOOSE.get(name.get_slice(" ", 0), UNDER)
	_check(under <= allowed, "%s: drawn %.2f m outside what blocks, at %s" % [name, under, at])
	_check(bare == 0, "%s: blocks %.2f square metres where nothing is drawn, near %s" % [name, bare * 0.01, where])
