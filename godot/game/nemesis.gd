class_name Nemesis
extends Node
## Anybody can be hit, and somebody who puts you down remembers it. The old build's brawl and its
## NemesisBook, for a cell: the rules are the sim's (native/godot/gdext_nemesis.cpp, over
## sim/brawl_roster and sim/nemesis -- the same functions the Gull's Tavern asks), the bodies and
## the clock are here and in game/steel.gd.
##
## What it does, the way the old build had it:
##   - a blow on somebody who isn't out for you: in a taproom they're in it with you (brawl.join);
##     on the street a sailor, a cutpurse or the Watch swings back, a shopkeeper or one of the
##     Flame's people cowers, and everybody else breaks and runs (street.routed)
##   - you mean to subdue till your first hard swing; steel out, somebody meaning to kill, or a
##     bloodied fighter with harm meant makes it lethal (classifyFight), and the crowd near you
##     stands back (crowd.flee). Under brawl rules a man put down gets up in six seconds at a
##     quarter; under lethal rules he's dead, and if anybody saw it that's murder on your ledger
##   - the house's door: one warning (house.warning), the rope the Watch's weight gives you, then
##     the bouncer walks you out (house.eject) and you're barred five minutes
##   - put down by somebody with a name: he rises on it (a rung on his guild's ladder, a house of
##     his own at two, the ground at three), takes a quarter of your purse, says something over
##     you, and you wake on the Tarwalk outside the Gull three hours on (game/rest.gd)
##   - and after, he has a topic: what he wants now
##
## Three parts of the save: "nemesis" (the book and the door), and "bodies" (who's dead where).

const PART := "nemesis"
const BODIES := "bodies"
const HOUSES := ["gilded_gull"]   # the taprooms with a door to be shown: everybody struck is in it
const BOUNCER := "Bouncer"
const BARKS := ["barks/barks.json", "barks/combat_barks.json", "barks/house_barks.json",
		"barks/nemesis_barks.json", "barks/street_barks.json"]
const MORE := ["barks/street_barks_more.json"]   # a key one of these has takes the table's place whole
## The trade a man of each job family has, as the old Gull roster gave it: what founds his house.
const TRADES := {"serf": "fieldcraft", "maritime": "seacraft", "trade": "streetwise", "clergy": "channeling",
		"wastrel": "skyrunning", "villain": "streetwise", "watch": "kit_keeping"}
const SILENT := "THEY SAY NOTHING. THEY DO NOT HAVE TO."
const RIVAL := "rival"
const RIVAL_TITLE := "What they want now"

enum Answer { FLEE, FIGHT_BACK, COWER }
enum Door { WELCOME, BEING_WARNED, WARNED, BEING_EJECTED, BARRED }   # tavern.hpp's Standing
enum Offence { BRAWLED, STOLE, REFUSED_TO_LEAVE }
enum BrawlRule { FLOOR_S, STAND_HP, FIGHT_S, SIGHT_TILES, BACK_RADIUS, BACK_TILES, WARN_Q8, GRACE_S,
		BARRED_S, SHOVE_Q8, BLACKOUT_H, SUB_ONE }

static var here: Nemesis

var sim: Object
var steel: Steel
var scene: Node                  # the cell, for its people, its doors and its clock
var cell := ""
var house := false
var ward: Ward
var trade: Trade
var standing: Standing
var talk: Talk
var rule := PackedInt32Array()
var said := ""                   # the last thing anybody here said, for a check
var _barks: Dictionary = {}      # key -> rows
var _people: Array = []
var _in: Array = []              # who's in the brawl with you, their steel records
var _image: Array = []           # the book, kept for when there's no sim
var _door_kept: Array = []
var _bodies: Dictionary = {}     # cell -> {i: [twelve numbers, the transform]}
var _next := 0.0
var _responder := -1             # the bouncer answering the door, by place in the cell's list
var _shoved := false


