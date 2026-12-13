extends SceneTree
## Does the thievery hold (game/contraband.gd)? No cell, no art: the sim's ledger, sack and bale
## across the bridge, the street's eyes, the stashes out of searches.json and the stands out of
## stands_cells.json.
##
##     godot --headless --path godot --script res://tools/thief_check.gd
##
## A box in a room that isn't yours, nobody about: a burglary, its loot, THEIRS in the pack, the
## piece in the sack and the roofs warmer by the old build's 6. The same with somebody facing
## you under a lamp: seen, and 18 on you. A boot through a lid with somebody near: heard. A hand
## in Venn's coat that he catches: the Merchant Row has it against you. A bottle off the Gull's
## counter, quiet and then seen; rope off the cobbles that's nobody's. Leaned on with nothing
## behind you, and after a Cutpurse's rung. The fence at the rate. A rat skinned, the Flame's
## mark on it, a watchman paying 5 a scalp. A bale out of the snug and out of the house for 22.
## Says "thief check: ok" or what was wrong, exit 1 if anything was.

var wrong: PackedStringArray = []


func _init() -> void:
	_run.call_deferred()


func _stolen(trade: Trade, id: String) -> Vector2i:
	for c: Dictionary in trade.carried():
		if c["id"] == id:
			return Vector2i(int(c["count"]), int(c["stolen"]))
	return Vector2i.ZERO


func _rec(search: Search, cell: String, name: String) -> Dictionary:
	for r: Dictionary in search.stashes(cell):
		if r["name"] == name:
			return r
	return {}


func _run() -> void:
	Hooks.reset()
	var world := Node3D.new()
	root.add_child(world)
	var player := CharacterBody3D.new()
	world.add_child(player)
	var cam := Camera3D.new()
	player.add_child(cam)
	var steel := Steel.open(player, cam, func(_a: Variant = null) -> void: pass, "thief_check", "Thief check")
	if steel == null:
		print("thief check: no sim -- %s" % SimBridge.why)
		quit(1)
		return
	world.add_child(steel)
	var sim := steel.sim
	var ring := Ring.new()
	if not ring.bind(sim):
		wrong.append("the ring won't bind")
	var crimes := ring.crimes
	var sheet := Sheet.new()
	sheet.start = {"origin": "hesk"}
	sheet.bind(sim)
	var trade := Trade.new()
	trade.bind(sim)
	var standing := Standing.new()
	standing.sheet = sheet
	if not standing.bind(sim):
		wrong.append("the standings won't bind")
	var search := Search.new()
	var street := Street.new()
	street.ring = ring
	street.steel = steel
	street.sheet = sheet
	street.namer = func(tags: Dictionary) -> String: return String(tags.get("name", "Somebody"))
	world.add_child(street)
	var lit := [0]
	street.light_on = func() -> int: return lit[0]
	street.noise = 0
	street.crouched = true
	var mate := Node3D.new()     # a mate stood facing you across the room
	world.add_child(mate)
	var venn := Node3D.new()
	world.add_child(venn)
	venn.global_position = Vector3(3, 0, 1.0)
	venn.rotation.y = PI
	street._people = [
		{"node": mate, "tags": {"id": "mate_0", "job": "maritime", "name": "A mate"}, "beat": [], "yaw": PI},
		{"node": venn, "tags": {"id": "venn_1", "who": "venn", "job": "trade", "name": "Master Venn"}, "beat": [], "yaw": PI},
		{"node": Node3D.new(), "tags": {"id": "bram_2", "job": "serf", "name": "Bram"}, "beat": [], "yaw": 0.0},
		{"node": Node3D.new(), "tags": {"id": "finch_3", "who": "finch", "job": "trade", "name": "Finch"}, "beat": [], "yaw": 0.0},
		{"node": Node3D.new(), "tags": {"id": "watch_4", "job": "watch", "name": "Watchman"}, "beat": [], "yaw": 0.0},
		{"node": Node3D.new(), "tags": {"id": "maell_5", "who": "maell", "job": "clergy", "name": "Father Maell"}, "beat": [], "yaw": 0.0},
	]
	street._player = player
	street._sight = []
	player.global_position = Vector3(0, 0, 0)

	var thief := Contraband.new()
	thief.trade = trade
	thief.crimes = crimes
	thief.ring = ring
	thief.standing = standing
	thief.sheet = sheet
	thief.street = street
	thief.search = search
	thief.steel = steel
	thief.people = street._people
	thief.cell = "gull_rooms"
	var hour := [20]
	thief.clock = func() -> int: return hour[0]
	if not thief.bind(sim):
		wrong.append("no goods_rules across the bridge")
		_done()
		return
	world.add_child(thief)
	thief.open_cell()
	var rules := thief.rules
	if rules[Contraband.Rule.BALE_PAY] != 22 or rules[Contraband.Rule.FORCE_NOISE] != 88 or rules[Contraband.Rule.BALE_UNITS] != 3:
		wrong.append("the goods' numbers came back %s" % [rules])

	_lean(thief, crimes, standing, street, trade, false)   # nothing behind you yet: no rung, no heat
	_burgle(thief, search, trade, crimes, standing, street, mate, lit)
	_force(thief, search, trade, crimes, ring, street)
	_lift(thief, search, trade, standing, street, player)
	street.crouched = true
	street._sight = []
	player.global_position = Vector3.ZERO
	_stands(thief, trade, crimes, street, world, player, cam)
	thief.cell = "gilded_gull"
	if thief.handle_bale()["line"] != "IT IS NOT YOURS TO PICK UP." or thief.carrying():
		wrong.append("a stranger was handed a bale")
	thief.cell = "gull_rooms"
	if bool(thief.answer(Contraband.T_FENCE, street._people[3]["tags"])["ok"]) or crimes.loot() <= 0:
		wrong.append("the fence bought off somebody with no rung on the roofs")
	_join(sim, standing)
	_fence(thief, trade, crimes, standing)
	_lean(thief, crimes, standing, street, trade, true)
	_scalps(thief, steel, trade, standing, world, player)
	_bales(thief, trade, crimes, hour)
	_saves(thief)
	_done()


