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
var sites: MapSites          ## null when the map has no sites.json or it was refused (see `errors`)
var sites_node: Node3D
var overlay_node: Node3D     ## created by add_overlay()
var siege_node: Node3D       ## created by add_siege()
var siege_tick: int = 0
## Draw plots and cover (flat boxes). Set before or after load_map.
var show_sites: bool = false:
	set(v):
		show_sites = v
		if sites_node != null:
			sites_node.visible = v
## Storm season shown on the overlay's sea lanes (-1 = none); see set_season().
var season: int = -1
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
	sites = null
	sites_node = null
	overlay_node = null
	siege_node = null
	if FileAccess.file_exists(dir.path_join("sites.json")):
		var ms := MapSites.load_dir(dir)
		if ms.ok():
			sites = ms
			sites_node = ms.build_node(data)
			sites_node.visible = show_sites
			add_child(sites_node)
		else:
			errors.append_array(ms.errors)  # refused: the map is still usable without sites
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
		monsters.animated = true
		monsters_node = monsters.build(data, assets_dir, tick)
		add_child(monsters_node)
		var map_json: Variant = JSON.parse_string(FileAccess.get_file_as_string(map_path))
		if data.format_kind == MapData.FORMAT_LAYERS and typeof(map_json) == TYPE_DICTIONARY and map_json.has("labyrinth"):
			var lab := FairLabyrinthGen.generate(match_seed, season)
			labyrinth_node = LabyrinthBuilder.new().build(lab, assets_dir, LabyrinthBuilder.origin_from_map(data, map_json))
			labyrinth_node.visible = false
			add_child(labyrinth_node)
	return errors.is_empty()


## Builds the overlay (borders, cities, harbours, lanes, monsters) as a child and applies the current season.
func add_overlay() -> Node3D:
	if overlay_node != null:
		overlay_node.queue_free()
	overlay_node = MapOverlay.build(data)
	add_child(overlay_node)
	MapOverlay.apply_season(overlay_node, data, season)
	return overlay_node


## Builds the siege (walls, towers, gates, palladion, label) when the map has a `siege` object; null otherwise.
func add_siege(tick: int = -1) -> Node3D:
	if siege_node != null:
		siege_node.queue_free()
		siege_node = null
	if data == null or not data.has_siege():
		return null
	if tick >= 0:
		siege_tick = tick
	siege_node = MapSiege.build_node(data, siege_tick)
	add_child(siege_node)
	return siege_node


## Moves the siege to sim tick `tick` (redraws the wall only when the breach stage changes).
func set_siege_tick(tick: int) -> void:
	siege_tick = maxi(tick, 0)
	if siege_node != null and data != null:
		MapSiege.apply(siege_node, data, siege_tick)


## Storm season i (0..season_count-1, wraps; -1 shows every lane): lanes cut in season i are hidden, lanes
## announced as cut next season are marked. Affects the overlay made by add_overlay().
func set_season(i: int) -> void:
	season = i
	if overlay_node != null and data != null:
		MapOverlay.apply_season(overlay_node, data, i)


func plots_in_region(id: String) -> Array:
	return sites.plots_in_region(id) if sites != null else []


func cover_in_radius(pos: Vector2, r: float) -> Array:
	return sites.cover_in_radius(pos, r) if sites != null else []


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
