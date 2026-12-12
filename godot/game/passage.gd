class_name Passage
extends RefCounted
## PAID PASSAGE (R14), the one way across the ward without walking it: a waterman rows you stair to
## stair, a carter lets you ride the back of his dray. The old build's rules, every one
## (sim/passage.hpp): where the stages are and what a leg costs in coin and hours are
## content/raws/passage/stages.json, and the refusals are asked in the old order with the old lines.
##
##   fare  = fareBase  + tiles / farePerTiles
##   hours = hoursBase + tiles / hoursPerTiles      (Chebyshev tiles between the stands, truncated)
##
## What's new here is where a stage stands in Godot's cells: STANDS. A stage with no stand isn't
## built yet, so nobody offers it. You hire at the stand (E, near it), pick from the stages of the
## same kind you've stood in the cell of, pay, the hours go by, and you're set down at the other.

const FILE := "passage/stages.json"
const HAIL := 2.5                # metres off a stand you can hire from (the old 4 tiles was the ward map's)

enum No { NONE, UNDERGROUND, IN_COMBAT, GUISE, NOT_A_STAGE, NO_STAGE_HERE, ALREADY_HERE, WRONG_MODE, UNKNOWN, BROKE }

## Where each stage stands in the cells: the cell, the place you hail from, and the place you're set
## down on if it isn't the same one. My calls, off the cells as they're built:
##   the Long Quay's stair is the west pier's head, and you come ashore where a new game does;
##   Merle's stair is the quay outside his door; the Strand's is mid-shingle; the Bond's is its gate.
const STANDS := {
	"long_quay_stair": {"cell": "tarwalk_gull", "at": "pier.west.head", "down": "arrival"},
	"merles_stair": {"cell": "tarwalk_gull", "at": "merles.door"},
	"strand_shingle": {"cell": "east_end", "at": "strand.mid"},
	"kings_bond_dock": {"cell": "east_end", "at": "bond.gate"},
	"weighhouse_dock": {"cell": "tarwalk_gull", "at": "weighhouse.door"},
}
## The one stop the raws haven't got. Of the four carters' stops in stages.json only the King's Bond
## is in a cell yet, and a cart with one stop goes nowhere. The rounds load at the docks (the
## gazetteer's "dock-load west -> crane"), and the Weighhouse is the customs house the Long Quay's
## crane stands at, so a carter waits there too. Its tile is read off the cell, between the Long Quay
## stair and Merle's on the same quay.
const EXTRA := [
	{"id": "weighhouse_dock", "place": "The Weighhouse", "mode": "cart", "x": 105, "y": 61, "band": 19,
			"hand": "A CARTER AT THE WEIGHHOUSE"},
]

var stages: Array = []           # the raws' rows and EXTRA, with the stand's cell/at/down on the built ones
var rules := {}                  # "boat"/"cart" -> {fareBase, farePerTiles, hoursBase, hoursPerTiles}


func load_all() -> bool:
	var doc: Variant = JSON.parse_string(FileAccess.get_file_as_string(Talk.raws().path_join(FILE)))
	if not doc is Dictionary:
		return false
	rules = doc.get("rules", {})
	stages.clear()
	for row: Dictionary in doc.get("stages", []) + EXTRA:
		var s := row.duplicate()
		s["x"] = int(s["x"])
		s["y"] = int(s["y"])
		if STANDS.has(String(s["id"])):
			s.merge(STANDS[String(s["id"])])
		stages.append(s)
	return not stages.is_empty()


## Built: it stands somewhere in a cell.
func built(i: int) -> bool:
	return i >= 0 and i < stages.size() and stages[i].has("cell")


## The stages standing in this cell.
func in_cell(cell: String) -> Array:
	var out: Array = []
	for i in stages.size():
		if built(i) and String(stages[i]["cell"]) == cell:
			out.append(i)
	return out


## The stages of the same kind as `from` that are built, but it.
func onward(from: int) -> Array:
	var out: Array = []
	for i in stages.size():
		if i != from and built(i) and stages[i]["mode"] == stages[from]["mode"]:
			out.append(i)
	return out