## Into a cell, after the steel and the standings: the book loaded, the parts asked for, everybody
## who isn't a foe handed to the steel in case you go for them. Null if the sim hasn't the calls.
static func open(cell_scene: Node, st: Steel, people: Array, key: String, w: Ward = null, tr: Trade = null,
		sd: Standing = null, tk: Talk = null) -> Nemesis:
	if st == null or st.sim == null or not st.sim.has_method("nemesis_load"):
		return null
	var n := Nemesis.new()
	n.name = "Nemesis"
	n.sim = st.sim
	n.steel = st
	n.scene = cell_scene
	n.cell = key
	n.house = HOUSES.has(key)
	n.ward = w
	n.trade = tr
	n.standing = sd
	n.talk = tk
	n.rule = st.sim.call("brawl_rules")
	n.sim.call("nemesis_load", Sheet.content_dir().to_utf8_buffer())
	n._read_barks()
	st.nemesis = n
	st.add_child(n)
	here = n
	Saves.part(PART, n.keep, n.take)
	Saves.part(BODIES, n.keep_bodies, n.take_bodies)
	n._hand_over(people)
	n._arrived()
	Talk.provide(n)
	Hooks.on.crime.connect(n._on_crime)
	return n


func _read_barks() -> void:
	for file: String in BARKS + MORE:
		var doc: Variant = JSON.parse_string(FileAccess.get_file_as_string(Talk.raws().path_join(file)))
		if not doc is Dictionary:
			continue
		for t: Dictionary in doc.get("tables", []):
			var k := String(t.get("key", ""))
			if not _barks.has(k) or MORE.has(file):   # the first file to carry a key wins, but for a _more
				_barks[k] = t.get("rows", [])


## The first of `chain` that has rows, row `index` round the table (BarkTables::line). "" for none.
func line(chain: Array, index: int) -> String:
	for k: String in chain:
		var rows: Array = _barks.get(k, [])
		if not rows.is_empty():
			return String(rows[posmod(index, rows.size())])
	return ""


func _hand_over(people: Array) -> void:
	_people = people
	var dead: Dictionary = _bodies.get(cell, {})
	for i in people.size():
		var p: Dictionary = people[i]
		var tags: Dictionary = p["tags"]
		if not steel.foe_of(i).is_empty() or not (tags.has("job") or tags.has("call")):
			continue
		var pro := String(tags.get("call", "")) == BOUNCER or String(tags.get("job", "")).begins_with("watch")
		steel.add_folk(i, p["node"], p.get("ap"), String(tags.get("call", "somebody")), tags, String(p.get("clip", "idle")), pro)
		if dead.has(str(i)):
			steel.lay_dead(i, _xform(dead[str(i)]))


## Through the door: warned and gone is welcome again, and being thrown out and outside is barred.
func _arrived() -> void:
	var d: PackedInt32Array = sim.call("door")
	if d[0] == Door.WARNED:
		sim.call("door_tick", now(), 0, int(sim.call("door_grace")))
	elif d[0] == Door.BEING_EJECTED and not house:
		sim.call("door_out", now())
		_kept_door()
	elif d[0] == Door.BARRED:
		sim.call("door_tick", now(), 1, 0)


## The run's clock in seconds: the steel's steps, every cell together, the hours slept included.
func now() -> int:
	return int(steel.craft.now / 60) if steel != null and steel.craft != null else int(Time.get_ticks_msec() / 1000)


# ---------------------------------------------------------------- who they are
## A stable number for somebody: the book's address for them. Their name's the key.
func actor_of(f: Dictionary) -> int:
	return absi(hash("%s/%d" % [cell, int(f["i"])])) % 900000 + 1000


## The name the book keeps them under: theirs if they have one, the cell's name for them if not.
## Two with the same call in a ward don't share a record.
func name_of(f: Dictionary) -> String:
	var tags: Dictionary = f.get("tags", {})
	var who := String(tags.get("name", ""))
	if who.is_empty() and talk != null and talk.notables.has(String(tags.get("who", ""))):
		who = String(talk.notables[String(tags["who"])].get("name", ""))
	if who.is_empty():
		who = String(tags.get("call", "Somebody"))
		var other := int(sim.call("nemesis_named", who.to_utf8_buffer()))
		if other >= 0 and other != actor_of(f):
			who = "%s of %s" % [who, steel.where.capitalize()]
	return who


## [answer, intent, ward type]: what a body with their job does when it's hit.
func answer_of(f: Dictionary) -> PackedInt32Array:
	var tags: Dictionary = f.get("tags", {})
	return sim.call("brawl_struck", String(tags.get("job", "")).to_utf8_buffer(),
			1 if String(tags.get("call", "")) == BOUNCER else 0)


