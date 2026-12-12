class_name Trade
extends RefCounted
## Your purse, what you carry, and the ward's counters.
##
## The things are content/raws/items, the counters content/raws/shops, both read by the sim itself
## (native/godot/granadad_gdext.cpp: items_load, shops_load, shelf, pawn, buy, sell, haggle). The
## prices are the sim's: the thing's own royals, what the keeper thinks of you, the haggle gap, and
## for a sale what the counter pays and whether it'll touch stolen goods. What's kept here is what
## goes with you from cell to cell, because every cell has a sim of its own: the purse, and the
## pack and the shelves as the sim's own save images.
##
## Nobody has a skill sheet or a standing yet, so you're a stranger to every keeper and no
## haggler. Those come over with the sheet and plug in at attitude() and haggle_skill().

enum Item { DRAMS, ROYALS, SLOT, WEAPON, LO, HI, GRIP, DR, HEAT, FIXED, SACK, USES, CATEGORY }   # item()
enum Bought { DONE, OUT, BROKE, HEAVY, NOT_HERE }       # buy()'s first number
enum Sold { DONE, NOT_CARRIED, WORN, DOESNT_BUY }      # sell()'s
enum Check { ALLOWED, STOLEN, HOT, TAXED, HOSTILE }    # shops.hpp's SaleCheck, pawn()'s fourth

const ITEM_FILES := ["items/items.json", "items/items_consumables.json", "items/items_gear.json",
		"items/items_apothecary.json", "items/items_artifacts.json"]   # the sim's own order (items.hpp)
const SHOP_FILES := ["shops/shops.json", "shops/shops_extra.json"]
const START_COIN := 40    # tavern.hpp's kPlayerStartingCoin
const STRANGER := 2       # barks.hpp's Attitude: hostile, cold, neutral, warm, friend, kin
const SLIDE_MAX := 100    # barter.hpp's kHaggleSlideMax
## What a counter says when it won't buy a thing off you, by the sale check (shops.cpp's own lines).
const WONT := ["", "NOT TOUCHING STOLEN GOODS. TAKE IT TO FENNER.", "WATCH PAPER IS OUT ON YOU. COME BACK WHEN IT COOLS.",
		"THE WATCH IS ASKING AROUND. YOU TAKE LESS.", "NOT BUYING OFF YOU. GET OUT."]

var sim: Object
var coin := START_COIN
var heat := 0              # what the Watch thinks of you, for a pawnbroker's ears. The street's to set
var _pack: Array = []      # the sim's image of what you carry, between cells
var _shelves: Array = []   # and of every counter's shelf
var _name: Dictionary = {}     # item id -> what the raws call it
var _at: Dictionary = {}       # item id -> its row in the sim
var _id: Dictionary = {}       # and back
var _counter: Dictionary = {}  # counter id -> {at, name, keeper}
var _keeps: Dictionary = {}    # keeper's notable id -> counter id
var _street: Dictionary = {}   # notable id -> their streetwise, the haggle they bring to a counter


