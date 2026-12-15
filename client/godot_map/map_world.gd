class_name MapWorld
extends Node3D
## Everything the loader can draw, assembled in one node, so a client needs one call:
##
##   var w := MapWorld.new(); add_child(w); w.load_map("<repo>/maps/crete_proto/map.json", "<repo>/assets")
##   ... each sim tick:  w.set_tick(tick)   # moves roaming monsters
##
## Children: Terrain, Props (scatter + flora), Monsters, Labyrinth (a separate layer
## 20 m below Knossos; show it with show_labyrinth(true), which hides the surface).
## match_seed/season only affect the Labyrinth, which is a pure function of both.

var data: MapData
var monsters: MonstersBuilder
var labyrinth_node: Node3D
var terrain_node: Node3D
var props_node: Node3D
var monsters_node: Node3D
var errors: PackedStringArray = PackedStringArray()
## Vertical exaggeration of the terrain mesh only (a viewing aid; props keep true height).
var exaggeration: float = 1.0


func load_map(map_path: String, assets_dir: String, match_seed: int = 1, season: int = 0, tick: int = 0) -> bool:
	for c in get_children():
		c.queue_free()
	errors = PackedStringArray()
	data = MapData.load_file(map_path)
	if not data.ok():
		errors.append_array(data.errors)
		return false
	terrain_node = MapMesh.build_node(data, exaggeration)
	add_child(terrain_node)
	var dir := map_path.get_base_dir()
	var sc: MapScatter = null
	if FileAccess.file_exists(dir.path_join("scatter.bin")):
		sc = MapScatter.load_dir(dir)
		if not sc.ok():
			errors.append_array(sc.errors)  # refused: draw without scatter rather than trust it
			sc = null
	var wr: WaterRoads = null
	if FileAccess.file_exists(dir.path_join("roads_rivers.json")):
		wr = WaterRoads.load_dir(dir, data)
		if not wr.ok():
			errors.append_array(wr.errors)
			wr = null
	if assets_dir != "":
		props_node = PropsBuilder.new().build(data, assets_dir, sc, wr)
		add_child(props_node)
		monsters = MonstersBuilder.new()
		monsters_node = monsters.build(data, assets_dir, tick)
		add_child(monsters_node)
		var map_json: Variant = JSON.parse_string(FileAccess.get_file_as_string(map_path))
		if data.format_kind == MapData.FORMAT_LAYERS and typeof(map_json) == TYPE_DICTIONARY and map_json.has("labyrinth"):
			var lab := FairLabyrinthGen.generate(match_seed, season)
			labyrinth_node = LabyrinthBuilder.new().build(lab, assets_dir, LabyrinthBuilder.origin_from_map(data, map_json))
			labyrinth_node.visible = false
			add_child(labyrinth_node)
	return errors.is_empty()


func set_tick(tick: int) -> void:
	if monsters != null:
		monsters.update(tick)


## The Labyrinth is under Knossos, so showing it hides the surface layer.
func show_labyrinth(on: bool) -> void:
	if labyrinth_node == null:
		return
	labyrinth_node.visible = on
	for n in [terrain_node, props_node, monsters_node]:
		if n != null:
			n.visible = not on
