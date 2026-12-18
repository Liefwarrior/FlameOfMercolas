class_name Street
extends CanvasLayer
## What the street does about who you look like, and about a blade in your hand.
##
## Four things, and every one of them is the old build's rule (ward_actors.cpp, session_step.cpp,
## session_r3_play.cpp, street_voice.cpp), played by the people this cell stood on the ground:
##
##   THE WATCH AND A RAISED BLADE. Out of doors, a watchman who can see you with an edged thing up
##   tells you to put it away and walks over. You get the grace the sim gives (six seconds). Still
##   up at the end of it and it goes down against whoever you look like. The Watch's own coat
##   isn't told.
##
##   A FACE THAT DOES WHAT IT WOULDN'T. With a face on and a blade held up in front of people, the
##   sim judges it (game/ring.gd): a watchman's coat carries steel, a priest's white doesn't. If
##   it doesn't, the face is gone and somebody says so.
##
##   ROOM FOR A FACE. A face the street parts for gets room: whoever's in your road steps out of
##   it, and for a priest they turn round. One of them says something, now and again.
##
##   WHAT THE WATCH HAS HEARD. A watchman you walk up to in front of says so, if there's word out
##   on whoever you look like, or paper. That's the ring's whole use: it isn't your name he reads.
##
## And the rest of what the old street said unasked -- a line in passing, a pair talking between
## themselves, somebody who saw you hit a man -- is game/voices.gd, said through here.
##
## WHO CAN SEE YOU is the sim's, not the cell's physics. Every look, everybody's square on the
## sim's own map (game/sim_map.gd, the one the cell bakes) and which way they face goes over the
## bridge, with yours, and the sim says who's got a line to you, how far off they are in squares and
## whether you're in front of them (native/godot/gdext_sight.cpp: look, notice_by; the line is
## sim/sight.hpp's). What's done here with it -- who walks over, who steps aside, who turns their
## head -- is the cell's to draw, and it can use what it likes for that.
##
## The numbers that are the sim's come across the bridge with the ring (Ring.Rule). The ones
## below were the old client's own and are kept the same. The lines are all out of
## content/raws/barks, a row to a mouth.

const ROOF := "skyrunning"  # social.hpp's kRoofSkill: the sneak, the roofs, the takedown
const HANDS := "cracksmanship"   # social.hpp's kThieverySkill: what the fingers do once they're there
const FELT_AFTER := 7.0      # how long before somebody you've lifted from finds out
const LETHAL := 4            # brawl.hpp's kFirstLethalWeapon, edged. A cudgel's nobody's business
const SLIP_AFTER := 1.5      # a face holds a bare blade this long before it's judged (90 steps)
const DEFER_EVERY := 15.0    # one "after you" in this many seconds
const SAY_TILES := 2.5       # "the nearest body within two tiles", as metres between two people stood on them
const UNMASK_TILES := 6.5    # and how far off somebody can be and still be the one who says the face went
const WATCH_ROW := 5.0       # the Watch's remarks: the row's free again after this long,
const WATCH_MOUTH := 20.0    # and the one watchman after this
const HEAT_NOTICED := 24     # what has to be on a name before a watchman mentions it (kWatchHeatNoticedAt)
const ROAD := 1.5            # tiles: nearer than this and you're in each other's road
const REVERE := 3.0          # tiles: a priest's face turns people round from this far
const ASIDE := 0.8           # metres somebody steps out of your road
const PACE := 1.9            # a watchman coming over, metres a second
const AMBER := Color("e0a458")
const PAPER := Color("eadfc4")
const INK := Color("0d0a08")

var ring: Ring
var steel: Steel
var sheet: Sheet             # your SKYRUNNING, which is the sneak
var crouched := false        # how you're carrying yourself, told by the cell
var noise := 0               # what your feet are doing to the air this moment, 0..100, told by the cell
var light_on: Callable       # the cell's: the light on you, 0..100, the sky and the lamps
var woman := false           # who you are: a line that calls you "he" isn't said to a woman
var voices: Voices           # the lines nobody asked for, and their clocks
var namer: Callable          # tags -> what to call them
var tile := 0.9
var map: SimMap              # the cell as the sim reads it, for whose square is whose. Null till it's baked
var tell := false            # print what the street does
## The Subtitles and Subtitle size settings: what's said here written under it or not, and in
## bigger letters. Off, it's still said (the drive and the log hear it), just not written up.
var subtitles := true
var big := false:
	set(on):
		big = on
		_size_lines()
## A page is up: what's said isn't written up over it, it goes on being said and the log hears it.
var hushed := false:
	set(on):
		hushed = on
		if _said_box != null:
			_said_box.visible = not on and not get_tree().paused
			_corner.visible = not on
var now := 0.0
var said := ""               # the last thing anybody said, for the drive to read
var justice: Justice         # the law: the Watch on paper, the bench, the rope (game/justice.gd)