func _done() -> void:
	if wrong.is_empty():
		print("thief check: ok")
		quit(0)
	else:
		for w in wrong:
			print("thief check: ", w)
		quit(1)


## Two of the Gull's room boxes: one with nobody about, one with a mate facing you under a lamp.
func _burgle(thief: Contraband, search: Search, trade: Trade, crimes: Crimes, standing: Standing,
		street: Street, mate: Node3D, lit: Array) -> void:
	var k := search.stash("gull_rooms", _rec(search, "gull_rooms", "box_sw"))
	if not bool(search.holds[k]["owned"]) or not bool(search.rows(k)[0]["theirs"]):
		wrong.append("a room box's things aren't theirs: %s" % [search.holds[k]])
	var roofs := standing.standing(Contraband.ROOFS)
	var heat := crimes.heat()
	var got := search.take(k, "letter", trade)
	print("  burgle, nobody about: ", got["line"])
	if not got["done"] or not String(got["line"]).contains("THEIRS. CRACKED IT - 1 PIECE") or String(got["line"]).contains("SEEN"):
		wrong.append("a quiet burglary said %s" % got["line"])
	if crimes.tally(Crimes.Act.BURGLE) != 1 or crimes.heat() != heat or crimes.loot() != 1:
		wrong.append("after it: %d burglaries, heat %d from %d, %d loot" % [crimes.tally(Crimes.Act.BURGLE),
				crimes.heat(), heat, crimes.loot()])
	if _stolen(trade, "letter") != Vector2i(1, 1):
		wrong.append("the letter's in the pack as %s, not one and theirs" % [_stolen(trade, "letter")])
	if standing.standing(Contraband.ROOFS) - roofs != crimes.rule[Crimes.Rule.STANDING_BURGLE]:
		wrong.append("the roofs moved %d on a burglary, not %d" % [standing.standing(Contraband.ROOFS) - roofs,
				crimes.rule[Crimes.Rule.STANDING_BURGLE]])
	got = search.take(k, "artifact", trade)
	if not got["done"] or thief.held(Contraband.Good.ARTIFACT) != 1 or not String(got["line"]).contains("INTO THE SACK"):
		wrong.append("the piece didn't go in the sack: %s, %d in it" % [got["line"], thief.held(Contraband.Good.ARTIFACT)])
	got = search.take_coin(k, trade)
	if crimes.tally(Crimes.Act.BURGLE) != 1 or not got["done"]:
		wrong.append("the same box went down twice (%d), or the coin didn't come: %s" % [crimes.tally(Crimes.Act.BURGLE), got])

	# your own room's box is yours
	var own := search.stash("gull_rooms", _rec(search, "gull_rooms", "box_nw"))
	var lodging := Lodging.new()
	lodging.room = "nw"
	lodging.until = 1 << 30
	lodging.clock = func() -> int: return 0
	thief.lodging = lodging
	if thief.owned_box(own):
		wrong.append("your own room's box reads as somebody's")
	thief.lodging = null

	# a mate facing you a step off, under a lamp, you stood up
	mate.global_position = Vector3(0, 0, -1.2)
	mate.rotation.y = 0.0
	street._sight = [0]
	street.crouched = false
	lit[0] = 90
	street.noise = 30
	var se := search.stash("gull_rooms", _rec(search, "gull_rooms", "box_se"))
	heat = crimes.heat()
	# a cracksman of 20 now: two pieces, and his eye's 5c on top of the box's 14 (crackStrongbox)
	thief.sim.call("skills_add", Contraband.HANDS.to_utf8_buffer(), 20 - thief.sheet.level(Contraband.HANDS))
	var craft := thief.sheet.level(Contraband.HANDS)
	got = search.take(se, "bottle", trade)
	print("  burgle, a mate looking: ", got["line"])
	if not String(got["line"]).contains("CRACKED IT - 2 PIECES, AND SEEN") or crimes.tally(Crimes.Act.BURGLE) != 2:
		wrong.append("a burglary in front of a mate (cracksman %d) said %s" % [craft, got["line"]])
	if search.coin(se) != 14 + craft / 4:
		wrong.append("a cracksman of %d found %dc in a 14c box, not %d" % [craft, search.coin(se), 14 + craft / 4])
	if crimes.heat() - heat != crimes.heat_of(Crimes.Act.BURGLE):
		wrong.append("a seen burglary put %d on you, not %d" % [crimes.heat() - heat, crimes.heat_of(Crimes.Act.BURGLE)])


