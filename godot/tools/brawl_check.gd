extends SceneTree
## Can you go for anybody, and does the ward answer it the way the old build's did? A blow on
## somebody who isn't out for you; a sailor or the Watch swinging back, a labourer running, a
## shopkeeper cowering; the crowd standing back from steel; a brawl that floors and a lethal fight
## that kills, and the killing on your own name's ledger; the Gull's door (warned, walked out,
## barred, welcome again); somebody putting you down and rising on it -- the rung, the purse, the
## taunt, the Tarwalk three hours on -- and what he has to say for himself after; and the dead
## still lying where they fell through a door and a save. No cell, no art: the steel, the sim and
## bodies stood about.
##
##     godot --headless --path godot --script res://tools/brawl_check.gd
##
## Says "brawl check: ok" or what was wrong, exit 1 if anything was.

var wrong: PackedStringArray = []
var hits := 0
var fell: Array = []
var proof := ""


class Cell extends Node:
	var _doors: Array = []
	var _run := {"day": 4}
	var gone := -1

	func _go_through(i: int) -> void:
		gone = i


func _init() -> void:
	_run.call_deferred()


func _run() -> void:
	var raws := Nemesis.new()
	raws._read_barks()

	# ---------------------------------------------------------------- the street
	var street := _cell("tarwalk_gull", [
		["maritime", "Sailor", "", Vector3(0, 0, -0.8)],
		["serf", "Porter", "", Vector3(3, 0, 0)],
		["trade", "Chandler", "", Vector3(-3, 0, 0)],
		["watch", "Watchman", "", Vector3(0, 0, 3)],
		["serf", "Netter", "", Vector3(1.5, 0, 5.0)],
	])
	if street.is_empty():
		return
	var st: Steel = street["steel"]
	var nm: Nemesis = street["nemesis"]
	var rules: PackedInt32Array = st.sim.call("brawl_rules")
	if rules[Nemesis.BrawlRule.FLOOR_S] != 6 or rules[Nemesis.BrawlRule.FIGHT_S] != 20 \
			or rules[Nemesis.BrawlRule.SIGHT_TILES] != 8 or rules[Nemesis.BrawlRule.BARRED_S] != 300 \
			or rules[Nemesis.BrawlRule.BACK_RADIUS] != 3 or rules[Nemesis.BrawlRule.BACK_TILES] != 2 \
			or rules[Nemesis.BrawlRule.GRACE_S] != 20 or rules[Nemesis.BrawlRule.BLACKOUT_H] != 3:
		wrong.append("the brawl's numbers aren't the Gull's: %s" % [rules])
	if st.foes.size() != 0 or st.folk.size() != 5:
		wrong.append("the street should have 5 people to hit and no foes, has %d and %d" % [st.folk.size(), st.foes.size()])

	# strike a body that isn't a foe: the sailor in front of you is somebody the steel moves now
	var sailor := _land(st, 0, false)
	if sailor.is_empty() or not sailor.get("folk", false):
		wrong.append("a swing at the sailor in front of you didn't take him on")
	else:
		if not sailor["awake"] or int(sailor["fight_for"]) != st.tick + 20 * 60:
			wrong.append("a struck sailor should swing back for twenty seconds (awake %s, till %d at %d)" % [sailor["awake"], sailor["fight_for"], st.tick])
		if int(st.sim.call("brawl_in", nm.actor_of(sailor))) != 1:
			wrong.append("the sailor's not in the brawl's roster")
		if st.intent != 0 or st.lethal:
			wrong.append("a light blow with fists is a brawl meant to subdue (intent %d, lethal %s)" % [st.intent, st.lethal])
	# a porter runs, a chandler cowers: the answers the street gives, by job
	var porter := _land(st, 1, false)
	if porter.is_empty() or int(porter["away"]) <= 0 or porter["away_to"] == Vector3.INF or porter["awake"]:
		wrong.append("a struck porter should break and run")
	elif not raws._barks.get("street.routed", []).has(nm.said.get_slice(": ", 1)):
		wrong.append("the porter ran without a street.routed line (%s)" % nm.said)
	var chandler := _land(st, 2, false)
	if chandler.is_empty() or int(chandler["away"]) <= 0 or chandler["away_to"] != Vector3.INF:
		wrong.append("a struck shopkeeper should cower where they stand")
	if not st.busy(1) or not st.busy(2) or st.busy(4):
		wrong.append("the steel should have the porter and the chandler in hand and nobody else unhurt")
	# the Watch swings back meaning to kill: lethal on the spot, and the netter stands back from it
	var watch := _land(st, 3, false)
	if watch.is_empty() or not watch["awake"] or int(watch["intent"]) != 2:
		wrong.append("a struck watchman should swing back meaning to kill")
	if not st.lethal:
		wrong.append("the Watch in it meaning to kill didn't make it lethal")
	var netter := st.foe_of(4)
	if netter.is_empty() or int(netter["away"]) <= 0 or netter["away_to"] == Vector3.INF:
		wrong.append("the netter stood by didn't stand back from a lethal fight")
	elif not raws._barks.get("crowd.flee", []).has(nm.said.get_slice(": ", 1)):
		wrong.append("nobody said crowd.flee as they stood back (%s)" % nm.said)
	else:
		var off: Vector3 = netter["away_to"] - (netter["node"] as Node3D).global_position
		if off.x <= 0.0 or off.z <= 0.0 or absf(off.length() - 2 * st.tile) > 0.01:
			wrong.append("the netter didn't step two tiles directly away (%s)" % off)

	# ---------------------------------------------------------------- subdue, then lethal
	var crimes := Crimes.new()
	crimes.bind(st.sim)
	for f: Dictionary in st.foes.duplicate():
		if f["awake"]:
			st.calm(f)
	if st.lethal or st.intent != 0:
		wrong.append("nobody left in it and it's still lethal (%s) or meant (%d)" % [st.lethal, st.intent])
	porter["hp"] = 1
	_land(st, 1, false)
	if st.lethal or int(porter["floored"]) <= 0 or porter["dead"]:
		wrong.append("a brawl's knockdown should floor him, not kill him (lethal %s floored %d dead %s)" % [st.lethal, porter["floored"], porter["dead"]])
	for t in Steel.FLOOR_STEPS:
		st._step_folk(porter)
	if int(porter["floored"]) != 0 or porter["dead"] or int(porter["hp"]) != int(porter["hp_max"]) / 4 or porter["awake"] or st.busy(1):
		wrong.append("floored six seconds he should be up at a quarter and out of it (hp %d of %d)" % [porter["hp"], porter["hp_max"]])
	if int(crimes.state()[Crimes.State.MURDERER]) != 0:
		wrong.append("a knockdown went down as a killing")
	# now with steel out: the same blow kills, and three of them saw it
	st.weapon = 4
	sailor["hp"] = 1
	_land(st, 0, false)
	if not sailor["dead"]:
		wrong.append("steel out and the knockdown didn't kill him")
	var c := crimes.state()
	if int(c[Crimes.State.MURDERER]) != 1 or int(c[Crimes.State.SLEW_WITNESSES]) != 4 or not crimes.warrant():
		wrong.append("a killing four saw isn't murder on the ledger (murderer %d, witnesses %d, warrant %s)" % [c[Crimes.State.MURDERER], c[Crimes.State.SLEW_WITNESSES], crimes.warrant()])
	var kept := Saves.kept()
	var lies: Transform3D = (sailor["node"] as Node3D).global_transform
	if not (kept.get(Nemesis.BODIES, {}) as Dictionary).get("tarwalk_gull", {}).has("0"):
		wrong.append("the dead sailor isn't in the save's bodies: %s" % [kept.get(Nemesis.BODIES)])

	# ---------------------------------------------------------------- put down, and he rises on it
	st.weapon = 0
	var factor := _cell("gilded_gull", [["trade", "Factor", "", Vector3(0, 0, -0.8)],
		["serf", "Bouncer", "Ox Gullbane", Vector3(3, 0, 0)]], true)
	var fs: Steel = factor["steel"]
	var fn: Nemesis = factor["nemesis"]
	var sd: Standing = fn.standing
	fs.sim.call("purse", 100)
	var him := _land(fs, 0, false)
	if him.is_empty() or not him["awake"]:
		wrong.append("in the Gull a struck factor is in it with you")
	elif not raws._barks.get("brawl.join", []).has(fn.said.get_slice(": ", 1)):
		wrong.append("the factor joined without a brawl.join line (%s)" % fn.said)
	var rise := _put_down(fs, him)
	var actor := fn.actor_of(him)
	var row: PackedInt32Array = fs.sim.call("nemesis_rival", actor)
	var ranks: Array = sd._ladder.get("merchants", {}).get("ranks", [])
	if rise.is_empty() or row.size() < 9:
		wrong.append("put down by the factor and he isn't in the book")
	else:
		proof = "put down: %s, took %d of 100" % [rise["line"], rise["coin"]]
		if int(fs.sim.call("purse", 0)) != 75 or int(rise["coin"]) != 25:
			wrong.append("he should take a quarter of 100 (took %d, left %d)" % [rise["coin"], fs.sim.call("purse", 0)])
		if row[0] != 1 or row[3] != 1 or String(rise["title"]) != String(ranks[0].get("title", "")) \
				or fn._text("nemesis_rival_text", [actor, 1]) != String(rise["title"]):
			wrong.append("one win should make him the merchants' first rung, %s (wins %d rank %d title %s)" % [ranks[0].get("title"), row[0], row[3], rise["title"]])
		if not String(rise["line"]).begins_with("FACTOR IS NOW"):
			wrong.append("the rise's line is %s" % rise["line"])
		if fell.is_empty() or fell[-1][0] != rise["line"]:
			wrong.append("a brawl knockdown should put his rise on the plate, not an epitaph (%s)" % [fell])
		if not raws._barks.get("nemesis.first", []).has(String(rise["taunt"]).get_slice(": ", 1)):
			wrong.append("his first win's taunt isn't nemesis.first's (%s)" % rise["taunt"])
		if not Rest.on_quay(fs) or Rest.quay_says(fs) != String(rise["taunt"]):
			wrong.append("put down by somebody on the surface should wake you on the quay with his taunt")
		var under := Steel.open(fs._player, fs._camera, func(_a: Variant = null) -> void: pass, "outfall", "The Outfall")
		under.beaten_by = rise
		if Rest.on_quay(under):
			wrong.append("under the ward a defeat isn't the quay's")
		under.free()
		if int(fs.sim.call("door")[0]) != Nemesis.Door.BEING_EJECTED:
			wrong.append("put down in the house and you're not being shown out")
		# and he has something to say for himself now
		var tags: Dictionary = fs.folk[0]["tags"]
		var said: String = fn.answer(Nemesis.RIVAL, tags)
		if fn.topics_for(tags) != [Nemesis.RIVAL] or not raws._barks.get("nemesis.topic", []).has(said):
			wrong.append("the factor hasn't the rival topic, or it isn't his line (%s)" % said)
		if not fn.topics_for(fs.folk[1]["tags"]).is_empty():
			wrong.append("the bouncer has a rival topic and never beat you")
		# twice: a house of his own, and the second rung
		fs.down = false
		fs.hp = fs.hp_max
		him["awake"] = true
		fn._in.append(him)
		var again := _put_down(fs, him)
		row = fs.sim.call("nemesis_rival", actor)
		if again.is_empty() or row[0] != 2 or row[5] < 0 or not bool(again["founded"]):
			wrong.append("a second win should found his house (wins %d, chapter %d)" % [row[0], row[5]])
		elif not raws._barks.get("nemesis.founded", []).has(String(again["taunt"]).get_slice(": ", 1)):
			wrong.append("his second win's taunt isn't nemesis.founded's (%s)" % again["taunt"])
		said = fn.answer(Nemesis.RIVAL, tags)
		if not raws._barks.get("nemesis.topic.house", []).has(said):
			wrong.append("a man with a house should answer from nemesis.topic.house (%s)" % said)
		var grudge := int(row[2])
		if int(fs.sim.call("nemesis_victory", actor)) != grudge - 20:
			wrong.append("putting him down should take twenty off his grudge of %d" % grudge)
		# lethal: the epitaph names him and the steel
		fs.down = false
		fs.hp = fs.hp_max
		fs.weapon = 4
		him["awake"] = true
		him["weapon"] = 4
		fn._in = [him]
		fn.classify()
		_put_down(fs, him)
		if fell.is_empty() or fell[-1][0] != "PUT DOWN IN THE GILDED GULL." or fell[-1][1] != "BY FACTOR. BY STEEL.":
			wrong.append("a lethal defeat's epitaph is %s" % [fell[-1] if not fell.is_empty() else []])

	var book_kept := Saves.kept()

	# ---------------------------------------------------------------- the door
	var gull := _cell("gilded_gull", [["maritime", "Ship's mate", "", Vector3(0, 0, -0.8)],
		["serf", "Bouncer", "Kled Tarbeck", Vector3(3, 0, 0)]], true)
	var gs: Steel = gull["steel"]
	var gn: Nemesis = gull["nemesis"]
	var cell: Cell = gull["cell"]
	gs.craft.now = 1000 * 60
	_land(gs, 0, false)
	if int(gs.sim.call("door")[0]) != Nemesis.Door.BEING_WARNED:
		wrong.append("a blow in the Gull and the house hasn't noticed (door %d)" % gs.sim.call("door")[0])
	var ox: Dictionary = gs.foe_of(1)
	gn._door_step()
	ox = gs.foe_of(1)
	if ox.is_empty() or int(ox["away"]) <= 0:
		wrong.append("the bouncer didn't come over")
	(gs.folk[1]["node"] as Node3D).global_position = Vector3(1.0, 0, 0)
	gn._door_step()
	if int(gs.sim.call("door")[0]) != Nemesis.Door.WARNED or not raws._barks.get("house.warning", []).has(gn.said.get_slice(": ", 1)):
		wrong.append("in reach he should warn you once (door %d, %s)" % [gs.sim.call("door")[0], gn.said])
	var grace := int(gs.sim.call("door_grace"))
	var swing := (int(gn.standing.row("watch")["influence"]) - int(gn.standing.row("skyrunners")["influence"])) / 5
	if grace != clampi(20 + swing, 6, 40):
		wrong.append("the house's rope is %d, the Gull's sum says %d" % [grace, clampi(20 + swing, 6, 40)])
	gs.craft.now = (1000 + grace - 1) * 60
	gn._door_step()
	if int(gs.sim.call("door")[0]) != Nemesis.Door.WARNED:
		wrong.append("a second short of the rope and he's walking you out")
	gs.craft.now = (1000 + grace) * 60
	gn._door_step()
	if int(gs.sim.call("door")[0]) != Nemesis.Door.BEING_EJECTED:
		wrong.append("the rope ran out and you're still warned")
	(gs.folk[1]["node"] as Node3D).global_position = Vector3(0.5, 0, 0)
	gn._door_step()
	if not gn._shoved or not raws._barks.get("house.eject", []).has(gn.said.get_slice(": ", 1)):
		wrong.append("in reach he should lay hands on you with a house.eject line (%s)" % gn.said)
	for t in 20:
		gn._shove(0.5)
		if cell.gone >= 0:
			break
	if cell.gone != 0:
		wrong.append("he didn't walk you out of the street door")
	# outside, you're barred five minutes on the run's clock, and welcome after
	var door_kept := Saves.kept()
	var out := _cell("tarwalk_gull", [], false, door_kept, (1000 + grace) * 60)
	if not out.is_empty():
		var d: PackedInt32Array = (out["steel"] as Steel).sim.call("door")
		if d[0] != Nemesis.Door.BARRED or d[3] != 1 or d[4] != 1000 + grace + 300:
			wrong.append("thrown out should bar you five minutes (%s)" % [d])
		if Nemesis.barred():
			wrong.append("the street isn't a house: nobody out there is barred from anything")
		# back in through the door a minute later: no bed, no cup, and the counter says why
		var shut := _cell("gilded_gull", [], false, Saves.kept(), (1000 + grace + 60) * 60)
		var asks := Talk.new()
		if shut.is_empty() or not Nemesis.barred():
			wrong.append("back inside a minute after being thrown out and the house has forgotten")
		else:
			for topic: String in [Talk.ROOM, Talk.DRINK]:
				if not String(asks.ask({}, topic).get("text", "")).contains(Nemesis.PUT_OUT):
					wrong.append("barred, and %s still got an answer that wasn't the door's" % topic)
		var later: PackedInt32Array = (out["steel"] as Steel).sim.call("door_tick", 1000 + grace + 300, 1, 20)
		if later[0] != Nemesis.Door.WELCOME:
			wrong.append("five minutes on and you're still barred")
		var open_again := _cell("gilded_gull", [], false, Saves.kept(), (1000 + grace + 301) * 60)
		if not open_again.is_empty():
			(open_again["nemesis"] as Nemesis)._door_step()
			if Nemesis.barred():
				wrong.append("the five minutes are up and the counter's still shut")

	# ---------------------------------------------------------------- the dead, through a door
	var back := _cell("tarwalk_gull", [
		["maritime", "Sailor", "", Vector3(5, 0, 5)],
		["serf", "Porter", "", Vector3(3, 0, 0)],
	], false, kept)
	if not back.is_empty():
		var bs: Steel = back["steel"]
		var dead := bs.foe_of(0)
		if dead.is_empty() or not dead["dead"] or not (dead["node"] as Node3D).global_transform.origin.is_equal_approx(lies.origin):
			wrong.append("the sailor you killed isn't lying where he fell when you come back")
		if bs.busy(1) or not bs.foe_of(1).is_empty():
			wrong.append("the porter came back in somebody's hands")
	# and the book through a door: the factor's three wins, his house, and his topic
	var again := _cell("gilded_gull", [["trade", "Factor", "", Vector3(0, 0, -0.8)]], true, book_kept)
	if not again.is_empty():
		var a_st: Steel = again["steel"]
		var a_nm: Nemesis = again["nemesis"]
		var kept_row: PackedInt32Array = a_st.sim.call("nemesis_rival", a_nm.actor_of({"i": 0}))
		if kept_row.size() < 9 or kept_row[0] != 3 or kept_row[5] < 0 or a_nm.topics_for(a_st.folk[0]["tags"]) != [Nemesis.RIVAL]:
			wrong.append("the factor's record didn't come through the door (%s)" % [kept_row])

	raws.free()
	print("brawl check: murder seen by %d, the door's rope %ds, %s" % [c[Crimes.State.SLEW_WITNESSES], grace, proof])
	if wrong.is_empty():
		print("brawl check: ok")
		quit(0)
	else:
		for w in wrong:
			print("brawl check: " + w)
		quit(1)


