class_name World
extends Node
## The world round you that isn't anybody in it: the weather, and what the map remembers of where
## you've been. One a cell, put on the scene as it's made (World.attach), so the scene only has to
## say so once.
##
## THE WEATHER (game/weather.gd) is a sum of the day and the hour, so all this does is keep the wind
## bed told; the sky's dressed by the scene's own _light as the hour moves.
##
## WHAT YOU'VE SEEN is the old build's fog of war (sim/map_fog.hpp, bridged as fog_*): each time you
## stand on a new square, everything within sixteen squares a straight line gets to without going
## through a wall is on the map from then on, the wall that stopped it included. One layer a cell,
## kept by the sim, carried through doors and kept in a save as the part "mapfog" (the old FOGM
## bytes). The map page (game/map_page.gd) draws only what's in it.

const PART := "mapfog"
const SIGHT := 16   # squares, sim/map_fog.hpp's kMapFogSightTiles

static var here: World

var scene: Node
var _fog_in: Variant = null    # the bytes that came through the door or out of the save, till the sim's there
var _fog_ready := false        # the sim has this run's fog
var _last := Vector3i(0, 0, -9999)
var _blow := 0.0               # seconds to the next telling of the wind


## Put one on a scene that's just started a cell.
static func attach(on: Node) -> World:
	var w := World.new()
	w.name = "World"
	w.scene = on
	w.process_mode = Node.PROCESS_MODE_ALWAYS   # the wind blows on under a page
	on.add_child(w)
	here = w
	Saves.part(PART, w._keep, w._take)
	return w


func _exit_tree() -> void:
	if here == self:
		here = null


func _process(delta: float) -> void:
	_blow -= delta
	if _blow <= 0.0:
		_blow = 0.5
		Hiss.weather = Weather.wind_gain(Weather.now(scene))
	if not get_tree().paused:
		look()


## The cell's name, the one its fog layer goes by.
func cell() -> String:
	var here_path: Variant = scene.get("_here") if scene != null else null
	return String(here_path).get_file().get_basename() if here_path != null else ""


## The sim that has this cell's map, and the map, or [] if there isn't one yet.
func _sim_and_map() -> Array:
	if scene == null or int(scene.get("_steps")) < 4:   # the map goes to the sim on the third step
		return []
	var steel: Variant = scene.get("_steel")
	var m: Variant = scene.get("_sim_map")
	if steel == null or m == null or (m as SimMap).spot.is_empty():
		return []
	var sim: Variant = (steel as Object).get("sim")
	if sim == null or not (sim as Object).has_method("fog_look"):
		return []
	return [sim, m]


## Where you stand, looked round from: true if anything new went on the map. Asked every frame and
## does nothing till you've stepped onto another square, and as the map opens.
func look() -> bool:
	var got := _sim_and_map()
	if got.is_empty():
		return false
	var sim: Object = got[0]
	var m: SimMap = got[1]
	if not _fog_ready:
		_fog_ready = true
		if _fog_in is String and not (_fog_in as String).is_empty():
			if int(sim.call("fog_take", Marshalls.base64_to_raw(_fog_in))) != 1:
				push_warning("map fog: what came back doesn't read, so the map starts again")
				sim.call("fog_clear")
		else:
			sim.call("fog_clear")   # a new run: nothing seen anywhere
		_fog_in = null
	var player: Variant = scene.get("_player")
	if player == null:
		return false
	var c := SimMap.square_at(m, (player as Node3D).global_position)
	if c == _last:
		return false
	_last = c
	var r: PackedInt32Array = sim.call("fog_look", cell().to_utf8_buffer(), c.x - m.origin.x, c.y - m.origin.y,
			c.z - m.origin.z)
	return r.size() > 0 and r[0] > 0


## What of this cell's been seen: {Vector2i(square east, square south): true, ...} in the cell's own
## squares (WalkGrid.square). Null when there's no fog to ask (no sim): then the map shows it all,
## the way it did.
func seen() -> Variant:
	var got := _sim_and_map()
	if got.is_empty():
		return null
	return seen_of(cell(), (got[1] as SimMap).origin)


## The same of any cell the fog has a layer for, its squares put back from the corner its sim had
## (`origin`, its sim map's). {} for one you've never been in; null with no fog to ask.
func seen_of(which: String, origin: Vector3i) -> Variant:
	var got := _sim_and_map()
	if got.is_empty() or not _fog_ready:
		return null
	var r: PackedInt32Array = (got[0] as Object).call("fog_seen", which.to_utf8_buffer())
	var out := {}
	if r.size() < 3:
		return out
	var w := r[0]
	var h := r[1]
	for y in h:
		for x in w:
			if r[3 + x + y * w] == 1:
				out[Vector2i(x + origin.x, y + origin.y)] = true
	return out


## Every cell's, for the ward map: {cell: seen_of}, or {} with no fog to ask (the ward's all known).
func seen_all(dir: String) -> Dictionary:
	if _sim_and_map().is_empty() or not _fog_ready:
		return {}
	var out := {}
	for c: String in WardMap.layout(WardMap.cells(dir)):
		out[c] = seen_of(c, WardMap.floors_of(dir, c)[0])
	return out


## The part of a cell's floors you've seen, 0..100.
static func share(floors: Array, seen_squares: Dictionary) -> int:
	if floors.is_empty():
		return 0
	var n := 0
	for p: Vector3 in floors:
		if seen_squares.has(WalkGrid.square(p)):
			n += 1
	return roundi(100.0 * n / floors.size())


func _keep() -> Variant:
	var got := _sim_and_map()
	if got.is_empty() or not _fog_ready:
		return _fog_in if _fog_in != null else ""   # nothing to ask yet: pass on what came in
	var r: PackedInt32Array = (got[0] as Object).call("fog_keep")
	var bytes := PackedByteArray()
	bytes.resize(r.size())
	for i in r.size():
		bytes[i] = r[i]
	return Marshalls.raw_to_base64(bytes)


func _take(v: Variant) -> void:
	_fog_in = v if v is String else null
	_fog_ready = false
