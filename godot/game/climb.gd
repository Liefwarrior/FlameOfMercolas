class_name Climb
extends Node
## The roofs: getting up a wall, over a gap and down off a ledge, the way the old build's one
## Vertical button had it (session_movement.cpp's vertical(), PlayerBody's mantle / leap / dropOff,
## Tavern::settleLanding). Space looks at what's in front of you and does the first of these that
## goes:
##
##   HAUL   a wall in front with a top you can stand on no more than a storey up (2.7 m): you're up
##          it. The legs are locked while you pull yourself over (kHaulSteps, half a second).
##   LEAP   a gap in front and a roof on the far side, at your own height or up to two storeys
##          down, inside your reach (3 tiles of 0.9 m, one more with the roofs' rung, one more at
##          SKYRUNNING 20). You're in the air 8 steps a tile with the arc's 0.6 m lift on it.
##   DROP   a ledge in front and a floor under it no more than three storeys down: you go off it.
##
## and if none of them, the plain jump the scene already does. Walking into a wall you could haul
## up hauls you up it, no key, unless you're crouched or strafing (the old autoTraverse).
##
## Every landing is charged the old way, the speed you arrive at against what your legs take
## (sim's fallInjury): a storey's 7 hurt, two storeys 50, three 109, less if the roofs have taught
## you where to put your feet or it's water under you. A haul or a leap costs wind, and an empty
## pool won't haul. Every climb, leap and drop is a use of SKYRUNNING (two for a leap). The first
## time you stand on a roof higher than you've stood on in that cell, that's a roof run on your own
## name's ledger (Crimes.Act.ROOF_RUN), seen by nobody -- nobody looks up -- and the roofs warm
## to it.
##
## The numbers are all the sim's (native/godot/gdext_vertical.cpp). Where the ledge is and how far
## you fell is measured here, off the cell's own collision, and handed over in whole millimetres.
## A cell says which of its tops are roofs with its "roofs" list (tools/cellkit.py's roof()).
##
## One per cell, made by attach(): it hangs off the scene, moves you through Hooks.add_mover and
## keeps the heights you've been up to in the save's "climb" part. tools/climb_check.gd drives it
## without a scene.

enum Rule { MM_TILE, MM_BAND, STEPS_SECOND, MAX_DROP_BANDS, SAFE_DROP_BANDS, MAX_SAFE_DROP_BANDS,
		LEAP_TILES, LEAP_STEPS_TILE, LEAP_ARC_MM, HAUL_STEPS, STEP_UP_MM, VAULT_MM, JUMP_MM,
		FREE_FALL_MM, TAUGHT_MM, SOFT_MM, JUMP_POINTS, HAUL_POINTS, LEAP_POINTS, JUMP_BUFFER }   # vertical_rules()
enum Move { DONE, NO_LEDGE, NO_HEADROOM, NO_GAP, NO_LANDING, AIRBORNE, BLOCKED, WINDED }   # player.hpp's RoofMove
enum Kind { JUMP, HAUL, LEAP }   # vertical_charge()

const PART := "climb"
const ROOFS := "skyrunners"
const ROOF_RUNG := "roof"
const SKILL := "skyrunning"     # social.hpp's kRoofSkill
## roofRefusal(), word for word. Only a haul that had a ledge and no wind says one out loud: a
## press that finds nothing to climb is a jump, the old Vertical's own fallback.
const REFUSAL := ["", "NOTHING HERE TO GET A HAND ON.", "THERE IS A FLOOR OVER YOUR HEAD.",
		"THAT IS A STEP, NOT A LEAP.", "NOTHING TO COME DOWN ON.", "YOUR FEET ARE ALREADY OFF THE LEAD.",
		"NO ROOM TO PUT A BODY DOWN THERE.", "NO WIND LEFT FOR THE CLIMB."]
const DEEP := 0.9                # the scene's: water deeper than this over a floor is no landing
const FALL_G := 14.0             # the scene's own gravity, m/s/s: only for how long a leap down looks
const LEAN := 0.08               # a haul starts this far back off the face, for the lip of a plank over it
const PUSH := 0.12               # how long you lean on a wall walking before you go up it
const WORLD := 1                 # the cell's own collision layer

static var here: Climb

