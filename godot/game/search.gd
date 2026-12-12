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
const CARRIED := "items/items.json"

var holds: Dictionary = {}     # "cell/body:i" or "cell/stash:name" -> {items, coin}
var _kinds: Dictionary = {}    # foe kind -> {items, coin}
var _carried: Dictionary = {}  # name or job -> [item ids]
var _stashes: Dictionary = {}  # cell -> [{name, label, pos, size, yaw, items, coin}]


func _init() -> void:
	var doc: Variant = JSON.parse_string(FileAccess.get_file_as_string(Talk.raws().path_join(FILE)))
	if doc is Dictionary:
		_kinds = doc.get("kinds", {})
		_stashes = doc.get("stashes", {})
	var items: Variant = JSON.parse_string(FileAccess.get_file_as_string(Talk.raws().path_join(CARRIED)))
	if items is Dictionary:
		_carried = items.get("carried", {})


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
	return key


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
		if not trade.give(id, 1, bool(r[2])):
			var l := trade.weight()
			return {"done": false, "line": "TOO MUCH ON YOU ALREADY. %d OF %d DRAMS." % [l.x, l.y]}
		r[1] = int(r[1]) - 1
		var l := trade.weight()
		return {"done": true, "line": "TAKEN - %s. %s. %d/%d." % [String(i.get("name", id)).to_upper(),
				_drams(int(i.get("drams", 0))), l.x, l.y]}
	return {"done": false, "line": "NOTHING THERE."}


## The loose coin, all of it.
func take_coin(key: String, trade: Trade) -> Dictionary:
	var n := coin(key)
	if n <= 0:
		return {"done": false, "line": "NOTHING THERE."}
	trade.add_coin(n)
	holds[key]["coin"] = 0
	return {"done": true, "line": "TAKEN - %d COIN. %dC IN THE PURSE." % [n, trade.coin]}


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
