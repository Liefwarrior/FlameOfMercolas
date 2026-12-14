extends SceneTree
## A room at the Gull: no cell, no art. Venn lets the north-west room for 12 and it's yours till noon
## after. Its bed's yours to sleep in and its box opens to you, the other three rooms stay the
## masters', and the chambermaid and the master keep their own hours on the floor.
##
##     godot --headless --path godot --script res://tools/lodging_check.gd
##
## Says "lodging check: ok" or what was wrong, exit 1 if anything was.

var wrong: PackedStringArray = []
var now := [0]


func _init() -> void:
	_run.call_deferred()


## The purse to just so much: through the sim, the way loose coin goes in.
func _purse(trade: Trade, n: int) -> void:
	trade.add_coin(n - trade.coin)


func _run() -> void:
	var world := Node3D.new()
	root.add_child(world)
	var player := CharacterBody3D.new()
	world.add_child(player)
	var cam := Camera3D.new()
	player.add_child(cam)
	var steel := Steel.open(player, cam, func(_a: Variant = null) -> void: pass, "lodging_check", "Lodging check")
	if steel == null:
		print("lodging check: no sim -- %s" % SimBridge.why)
		quit(1)
		return
	world.add_child(steel)
	var sim := steel.sim

	var ward := Ward.new()
	if not ward.bind(sim):
		wrong.append("the street won't bind")
	var venn := ward.join("gull", {"id": "p0", "who": "venn", "job": "trade"}, 40)
	ward.run_to(0)
	var trade := Trade.new()
	if not trade.bind(sim):
		wrong.append("the trade won't bind")
	trade.ward = ward

	var lodging := Lodging.new()
	lodging.clock = func() -> int: return now[0]
	if lodging.keeper != "venn" or lodging.price != 12 or lodging.room != "nw":
		wrong.append("the rent off the raws: %s, %d, %s" % [lodging.keeper, lodging.price, lodging.room])

	# short of the price: nothing changes hands
	_purse(trade, 5)
	now[0] = 22
	var said := lodging.rent(trade)
	if not said.begins_with("Rooms are 12") or lodging.has() or trade.coin != 5:
		wrong.append("five coin got %s (%s, %dc left)" % [said, lodging.has(), trade.coin])

	# paid at ten at night: yours till noon tomorrow, and the 12 is in Venn's coat
	_purse(trade, 50)
	var before := int(ward.body(venn).get("coin", 0))
	said = lodging.rent(trade)
	if not said.begins_with("Twelve") or trade.coin != 38:
		wrong.append("renting at ten got %s with %dc left" % [said, trade.coin])
	if lodging.until != 36:
		wrong.append("ten at night's room runs out at %d, not noon after (36)" % lodging.until)
	if int(ward.body(venn).get("coin", 0)) != before + 12:
		wrong.append("Venn's coat went %d to %s" % [before, ward.body(venn)])
	if not lodging.yours("nw") or lodging.yours("sw") or lodging.yours(""):
		wrong.append("whose room's whose: nw %s, sw %s" % [lodging.yours("nw"), lodging.yours("sw")])
	said = lodging.rent(trade)
	if not said.begins_with("You've got the north-west room") or trade.coin != 38:
		wrong.append("asking twice got %s and %dc left" % [said, trade.coin])

	# the beds: yours, a master's, and yours with nobody's said who's got it
	var rest := Rest.new()
	var beds := {}
	for b: Dictionary in rest.beds("gull_rooms"):
		beds[String(b["name"])] = b
	if beds.size() != 4:
		wrong.append("%d beds on the guest floor, not 4" % beds.size())
	elif Rest.whose(beds["bed_nw"], null, lodging) != "" or Rest.whose(beds["bed_sw"], null, lodging) != Rest.NOT_YOURS \
			or Rest.whose(beds["bed_nw"], null) != Rest.NOT_YOURS:
		wrong.append("the guest floor's beds don't go by the room")

	# the boxes: yours opens, a master's stays shut
	var search := Search.new()
	var boxes: Array = search.stashes("gull_rooms")
	if boxes.size() != 4:
		wrong.append("%d strongboxes on the guest floor, not 4" % boxes.size())
	for rec: Dictionary in boxes:
		var k := search.stash("gull_rooms", rec)
		if not search.locked(k):
			wrong.append("%s isn't locked" % rec["name"])
		if lodging.yours(String(rec.get("room", ""))):
			search.unlock(k)
		if search.locked(k) == (String(rec["name"]) == "box_nw"):
			wrong.append("%s locked is %s with the north-west room yours" % [rec["name"], search.locked(k)])

	# noon comes and it's gone; a morning's rent runs out the same day
	now[0] = 36
	if lodging.has() or lodging.yours("nw"):
		wrong.append("the room's still yours at noon")
	now[0] = 57
	_purse(trade, 12)
	lodging.rent(trade)
	if lodging.until != 60 or trade.coin != 0:
		wrong.append("nine in the morning's room runs out at %d with %dc left" % [lodging.until, trade.coin])
	var back := Lodging.new()
	back.take_back(lodging.keep())
	if back.until != lodging.until:
		wrong.append("the room didn't come back out of a save")

	# asked at the counter: Venn has the room on his list, Crumb doesn't
	var talk := Talk.new()
	talk.lodging = lodging
	talk.trade = trade
	if not talk.topics_for({"who": "venn"}).has(Talk.ROOM) or talk.topics_for({"who": "crumb"}).has(Talk.ROOM):
		wrong.append("who lets a room: %s" % [talk.topics_for({"who": "venn"})])
	if talk.title_of(Talk.ROOM) != "A room for the night (12c)":
		wrong.append("the ask reads %s" % talk.title_of(Talk.ROOM))
	if String(talk.ask({"who": "venn"}, Talk.ROOM).get("text", "")).is_empty():
		wrong.append("Venn says nothing about the room")

	# the floor's hours: the maid's day, the master's night
	for t: Array in [[8, 7, 21, true], [21, 7, 21, false], [6, 7, 21, false], [23, 21, 7, true], [3, 21, 7, true],
			[7, 21, 7, false], [12, 0, 0, true]]:
		if Ward.about(t[0], t[1], t[2]) != t[3]:
			wrong.append("%d in %d to %d isn't %s" % t)

	if wrong.is_empty():
		print("lodging check: ok")
		quit(0)
	else:
		for w in wrong:
			print("lodging check: " + w)
		quit(1)