## A cell of people stood about you, with the steel and the nemesis over it. `people`: [job, call,
## name, where]. `parts` is what came through the door with you.
func _cell(key: String, people: Array, with_bouncer := false, parts: Dictionary = {}, now := -1) -> Dictionary:
	Hooks.reset()
	var world := Node3D.new()
	root.add_child(world)
	var cell := Cell.new()
	world.add_child(cell)
	var player := CharacterBody3D.new()
	world.add_child(player)
	var cam := Camera3D.new()
	player.add_child(cam)
	var title := "The Gilded Gull" if key == "gilded_gull" else "The Tarwalk"
	var st := Steel.open(player, cam, func(_a: Variant = null) -> void: pass, key, title)
	if st == null:
		print("brawl check: no sim -- %s" % SimBridge.why)
		quit(1)
		return {}
	world.add_child(st)
	st.landed.connect(func(_f: Dictionary, _d: int, _down: bool) -> void: hits += 1)
	st.fell.connect(func(top: String, bottom: String) -> void: fell.append([top, bottom]))
	if now >= 0:
		st.craft.now = now
	var door := Node3D.new()
	world.add_child(door)
	door.global_position = Vector3(0, 0, 6)
	cell._doors = [{"name": "street", "node": door}]
	var list: Array = []
	for p: Array in people:
		var who := Node3D.new()
		world.add_child(who)
		who.global_position = p[3]
		var tags := {"job": p[0], "call": p[1], "id": str(list.size())}
		if not String(p[2]).is_empty():
			tags["name"] = p[2]
		list.append({"node": who, "tags": tags, "clip": "idle", "ap": null})
	var sd := Standing.new()
	sd.start = {"origin": "own", "calling": "dockhand", "homeland": "trojian"}
	sd.bind(st.sim)
	Saves.arrive(parts)
	var n := Nemesis.open(cell, st, list, key, null, null, sd, null)
	if n == null:
		wrong.append("no nemesis on the sim")
		return {}
	return {"steel": st, "nemesis": n, "cell": cell}