## The boot through box_ne's lid, heard and not.
func _force(thief: Contraband, search: Search, trade: Trade, crimes: Crimes, ring: Ring, street: Street) -> void:
	var lp := LockPanel.new()
	root.add_child(lp)
	lp.search = search
	lp.trade = trade
	lp.heard = thief.lid_heard
	var said := [""]
	lp.opened.connect(func(_k: String, line: String) -> void: said[0] = line)
	var ne := search.stash("gull_rooms", _rec(search, "gull_rooms", "box_ne"))
	lp.key = ne
	var heat := crimes.heat()
	lp._force()
	print("  forced with a mate by: ", said[0])
	if said[0] != "THE LID GOES. LOUDLY. SEEN." or crimes.heat() - heat != ring.rule[Ring.Rule.OFFENCE_HEAT]:
		wrong.append("a lid stove in a step from a mate said '%s' and put %d on you" % [said[0], crimes.heat() - heat])
	if search.locked(ne) or not bool(search.holds[ne].get("forced", false)):
		wrong.append("the forced box isn't open, or doesn't know it was forced")
	var got := search.take(ne, "artifact", trade)
	if not String(got["line"]).contains("AND SEEN, AND IT SHOWS"):
		wrong.append("the forced box's burglary said %s" % got["line"])
	# the same boot with nobody near enough
	street._sight = []
	search.holds["drowned_hold/stash:hold_crate"] = {"items": [], "coin": 5,
			"lock": {"wards": 0, "open": false, "jammed": false}, "owned": true}
	lp.key = "drowned_hold/stash:hold_crate"
	heat = crimes.heat()
	lp._force()
	if said[0] != "THE LID GOES. LOUDLY." or crimes.heat() != heat:
		wrong.append("a boot with nobody about said '%s', %d heat from %d" % [said[0], crimes.heat(), heat])
	lp.queue_free()


## Venn catches a hand in his coat: a lift on the ledger, and his guild's sour on you.
func _lift(thief: Contraband, search: Search, trade: Trade, standing: Standing, street: Street, player: Node3D) -> void:
	street.crouched = false
	street._sight = [1]
	player.global_position = Vector3(3, 0, 0.3)
	var tags: Dictionary = street._people[1]["tags"]
	var guild := standing.faction_of(tags)
	var before := standing.standing(guild)
	var lifts := thief.crimes.tally(Crimes.Act.LIFT)
	var r := street.lift(1, search, search.pocket("thief_check", tags), trade)
	var after := thief.lifted(tags, r)
	print("  lift on Venn: %s (%s %d -> %d)" % [r["line"], guild, before, after])
	if not r["caught"] or guild.is_empty() or after >= before:
		wrong.append("caught in Venn's coat: %s, %s went %d -> %d" % [r["caught"], guild, before, after])
	if thief.crimes.tally(Crimes.Act.LIFT) != lifts + 1:
		wrong.append("a caught lift isn't on the ledger as a lift")


