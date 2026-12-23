class_name LegRig
extends RefCounted
## Walking legs for the one-mesh infantry models: the triangles that lie wholly below the hip and on one side of the
## middle are cut off into a leg that swings from the hip. UnitAnim turns the two pivots in step with its walk.

const HIPS := {"theban_brute": 1.3, "theban_brute_heavy": 1.3, "bronze_automaton_guard": 1.35,
	"athenian_farmer_with_scythe": 0.86, "athenian_strategos_hero": 1.05, "athenian_hoplite": 0.97}
const HIP := 0.97
const WIDE := ["theban_brute", "theban_brute_heavy", "bronze_automaton_guard"]  # legs set far apart

static var _cuts: Dictionary = {}  # mesh RID id -> [body, left, right] (a part may be null)


## Cuts legs off every mesh under `model`; returns the hip pivots [left, right], or [] if nothing there is a leg.
static func rig(entity: String, model: Node3D) -> Array:
	var hip: float = HIPS.get(entity, HIP)
	var pivots: Array = []
	for mi: MeshInstance3D in model.find_children("*", "MeshInstance3D", true, false):
		if not (mi.mesh is ArrayMesh) or not _upright(mi, model):
			continue
		var cut := _cut(mi.mesh as ArrayMesh, hip, 0.55 if entity in WIDE else 0.32)
		if cut[1] == null or cut[2] == null:
			continue
		if pivots.is_empty():
			for side in 2:
				var p := Node3D.new()
				p.name = "Hip%d" % side
				p.position = Vector3(0, hip, 0)
				model.add_child(p)
				pivots.append(p)
		for side in 2:
			var leg := MeshInstance3D.new()
			leg.mesh = cut[side + 1]
			leg.position = Vector3(0, -hip, 0)
			leg.cast_shadow = mi.cast_shadow
			(pivots[side] as Node3D).add_child(leg)
		mi.mesh = cut[0]
	return pivots


## The mesh sits in the model unmoved, so its own coordinates are the model's.
static func _upright(mi: Node3D, model: Node3D) -> bool:
	var n: Node3D = mi
	while n != null and n != model:
		if not n.transform.is_equal_approx(Transform3D.IDENTITY):
			return false
		n = n.get_parent() as Node3D
	return true


## `reach`: nothing farther out from the middle than this is a leg (a scythe or a shield rim stays put).
static func _cut(mesh: ArrayMesh, hip: float, reach: float) -> Array:
	var key := mesh.get_rid().get_id()
	if _cuts.has(key):
		return _cuts[key]
	var parts := [ArrayMesh.new(), ArrayMesh.new(), ArrayMesh.new()]
	for s in mesh.get_surface_count():
		var arrays := mesh.surface_get_arrays(s)
		var verts: PackedVector3Array = arrays[Mesh.ARRAY_VERTEX]
		var normals: PackedVector3Array = arrays[Mesh.ARRAY_NORMAL]
		var index: PackedInt32Array = arrays[Mesh.ARRAY_INDEX] if arrays[Mesh.ARRAY_INDEX] != null else PackedInt32Array()
		var count := index.size() if not index.is_empty() else verts.size()
		var of: Array = [[], [], []]  # the vertex numbers that go to the body, the left leg and the right
		for t in range(0, count - 2, 3):
			var ids := [t, t + 1, t + 2] if index.is_empty() else [index[t], index[t + 1], index[t + 2]]
			var lo := Vector3.INF
			var hi := -Vector3.INF
			for i: int in ids:
				lo = lo.min(verts[i])
				hi = hi.max(verts[i])
			var part := 0
			if hi.y <= hip and (hi.x <= 0.0 or lo.x >= 0.0) and maxf(absf(lo.x), absf(hi.x)) < reach:
				part = 1 if hi.x <= 0.0 else 2
			(of[part] as Array).append_array(ids)
		for part in 3:
			if (of[part] as Array).is_empty():
				continue
			var v := PackedVector3Array()  # (packed arrays are values: they are filled here, not through the list above)
			var nm := PackedVector3Array()
			for i: int in of[part]:
				v.append(verts[i])
				nm.append(normals[i])
			var out := []
			out.resize(Mesh.ARRAY_MAX)
			out[Mesh.ARRAY_VERTEX] = v
			out[Mesh.ARRAY_NORMAL] = nm
			var m := parts[part] as ArrayMesh
			m.add_surface_from_arrays(Mesh.PRIMITIVE_TRIANGLES, out)
			m.surface_set_material(m.get_surface_count() - 1, mesh.surface_get_material(s))
	var result := []
	for m: ArrayMesh in parts:
		result.append(m if m.get_surface_count() > 0 else null)
	_cuts[key] = result
	return result


## Legs for the one-mesh beasts. Their legs are separate pieces of the mesh (each limb, paw and claw), so whole
## pieces are taken rather than triangles: a piece off the middle that reaches no higher than `top` and comes down
## low. `four`: fore and hind legs move as diagonal pairs; the werewolf has two.
const BEASTS := {
	"calydonian_boar": {"top": 0.85, "four": true}, "wolf_pack_wolf": {"top": 0.7, "four": true},
	"nemean_lion": {"top": 0.95, "four": true}, "lycaon_werewolf": {"top": 1.32, "four": false},
}
const TROT_SWING := 0.45      # radians each way
const TROT_STRIDE_M := 2.4   # used by tests to pose a mid-step

static var _beast_cuts: Dictionary = {}  # mesh RID id -> {leg key -> [ArrayMesh, pivot]}, "body" -> ArrayMesh


