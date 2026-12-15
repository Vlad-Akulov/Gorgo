class_name GorgoMapData
extends RefCounted
## One shared world map, normalised from either on-disk format.
## Units: metres. x east, y south in the files; in Godot x -> X, y -> Z, height -> Y.

var name: String = ""
var kind: String = ""  # "proto0" or "crete"
var map_seed: int = 0
var width: int = 0
var height: int = 0
var tile_m: float = 4.0
var terrain: PackedByteArray = PackedByteArray()  # one type id per tile
var heights: PackedFloat32Array = PackedFloat32Array()  # metres, one per tile
var region: PackedByteArray = PackedByteArray()  # one region index per tile
var terrain_names: PackedStringArray = PackedStringArray()  # index = type id
var terrain_walkable: Array = []  # bool per type id
var features: Array = []  # {type, pos: Vector2 (metres), region: String, ref: String}
var spawns: Dictionary = {}  # faction -> Vector2 metres
var raw: Dictionary = {}  # the parsed JSON, for anything not normalised here
var verified_layers: Dictionary = {}  # layer name -> sha256 that was checked


func world_size() -> Vector2:
	return Vector2(width, height) * tile_m


func tile_index(tx: int, ty: int) -> int:
	return ty * width + tx


func in_bounds(tx: int, ty: int) -> bool:
	return tx >= 0 and ty >= 0 and tx < width and ty < height


func terrain_name_at(tx: int, ty: int) -> String:
	return terrain_names[terrain[tile_index(tx, ty)]]


func is_walkable(tx: int, ty: int) -> bool:
	return in_bounds(tx, ty) and terrain_walkable[terrain[tile_index(tx, ty)]]


## Ground height in metres at a world position (x, z in metres), bilinear
## between tile centres. Clamped at the edges.
func height_at(x: float, z: float) -> float:
	var fx := clampf(x / tile_m - 0.5, 0.0, width - 1.001)
	var fy := clampf(z / tile_m - 0.5, 0.0, height - 1.001)
	var x0 := int(fx)
	var y0 := int(fy)
	var tx := fx - x0
	var ty := fy - y0
	var h00 := heights[tile_index(x0, y0)]
	var h10 := heights[tile_index(x0 + 1, y0)]
	var h01 := heights[tile_index(x0, y0 + 1)]
	var h11 := heights[tile_index(x0 + 1, y0 + 1)]
	return lerpf(lerpf(h00, h10, tx), lerpf(h01, h11, tx), ty)
