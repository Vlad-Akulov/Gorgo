class_name PocketModel
extends RefCounted
## Client-side mirror of the Argo pocket rules (world/pocket/pocket.cpp, docs/pocket.md), used only
## for *previews*: where a unit can walk with its AP, what it can shoot, what an overwatch unit
## covers. The server is authoritative; this never changes game state.
##
## Grid: 64 x 64 cells of 2 m, row-major from the NW corner. blocked/cover are PackedByteArray(4096).

const GRID := 64
const CELL_M := 2.0

var blocked := PackedByteArray()
var cover := PackedByteArray()
# Rules (defaults match pocket.h Config)
var range_cells := 12
var attack_ap := 2
var overwatch_ap := 2
var hit_pct := 70
var overwatch_hit_pct := 50
var cover_hit_penalty_pct := 25

func _init() -> void:
	blocked.resize(GRID * GRID)
	cover.resize(GRID * GRID)

static func idx(c: Vector2i) -> int:
	return c.y * GRID + c.x

static func in_grid(c: Vector2i) -> bool:
	return c.x >= 0 and c.y >= 0 and c.x < GRID and c.y < GRID

func walkable(c: Vector2i) -> bool:
	return in_grid(c) and blocked[idx(c)] == 0

func covered(c: Vector2i) -> bool:
	return in_grid(c) and cover[idx(c)] != 0

## Shortest 4-neighbour path from `from` to `to`, excluding `from`; [] if none.
## Cells in `occupied` (other units) are not entered. Neighbour order N,E,S,W like the server.
func find_path(from: Vector2i, to: Vector2i, occupied: Array = []) -> Array[Vector2i]:
	var out: Array[Vector2i] = []
	if from == to or not walkable(to) or occupied.has(to):
		return out
	var parent := {}
	parent[from] = from
	var q: Array[Vector2i] = [from]
	var dirs := [Vector2i(0, -1), Vector2i(1, 0), Vector2i(0, 1), Vector2i(-1, 0)]
	var head := 0
	while head < q.size() and not parent.has(to):
		var c: Vector2i = q[head]
		head += 1
		for d in dirs:
			var n: Vector2i = c + d
			if parent.has(n) or not walkable(n) or occupied.has(n):
				continue
			parent[n] = c
			q.append(n)
	if not parent.has(to):
		return out
	var cur := to
	while cur != from:
		out.append(cur)
		cur = parent[cur]
	out.reverse()
	return out

## Cells a unit can reach this turn with `ap` points (cost 1 per cell) -> {cell: cost}.
func reachable(from: Vector2i, ap: int, occupied: Array = []) -> Dictionary:
	var cost := {from: 0}
	var q: Array[Vector2i] = [from]
	var head := 0
	var dirs := [Vector2i(0, -1), Vector2i(1, 0), Vector2i(0, 1), Vector2i(-1, 0)]
	while head < q.size():
		var c: Vector2i = q[head]
		head += 1
		if cost[c] >= ap:
			continue
		for d in dirs:
			var n: Vector2i = c + d
			if cost.has(n) or not walkable(n) or occupied.has(n):
				continue
			cost[n] = cost[c] + 1
			q.append(n)
	cost.erase(from)
	return cost

## Integer Bresenham between cells; the end cells themselves never block.
func line_of_sight(a: Vector2i, b: Vector2i) -> bool:
	var dx := absi(b.x - a.x)
	var dy := absi(b.y - a.y)
	var sx := 1 if a.x < b.x else -1
	var sy := 1 if a.y < b.y else -1
	var err := dx - dy
	var x := a.x
	var y := a.y
	while x != b.x or y != b.y:
		var e2 := 2 * err
		if e2 > -dy:
			err -= dy
			x += sx
		if e2 < dx:
			err += dx
			y += sy
		if (x != b.x or y != b.y) and not walkable(Vector2i(x, y)):
			return false
	return true

func in_range(a: Vector2i, b: Vector2i) -> bool:
	return maxi(absi(a.x - b.x), absi(a.y - b.y)) <= range_cells

## Everything in range and sight of `from` (the overwatch / attack coverage area).
func sight_cells(from: Vector2i) -> Array[Vector2i]:
	var out: Array[Vector2i] = []
	for y in range(maxi(from.y - range_cells, 0), mini(from.y + range_cells, GRID - 1) + 1):
		for x in range(maxi(from.x - range_cells, 0), mini(from.x + range_cells, GRID - 1) + 1):
			var c := Vector2i(x, y)
			if c != from and walkable(c) and line_of_sight(from, c):
				out.append(c)
	return out

## Shot preview: {ok, reason, hit_pct, cover (bool), ap}. `overwatch` uses the reaction hit chance.
func attack_preview(from: Vector2i, target: Vector2i, ap_left: int, overwatch := false) -> Dictionary:
	var res := {"ok": false, "reason": "", "hit_pct": 0, "cover": covered(target), "ap": overwatch_ap if overwatch else attack_ap}
	if ap_left < res["ap"]:
		res["reason"] = "not enough AP"
	elif not in_range(from, target):
		res["reason"] = "out of range"
	elif not line_of_sight(from, target):
		res["reason"] = "no line of sight"
	else:
		res["ok"] = true
		var pct := overwatch_hit_pct if overwatch else hit_pct
		if res["cover"]:
			pct = maxi(pct - cover_hit_penalty_pct, 0)
		res["hit_pct"] = pct
	return res

## Per-cell label for the ground under a world position (metres from the pocket centre).
func cell_from_offset_m(off: Vector2) -> Vector2i:
	return Vector2i(floori(off.x / CELL_M) + GRID / 2, floori(off.y / CELL_M) + GRID / 2)

func offset_m_from_cell(c: Vector2i) -> Vector2:
	return Vector2((c.x - GRID / 2 + 0.5) * CELL_M, (c.y - GRID / 2 + 0.5) * CELL_M)
