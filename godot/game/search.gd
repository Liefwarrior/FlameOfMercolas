class_name Search
extends RefCounted
## What's on the bodies you've put down and in the stashes under the ward, and what you've taken
## from them or put back. Godot keeps this one itself: the sim's own corpse kits live on the
## tavern's actors, and the people under the ward aren't the tavern's. The kits and the lines
## are the tavern's though: items.json's `carried` by name then job, Tavern::takeFromCorpse's
## "TAKEN - X. N DRAMS. 199/240.", "TOO MUCH ON YOU ALREADY.", putOnCorpse's "PUT BACK - X.",
## and the old container page's "TAKEN - ALL OF IT. 3 THINGS.".
##
## A body or a stash is a hold: {items: [[id, count, theirs], ...], coin}. Seeded the first time
## it's opened, kept from then on, carried through doors and into a save.

const FILE := "items/searches.json"
const SEED := 0x47_52_41_4E   # every run's locks are the same locks: their pins are the seed and the box
const WARDS := {"plain": 0, "warded": 1, "stout": 2, "master": 3}
const TIERS := ["PLAIN LOCK", "WARDED LOCK", "STOUT LOCK", "MASTER'S LOCK"]   # lockpick.hpp's lockTierName
const CARRIED := "items/items.json"
const POCKETS := "items/pockets.json"

var holds: Dictionary = {}     # "cell/body:i" or "cell/stash:name" -> {items, coin}
var _kinds: Dictionary = {}    # foe kind -> {items, coin}
var _carried: Dictionary = {}  # name or job -> [item ids]
var _stashes: Dictionary = {}  # cell -> [{name, label, pos, size, yaw, items, coin}]
var _pockets: Dictionary = {} # pockets.json: people, jobs, small
var _wits: Dictionary = {}     # notables id -> their STREETWISE, for whoever pockets.json doesn't name
var thief: Object             # game/contraband.gd, if the cell has one: the sack, and whose box it is


func _init() -> void:
	var doc: Variant = JSON.parse_string(FileAccess.get_file_as_string(Talk.raws().path_join(FILE)))
	if doc is Dictionary:
		_kinds = doc.get("kinds", {})
		_stashes = doc.get("stashes", {})
	var items: Variant = JSON.parse_string(FileAccess.get_file_as_string(Talk.raws().path_join(CARRIED)))
	if items is Dictionary:
		_carried = items.get("carried", {})
	var pk: Variant = JSON.parse_string(FileAccess.get_file_as_string(Talk.raws().path_join(POCKETS)))
	if pk is Dictionary:
		_pockets = pk
	var nb: Variant = JSON.parse_string(FileAccess.get_file_as_string(Talk.raws().path_join("names/notables.json")))
	if nb is Dictionary:
		for n: Dictionary in nb.get("notables", []):
			var sk: Dictionary = n.get("skills", {})
			if sk.has("streetwise"):
				_wits[String(n["id"])] = int(sk["streetwise"])


## A cell that carries its own stashes (the interiors do: tools/interiors.py) hands them over as
## it loads. The raws' rows for a cell win over the cell's.
func add(cell: String, rows: Variant) -> void:
	if rows is Array and not (rows as Array).is_empty() and not _stashes.has(cell):
		_stashes[cell] = rows


## The stashes a cell has, by its short name (old_stone): what synty_scene builds look-boxes from.
func stashes(cell: String) -> Array:
	return _stashes.get(cell, [])


