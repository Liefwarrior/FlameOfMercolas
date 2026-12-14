class_name Crimes
extends RefCounted
## The crimes on your own name: the sim's CrimeLedger (crime.hpp), the one the old build's tavern
## kept under DialogueDirector::noteCrime. Six acts with a tally each, the heat the Watch has heard
## under your own name, paper out past the warrant line, the loot that wants a fence, and a killing
## on the record. It's all the sim's, asked across the bridge (native/godot/gdext_crime.cpp:
## crime_note, crime_heat, crime_cool, crimes_keep ...). Nothing's counted on this side.
##
## What a face takes instead is the ring's (game/ring.gd): it asks the sim whose name an act goes
## under and comes here with your own name's share. Anything else that wants the ledger -- the
## Watch at your shoulder, the bench, a fence -- reads it off Crimes.here, the one bound in this
## cell, and hears about a new one off Hooks.on.crime.
##
## It's one of the save's parts (game/saves.gd): "crimes", the sim's own image, a byte to a number.

enum Act { LIFT, BURGLE, SMUGGLE, FENCE, EXTORT, ROOF_RUN }     # crime.hpp's Crime
enum State { HEAT, WARRANT, COMMITTED, LOOT, MURDERER, SLEW_WITNESSES, ARRESTS, LAST_SENTENCE, MAIMED,
		CONDEMNED, EXECUTED, HEARING_PENDING, HEARINGS, DAYS_SERVED, LAID_LOW, BALES_RUN, TAKE_PERCENT }   # crimes()
enum Rule { HEAT_LIFT, HEAT_BURGLE, HEAT_SMUGGLE, HEAT_FENCE, HEAT_EXTORT, HEAT_ROOF_RUN,
		STANDING_LIFT, STANDING_BURGLE, STANDING_SMUGGLE, STANDING_FENCE, STANDING_EXTORT, STANDING_ROOF_RUN,
		HEAT_MAX, WARRANT_AT, WARRANT_LAPSES, COOL_SECONDS, MURDER_HEAT, LOOT_VALUE }               # crime_rules()

const PART := "crimes"

## The one bound in this cell, for whoever else wants to read it. Hooks.reset() clears it.
static var here: Crimes

var sim: Object
var image: Array = []        # the ledger as the sim saves it, kept for a door or a save when there's no sim
var rule := PackedInt32Array([8, 18, 26, 4, 14, 1, 3, 6, 8, 2, 5, 2, 100, 60, 20, 300, 60, 8])
var seers: Array = []        # who saw the next act (the scene's people), set by whoever's doing it; read on Hooks.on.crime
var victim := -1             # and whose it was, if they knew (game/social.gd remembers both)
var _took := false           # a ledger came back from a door or a save, so there's nothing to seed


## Onto this cell's sim, with the ledger the last one left (take() first, or a clean one). False
## if the sim isn't built.
func bind(s: Object) -> bool:
	sim = s
	if s == null or not s.has_method("crimes_take"):
		return false
	rule = s.call("crime_rules")
	s.call("crimes_take", PackedByteArray(image))
	here = self
	return true


func live() -> bool:
	return sim != null and sim.has_method("crimes_take")


## One act on the record. The tally goes up either way, the heat only if somebody saw it (and it
## went down under your own name: ask the ring first). {act, witnessed, tally, heat, warrant}, and
## it's said on Hooks.on.crime.
func note(act: int, witnessed: bool) -> Dictionary:
	var out := {"act": act, "witnessed": witnessed, "tally": 0, "heat": heat(), "warrant": warrant()}
	if not live():
		return out
	var v: PackedInt32Array = sim.call("crime_note", act, 1 if witnessed else 0)
	if v.size() < 3:
		return out
	out["tally"] = v[0]
	out["heat"] = v[1]
	out["warrant"] = v[2] == 1
	_kept()
	Hooks.on.crime.emit(act, witnessed, v[1])
	seers = []
	victim = -1
	return out


## Heat on your own name with no act on the list behind it: the Watch's steel not put away, a past
## that came ashore with you. [heat, paper out].
func heat_up(by: int) -> Array:
	return _two("crime_heat", [by])


## A killing somebody saw: the warrant line's worth in one go.
func murder(witnesses: int) -> Array:
	return _two("crime_murder", [witnesses])


## The ward forgets, a point every COOL_SECONDS on the run's clock, and what's left over is still
## owed.
func cool(second: int) -> Array:
	return _two("crime_cool", [second])


## The paper torn up, the heat left (the Watch's warrant token).
func quash() -> Array:
	return _two("crime_quash", [])


## Gone to ground: heat and paper both (the roofs' lair).
func lie_low() -> Array:
	return _two("crime_lie_low", [])


func heat() -> int:
	return int(state()[State.HEAT]) if live() else 0


func warrant() -> bool:
	return live() and int(state()[State.WARRANT]) == 1


## The ledger at a glance, by State.
func state() -> PackedInt32Array:
	if not live():
		var none := PackedInt32Array()
		none.resize(State.size())
		return none
	return sim.call("crimes")


func tallies() -> PackedInt32Array:
	return sim.call("crime_tallies") if live() else PackedInt32Array([0, 0, 0, 0, 0, 0])


func tally(act: int) -> int:
	var t := tallies()
	return t[act] if act >= 0 and act < t.size() else 0


## What a seen one puts on your name (and on a face, if it goes down to one).
func heat_of(act: int) -> int:
	return rule[Rule.HEAT_LIFT + act] if act >= 0 and act < Act.size() else 0


## Stolen pieces put by for a fence: `pieces` more (0 reads it). The loot after.
func loot(pieces: int = 0) -> int:
	if not live():
		return 0
	var n := int(sim.call("crime_loot", pieces))
	if pieces != 0:
		_kept()
	return n


## Up to `pieces` of it sold at `rate` percent: the coin.
func sell_loot(pieces: int, rate: int) -> int:
	if not live():
		return 0
	var coin := int(sim.call("crime_sell_loot", pieces, rate))
	_kept()
	return coin


func fence_rate(rank: int, standing: int) -> int:
	return int(sim.call("fence_rate", rank, standing)) if live() else 0


## The sim's image, for a door or a save.
func keep() -> Array:
	if live():
		_kept()
	return image.duplicate()


func take(d: Variant) -> void:
	image = []
	if d is Array or d is PackedInt32Array or d is PackedByteArray:
		for b in d:
			image.append(int(b))
	_took = not image.is_empty()
	if live():
		sim.call("crimes_take", PackedByteArray(image))


## Nothing came back to take: a clean sheet, so a save from before there was a ledger can still
## seed it.
func fresh() -> bool:
	return not _took


## A save from before the ledger kept the heat on your own name by hand ({own, wanted, cooled}):
## put the same on a clean ledger. Wanted between the two lines means it went past the warrant
## line on the way, so it goes there first.
func seed(own: int, wanted: bool, cooled: int) -> void:
	if not live() or not fresh():
		return
	cool(cooled)
	if wanted and own < rule[Rule.WARRANT_AT]:
		heat_up(rule[Rule.WARRANT_AT])
		heat_up(own - rule[Rule.WARRANT_AT])
	else:
		heat_up(own)
	_took = true


func _two(method: String, args: Array) -> Array:
	if not live():
		return [0, false]
	var v: PackedInt32Array = sim.callv(method, args)
	_kept()
	return [v[0], v[1] == 1] if v.size() >= 2 else [0, false]


func _kept() -> void:
	image = Array(sim.call("crimes_keep"))
