class_name Crowd
extends Node3D
## Draws the units' rigid parts (bodies, legs, the discs under them) many at a time: one MultiMesh for all that share a
## mesh and materials, so a hundred mercenaries cost what two do. The nodes stay where they are and go on being moved,
## animated, painted and hidden as before; they are only left out of the camera's sight (layers 0) and copied here each
## frame. Skinned soldiers and anything added to a unit later draw themselves.

const LOOK_EVERY := 4

## One mesh of one unit, and what it looked like when it was last put in a batch.
class Part:
	var mi: MeshInstance3D
	var batch: Batch
	var mesh: Mesh
	var paint: Material
	var coat: Material
	var shadow := 0
	var can_squash := false
	var alone := true  # drawn by itself (as every mesh is until it joins a batch)
	var at := Transform3D()
	var squashed := false

	func _init(of: MeshInstance3D) -> void:
		mi = of


class Batch:
	var mm: MultiMesh
	var count := 0
	var held: Array = []  # which part's transform is in each place, so one that stands still is not sent again

	## A MultiMesh forgets its transforms when it is resized.
	func grow() -> void:
		var had := mm.buffer
		mm.instance_count = count + count / 2 + 8
		had.resize(mm.instance_count * 12)
		mm.buffer = had
		held.resize(mm.instance_count)


var _parts: Array = []  # Part
var _groups := {}       # key -> Batch
var _added: Array = []  # roots not yet looked through (they are dressed after they are made)
var _frame := 0


func _init() -> void:
	process_priority = 100  # after the views have moved and the animators posed


## Everything drawn under `root`, from the next frame on.
func add(root: Node3D) -> void:
	_added.append(root)


func _process(_dt: float) -> void:
	for root in _added:
		if not is_instance_valid(root):
			continue
		var meshes: Array = root.find_children("*", "MeshInstance3D", true, false)
		if root is MeshInstance3D:
			meshes.append(root)
		for mi: MeshInstance3D in meshes:
			if mi.mesh != null and mi.skin == null:
				_parts.append(Part.new(mi))
	_added.clear()
	for g: Batch in _groups.values():
		g.count = 0
	_frame += 1
	var kept := 0
	for p: Part in _parts:
		if not is_instance_valid(p.mi):
			continue
		_parts[kept] = p
		kept += 1
		var mi := p.mi
		if not mi.is_visible_in_tree():
			continue
		# What a mesh looks like seldom changes: each is asked every fourth frame. Not its overlay, which is the hit flash:
		# that lasts only a few frames, and every part of a body must show it together.
		if p.batch == null or mi.material_overlay != p.coat or ((_frame + kept) % LOOK_EVERY == 0 and (mi.mesh != p.mesh or mi.material_override != p.paint or mi.cast_shadow != p.shadow)):
			p.mesh = mi.mesh
			p.paint = mi.material_override
			p.coat = mi.material_overlay
			p.shadow = mi.cast_shadow
			p.batch = _batch(mi)
			p.can_squash = p.mesh is ArrayMesh
		var at := mi.global_transform
		var moved := at != p.at
		if moved:
			p.at = at
			# The renderer lights a squashed instance wrongly, so a body that is buckling in death draws itself.
			p.squashed = p.can_squash and _squashed(at.basis)
		# So does one wearing a shader of its own (a shade's sways and fades by where its own node is).
		var alone := p.squashed or p.paint is ShaderMaterial
		if alone != p.alone:
			p.alone = alone
			mi.layers = 1 if alone else 0
		if not alone:
			var g := p.batch
			if g.count == g.mm.instance_count:
				g.grow()
			if moved or g.held[g.count] != p:
				g.held[g.count] = p
				g.mm.set_instance_transform(g.count, at)
			g.count += 1
	_parts.resize(kept)
	for g: Batch in _groups.values():
		g.mm.visible_instance_count = g.count


static func _squashed(b: Basis) -> bool:
	var s := b.get_scale()
	return absf(s.y - s.x) > 0.04 * s.x or absf(s.z - s.x) > 0.04 * s.x


## The batch `mi` belongs in, made on first sight. A MultiMesh takes no per-surface paint, so a painted mesh is copied
## with the paint on it.
func _batch(mi: MeshInstance3D) -> Batch:
	var paint: Array = []
	for s in mi.mesh.get_surface_count():
		paint.append(mi.get_surface_override_material(s))
	var key := [mi.mesh, mi.material_override, mi.material_overlay, mi.cast_shadow, paint]
	if _groups.has(key):
		return _groups[key]
	var mesh: Mesh = mi.mesh
	if paint.any(func(m: Material) -> bool: return m != null):
		mesh = mesh.duplicate()
		for s in paint.size():
			if paint[s] != null:
				mesh.surface_set_material(s, paint[s])
	var inst := MultiMeshInstance3D.new()
	inst.multimesh = MultiMesh.new()
	inst.multimesh.transform_format = MultiMesh.TRANSFORM_3D
	inst.multimesh.mesh = mesh
	inst.material_override = mi.material_override
	inst.material_overlay = mi.material_overlay
	inst.cast_shadow = mi.cast_shadow
	add_child(inst)
	var batch := Batch.new()
	batch.mm = inst.multimesh
	_groups[key] = batch
	return batch
