class_name MazeView
extends Node3D
## The Labyrinth layer: the maze's walls, floor and ceiling, a gate at every entrance (on the surface and inside),
## and the "F: enter / leave" prompt. Built from the bridge's "maze" message (game/src/bridge/bridge_json.cpp,
## maze_json). Positions are world metres; the maze sits at x >= SHIFT, which is how the server tells layers apart
## (kMazeWorldX in game/include/gorgo/game/sim.h), so surface and maze never overlap on screen.
## Tile map: 2 m tiles, cell (x, y) is tile (2x+1, 2y+1), an open passage is the tile between two cells.
## Rules and numbers: docs/labyrinth.md, "Entering the Labyrinth".

const SHIFT := 4096.0
const REACH := 3.5       # metres: how close a hero must stand to a gate for Use to work (kPortalReachM)
const TILE := 2.0
const WALL_H := 3.2
const N := 1
const E := 2
const S := 4

var portals: Array = []  # [sx, sy, ix, iy] in world metres
var _prompt: Label
var _built := false


func _ready() -> void:
	var layer := CanvasLayer.new()
	add_child(layer)
	_prompt = Label.new()
	_prompt.add_theme_font_size_override("font_size", 28)
	_prompt.add_theme_color_override("font_outline_color", Color(0, 0, 0, 0.9))
	_prompt.add_theme_constant_override("outline_size", 8)
	_prompt.horizontal_alignment = HORIZONTAL_ALIGNMENT_CENTER
	layer.add_child(_prompt)
	_prompt.set_anchors_and_offsets_preset(Control.PRESET_CENTER_BOTTOM)
	_prompt.position.y -= 140
	_prompt.visible = false


## Builds the scene from a "maze" message. Safe to call again with the same maze (the bridge repeats it): it does nothing.
func build(m: Dictionary) -> void:
	if _built:
		return
	var size := int(m.get("size", 41))
	var hex := str(m.get("walls", ""))
	if hex.length() != size * size * 2:
		push_warning("maze message has %d wall bytes, wanted %d" % [hex.length() / 2, size * size])
		return
	_built = true
	var walls := hex.hex_decode()
	portals = m.get("portals", [])
	var tiles := size * 2 + 1
	var solid: Array[Vector2i] = []
	for ty in tiles:
		for tx in tiles:
			if not _is_floor(walls, size, tx, ty):
				solid.append(Vector2i(tx, ty))
	var box := BoxMesh.new()
	box.size = Vector3(TILE, WALL_H, TILE)
	var mm := MultiMesh.new()
	mm.transform_format = MultiMesh.TRANSFORM_3D
	mm.mesh = box
	mm.instance_count = solid.size()
	for i in solid.size():
		var t := solid[i]
		mm.set_instance_transform(i, Transform3D(Basis(), Vector3(SHIFT + t.x * TILE + TILE / 2.0, WALL_H / 2.0, t.y * TILE + TILE / 2.0)))
	var wall_mat := StandardMaterial3D.new()
	wall_mat.albedo_color = Color(0.46, 0.4, 0.33)
	wall_mat.roughness = 0.95
	var wall_inst := MultiMeshInstance3D.new()
	wall_inst.name = "Walls"
	wall_inst.multimesh = mm
	wall_inst.material_override = wall_mat
	add_child(wall_inst)
	var extent := tiles * TILE
	var floor_mesh := PlaneMesh.new()
	floor_mesh.size = Vector2(extent, extent)
	var floor_inst := MeshInstance3D.new()
	floor_inst.name = "Floor"
	floor_inst.mesh = floor_mesh
	floor_inst.position = Vector3(SHIFT + extent / 2.0, 0, extent / 2.0)
	var floor_mat := StandardMaterial3D.new()
	floor_mat.albedo_color = Color(0.3, 0.27, 0.23)
	floor_inst.material_override = floor_mat
	add_child(floor_inst)
	var ceil_inst := MeshInstance3D.new()
	ceil_inst.name = "Ceiling"
	ceil_inst.mesh = floor_mesh
	ceil_inst.position = Vector3(SHIFT + extent / 2.0, WALL_H, extent / 2.0)
	ceil_inst.rotation.x = PI  # faces down
	var ceil_mat := StandardMaterial3D.new()
	ceil_mat.albedo_color = Color(0.18, 0.16, 0.14)
	ceil_inst.material_override = ceil_mat
	add_child(ceil_inst)
	# the chamber floor glows a little so the goal can be found by eye
	var ch: Array = m.get("chamber", [20, 20, 2])
	var cs := float((int(ch[2]) * 2 + 1) * 4)
	var glow := MeshInstance3D.new()
	var gm := PlaneMesh.new()
	gm.size = Vector2(cs, cs)
	glow.mesh = gm
	glow.position = Vector3(SHIFT + float(ch[0]) * 4.0 + 3.0, 0.02, float(ch[1]) * 4.0 + 3.0)
	var glow_mat := StandardMaterial3D.new()
	glow_mat.albedo_color = Color(0.85, 0.6, 0.2)
	glow_mat.emission_enabled = true
	glow_mat.emission = Color(0.85, 0.55, 0.15)
	glow_mat.emission_energy_multiplier = 0.6
	glow.material_override = glow_mat
	add_child(glow)
	for p in portals:
		_add_gate(Vector3(float(p[0]), 0, float(p[1])))
		_add_mark(Vector3(float(p[2]), 0.03, float(p[3])))