## The Gull's counter and the Tarwalk's cobbles.
func _stands(thief: Contraband, trade: Trade, crimes: Crimes, street: Street, world: Node3D, player: Node3D, cam: Camera3D) -> void:
	thief.cell = "gilded_gull"
	thief._build_stands()
	var items := thief.stands.map(func(s: Dictionary) -> String: return String(s["item"]))
	if items != ["bottle", "lantern", "cudgel", "knife", "coat", "hood"]:
		wrong.append("the Gull's stands are %s" % [items])
	var b := items.find("bottle")
	var bottle: Vector3 = thief.stands[b]["pos"]
	player.global_position = Vector3(bottle.x, 0.0, bottle.z - 0.9)
	cam.position = Vector3(0, 1.5, 0)
	cam.look_at(bottle + Vector3(0, 0.05, 0))
	var at := {"player": player, "crouched": true}
	if thief.stand_at(at) != b:
		wrong.append("looking straight at the bottle, the stand found was %d" % thief.stand_at(at))
	if not thief.prompt(at).begins_with("Take quietly  --  Bottle  --  theirs"):
		wrong.append("the bottle's prompt is '%s'" % thief.prompt(at))
	var lifts := crimes.tally(Crimes.Act.LIFT)
	var heat := crimes.heat()
	var had := _stolen(trade, "bottle")
	var got := thief.take_stand(b, true)
	print("  off the counter, quiet: ", got["line"])
	if not String(got["line"]).begins_with("TAKEN - BOTTLE. THEIRS. NOBODY SAW.") or crimes.heat() != heat \
			or crimes.tally(Crimes.Act.LIFT) != lifts + 1:
		wrong.append("a bottle off the counter said %s (%d lifts, heat %d)" % [got["line"], crimes.tally(Crimes.Act.LIFT), crimes.heat()])
	if _stolen(trade, "bottle") - had != Vector2i(1, 1):
		wrong.append("the bottle isn't in the pack as theirs: %s" % [_stolen(trade, "bottle")])
	if thief.stand_at(at) == b:
		wrong.append("the bottle's still on the counter")
	# the lantern, with the mate watching
	street._sight = [0]
	street.crouched = false
	var mate: Node3D = street._people[0]["node"]
	var l := items.find("lantern")
	var lantern: Vector3 = thief.stands[l]["pos"]
	player.global_position = Vector3(lantern.x, 0.0, lantern.z - 0.9)
	mate.global_position = player.global_position + Vector3(0, 0, -1.2)
	heat = crimes.heat()
	got = thief.take_stand(l, false)
	print("  off the counter, seen: ", got["line"])
	if not String(got["line"]).contains("THEIRS, AND SEEN.") or crimes.heat() - heat != crimes.heat_of(Crimes.Act.LIFT):
		wrong.append("the lantern in front of a mate said %s, %d on you" % [got["line"], crimes.heat() - heat])
	street._sight = []
	# rope on the Tarwalk's cobbles: nobody's
	thief.cell = "tarwalk_gull"
	thief._build_stands()
	lifts = crimes.tally(Crimes.Act.LIFT)
	got = thief.take_stand(0, false)
	if String(got["line"]) != "TAKEN - ROPE. 48 DRAMS. %d/%d." % [trade.weight().x, trade.weight().y] \
			or _stolen(trade, "rope").y != 0 or crimes.tally(Crimes.Act.LIFT) != lifts:
		wrong.append("rope off the cobbles said %s, %s" % [got["line"], _stolen(trade, "rope")])
	thief.cell = "gull_rooms"