var _people: Array = []
var _player: CharacterBody3D
var _sight: Array = []       # who can see you, by their place in the cell's list, nearest first
var _far: Dictionary = {}    # i -> how far off, in 256ths of a square, as the sim had it at the look
var _front: Dictionary = {}  # i -> whether you were in front of them
var _seer := 0               # Ring.Seer: whether one of them is a priest
var _sweep := 0.0
var _bare_t := 0.0           # how long the blade's been up without a break
var _bare_at := -10.0        # when it was last up
var _up_at := -10.0          # when your hands were last up with anything in them, or nothing
var _judge_at := 0.0
var _closing: Dictionary = {}   # the watchman who's on you: {i, by, until, told, back, home, yaw, lost, since}
var _room: Dictionary = {}      # i -> {home, yaw, goal, aside}: whoever's giving you room
var _defer_at := 0.0
var _watch_row := 0.0
var _mouth: Dictionary = {}     # i -> when he'll next have something to say
var _queue: Array = []          # [when, i, text]
var _name: Label
var _words: Label
var _words_t := 0.0
var _ambient := false        # what's up now is chatter, and something said to you can go over it
var _event_at := -100.0      # when something was last said to you that wasn't chatter
var _outside := true
var room := ""               # indoors, the sort of room off the short list ("shop", "bunkhouse"...); "" is a taproom or a hall
var _was_at: Dictionary = {}    # i -> where they were at the last look
var _still: Dictionary = {}     # i -> stood still since it
var _reach := -1   # the sim's kWitnessReachTiles, once asked
var _hp_seen: Dictionary = {}   # a foe's id -> [health, down] at the last look
var _seen: Array = []           # what was last done in front of people: [when, deed, who to, their i]
var _he: RegEx
var _as: Label
var _said_box: Plate
var _corner: Control         # the face you're wearing, over the bars
var _law: Dictionary = {}       # i -> [home, yaw]: a watchman the law has walking at you


func _ready() -> void:
	layer = 6
	process_mode = Node.PROCESS_MODE_ALWAYS   # so what's said comes down under a page that stops the world
	var serif := TalkPanel.face()
	# who said it over what they said, on a plate sat above the prompt: a line that breaks in two
	# pushes the name up, not the words down onto the prompt
	_said_box = Plate.new()
	add_child(_said_box)
	_name = _label(serif, 18, AMBER)
	_words = _label(serif, 25, PAPER)
	_as = Label.new()
	_as.add_theme_font_override("font", serif)
	_as.add_theme_font_size_override("font_size", 17)
	_as.add_theme_color_override("font_color", PAPER)
	_as.add_theme_color_override("font_outline_color", INK)
	_as.add_theme_constant_override("outline_size", 6)
	_as.visible = false
	var corner := Control.new()   # over the two bars, and over the ember's line when that's there
	_corner = corner
	corner.set_anchors_preset(Control.PRESET_BOTTOM_LEFT)
	corner.position = Vector2(41, -108)
	corner.mouse_filter = Control.MOUSE_FILTER_IGNORE
	add_child(corner)
	corner.add_child(_as)
	_size_lines()
	justice = Justice.new()
	justice.street = self
	add_child(justice)


## The line's two labels, small or large. Large is the steel's own news size and up, and a long
## line breaks onto a second one, down toward the bars and never onto them.
func _size_lines() -> void:
	if _name == null:
		return
	_name.add_theme_font_size_override("font_size", 22 if big else 18)
	_words.add_theme_font_size_override("font_size", 32 if big else 25)
	_words.autowrap_mode = TextServer.AUTOWRAP_WORD_SMART   # a long one breaks rather than run off the glass
	_place_said()


## The plate up from just over the prompt's plate, no wider than the glass less the corners either side.
func _place_said() -> void:
	var glass := get_viewport().get_visible_rect().size if is_inside_tree() else Vector2(1920, 1080)
	_said_box.most = maxf(400.0, glass.x - 660.0)
	_said_box.pin(0.5, 1.0, Vector2(0, TalkPanel.PROMPT_FOOT - 80.0), Control.GROW_DIRECTION_BOTH, Control.GROW_DIRECTION_BEGIN)


func _label(_font: Font, size: int, colour: Color) -> Label:
	var l := _said_box.line(size, colour, false, true)
	l.visible = false
	return l


## Whether the street has somebody for the moment: the cell leaves them be till it lets them go.
func has(i: int) -> bool:
	return _room.has(i) or (not _closing.is_empty() and int(_closing["i"]) == i) or _law.has(i)


## Turn the ring to a face (0 is your own) and put its line on the glass.
func turn(face: int) -> void:
	if ring == null:
		return
	var was := ring.up
	ring.put(face)
	if ring.up == was:
		return
	_tell("the ring is turned to %s" % (ring.name_of(ring.up) if ring.up != 0 else "your own face"))
	_defer_at = now + 4.0   # nobody says "after you" the moment it goes on
	if steel != null:
		steel.say(String(ring.row_of(ring.up).get("line", "")) if ring.up != 0 else Ring.DROPPED, 4.2)


# ---------------------------------------------------------------- one step
func step(delta: float, people: Array, player: CharacterBody3D, yaw: float, open_sky: bool, with: int) -> void:
	now += delta
	_people = people
	_player = player
	_outside = open_sky
	if ring == null or steel == null or player == null:
		return
	var up := not steel.down and (steel.state != Steel.IDLE or steel.guarding)
	var bare := up and steel.weapon >= LETHAL
	_bare_t = _bare_t + delta if bare else 0.0
	if bare:
		_bare_at = now
	if up:
		_up_at = now
	_sweep -= delta
	if _sweep <= 0.0:
		_sweep = 0.25
		_look()
		ring.cool(int(steel.craft.now / 60.0) if steel.craft != null else int(now))
		_who_moved()
		_saw_it()
		_voice()
	if ring.up != 0:
		_face_and_blade()
	if justice != null:
		if not justice.live() and justice.bind(ring.sim, ring.crimes):
			justice.scene = get_parent()
			justice.tell = tell
		justice.step(delta)
	if open_sky:
		_watch(delta)
		_remarks()
	_give_room(delta, yaw, with, open_sky)
	while not _queue.is_empty() and now >= float(_queue[0][0]):
		var next: Array = _queue.pop_front()
		_say(int(next[1]), String(next[2]))


