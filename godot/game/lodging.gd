class_name Lodging
extends RefCounted
## A room at the Gull: Venn lets the north-west room over the taproom by the night, at the counter.
## It's yours till noon after you paid. The bed's yours to sleep in, the strongbox at its foot is
## yours to keep things in and opens to you without a pick, and the other three rooms stay the
## masters'. The old build's Tavern::rentRoom, the rest of it Godot's own.
##
## What it costs, who lets it and what he says are content/raws/rest/beds.json's "rent". This keeps
## when it runs out, through doors and into a save.

const FILE := "rest/beds.json"
const ROOM := "room"   # the talk's topic for it: not a topic, it's the ask at the counter

var keeper := ""       # who lets it: a notable id
var price := 12
var room := ""         # the room it's for, as a bed and a box name it in the raws
var noon := 12         # it's yours till this hour, the day after
var ask := "A room for the night"
var lines: Dictionary = {}
var until := -1        # the street's clock (Ward: whole hours since the run's first midnight) it runs out at
var clock: Callable    # -> that clock now


func _init() -> void:
	var doc: Variant = JSON.parse_string(FileAccess.get_file_as_string(Talk.raws().path_join(FILE)))
	if not (doc is Dictionary) or not ((doc as Dictionary).get("rent") is Dictionary):
		return
	var r: Dictionary = doc["rent"]
	keeper = String(r.get("keeper", ""))
	price = int(r.get("price", price))
	room = String(r.get("room", ""))
	noon = int(r.get("until", noon))
	ask = String(r.get("ask", ask))
	lines = r.get("lines", {})


func now() -> int:
	return int(clock.call()) if clock.is_valid() else 0


## Whether you've a room tonight.
func has() -> bool:
	return until > now()


## Whether this room's yours right now.
func yours(which: String) -> bool:
	return not which.is_empty() and which == room and has()


## Does this one let it.
func lets(tags: Dictionary) -> bool:
	return not keeper.is_empty() and String(tags.get("who", "")) == keeper


## At the counter: pay and it's yours till noon after. Returns what he says.
func rent(trade: Trade) -> String:
	if has():
		return String(lines.get("again", ""))
	if trade == null or trade.coin < price:
		return String(lines.get("broke", "")).replace("{price}", str(price))
	trade.add_coin(-price)
	if trade.ward != null:
		trade.ward.pay(keeper, price)
	var t := now()
	until = t - posmod(t, 24) + noon
	if until <= t:
		until += 24
	return String(lines.get("let", "")).replace("{price}", str(price))


func keep() -> Dictionary:
	return {"until": until}


func take_back(d: Dictionary) -> void:
	until = int(d.get("until", -1))
