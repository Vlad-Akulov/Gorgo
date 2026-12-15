class_name LairGround
extends RefCounted
## Which tiles a lair monster may walk on; mirrors world/wander GroundMask.
## Sea monsters: tiles of a `sailable` terrain type. Land monsters: walkable and not sailable.

var width := 0
var height := 0
var tile_cm := 0
var ok := PackedByteArray()  ## 1 = allowed, row-major from the NW corner


## Same rule as load_ground_mask in world/wander/behavior.cpp (layered maps only).
static func from_map(m: MapData, sea: bool) -> LairGround:
	var g := LairGround.new()
	g.width = m.width
	g.height = m.height
	g.tile_cm = roundi(m.tile_m * 100.0)
	var allowed := PackedByteArray()
	allowed.resize(256)
	for tt in m.terrain_types:
		var id: int = tt["id"]
		if id < 0 or id > 255:
			continue
		var sail: bool = tt["sailable"]
		allowed[id] = 1 if (sail if sea else (tt["walkable"] and not sail)) else 0
	g.ok.resize(m.terrain.size())
	for i in m.terrain.size():
		g.ok[i] = allowed[m.terrain[i]]
	return g


@warning_ignore("integer_division")
func at(p: Vector2i) -> bool:
	if p.x < 0 or p.y < 0 or tile_cm <= 0:
		return false
	var tx := p.x / tile_cm
	var ty := p.y / tile_cm
	if tx >= width or ty >= height:
		return false
	return ok[ty * width + tx] != 0