func _process(delta: float) -> void:
	if _said_box != null:   # a page that stops the world stops this too, and was up first: under it, nothing
		_said_box.visible = not hushed and not get_tree().paused
	if _words_t > 0.0:
		_words_t -= delta
		if _words_t <= 0.0:
			_name.visible = false
			_words.visible = false
	if _as != null and ring != null:
		_as.visible = ring.up != 0
		if _as.visible:
			_as.text = "AS %s" % ring.name_of(ring.up)
			_as.position.y = -24.0 if steel != null and steel.ember == 1 else 0.0


# ---------------------------------------------------------------- who's looking
func _flat(a: Vector3, b: Vector3) -> float:
	return Vector2(a.x - b.x, a.z - b.z).length()


func _is_watch(i: int) -> bool:
	return String(_people[i]["tags"].get("job", "")) == "watch"


func _is_priest(i: int) -> bool:
	return String(_people[i]["tags"].get("call", "")).begins_with("Priest")


## Somebody who's a body on the street and nothing more to you: not a foe, not hidden.
func _a_body(i: int) -> bool:
	var who: Node3D = _people[i]["node"]
	return is_instance_valid(who) and who.visible and steel.foe_of(i).is_empty()


## The ones the street's manners are asked of: not the Watch and not a priest.
func _common(i: int) -> bool:
	return _a_body(i) and not _is_watch(i) and not _is_priest(i)


## Somebody's square and which way they face, and yours, put on the sim for it to look with.
func _put(i: int) -> void:
	_put_body(i)
	_put_you()


func _put_body(i: int) -> void:
	var who: Node3D = _people[i]["node"]
	var c := SimMap.square_at(map, who.global_position)
	ring.sim.call("body_put", i, c.x, c.y, c.z, SimMap.facing(who.rotation.y))


func _put_you() -> void:
	var c := SimMap.square_at(map, _player.global_position)
	ring.sim.call("player_put", c.x, c.y, c.z)


## Whether somebody has a line to you, by the sim, however far off they are.
func _sees(i: int) -> bool:
	if ring == null or ring.sim == null:
		return false
	_put(i)
	var v: PackedInt32Array = ring.sim.call("sighting", i)
	return v.size() >= 3 and v[0] == 1


## Who's got eyes on you: inside the Watch's own sight and nothing solid between, by the sim.
## Everybody who's a body on the street goes over with their square, and back comes who can see
## you, nearest first.
func _look() -> void:
	_sight.clear()
	_far.clear()
	_front.clear()
	_seer = Ring.Seer.STRANGER
	if ring.sim == null:
		return
	ring.sim.call("bodies_clear")
	for i in _people.size():
		if _a_body(i):
			_put_body(i)
	_put_you()
	var v: PackedInt32Array = ring.sim.call("look", ring.rule[Ring.Rule.SIGHT_TILES])
	for k in range(0, v.size() - 2, 3):
		var i := v[k]
		if i < 0 or i >= _people.size():
			continue
		_sight.append(i)
		_far[i] = v[k + 1]
		_front[i] = v[k + 2] == 1
		if _is_priest(i):
			_seer = Ring.Seer.PRIEST



## How far off somebody in sight was at the look, in squares.
func _off(i: int) -> float:
	return int(_far.get(i, 0)) / 256.0


## The nearest in sight within `tiles` squares: one of the street's common sort, or of the Watch.
func _nearest(tiles: float, common: bool) -> int:
	for i: int in _sight:
		if _off(i) > tiles:
			break
		if _common(i) if common else _is_watch(i):
			return i
	return -1


# ---------------------------------------------------------------- a face, and a blade
func _face_and_blade() -> void:
	if _bare_t < SLIP_AFTER or now < _judge_at:
		return
	_judge_at = now + 1.0
	if _sight.is_empty():
		return
	_judged(ring.act(Ring.Act.STEEL, 0, true, _seer))


## A wire in somebody else's lock (game/lock_panel.gd), with somebody to see it. Nobody looking,
## nothing. The Skyrunner's face carries it, any other comes off you for it, and your own name
## takes it bare (G2).
func picked() -> void:
	if ring == null or _sight.is_empty():
		return
	var eyes := made_out(_probe_noise())
	if eyes.is_empty():   # they were there and none of them made you out: that's the roofs' own lesson
		_tell("a wire in a lock, and none of the %d near made you out" % _sight.size())
		if sheet != null:
			var rose := sheet.use(ROOF)
			if not rose.is_empty() and steel != null:
				steel.say(rose, 2.5)
		return
	# NOBODY TELLS: the first in a day who'd put it against you keeps it to themselves
	if steel != null and steel.gifts != null and steel.gifts.take("eclipse"):
		_tell("%s saw the wire and won't say" % _id(_sight[0]))
		return
	var v := ring.act(Ring.Act.PICK, ring.rule[Ring.Rule.OFFENCE_HEAT], true, _seer)
	_tell("a wire in a lock, seen by %s: %d on %s now" % [_id(eyes[0]), int(v["heat"]),
			"you" if int(v["report"]) == Ring.Report.TRUE else ring.name_of(int(v["face"]))])
	_judged(v)