## The price of one leg: {exists, mode, tiles, fare, hours}. passageQuote.
func quote(from: int, to: int) -> Dictionary:
	var q := {"exists": false, "mode": "", "tiles": 0, "fare": 0, "hours": 0}
	if from < 0 or to < 0 or from >= stages.size() or to >= stages.size() or from == to:
		return q
	var a: Dictionary = stages[from]
	var b: Dictionary = stages[to]
	if a["mode"] != b["mode"]:
		return q
	var r: Dictionary = rules.get(String(a["mode"]), {})
	var tiles := maxi(absi(int(a["x"]) - int(b["x"])), absi(int(a["y"]) - int(b["y"])))
	q["exists"] = true
	q["mode"] = a["mode"]
	q["tiles"] = tiles
	q["fare"] = int(r.get("fareBase", 1)) + tiles / maxi(1, int(r.get("farePerTiles", 40)))
	q["hours"] = int(r.get("hoursBase", 1)) + tiles / maxi(1, int(r.get("hoursPerTiles", 100)))
	return q


## THE ONE ORDER, passageRefusal's: under the ward first, then the fight, then the face, then the
## geography, then the purse last.
func refusal(from: int, to: int, coin: int, underground: bool, in_combat: bool, watch_kin: bool, known: bool) -> No:
	if underground:
		return No.UNDERGROUND
	if in_combat:
		return No.IN_COMBAT
	if watch_kin:
		return No.GUISE
	if to < 0 or to >= stages.size():
		return No.NOT_A_STAGE
	if from < 0 or from >= stages.size():
		return No.NO_STAGE_HERE
	if from == to:
		return No.ALREADY_HERE
	var q := quote(from, to)
	if not q["exists"]:
		return No.WRONG_MODE
	if not known:
		return No.UNKNOWN
	if coin < int(q["fare"]):
		return No.BROKE
	return No.NONE


## The refusal as the hand says it. passageRefusalLine.
static func line(no: No, mode: String, nearest: String = "") -> String:
	var boat := mode == "boat"
	match no:
		No.UNDERGROUND:
			return "NOTHING RUNS UNDER THE WARD."
		No.IN_COMBAT:
			return "NOT WITH A FIGHT ON."
		No.GUISE:
			return "NO WATERMAN ROWS THE WATCH." if boat else "NO CARTER HAULS THE WATCH."
		No.NOT_A_STAGE:
			return "NO BOAT PUTS IN THERE." if boat else "NO CART STOPS THERE."
		No.NO_STAGE_HERE:
			return ("BOATS LEAVE FROM " if boat else "CARTS LEAVE FROM ") \
					+ ("A STAGE" if nearest.is_empty() else nearest.to_upper()) + "."
		No.ALREADY_HERE:
			return "YOU'RE STANDING AT IT."
		No.WRONG_MODE:
			return "A WATERMAN'S STAIR. NO CART GOES THERE." if boat else "A CARTER'S STOP. NO BOAT GOES THERE."
		No.UNKNOWN:
			return "YOU DON'T KNOW IT TO ASK FOR IT."
		No.BROKE:
			return "THE WATERMAN WANTS COIN YOU HAVEN'T GOT." if boat else "THE CARTER WANTS COIN YOU HAVEN'T GOT."
	return ""


## "6 C", the purse's own unit.
static func fare_text(fare: int) -> String:
	return "%d C" % fare


## "1 HOUR", "3 HOURS".
static func hours_text(hours: int) -> String:
	return "%d %s" % [hours, "HOUR" if hours == 1 else "HOURS"]


## What's said as you're set down: "THE WATERMAN PUTS YOU ASHORE AT THE BEACHING STRAND. 14:00."
static func landed(mode: String, place: String, hour: int) -> String:
	return ("THE WATERMAN PUTS YOU ASHORE AT " if mode == "boat" else "THE CARTER SETS YOU DOWN AT ") \
			+ place.to_upper() + ". " + Rest.clock(hour) + "."


## What you hire with the use key, at the stand.
static func hire(mode: String) -> String:
	return "Hire a waterman" if mode == "boat" else "Ride the carter's dray"
