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