## A hand in somebody's coat (the people at `i`), the room's own lift (Tavern::liftFrom) played on
## the street: getting close unseen is your SKYRUNNING, what the fingers do is your CRACKSMANSHIP
## against their STREETWISE, and whether they had you moves that by a bounded amount (the sim's
## liftOutcome, across the bridge). Caught, they turn round on you and it goes down against
## whoever you look like. Not caught, you come away with some of the purse and the first small
## thing in there, and whoever else made you out at it says so.
## {caught, coin, item, seen, line, name}: `line` is the sim's own, for the glass, about `name`.
func lift(i: int, search: Search, key: String, trade: Trade) -> Dictionary:
	var out := {"caught": false, "coin": 0, "item": "", "seen": false, "line": ""}
	if ring == null or ring.sim == null or _player == null or i < 0 or i >= _people.size():
		return out
	var tags: Dictionary = _people[i]["tags"]
	var own := String(namer.call(tags)) if namer.is_valid() else "Somebody"
	out["name"] = own   # shouted here; the glass puts it back the way it's written when it cases the line
	var called := own.to_upper()
	if not search.liftable(key, trade):
		out["line"] = "%s HAS NOTHING ON THEM." % called
		return out
	# their own read on you, the way made_out() asks it, with them the only one asked: where
	# they're stood and which way they face goes to the sim, and it says how near, whether
	# there's a line and whether you're in front of them
	_put(i)
	var n := _notice(i, noise)
	if n.size() < 4:
		return out
	var craft := sheet.level(HANDS) if sheet != null else 0
	var r: PackedInt32Array = ring.sim.call("lift", craft, search.wits(tags), n[0], n[1], search.coin(key))
	# the approach is charged whether or not the hand was: you learn to move quietly by doing it
	var rose := sheet.use(ROOF) if sheet != null else ""
	var seer := Ring.Seer.PRIEST if _is_priest(i) else _seer
	if r[0] == 1:
		out["caught"] = true
		out["line"] = "%s %s" % [called, "WAS WATCHING YOUR HANDS." if n[3] == 1 else "FEELS THE HAND AND TURNS."]
		ring.crimes.victim = i   # they'll remember it (game/social.gd)
		var v := ring.act(Ring.Act.LIFT, ring.crimes.heat_of(Crimes.Act.LIFT), true, seer, Crimes.Act.LIFT)
		_tell("a hand in %s's coat, and caught: %d on %s now" % [_id(i), int(v["heat"]),
				"you" if int(v["report"]) == Ring.Report.TRUE else ring.name_of(int(v["face"]))])
		_judged(v)
		_say(i, ring.bark("lift.caught", _id(i), int(now)))
		return out
	# what a hand the ward has taken still manages (crime.hpp's takePercent: half, after the Hand)
	var hands := int(ring.crimes.state()[Crimes.State.TAKE_PERCENT]) if ring.crimes != null and ring.crimes.live() else 100
	var got := search.lift(key, r[1] * hands / 100, trade)
	out["coin"] = got["coin"]
	out["item"] = got["item"]
	if sheet != null:
		var more := sheet.use(HANDS)
		if rose.is_empty():
			rose = more
	# who else saw it: the one whose coat it was didn't, that's what not caught means
	var eyes := made_out(0).filter(func(e: int) -> bool: return e != i)
	if not eyes.is_empty() and steel != null and steel.gifts != null and steel.gifts.take("eclipse"):
		_tell("%s saw the hand and won't say" % _id(eyes[0]))
		eyes = []
	out["seen"] = not eyes.is_empty()
	ring.crimes.seers = eyes
	# a lift's the ledger's: its tally either way, and the old build's 8 on whoever it went down to
	var v := ring.act(Ring.Act.LIFT, ring.crimes.heat_of(Crimes.Act.LIFT) if out["seen"] else 0, out["seen"], seer,
			Crimes.Act.LIFT)
	if out["seen"]:
		_judged(v)
		_queue.append([now + 0.8, eyes[0], ring.bark("lift.seen", _id(eyes[0]), int(now), true)])
	else:
		_queue.append([now + FELT_AFTER, i, ring.bark("lift.felt", _id(i), int(now))])
	var what := "%dC" % int(got["coin"]) if int(got["coin"]) > 0 else ""
	if not String(got["item"]).is_empty():
		what = (what + " AND " if not what.is_empty() else "") + String(got["item"]).to_upper()
	out["line"] = "LIFTED %s OFF %s%s" % [what if not what.is_empty() else "NOTHING", called,
			", AND SEEN." if out["seen"] else "."]
	if not rose.is_empty() and steel != null:
		out["line"] += "  " + rose
	_tell("a hand in %s's coat: %s" % [_id(i), out["line"]])
	return out


## Of those with eyes on you, the ones who'd actually make you out doing something, nearest first.
## The sim's one rule (stealth.hpp's noticeOf): how near, whether you're in front of them, the
## light on you, the noise you're making, crouched or not, your SKYRUNNING, and whether looking's
## their job (the Watch). How near, the line and which way round are the sim's own, off the
## squares everybody's stood on now. `act` is the noise the thing itself makes, over what your feet are doing.
func made_out(act: int) -> Array:
	if ring == null or ring.sim == null or _player == null:
		return _sight.duplicate()
	var out: Array = []
	_put_you()   # where everybody is now, which can be a step on from the look
	for i: int in _sight:
		_put_body(i)
		var v := _notice(i, maxi(noise, act))
		if v.size() >= 4 and v[3] == 1:
			out.append(i)
	return out


