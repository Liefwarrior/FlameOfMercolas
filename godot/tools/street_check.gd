extends SceneTree
## Does the street's money go round? No cell, no art: the street's purses across the bridge
## (game/ward.gd over native/src/sim/street_economy.cpp), a counter paying into a keeper's coat,
## and the street coming back out of a save.
##
##     godot --headless --path godot --script res://tools/street_check.gd
##
## A sailor with 14c eats at the Hardtack at seven, works the boats, drinks at the Gull after five
## and pays for a bed on the guest floor at ten. Five wastrels with nothing take the Mission's four
## cots and one of them's out on the quay, after a day begging off the dockers. Bread bought across Crumb's counter goes in Crumb's coat.
## A day on, the coin adds up, and the street that comes back out of keep() is the one that went in.
## Says "street check: ok" or what was wrong, exit 1 if anything was.

var wrong: PackedStringArray = []


func _init() -> void:
	_run.call_deferred()


func _run() -> void:
	var world := Node3D.new()
	root.add_child(world)
	var player := CharacterBody3D.new()
	world.add_child(player)
	var cam := Camera3D.new()
	player.add_child(cam)
	var steel := Steel.open(player, cam, func(_a: Variant = null) -> void: pass, "street_check", "Street check")
	if steel == null:
		print("street check: no sim -- %s" % SimBridge.why)
		quit(1)
		return
	world.add_child(steel)
	var sim := steel.sim

	var ward := Ward.new()
	if not ward.bind(sim):
		print("street check: the street won't bind")
		quit(1)
		return
	if ward.houses.size() < 7:
		wrong.append("only %d houses read off the raws" % ward.houses.size())

	var cell := "quay"
	var sailor := ward.join(cell, {"id": "p3", "job": "maritime"}, 14)
	if sailor != "quay/p3":
		wrong.append("a body with no name keyed %s, not by cell and place" % sailor)
	ward.join("gull", {"id": "p0", "who": "venn", "job": "trade"}, 40)
	ward.join("mission", {"id": "p1", "who": "maell", "job": "clergy"}, 6)
	var crumb := ward.join("hardtack", {"id": "p2", "who": "crumb", "job": "shopkeeper"}, 10)
	if crumb != "crumb":
		wrong.append("a notable keyed %s, not by who they are" % crumb)
	for i in 3:   # somebody with coin for the beggars to work on, that isn't the sailor
		ward.join(cell, {"id": "d%d" % i, "job": "dockhand"}, 40)
	var poor: Array = []
	for i in 5:
		poor.append(ward.join(cell, {"id": "w%d" % i, "job": "wastrel"}, 0))
	ward.join(cell, {"id": "p3", "job": "maritime"}, 99)   # twice is once
	if int(ward.body(sailor).get("coin", -1)) != 14:
		wrong.append("joining again changed the sailor's purse: %s" % [ward.body(sailor)])
	if not ward.body("nobody").is_empty():
		wrong.append("somebody never joined has a body")

	ward.run_to(6)   # the first look starts the clock and owes nobody a past
	if int(ward.ledger().get("meals", -1)) != 0:
		wrong.append("the first look ran hours: %s" % [ward.ledger()])
	ward.run_to(7)
	if ward.doing_line(sailor) != "Eating, at the Hardtack Oven.":
		wrong.append("at seven the sailor's %s" % ward.doing_line(sailor))
	ward.run_to(10)
	if ward.doing_line(sailor) != "At work.":
		wrong.append("at ten the sailor's %s" % ward.doing_line(sailor))
	if ward.doing_line(poor[0]) != "Begging.":
		wrong.append("at ten a wastrel's %s" % ward.doing_line(poor[0]))
	ward.run_to(17)
	if not ward.doing_line(sailor).begins_with("Drinking"):
		wrong.append("at five the sailor's %s" % ward.doing_line(sailor))
	ward.run_to(22)
	if ward.doing_line(sailor) != "Asleep, on the Gull's guest floor.":
		wrong.append("at ten at night the sailor's %s (%s)" % [ward.doing_line(sailor), ward.body(sailor)])
	var cots := 0
	var rough := 0
	for k: String in poor:
		var line := ward.doing_line(k)
		if line == "Asleep, on the Mission's cots.":
			cots += 1
		elif line.begins_with("Sleeping rough"):
			rough += 1
	if cots != 4 or rough != 1:
		wrong.append("five with nothing: %d on cots, %d rough, not 4 and 1" % [cots, rough])
	if not ward.state_line(sailor).ends_with("on them."):
		wrong.append("the sailor's state reads %s" % ward.state_line(sailor))
	var lines := ward.street_lines()
	if lines.is_empty() or not String(lines[-1]).begins_with("1 sleeping rough"):
		wrong.append("the street lines: %s" % [lines])

	# a counter pays into the keeper's coat
	var trade := Trade.new()
	if trade.bind(sim):
		trade.ward = ward
		trade.coin = 50
		sim.call("purse", 50 - int(sim.call("purse", 0)))
		var counter := trade.counter_of({"who": "crumb"})
		if counter.is_empty():
			wrong.append("no counter for Crumb")
		else:
			var before := int(ward.body(crumb)["coin"])
			var got := trade.buy(counter, "bread", 2)
			if not got["done"]:
				wrong.append("couldn't buy bread off Crumb: %s" % got["line"])
			elif int(ward.body(crumb)["coin"]) != before + 2:
				wrong.append("2c across the counter left Crumb's coat at %d, from %d" % [ward.body(crumb)["coin"], before])
	else:
		wrong.append("the trade won't bind")

	# a hand in the coat
	var had := int(ward.body("venn")["coin"])
	if ward.take("venn", 3) != mini(3, had) or int(ward.body("venn")["coin"]) != had - mini(3, had):
		wrong.append("a hand in Venn's coat came away wrong")

	# a day on: what's held is what was minted, less what was sunk
	ward.run_to(24 + 22)
	var l := ward.ledger()
	if int(l["minted"]) - int(l["sunk"]) != int(l["held"]):
		wrong.append("the money doesn't add up a day on: %s" % [l])

	# out of a save and back
	var kept := ward.keep()
	var sailor_was := ward.body(sailor)
	ward.run_to(24 + 23)
	var again := Ward.new()
	again.take_back(kept)
	if not again.bind(sim):
		wrong.append("the kept street won't bind")
	elif again.body(sailor) != sailor_was or again.clock != 24 + 22:
		wrong.append("the street came back as %s at %d, not %s at %d" % [again.body(sailor), again.clock, sailor_was, 24 + 22])

	if wrong.is_empty():
		print("street check: ok -- %s" % [ward.ledger()])
		quit(0)
	else:
		for w in wrong:
			print("street check: " + w)
		quit(1)

