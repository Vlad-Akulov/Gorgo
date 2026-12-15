class_name LabyrinthGen
extends RefCounted
## Exact GDScript port of world/labyrinth/labyrinth.cpp: a pure function of
## (match_seed, season, size), integer only. Unsigned 64-bit values are held in
## GDScript's signed 64-bit ints (wrapping * and +); logical shifts are emulated
## by masking. A match_seed above 2^63 is passed as its two's-complement value.

const DEFAULT_SIZE := 41
const CELL_METERS := 4
const MIN_I64 := -9223372036854775808

var size := 0
var cells := PackedByteArray()  ## size*size, row-major (y*size+x); 1 = floor, 0 = wall
var gate_n := Vector2i.ZERO
var gate_s := Vector2i.ZERO
var centre := Vector2i.ZERO
var chamber_x0 := 0
var chamber_y0 := 0
var chamber_x1 := 0
var chamber_y1 := 0
var shafts: Array[Vector2i] = [Vector2i.ZERO, Vector2i.ZERO, Vector2i.ZERO, Vector2i.ZERO]
var loops_added := 0


func in_bounds(x: int, y: int) -> bool:
	return x >= 0 and y >= 0 and x < size and y < size


func is_floor(x: int, y: int) -> bool:
	return in_bounds(x, y) and cells[y * size + x] != 0


func _get_cell(x: int, y: int) -> int:
	return cells[y * size + x]


func _put(x: int, y: int) -> void:
	cells[y * size + x] = 1


# ---------------------------------------------------------------- unsigned helpers

static func _shr(v: int, n: int) -> int:
	return (v >> n) & ((1 << (64 - n)) - 1)


static func _umod(a: int, n: int) -> int:
	if a >= 0:
		return a % n
	var two63 := ((1 << 62) % n * 2) % n
	return ((a & 0x7FFFFFFFFFFFFFFF) % n + two63) % n


## a <= b as unsigned 64-bit.
static func _ule(a: int, b: int) -> bool:
	return (a ^ MIN_I64) <= (b ^ MIN_I64)


## splitmix64; state is a one-element array so it can be advanced in place.
static func splitmix64(st: Array) -> int:
	st[0] += -7046029254386353131  # 0x9E3779B97F4A7C15
	var z: int = st[0]
	z = (z ^ _shr(z, 30)) * -4658895280553007687  # 0xBF58476D1CE4E5B9
	z = (z ^ _shr(z, 27)) * -7723592293110705685  # 0x94D049BB133111EB
	return z ^ _shr(z, 31)


static func _below(st: Array, n: int) -> int:
	var limit := -1 - _umod(-1, n) - 1
	while true:
		var r := splitmix64(st)
		if _ule(r, limit):
			return _umod(r, n)
	return 0


# ---------------------------------------------------------------- generate

