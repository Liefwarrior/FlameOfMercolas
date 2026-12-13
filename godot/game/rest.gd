class_name Rest
extends RefCounted
## Waiting, sleeping and lying up: the old build's wait page, its sleep, and the two places under
## the ward you could lie up in (native/src/render/session_menus.cpp, session_combat.cpp).
##
## The wait page is every hour round the clock, one pick each, and the hour it says is the hour
## you get: the clock lands on the top of it. Waiting mends nothing. What it does is let the ward
## forget -- the Watch cools a point every five minutes of it (crime.hpp's kHeatCoolSeconds), so
## waiting out a warrant is a thing you can do, the way it always was.
##
## Sleep is the same page off a bed that's yours, and it mends you whole and keeps a save. Lying
## up is quicker and needs no page: a bedroll's an hour, a basin twenty minutes, you get up whole.
##
## Where the beds are is content/raws/rest/beds.json. The words are the old build's, every one.

const FILE := "rest/beds.json"
const HOURS := 24
const PAGE := 12                 # hours to a page, the old page's
const NAMES := {0: "Midnight", 6: "Dawn", 12: "Noon", 18: "Dusk"}
const REACH := 5.4               # an enemy this close and you don't take your eyes off him: six tiles, 3 x a word's reach
const CLEAR := 7.2               # and to lie up under the ward, nobody awake nearer than this: kRestClearTiles, eight
const STEPS := 60                # the world's steps to a second, what the craft clock counts in

const FLOOR := "NOT FROM THE FLOOR."
const FISTS := "NOT WHILE FISTS ARE UP."
const ENEMY := "NOT WITH AN ENEMY THIS CLOSE."
const KNIFE := "NOT WITH A KNIFE THIS CLOSE."
const AIR := "NOT IN MID-AIR."
const NOT_YOURS := "NO BED HERE IS YOURS."
const WAITS := "TIME PASSES. HEAT COOLS."
const SLEEPS := "SLEEP MENDS. PICK THE HOUR."

var _beds: Dictionary = {}       # cell -> [{name, label, kind, pos, size, yaw, ...}]


func _init() -> void:
	var doc: Variant = JSON.parse_string(FileAccess.get_file_as_string(Talk.raws().path_join(FILE)))
	if doc is Dictionary:
		_beds = doc.get("beds", {})


## The beds and lie-ups a cell has, by its short name (mission).
func beds(cell: String) -> Array:
	return _beds.get(cell, [])


# ---------------------------------------------------------------- the clock
## "06:00", the clock the old page spoke.
static func clock(hour: int) -> String:
	return "%02d:00" % posmod(hour, 24)


## The hour `ahead` hours on from `now`, on the hour.
static func target(now: float, ahead: int) -> int:
	return posmod(int(floor(now)) + ahead, 24)


## How long from `now` till the top of `hour`: never nothing, a whole day if it's that hour now.
static func seconds_to(now: float, hour: int) -> int:
	var s := int(round(fposmod(float(hour) - now, 24.0) * 3600.0))
	return s if s > 0 else 86400


## One row of the page: the hour you'd get up at, its name if it has one, and how far off it is.
static func row(now: float, ahead: int) -> Dictionary:
	var h := target(now, ahead)
	var named := String(NAMES.get(h, ""))
	return {"id": "hour.%d" % ahead, "text": clock(h) + ("  " + named if not named.is_empty() else ""),
			"right": "1 hour" if ahead == 1 else "%d hours" % ahead, "hours": ahead}


# ---------------------------------------------------------------- may you
## Why this isn't anywhere safe to stand still in, or "". The old page's whole list, in its order:
## on the floor, your own fists up, somebody hostile near enough to cross the room while your eyes
## are off him (a knife, under the ward), off the ground. Heat isn't on it: waiting out a warrant
## is meant. Nor's the dark.
static func refusal(steel: Steel, at: Vector3, on_floor: bool) -> String:
	if steel != null:
		if steel.down:
			return FLOOR
		if steel.state != Steel.IDLE or steel.guarding:
			return FISTS
		var near := _awake_near(steel, at, REACH)
		if not near.is_empty():
			return KNIFE if not String(near.get("kind", "")).is_empty() else ENEMY
	if not on_floor:
		return AIR
	return ""


