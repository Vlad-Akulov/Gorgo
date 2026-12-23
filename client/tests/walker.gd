## Walks the live hero somewhere for the e2e scripts: a route over the map's open tiles, and a side step when something
## standing on them (a mine, a house, a tree) holds him up.
extends RefCounted

var net: Node
var tree: SceneTree
var grid := AStarGrid2D.new()
var tile := 8.0


func _init(t: SceneTree, n: Node) -> void:
	tree = t
	net = n
	var map: Dictionary = JSON.parse_string(FileAccess.get_file_as_string(ProjectSettings.globalize_path("res://").path_join("../maps/proto0.json")))
	tile = float(map["tile_size_m"])
	grid.region = Rect2i(0, 0, int(map["width"]), int(map["height"]))
	grid.cell_size = Vector2(tile, tile)
	grid.offset = Vector2(tile, tile) * 0.5
	grid.diagonal_mode = AStarGrid2D.DIAGONAL_MODE_ONLY_IF_NO_OBSTACLES
	grid.update()
	for y in int(map["height"]):
		for x in int(map["width"]):
			grid.set_point_solid(Vector2i(x, y), not map["legend"][map["terrain"][y][x]]["walkable"])


func at() -> Vector2:
	var h: Array = net.local_hero()
	return Vector2(float(h[1]), float(h[2]))


func go(target: Vector2, reach: float, limit_ms: int) -> bool:
	var t0 := Time.get_ticks_msec()
	var path := grid.get_point_path(_cell(at()), _cell(target), true)
	var next := 0
	var last := at()
	var checked := t0
	var side_until := 0
	while at().distance_to(target) >= reach:
		var now := Time.get_ticks_msec()
		if now - t0 > limit_ms:
			return false
		while next < path.size() and at().distance_to(path[next]) < tile * 0.6:
			next += 1
		var d: Vector2 = (path[next] if next < path.size() else target) - at()
		if now - checked > 700:
			if at().distance_to(last) < 2.0:
				side_until = now + 500
			last = at()
			checked = now
		var yaw := atan2(d.y, d.x) + (PI / 2.0 if now < side_until else 0.0)
		net.send_input(0, 127, int(fposmod(yaw, TAU) / TAU * 65536.0) & 0xFFFF, 0, 0)
		await tree.process_frame
	net.send_input(0, 0, 0, 0, 0)
	return true


func _cell(p: Vector2) -> Vector2i:
	return Vector2i(clampi(int(p.x / tile), 0, grid.region.size.x - 1), clampi(int(p.y / tile), 0, grid.region.size.y - 1))