## Put the things and the counters on this cell's sim, and what you had back in your pack.
## False if the sim hasn't any counters in it.
func bind(s: Object) -> bool:
	sim = s
	if sim == null or not sim.has_method("shelf"):
		return false
	_name.clear()
	_at.clear()
	_id.clear()
	_counter.clear()
	_keeps.clear()
	var first := true
	for file: String in ITEM_FILES:
		var text := FileAccess.get_file_as_string(Talk.raws().path_join(file))
		if text.is_empty():
			continue
		sim.call("items_load" if first else "items_add", text.to_utf8_buffer())
		first = false
		var doc: Variant = JSON.parse_string(text)
		if doc is Dictionary:
			for r: Variant in (doc as Dictionary).get("items", []):
				if r is Dictionary and r.has("id") and not _name.has(r["id"]):
					_name[r["id"]] = String(r.get("name", r["id"])).capitalize()
	for id: String in _name:
		var i := int(sim.call("item_find", id.to_utf8_buffer()))
		if i >= 0:
			_at[id] = i
			_id[i] = id
	first = true
	for file: String in SHOP_FILES:
		var text := FileAccess.get_file_as_string(Talk.raws().path_join(file))
		if text.is_empty():
			continue
		sim.call("shops_load" if first else "shops_add", text.to_utf8_buffer())
		first = false
		var doc: Variant = JSON.parse_string(text)
		if doc is Dictionary:
			for c: Variant in (doc as Dictionary).get("counters", []):
				if c is Dictionary and c.has("id") and not _counter.has(c["id"]):
					var at := int(sim.call("shop_find", String(c["id"]).to_utf8_buffer()))
					if at >= 0:
						_counter[c["id"]] = {"at": at, "name": String(c.get("name", c["id"])), "keeper": String(c.get("keeper", ""))}
						_keeps[String(c.get("keeper", ""))] = c["id"]
	var notables: Variant = JSON.parse_string(FileAccess.get_file_as_string(Talk.raws().path_join("names/notables.json")))
	if notables is Dictionary:
		for n: Variant in (notables as Dictionary).get("notables", []):
			if n is Dictionary and (n as Dictionary).get("skills") is Dictionary:
				_street[n["id"]] = int(n["skills"].get("streetwise", 0))
	if not _pack.is_empty():
		sim.call("pack_take", PackedByteArray(_pack))
	if not _shelves.is_empty():
		sim.call("shelves_take", PackedByteArray(_shelves))
	sim.call("purse", coin - int(sim.call("purse", 0)))   # it's a delta: set it to what you had
	return true


## The counter this person keeps, or "".
func counter_of(tags: Dictionary) -> String:
	return String(_keeps.get(String(tags.get("who", "")), ""))


func counter_name(counter: String) -> String:
	return String(_counter.get(counter, {}).get("name", counter))


func name_of(id: String) -> String:
	return String(_name.get(id, id.capitalize()))


func row(id: String) -> PackedInt32Array:
	return sim.call("item", _at[id]) if _at.has(id) else PackedInt32Array()


## What the keeper thinks of you. Everybody's a stranger till the standings come over.
func attitude(_counter_id: String) -> int:
	return STRANGER


## Your haggle. Nobody has a skill sheet yet.
func haggle_skill() -> int:
	return 0


func _terms(counter: String) -> Array:
	var keeper := String(_counter.get(counter, {}).get("keeper", ""))
	return [int(_counter[counter]["at"]), attitude(counter), haggle_skill(), int(_street.get(keeper, 0)), 0]


## What the counter sells: [{id, name, stock, price, least, royals}], in the raws' order.
func wares(counter: String) -> Array:
	var out: Array = []
	if not _counter.has(counter):
		return out
	var v: PackedInt32Array = sim.callv("shelf", _terms(counter))
	for k in range(0, v.size() - 3, 4):
		var id := String(_id.get(v[k], ""))
		out.append({"id": id, "name": name_of(id), "stock": v[k + 1], "price": v[k + 2], "least": v[k + 3],
				"royals": row(id)[Item.ROYALS]})
	return out


## What it'd buy off you: [{id, name, count, stolen, check, offer, most, why}]. Empty for a counter
## that doesn't buy.
func wanted(counter: String) -> Array:
	var out: Array = []
	if not _counter.has(counter):
		return out
	var v: PackedInt32Array = sim.callv("pawn", _terms(counter) + [heat])
	for k in range(0, v.size() - 5, 6):
		var id := String(_id.get(v[k], ""))
		out.append({"id": id, "name": name_of(id), "count": v[k + 1], "stolen": v[k + 2] != 0, "check": v[k + 3],
				"offer": v[k + 4], "most": v[k + 5], "why": WONT[clampi(v[k + 3], 0, WONT.size() - 1)]})
	return out


## Whether this counter buys at all.
func buys(counter: String) -> bool:
	# asked of a thing nobody has, so nothing moves: a counter that buys says you're not carrying it
	return _counter.has(counter) and int(sim.call("sell", _counter[counter]["at"], -1, 1)[0]) != Sold.DOESNT_BUY


