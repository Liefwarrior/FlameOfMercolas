class_name SimMap
extends RefCounted
## A cell written out the way the sim reads a map (native/content lanes.hpp, sim/tile_query.hpp):
## whole squares 0.9 m on a side, whole levels 0.9 m high, one form to each.
##
## The sim can't say "there's a fence between these two squares" -- a wall is a whole square to
## it. It lets a body step down one level anywhere and up one only where either square is a ramp.
## So the bake's whole job is to pick forms that never let the sim walk somebody where the cell's
## own collision says no:
##   - a FLOOR is a square a body fits in that can be walked to from one of the cell's places
##   - the lower end of a real step up between levels is a RAMP
##   - a floor nothing above really leads down to gets a WALL in the square over it, so nobody
##     steps off a ledge onto it (a wall overhead doesn't stop the sim standing somebody there)
##   - where two floors side by side have something thin between them, one of them is given up
## Then every move the sim would allow is put to the collision, and the report says what was lost.

const VOID := 0
const OPEN := 1
const FLOOR := 2
const WALL := 3
const RAMP := 4
const LEVEL := 0.9
const NONE := -9999
const MOST := 60000    # floors; a cell that floods past this has no edge to it

var origin := Vector3i.ZERO     # the square (east, south) and the level that forms[0] is
var size := Vector3i.ZERO       # squares east, squares south, levels up
var forms := PackedByteArray()  # x + y * size.x + z * size.x * size.y
var stand: Dictionary = {}      # Vector3i(square east, square south, level) -> its floor in the grid
var ramp: Dictionary = {}       # the floors that are ramps
var lid: Dictionary = {}        # squares that are WALL so nobody drops onto the floor under them
var given_up: Array[Vector3i] = []
var lost: Dictionary = {}       # a given-up square -> where its floor was, for drawing
var cut_off: PackedStringArray = []   # places the sim can't get to from the first one
var apart: PackedStringArray = []     # places nobody can: behind a counter, in a cage
var report := ""

var _grid: WalkGrid
var _kept: Dictionary = {}      # floors with a place or a person on them: the last to be given up
var _edge := Rect2()            # where the cell ends, if it says; nothing outside it is a floor


## `seeds` is [[name, where], ...]: the cell's places and people. The first is where the map is
## reckoned from when it asks what's still joined up.
static func bake(grid: WalkGrid, seeds: Array, edge := Rect2()) -> SimMap:
	var m := SimMap.new()
	m._grid = grid
	m._edge = edge
	m._bake(seeds)
	return m


## The sim's square for a floor of the grid's.
func cell(n: Vector3i) -> Vector3i:
	return Vector3i(n.x, n.y, roundi(_grid.at(n).y / LEVEL))


## Where a body in that square really stands.
func where(c: Vector3i) -> Vector3:
	return _grid.at(stand[c])


## tile_query.cpp's stepBand: the level a body in `c` ends up on stepping into the next column.
func step(c: Vector3i, nx: int, ny: int) -> int:
	if stand.has(Vector3i(nx, ny, c.z)):
		return c.z
	if not lid.has(Vector3i(nx, ny, c.z)) and stand.has(Vector3i(nx, ny, c.z - 1)):
		return c.z - 1
	if stand.has(Vector3i(nx, ny, c.z + 1)) and (ramp.has(c) or ramp.has(Vector3i(nx, ny, c.z + 1))):
		return c.z + 1
	return NONE


## Every move the sim allows out of a square, in its own order, corner rule and all.
func moves(c: Vector3i) -> Array[Vector3i]:
	var out: Array[Vector3i] = []
	var side := [NONE, NONE, NONE, NONE]
	for i in 8:
		var nx: int = c.x + WalkGrid.NEAR[i].x
		var ny: int = c.y + WalkGrid.NEAR[i].y
		var t := step(c, nx, ny)
		if i < 4:
			side[i] = t
		elif side[WalkGrid.CORNER[i - 4][0]] == NONE or side[WalkGrid.CORNER[i - 4][1]] == NONE:
			continue
		if t != NONE:
			out.append(Vector3i(nx, ny, t))
	return out


func _real(a: Vector3i, b: Vector3i) -> bool:
	return _grid.passable(stand[a], stand[b])


