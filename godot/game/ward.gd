class_name Ward
extends RefCounted
## THE STREET'S PURSES: everybody the cells have put in front of you, with what's in their coat,
## how fed they are, how dry and how tired, and what they're at this hour. The rules are the sim's
## (native/src/sim/street_economy.cpp, raws in content/raws/economy/street_economy.json); this keeps
## the street between cells and saves, joins people as a cell puts them up, and moves it on an hour
## at a time with the clock.
##
## The loop: work pays by the hour; a hungry body buys a meal where it can pay, or takes a bowl at
## the Mission, or goes hungry; the quay drinks of an evening; at night the sailors pay for a bed on
## the Gull's guest floor, then take a Mission cot, then the quay; at dawn the keepers sweep their
## tills and buy in what sold. What you pay across a counter goes in the keeper's coat, what you
## lift comes out of the mark's, and what they haven't got they can't spend.
##
## Nobody walks between cells on it yet. A cell still puts up its own people; this says what they'd
## be at, and the map, the coats and the counters read it.

const FILE := "economy/street_economy.json"
enum Doing { IDLE, WORKING, EATING, DRINKING, ABED, ROUGH, BEGGING, HUNGRY }
enum Kind { MEAL, ALE, BEDS }

var sim: Object
var houses: Array = []      # {id, name, kind}, in the sim's order
var clock := -1             # the last whole hour the street was moved to, counted from day 0's midnight
var _image: Array = []      # the street, between cells


## The raws in, and whatever street came with you back over them. False if the sim's too old.
func bind(s: Object) -> bool:
	sim = s
	if sim == null or not sim.has_method("street_load"):
		return false
	var text := FileAccess.get_file_as_string(Talk.raws().path_join(FILE))
	if int(sim.call("street_load", text.to_utf8_buffer())) < 0:
		return false
	houses.clear()
	var doc: Variant = JSON.parse_string(text)
	if doc is Dictionary:
		var seen := {}
		for h: Variant in (doc as Dictionary).get("houses", []):
			# the sim drops a bad row by itself; this has to drop the same ones to keep the order
			if not (h is Dictionary) or String(h.get("id", "")).is_empty() or seen.has(h["id"]):
				continue
			var kind := ["meal", "ale", "beds"].find(String(h.get("kind", "")))
			if kind < 0:
				continue
			seen[h["id"]] = true
			houses.append({"id": String(h["id"]), "name": String(h.get("name", h["id"])), "kind": kind})
	if not _image.is_empty():
		sim.call("street_restore", PackedByteArray(_image))
	return true


## Who a body is on the street: a notable by their id wherever they're stood, anybody else by the
## cell and their place in it.
static func key_of(cell: String, tags: Dictionary) -> String:
	var who := String(tags.get("who", ""))
	if not who.is_empty():
		return who
	return "%s/%s" % [cell, String(tags.get("id", ""))]


## Onto the street, once: `coin` is what they've got on them the first time anybody looks.
func join(cell: String, tags: Dictionary, coin: int) -> String:
	var key := key_of(cell, tags)
	if sim != null and not String(tags.get("job", "")).is_empty():
		sim.call("street_join", key.to_utf8_buffer(), String(tags["job"]).to_utf8_buffer(), maxi(0, coin),
				String(tags.get("who", "")).to_utf8_buffer())
	return key


## {coin, belly, dry, tired, doing, where (a house's name or ""), keeps}, or {} for somebody who
## isn't on the street (a rat, a body with no trade).
func body(key: String) -> Dictionary:
	if sim == null:
		return {}
	var v: PackedInt32Array = sim.call("street_body", key.to_utf8_buffer())
	if v.size() < 9:
		return {}
	var where := ""
	if v[6] >= 0 and v[6] < houses.size():
		where = String(houses[v[6]]["name"])
	return {"coin": v[1], "belly": v[2], "dry": v[3], "tired": v[4], "doing": v[5], "where": where,
			"keeps": v[8] != 0}


## What they're at, said the way the map says it.
func doing_line(key: String) -> String:
	var b := body(key)
	if b.is_empty():
		return ""
	var at := String(b["where"])
	match int(b["doing"]):
		Doing.WORKING:
			return "At work."
		Doing.EATING:
			return "Eating, at %s." % at if not at.is_empty() else "Eating."
		Doing.DRINKING:
			return "Drinking, at %s." % at if not at.is_empty() else "Drinking."
		Doing.ABED:
			return "Asleep, on %s." % at if not at.is_empty() else "Asleep, at home."
		Doing.ROUGH:
			return "Sleeping rough on the quay. Couldn't pay for a bed."
		Doing.BEGGING:
			return "Begging."
		Doing.HUNGRY:
			return "Hungry, and nothing to buy a meal with."
	return "About their own business."