func _bloodied(hp: int, most: int) -> bool:
	return hp * 4 <= most


# ---------------------------------------------------------------- the blow
## You swung at one of them. Your first hard swing means harm (intent-by-verb); in a house the door
## hears of it whether it lands or not, and whoever you swung at is in it with you.
func swung_at(f: Dictionary, hard: bool) -> void:
	if hard:
		steel.intent = maxi(steel.intent, 1)
	var a := answer_of(f)
	f["intent"] = a[1]
	var rival: PackedInt32Array = sim.call("nemesis_rival", actor_of(f))
	if rival.size() >= 9:   # what he brings to the rematch (armRivals)
		f["weapon"] = rival[6]
		f["intent"] = rival[7]
	if Tenant.wanted_alive(String((f.get("tags", {}) as Dictionary).get("who", ""))):
		f["intent"] = 0   # the Mission's quarry: he's to be carried in, so he never makes it a killing fight
	if house:
		sim.call("door_offence", Offence.BRAWLED)
		_join(f)
	elif a[0] == Answer.FIGHT_BACK:
		_join(f)
	classify()


func _join(f: Dictionary) -> void:
	if int(sim.call("brawl_join", actor_of(f))) == 1:
		_in.append(f)
		if house and String(f["tags"].get("call", "")) != BOUNCER:
			_say(f, line(["brawl.join"], steel.tick % 1024 + actor_of(f)))


## What the blow did. Down is the floor under brawl rules and dead under lethal ones (a crowned
## Evictor blow puts a man out, never open). Standing, they answer it the way their job does.
func struck(f: Dictionary, landed: bool, downed: bool, crowned: bool) -> void:
	if downed:
		var killed := steel.lethal and not crowned
		sim.call("nemesis_victory", actor_of(f))   # the grudge comes off; what he built stays
		if killed:
			var seen := witnesses(f)
			steel.kill(f)
			_bodies[cell] = _bodies.get(cell, {})
			_bodies[cell][str(int(f["i"]))] = _numbers((f["node"] as Node3D).global_transform)
			if seen > 0 and Crimes.here != null:
				Crimes.here.murder(seen)
				Justice.slain = str(f["call"])   # the name the bench reads off the paper
				Justice.slain_on_street = not house
			steel._tell("%s is dead, %d saw it" % [f["call"], seen])
		else:
			steel.floor_them(f)
		left(f)
		return
	if not landed and not house:
		return   # a whiff on the street is nothing to anybody
	var a := answer_of(f)
	if house or int(sim.call("brawl_in", actor_of(f))) == 1:
		steel.fight(f, -1 if house else rule[BrawlRule.FIGHT_S] * 60)
	elif a[0] == Answer.COWER:
		steel.cower(f)
	else:
		steel.run_from(f)
		_say(f, line(["street.routed", "crowd.flee"], steel.tick % 1024 + actor_of(f)))
	classify()


## Everybody in it, as classifyFight reads them: you first. Its edge into lethal is when the crowd
## near you stands back; nobody left in it and it's over, and your hand means subdue again.
func classify() -> int:
	var bytes := PackedByteArray()
	bytes.append(_fighter(steel.weapon, steel.intent, _bloodied(steel.hp, steel.hp_max)))
	var still: Array = []
	for f: Dictionary in _in:
		if f["dead"] or int(f["floored"]) > 0:
			continue
		still.append(f)
		bytes.append(_fighter(int(f["weapon"]), int(f["intent"]), _bloodied(int(f["hp"]), int(f["hp_max"]))))
	_in = still
	if _in.is_empty():
		_over()
		return 0
	var c := int(sim.call("brawl_class", bytes))
	steel.lethal = c == 1
	if int(sim.call("brawl_lethal", c)) == 1:
		_stand_back()
	return c


func _fighter(weapon: int, intent: int, bloodied: bool) -> int:
	return (weapon & 7) | ((intent & 3) << 3) | (32 if bloodied else 0)


func _over() -> void:
	sim.call("brawl_clear")
	steel.lethal = false
	steel.intent = 0


## Out of it: floored, dead, run off, or the street's clock ran out on him.
func left(f: Dictionary) -> void:
	sim.call("brawl_leave", actor_of(f))
	_in.erase(f)
	classify()