static func generate(match_seed: int, season: int, sz: int = DEFAULT_SIZE) -> LabyrinthGen:
	var l := LabyrinthGen.new()
	if sz < 21 or sz % 2 == 0:
		return l
	l.size = sz
	var n := sz
	l.cells.resize(n * n)
	l.cells.fill(0)
	var st := [match_seed ^ -6510615554470068497]  # 0xA5A5A5A5DEADBEEF
	splitmix64(st)
	st[0] ^= (season & 0xFFFFFFFF) * -2960836687051489901 + 0x1234567  # 0xD6E8FEB86659FD93
	splitmix64(st)

	var nodes := (n - 1) / 2
	var stack: Array[Vector2i] = []
	var sx := 1 + 2 * _below(st, nodes)
	var sy := 1 + 2 * _below(st, nodes)
	l._put(sx, sy)
	stack.push_back(Vector2i(sx, sy))
	var dx := [0, 1, 0, -1]
	var dy := [-1, 0, 1, 0]
	while not stack.is_empty():
		var c: Vector2i = stack.back()
		var opts: Array[int] = []
		for d in 4:
			var nx: int = c.x + 2 * dx[d]
			var ny: int = c.y + 2 * dy[d]
			if nx >= 1 and ny >= 1 and nx < n - 1 and ny < n - 1 and l._get_cell(nx, ny) == 0:
				opts.append(d)
		if opts.is_empty():
			stack.pop_back()
			continue
		var d: int = opts[_below(st, opts.size())]
		l._put(c.x + dx[d], c.y + dy[d])
		l._put(c.x + 2 * dx[d], c.y + 2 * dy[d])
		stack.push_back(Vector2i(c.x + 2 * dx[d], c.y + 2 * dy[d]))

	var mid := n / 2
	l.centre = Vector2i(mid, mid)
	l.chamber_x0 = mid - 2
	l.chamber_y0 = mid - 2
	l.chamber_x1 = mid + 2
	l.chamber_y1 = mid + 2
	for y in range(l.chamber_y0, l.chamber_y1 + 1):
		for x in range(l.chamber_x0, l.chamber_x1 + 1):
			l._put(x, y)

	var goff := mid * 3 / 5
	l.gate_n = Vector2i(mid, mid - goff)
	l.gate_s = Vector2i(mid, mid + goff)
	for g in [l.gate_n, l.gate_s]:
		var step := 1 if g.y < mid else -1
		var y: int = g.y
		l._put(g.x, y)
		while not (l._get_cell(g.x - 1, y) != 0 or l._get_cell(g.x + 1, y) != 0 or l._get_cell(g.x, y + step) != 0):
			y += step
			l._put(g.x, y)
		if not (l._get_cell(g.x - 1, y) != 0 or l._get_cell(g.x + 1, y) != 0):
			l._put(g.x, y + step)

	var cand: Array[Vector2i] = []
	for y in range(1, n - 1):
		for x in range(1, n - 1):
			if l._get_cell(x, y) != 0:
				continue
			var h := l._get_cell(x - 1, y) != 0 and l._get_cell(x + 1, y) != 0
			var v := l._get_cell(x, y - 1) != 0 and l._get_cell(x, y + 1) != 0
			if h != v:
				cand.push_back(Vector2i(x, y))
	var i := cand.size()
	while i > 1:
		var j := _below(st, i)
		var t := cand[i - 1]
		cand[i - 1] = cand[j]
		cand[j] = t
		i -= 1
	var want := n / 2 + _below(st, 8)
	for c in cand:
		if l.loops_added >= want:
			break
		l._put(c.x, c.y)
		l.loops_added += 1

	var win := 4
	var hi := nodes - win
	var corner_x := [0, hi, hi, 0]
	var corner_y := [0, 0, hi, hi]
	for k in 4:
		var ox: int = corner_x[k] + _below(st, win)
		var oy: int = corner_y[k] + _below(st, win)
		l.shafts[k] = Vector2i(1 + 2 * ox, 1 + 2 * oy)
	return l


# ---------------------------------------------------------------- queries

## FNV-1a 64 as a 16-digit lowercase hex string.
func hash_hex() -> String:
	var h := -3750763034362895579  # 0xCBF29CE484222325
	var prime := 0x100000001B3
	var tail: Array[int] = []
	for c in [gate_n, gate_s, centre]:
		tail.append(c.x)
		tail.append(c.y)
	for c in shafts:
		tail.append(c.x)
		tail.append(c.y)
	# size is mixed first, then the grid bytes, then the cell values
	for i in 4:
		h ^= (size >> (8 * i)) & 0xFF
		h *= prime
	for b in cells:
		h ^= b
		h *= prime
	for v in tail:
		for i in 4:
			h ^= (v >> (8 * i)) & 0xFF
			h *= prime
	var s := ""
	for k in range(15, -1, -1):
		s += "0123456789abcdef"[(h >> (4 * k)) & 0xF]
	return s


func reachable_count(from: Vector2i) -> int:
	if not is_floor(from.x, from.y):
		return 0
	var seen := PackedByteArray()
	seen.resize(cells.size())
	seen.fill(0)
	var q: Array[Vector2i] = [from]
	seen[from.y * size + from.x] = 1
	var i := 0
	while i < q.size():
		var c := q[i]
		i += 1
		for d in [Vector2i(0, -1), Vector2i(1, 0), Vector2i(0, 1), Vector2i(-1, 0)]:
			var p: Vector2i = c + d
			if not is_floor(p.x, p.y) or seen[p.y * size + p.x] != 0:
				continue
			seen[p.y * size + p.x] = 1
			q.push_back(p)
	return q.size()


func floor_count() -> int:
	var c := 0
	for b in cells:
		if b != 0:
			c += 1
	return c
