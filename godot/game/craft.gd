class_name Craft
extends RefCounted
## The craftings you've been taught, the one you hold, and what's still running off the last one.
##
## The shelf is content/raws/spells, read by the sim's own Spellbook. What a crafting costs, whether
## it opens, how long before the next and what order the priest hands them over in are all asked
## across (native/godot/gdext_cast.cpp: craft_load, craft, craft_offer, cast_link, link_rules,
## tune). What's kept here is what you know, what's in hand, the link meter and the holds, on a
## clock of its own that goes with you from cell to cell. WHO a crafting lands on is the fight's
## (game/steel.gd has the bodies).
##
## Nothing cools (F8). A crafting is paid off the link meter and that's all: open as many as it holds,
## one on the back of the other, and it fills again while you're up and about, faster the sharper
## your WIT. The sums are the sim's (spellforge.hpp, the link meter). A tick is a second, the sim's.

enum Rule { PERIOD, FLOOR, SLIP, STEPS }                                  # cast_rules(), in its order
enum Row { LEVEL, COOLDOWN, SHAPE, RANGE, DIFFICULTY, WIND, NO, PARTS }   # craft(); then five a part
enum Part { KIND, MODE, SIZE, TICKS, PARAM }
enum Shape { SELF, TOUCH, RANGED, BOLT }                                  # spellforge.hpp's own three
enum Kind { HEAT, VITALITY, ATTRIBUTE, LIGHT, MORALE }
enum Mode { INSTANT, OVER_TIME, HELD }
enum Cast { OPENED, SLIPPED, NO_WIND, CANT }                              # what cast() answers first

const FILES := ["spells/spells.json", "spells/spells_core.json"]
const LINKCRAFT := 0   # with no sheet bound, everybody's a beginner
## Why a crafting won't open at all, by craft()'s refusal number. The tavern's own lines.
const NO := [
	"",
	"VITALITY CANNOT BE HELD.",
	"A BODY CAN HOLD NOW. NOTHING IN THIS WARD READS ITS HEAT YET.",
	"NO SHEET ON THEM TO TUNE. ONLY YOUR OWN TUNING HOLDS.",
	"THE BENCH NAMED NO STRING TO TUNE.",
	"LIGHT HOLDS ONLY ON YOURSELF.",
	"TEMPER LINKS ONLY ANOTHER BODY.",
	"NOTHING HOLDS THAT YET. THE CRAFT IS AHEAD OF THE HANDS.",
	"THE LINK NEEDS A BRIDGE. AN ARM, A BLADE. A TOUCH.",
]
const NOT_HERE := "NOTHING HERE CARRIES THAT LINK YET."   # the sim opens it; this build has no body for it
const NONE_HELD := "NO CRAFTING HELD. THE PRIEST OF THE FLAME TEACHES."

var sim: Object
var sheet: Sheet             # your LINKCRAFT, which is what the priest's shelf opens to
var rule := PackedInt32Array([10, 1, 30, 60])
var known: Array = []        # ids, in the order they were handed over
var held := ""               # the one C opens
var now := 0                 # steps lived through, every cell together
var link := -1               # the meter, in 1/256ths of a point. -1: full, the first time it's bound
var link_most := 0           # its top, the same way (2*WIT + 2*LINKCRAFT points)
var link_back := 0           # what comes back a second
var mend := 0                # what a trickle on you has done since the fight last looked: steel.gd takes it
var casts := 0
var holds: Array = []        # what's laid on you and still running: {id, kind, param, size, until}
var trickles: Array = []     # a mend laid on you, a dose every PERIOD ticks: {id, size, next, until}
var quick := Quick.new()     # the number row (game/quick.gd): it goes where the shelf goes
var _name: Dictionary = {}   # id -> what the raws call it
var _at: Dictionary = {}     # id -> its place on the sim's shelf
var _id: Dictionary = {}     # and back
var _row: Dictionary = {}    # id -> craft()'s numbers
## What you composed at the priest's bench (game/forge.gd), the way it was struck, so every cell's
## shelf can have it put back on: {id, name, axis, mode, size, ticks, target, level}. Oldest first.
var forged: Array = []