var sim: Object
var steel: Steel
var sheet: Sheet
var standing: Standing
var crimes: Crimes
var scene: Node                  # for the eye's dip on a landing (its _sink); null in a check
var cell := ""
var sea := -10000.0
var roofs: Array = []            # this cell's: {name, box: [x0, z0, x1, z1], y: [lo, hi]}
var rule := PackedInt32Array()
var highest: Dictionary = {}     # cell -> the highest roof you've stood on there, mm

# what the last press or landing did, for a check to read
var last := {"move": "", "said": "", "hurt": 0, "fell_mm": 0, "roof_run": false, "refused": Move.DONE}

var _mode := ""                  # "", "haul", "leap"
var _t := 0.0
var _total := 0.0
var _across := 0.0               # a leap: the part of it that goes over, before any way down
var _off := 0                    # frames since a drop put you over the edge: you're not on that floor any more
var _from := Vector3.ZERO
var _to := Vector3.ZERO
var _rise := 0.0                 # a haul: how far up before it goes over
var _arc := 0.0                  # a leap: the lift at its top
var _tiles := 0
var _label := ""                 # said when the move lands
var _verb := ""                  # what the next landing settles: "climb", "leap", "drop", or "" for a fall
var _held := false               # the vertical key, last frame
var _spent := false              # a verb took this press: no jump off the back of it
var _push := 0.0
var _air := false
var _top := 0.0                  # the highest the feet got since they left the floor
var _known := false
var _was := Vector3.ZERO


static func attach(s: Node) -> Climb:
	here = null
	var c := Climb.new()
	c.name = "Climb"
	c.steel = s.get("_steel")
	c.sheet = s.get("_sheet")
	c.standing = s.get("_standing")
	c.crimes = s.get("_crimes")
	c.scene = s
	var path := String(s.get("_here"))
	c.cell = path.get_file().get_basename()
	c.sea = float(s.get("_sea"))
	if c.steel == null or not c.bind(c.steel.sim):
		return null
	c.roofs = Climb.roofs_of(path)
	s.add_child(c)
	c.open_cell()
	return c


## A cell's roofs, out of its file.
static func roofs_of(path: String) -> Array:
	var doc: Variant = JSON.parse_string(FileAccess.get_file_as_string(path)) if FileAccess.file_exists(path) else null
	return (doc as Dictionary).get("roofs", []) if doc is Dictionary else []


func bind(s: Object) -> bool:
	sim = s
	if s == null or not s.has_method("vertical_rules"):
		return false
	rule = s.call("vertical_rules")
	return rule.size() > Rule.JUMP_BUFFER


func open_cell() -> void:
	here = self
	Saves.part(PART, keep, take)
	Hooks.add_mover(self)


func keep() -> Dictionary:
	return {"highest": highest.duplicate()}


func take(d: Variant) -> void:
	if d is Dictionary and d.get("highest") is Dictionary:
		highest = (d["highest"] as Dictionary).duplicate()


func _m(i: int) -> float:
	return rule[i] / 1000.0


func taught() -> bool:
	return standing != null and standing.unlocked(ROOFS, ROOF_RUNG)


## [leap tiles, safe storeys, SKYRUNNING]
func reach() -> PackedInt32Array:
	return sim.call("vertical_reach", 1 if taught() else 0)


func busy() -> bool:
	return not _mode.is_empty()


# ---------------------------------------------------------------- the hook
## Hooks.add_mover's: true if this frame's feet are ours.
func move(at: Dictionary, delta: float) -> bool:
	var player: CharacterBody3D = at["player"]
	if player == null:
		return false
	if _mode == "haul":
		_haul_step(player, delta)
		return true
	if _mode == "leap":
		_leap_step(player, delta)
		return true
	_watch_feet(player)
	var held := bool(at.get("jump", false))
	var press := held and not _held
	_held = held
	if not held:
		_spent = false
	var floor := player.is_on_floor()
	if press and floor:
		if _vertical(player):
			_spent = true
			return true
		# nothing to climb, leap or drop: it's a jump, and the scene does those. It costs legs.
		if sim != null:
			sim.call("vertical_charge", Kind.JUMP)
		return false
	if _spent and held and floor:
		_walk(player, at, delta)   # the key's still down off the back of a climb: no hop
		return true
	if floor and _leaning(player, at):
		_push += delta
		if _push >= PUSH:
			_push = 0.0
			if _haul(player, false) == Move.DONE:
				return true
	else:
		_push = 0.0
	return false


