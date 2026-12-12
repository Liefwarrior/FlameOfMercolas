class_name WalkGrid
extends RefCounted
## The cell as the simulation walks it: squares 0.9 m on a side (the sim's tile, human_scale.hpp),
## read off the cell's collision as somebody needs them and kept after that. A square can have
## more than one floor in it -- the street, and the gallery over the street.
##
## This is the front end's stand-in until the sim's own grid is baked off the cell. Same squares,
## same eight neighbours in the same order, same corner rule (no cutting a corner unless both
## squares beside it are open), so a route found here is one the sim would allow.

const TILE := 0.9
const RADIUS := 0.3      # the sim's body is 0.70 of a square across
const TALL := 1.75
const STEP := 0.36       # one step up or down: nobody asks how
const CLIMB := 0.75      # the most a stair or a ramp rises across one square
const STRIDES := 8       # how many looks at the ground between two squares when one's a climb off the other
# path_finder.cpp's own order (kNeighbourDx/Dy): west, east, north, south, then the corners
const NEAR: Array[Vector2i] = [
	Vector2i(-1, 0), Vector2i(1, 0), Vector2i(0, -1), Vector2i(0, 1),
	Vector2i(-1, -1), Vector2i(1, -1), Vector2i(-1, 1), Vector2i(1, 1)]
const CORNER := [[0, 2], [1, 2], [0, 3], [1, 3]]   # the two sides each diagonal squeezes between

var space: PhysicsDirectSpaceState3D
var top := 60.0
var bottom := -8.0
var wet := -1000.0           # nobody walks below the waterline
var shut: Dictionary = {}    # Vector2i -> true: squares somebody is stood in
var asked := 0               # questions put to the physics so far, for the log
var skip: Array[RID] = []    # bodies that are not part of the cell: the player

var _floors: Dictionary = {}  # Vector2i -> PackedFloat32Array: the floors in that square, top down
var _open: Dictionary = {}    # a pair of floors -> can a body get from one to the other
var _body := PhysicsShapeQueryParameters3D.new()
var _ball := PhysicsShapeQueryParameters3D.new()


func _init(s: PhysicsDirectSpaceState3D) -> void:
	space = s
	var cap := CapsuleShape3D.new()
	cap.radius = RADIUS
	cap.height = TALL - STEP
	_body.shape = cap
	_body.collision_mask = 1
	var ball := SphereShape3D.new()
	ball.radius = 0.24
	_ball.shape = ball
	_ball.collision_mask = 1


## The square a point is in.
static func square(p: Vector3) -> Vector2i:
	return Vector2i(floori(p.x / TILE), floori(p.z / TILE))


## Where a floor is: the middle of its square, at its own height. A floor is (x, z, which one).
func at(n: Vector3i) -> Vector3:
	return Vector3((n.x + 0.5) * TILE, floors(n.x, n.y)[n.z], (n.y + 0.5) * TILE)


## Every floor in a square somebody could stand on, highest first.
func floors(ix: int, iz: int) -> PackedFloat32Array:
	var key := Vector2i(ix, iz)
	if _floors.has(key):
		return _floors[key]
	var out := PackedFloat32Array()
	var x := (ix + 0.5) * TILE
	var z := (iz + 0.5) * TILE
	var from := Vector3(x, top, z)
	var to := Vector3(x, bottom, z)
	for n in 16:
		var hit := _ray(from, to)
		if hit.is_empty():
			break
		var p: Vector3 = hit["position"]
		# a cobble and the ground it's bedded in are one floor, not two
		var fresh := out.is_empty() or out[out.size() - 1] - p.y > 0.3
		if fresh and hit["normal"].y >= 0.7 and p.y > wet and _fits(p):
			out.append(p.y)
		from = p - Vector3(0, 0.03, 0)
		if from.y <= bottom:
			break
	_floors[key] = out
	return out


func _ray(from: Vector3, to: Vector3) -> Dictionary:
	asked += 1
	var q := PhysicsRayQueryParameters3D.create(from, to, 1)
	q.exclude = skip
	return space.intersect_ray(q)