## A body's hold, seeded from his kit the first time. `foe` is steel.gd's record for him: his call,
## his kind, what was in his hand (already on the floor). `job` is what the cell says he does.
func body(cell: String, foe: Dictionary, job: String = "") -> String:
	var key := "%s/body:%d" % [cell, int(foe["i"])]
	if holds.has(key):
		return key
	var kit: Array = []
	var coin := 0
	var call := String(foe.get("call", ""))
	if _carried.has(call):
		kit = (_carried[call] as Array).duplicate()
	elif not job.is_empty() and _carried.has(job):
		kit = (_carried[job] as Array).duplicate()
	elif _kinds.has(String(foe.get("kind", ""))):
		var k: Dictionary = _kinds[String(foe["kind"])]
		kit = (k.get("items", []) as Array).duplicate()
		coin = int(k.get("coin", 0))
	var hand := String(foe.get("item", ""))
	if not hand.is_empty() and kit.has(hand):
		kit.erase(hand)   # it fell out of his hand, it's on the floor
	holds[key] = {"items": _stack(kit), "coin": coin}
	return key


## A stash's hold, seeded from the raws the first time.
func stash(cell: String, rec: Dictionary) -> String:
	var key := "%s/stash:%s" % [cell, rec["name"]]
	if not holds.has(key):
		holds[key] = {"items": _stack(rec.get("items", [])), "coin": int(rec.get("coin", 0))}
		if WARDS.has(String(rec.get("lock", ""))):
			holds[key]["lock"] = {"wards": WARDS[String(rec["lock"])], "open": false, "jammed": false}
	# a box with a room or a lock on it is somebody's: what's in it is theirs (a save from before
	# this was said gets it said now, once)
	if not holds[key].has("owned"):
		holds[key]["owned"] = rec.has("room") or rec.has("lock")
		if holds[key]["owned"]:
			for r: Array in holds[key]["items"]:
				r[2] = true
	return key


## Somebody's coat on the street, seeded the first time a hand goes in it: their purse and the
## small things in their pockets (pockets.json). `tags` are the cell's for them: who, job, name, id.
func pocket(cell: String, tags: Dictionary) -> String:
	var key := "%s/pocket:%s" % [cell, String(tags.get("id", ""))]
	if holds.has(key):
		return key
	var row := _pocket_row(tags)
	var kit: Array = []
	var name := String(tags.get("name", ""))
	if _carried.has(name):
		kit = (_carried[name] as Array).duplicate()
	elif _carried.has(String(row.get("kit", ""))):
		kit = (_carried[String(row["kit"])] as Array).duplicate()
	holds[key] = {"items": _stack(kit), "coin": int(row.get("coin", 0)), "pocket": true}
	return key


## What they've got on them the first time anybody looks: the coat's coin off pockets.json.
func purse(tags: Dictionary) -> int:
	return int(_pocket_row(tags).get("coin", 0))


## Their STREETWISE: what a hand in their coat is up against.
func wits(tags: Dictionary) -> int:
	return int(_pocket_row(tags).get("wits", 0))


func _pocket_row(tags: Dictionary) -> Dictionary:
	var who := String(tags.get("who", ""))
	var job: Dictionary = _pockets.get("jobs", {}).get(String(tags.get("job", "")), {})
	if _pockets.get("people", {}).has(who):
		return _pockets["people"][who]
	var row := job.duplicate()
	if _wits.has(who):
		row["wits"] = _wits[who]
	return row


## Anything in a coat a hand could come away with: coin, or something small enough.
func liftable(key: String, trade: Trade) -> bool:
	if coin(key) > 0:
		return true
	var small := int(_pockets.get("small", 2))
	for r: Dictionary in rows(key):
		var i := trade.info(String(r["id"]))
		if not i.is_empty() and int(i.get("drams", 99)) <= small:
			return true
	return false


## What a lift comes away with: `n` of the coin and the first small thing that's still in there,
## stolen (the fence's business). {coin, item}, either can be nothing.
func lift(key: String, n: int, trade: Trade) -> Dictionary:
	var h: Dictionary = holds.get(key, {})
	var got := mini(n, coin(key))
	if got > 0:
		trade.add_coin(got)
		h["coin"] = coin(key) - got
	var small := int(_pockets.get("small", 2))
	var item := ""
	for r: Array in h.get("items", []):
		if int(r[1]) <= 0:
			continue
		var i := trade.info(String(r[0]))
		if i.is_empty() or int(i.get("drams", 99)) > small:
			continue
		if trade.give(String(r[0]), 1, true):
			r[1] = int(r[1]) - 1
			item = String(i.get("name", r[0]))
		break
	return {"coin": got, "item": item}