## Leaning on Bram, a serf with 14c and 8 nerve.
func _lean(thief: Contraband, crimes: Crimes, standing: Standing, street: Street, trade: Trade, pays: bool) -> void:
	var tags: Dictionary = street._people[2]["tags"]
	if not thief.topics_for(tags).has(Contraband.T_LEAN) or thief.topics_for(street._people[4]["tags"]).has(Contraband.T_LEAN) \
			or thief.topics_for(street._people[3]["tags"]).has(Contraband.T_LEAN):
		wrong.append("leanable's wrong: Bram %s, the watchman %s, Finch %s" % [thief.topics_for(tags),
				thief.topics_for(street._people[4]["tags"]), thief.topics_for(street._people[3]["tags"])])
	var n := crimes.tally(Crimes.Act.EXTORT)
	var coin := trade.coin
	var rank := int(standing.row(Contraband.ROOFS).get("rank", 0))
	var menace := rank * 7 + crimes.heat() / 8 + (6 if crimes.warrant() else 0)
	var got: Dictionary = thief.answer(Contraband.T_LEAN, tags)
	print("  lean on Bram: ", got["text"])
	if int(got["menace"]) != menace or int(got["nerve"]) != 8 or crimes.tally(Crimes.Act.EXTORT) != n + 1:
		wrong.append("leaning: %s, %d menace expected, %d extortions" % [got, menace, crimes.tally(Crimes.Act.EXTORT)])
	if pays:
		if not got["ok"] or trade.coin - coin != 1 + 14 / 3:
			wrong.append("a Cutpurse leaning on Bram: %s, %dc" % [got["text"], trade.coin - coin])
	elif got["ok"] or String(got["text"]) != "BRAM LOOKS AT YOU AND WAITS. (%d AGAINST 8)" % menace or trade.coin != coin:
		wrong.append("nothing behind you and Bram said %s" % got["text"])


func _join(sim: Object, standing: Standing) -> void:
	sim.call("skills_add", "skyrunning".to_utf8_buffer(), 6)
	standing.add(Contraband.ROOFS, 30)
	sim.call("standing_join", Contraband.ROOFS.to_utf8_buffer())
	sim.call("standing_advance", Contraband.ROOFS.to_utf8_buffer())
	if not standing.unlocked(Contraband.ROOFS, "fence"):
		wrong.append("a Cutpurse's rung didn't open the fence: %s" % [standing.row(Contraband.ROOFS)])


## Finch: the loot from the boxes and the whole rows of somebody's in the pack, at the rate.
func _fence(thief: Contraband, trade: Trade, crimes: Crimes, standing: Standing) -> void:
	var finch: Dictionary = thief.people[3]["tags"]
	if not thief.topics_for(finch).has(Contraband.T_FENCE):
		wrong.append("Finch has no fence topic: %s" % [thief.topics_for(finch)])
	var r := standing.row(Contraband.ROOFS)
	var rate := crimes.fence_rate(int(r["rank"]), int(r["standing"]))
	var loot := crimes.loot()
	var worth := loot * crimes.rule[Crimes.Rule.LOOT_VALUE] * rate / 100
	var items := 0
	for c: Dictionary in thief.stolen_rows():
		worth += int(trade.info(String(c["id"]))["royals"]) * int(c["count"]) * rate / 100
		items += int(c["count"])
	var coin := trade.coin
	var n := crimes.tally(Crimes.Act.FENCE)
	print("  fence title: ", thief.title_of(Contraband.T_FENCE, finch))
	var got: Dictionary = thief.answer(Contraband.T_FENCE, finch)
	print("  fence: ", got["text"])
	if not got["ok"] or trade.coin - coin != worth or crimes.loot() != 0 or not thief.stolen_rows().is_empty():
		wrong.append("the fence: %s, %dc for %d expected, %d loot left, %s stolen left" % [got["text"], trade.coin - coin,
				worth, crimes.loot(), thief.stolen_rows()])
	if not String(got["text"]).ends_with("(%d AT %d PERCENT - %dC)" % [loot + items, rate, worth]):
		wrong.append("the fence's receipt is %s" % got["text"])
	if crimes.tally(Crimes.Act.FENCE) != n + 1:
		wrong.append("selling to the fence isn't on the ledger")
	got = thief.answer(Contraband.T_FENCE, finch)
	if String(got["text"]) != "YOU HAVE NOTHING TO SELL.":
		wrong.append("an empty-handed second go said %s" % got["text"])