## Swing at the one stood at `i` till a blow lands (a whiff's a fair answer too, but this wants
## one that landed). Answers their record.
func _land(st: Steel, i: int, hard: bool) -> Dictionary:
	var who: Node3D = st.folk[i]["node"]
	st._player.global_position = Vector3(who.global_position.x, 0.0, who.global_position.z + 0.8)   # just south, facing him
	st._player.look_at(Vector3(who.global_position.x, 0.0, who.global_position.z), Vector3.UP)
	var was := hits
	for t in 60:
		st.state = Steel.CHARGING
		st.charge = st.rule[Steel.Rule.HARD_HOLD] if hard else 0
		st.wind = st.sim.call("wind_reset", 40, 40, 40)
		st.tick += 1
		st._swing()
		st.state = Steel.IDLE
		st.recovery = 0
		st.recoil = 0
		st.broken = 0
		if hits > was:
			break
	if hits == was:
		wrong.append("sixty swings at %s and none landed" % st.folk[i]["call"])
	return st.foe_of(i)


## The one in `f` puts you down: his blows till you're on the floor. Answers what he rose to.
func _put_down(st: Steel, f: Dictionary) -> Dictionary:
	st.beaten_by = {}
	for t in 200:
		st.hp = 1
		st.guarding = false
		f["swings"] += 1
		f["roll"] = int(st.sim.call("draw", st.world_seed, st.tick + t, int(f["id"]), int(f["swings"])))
		f["hard"] = false
		st._lands(f, true)
		if st.down:
			break
	if not st.down:
		wrong.append("two hundred blows and %s never put you down" % f["call"])
	return st.beaten_by