## Once steel's out: bloodied, not a professional, not meaning to kill -- they break and run.
func routs(f: Dictionary) -> bool:
	return int(sim.call("brawl_routs", 1 if bool(f["pro"]) else 0, int(f["intent"]), int(f["hp"]), int(f["hp_max"]))) == 1


## The edge into lethal: everybody near you who isn't in it and isn't a professional steps
## directly away, two tiles, and the first of them says so.
func _stand_back() -> void:
	var me := steel._player.global_position
	var spoken := false
	for i: int in steel.folk:
		var f := steel.foe_of(i)
		var who: Node3D = steel.folk[i]["node"]
		if not is_instance_valid(who) or not who.is_visible_in_tree() or bool(steel.folk[i]["pro"]):
			continue
		if not f.is_empty() and (f["dead"] or f["awake"] or int(f["floored"]) > 0 or _in.has(f)):
			continue
		var off := who.global_position - me
		if Vector2(off.x, off.z).length() > rule[BrawlRule.BACK_RADIUS] * steel.tile:
			continue
		var way: PackedInt32Array = sim.call("brawl_away", int(roundf(off.x * 100.0)), int(roundf(off.z * 100.0)))
		var to := who.global_position + Vector3(way[0], 0.0, way[1]).normalized() * rule[BrawlRule.BACK_TILES] * steel.tile
		f = steel.enlist(i)
		steel.stand_back(f, to)
		if not spoken:
			spoken = true
			_say(f, line(["crowd.flee"], steel.tick % 1024 + actor_of(f)))


## Who saw it: everybody up and about within the Watch's sight of the body, with a line to it.
func witnesses(dead: Dictionary) -> int:
	var at: Vector3 = (dead["node"] as Node3D).global_position
	var n := 0
	for i: int in steel.folk:
		if i == int(dead["i"]):
			continue
		var who: Node3D = steel.folk[i]["node"]
		var f := steel.foe_of(i)
		if not is_instance_valid(who) or not who.is_visible_in_tree():
			continue
		if not f.is_empty() and (f["dead"] or int(f["floored"]) > 0):
			continue
		if who.global_position.distance_to(at) > rule[BrawlRule.SIGHT_TILES] * steel.tile:
			continue
		if steel.map != null:
			var a := SimMap.square_at(steel.map, who.global_position)
			var b := SimMap.square_at(steel.map, at)
			if int(sim.call("sight_line", a.x, a.y, a.z, b.x, b.y, b.z)) != 1:
				continue
		n += 1
	return n


func _say(f: Dictionary, words: String) -> void:
	if words.is_empty():
		return
	said = "%s: %s" % [name_of(f), words]
	steel.say(said, 3.2)


# ---------------------------------------------------------------- put down
## One of them put you down. He rises on it (NemesisBook::recordDefeat), takes his quarter of your
## purse, and the plate says it: the epitaph if steel was out, what it made him if not.
func put_down(f: Dictionary) -> Array:
	var who := name_of(f)
	var tags: Dictionary = f.get("tags", {})
	var job := String(tags.get("job", ""))
	var family := job.get_slice(".", 0)
	var day := int((scene.get("_run") as Dictionary).get("day", 0)) if scene != null and scene.get("_run") is Dictionary else 0
	var r: PackedInt32Array = sim.call("nemesis_defeat", who.to_utf8_buffer(), job.to_utf8_buffer(),
			String(TRADES.get(family, "")).to_utf8_buffer(), actor_of(f), day)
	var lethal := steel.lethal
	if house:
		sim.call("door_floored")
	for g: Dictionary in _in.duplicate():
		steel.calm(g)
	_over()
	if r.size() < 10:
		return ["PUT DOWN IN %s." % steel.where, "BY %s. BY %s." % [String(f["call"]).to_upper(), Steel.BY[int(f["weapon"])]]]
	var taken := r[7]
	if taken > 0 and ward != null:
		ward.pay(Ward.key_of(cell, tags), taken)
	if trade != null:
		trade.coin = int(sim.call("purse", 0))
	var key := _text("nemesis_said", [4])
	var rise := _text("nemesis_said", [5])
	var taunt := line([key, "nemesis.taunt"], actor_of(f) + r[1])
	steel.beaten_by = {"who": who, "wins": r[1], "rank": r[2], "title": _title(r[8], r[2]), "founded": r[4] == 1,
			"coin": taken, "line": rise.to_upper(), "taunt": ("%s: %s" % [who, taunt]) if not taunt.is_empty() else "",
			"lethal": lethal}
	_kept_door()
	print("nemesis: %s -- %s, took %d" % [rise, taunt, taken])
	if lethal:
		return ["PUT DOWN IN %s." % steel.where, "BY %s. BY %s." % [who.to_upper(), Steel.BY[clampi(int(f["weapon"]), 0, 4)]]]
	return [rise.to_upper(), ""]


