class_name Footprint
extends RefCounted
## What of a drawn thing stands at the Spartan's body height, seen from above, as cells of CELL metres round its origin.

const CELL := 0.1
const LOW := 0.45   # below this he steps over it (roots, kerbs, paving)
const HIGH := 1.7   # above this it passes over his head (tree crowns, awnings)


## cell (Vector2i) -> how high the drawing stands there, to STEP, from LOW up to `ceiling`: what a shot can meet.
const STEP := 0.1

static func tops(node: Node3D, ceiling: float) -> Dictionary:
	var out := {}
	var level := LOW
	while level < ceiling - 0.001:
		for c: Vector2i in of(node, level, 1000.0):
			out[c] = minf(level + STEP, ceiling)
		level += STEP
	return out


## How high a shape's drawing stands: of the drawn cells inside the rounded box [cx, cz, hx, hz, r], the height that
## three quarters of them reach no higher than, so that one sprig or spike does not count for the whole.
static func height_in(tops_: Dictionary, row: Array) -> float:
	var found: Array[float] = []
	for c: Vector2i in tops_:
		var d := (centre(c) - Vector2(row[0], row[1])).abs() - Vector2(row[2], row[3])
		if d.max(Vector2.ZERO).length() <= float(row[4]) + 0.001:
			found.append(tops_[c])
	found.sort()
	return found[int((found.size() - 1) * 0.75)] if not found.is_empty() else 0.0


## cell (Vector2i) -> true. `node` stands at the origin on flat ground.
static func of(node: Node3D, low := LOW, high := HIGH) -> Dictionary:
	var cells := {}
	_walk(node, Transform3D.IDENTITY, cells, low, high)
	return _filled(cells)


static func _walk(n: Node, xf: Transform3D, cells: Dictionary, low: float, high: float) -> void:
	if n is Node3D:
		if not (n as Node3D).visible:
			return
		xf = xf * (n as Node3D).transform
	if n is MeshInstance3D and (n as MeshInstance3D).mesh != null:
		add_mesh(cells, (n as MeshInstance3D).mesh, xf, low, high)
	for c in n.get_children():
		_walk(c, xf, cells, low, high)


static func add_mesh(cells: Dictionary, mesh: Mesh, xf: Transform3D, low := LOW, high := HIGH) -> void:
	for s in mesh.get_surface_count():
		var arr := mesh.surface_get_arrays(s)
		var verts: PackedVector3Array = arr[Mesh.ARRAY_VERTEX]
		var index = arr[Mesh.ARRAY_INDEX]
		var n: int = index.size() if index != null and index.size() > 0 else verts.size()
		for i in range(0, n - 2, 3):
			var poly: Array = []
			for k in 3:
				poly.append(xf * verts[index[i + k] if index != null and index.size() > 0 else i + k])
			poly = _clip(_clip(poly, low, 1.0), high, -1.0)
			if poly.size() >= 3:
				_raster(cells, poly)


## Keeps the part of a polygon with (y - level) * sign >= 0.
static func _clip(poly: Array, level: float, sign: float) -> Array:
	var out: Array = []
	for i in poly.size():
		var a: Vector3 = poly[i]
		var b: Vector3 = poly[(i + 1) % poly.size()]
		var da := (a.y - level) * sign
		var db := (b.y - level) * sign
		if da >= 0.0:
			out.append(a)
		if (da >= 0.0) != (db >= 0.0):
			out.append(a.lerp(b, da / (da - db)))
	return out


static func _raster(cells: Dictionary, poly: Array) -> void:
	var flat := PackedVector2Array()
	for p: Vector3 in poly:
		flat.append(Vector2(p.x, p.z))
	for i in flat.size():  # the edges, so that walls seen end on still count
		var a := flat[i]
		var b := flat[(i + 1) % flat.size()]
		var steps := int(a.distance_to(b) / (CELL * 0.5)) + 1
		for k in steps + 1:
			var q := a.lerp(b, float(k) / steps)
			cells[Vector2i(floori(q.x / CELL), floori(q.y / CELL))] = true
	for i in range(1, flat.size() - 1):
		var a := flat[0]
		var b := flat[i]
		var c := flat[i + 1]
		if absf((b - a).cross(c - a)) < CELL * CELL * 0.1:
			continue
		var lo := a.min(b).min(c)
		var hi := a.max(b).max(c)
		for y in range(floori(lo.y / CELL), floori(hi.y / CELL) + 1):
			for x in range(floori(lo.x / CELL), floori(hi.x / CELL) + 1):
				if Geometry2D.point_is_inside_triangle(Vector2(x + 0.5, y + 0.5) * CELL, a, b, c):
					cells[Vector2i(x, y)] = true


## Adds what the surfaces close in: every empty cell that cannot be reached from outside.
static func _filled(cells: Dictionary) -> Dictionary:
	if cells.is_empty():
		return cells
	var lo := Vector2i(1 << 20, 1 << 20)
	var hi := -lo
	for c: Vector2i in cells:
		lo = lo.min(c)
		hi = hi.max(c)
	lo -= Vector2i.ONE
	hi += Vector2i.ONE
	var outside := {lo: true}
	var todo: Array[Vector2i] = [lo]
	while not todo.is_empty():
		var c: Vector2i = todo.pop_back()
		for d in [Vector2i.LEFT, Vector2i.RIGHT, Vector2i.UP, Vector2i.DOWN]:
			var q: Vector2i = c + d
			if q.x >= lo.x and q.y >= lo.y and q.x <= hi.x and q.y <= hi.y and not outside.has(q) and not cells.has(q):
				outside[q] = true
				todo.append(q)
	var out := {}
	for y in range(lo.y, hi.y + 1):
		for x in range(lo.x, hi.x + 1):
			if not outside.has(Vector2i(x, y)):
				out[Vector2i(x, y)] = true
	return out


static func centre(c: Vector2i) -> Vector2:
	return (Vector2(c) + Vector2(0.5, 0.5)) * CELL