## A dead rat a step in front of you.
func _scalps(thief: Contraband, steel: Steel, trade: Trade, standing: Standing, world: Node3D, player: Node3D) -> void:
	player.global_position = Vector3.ZERO
	var cam: Camera3D = player.get_child(0)
	cam.position = Vector3(0, 1.5, 0)
	var rat := Node3D.new()
	world.add_child(rat)
	rat.global_position = Vector3(0, 0, -0.9)
	cam.look_at(rat.global_position + Vector3(0, 0.1, 0))
	steel.foes.append({"i": 9, "kind": "rat", "dead": true, "node": rat, "call": "A rat"})
	var at := {"player": player, "crouched": false}
	if thief.prompt(at) != "Skin  --  a rat":
		wrong.append("over a dead rat the prompt is '%s'" % thief.prompt(at))
	var k := thief.rat_at(at)
	var got := thief.skin(k)
	if not got["done"] or thief.held(Contraband.Good.SCALP) != 1:
		wrong.append("skinning: %s, %d scalps" % [got, thief.held(Contraband.Good.SCALP)])
	if thief.skin(k)["line"] != "ALREADY TAKEN.":
		wrong.append("a rat skinned twice")
	var watch: Dictionary = thief.people[4]["tags"]
	var maell: Dictionary = thief.people[5]["tags"]
	var coin := trade.coin
	got = thief.answer(Contraband.T_SCALPS, watch)
	if got["ok"] or trade.coin != coin:
		wrong.append("an unmarked scalp was paid for: %s" % [got])
	if not thief.topics_for(maell).has(Contraband.T_SIGN):
		wrong.append("the priest won't sign: %s" % [thief.topics_for(maell)])
	var temple := standing.standing(Contraband.TEMPLE)
	got = thief.answer(Contraband.T_SIGN, maell)
	if not got["ok"] or standing.standing(Contraband.TEMPLE) != temple + 1 or thief.marked != 1:
		wrong.append("the Flame's mark: %s, temple %d from %d" % [got, standing.standing(Contraband.TEMPLE), temple])
	got = thief.answer(Contraband.T_SCALPS, watch)
	print("  scalps paid: ", got["text"])
	if not got["ok"] or trade.coin - coin != Contraband.SCALP_PAY or thief.held(Contraband.Good.SCALP) != 0:
		wrong.append("a marked scalp at the Watch: %s, %dc" % [got, trade.coin - coin])


## The snug: three a night, one on your shoulder at a time, 22 when it's out of the house.
func _bales(thief: Contraband, trade: Trade, crimes: Crimes, hour: Array) -> void:
	thief.cell = "gilded_gull"
	var got := thief.handle_bale()
	if String(got["line"]) != "A BALE OF FLOWER - 3 IN IT." or not thief.carrying():
		wrong.append("the first bale: %s" % got["line"])
	if thief.handle_bale()["line"] != "PUT IT DOWN." or thief.carrying() or thief.bales_left() != 3:
		wrong.append("putting it down left %d in the snug" % thief.bales_left())
	var n := crimes.tally(Crimes.Act.SMUGGLE)
	for i in 3:
		thief.cell = "gilded_gull"
		thief.handle_bale()
		thief.cell = "tarwalk_gull"
		var coin := trade.coin
		var r := thief.deliver(false)
		if i == 0:
			print("  bale run: ", r["line"])
		if int(r.get("pay", 0)) != 22 or trade.coin - coin != 22 or r["seen"]:
			wrong.append("bale run %d: %s" % [i, r])
	if crimes.tally(Crimes.Act.SMUGGLE) != n + 3 or int(crimes.state()[Crimes.State.BALES_RUN]) < 3:
		wrong.append("three runs and %d smuggles on the ledger" % (crimes.tally(Crimes.Act.SMUGGLE) - n))
	thief.cell = "gilded_gull"
	if thief.handle_bale()["line"] != "THE SNUG IS EMPTY TONIGHT.":
		wrong.append("a fourth bale in one night")
	hour[0] += 24
	if thief.bales_left() != 3:
		wrong.append("the snug didn't fill for the next night")
	if thief.illicit().has("heat") == false:
		wrong.append("no frisk read on the sack")


func _saves(thief: Contraband) -> void:
	var kept := thief.keep()
	var back := Contraband.new()
	back.take(JSON.parse_string(JSON.stringify(kept)))
	if back.burgled.size() != thief.burgled.size() or back.taken.size() != thief.taken.size() or back.skinned.size() != 1:
		wrong.append("the thievery didn't come through a save: %s" % [kept])
	back.free()
