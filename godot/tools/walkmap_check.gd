extends SceneTree
## Does the sim's map of a cell hold the cell? The Gull's guest floor, the one cell with a beat
## and a pair of eyes up a stair: its blocks built bare into a world of their own (no art, no
## lights, no people), baked the way the game bakes it (game/sim_map.gd), handed to the sim, and
## then the chambermaid's round walked by the sim's own finder and her sight put to it through a
## doorway and through a wall.
##
##     godot --headless --path godot --script res://tools/walkmap_check.gd
##
## It needs the cell file (licensed/scenes/gull_rooms.json, made by cells/gull_rooms.py) and the
## sim; without either it says so and passes. Says "walkmap check: ok" or what was wrong, exit 1
## if anything was.

const CELL := "res://licensed/scenes/gull_rooms.json"
const MOST_FLOORS := 60        # four rooms and a passage come to more than this

var wrong: PackedStringArray = []


func _init() -> void:
	_run.call_deferred()


func _run() -> void:
	if not FileAccess.file_exists(CELL):
		print("walkmap check: no %s here (run cells/gull_rooms.py) -- skipped" % CELL)
		quit(0)
		return
	var sim: Object = SimBridge.open()
	if sim == null:
		print("walkmap check: no sim (%s) -- skipped" % SimBridge.why)
		quit(0)
		return
	var data: Dictionary = JSON.parse_string(FileAccess.get_file_as_string(CELL))
	_build(data.get("prims", []))
	await physics_frame
	await physics_frame

	var seeds: Array = []
	for p: Dictionary in data.get("places", []):
		seeds.append([p["name"], _v(p["pos"])])
	var maid: Dictionary = {}
	for p: Dictionary in data.get("people", []):
		seeds.append([String(p.get("call", p.get("kind", "somebody"))), _v(p["pos"])])
		if not (p.get("beat", []) as Array).is_empty():
			maid = p
	var grid := WalkGrid.new(root.get_world_3d().direct_space_state)
	var m := SimMap.bake(grid, seeds)
	print(m.report)
	if m.spot.size() < MOST_FLOORS:
		wrong.append("the map has %d floors, not the %d or more four rooms and a passage come to" % [m.spot.size(), MOST_FLOORS])
	if not m.cut_off.is_empty() or not m.apart.is_empty() or not m.adrift.is_empty():
		wrong.append("not all joined up: cut off %s, apart %s, adrift %s" % [m.cut_off, m.apart, m.adrift])
	# every room has its floor, and the passage
	for a: Dictionary in data.get("areas", []):
		var box: Array = a["box"]
		var n := 0
		for c: Vector3i in m.spot:
			var s: Vector3 = m.spot[c]
			if s.x > box[0] and s.x < box[2] and s.z > box[1] and s.z < box[3] and absf(s.y) < 0.3:
				n += 1
		if n < 8:
			wrong.append("%s has %d floors on the map" % [a["name"], n])
	# where you come up the stair is a floor of the map's own, so the arrow on the map's on the floor
	for p: Dictionary in data.get("places", []):
		var at := _v(p["pos"])
		var c := m.near(at)
		if c == SimMap.NOWHERE or Vector2i(c.x, c.y) != WalkGrid.square(at):
			wrong.append("%s isn't on a floor of the map's (nearest %s)" % [p["name"], c])
	if not m.hand_to(sim):
		wrong.append("the sim doesn't stand on the squares the map gave it")
	elif m.disagreements(sim) != 0:
		wrong.append("the sim and the bake disagree about %d steps" % m.disagreements(sim))
	else:
		_round(m, sim, maid)
		_sight(m, sim, data)
	if wrong.is_empty():
		print("walkmap check: ok (%d floors)" % m.spot.size())
		quit(0)
	else:
		for w in wrong:
			print("walkmap check: %s" % w)
		quit(1)


## The chambermaid's round, leg by leg, by the sim's finder: none of it with no way.
func _round(m: SimMap, sim: Object, maid: Dictionary) -> void:
	if maid.is_empty():
		wrong.append("nobody up here has a beat")
		return
	var stops: Array[Vector3] = [_v(maid["pos"])]
	for b: Dictionary in maid["beat"]:
		stops.append(_v(b["to"]))
	for j in stops.size():
		var a := stops[j]
		var b := stops[(j + 1) % stops.size()]
		var line := m.route(sim, a, b, 1)
		if line.size() < 2:
			wrong.append("the chambermaid has no way from %s to %s" % [a, b])


## Her eyes: from the passage, through an open doorway into a room, yes; through the passage
## wall into the same room, no.
func _sight(m: SimMap, sim: Object, data: Dictionary) -> void:
	var door := Vector3.ZERO
	for p: Dictionary in data.get("people", []):
		for b: Dictionary in p.get("beat", []):
			var to := _v(b["to"])
			if to.z > 3.0 and to.z < 5.0 and door == Vector3.ZERO:
				door = to   # the first stop: in the passage at the north-west door
	if door == Vector3.ZERO:
		wrong.append("no stop at the north-west door to look from")
		return
	var passage := m.near(door)
	var room := m.near(door + Vector3(-2.7, 0.0, 0.0))        # into the north-west room, the same row
	var walled := m.near(door + Vector3(0.0, 0.0, -1.8))     # up the passage, two rows
	var behind := m.near(door + Vector3(-2.7, 0.0, -1.8))    # the room, the other side of the wall from there
	for c: Vector3i in [passage, room, walled, behind]:
		if c == SimMap.NOWHERE:
			wrong.append("no floor to look from or at round the north-west door")
			return
	if int(sim.call("sight_line", passage.x, passage.y, passage.z, room.x, room.y, room.z)) != 1:
		wrong.append("from the passage she can't see into the north-west room through its door")
	if int(sim.call("sight_line", walled.x, walled.y, walled.z, behind.x, behind.y, behind.z)) != 0:
		wrong.append("from the passage she sees through its wall into the north-west room")


## The cell's blocks as the game builds them: one lump of collision, every block's faces.
func _build(prims: Array) -> void:
	var faces := PackedVector3Array()
	var unit := BoxMesh.new().get_faces()   # the same box the cell's drawn with
	for p: Dictionary in prims:
		if p.has("hung"):
			continue
		var a: Array = p["x"]
		var at := Transform3D(Basis(Vector3(a[0], a[1], a[2]), Vector3(a[3], a[4], a[5]), Vector3(a[6], a[7], a[8])),
				Vector3(a[9], a[10], a[11])).scaled_local(Vector3(p["size"][0], p["size"][1], p["size"][2]))
		faces.append_array(at * unit)
	var shape := ConcavePolygonShape3D.new()
	shape.set_faces(faces)
	var body := StaticBody3D.new()
	var cs := CollisionShape3D.new()
	cs.shape = shape
	body.add_child(cs)
	var world := Node3D.new()
	root.add_child(world)
	world.add_child(body)


func _v(a: Array) -> Vector3:
	return Vector3(float(a[0]), float(a[1]), float(a[2]))