## Walking into a wall face on, forward and nothing else, upright, under your own feet.
func _leaning(player: CharacterBody3D, at: Dictionary) -> bool:
	if bool(at.get("crouched", false)):
		return false
	var s: Variant = at.get("scene")
	if s is Node and (not (s.get("_drive") as Array).is_empty() or not (s.get("_script") as Array).is_empty()):
		return false   # a scripted walk never climbs by itself (the old scripts turned autoTraverse off)
	var wish: Vector3 = at.get("wish", Vector3.ZERO)
	if wish.length() < 0.5:
		return false
	var ahead := _ahead(player)
	if wish.normalized().dot(ahead) < 0.92:
		return false
	return player.test_move(player.global_transform, ahead * 0.12)


## The scene's walk, with no jump in it: for the frames the key's still down after a climb.
func _walk(player: CharacterBody3D, at: Dictionary, delta: float) -> void:
	var wish: Vector3 = at.get("wish", Vector3.ZERO)
	var speed := float(at.get("speed", 3.4))
	var v := player.velocity
	v.x = move_toward(v.x, wish.x * speed, 14.0 * delta * speed)
	v.z = move_toward(v.z, wish.z * speed, 14.0 * delta * speed)
	v.y = -0.5
	player.velocity = v
	player.move_and_slide()


## One press of the button, the old vertical(): climb (a haul, else a leap), else a drop.
func _vertical(player: CharacterBody3D) -> bool:
	var r := _haul(player, true)
	if r == Move.DONE:
		return true
	if r != Move.WINDED:
		r = _leap(player)
		if r == Move.DONE:
			return true
	r = _drop(player)
	return r == Move.DONE


# ---------------------------------------------------------------- what's there
func _ahead(player: CharacterBody3D) -> Vector3:
	var f := -player.global_transform.basis.z
	f.y = 0.0
	return f.normalized() if f.length() > 0.01 else Vector3.FORWARD


## The top of whatever's at (x, z) between two heights: its y, or NAN. Only a floor you could
## stand on counts.
func _floor_at(player: CharacterBody3D, at: Vector3, from_y: float, to_y: float) -> float:
	var q := PhysicsRayQueryParameters3D.create(Vector3(at.x, from_y, at.z), Vector3(at.x, to_y, at.z), WORLD)
	q.exclude = [player.get_rid()]
	var hit := player.get_world_3d().direct_space_state.intersect_ray(q)
	if hit.is_empty():
		return NAN
	if (hit["normal"] as Vector3).angle_to(Vector3.UP) > player.floor_max_angle:
		return NAN
	return (hit["position"] as Vector3).y


## Would a body stand at `feet` without being inside anything?
func _fits(player: CharacterBody3D, feet: Vector3) -> bool:
	var shape: Shape3D = null
	var off := Vector3.ZERO
	for c: Node in player.get_children():
		if c is CollisionShape3D:
			shape = (c as CollisionShape3D).shape
			off = (c as CollisionShape3D).position
			break
	if shape == null:
		return true
	var q := PhysicsShapeQueryParameters3D.new()
	q.shape = shape
	q.transform = Transform3D(Basis.IDENTITY, feet + off + Vector3(0.0, 0.06, 0.0))
	q.collision_mask = player.collision_mask
	q.exclude = [player.get_rid()]
	return player.get_world_3d().direct_space_state.intersect_shape(q, 1).is_empty()


func _refused(m: int, say_it: bool) -> int:
	last["refused"] = m
	if say_it and steel != null:
		steel.say(REFUSAL[m], 1.6)
	return m


