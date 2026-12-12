class_name Craft
extends RefCounted
## The craftings you've been taught, the one you hold, and what's still running off the last one.
##
## The shelf is content/raws/spells, read by the sim's own Spellbook. What a crafting costs, whether
## it opens, how long before the next and what order the priest hands them over in are all asked
## across (native/godot/granadad_gdext.cpp: craft_load, craft, craft_offer, cast, tune). What's kept
## here is what the sim keeps on the Tavern: what you know, what's in hand, the cooldown and the
## holds, on a clock of its own that goes with you from cell to cell. WHO a crafting lands on is the
## fight's (game/steel.gd has the bodies).
##
## A tick is a second, the sim's. A crafting is a slow thing: a wisp burns ten minutes and the link
## wants five before it opens again.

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
var cool_until := 0          # the step the link is cool by
var casts := 0
var holds: Array = []        # what's laid on you and still running: {id, kind, param, size, until}
var quick := Quick.new()     # the number row (game/quick.gd): it goes where the shelf goes
var _name: Dictionary = {}   # id -> what the raws call it
var _at: Dictionary = {}     # id -> its place on the sim's shelf
var _id: Dictionary = {}     # and back
var _row: Dictionary = {}    # id -> craft()'s numbers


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


## Turn to the next crafting you know. Returns what's in hand now.
func turn() -> String:
	if known.size() > 1:
		held = known[(known.find(held) + 1) % known.size()]
	return held


## Steps till the link's cool, and the same in ticks for the glass.
func cooling() -> int:
	return maxi(0, cool_until - now)


func cooling_ticks() -> int:
	return ceili(cooling() / float(maxi(rule[Rule.STEPS], 1)))


func cool_for(ticks: int) -> void:
	cool_until = now + ticks * rule[Rule.STEPS]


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
	return sim.call("tune", add[0], add[1], add[2], add[3]) if sim != null else PackedInt32Array()


## What a save holds of the shelf: what you've been taught, which is in hand, and what's running.
func keep() -> Dictionary:
	return {"known": known, "held": held, "now": now, "cool_until": cool_until, "casts": casts, "holds": holds,
			"quick": quick.keep()}


func take(d: Dictionary) -> void:
	known = d.get("known", [])
	held = String(d.get("held", ""))
	now = int(d.get("now", 0))
	cool_until = int(d.get("cool_until", 0))
	casts = int(d.get("casts", 0))
	holds = d.get("holds", [])
	quick = Quick.new()
	if d.get("quick") is Dictionary:
		quick.take(d["quick"])
	else:   # a save from before the bar: what you know goes on it in the order you learned it
		for id: Variant in known:
			quick.fill(Quick.CRAFT + String(id))