func _text(method: String, args: Array) -> String:
	var codes: PackedInt32Array = sim.callv(method, args)
	var b := PackedByteArray()
	for c in codes:
		b.append(c)
	return b.get_string_from_utf8()


## The rung's title on his guild's ladder, the way the sheet reads yours (Standing.row): the
## ladder's ranks, one up from nothing. The sim's own if there's no sheet.
func _title(faction: int, rank: int) -> String:
	if standing != null and faction >= 0 and faction < standing.ids().size():
		var ranks: Array = standing._ladder.get(String(standing.ids()[faction]), {}).get("ranks", [])
		if rank >= 1 and rank <= ranks.size():
			return String(ranks[rank - 1].get("title", ""))
	return ""


# ---------------------------------------------------------------- the door
func _physics_process(delta: float) -> void:
	if not house or steel == null or steel._player == null:
		return
	_next -= delta
	if _next <= 0.0:
		_next = 0.25
		_door_step()
	if _shoved:
		_shove(delta)


func _door_step() -> void:
	var d: PackedInt32Array = sim.call("door_tick", now(), 1, int(sim.call("door_grace")))
	var at := d[0]
	if at == Door.WELCOME or at == Door.BARRED or steel.down:
		_responder = -1
		_shoved = false
		return
	var f := _bouncer()
	if f.is_empty():
		return
	var me := steel._player.global_position
	var who: Node3D = f["node"]
	var dist := Vector2(who.global_position.x - me.x, who.global_position.z - me.z).length()
	if steel.lethal and not _in.has(f):   # a bouncer doesn't walk into steel: he holds the door
		var door := _door_spot()
		if door != Vector3.INF:
			steel.stand_back(f, door + Vector3(0, 0, 1.0))
		return
	match at:
		Door.BEING_WARNED:
			var warn := rule[BrawlRule.WARN_Q8] / 256.0 * steel.tile
			if dist > warn:
				steel.stand_back(f, me + (who.global_position - me).normalized() * warn * 0.8)
			else:
				var n := (sim.call("door_warn", now()) as PackedInt32Array)[5]
				if n > 0:
					_say(f, line(["house.warning"], n))
		Door.WARNED:
			pass   # he's said it; he watches you finish
		Door.BEING_EJECTED:
			if dist > steel.reach:
				steel.stand_back(f, me)
			elif not _shoved:
				_shoved = true
				_say(f, line(["house.eject"], int(sim.call("door")[3]) + actor_of(f)))


## The nearest bouncer who's on and up, by place in the cell's list; the one already answering if
## he still can.
func _bouncer() -> Dictionary:
	var best := -1
	var best_d := INF
	for i: int in steel.folk:
		if String(steel.folk[i]["tags"].get("call", "")) != BOUNCER:
			continue
		var who: Node3D = steel.folk[i]["node"]
		if not is_instance_valid(who) or not who.is_visible_in_tree():
			continue
		var f := steel.foe_of(i)
		if not f.is_empty() and (f["dead"] or int(f["floored"]) > 0):
			continue
		if i == _responder:
			best = i
			break
		var d := who.global_position.distance_to(steel._player.global_position)
		if d < best_d:
			best = i
			best_d = d
	_responder = best
	return steel.enlist(best) if best >= 0 else {}


## The way out to the street, as the cell has it: its door's index and where it stands.
func _street_door() -> int:
	var doors: Variant = scene.get("_doors") if scene != null else null
	if not doors is Array:
		return -1
	for k in (doors as Array).size():
		var d: Dictionary = doors[k]
		if String(d.get("name", "")) == "street":
			return k
	return -1


func _door_spot() -> Vector3:
	var k := _street_door()
	if k < 0:
		return Vector3.INF
	var n: Variant = (scene.get("_doors") as Array)[k].get("node")
	return (n as Node3D).global_position if n is Node3D else Vector3.INF


