extends SceneTree
## Does lifting work (pickpocketing)? No cell, no art: the sim's lift rule across the bridge, the
## street's eyes, a coat out of pockets.json and the purse it ends up in.
##
##     godot --headless --path godot --script res://tools/lift_check.gd
##
## Crouched in the dark at a docker's back with a little craft and a little sneak, the hand comes
## away with some of his purse and the purse itself; in Master Venn's face under a lamp it's caught, and it goes down
## against you. Somebody else stood facing it sees it done. A coat that's been emptied says so.
## Says "lift check: ok" or what was wrong, exit 1 if anything was.

var wrong: PackedStringArray = []


func _init() -> void:
	_run.call_deferred()


func _has(trade: Trade, id: String) -> int:
	for c: Dictionary in trade.carried():
		if c["id"] == id:
			return int(c["count"])
	return 0


func _run() -> void:
	var world := Node3D.new()
	root.add_child(world)
	var player := CharacterBody3D.new()
	world.add_child(player)
	var cam := Camera3D.new()
	player.add_child(cam)
	var steel := Steel.open(player, cam, func(_a: Variant = null) -> void: pass, "lift_check", "Lift check")
	if steel == null:
		print("lift check: no sim -- %s" % SimBridge.why)
		quit(1)
		return
	world.add_child(steel)
	var sim := steel.sim

	# the rule itself, as tavern.hpp has it: craft against wits, a purse a quarter and a bit
	var r: PackedInt32Array = sim.call("lift", 20, 8, 0, 0, 14)
	if r != PackedInt32Array([0, 6, 1]):
		wrong.append("lift(20 craft, 8 wits, even, 14c) came back %s" % [r])
	r = sim.call("lift", 0, 8, 0, 0, 14)
	if r[0] != 1 or r[1] != 0:
		wrong.append("no craft against 8 wits, even: %s, not caught" % [r])
	r = sim.call("lift", 0, 8, 0, 60, 14)
	if r[0] != 0:
		wrong.append("no craft, but he hasn't a hope of reading you: %s, still caught" % [r])
	r = sim.call("lift", 40, 30, 90, 0, 14)
	if r[0] != 1:
		wrong.append("a master's wits in a lamp pool staring at you didn't catch 40 craft (%s)" % [r])

	var ring := Ring.new()
	if not ring.bind(sim):
		wrong.append("the ring won't bind")
	var sheet := Sheet.new()
	sheet.start = {"origin": "hesk"}
	sheet.bind(sim)
	# Hesk has no hands for it: at arm's length anybody reads you, and the sim wants some craft
	# and some sneak before the docker's own wits are beaten. A start of your own could have both.
	sim.call("skills_add", "cracksmanship".to_utf8_buffer(), 10)
	sim.call("skills_add", "skyrunning".to_utf8_buffer(), 20)
	if sheet.level("cracksmanship") != 10:
		wrong.append("cracksmanship didn't go on (%d)" % sheet.level("cracksmanship"))
	var trade := Trade.new()
	if not trade.bind(sim):
		wrong.append("the sim has no pack in it")
	var search := Search.new()
	var street := Street.new()
	street.ring = ring
	street.steel = steel
	street.sheet = sheet
	street.namer = func(tags: Dictionary) -> String: return String(tags.get("name", "Somebody"))
	world.add_child(street)

	# a docker with his back to you in the dark, crouched at his elbow; Venn facing you under a lamp
	var docker := Node3D.new()
	world.add_child(docker)
	docker.global_position = Vector3(0, 0, 1.0)
	docker.rotation.y = 0.0     # facing +z, away from you
	var venn := Node3D.new()
	world.add_child(venn)
	venn.global_position = Vector3(3, 0, 1.0)
	venn.rotation.y = PI        # facing -z
	var by := Node3D.new()      # somebody stood over by the wall
	world.add_child(by)
	by.global_position = Vector3(0, 0, 40.0)
	by.rotation.y = PI
	street._people = [
		{"node": docker, "tags": {"id": "docker_0", "job": "serf", "name": "Bram"}, "beat": [], "yaw": 0.0},
		{"node": venn, "tags": {"id": "venn_1", "who": "venn", "job": "trade", "name": "Master Venn"}, "beat": [], "yaw": PI},
		{"node": by, "tags": {"id": "by_2", "job": "maritime", "name": "A mate"}, "beat": [], "yaw": PI},
	]
	street._player = player
	street._sight = [0]
	var lit := [0]
	street.light_on = func() -> int: return lit[0]
	street.noise = 0
	street.crouched = true
	player.global_position = Vector3(0, 0, 0.2)

	var key := search.pocket("lift_check", street._people[0]["tags"])
	if search.coin(key) != 14 or search.wits(street._people[0]["tags"]) != 8:
		wrong.append("a serf's coat holds %dc and he has %d wits, not 14 and 8" % [search.coin(key), search.wits(street._people[0]["tags"])])
	var purse := trade.coin
	var heat := int(ring.heard(0)[0])
	var got := street.lift(0, search, key, trade)
	if got["caught"] or int(got["coin"]) <= 0 or trade.coin != purse + int(got["coin"]):
		wrong.append("at a docker's back in the dark: %s, purse %d from %d" % [got, trade.coin, purse])
	if String(got["item"]).to_upper() != "PURSE" or _has(trade, "purse") != 1 or _has(trade, "knife") != 0:
		wrong.append("the small thing that came away was '%s', %d purse and %d knife in the pack" % [got["item"],
				_has(trade, "purse"), _has(trade, "knife")])
	if got["seen"] or int(ring.heard(0)[0]) != heat:
		wrong.append("nobody saw it and still %s, %d on you" % [got["line"], int(ring.heard(0)[0])])
	if not String(got["line"]).begins_with("LIFTED %dC AND PURSE OFF BRAM." % int(got["coin"])):
		wrong.append("it said %s" % got["line"])

	# again and again, till there's nothing for the hand
	for n in 12:
		got = street.lift(0, search, key, trade)
	if String(got["line"]) != "BRAM HAS NOTHING ON THEM.":
		wrong.append("a coat that's been had says %s (%dc left)" % [got["line"], search.coin(key)])

	# somebody facing it from across the way, close and lit: the hand's made out, and it's said
	key = search.pocket("lift_check", street._people[0]["tags"])
	search.holds[key]["coin"] = 10
	by.global_position = Vector3(0, 0, 3.0)
	street._sight = [0, 2]
	lit[0] = 70
	street.noise = 30
	got = street.lift(0, search, key, trade)
	if not got["caught"] and not got["seen"]:
		wrong.append("lifted in front of a mate under a lamp and nobody saw: %s" % [got])

	# Venn, in his face, in the light, upright: caught, and on you
	street.crouched = false
	street._sight = [1]
	player.global_position = Vector3(3, 0, 0.3)
	heat = int(ring.heard(0)[0])
	var vkey := search.pocket("lift_check", street._people[1]["tags"])
	if search.coin(vkey) != 300 or search.wits(street._people[1]["tags"]) != 30:
		wrong.append("Venn's coat holds %dc and he has %d wits" % [search.coin(vkey), search.wits(street._people[1]["tags"])])
	got = street.lift(1, search, vkey, trade)
	if not got["caught"] or search.coin(vkey) != 300:
		wrong.append("in Venn's face under a lamp: %s, %dc left on him" % [got, search.coin(vkey)])
	if String(got["line"]) != "MASTER VENN WAS WATCHING YOUR HANDS.":
		wrong.append("caught by Venn it said %s" % got["line"])
	if int(ring.heard(0)[0]) <= heat:
		wrong.append("caught in the act and nothing on your name (%d)" % int(ring.heard(0)[0]))

	# at arm's length the map's sight line doesn't come into it (Tavern::noticeBy's reach clause):
	# a shipwright stood face-on two squares off, a post between, under a lamp, still feels the hand
	await _reach_case(street, search, trade, world, lit)

	# it goes through a door and into a save with the rest of what's been had
	var kept := search.keep()
	var back := Search.new()
	back.take_back(kept)
	if back.coin(vkey) != 300 or not back.holds.has(key):
		wrong.append("the coats didn't come through a save")

	street.map = null
	if wrong.is_empty():
		print("lift check: ok")
		quit(0)
	else:
		for w in wrong:
			print("lift check: ", w)
		quit(1)