## One body's read on you (notice_by), with the room's own arm's-reach clause on top
## (Tavern::noticeBy): inside kWitnessReachTiles nobody needs a sight line to feel a hand, so a
## wall square or a step of the beach between you and them doesn't blind them. The bridge's
## notice_by takes the line off the map as it is, so the close case goes back through the sim's
## notice() with the line handed in.
func _notice(i: int, din: int) -> PackedInt32Array:
	var lit := int(light_on.call()) if light_on.is_valid() else 0
	var sneak := sheet.level(ROOF) if sheet != null else 0
	var low := 1 if crouched else 0
	var alert := 1 if _is_watch(i) else 0
	var n: PackedInt32Array = ring.sim.call("notice_by", i, lit, din, sneak, low, alert)
	if n.size() < 7 or n[4] == 1:
		return n
	if _reach < 0:
		var r: PackedInt32Array = ring.sim.call("stealth_rules")
		_reach = r[6] if r.size() > 6 else 2
	if n[6] > _reach * 256:
		return n
	var v: PackedInt32Array = ring.sim.call("notice", n[6], 1, n[5], lit, din, sneak, low, alert)
	if v.size() < 4:
		return n
	return PackedInt32Array([v[0], v[1], v[2], v[3], n[4], n[5], n[6]])


## What a pick's probe makes, the sim's kProbeNoise.
func _probe_noise() -> int:
	if ring == null or ring.sim == null:
		return 18
	var r: PackedInt32Array = ring.sim.call("stealth_rules")
	return r[9] if r.size() > 9 else 18


## What the sim made of something you did. If a face came off, the street's heard about it.
func _judged(v: Dictionary) -> void:
	if int(v["breaks"]) == Ring.Break.NONE:
		return
	var pierced := int(v["breaks"]) == Ring.Break.PIERCED
	steel.say(String(ring.says.get("pierceLine" if pierced else "breakLine", "")), 4.4)
	_tell("the %s face is off you (%s)" % [ring.name_of(int(v["face"])), "a priest saw through it" if pierced else "it did what it wouldn't"])
	_defer_at = now + DEFER_EVERY
	var who := _nearest(UNMASK_TILES, true)
	if who >= 0:
		_queue.append([now + 1.8, who, ring.bark("street.unmasked", _id(who), int(now), true)])


# ---------------------------------------------------------------- the Watch
func _watch(delta: float) -> void:
	if _closing.is_empty():
		if now - _bare_at < 1.0 and not ring.kin():
			var w := _nearest(float(ring.rule[Ring.Rule.SIGHT_TILES]), false)
			if w >= 0:
				var who: Node3D = _people[w]["node"]
				_closing = {"i": w, "by": now + ring.rule[Ring.Rule.GRACE], "until": now + ring.rule[Ring.Rule.CLOSING],
						"told": false, "back": false, "home": who.global_position, "yaw": who.rotation.y,
						"lost": 0.0, "since": now}
				_say(w, ring.bark("street.sheathe", _id(w), int(now), true))
				_tell("%s has seen the blade and is coming over" % _id(w))
		return
	var c := _closing
	var p: Dictionary = _people[c["i"]]
	if c["back"]:
		var home: bool = _go(p, c["home"], delta, 0.06) or now - float(c["since"]) > 14.0
		if home:
			if (p["beat"] as Array).is_empty():
				(p["node"] as Node3D).rotation.y = float(c["yaw"])
			_closing = {}
		return
	c["lost"] = 0.0 if _sight.has(c["i"]) else float(c["lost"]) + delta
	if float(c["lost"]) > 1.0 or now >= float(c["until"]):
		_back(c)
		return
	_go(p, _player.global_position, delta, tile * 1.4)
	if not c["told"] and now >= float(c["by"]):
		c["told"] = true
		if now - _bare_at >= 1.0:
			_tell("the blade went down in time and %s leaves it there" % _id(c["i"]))
			_back(c)
			return
		# NOBODY TELLS: the first in a day who'd put it against you keeps it to themselves
		if steel != null and steel.gifts != null and steel.gifts.take("eclipse"):
			_tell("%s saw and won't say" % _id(c["i"]))
			_back(c)
			return
		_say(c["i"], ring.bark("street.offence", _id(c["i"]), int(now), true))
		var v := ring.act(Ring.Act.STEEL, ring.rule[Ring.Rule.OFFENCE_HEAT], true, _seer)
		_tell("it goes down against %s: %d on that name now" % ["you" if int(v["report"]) == Ring.Report.TRUE
				else ring.name_of(int(v["face"])), int(v["heat"])])
		_judged(v)


func _back(c: Dictionary) -> void:
	c["back"] = true
	c["since"] = now