## Put the shelf on this cell's sim and lay whatever you're holding back over the sheet.
## Returns the wind pool as it stands after.
func bind(s: Object) -> PackedInt32Array:
	sim = s
	_name.clear()
	_at.clear()
	_id.clear()
	_row.clear()
	for file: String in FILES:
		var text := FileAccess.get_file_as_string(Talk.raws().path_join(file))
		if text.is_empty():
			continue
		sim.call("craft_load", text.to_utf8_buffer())
		var doc: Variant = JSON.parse_string(text)
		if doc is Dictionary:
			for r: Variant in (doc as Dictionary).get("spells", []):
				if r is Dictionary and r.has("id") and not _name.has(r["id"]):
					_name[r["id"]] = String(r.get("displayName", r["id"]))
	for id: String in _name:
		var i := int(sim.call("craft_find", id.to_utf8_buffer()))
		if i < 0:
			continue
		_at[id] = i
		_id[i] = id
		_row[id] = sim.call("craft", i)
	if sim.has_method("forge_add"):   # yours, back on this cell's shelf (gdext_forge.cpp)
		for f: Dictionary in forged:
			var got: PackedInt32Array = sim.call("forge_add", int(f["axis"]), int(f["mode"]), int(f["size"]),
					int(f["ticks"]), int(f["target"]), int(f.get("level", 0)), String(f["name"]).to_utf8_buffer())
			if got.size() > 1 and got[0] >= 0:
				shelve(String(f["id"]), got[0], String(f["name"]))
	rule = sim.call("cast_rules")
	return _retune()


func row(id: String) -> PackedInt32Array:
	return _row.get(id, PackedInt32Array())


func at(id: String) -> int:
	return _at.get(id, -1)


func name_of(id: String) -> String:
	return String(_name.get(id, id))


## One part of a crafting: [kind, mode, size, ticks, param].
func part(id: String, k: int) -> PackedInt32Array:
	var r := row(id)
	var from := Row.PARTS + 1 + k * 5
	return r.slice(from, from + 5) if r.size() >= from + 5 else PackedInt32Array()


## Can this build do what the crafting does? The sim opens more than there are bodies for yet: a
## bolt has nothing to fly it, a temper nobody to feel it, a trickle no clock on a stranger.
func carries(id: String) -> bool:
	var r := row(id)
	if r.is_empty() or r[Row.NO] != 0 or r[Row.SHAPE] > Shape.TOUCH:
		return false
	for k in r[Row.PARTS]:
		var p := part(id, k)
		var fits: bool = (p[Part.KIND] == Kind.VITALITY and p[Part.MODE] == Mode.INSTANT) \
				or (p[Part.KIND] == Kind.VITALITY and p[Part.MODE] == Mode.OVER_TIME and r[Row.SHAPE] == Shape.SELF) \
				or (p[Part.KIND] == Kind.ATTRIBUTE and p[Part.MODE] == Mode.HELD) \
				or (p[Part.KIND] == Kind.LIGHT and p[Part.MODE] == Mode.HELD)
		if not fits:
			return false
	return true


## What the cast says instead of opening it, or "" if nothing's stopping it but the roll.
func why_not(id: String) -> String:
	var r := row(id)
	if r.is_empty():
		return NONE_HELD
	if r[Row.NO] != 0:
		return NO[r[Row.NO]] if r[Row.NO] < NO.size() else NOT_HERE
	return "" if carries(id) else NOT_HERE


## What the priest has for you now, in the order he hands it over: the sim's (the lowest shelf
## first, the easiest on it first), less what you know and what this build can't carry.
func lessons() -> Array:
	var out: Array = []
	if sim == null:
		return out
	for i: int in sim.call("craft_offer", sheet.level("linkcraft") if sheet != null else LINKCRAFT):
		var id: String = _id.get(i, "")
		if not id.is_empty() and not known.has(id) and carries(id):
			out.append(id)
	return out


