class_name FairLabyrinthGen
extends RefCounted
## Exact GDScript port of world/labyrinth/fair_labyrinth.cpp (and tools/labyrinth/gen.py):
## the fair seasonal Labyrinth, a pure function of (match_seed, season).
## Passage bits per cell: N=1, E=2, S=4, W=8, set = open; row-major, y south.
## Unsigned 64-bit maths is done in GDScript's signed 64-bit ints (wrapping + and *);
## logical shifts are emulated by masking. A match_seed above 2^63 is passed as its
## two's-complement value (e.g. 2^64-1 is -1).

const SIZE := 41
const CENTRE := 20
const CHAMBER_R := 2
const FAIR_TOL := 4
const MAX_DEPTH := 60
const SHAFT_CAP := 60
const GATE_CAP := 36
const BRAID_NUM := 1
const BRAID_DEN := 5
const REPAIR_LIMIT := 600
const ATTEMPTS := 8
const DX := [0, 1, 0, -1]
const DY := [-1, 0, 1, 0]
const BIT := [1, 2, 4, 8]
const GOLDEN := -7046029254386353131  # 0x9E3779B97F4A7C15

var walls := PackedByteArray()  ## SIZE*SIZE passage bits
var shaft_open: Array[bool] = [false, false, false, false]  ## nw, ne, se, sw
var shaft_spread := 0
var gate_spread := 0


# ---------------------------------------------------------------- unsigned helpers

static func _shr(v: int, n: int) -> int:
	return (v >> n) & ((1 << (64 - n)) - 1)


## splitmix64 step on a one-element state array; returns the output.
static func splitmix64(st: Array) -> int:
	st[0] += GOLDEN
	var z: int = st[0]
	z = (z ^ _shr(z, 30)) * -4658895280553007687  # 0xBF58476D1CE4E5B9
	z = (z ^ _shr(z, 27)) * -7723592293110705685  # 0x94D049BB133111EB
	return z ^ _shr(z, 31)


static func _next(seed_value: int) -> int:
	return splitmix64([seed_value])


## below(n) = (next >> 11) % n, never negative (value < 2^53).
static func _below(st: Array, n: int) -> int:
	return _shr(splitmix64(st), 11) % n


static func in_chamber(x: int, y: int) -> bool:
	return absi(x - CENTRE) <= CHAMBER_R and absi(y - CENTRE) <= CHAMBER_R


static func in_grid(x: int, y: int) -> bool:
	return x >= 0 and y >= 0 and x < SIZE and y < SIZE


# ---------------------------------------------------------------- maze helpers

static func _has(w: PackedByteArray, x: int, y: int, d: int) -> bool:
	return (w[y * SIZE + x] & BIT[d]) != 0


static func _open(w: PackedByteArray, x: int, y: int, d: int) -> void:
	w[y * SIZE + x] |= BIT[d]
	w[(y + DY[d]) * SIZE + x + DX[d]] |= BIT[(d + 2) % 4]


static func _degree(w: PackedByteArray, x: int, y: int) -> int:
	var v: int = w[y * SIZE + x]
	var c := 0
	while v:
		v &= v - 1
		c += 1
	return c


static func _chamber_cells() -> Array:
	var v := []
	for y in SIZE:
		for x in SIZE:
			if in_chamber(x, y):
				v.append(Vector2i(x, y))
	return v


static func _bfs(w: PackedByteArray, src: Array) -> PackedInt32Array:
	var dist := PackedInt32Array()
	dist.resize(SIZE * SIZE)
	dist.fill(-1)
	var q := PackedInt32Array()
	for s in src:
		var i: int = s.y * SIZE + s.x
		dist[i] = 0
		q.append(i)
	var head := 0
	while head < q.size():
		var i := q[head]
		head += 1
		var x := i % SIZE
		var y := i / SIZE
		var b: int = w[i]
		for d in 4:
			if not (b & BIT[d]):
				continue
			var ni: int = (y + DY[d]) * SIZE + x + DX[d]
			if dist[ni] < 0:
				dist[ni] = dist[i] + 1
				q.append(ni)
	return dist


static func _depths_of(w: PackedByteArray) -> PackedInt32Array:
	return _bfs(w, _chamber_cells())


static func _makes_block(w: PackedByteArray, x: int, y: int, d: int) -> bool:
	var qx: int = x + DX[d]
	var qy: int = y + DY[d]
	for side in [1, 3]:
		var sd: int = (d + side) % 4
		var ax: int = x + DX[sd]
		var ay: int = y + DY[sd]
		var bx: int = qx + DX[sd]
		var by: int = qy + DY[sd]
		if not in_grid(ax, ay) or not in_grid(bx, by):
			continue
		if _has(w, x, y, sd) and _has(w, qx, qy, sd) and _has(w, ax, ay, d):
			return true
	return false