## Walk somebody at a place, a stride at a time. True once he's within `stop` of it.
func _go(p: Dictionary, goal: Vector3, delta: float, stop: float) -> bool:
	var who: Node3D = p["node"]
	var to := goal - who.global_position
	to.y = 0.0
	var d := to.length()
	if d > 0.05:
		who.rotation.y = lerp_angle(who.rotation.y, atan2(to.x, to.z), minf(1.0, delta * 7.0))
	if d <= stop:
		_rest(p)
		return true
	var dir := to / d
	var space := _player.get_world_3d().direct_space_state
	var knee := who.global_position + Vector3(0, 0.45, 0)
	var q := PhysicsRayQueryParameters3D.create(knee, knee + dir * 0.7, 1)
	q.exclude = [_player.get_rid()]
	if not space.intersect_ray(q).is_empty():   # something's in the way, and he says it from where he is
		_rest(p)
		return false
	var next := who.global_position + dir * minf(PACE * delta, d - stop)
	var g := PhysicsRayQueryParameters3D.create(next + Vector3(0, 1.2, 0), next + Vector3(0, -2.0, 0), 1)
	g.exclude = [_player.get_rid()]
	var ground := space.intersect_ray(g)
	if not ground.is_empty():
		next.y = ground["position"].y
	who.global_position = next
	var ap: AnimationPlayer = p["ap"]
	if ap != null and ap.current_animation != "walk" and ap.has_animation("walk"):
		ap.play("walk", 0.25)
		ap.speed_scale = PACE / 1.35
	return false


func _rest(p: Dictionary) -> void:
	var ap: AnimationPlayer = p["ap"]
	if ap != null and ap.current_animation != p["clip"] and ap.has_animation(p["clip"]):
		ap.play(p["clip"], 0.3)
		ap.speed_scale = 1.0


## A watchman who's near, has you in front of him, and has something on whoever you look like.
func _remarks() -> void:
	if not _closing.is_empty() or now < _watch_row or _words_t > 0.0:
		return
	var heard := ring.heard(ring.up)
	var key := ""
	if heard[1]:
		key = "watch.paper"
	elif int(heard[0]) >= HEAT_NOTICED:
		key = "watch.heat"
	elif now - _up_at < 1.0 and not ring.kin():
		key = "watch.notice.hands"
	if key.is_empty():
		return
	for i: int in _sight:
		if _off(i) > SAY_TILES:
			break
		if not _is_watch(i) or now < float(_mouth.get(i, 0.0)):
			continue
		var who: Node3D = _people[i]["node"]
		var to := _player.global_position - who.global_position
		to.y = 0.0
		if not _front.get(i, false) or to.normalized().dot(Vector3(sin(who.rotation.y), 0, cos(who.rotation.y))) < 0.2:
			continue   # he says it to what's in front of him, and squarely
		_say(i, ring.bark(key, _id(i), int(now / WATCH_MOUTH), true))
		_watch_row = now + WATCH_ROW
		_mouth[i] = now + WATCH_MOUTH
		return


# ---------------------------------------------------------------- room for a face
func _give_room(delta: float, yaw: float, with: int, open_sky: bool) -> void:
	var posture := ring.posture() if open_sky else Ring.Posture.NONE
	var fwd := Vector3(-sin(yaw), 0, -cos(yaw))
	var v := Vector3(_player.velocity.x, 0, _player.velocity.z)
	if v.length() > 0.5:
		fwd = v.normalized()
	for i in _people.size():
		if not _room.has(i):
			if posture == Ring.Posture.NONE or i == with or not _common(i) or _people[i].get("seated", false):
				continue
			var at: Vector3 = _people[i]["node"].global_position
			var off := _flat(at, _player.global_position)
			if off > tile * (REVERE if posture == Ring.Posture.REVERE else ROAD):
				continue
			_room[i] = {"home": at, "yaw": _people[i]["node"].rotation.y, "goal": Vector3.ZERO, "aside": false}
		var e: Dictionary = _room[i]
		var p: Dictionary = _people[i]
		var who: Node3D = p["node"]
		var r: Vector3 = e["home"] - _player.global_position
		r.y = 0.0
		var d := r.length()
		var reach := tile * (REVERE if posture == Ring.Posture.REVERE else ROAD)
		var done := posture == Ring.Posture.NONE or d > reach + 0.9
		if done:
			e["goal"] = Vector3.ZERO
			e["aside"] = false
		elif d < tile * ROAD and not e["aside"]:
			# out of your road, once, and to the side they're already on
			var side := r - fwd * r.dot(fwd)
			if side.length() < 0.05:
				side = Vector3(-fwd.z, 0, fwd.x)
			side = side.normalized() * ASIDE
			var knee := who.global_position + Vector3(0, 0.45, 0)
			var q := PhysicsRayQueryParameters3D.create(knee, knee + side.normalized() * (ASIDE + 0.35), 1)
			q.exclude = [_player.get_rid()]
			if not _player.get_world_3d().direct_space_state.intersect_ray(q).is_empty():
				side = -side   # a wall that side: the other, then
			e["goal"] = side
			e["aside"] = true
		var want: Vector3 = e["home"] + e["goal"]
		var gap := Vector3(want.x - who.global_position.x, 0, want.z - who.global_position.z)
		var ap: AnimationPlayer = p["ap"]
		if gap.length() > 0.03:
			who.global_position += gap.normalized() * minf(1.6 * delta, gap.length())
			if ap != null and ap.current_animation != "walk" and ap.has_animation("walk"):
				ap.play("walk", 0.15)
				ap.speed_scale = 1.1
		else:
			_rest(p)
		if not done and posture == Ring.Posture.REVERE:
			who.rotation.y = lerp_angle(who.rotation.y, atan2(-r.x, -r.z), minf(1.0, delta * 5.0))
		elif done and gap.length() <= 0.03:
			# back where they were and back to what they were doing
			if (p["beat"] as Array).is_empty():
				who.rotation.y = lerp_angle(who.rotation.y, float(e["yaw"]), minf(1.0, delta * 4.0))
				if absf(angle_difference(who.rotation.y, float(e["yaw"]))) > 0.03:
					continue
			_room.erase(i)
	if posture == Ring.Posture.NONE or now < _defer_at or _words_t > 0.0:
		return
	var near := _nearest(SAY_TILES, true)
	if near >= 0 and near != with:
		var key := "street.defer"
		if ring.up == Ring.Face.PRIEST:
			key = "street.defer.priest"
		elif ring.up == Ring.Face.WATCHMAN:
			key = "street.defer.watchman"
		_say(near, ring.bark(key, _id(near), int(now / DEFER_EVERY)))
		_defer_at = now + DEFER_EVERY