## Cuts the legs off a beast; returns their pivots (each with a "swing" meta of +1 or -1), or [] for other models.
static func rig_beast(entity: String, model: Node3D) -> Array:
	var pivots: Array = []
	if not BEASTS.has(entity):
		return pivots
	for mi: MeshInstance3D in model.find_children("*", "MeshInstance3D", true, false):
		if not (mi.mesh is ArrayMesh) or not _upright(mi, model):
			continue
		var cut := _cut_beast(mi.mesh as ArrayMesh, BEASTS[entity])
		for key: Vector2i in cut["legs"]:
			var p := Node3D.new()
			p.position = cut["legs"][key][1]
			p.set_meta("swing", 1.0 if key.x * key.y > 0 else -1.0)
			model.add_child(p)
			var leg := MeshInstance3D.new()
			leg.mesh = cut["legs"][key][0]
			leg.position = -p.position
			leg.cast_shadow = mi.cast_shadow
			p.add_child(leg)
			pivots.append(p)
		if cut["body"] != null:
			mi.mesh = cut["body"]
	return pivots


## Sets the legs for a beast that has covered `walked` metres; `amount` 0 stands it square.
static func trot(pivots: Array, walked: float, amount: float) -> void:
	if pivots.is_empty():
		return
	# one full cycle covers what the planted feet travel (there and back), so they do not skate
	var stride := 4.0 * (pivots[0] as Node3D).position.y * sin(TROT_SWING)
	var a := sin(walked / maxf(stride, 0.5) * TAU) * TROT_SWING * amount
	for p: Node3D in pivots:
		p.rotation.x = a * float(p.get_meta("swing"))


static func _cut_beast(mesh: ArrayMesh, spec: Dictionary) -> Dictionary:
	var id := mesh.get_rid().get_id()
	if _beast_cuts.has(id):
		return _beast_cuts[id]
	var top: float = spec["top"]
	var body := ArrayMesh.new()
	var meshes := {}  # leg key -> ArrayMesh
	var boxes := {}   # leg key -> AABB
	for s in mesh.get_surface_count():
		var arrays := mesh.surface_get_arrays(s)
		var verts: PackedVector3Array = arrays[Mesh.ARRAY_VERTEX]
		var normals: PackedVector3Array = arrays[Mesh.ARRAY_NORMAL]
		var index: PackedInt32Array = arrays[Mesh.ARRAY_INDEX] if arrays[Mesh.ARRAY_INDEX] != null else PackedInt32Array()
		var count := index.size() if not index.is_empty() else verts.size()
		# join triangles that share a corner into pieces (union-find over the corner positions)
		var up := {}
		var find := func(v: Vector3i) -> Vector3i:
			while up.get(v, v) != v:
				up[v] = up.get(up[v], up[v])
				v = up[v]
			return v
		var tris: Array = []  # [vertex numbers, first corner]
		for t in range(0, count - 2, 3):
			var ids := [t, t + 1, t + 2] if index.is_empty() else [index[t], index[t + 1], index[t + 2]]
			var first := Vector3i((verts[ids[0]] * 1000.0).round())
			for k in [1, 2]:
				var a: Vector3i = find.call(Vector3i((verts[ids[k]] * 1000.0).round()))
				var b: Vector3i = find.call(first)
				if a != b:
					up[a] = b
			tris.append([ids, first])
		var pieces := {}  # root -> {"ids": [], "box": AABB}
		for tri in tris:
			var root: Vector3i = find.call(tri[1])
			if not pieces.has(root):
				pieces[root] = {"ids": [], "box": AABB(verts[tri[0][0]], Vector3.ZERO)}
			for i: int in tri[0]:
				(pieces[root]["ids"] as Array).append(i)
				pieces[root]["box"] = (pieces[root]["box"] as AABB).expand(verts[i])
		var of := {}  # key (Vector2i.ZERO = body) -> vertex numbers
		for root in pieces:
			var box: AABB = pieces[root]["box"]
			var mid := box.get_center()
			var key := Vector2i.ZERO
			if absf(mid.x) > 0.1 and box.end.y <= top and box.position.y < 0.6 * top and absf(mid.z) < 1.2:
				key = Vector2i(1 if mid.x > 0 else -1, 1 if (not spec["four"] or mid.z > 0) else -1)
				boxes[key] = (boxes[key] as AABB).merge(box) if boxes.has(key) else box
			if not of.has(key):
				of[key] = []
			(of[key] as Array).append_array(pieces[root]["ids"])
		for key: Vector2i in of:
			var v := PackedVector3Array()
			var nm := PackedVector3Array()
			for i: int in of[key]:
				v.append(verts[i])
				nm.append(normals[i])
			var out := []
			out.resize(Mesh.ARRAY_MAX)
			out[Mesh.ARRAY_VERTEX] = v
			out[Mesh.ARRAY_NORMAL] = nm
			if key != Vector2i.ZERO and not meshes.has(key):
				meshes[key] = ArrayMesh.new()
			var m: ArrayMesh = body if key == Vector2i.ZERO else meshes[key]
			m.add_surface_from_arrays(Mesh.PRIMITIVE_TRIANGLES, out)
			m.surface_set_material(m.get_surface_count() - 1, mesh.surface_get_material(s))
	var legs := {}
	for key: Vector2i in meshes:
		var box: AABB = boxes[key]
		legs[key] = [meshes[key], Vector3(box.get_center().x, box.end.y, box.get_center().z)]
	var result := {"body": body if body.get_surface_count() > 0 else null, "legs": legs}
	_beast_cuts[id] = result
	return result