## Shut and locked: the wire or the boot first.
func locked(key: String) -> bool:
	var l: Dictionary = holds.get(key, {}).get("lock", {})
	return not l.is_empty() and not bool(l["open"])


func jammed(key: String) -> bool:
	return bool(holds.get(key, {}).get("lock", {}).get("jammed", false))


func wards(key: String) -> int:
	return int(holds.get(key, {}).get("lock", {}).get("wards", 0))


## What a body would call the lock, looking at it. "" for none.
func lock_word(key: String) -> String:
	var l: Dictionary = holds.get(key, {}).get("lock", {})
	return "" if l.is_empty() else String(TIERS[clampi(int(l["wards"]), 0, 3)])


## The lock's own id: the same box is the same lock, every run.
func lock_id(key: String) -> int:
	return hash(key) & 0x7fffffff


func unlock(key: String) -> void:
	if holds.get(key, {}).has("lock"):
		holds[key]["lock"]["open"] = true


func jam(key: String) -> void:
	if holds.get(key, {}).has("lock"):
		holds[key]["lock"]["jammed"] = true


## A boot through the lid: it's open, and half of what was in it is bent past any use, the
## coin too (lockpick.hpp's kForcedYieldPercent). Every other thing in it goes, the first kept.
func force(key: String) -> void:
	if not holds.has(key):
		return
	unlock(key)
	var n := 0
	for r: Array in holds[key]["items"]:
		var kept := 0
		for u in int(r[1]):
			if n % 2 == 0:
				kept += 1
			n += 1
		r[1] = kept
	holds[key]["coin"] = int(holds[key]["coin"]) * 50 / 100


func _stack(ids: Array) -> Array:
	var out: Array = []
	for id: Variant in ids:
		var found := false
		for r: Array in out:
			if r[0] == String(id):
				r[1] = int(r[1]) + 1
				found = true
				break
		if not found:
			out.append([String(id), 1, false])
	return out


## What's in it, rows of {id, count, theirs}, nothing at a count of 0. The coin's its own.
func rows(key: String) -> Array:
	var out: Array = []
	for r: Array in holds.get(key, {}).get("items", []):
		if int(r[1]) > 0:
			out.append({"id": r[0], "count": r[1], "theirs": r[2]})
	return out


func coin(key: String) -> int:
	return int(holds.get(key, {}).get("coin", 0))


func empty(key: String) -> bool:
	return coin(key) <= 0 and rows(key).is_empty()


## One of `id` out of it and into the pack. {done, line}.
func take(key: String, id: String, trade: Trade) -> Dictionary:
	var h: Dictionary = holds.get(key, {})
	for r: Array in h.get("items", []):
		if r[0] != id or int(r[1]) <= 0:
			continue
		var i := trade.info(id)
		if bool(i.get("sack", false)) and thief != null and is_instance_valid(thief):
			# a sack good doesn't go in the pack: it's the sack or nowhere (contraband.hpp's Stash)
			var bag: Dictionary = thief.call("into_sack", id, String(i.get("name", id)))
			if not bag["done"]:
				return bag
			r[1] = int(r[1]) - 1
			var whose := _whose(key)
			if not whose.is_empty():
				bag["line"] = String(bag["line"]).trim_suffix(".") + ". " + whose + "."
			return bag
		if not trade.give(id, 1, bool(r[2])):
			var l := trade.weight()
			return {"done": false, "line": "TOO MUCH ON YOU ALREADY. %d OF %d DRAMS." % [l.x, l.y]}
		r[1] = int(r[1]) - 1
		var l := trade.weight()
		var whose := _whose(key)
		return {"done": true, "line": "TAKEN - %s. %s. %d/%d." % [String(i.get("name", id)).to_upper(),
				whose if not whose.is_empty() else _drams(int(i.get("drams", 0))), l.x, l.y]}
	return {"done": false, "line": "NOTHING THERE."}