## Take the next one. Returns its id, or "" when he has nothing more for you.
func learn() -> String:
	var next := lessons()
	if next.is_empty():
		return ""
	known.append(next[0])
	quick.fill(Quick.CRAFT + next[0])   # straight onto the bar, the first free number
	if held.is_empty():
		held = next[0]   # the first one taught is the one in hand, the sim's default pick
	return next[0]


## Know one without a lesson (the one you step ashore with). In hand if nothing is, and on the bar.
## False if you knew it already or the shelf hasn't got it.
func know(id: String) -> bool:
	if known.has(id) or not _at.has(id):
		return false
	known.append(id)
	quick.fill(Quick.CRAFT + id)
	if held.is_empty():
		held = id
	return true


## A crafting that's on the sim's shelf at `i` (one of yours, struck or put back): known by name
## and priced like any other.
func shelve(id: String, i: int, called: String) -> void:
	if i < 0 or sim == null:
		return
	_name[id] = called
	_at[id] = i
	_id[i] = id
	_row[id] = sim.call("craft", i)


## One you composed, just struck at the bench: kept the way it was made, known, on the bar, and in
## hand if nothing is. `r` is {id, name, axis, mode, size, ticks, target, level}. False if you'd
## made that one already (the same composition is the same crafting).
func inscribe(r: Dictionary, i: int) -> bool:
	var id := String(r.get("id", ""))
	if id.is_empty():
		return false
	shelve(id, i, String(r.get("name", id)))
	if forged.any(func(f: Dictionary) -> bool: return f["id"] == id):
		return false
	forged.append(r.duplicate())
	if not known.has(id):
		known.append(id)
	quick.fill(Quick.CRAFT + id)
	if held.is_empty():
		held = id
	return true


## Whether it's one you composed rather than one you were taught (forgedSpellId's own prefix).
static func is_forged(id: String) -> bool:
	return id.begins_with("forged.")


## How many of what you know you made yourself, and how many you were taught.
func crafted() -> int:
	return known.filter(func(id: Variant) -> bool: return is_forged(String(id))).size()


## Turn to the next crafting you know. Returns what's in hand now.
func turn() -> String:
	if known.size() > 1:
		held = known[(known.find(held) + 1) % known.size()]
	return held


## Your LINKCRAFT, off the sheet, or a beginner's with none bound.
func level() -> int:
	return sheet.level("linkcraft") if sheet != null else LINKCRAFT


## Read the meter's top and its fill rate again, off the sheet as it stands (a tuning on WIT counts),
## and fill it the first time round.
func meter() -> void:
	if sim == null:
		return
	var r: PackedInt32Array = sim.call("link_rules", level())
	link_most = r[0]
	link_back = r[1]
	link = link_most if link < 0 else mini(link, link_most)


## Whole points on the meter, and its top.
func points() -> Vector2i:
	return Vector2i(maxi(link, 0) / 256, link_most / 256)


## What opening it takes, in whole points, or 0 if the sim won't say.
func cost(id: String) -> int:
	if sim == null or not _at.has(id):
		return 0
	return int(sim.call("cast_link", _at[id], level(), 0, 0)[3]) / 256


## Enough on the meter to open it.
func can_pay(id: String) -> bool:
	return cost(id) * 256 <= link


## Time passing with you up and about but not in it (a wait, a sleep): the meter fills.
func rest(seconds: int) -> void:
	link = mini(link_most, maxi(link, 0) + link_back * maxi(seconds, 0))


## The tavern's own way of saying how long: seconds under a minute, minutes and seconds over.
static func span(seconds: int) -> String:
	var m := seconds / 60
	var s := seconds % 60
	if m == 0:
		return "%d SECONDS" % s
	if s == 0:
		return "%d MINUTE%s" % [m, "" if m == 1 else "S"]
	return "%d MIN %d SEC" % [m, s]


