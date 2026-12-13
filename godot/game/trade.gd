class_name Trade
extends RefCounted
## Your purse, what you carry, and the ward's counters.
##
## The things are content/raws/items, the counters content/raws/shops, both read by the sim itself
## (native/godot/gdext_trade.cpp: items_load, shops_load, shelf, pawn, buy, sell, haggle). The
## prices are the sim's: the thing's own royals, what the keeper thinks of you, the haggle gap, and
## for a sale what the counter pays and whether it'll touch stolen goods. What's kept here is what
## goes with you from cell to cell, because every cell has a sim of its own: the purse, and the
## pack and the shelves as the sim's own save images.
##
## Your haggle is STREETWISE off the sheet, and a keeper's guild moves the price by where you
## stand with it (faction.hpp's guildPricePercent). Every deal struck is a deed done to one of
## theirs: at their price it warms the guild a little, a fair haggle a little less, a hard one cools
## it, and a haggle that had to be argued works your streetwise. Every keeper is still a stranger to
## you personally till the ward's own ledger comes over.

enum Item { DRAMS, ROYALS, SLOT, WEAPON, LO, HI, GRIP, DR, HEAT, FIXED, SACK, USES, CATEGORY }   # item()
enum Bought { DONE, OUT, BROKE, HEAVY, NOT_HERE }       # buy()'s first number
enum Sold { DONE, NOT_CARRIED, WORN, DOESNT_BUY }      # sell()'s
enum Check { ALLOWED, STOLEN, HOT, TAXED, HOSTILE }    # shops.hpp's SaleCheck, pawn()'s fourth
enum Used { DONE, NONE, NO_USE, WELL }                  # pack_use()'s first
enum Slot { NONE, HAND, BODY, HEAD, FEET, TRINKET, OFF_HAND, HANDS }   # items.hpp's ItemSlot

const ITEM_FILES := ["items/items.json", "items/items_consumables.json", "items/items_gear.json",
		"items/items_apothecary.json", "items/items_artifacts.json"]   # the sim's own order (items.hpp)
const SHOP_FILES := ["shops/shops.json", "shops/shops_extra.json"]
const START_COIN := 40    # tavern.hpp's kPlayerStartingCoin
const START_PICKS := 5    # lockpick.hpp's kStartingPicks: what a body starts the game carrying
const STRANGER := 2       # barks.hpp's Attitude: hostile, cold, neutral, warm, friend, kin
const SLIDE_MAX := 100    # barter.hpp's kHaggleSlideMax
## The worn rows the way the pack lists them, and what each is called there (items.hpp's
## kSlotScreenOrder and itemSlotShortWord).
const SLOTS := [Slot.HAND, Slot.OFF_HAND, Slot.HEAD, Slot.BODY, Slot.HANDS, Slot.FEET, Slot.TRINKET]
const SLOT_WORD := {Slot.HAND: "HAND", Slot.OFF_HAND: "OFF-HAND", Slot.HEAD: "HEAD", Slot.BODY: "BODY",
		Slot.HANDS: "HANDS", Slot.FEET: "FEET", Slot.TRINKET: "TRINKET"}
const GROUPS := ["WEAPONS", "ARMOUR", "CONSUMABLES", "GEAR", "GOODS"]   # itemCategoryName, in sort order
const STRINGS := ["MIGHT", "AGILITY", "VIGOR", "WIT"]                    # attributes.hpp's order
## What a counter says when it won't buy a thing off you, by the sale check (shops.cpp's own lines).
const WONT := ["", "NOT TOUCHING STOLEN GOODS. TAKE IT TO FENNER.", "WATCH PAPER IS OUT ON YOU. COME BACK WHEN IT COOLS.",
		"THE WATCH IS ASKING AROUND. YOU TAKE LESS.", "NOT BUYING OFF YOU. GET OUT."]

var sim: Object
var coin := START_COIN
var sheet: Sheet           # your skills: STREETWISE is your haggle
var standing: Standing     # the guilds: what a keeper's guild thinks of you moves the price
var _guild: Dictionary = {}    # counter id -> the keeper's guild, learned when you step up to it
var _with: Dictionary = {}     # and the keeper themselves (their tags), for what they think of you
var fresh := true          # nothing carried in: a body just starting out, who gets the picks
var heat := 0              # what the Watch thinks of you, for a pawnbroker's ears. The street's to set
var _pack: Array = []      # the sim's image of what you carry, between cells
var _shelves: Array = []   # and of every counter's shelf
var _name: Dictionary = {}     # item id -> what the raws call it
var _at: Dictionary = {}       # item id -> its row in the sim
var _id: Dictionary = {}       # and back
var ward: Ward                 # the street: what you pay across a counter goes in the keeper's coat
var _counter: Dictionary = {}  # counter id -> {at, name, keeper}
var _keeps: Dictionary = {}    # keeper's notable id -> counter id
var _street: Dictionary = {}   # notable id -> their streetwise, the haggle they bring to a counter
var _raw: Dictionary = {}      # item id -> its row in the raws, for what the sim doesn't say (desc, the use's verb)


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
					_raw[r["id"]] = r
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
	elif fresh and _at.has("picks"):
		sim.call("pack_give", _at["picks"], START_PICKS, 0)
	fresh = false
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