## A floor and a post out at x 20, baked into a map of the sim's own, and a hand put in a coat
## across the post: the map says no line, the reach says it doesn't need one.
func _reach_case(street: Street, search: Search, trade: Trade, world: Node3D, lit: Array) -> void:
	var ground := StaticBody3D.new()
	world.add_child(ground)
	for b: Array in [[Vector3(20.25, -0.25, 1.35), Vector3(4.5, 0.5, 4.5)],   # the floor
			[Vector3(20.25, 1.5, 1.35), Vector3(0.9, 3.0, 0.9)]]:               # the post, one square
		var shape := CollisionShape3D.new()
		var box := BoxShape3D.new()
		box.size = b[1]
		shape.shape = box
		shape.position = b[0]
		ground.add_child(shape)
	await physics_frame
	await physics_frame
	var you := Vector3(20.25, 0.0, 0.45)
	var him := Vector3(20.25, 0.0, 2.25)
	var m := SimMap.bake(WalkGrid.new(world.get_world_3d().direct_space_state), [["you", you], ["him", him]])
	if not m.hand_to(street.ring.sim):
		wrong.append("the little map with the post didn't go to the sim")
		return
	street.map = m
	var wright := Node3D.new()
	world.add_child(wright)
	wright.global_position = him
	wright.rotation.y = 0.0   # facing -z, at you
	street._people.append({"node": wright, "tags": {"id": "wright_3", "job": "maritime", "name": "Harl"},
			"beat": [], "yaw": 0.0})
	var i := street._people.size() - 1
	street._sight = [i]
	street._player.global_position = you
	street.crouched = false
	street.noise = 0
	lit[0] = 70
	street._put(i)
	var raw: PackedInt32Array = street.ring.sim.call("notice_by", i, 70, 0, 0, 0, 0)
	if raw.size() < 7 or raw[4] != 0 or raw[6] > 512:
		wrong.append("the post should be between them two squares apart on the map: %s" % [raw])
	var key := search.pocket("lift_check", street._people[i]["tags"])
	var craft := street.sheet.level("cracksmanship")
	var got := street.lift(i, search, key, trade)
	if not got["caught"]:
		wrong.append("face-on at arm's length under a lamp, %d craft against a shipwright's %d wits, the post " \
				% [craft, search.wits(street._people[i]["tags"])] + "blinded him: %s" % [got])
	elif String(got["line"]) != "HARL WAS WATCHING YOUR HANDS.":
		wrong.append("caught across the post it said %s" % got["line"])
	if Front.cased_about(String(got["line"]), String(got.get("name", ""))) != "Harl was watching your hands.":
		wrong.append("on the glass it reads %s" % Front.cased_about(String(got["line"]), String(got.get("name", ""))))
	if Front.cased_about("LIFTED 11C AND PURSE OFF HARL.", "Harl") != "Lifted 11c and purse off Harl.":
		wrong.append("the lifted line cases to %s" % Front.cased_about("LIFTED 11C AND PURSE OFF HARL.", "Harl"))
	if Front.cased_about("LIFTED 3C OFF MASTER VENN, AND SEEN.", "Master Venn") != "Lifted 3c off Master Venn, and seen.":
		wrong.append("Venn's comes out %s" % Front.cased_about("LIFTED 3C OFF MASTER VENN, AND SEEN.", "Master Venn"))
