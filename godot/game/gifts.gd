class_name Gifts
extends RefCounted
## What you were born under and what your homeland does: once a day each, by the calendar day
## (omen.hpp's OmenGift, the same rule). The omens are the raws' (chargen/omens.json), the
## homelands' are Making.VERBS. Hesk has neither.
##
## Where each one goes off:
##   the eclipse         the Watch's word against you, the first time in a day (street.gd)
##   the offering night  a blow that'd put you down leaves you on your last (steel.gd)
##   the almighty        your wind gives out and comes back whole (steel.gd)
##   trojian             the first blow that'd land on you is taken on your guard (steel.gd)
##   mercian             your first blow on somebody who hasn't marked you lands twice (steel.gd)
##   reman               the pick that'd snap holds (lock_panel.gd)
##   frandian            under half, and your next blow that lands lands twice (steel.gd)

var omen := ""                   # eclipse, offering_night, almighty, or ""
var land := ""                   # the homeland's id, or "" for Hesk
var day := 0                     # the calendar day: the run's, moved on as the hour goes round
var spent: Dictionary = {}       # gift -> the day it last went. The run's own, so a save keeps it
var say: Callable                # what's said on the glass when one goes
var _fired: Dictionary = {}      # omen id -> its line


func _init() -> void:
	for o: Dictionary in Making._json("chargen/omens.json").get("omens", []):
		_fired[String(o.get("id", ""))] = String(o.get("firedLine", "THE OMEN HOLDS."))


func has(gift: String) -> bool:
	return not gift.is_empty() and (gift == omen or gift == land)


func ready(gift: String) -> bool:
	return has(gift) and int(spent.get(gift, -1)) != day


## Spend today's, if it's yours and it's there. True when it went: the caller does the thing.
func take(gift: String) -> bool:
	if not ready(gift):
		return false
	spent[gift] = day
	if say.is_valid():
		say.call(line(gift))
	return true


func line(gift: String) -> String:
	if _fired.has(gift):
		return String(_fired[gift])
	var verb: Array = Making.VERBS.get(gift, [])
	return String(verb[2]) if verb.size() > 2 else ""