## What the keeper thinks of you (game/social.gd): a stranger's NEUTRAL, a friend's a better
## price and somebody you've robbed won't deal at all.
func attitude(counter: String) -> int:
	var s := Social.here
	if s == null or not is_instance_valid(s) or not _with.has(counter):
		return STRANGER
	return s.attitude_of(_with[counter])


## Your haggle: STREETWISE, off the sheet.
func haggle_skill() -> int:
	return sheet.level("streetwise") if sheet != null else 0


## Who's behind the counter: the talk tells us when you step up to it, so their guild's terms apply.
func mark(counter: String, tags: Dictionary) -> void:
	_with[counter] = tags
	if standing != null:
		_guild[counter] = standing.faction_of(tags)


## The guild that runs this counter, "" if nobody's said.
func guild_of(counter: String) -> String:
	return String(_guild.get(counter, ""))


func guild_percent(counter: String) -> int:
	return standing.price(guild_of(counter)) if standing != null else 0


func _terms(counter: String) -> Array:
	var keeper := String(_counter.get(counter, {}).get("keeper", ""))
	return [int(_counter[counter]["at"]), attitude(counter), haggle_skill(), int(_street.get(keeper, 0)),
			guild_percent(counter)]


## A deal went through at the counter. `effort` is what the haggle came to (haggle()'s: 0 at their
## price, 1 fair, 2 hard). The guild hears of it, and an argued price works your streetwise. Returns
## the line if that was the one that raised it, else "".
func settled(counter: String, effort: int) -> String:
	var deed: int = [Standing.Deed.PAID_ASKING, Standing.Deed.HAGGLED_FAIR, Standing.Deed.HAGGLED_HARD][clampi(effort, 0, 2)]
	if standing != null:
		standing.deed(guild_of(counter), deed)
	if Social.here != null and is_instance_valid(Social.here) and _with.has(counter):
		Social.here.record(_with[counter], deed)   # and so does the keeper
	if effort > 0 and sheet != null:
		return sheet.use("streetwise", effort)
	return ""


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
			if ward != null:
				ward.pay(String(_counter[counter]["keeper"]), price)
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
			if ward != null:   # out of their coat, as far as it goes; the shop's float covers the rest
				ward.take(String(_counter[counter]["keeper"]), price)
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


## Coin into the purse (or out of it, negative) that isn't a deal: what's loose on a body or in a box.
func add_coin(n: int) -> void:
	if sim == null:
		coin += n
		return
	coin = int(sim.call("purse", n))


## How many of a thing you've got, worn or not.
func count(id: String) -> int:
	for c: Dictionary in carried():
		if c["id"] == id:
			return int(c["count"])
	return 0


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
	fresh = false
	coin = int(d.get("coin", START_COIN))
	heat = int(d.get("heat", 0))
	_pack = d.get("pack", []) if d.get("pack") is Array else []
	_shelves = d.get("shelves", []) if d.get("shelves") is Array else []
	if sim != null:
		bind(sim)


# ---------------------------------------------------------------- the pack
## What's on each worn row: {slot: id}, "" for a bare one.
func worn() -> Dictionary:
	var out := {}
	for slot: int in SLOTS:
		out[slot] = ""
	for r: Dictionary in carried():
		if r["worn"]:
			out[int(row(r["id"])[Item.SLOT])] = r["id"]
	return out