# ---------------------------------------------------------------- the lines nobody asked for
## Who's stood where they were a look ago. A pair walking past in file isn't a conversation.
func _who_moved() -> void:
	for i in _people.size():
		var who: Node3D = _people[i]["node"]
		if not is_instance_valid(who):
			continue
		var at := who.global_position
		_still[i] = _was_at.has(i) and at.distance_to(_was_at[i]) < 0.05
		_was_at[i] = at


## What was done in front of people: a foe's health going down is a blow, and going down for good
## is a killing. The last of it is kept for a few seconds for somebody to say something about.
func _saw_it() -> void:
	for f: Dictionary in steel.foes:
		if String(f["kind"]) == "rat":
			continue
		var was: Array = _hp_seen.get(f["id"], [])
		_hp_seen[f["id"]] = [int(f["hp"]), bool(f["dead"])]
		if was.is_empty():
			continue
		var deed := ""
		if bool(f["dead"]) and not bool(was[1]):
			deed = "slew"
		elif int(f["hp"]) < int(was[0]):
			deed = "steel" if steel.weapon >= LETHAL else "struck"
		if deed.is_empty():
			continue
		var i := int(f["i"])
		var to := String(f["call"])
		if i >= 0 and i < _people.size() and namer.is_valid():
			to = String(namer.call(_people[i]["tags"]))
		_seen = [now, deed, to, i]


func _voice() -> void:
	if voices == null:
		voices = Voices.new()
		if not voices.load_all():
			push_warning("street: nothing at %s, so nobody says anything unasked" % Voices.FILE)
	if voices.rows.is_empty():
		return
	if not _seen.is_empty() and now - float(_seen[0]) > Voices.QUEUE:
		_seen = []
	if not _seen.is_empty() and (_words_t <= 0.0 or _ambient) and _seen_said():
		return
	if _words_t > 0.0 or now - _event_at < Voices.AFTER_EVENT or not _closing.is_empty() \
			or steel.down or steel.standing() > 0:
		return   # the chatter keeps out of the way of anything said to you, and of a fight
	if not _in_passing():
		_overheard()


## Whoever's nearest that saw it says so. Not the one it was done to.
func _seen_said() -> bool:
	if not voices.open(Voices.Channel.REACT, now):
		return false
	var deed := String(_seen[1])
	for i: int in _sight:
		if i == int(_seen[3]) or not _a_body(i) or _closing.get("i", -1) == i:
			continue
		var mouth := _id(i)
		if not voices.mouth_free(Voices.Channel.REACT, mouth, now):
			continue
		var family := String(_people[i]["tags"].get("job", ""))
		var text := voices.pick(["react.%s.%s" % [family, deed], "react.%s" % deed], mouth,
				String(_people[i]["tags"].get("name", "")), now, String(_seen[2]))
		if text.is_empty():
			continue
		voices.spoke(Voices.Channel.REACT, mouth, text, now)
		_seen = []
		_say(i, text)
		return true
	return false


## Whose passing lines a room's people say. pass.room is written for a taproom ("Drink, or don't,
## but don't hover."), so only a room that pours gets it; a shop or a bunkhouse says its own
## (pass.shop...), and till those are written it keeps its mouth shut.
static func room_key(kind: String) -> String:
	return "pass.room" if kind.is_empty() or kind == "taphouse" else "pass." + kind


## The one line as you go by, from the nearest mouth that hasn't had its say. Crouched, only
## somebody facing you sees you to say it.
func _in_passing() -> bool:
	if not voices.open(Voices.Channel.PASS, now):
		return false
	for i: int in _sight:
		if _off(i) > SAY_TILES:
			break
		if has(i) or (crouched and not _front.get(i, false)):
			continue
		var mouth := _id(i)
		if not voices.mouth_free(Voices.Channel.PASS, mouth, now):
			continue
		var tags: Dictionary = _people[i]["tags"]
		var family := String(tags.get("job", ""))
		var keys: Array
		if _outside:
			keys = Voices.chain("pass", voices.type_of(String(tags.get("call", ""))), family)
			var own := Voices.own_key("pass", String(tags.get("name", "")))
			if not own.is_empty():
				keys.push_front(own)
		else:
			keys = Voices.chain(room_key(room), "", family)
		var text := voices.pick(keys, mouth, String(tags.get("name", "")), now, "", _not_for_you)
		if text.is_empty():
			continue
		voices.spoke(Voices.Channel.PASS, mouth, text, now)
		_say(i, text, true, true)
		return true
	return false