## The loose coin, all of it.
func take_coin(key: String, trade: Trade) -> Dictionary:
	if coin(key) <= 0:
		return {"done": false, "line": "NOTHING THERE."}
	var whose := _whose(key)   # first: a burglary's hand says what the coin comes to
	var n := coin(key)
	trade.add_coin(n)
	holds[key]["coin"] = 0
	return {"done": true, "line": "TAKEN - %d COIN. %dC IN THE PURSE.%s" % [n, trade.coin,
			"  " + whose + "." if not whose.is_empty() and whose != "THEIRS" else ""]}


## Somebody's box: the first hand in it is a burglary (game/contraband.gd says so and puts it on
## the ledger), and what comes out is THEIRS. "" for a box that's nobody's or yours.
func _whose(key: String) -> String:
	if thief == null or not is_instance_valid(thief) or not bool(holds.get(key, {}).get("owned", false)):
		return ""
	return String(thief.call("took_from", key))


## Everything, the coin first, till the load says no.
func take_all(key: String, trade: Trade) -> Dictionary:
	var taken := 0
	var line := ""
	if coin(key) > 0:
		take_coin(key, trade)
		taken += 1
	for r: Dictionary in rows(key):
		for n in int(r["count"]):
			var got := take(key, String(r["id"]), trade)
			if not got["done"]:
				line = got["line"]
				break
			taken += 1
		if not line.is_empty():
			break
	if taken == 0 and line.is_empty():
		return {"done": false, "line": "NOTHING LEFT TO TAKE."}
	if line.is_empty():
		return {"done": true, "line": "TAKEN - ALL OF IT. %d %s." % [taken, "THING" if taken == 1 else "THINGS"]}
	if taken > 0:
		return {"done": true, "line": "%d TAKEN, THEN %s" % [taken, line]}
	return {"done": false, "line": line}


## One of `id` out of the pack and into it: putOnCorpse's rules. A THEIRS one goes in THEIRS.
func put(key: String, id: String, trade: Trade) -> Dictionary:
	if not holds.has(key):
		return {"done": false, "line": "NOBODY THERE."}
	var i := trade.info(id)
	if i.is_empty():
		return {"done": false, "line": "NOTHING TO PUT THERE."}
	if bool(i.get("sack", false)) or bool(i.get("fixed", false)) or id == "picks" or id == "bale":
		return {"done": false, "line": "THAT STAYS ON YOU."}
	var row := _row(trade, id)
	if row.is_empty():
		return {"done": false, "line": "NOTHING TO PUT THERE."}
	if bool(row["worn"]) and int(row["count"]) <= 1:
		return {"done": false, "line": "YOU'RE WEARING IT. TAKE IT OFF FIRST."}
	var stolen_before := int(row["stolen"])
	if trade.drop(id) != 1:
		return {"done": false, "line": "NOTHING TO PUT THERE."}
	var after := _row(trade, id)
	var theirs := int(after.get("stolen", 0)) < stolen_before
	var into: Array = holds[key]["items"]
	var found := false
	for r: Array in into:
		if r[0] == id and bool(r[2]) == theirs:
			r[1] = int(r[1]) + 1
			found = true
			break
	if not found:
		into.append([id, 1, theirs])
	var l := trade.weight()
	return {"done": true, "line": "PUT BACK - %s. %d/%d." % [String(i.get("name", id)).to_upper(), l.x, l.y]}


func _row(trade: Trade, id: String) -> Dictionary:
	for c: Dictionary in trade.carried():
		if c["id"] == id:
			return c
	return {}


func _drams(n: int) -> String:
	return "%d %s" % [n, "DRAM" if n == 1 else "DRAMS"]


## What goes through a door and into a save.
func keep() -> Dictionary:
	return holds.duplicate(true)


func take_back(d: Variant) -> void:
	if d is Dictionary:
		holds = (d as Dictionary).duplicate(true)