## Hands on you and walking you to the door (kEjectionShove's honest equivalent: a push you can't
## outwalk), and through it.
func _shove(delta: float) -> void:
	var door := _door_spot()
	if door == Vector3.INF:
		_shoved = false
		return
	var p := steel._player
	var to := door - p.global_position
	to.y = 0.0
	if to.length() < 1.1:
		_shoved = false
		print("nemesis: thrown out of %s" % cell)
		_kept_door()
		scene.call("_go_through", _street_door())
		return
	p.global_position += to.normalized() * minf(to.length(), 2.6 * delta)


## The house hears of a lift it saw.
func _on_crime(act: int, witnessed: bool, _heat: int) -> void:
	if house and witnessed and act == Crimes.Act.LIFT:
		sim.call("door_offence", Offence.STOLE)


## What a counter says to somebody the house has thrown out (the old Tavern's counterRefusal).
const PUT_OUT := "You have been put out of this house."


## Whether this house won't serve you: barred, for the next while.
static func barred() -> bool:
	return here != null and here.house and int((here.sim.call("door") as PackedInt32Array)[0]) == Door.BARRED


# ---------------------------------------------------------------- the talk (Talk.provide)
func _rival_of(tags: Dictionary) -> PackedInt32Array:
	for i: int in steel.folk:
		if is_same(steel.folk[i]["tags"], tags):
			return sim.call("nemesis_rival", absi(hash("%s/%d" % [cell, i])) % 900000 + 1000)
	return PackedInt32Array()


func topics_for(tags: Dictionary) -> Array:
	var r := _rival_of(tags)
	return [RIVAL] if r.size() >= 9 and r[0] > 0 else []


func title_of(_topic: String, _tags: Dictionary) -> String:
	return RIVAL_TITLE


## Out of the owner's own tables, and which one goes by what he's become since: a house of his
## own, a second time, or just the once.
func answer(_topic: String, tags: Dictionary) -> Variant:
	var r := _rival_of(tags)
	if r.size() < 9:
		return SILENT
	var chain: Array = []
	if r[5] >= 0:
		chain.append("nemesis.topic.house")
	if r[0] > 1:
		chain.append("nemesis.topic.again")
	chain.append("nemesis.topic")
	var said_back := line(chain, r[0])
	return said_back if not said_back.is_empty() else SILENT


func is_new(_topic: String, _tags: Dictionary) -> bool:
	return true


# ---------------------------------------------------------------- kept
func keep() -> Dictionary:
	if sim != null:
		_image = Array(sim.call("nemesis_keep"))
		_door_kept = Array(sim.call("door_keep"))
	return {"book": _image.duplicate(), "door": _door_kept.duplicate()}


func _kept_door() -> void:
	_door_kept = Array(sim.call("door_keep"))


func take(d: Variant) -> void:
	if not d is Dictionary:
		return
	_image = (d as Dictionary).get("book", []) if (d as Dictionary).get("book") is Array else []
	_door_kept = (d as Dictionary).get("door", []) if (d as Dictionary).get("door") is Array else []
	if sim == null:
		return
	if not _image.is_empty():
		var b := PackedByteArray()
		for v in _image:
			b.append(int(v))
		sim.call("nemesis_take", b)
	if _door_kept.size() == 6:
		sim.callv("door_take", _door_kept.map(func(v: Variant) -> int: return int(v)))


func keep_bodies() -> Dictionary:
	return _bodies.duplicate(true)


func take_bodies(d: Variant) -> void:
	_bodies = (d as Dictionary).duplicate(true) if d is Dictionary else {}


static func _numbers(t: Transform3D) -> Array:
	return [t.basis.x.x, t.basis.x.y, t.basis.x.z, t.basis.y.x, t.basis.y.y, t.basis.y.z,
			t.basis.z.x, t.basis.z.y, t.basis.z.z, t.origin.x, t.origin.y, t.origin.z]


static func _xform(a: Variant) -> Transform3D:
	if not a is Array or (a as Array).size() != 12:
		return Transform3D()
	var v: Array = a
	return Transform3D(Basis(Vector3(v[0], v[1], v[2]), Vector3(v[3], v[4], v[5]), Vector3(v[6], v[7], v[8])),
			Vector3(v[9], v[10], v[11]))