func _fits(p: Vector3) -> bool:
	asked += 1
	_body.exclude = skip
	_body.transform = Transform3D(Basis(), p + Vector3(0, STEP + (TALL - STEP) * 0.5, 0))
	return space.intersect_shape(_body, 1).is_empty()


func _id(n: Vector3i) -> int:
	return (n.x + 4096) | ((n.y + 4096) << 13) | (n.z << 26)


## Can a body get from one floor to the one beside it.
func passable(a: Vector3i, b: Vector3i) -> bool:
	var ia := _id(a)
	var ib := _id(b)
	var key := (mini(ia, ib) << 31) | maxi(ia, ib)
	if _open.has(key):
		return _open[key]
	var ok := _clear(at(a), at(b))
	_open[key] = ok
	return ok


func _clear(a: Vector3, b: Vector3) -> bool:
	var rise := absf(b.y - a.y)
	if rise > CLIMB:
		return false
	if rise > STEP:
		# A stair gets you there a step at a time. A ledge doesn't: a bench is 0.45 off the
		# floor, and if that's a stair then a table is a step off a bench and the bar's a step
		# off a table. So the ground is read all the way along, and no one stride of it may
		# rise more than a step.
		var was := a.y
		for i in range(1, STRIDES + 1):
			var now := b.y
			if i < STRIDES:
				var m := a.lerp(b, float(i) / STRIDES)
				var hit := _ray(Vector3(m.x, maxf(a.y, b.y) + 0.5, m.z), Vector3(m.x, minf(a.y, b.y) - 0.3, m.z))
				if hit.is_empty():
					return false
				now = hit["position"].y
			if absf(now - was) > STEP:
				return false
			was = now
	# then something the width of a body goes across at the knee and at the chest, both ways:
	# a wall only stops what comes at its face
	for h: float in [0.64, 1.3]:
		for way in 2:
			var from: Vector3 = (a if way == 0 else b) + Vector3(0, h, 0)
			var to: Vector3 = (b if way == 0 else a) + Vector3(0, h, 0)
			asked += 1
			_ball.exclude = skip
			_ball.transform = Transform3D(Basis(), from)
			_ball.motion = to - from
			var got := space.cast_motion(_ball)
			if got.is_empty() or got[0] < 0.999:
				return false
	return true


## The floors you can step to from this one, in the sim's order: four sides, then four corners.
func around(a: Vector3i) -> Array[Vector3i]:
	var out: Array[Vector3i] = []
	var here := at(a)
	var side := [false, false, false, false]
	for i in 8:
		if i >= 4 and not (side[CORNER[i - 4][0]] and side[CORNER[i - 4][1]]):
			continue
		var c := Vector2i(a.x + NEAR[i].x, a.y + NEAR[i].y)
		if shut.has(c):
			continue
		var fl := floors(c.x, c.y)
		for k in fl.size():
			if absf(fl[k] - here.y) > CLIMB:
				continue
			var b := Vector3i(c.x, c.y, k)
			if passable(a, b):
				out.append(b)
				if i < 4:
					side[i] = true
			break
	return out


## The floor nearest a point: one at about its own height first -- its own square, else the
## closest within a few squares -- and only if there's none of those, one that's a climb off it.
## Somebody sat on a bench has a bench top under them and the floor a square over; it's the
## floor they're on. z is -1 if there's nowhere.
func nearest(p: Vector3) -> Vector3i:
	var c := square(p)
	var other := Vector3i(0, 0, -1)
	var other_d := INF
	for ring in 4:
		var best := Vector3i(0, 0, -1)
		var best_d := INF
		for dx in range(-ring, ring + 1):
			for dz in range(-ring, ring + 1):
				if maxi(absi(dx), absi(dz)) != ring:
					continue
				var fl := floors(c.x + dx, c.y + dz)
				for k in fl.size():
					var off := absf(fl[k] - p.y)
					if off > 1.2:
						continue
					var d := Vector2((c.x + dx + 0.5) * TILE - p.x, (c.y + dz + 0.5) * TILE - p.z).length() + off * 2.0
					if off <= STEP:
						if d < best_d:
							best_d = d
							best = Vector3i(c.x + dx, c.y + dz, k)
					elif d < other_d:
						other_d = d
						other = Vector3i(c.x + dx, c.y + dz, k)
		if best.z >= 0:
			return best
	return other