## [ [cells, cap] shafts, [cells, cap] gates ]
static func _groups() -> Array:
	var last := SIZE - 1
	return [
		[[Vector2i(0, 0), Vector2i(last, 0), Vector2i(last, last), Vector2i(0, last)], SHAFT_CAP],
		[[Vector2i(CENTRE, 0), Vector2i(CENTRE, last)], GATE_CAP],
	]


static func _group_spread(dist: PackedInt32Array, cells: Array) -> int:
	var lo := 1 << 30
	var hi := -1
	for c in cells:
		var v := dist[c.y * SIZE + c.x]
		lo = mini(lo, v)
		hi = maxi(hi, v)
	return hi - lo


static func _spread(w: PackedByteArray) -> int:
	var dist := _depths_of(w)
	var worst := 0
	for g in _groups():
		worst = maxi(worst, _group_spread(dist, g[0]))
	return worst


static func _repair(w: PackedByteArray) -> void:
	for _iter in REPAIR_LIMIT:
		var dist := _depths_of(w)
		var moved := false
		for g in _groups():
			var cells: Array = g[0]
			var cap: int = g[1]
			var ds := []
			for c in cells:
				ds.append(dist[c.y * SIZE + c.x])
			var lo: int = ds.min()
			var limit := mini(cap, lo + FAIR_TOL) if lo <= cap else cap
			var far := 0
			for i in range(1, ds.size()):
				if ds[i] > ds[far]:
					far = i
			if ds[far] <= limit:
				continue
			var dt := _bfs(w, [cells[far]])
			var floor_d := mini(lo, limit)
			var have := false
			var bk0 := 0
			var bk1 := 0
			var bx := 0
			var by := 0
			var bd := 0
			for y in SIZE:
				for x in SIZE:
					for d in 2:  # N and E cover every edge once
						var nx: int = x + DX[d]
						var ny: int = y + DY[d]
						if not in_grid(nx, ny) or _has(w, x, y, d):
							continue
						for e in 2:
							var ax := x if e == 0 else nx
							var ay := y if e == 0 else ny
							var cx := nx if e == 0 else x
							var cy := ny if e == 0 else y
							var nd := dt[ay * SIZE + ax] + 1 + dist[cy * SIZE + cx]
							if nd >= ds[far]:
								continue
							var k0 := 0 if nd >= floor_d else 1
							var k1 := absi(nd - limit)
							# key (k0, k1, y, x, d); iteration is ascending in (y, x, d)
							if have and not (k0 < bk0 or (k0 == bk0 and k1 < bk1)):
								continue
							if not _makes_block(w, x, y, d):
								have = true
								bk0 = k0
								bk1 = k1
								bx = x
								by = y
								bd = d
			if not have:
				continue
			_open(w, bx, by, bd)
			moved = true
			break
		if not moved:
			break