## How they are, in a few words: their purse, and whatever's wrong.
func state_line(key: String) -> String:
	var b := body(key)
	if b.is_empty():
		return ""
	var bits: Array = ["%dc on them" % int(b["coin"])]
	if int(b["belly"]) < 15:
		bits.append("starving")
	elif int(b["belly"]) < 35:
		bits.append("hungry")
	if int(b["dry"]) >= 60:
		bits.append("dry as a bone")
	if int(b["tired"]) >= 80:
		bits.append("dead on their feet")
	var line := ", ".join(bits)
	return line.left(1).to_upper() + line.substr(1) + "."


## The houses as they stand: [{name, kind, left, of, till}].
func house_rows() -> Array:
	var out: Array = []
	if sim == null:
		return out
	for i in houses.size():
		var v: PackedInt32Array = sim.call("street_house", i)
		if v.size() < 6:
			continue
		out.append({"name": houses[i]["name"], "kind": int(houses[i]["kind"]), "left": v[2], "of": v[3],
				"till": v[4], "price": v[1]})
	return out


## The map's word on the street when the pointer's on nothing: the houses, and last night.
func street_lines() -> Array:
	var out: Array = []
	for h: Dictionary in house_rows():
		var what: String = ["meals", "ale", "beds"][int(h["kind"])]
		var name := String(h["name"])
		var price := "free" if int(h["price"]) == 0 else "%dc" % int(h["price"])
		out.append("%s: %d of %d %s left, %s." % [name, int(h["left"]), int(h["of"]), what, price])
	var l := ledger()
	if not l.is_empty():
		out.append("%d sleeping rough so far. %d gone hungry." % [int(l["rough"]), int(l["hungry"])])
	return out


## The same for the map's side, laid out to read: where to eat, drink and sleep, each place with its
## price and how much it's got left in words, then how the night's going. [{head, rows: [[name, what]]}]
func street_list() -> Array:
	var parts: Array = [{"head": "To eat", "rows": []}, {"head": "To drink", "rows": []},
			{"head": "To sleep", "rows": []}]
	var each: Array = ["a meal", "a cup", "a bed"]
	for h: Dictionary in house_rows():
		var k := int(h["kind"])
		var price := "free" if int(h["price"]) == 0 else "%dc %s" % [int(h["price"]), each[k]]
		var left := int(h["left"])
		var stock := "none left" if left <= 0 else ("%d left" % left if left * 4 <= int(h["of"]) else "plenty left")
		var name := String(h["name"])
		parts[k]["rows"].append([name.left(1).to_upper() + name.substr(1), "%s, %s" % [price, stock]])
	var l := ledger()
	if not l.is_empty():
		var many := func(n: int) -> String: return "Nobody" if n <= 0 else str(n)
		parts.append({"head": "Tonight so far", "rows": [["%s sleeping rough" % many.call(int(l["rough"])), ""],
				["%s gone hungry" % many.call(int(l["hungry"])), ""]]})
	return parts


## The street moves on to `now` (whole hours since day 0's midnight): every hour between, in order.
## The first time, it just starts the count -- nobody's owed a past they weren't on the street for.
func run_to(now: int) -> void:
	if sim == null:
		return
	if clock < 0 or now < clock:
		clock = now
		return
	if now == clock:
		return
	sim.call("street_hours", (clock + 1) % 24, now - clock)
	clock = now


## A hand in their coat: what they had of `n`, gone off the street.
func take(key: String, n: int) -> int:
	return int(sim.call("street_take", key.to_utf8_buffer(), n)) if sim != null and n > 0 else 0


## Coin into their coat from you: across a counter, or a coin for a beggar.
func pay(key: String, n: int) -> int:
	return int(sim.call("street_pay", key.to_utf8_buffer(), n)) if sim != null and n > 0 else 0


## {minted, sunk, held, meals, ales, beds, rough, hungry, begged, bodies}
func ledger() -> Dictionary:
	if sim == null:
		return {}
	var v: PackedInt32Array = sim.call("street_ledger")
	if v.size() < 10:
		return {}
	return {"minted": v[0], "sunk": v[1], "held": v[2], "meals": v[3], "ales": v[4], "beds": v[5],
			"rough": v[6], "hungry": v[7], "begged": v[8], "bodies": v[9]}


## Whether an hour falls in a (from, to) on the clock: 7 to 21 is the day, 21 to 7 runs over midnight.
static func about(hour: int, from: int, to: int) -> bool:
	if from == to:
		return true
	if from < to:
		return hour >= from and hour < to
	return hour >= from or hour < to


func keep() -> Dictionary:
	if sim != null:
		_image = Array(sim.call("street_keep"))
	return {"image": _image, "clock": clock}


func take_back(d: Dictionary) -> void:
	_image = Array(d.get("image", []))
	clock = int(d.get("clock", -1))