## One deal on the slider. `ware` is a row of wares() (buying) or wanted() (selling).
## Returns {struck, price, reach, effort, low, high}: low and high are the slider's two ends in coin.
func deal(counter: String, ware: Dictionary, buying: bool, slider: int) -> Dictionary:
	var t := _terms(counter)
	var worth: int = int(ware["royals"]) if buying else int(ware["offer"])
	var most: int = 0 if buying else int(ware["most"])
	var v: PackedInt32Array = sim.call("haggle", 1 if buying else 0, worth, most, t[1], t[2], t[3], t[4],
			clampi(slider, 0, SLIDE_MAX))
	return {"struck": v[0] != 0, "price": v[1], "reach": v[2], "effort": v[3], "low": v[4], "high": v[5]}


## Buy one at `price`. Returns the counter's line, in the tavern's words, and the purse after.
func buy(counter: String, id: String, price: int) -> Dictionary:
	var v: PackedInt32Array = sim.call("buy", _counter[counter]["at"], _at.get(id, -1), price)
	coin = v[1]
	var line := ""
	match v[0]:
		Bought.DONE:
			line = "PAID %dC FOR THE %s." % [price, name_of(id).to_upper()]
		Bought.OUT:
			line = "OUT OF STOCK."
		Bought.BROKE:
			line = "YOUR PURSE WILL NOT COVER IT."
		Bought.HEAVY:
			var l: PackedInt32Array = sim.call("pack_load")
			line = "TOO MUCH ON YOU ALREADY. %d OF %d DRAMS." % [l[0], l[1]]
		_:
			line = "NOT FOR SALE."
	return {"done": v[0] == Bought.DONE, "line": line}


## Sell one at `price`.
func sell(counter: String, id: String, price: int) -> Dictionary:
	var v: PackedInt32Array = sim.call("sell", _counter[counter]["at"], _at.get(id, -1), price)
	coin = v[1]
	var line := ""
	match v[0]:
		Sold.DONE:
			line = "SOLD THE %s FOR %dC." % [name_of(id).to_upper(), price]
		Sold.WORN:
			line = "TAKE IT OFF FIRST."
		Sold.DOESNT_BUY:
			line = "NOT BUYING."
		_:
			line = "YOU ARE NOT CARRYING IT."
	return {"done": v[0] == Sold.DONE, "line": line}


## What's on you: [{id, name, count, stolen, worn}], in the raws' order.
func carried() -> Array:
	var out: Array = []
	if sim == null:
		return out
	var v: PackedInt32Array = sim.call("pack")
	for k in range(0, v.size() - 3, 4):
		var id := String(_id.get(v[k], ""))
		out.append({"id": id, "name": name_of(id), "count": v[k + 1], "stolen": v[k + 2], "worn": v[k + 3] != 0})
	return out


## Into the pack, by the load rule. False if it wouldn't go (too heavy, or not a thing you carry).
func give(id: String, count: int = 1, stolen: bool = false) -> bool:
	if sim == null or not _at.has(id):
		return false
	return int(sim.call("pack_give", _at[id], count, 1 if stolen else 0)[0]) == 0


## [drams on you, drams you can carry].
func weight() -> Vector2i:
	if sim == null:
		return Vector2i.ZERO
	var l: PackedInt32Array = sim.call("pack_load")
	return Vector2i(l[0], l[1])


## What a save holds of this, and what goes with you through a door.
func keep() -> Dictionary:
	if sim != null:
		coin = int(sim.call("purse", 0))
		_pack = Array(sim.call("pack_keep"))
		_shelves = Array(sim.call("shelves_keep"))
	return {"coin": coin, "heat": heat, "pack": _pack.duplicate(), "shelves": _shelves.duplicate()}


func take(d: Dictionary) -> void:
	coin = int(d.get("coin", START_COIN))
	heat = int(d.get("heat", 0))
	_pack = d.get("pack", []) if d.get("pack") is Array else []
	_shelves = d.get("shelves", []) if d.get("shelves") is Array else []
	if sim != null:
		bind(sim)