func _bake(seeds: Array) -> void:
	var t0 := Time.get_ticks_msec()
	var asked0 := _grid.asked
	# every floor that can be walked to from somewhere the cell names
	var queue: Array[Vector3i] = []
	var homes: Array = []     # [name, square] for the seeds that landed on a floor
	for s: Array in seeds:
		var n := _grid.nearest(s[1])
		if n.z < 0:
			continue
		var c := cell(n)
		_kept[c] = true
		homes.append([s[0], c])
		if not stand.has(c):
			stand[c] = n
			queue.append(n)
	while not queue.is_empty() and stand.size() < MOST:
		var a: Vector3i = queue.pop_back()
		var ya := _grid.at(a).y
		for i in 4:
			var ix: int = a.x + WalkGrid.NEAR[i].x
			var iz: int = a.y + WalkGrid.NEAR[i].y
			if _edge.size.x > 0.0 and not _edge.has_point(Vector2((ix + 0.5) * WalkGrid.TILE, (iz + 0.5) * WalkGrid.TILE)):
				continue
			var fl := _grid.floors(ix, iz)
			for k in fl.size():
				if absf(fl[k] - ya) > WalkGrid.CLIMB:
					continue
				var b := Vector3i(ix, iz, k)
				var cb := cell(b)
				if not stand.has(cb) and _grid.passable(a, b):
					stand[cb] = b
					queue.append(b)
	var flooded := stand.size()
	var walked := stand.duplicate()

	# a real step up between two levels: its lower end is a ramp
	for a: Vector3i in stand:
		for i in 4:
			var b := Vector3i(a.x + WalkGrid.NEAR[i].x, a.y + WalkGrid.NEAR[i].y, a.z + 1)
			if stand.has(b) and _real(a, b):
				ramp[a] = true
				break

	# a floor with floors a level over it on some side and no real way down from any of them
	for f: Vector3i in stand:
		var over := false
		var down := false
		for i in 8:
			var u := Vector3i(f.x + WalkGrid.NEAR[i].x, f.y + WalkGrid.NEAR[i].y, f.z + 1)
			if stand.has(u):
				over = true
				if _real(u, f):
					down = true
					break
		if over and not down:
			lid[Vector3i(f.x, f.y, f.z + 1)] = true

	# every move the sim would still allow that the collision doesn't: give a floor up for each,
	# the one that settles the most of them first, and a named place's floor last of all. Then
	# ask again, because a floor given up can uncover a drop to the one under it.
	var bad := _refused()
	var first_bad := bad.size()
	var rounds := 0
	while not bad.is_empty() and rounds < 40:
		rounds += 1
		bad = _give_up(bad)
	var still := bad.size()

	# what can really be walked to from the first place, and what the sim can still get to
	var real: Dictionary = {}
	if not homes.is_empty():
		var go: Array[Vector3i] = [homes[0][1]]
		real[homes[0][1]] = true
		while not go.is_empty():
			var a: Vector3i = go.pop_back()
			for i in 4:
				for dz: int in [-1, 0, 1]:
					var b := Vector3i(a.x + WalkGrid.NEAR[i].x, a.y + WalkGrid.NEAR[i].y, a.z + dz)
					if walked.has(b) and not real.has(b) and _grid.passable(walked[a], walked[b]):
						real[b] = true
						go.append(b)
	var seen: Dictionary = {}
	if not homes.is_empty() and stand.has(homes[0][1]):
		var go: Array[Vector3i] = [homes[0][1]]
		seen[homes[0][1]] = true
		while not go.is_empty():
			for nb in moves(go.pop_back()):
				if not seen.has(nb):
					seen[nb] = true
					go.append(nb)
	var lost_reach := 0
	for c: Vector3i in stand:
		if real.has(c) and not seen.has(c):
			lost_reach += 1
	for h: Array in homes:
		if not real.has(h[1]):
			apart.append(h[0])
		elif not seen.has(h[1]):
			cut_off.append(h[0])

	# and the real moves it can't make: a step the collision allows and the sim's rules don't
	var missed := 0
	for a: Vector3i in stand:
		var ya := _grid.at(stand[a]).y
		for i in 4:
			var ix: int = a.x + WalkGrid.NEAR[i].x
			var iz: int = a.y + WalkGrid.NEAR[i].y
			for dz: int in [-1, 0, 1]:
				var b := Vector3i(ix, iz, a.z + dz)
				if stand.has(b) and absf(_grid.at(stand[b]).y - ya) <= WalkGrid.CLIMB \
						and _real(a, b) and step(a, ix, iz) != b.z:
					missed += 1

	_pack()
	report = "sim map: %d floors on %d levels, %d x %d squares; %d ramps, %d lidded, %d given up (of %d walked to); %d moves refused by the collision before, %d after; %d real steps the sim can't make, %d floors it can't get to; %s%s; %d questions, %d ms" % [
		stand.size(), size.z, size.x, size.y, ramp.size(), lid.size(), given_up.size(), flooded,
		first_bad, still, missed, lost_reach,
		"every place joined" if cut_off.is_empty() else "CUT OFF: " + ", ".join(cut_off),
		"" if apart.is_empty() else "; apart in the cell itself: " + ", ".join(apart),
		_grid.asked - asked0, Time.get_ticks_msec() - t0]