## Lay a hold on yourself. The same crafting cast again takes the place of its last one, it
## doesn't stack. Returns the wind pool, which a tuning re-cuts.
func lay(id: String, p: PackedInt32Array) -> PackedInt32Array:
	holds = holds.filter(func(h: Dictionary) -> bool: return h["id"] != id)
	holds.append({"id": id, "kind": p[Part.KIND], "param": p[Part.PARAM], "size": p[Part.SIZE],
			"until": now + p[Part.TICKS] * rule[Rule.STEPS]})
	return _retune()


## Lay a mend on yourself: a dose every PERIOD ticks for as long as it runs. The same crafting
## cast again starts it over, it doesn't stack.
func trickle(id: String, p: PackedInt32Array) -> void:
	trickles = trickles.filter(func(t: Dictionary) -> bool: return t["id"] != id)
	var every := rule[Rule.PERIOD] * rule[Rule.STEPS]
	trickles.append({"id": id, "size": p[Part.SIZE], "next": now + every,
			"until": now + p[Part.TICKS] * rule[Rule.STEPS]})


## A trickle's doses that have come due go in mend, for the fight to put on you.
func _dose() -> void:
	if trickles.is_empty():
		return
	var every := rule[Rule.PERIOD] * rule[Rule.STEPS]
	var keep: Array = []
	for t: Dictionary in trickles:
		while int(t["next"]) <= now and int(t["next"]) <= int(t["until"]):
			mend += int(t["size"])
			t["next"] = int(t["next"]) + every
		if int(t["next"]) <= int(t["until"]):
			keep.append(t)
	trickles = keep


## How bright the light you're holding is (the sim's 0..31), 0 for none, and the steps it has left.
func light() -> Vector2i:
	var best := Vector2i.ZERO
	for h: Dictionary in holds:
		if h["kind"] == Kind.LIGHT and int(h["param"]) > best.x:
			best = Vector2i(int(h["param"]), int(h["until"]) - now)
	return best


## One step of the clock. Returns the wind pool if a tuning just let go (it re-cuts the pool),
## an empty array if nothing changed.
func step() -> PackedInt32Array:
	now += 1
	if now % maxi(rule[Rule.STEPS], 1) == 0:
		if link >= 0 and link < link_most:
			link = mini(link_most, link + link_back)
		_dose()
	var keep := holds.filter(func(h: Dictionary) -> bool: return int(h["until"]) > now)
	if keep.size() == holds.size():
		return PackedInt32Array()
	holds = keep
	return _retune()


func _retune() -> PackedInt32Array:
	var add := [0, 0, 0, 0]   # might, agility, vigor, wit: attributes.hpp's order
	for h: Dictionary in holds:
		if h["kind"] == Kind.ATTRIBUTE and int(h["param"]) >= 0 and int(h["param"]) < 4:
			add[int(h["param"])] += int(h["size"])
	var w: PackedInt32Array = sim.call("tune", add[0], add[1], add[2], add[3]) if sim != null else PackedInt32Array()
	meter()   # a tuning on WIT moves the meter's top
	return w


## What a save holds of the shelf: what you've been taught, which is in hand, and what's running.
func keep() -> Dictionary:
	return {"known": known, "held": held, "now": now, "link": link, "casts": casts, "holds": holds,
			"trickles": trickles, "quick": quick.keep(), "forged": forged}


func take(d: Dictionary) -> void:
	known = d.get("known", [])
	held = String(d.get("held", ""))
	now = int(d.get("now", 0))
	link = int(d.get("link", -1))   # a save from before the meter fills it
	casts = int(d.get("casts", 0))
	holds = d.get("holds", [])
	trickles = d.get("trickles", [])
	forged = (d.get("forged", []) as Array).filter(func(f: Variant) -> bool: return f is Dictionary) \
			if d.get("forged") is Array else []
	quick = Quick.new()
	if d.get("quick") is Dictionary:
		quick.take(d["quick"])
	else:   # a save from before the bar: what you know goes on it in the order you learned it
		for id: Variant in known:
			quick.fill(Quick.CRAFT + String(id))