# ---------------------------------------------------------------- HAUL
## Up onto the ledge in front, if there's one no more than a storey up. `asked`: the button, not a
## lean on the wall (only the button says why it didn't go).
func _haul(player: CharacterBody3D, asked: bool) -> int:
	var xf := player.global_transform
	var feet := xf.origin
	var ahead := _ahead(player)
	var hit := KinematicCollision3D.new()
	if not player.test_move(xf, ahead * 0.45, hit):
		return _refused(Move.NO_LEDGE, false)   # no wall face in front of you
	if hit.get_normal().angle_to(Vector3.UP) <= player.floor_max_angle:
		return _refused(Move.NO_LEDGE, false)   # that's a slope, walk up it
	var face := Vector3(hit.get_travel().x, 0.0, hit.get_travel().z).length()
	var band := _m(Rule.MM_BAND)
	var step := _m(Rule.STEP_UP_MM)
	var over := feet + ahead * (face + 0.62)
	var top := _floor_at(player, over, feet.y + band + 0.4, feet.y + step * 0.5)
	if is_nan(top) or top - feet.y < step * 0.5 or top - feet.y > band:
		return _refused(Move.NO_LEDGE, false)   # nothing up there, or more than a storey
	var rise := top - feet.y + 0.04
	var back := xf.translated(-ahead * LEAN)   # off the face a hair: a plank's lip over it isn't a roof
	if player.test_move(back, Vector3(0.0, rise, 0.0)):
		return _refused(Move.NO_HEADROOM, false)
	var up := back.translated(Vector3(0.0, rise, 0.0))
	var land := Vector3(over.x, top, over.z)
	if player.test_move(up, Vector3(land.x - up.origin.x, 0.0, land.z - up.origin.z)) or not _fits(player, land):
		return _refused(Move.BLOCKED, false)
	var paid: PackedInt32Array = sim.call("vertical_charge", Kind.HAUL)
	if paid.size() < 1 or paid[0] == 0:
		return _refused(Move.WINDED, asked)
	_mode = "haul"
	_t = 0.0
	_total = rule[Rule.HAUL_STEPS] / float(rule[Rule.STEPS_SECOND])
	_from = back.origin
	_to = land
	_rise = rise
	_tiles = 1
	_verb = "climb"
	_label = "UP ONTO THE LEDGE."
	player.velocity = Vector3.ZERO
	last = {"move": "haul", "said": "", "hurt": 0, "fell_mm": 0, "roof_run": false, "refused": Move.DONE,
			"rise_mm": int(round((top - feet.y) * 1000.0))}
	return Move.DONE


## Up the face for most of it, then over the top: the band's yours at once in the old build and the
## eye catches up; here the body goes the way the eye would.
func _haul_step(player: CharacterBody3D, delta: float) -> void:
	_t += delta
	var k := clampf(_t / _total, 0.0, 1.0)
	var lift := clampf(k / 0.7, 0.0, 1.0)
	var across := clampf((k - 0.6) / 0.4, 0.0, 1.0)
	var y := _from.y + _rise * (1.0 - (1.0 - lift) * (1.0 - lift))
	player.global_position = Vector3(lerpf(_from.x, _to.x, across), lerpf(y, _to.y, across), lerpf(_from.z, _to.z, across))
	player.velocity = Vector3.ZERO
	if k >= 1.0:
		player.global_position = _to + Vector3(0.0, 0.02, 0.0)
		_mode = ""
		_settle(player, 0.0)


# ---------------------------------------------------------------- LEAP
## Over the gap in front to the far roof: the far side at your own height first, then the nearest
## floor up to two storeys down. Never through a wall.
func _leap(player: CharacterBody3D) -> int:
	var xf := player.global_transform
	var feet := xf.origin
	var ahead := _ahead(player)
	var tile := _m(Rule.MM_TILE)
	var band := _m(Rule.MM_BAND)
	var step := _m(Rule.STEP_UP_MM)
	var tiles := int(reach()[0])
	var raised := xf.translated(Vector3(0.0, step, 0.0))   # a kerb's not a wall
	var clear := 0
	for t in range(1, maxi(1, tiles) + 1):
		var p := feet + ahead * (tile * t)
		if player.test_move(raised, ahead * (tile * t)):
			break
		var y := _floor_at(player, p, feet.y + step + 0.3, feet.y - band * 0.5)
		if not is_nan(y):
			if t == 1:
				return _refused(Move.NO_GAP, false)   # ground at arm's length is a step
			return _arm(player, Vector3(p.x, y, p.z), t)
		clear = t
	for t in range(1, clear + 1):
		var p := feet + ahead * (tile * t)
		var y := _floor_at(player, p, feet.y - band * 0.5, feet.y - band * 2.0 - 0.3)
		if not is_nan(y) and not _under_water(y):
			return _arm(player, Vector3(p.x, y, p.z), t)
	return _refused(Move.NO_LANDING, false)