static func _is_floor(walls: PackedByteArray, size: int, tx: int, ty: int) -> bool:
	var ox := tx % 2 == 1
	var oy := ty % 2 == 1
	if ox and oy:
		return true
	if not ox and not oy:
		return false
	var cx := (tx - 1) / 2 if ox else tx / 2 - 1  # the cell west of / north of the passage tile
	var cy := (ty - 1) / 2 if oy else ty / 2 - 1
	if cx < 0 or cy < 0 or cx >= size or cy >= size:
		return false
	var bit := E if not ox else S
	if ox and not oy and cy + 1 >= size:
		return false
	if oy and not ox and cx + 1 >= size:
		return false
	return (walls[cy * size + cx] & bit) != 0


## An entrance inside the maze: a glowing disc on the floor of the entrance cell (corridors are only 2 m wide, so no arch).
func _add_mark(at: Vector3) -> void:
	var disc := MeshInstance3D.new()
	var cm := CylinderMesh.new()
	cm.top_radius = 0.9
	cm.bottom_radius = 0.9
	cm.height = 0.02
	disc.mesh = cm
	disc.position = at
	var m := StandardMaterial3D.new()
	m.albedo_color = Color(0.9, 0.6, 0.2)
	m.emission_enabled = true
	m.emission = Color(0.9, 0.55, 0.15)
	m.emission_energy_multiplier = 0.8
	disc.material_override = m
	add_child(disc)
	var light := OmniLight3D.new()
	light.position = at + Vector3(0, 1.8, 0)
	light.omni_range = 7.0
	light.light_color = Color(1.0, 0.7, 0.35)
	light.light_energy = 0.7
	add_child(light)


## A gate on the surface: two pillars and a lintel with a warm light slab, 4 m wide.
func _add_gate(at: Vector3) -> void:
	var g := Node3D.new()
	g.position = at
	var stone := StandardMaterial3D.new()
	stone.albedo_color = Color(0.62, 0.58, 0.5)
	for dx in [-1.6, 1.6]:
		var pillar := MeshInstance3D.new()
		var pm := BoxMesh.new()
		pm.size = Vector3(0.7, 3.6, 0.7)
		pillar.mesh = pm
		pillar.position = Vector3(dx, 1.8, 0)
		pillar.material_override = stone
		g.add_child(pillar)
	var lintel := MeshInstance3D.new()
	var lm := BoxMesh.new()
	lm.size = Vector3(4.0, 0.6, 0.8)
	lintel.mesh = lm
	lintel.position = Vector3(0, 3.9, 0)
	lintel.material_override = stone
	g.add_child(lintel)
	var slab := MeshInstance3D.new()
	var sm := QuadMesh.new()
	sm.size = Vector2(2.5, 3.4)
	slab.mesh = sm
	slab.position = Vector3(0, 1.8, 0)
	var glow := StandardMaterial3D.new()
	glow.albedo_color = Color(0.9, 0.6, 0.2, 0.45)
	glow.emission_enabled = true
	glow.emission = Color(0.9, 0.55, 0.15)
	glow.transparency = BaseMaterial3D.TRANSPARENCY_ALPHA
	glow.cull_mode = BaseMaterial3D.CULL_DISABLED
	slab.material_override = glow
	g.add_child(slab)
	var light := OmniLight3D.new()
	light.position = Vector3(0, 2.2, 0)
	light.omni_range = 9.0
	light.light_color = Color(1.0, 0.7, 0.35)
	light.light_energy = 1.2
	g.add_child(light)
	add_child(g)


## True when a world x is inside the maze layer.
static func inside(x: float) -> bool:
	return x >= SHIFT * 0.5


## The nearest gate the hero (world metres x, y) can use, as {"inside": bool}, or {} when none is in reach. Also shows
## the prompt.
func update_hero(x: float, y: float, show: bool) -> Dictionary:
	var here := inside(x)
	var best := {}
	var best_d := REACH
	for p in portals:
		var d := Vector2(x - float(p[2] if here else p[0]), y - float(p[3] if here else p[1])).length()
		if d <= best_d:
			best_d = d
			best = {"inside": here}
	_prompt.visible = show and not best.is_empty()
	if _prompt.visible:
		_prompt.text = "F   leave the Labyrinth" if here else "F   enter the Labyrinth (the Minotaur hunts here)"
	return best