static func _build(seed_value: int) -> PackedByteArray:
	var rng := [seed_value]
	var w := PackedByteArray()
	w.resize(SIZE * SIZE)
	w.fill(0)
	for y in range(CENTRE - CHAMBER_R, CENTRE + CHAMBER_R + 1):
		for x in range(CENTRE - CHAMBER_R, CENTRE + CHAMBER_R + 1):
			if x < CENTRE + CHAMBER_R:
				_open(w, x, y, 1)
			if y < CENTRE + CHAMBER_R:
				_open(w, x, y, 2)
	var seen := PackedByteArray()
	seen.resize(SIZE * SIZE)
	for y in SIZE:
		for x in SIZE:
			seen[y * SIZE + x] = 1 if in_chamber(x, y) else 0
	var fx := PackedInt32Array()  # frontier edges
	var fy := PackedInt32Array()
	var fd := PackedInt32Array()
	for y in SIZE:
		for x in SIZE:
			if in_chamber(x, y):
				_visit(seen, fx, fy, fd, x, y)
	while fx.size() > 0:
		var i := _below(rng, fx.size())
		var last := fx.size() - 1
		var tx := fx[i]
		var ty := fy[i]
		var td := fd[i]
		fx[i] = fx[last]
		fy[i] = fy[last]
		fd[i] = fd[last]
		fx.resize(last)
		fy.resize(last)
		fd.resize(last)
		var nx: int = tx + DX[td]
		var ny: int = ty + DY[td]
		if seen[ny * SIZE + nx]:
			continue
		seen[ny * SIZE + nx] = 1
		_open(w, tx, ty, td)
		_visit(seen, fx, fy, fd, nx, ny)
	# braiding: some dead ends get an extra opening
	for y in SIZE:
		for x in SIZE:
			if in_chamber(x, y) or _degree(w, x, y) != 1 or _below(rng, BRAID_DEN) >= BRAID_NUM:
				continue
			var cand := []
			for d in 4:
				var nx: int = x + DX[d]
				var ny: int = y + DY[d]
				if in_grid(nx, ny) and not _has(w, x, y, d) and not in_chamber(nx, ny) and not _makes_block(w, x, y, d):
					cand.append(d)
			if not cand.is_empty():
				_open(w, x, y, cand[_below(rng, cand.size())])
	# shorten anything deeper than MAX_DEPTH
	for _iter in 4000:
		var dist := _depths_of(w)
		var wx := -1
		var wy := -1
		for y in SIZE:
			for x in SIZE:
				if dist[y * SIZE + x] > MAX_DEPTH and (wx < 0 or dist[y * SIZE + x] > dist[wy * SIZE + wx]):
					wx = x
					wy = y
		if wx < 0:
			break
		var best_d := -1
		var best_dist := 0
		for d in 4:
			var nx: int = wx + DX[d]
			var ny: int = wy + DY[d]
			if not in_grid(nx, ny) or _has(w, wx, wy, d) or in_chamber(nx, ny) or _makes_block(w, wx, wy, d):
				continue
			if best_d < 0 or dist[ny * SIZE + nx] < best_dist:
				best_d = d
				best_dist = dist[ny * SIZE + nx]
		if best_d < 0:
			break
		_open(w, wx, wy, best_d)
	_repair(w)
	return w


static func _visit(seen: PackedByteArray, fx: PackedInt32Array, fy: PackedInt32Array, fd: PackedInt32Array, x: int, y: int) -> void:
	for d in 4:
		var nx: int = x + DX[d]
		var ny: int = y + DY[d]
		if in_grid(nx, ny) and not seen[ny * SIZE + nx]:
			fx.append(x)
			fy.append(y)
			fd.append(d)


# ---------------------------------------------------------------- public API

static func generate(match_seed: int, season: int) -> FairLabyrinthGen:
	var seed_value := _next(_next(match_seed ^ -6510615554967998959) ^ _next((season & 0xFFFFFFFF) + 0x1000193))  # 0xA5A5A5A5C0FFEE11
	var best := PackedByteArray()
	var best_spread := 0
	for attempt in ATTEMPTS:
		var cand := _build(seed_value + attempt * GOLDEN)
		var cs := _spread(cand)
		if best.is_empty() or cs < best_spread:
			best = cand
			best_spread = cs
		if best_spread <= FAIR_TOL:
			break
	var phase := _next(match_seed) & 1
	var pair := ((season & 1) + phase) & 1  # 0: nw+se, 1: ne+sw
	var out := FairLabyrinthGen.new()
	out.walls = best
	out.shaft_open = [pair == 0, pair == 1, pair == 0, pair == 1]
	var dist := _depths_of(best)
	var g := _groups()
	out.shaft_spread = _group_spread(dist, g[0][0])
	out.gate_spread = _group_spread(dist, g[1][0])
	return out


## Walking steps from the chamber to every cell (-1 if unreachable).
func depths() -> PackedInt32Array:
	return _bfs(walls, _chamber_cells())


## True if a passage leads from cell (x, y) in direction d (0 N, 1 E, 2 S, 3 W).
func passage(x: int, y: int, d: int) -> bool:
	return in_grid(x, y) and (walls[y * SIZE + x] & BIT[d]) != 0


## FNV-1a 64 over the passage bytes, then the four shaft flags, as 16 hex digits.
func hash() -> String:
	var h := -3750763034362895579  # 0xcbf29ce484222325
	for b in walls:
		h = (h ^ b) * 0x100000001b3
	for o in shaft_open:
		h = (h ^ (1 if o else 0)) * 0x100000001b3
	var s := ""
	for i in 16:
		s = "0123456789abcdef"[(h >> (4 * i)) & 15] + s
	return s


## Shaft cells in order nw, ne, se, sw.
static func shaft_cells() -> Array[Vector2i]:
	var last := SIZE - 1
	return [Vector2i(0, 0), Vector2i(last, 0), Vector2i(last, last), Vector2i(0, last)]


static func gate_cells() -> Array[Vector2i]:
	return [Vector2i(CENTRE, 0), Vector2i(CENTRE, SIZE - 1)]