func _arm(player: CharacterBody3D, land: Vector3, tiles: int) -> int:
	if not _fits(player, land):
		return _refused(Move.BLOCKED, false)
	var paid: PackedInt32Array = sim.call("vertical_charge", Kind.LEAP)
	if paid.size() < 1 or paid[0] == 0:
		return _refused(Move.WINDED, false)
	_mode = "leap"
	_t = 0.0
	_across = tiles * rule[Rule.LEAP_STEPS_TILE] / float(rule[Rule.STEPS_SECOND])
	_from = player.global_position
	_to = land
	_arc = _m(Rule.LEAP_ARC_MM)
	_tiles = tiles
	_verb = "leap"
	var said := "OVER %d %s" % [tiles, "TILE." if tiles == 1 else "TILES."]
	_label = said
	player.velocity = Vector3.ZERO
	if steel != null:
		steel.say(said, 1.4)
	Sound.play("Whoosh", 0.6)
	last = {"move": "leap", "said": said, "hurt": 0, "fell_mm": 0, "roof_run": false, "refused": Move.DONE,
			"tiles": tiles, "to": land}
	return Move.DONE


## One frame of the arc: straight between the two ends with the lift laid over it. Something in
## the way and the leap's over where it hit -- the body comes down off it the ordinary way.
func _leap_step(player: CharacterBody3D, delta: float) -> void:
	_t += delta
	# across first, at the higher of the two heights with the lift laid over it; then, onto a lower
	# roof, straight down off the end of it the way a falling body goes, clear of the edge you left
	var level := maxf(_from.y, _to.y)
	var next: Vector3
	var done := false
	if _t < _across:
		var k := _t / _across
		next = _from.lerp(_to, k)
		next.y = lerpf(_from.y, level, k) + 4.0 * _arc * k * (1.0 - k)
	else:
		var tt := _t - _across
		next = Vector3(_to.x, maxf(_to.y, level - 0.5 * FALL_G * tt * tt), _to.z)
		done = next.y <= _to.y
	var motion := next - player.global_position
	if not done and player.test_move(player.global_transform, motion):
		_mode = ""
		player.velocity = Vector3(motion.x, 0.0, motion.z) / maxf(delta, 0.001) * 0.3
		_air = true   # what's left of it is a fall, and the feet watcher charges it
		_top = maxf(_from.y, player.global_position.y)
		_known = true
		return
	player.global_position = next
	player.velocity = Vector3.ZERO
	if done:
		player.global_position = _to + Vector3(0.0, 0.02, 0.0)
		_mode = ""
		_settle(player, maxf(0.0, _from.y - _to.y))


# ---------------------------------------------------------------- DROP
## Off the ledge in front, onto the first floor under it no more than three storeys down.
func _drop(player: CharacterBody3D) -> int:
	var xf := player.global_transform
	var feet := xf.origin
	var ahead := _ahead(player)
	var tile := _m(Rule.MM_TILE)
	var band := _m(Rule.MM_BAND)
	var step := _m(Rule.STEP_UP_MM)
	var p := feet + ahead * tile
	if not is_nan(_floor_at(player, p, feet.y + step + 0.3, feet.y - step)):
		return _refused(Move.NO_GAP, false)   # walkable: walk onto it
	if player.test_move(xf.translated(Vector3(0.0, step, 0.0)), ahead * tile):
		return _refused(Move.NO_LANDING, false)   # a wall, not a ledge
	var y := _floor_at(player, p, feet.y - step, feet.y - band * rule[Rule.MAX_DROP_BANDS] - 0.3)
	if is_nan(y) or _under_water(y):
		return _refused(Move.NO_LANDING, false)   # nothing under it (or the harbour)
	var off := Vector3(p.x, feet.y + 0.04, p.z)
	if not _fits(player, off):
		return _refused(Move.BLOCKED, false)
	# over the edge, and gravity has it from there: the feet watcher settles it when they land
	player.global_position = off
	player.velocity = ahead * 0.6
	_off = 2
	_air = true
	_known = true
	_top = feet.y
	_verb = "drop"
	_tiles = 1
	_label = ""
	last = {"move": "drop", "said": "", "hurt": 0, "fell_mm": 0, "roof_run": false, "refused": Move.DONE,
			"floor_mm": int(round((feet.y - y) * 1000.0))}
	return Move.DONE


func _under_water(y: float) -> bool:
	return sea > -9999.0 and y < sea - DEEP