## Two stood together in earshot, and one side of what they're saying. Nobody looks round.
func _overheard() -> bool:
	if not voices.open(Voices.Channel.OVERHEARD, now):
		return false
	var near: Array = []
	for i in _people.size():
		if not _a_body(i) or not _still.get(i, false):
			continue
		var d := _flat(_people[i]["node"].global_position, _player.global_position)
		if d <= (Voices.EARSHOT_TILES + 0.5) * tile and _sees(i):
			near.append([d, i])
	if near.size() < 2:
		return false
	near.sort_custom(func(a: Array, b: Array) -> bool: return a[0] < b[0])
	var pair := (Voices.PAIR_TILES + 0.5) * tile
	for a: Array in near:
		var i := int(a[1])
		var mouth := _id(i)
		if not voices.mouth_free(Voices.Channel.OVERHEARD, mouth, now):
			continue
		var with := -1
		for b: Array in near:
			if int(b[1]) != i and _flat(_people[i]["node"].global_position, _people[int(b[1])]["node"].global_position) <= pair:
				with = int(b[1])
				break
		if with < 0:
			continue
		var family := String(_people[i]["tags"].get("job", ""))
		var text := voices.pick(["overheard.%s" % family, "overheard"], mouth,
				String(_people[i]["tags"].get("name", "")), now)
		if text.is_empty():
			continue
		voices.spoke(Voices.Channel.OVERHEARD, mouth, text, now)
		_say(i, text, false, true)
		return true
	return false


## A line that'd call you "he", said to a woman, isn't said.
func _not_for_you(text: String) -> bool:
	if not woman:
		return false
	if _he == null:
		_he = RegEx.create_from_string("(?i)\\b(he|his|him)\\b|\\bof a man\\b")
	return _he.search(text) != null


# ---------------------------------------------------------------- out loud
func _id(i: int) -> String:
	return String(_people[i]["tags"].get("id", i))


func _say(i: int, text: String, to_you: bool = true, chatter: bool = false) -> void:
	if text.is_empty() or i < 0 or i >= _people.size():
		return
	var called := String(namer.call(_people[i]["tags"])) if namer.is_valid() else "Somebody"
	said = text
	_ambient = chatter
	if not chatter:
		_event_at = now
	_words_t = Voices.hold(text) if chatter else _words_t_for(text)
	if to_you:
		_turn_to_you(i, text)
	_name.text = called
	_words.text = text
	_name.visible = subtitles
	_words.visible = subtitles
	_tell("%s: %s" % [called, text])


## Whoever says something to you looks at you to say it, and goes back to what they were at.
## Not somebody walking a beat, sat down, or already being moved about by the street.
func _turn_to_you(i: int, text: String) -> void:
	var p: Dictionary = _people[i]
	if has(i) or p.get("seated", false) or not (p["beat"] as Array).is_empty():
		return
	var who: Node3D = p["node"]
	var to := _player.global_position - who.global_position
	var facing := who.rotation.y + angle_difference(who.rotation.y, atan2(to.x, to.z))
	var tw := create_tween()
	tw.tween_property(who, "rotation:y", facing, 0.35).set_trans(Tween.TRANS_SINE)
	tw.tween_property(who, "rotation:y", facing + angle_difference(facing, float(p["yaw"])), 1.1) \
			.set_trans(Tween.TRANS_SINE).set_delay(_words_t_for(text))


func _words_t_for(text: String) -> float:
	return 2.2 + text.length() / 17.0


func _tell(text: String) -> void:
	if tell:
		print("street: %s" % text)


# ---------------------------------------------------------------- the law (game/justice.gd)
## The Watch with eyes on you, nearest first: who the law's glance and chase go by.
func law_eyes() -> Array:
	return _sight.filter(func(i: int) -> bool: return _is_watch(i) and _a_body(i))


## A watchman's on you already for a blade: the law waits on him.
func busy() -> bool:
	return not _closing.is_empty()


func law_name(i: int) -> String:
	if i < 0 or i >= _people.size():
		return "The Watch"
	return String(namer.call(_people[i]["tags"])) if namer.is_valid() else "The Watch"


func law_id(i: int) -> String:
	return _id(i) if i >= 0 and i < _people.size() else str(i)


## Said by him, or put up on its own if he's nobody here.
func law_say(i: int, text: String) -> void:
	if i >= 0 and i < _people.size():
		_say(i, text)
	elif steel != null and not text.is_empty():
		steel.say(text, 4.0)


## He walks at you, a stride a frame. True once he's within `reach` squares.
func law_walk(i: int, delta: float, reach: float) -> bool:
	if i < 0 or i >= _people.size() or _player == null:
		return false
	var who: Node3D = _people[i]["node"]
	if not _law.has(i):
		_law[i] = [who.global_position, who.rotation.y]
	return _go(_people[i], _player.global_position, delta, tile * reach)


## Done with him: out of doors he walks back to where he was, the way the blade's watchman does.
func law_let_go(i: int) -> void:
	var was: Array = _law.get(i, [])
	_law.erase(i)
	if i < 0 or i >= _people.size():
		return
	_rest(_people[i])
	if not was.is_empty() and _closing.is_empty() and _outside:
		_closing = {"i": i, "by": now, "until": now, "told": true, "back": true, "home": was[0], "yaw": was[1],
				"lost": 0.0, "since": now}