## One round of giving floors up: the one that settles the most refused moves first, a named
## place's floor last of all. Hands back whatever the sim would allow wrongly after it.
func _give_up(bad: Array) -> Array:
	while not bad.is_empty():
		var tally: Dictionary = {}
		for mv: Array in bad:
			for c: Vector3i in mv:
				tally[c] = tally.get(c, 0) + 1
		var pick := Vector3i.ZERO
		var most := -2000000000
		for c: Vector3i in tally:
			var n: int = tally[c] - (1 << 20 if _kept.has(c) else 0)
			if n > most or (n == most and _before(c, pick)):
				most = n
				pick = c
		lost[pick] = _grid.at(stand[pick])
		stand.erase(pick)
		ramp.erase(pick)
		lid.erase(Vector3i(pick.x, pick.y, pick.z + 1))
		given_up.append(pick)
		var rest: Array = []
		for mv: Array in bad:
			if not mv.has(pick):
				rest.append(mv)
		bad = rest
	return _refused()


## The moves the sim allows and the collision doesn't. Each is the list of floors any one of
## which, given up, would stop it: both ends, and for a diagonal the two squares it passes.
func _refused() -> Array:
	var out: Array = []
	for a: Vector3i in stand:
		var side := [NONE, NONE, NONE, NONE]
		for i in 8:
			var nx: int = a.x + WalkGrid.NEAR[i].x
			var ny: int = a.y + WalkGrid.NEAR[i].y
			var t := step(a, nx, ny)
			if i < 4:
				side[i] = t
			if t == NONE:
				continue
			var b := Vector3i(nx, ny, t)
			if i < 4:
				if not _real(a, b):
					out.append([a, b])
				continue
			var s0: int = WalkGrid.CORNER[i - 4][0]
			var s1: int = WalkGrid.CORNER[i - 4][1]
			if side[s0] == NONE or side[s1] == NONE:
				continue
			if not _real(a, b):
				out.append([a, b,
					Vector3i(a.x + WalkGrid.NEAR[s0].x, a.y + WalkGrid.NEAR[s0].y, side[s0]),
					Vector3i(a.x + WalkGrid.NEAR[s1].x, a.y + WalkGrid.NEAR[s1].y, side[s1])])
	return out


func _before(a: Vector3i, b: Vector3i) -> bool:
	if a.z != b.z:
		return a.z < b.z
	if a.y != b.y:
		return a.y < b.y
	return a.x < b.x


func _pack() -> void:
	if stand.is_empty():
		return
	var lo := Vector3i(1000000, 1000000, 1000000)
	var hi := Vector3i(-1000000, -1000000, -1000000)
	for c: Vector3i in stand:
		lo = Vector3i(mini(lo.x, c.x), mini(lo.y, c.y), mini(lo.z, c.z))
		hi = Vector3i(maxi(hi.x, c.x), maxi(hi.y, c.y), maxi(hi.z, c.z + 2))   # and room to stand
	origin = lo
	size = hi - lo + Vector3i.ONE
	forms.resize(size.x * size.y * size.z)
	forms.fill(OPEN)
	for c: Vector3i in lid:
		forms[_at(c)] = WALL
	for c: Vector3i in stand:
		forms[_at(c)] = RAMP if ramp.has(c) else FLOOR


func _at(c: Vector3i) -> int:
	var d := c - origin
	return d.x + d.y * size.x + d.z * size.x * size.y