func _octile(a: Vector3i, b: Vector3i) -> float:
	var dx := absi(a.x - b.x)
	var dz := absi(a.y - b.y)
	return TILE * (maxi(dx, dz) + 0.41421356 * mini(dx, dz))


## A way from one point to another as a line of points, both ends included; empty if there isn't
## one inside `most` squares looked at. A*, and on a tie the square found first wins.
func route(from: Vector3, to: Vector3, most := 12000) -> PackedVector3Array:
	var out := PackedVector3Array()
	var start := nearest(from)
	var goal := nearest(to)
	if start.z < 0 or goal.z < 0:
		return out
	var came: Dictionary = {}
	var cost: Dictionary = {start: 0.0}
	var done: Dictionary = {}
	var heap: Array = []      # [f, seq, floor], smallest f first, then first pushed
	var seq := 0
	_push(heap, [_octile(start, goal), seq, start])
	var looked := 0
	while not heap.is_empty():
		var cur: Vector3i = _pop(heap)[2]
		if done.has(cur):
			continue
		done[cur] = true
		if cur == goal:
			break
		looked += 1
		if looked > most:
			return out
		var here := at(cur)
		for nb in around(cur):
			if done.has(nb):
				continue
			var there := at(nb)
			var g: float = cost[cur] + Vector2(there.x - here.x, there.z - here.z).length() \
					+ absf(there.y - here.y) * 0.5
			if g < cost.get(nb, INF):
				cost[nb] = g
				came[nb] = cur
				seq += 1
				_push(heap, [g + _octile(nb, goal), seq, nb])
	if not done.has(goal):
		return out
	var back: Array[Vector3i] = [goal]
	while back[back.size() - 1] != start:
		back.append(came[back[back.size() - 1]])
	out.append(Vector3(from.x, at(start).y, from.z))
	for i in range(back.size() - 2, 0, -1):
		out.append(at(back[i]))
	out.append(Vector3(to.x, at(goal).y, to.z))
	return out


func _less(a: Array, b: Array) -> bool:
	return a[0] < b[0] or (a[0] == b[0] and a[1] < b[1])


func _push(heap: Array, item: Array) -> void:
	heap.append(item)
	var i := heap.size() - 1
	while i > 0:
		var up := (i - 1) >> 1
		if not _less(heap[i], heap[up]):
			break
		var t = heap[i]
		heap[i] = heap[up]
		heap[up] = t
		i = up


func _pop(heap: Array) -> Array:
	var first: Array = heap[0]
	var last = heap.pop_back()
	if not heap.is_empty():
		heap[0] = last
		var i := 0
		while true:
			var l := i * 2 + 1
			var r := l + 1
			var small := i
			if l < heap.size() and _less(heap[l], heap[small]):
				small = l
			if r < heap.size() and _less(heap[r], heap[small]):
				small = r
			if small == i:
				break
			var t = heap[i]
			heap[i] = heap[small]
			heap[small] = t
			i = small
	return first


## Round the corners off a route so nobody walks it like a rook: each pass cuts every corner a
## quarter of the way back along both its sides. The ends stay where they are.
static func eased(line: PackedVector3Array, passes := 2) -> PackedVector3Array:
	var cur := line
	for n in passes:
		if cur.size() < 3:
			break
		var nxt := PackedVector3Array([cur[0]])
		for i in cur.size() - 1:
			nxt.append(cur[i].lerp(cur[i + 1], 0.25))
			nxt.append(cur[i].lerp(cur[i + 1], 0.75))
		nxt.append(cur[cur.size() - 1])
		cur = nxt
	return cur