static func _awake_near(steel: Steel, at: Vector3, reach: float) -> Dictionary:
	for f: Dictionary in steel.foes:
		if not f["awake"] or f["dead"]:
			continue
		var who: Node3D = f["node"]
		if who != null and Vector2(who.global_position.x - at.x, who.global_position.z - at.z).length() <= reach:
			return f
	return {}


## A bed's own gate: "" if it's yours to sleep in. The Mission's end bunk is a Disciple's, and a
## Gull room's bed is whoever's paid Venn for the room tonight.
static func whose(bed: Dictionary, standing: Standing, lodging: Lodging = null) -> String:
	var w: Dictionary = bed.get("whose", {})
	if w.is_empty():
		return ""
	if w.has("room"):
		return "" if lodging != null and lodging.yours(String(w["room"])) else NOT_YOURS
	if standing == null or not standing.unlocked(String(w.get("guild", "")), String(w.get("unlock", ""))):
		return NOT_YOURS
	return ""


## Lie up on a bedroll or at a basin: {ok, line, seconds}. Mends you whole when it goes; the
## caller moves the clock.
static func lie(bed: Dictionary, steel: Steel, at: Vector3) -> Dictionary:
	if steel.down or not _awake_near(steel, at, CLEAR).is_empty():
		return {"ok": false, "line": KNIFE, "seconds": 0}
	var not_while := String(bed.get("notWhile", ""))
	if not not_while.is_empty() and steel.standing() > 0:
		return {"ok": false, "line": not_while, "seconds": 0}
	if steel.hp >= steel.hp_max:
		return {"ok": false, "line": String(bed.get("whole", "")), "seconds": 0}
	steel.hp = steel.hp_max
	return {"ok": true, "line": String(bed.get("done", "")), "seconds": int(bed.get("seconds", 3600))}


## What the page says once it's done: "SLEPT UNTIL 06:00." / "WAITED UNTIL 06:00."
static func woke(sleeping: bool, hour: int) -> String:
	return "%s UNTIL %s." % ["SLEPT" if sleeping else "WAITED", clock(hour)]


# ---------------------------------------------------------------- put down up top
## Put down anywhere but under the ward and a week goes by: the Mission finds you and keeps you
## till you can stand, and you come to in at its door the morning you're up. Under the ward it's
## the old build's -- you come to where you came in. The rope won't ever be one of these: when the
## court's in, hanged is the end of the run, not a week off.
const WEEK := 7 * 24 * 3600
const UNDER := ["outfall", "old_stone", "hanging_hall", "parlour"]   # the Outfall Dungeon's cells
const KEPT_CELL := "mission"
const KEPT_AT := "door"
const KEPT_PLATE := "A WEEK GOES BY."
const KEPT_SAYS := "A week's gone. The Mission kept you till you could stand."


## Does being put down in this cell (its file or its short name) cost you a week?
static func loses_week(cell: String) -> bool:
	return not UNDER.has(cell.get_file().get_basename())


# ---------------------------------------------------------------- put down by somebody (game/nemesis.gd)
## The old build's other way of being put down: by somebody with a name, who rose on it. No week
## and no Mission -- the hours are gone, so is a quarter of your purse, and you come to on the
## quay apron outside the Gull (Tavern::reviveAfterDefeat: kBlackoutHours, the street tile).
const QUAY_HOURS := 3
const QUAY_CELL := "tarwalk_gull"
const QUAY_AT := "gilded_gull.plaza"


static func on_quay(steel: Steel) -> bool:
	return steel != null and not steel.beaten_by.is_empty() and loses_week(steel.cell_name)   # under the ward is its own


## What he said standing over you, or what it made him if he said nothing.
static func quay_says(steel: Steel) -> String:
	if steel == null:
		return ""
	var taunt := String(steel.beaten_by.get("taunt", ""))
	return taunt if not taunt.is_empty() else String(steel.beaten_by.get("line", ""))