## What the pack shows of a thing: {id, name, desc, slot, group, drams, royals, dr, lo, hi, edge,
## verb, says}. `says` is what a use does ("MENDS 12, MIGHT +1 FOR 300 S"), "" for none.
func info(id: String) -> Dictionary:
	var v := row(id)
	if v.is_empty():
		return {}
	var raw: Dictionary = _raw.get(id, {})
	var use: Dictionary = raw.get("use", {}) if raw.get("use") is Dictionary else {}
	var says: PackedStringArray = []
	for e: Variant in use.get("effects", []):
		if not (e is Dictionary):
			continue
		var size := int(e.get("magnitude", 0))
		if String(e.get("effect", "")) == "vitality":
			says.append("%s %d" % ["MENDS" if size > 0 else "COSTS", absi(size)])
		else:
			says.append("%s %s%d FOR %d S" % [_string_word(String(e.get("param", ""))), "+" if size > 0 else "-",
					absi(size), int(e.get("seconds", 0))])
	return {"id": id, "name": name_of(id), "desc": String(raw.get("desc", "")), "slot": v[Item.SLOT],
			"group": v[Item.CATEGORY], "drams": v[Item.DRAMS], "royals": v[Item.ROYALS], "dr": v[Item.DR],
			"lo": v[Item.LO], "hi": v[Item.HI], "edge": v[Item.WEAPON] == 4, "fixed": v[Item.FIXED] != 0,
			"sack": v[Item.SACK] != 0, "verb": String(use.get("verb", "")), "done": String(use.get("done", "")),
			"says": ", ".join(says)}


func _string_word(param: String) -> String:
	for w: String in STRINGS:
		if w.begins_with(param.to_upper().left(3)):
			return w
	return param.to_upper()


## The tavern's sheet line for a thing in the hand: "CUDGEL 7-9 IMPACT". Anything else is its name.
func sheet_line(id: String) -> String:
	var i := info(id)
	if i.is_empty():
		return ""
	if int(i["slot"]) != Slot.HAND:
		return String(i["name"]).to_upper()
	return "%s %d-%d %s" % [String(i["name"]).to_upper(), i["lo"], i["hi"], "EDGE" if i["edge"] else "IMPACT"]


## Put it on, or take it off if it's on (Tavern::wearItem's lines). {done, line, off: [ids taken off]}.
func wear(id: String) -> Dictionary:
	var i := info(id)
	if i.is_empty() or not carried().any(func(r: Dictionary) -> bool: return r["id"] == id):
		return {"done": false, "line": "NOTHING TO WEAR.", "off": []}
	if int(i["slot"]) == Slot.NONE or i["fixed"]:
		return {"done": false, "line": "THE %s IS NOT WORN." % String(i["name"]).to_upper(), "off": []}
	var was := worn()
	if was.values().has(id):
		sim.call("pack_bare", int(i["slot"]))
		return {"done": true, "line": "%s - OFF." % String(i["name"]).to_upper(), "off": [id]}
	sim.call("pack_wear", _at[id])
	var now := worn()
	var off: Array = []
	var line := ("IN HAND - %s." % sheet_line(id)) if int(i["slot"]) == Slot.HAND else "%s - ON." % String(i["name"]).to_upper()
	for slot: int in was:
		if not String(was[slot]).is_empty() and now[slot] != was[slot]:
			off.append(was[slot])
			if int(slot) != int(i["slot"]):
				line += " %s - OFF." % name_of(was[slot]).to_upper()
	return {"done": true, "line": line, "off": off}


## Bare a worn row. The id that was on it, or "".
func bare(slot: int) -> String:
	if sim == null:
		return ""
	return String(_id.get(int(sim.call("pack_bare", slot)), ""))


## Out of the pack, `count` of them. How many came out.
func drop(id: String, count: int = 1) -> int:
	if sim == null or not _at.has(id):
		return 0
	return int(sim.call("pack_drop", _at[id], count))


## Eat it, drink it, bind it. {done, hp, holds: [[string, size, seconds]], line}: hp is what it
## mended you to, and the holds are the caller's to lay (game/craft.gd keeps them).
func use(id: String, hp: int, hp_max: int) -> Dictionary:
	var i := info(id)
	var v: PackedInt32Array = sim.call("pack_use", _at.get(id, -1), hp, hp_max) if sim != null else PackedInt32Array([1, hp])
	var holds: Array = []
	for k in range(2, v.size() - 2, 3):
		holds.append([v[k], v[k + 1], v[k + 2]])
	var line := ""
	match v[0]:
		Used.DONE:
			line = "%s - %s. %s." % [String(i.get("done", "")) if not String(i.get("done", "")).is_empty() else "USED",
					String(i["name"]).to_upper(), i["says"]]
		Used.NO_USE:
			line = "THE %s HAS NO USE." % String(i.get("name", id)).to_upper()
		Used.WELL:
			line = "YOU ARE WELL ALREADY."
		_:
			line = "NOTHING TO USE."
	return {"done": v[0] == Used.DONE, "hp": v[1], "holds": holds, "line": line}