# ---------------------------------------------------------------- landings
## Off the floor and back on it: how far the feet came down, charged when they land. A frame that
## moves you further than legs do (a door, the scene putting you back up) isn't a fall.
func _watch_feet(player: CharacterBody3D) -> void:
	var p := player.global_position
	if _known and p.distance_to(_was) > 4.0:
		_known = false
		_air = false
	_was = p
	var grounded := player.is_on_floor() and _off == 0
	_off = maxi(0, _off - 1)   # the floor the drop left still reads as under you till the next slide
	if grounded:
		if _known and _air:
			_air = false
			_settle(player, maxf(0.0, _top - p.y))
		_known = true
		_air = false
		_top = p.y
		return
	if not _known:
		return
	if not _air:
		_air = true
		_top = p.y
	_top = maxf(_top, p.y)


## A move or a fall has put you down: what it cost, and whether it was a roof run.
func _settle(player: CharacterBody3D, fell: float) -> void:
	var verb := _verb
	_verb = ""
	if verb == "climb" or verb == "leap":
		Work.count(verb + "s")   # the Tenant's line counts them
	var p := player.global_position
	_was = p
	_top = p.y
	_air = false
	_known = true
	var fell_mm := int(round(fell * 1000.0))
	var soft := sea > -9999.0 and p.y < sea
	var dial := steel.dial if steel != null else 0
	var v: PackedInt32Array = sim.call("vertical_land", fell_mm, 1 if soft else 0, 1 if taught() else 0, dial)
	var hurt := v[0] if v.size() > 0 else 0
	var bands := v[3] if v.size() > 3 else 0
	if v.size() > 2 and scene != null and v[2] > 0 and fell_mm > 0:
		scene.set("_sink", maxf(float(scene.get("_sink")), v[2] / 1000.0))
	var said := _label
	_label = ""
	if verb == "drop" or (verb.is_empty() and hurt > 0 and bands > 0):
		said = "DOWN %d %s" % [maxi(1, bands), "LEVEL." if maxi(1, bands) == 1 else "LEVELS."]
	if hurt > 0:
		said += (" - " if not said.is_empty() else "") + "%dM" % (fell_mm / 1000)
		if soft:
			said += " INTO WATER"
		said += " - %d HURT" % hurt
		if steel != null and steel.hp > 1:
			steel.hp = maxi(1, steel.hp - hurt)   # the brawl floor: a fall doesn't finish you, yet
		Sound.play("ThudHeavy", 0.8)
	elif fell_mm > int(rule[Rule.FREE_FALL_MM]):
		Sound.play("ThudMedium", 0.6)
	var run := false
	var rose := ""
	if not verb.is_empty():
		if sheet != null:
			rose = sheet.use(SKILL, 2 if _tiles > 1 else 1)   # every climb, leap and fall is the craft it takes
		run = _roof_run(p)
	if steel != null:
		if not said.is_empty() and (verb != "leap" or hurt > 0):   # the leap said itself going up
			steel.say(said, 2.6 if hurt > 0 else 1.4)
		if not rose.is_empty():
			steel.say_later([rose], 2.8)
	var m := String(last.get("move", "")) if not verb.is_empty() else "fall"
	last = {"move": m, "said": said, "hurt": hurt, "fell_mm": fell_mm, "roof_run": run, "refused": Move.DONE,
			"soft": soft, "at": p}


## The roof under `p`, or {}.
func roof_at(p: Vector3) -> Dictionary:
	for r: Variant in roofs:
		if not (r is Dictionary):
			continue
		var b: Array = r.get("box", [])
		var y: Array = r.get("y", [-1.0e9, 1.0e9])
		if b.size() == 4 and p.x >= float(b[0]) and p.x <= float(b[2]) and p.z >= float(b[1]) and p.z <= float(b[3]) \
				and p.y >= float(y[0]) - 0.6 and p.y <= float(y[1]) + 0.6:
			return r
	return {}


## A ROOF RUN IS AN ARRIVAL, not a step: the first time you're up on a roof higher than you've
## stood on one in this cell. Nobody looks up, so nobody sees it.
func _roof_run(p: Vector3) -> bool:
	if roof_at(p).is_empty():
		return false
	var mm := int(round(p.y * 1000.0))
	if highest.has(cell) and mm <= int(highest[cell]) + 300:
		return false
	highest[cell] = mm
	if crimes != null:
		crimes.note(Crimes.Act.ROOF_RUN, false)
		if standing != null:
			standing.add(ROOFS, crimes.rule[Crimes.Rule.STANDING_ROOF_RUN])
	return true
