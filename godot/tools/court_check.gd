extends SceneTree
## Does the law work? No cell, no art: the sim's justice desk across the bridge (watch_glance,
## watch_arrest, plead, sentence_close ...), game/justice.gd and the bench's own page, on a stand-in
## for the cell that keeps the purse, the clock and where you were sent.
##
##     godot --headless --path godot --script res://tools/court_check.gd
##
## Paper out and a watchman's glance knows you; a jar on you and a frisk finds it. Taken with
## no paper it's the search at the door: the jars in the impound and the fine out of the purse.
## Taken with paper it's the Mission: the charge read in words, and every one of the seven
## answers off the plea and the sheet -- SPARED walks, FINED pays, HELD pays and sits its nights,
## BOUND does the yard's five days, THE HAND takes the hand and half of what a hand lifts,
## COMMUTED is the hand and twelve days, and a man the rope passed once has nothing to say and
## the drop is the end of the run. A lie doubles the nights.
## Says "court check: ok" or what was wrong, exit 1 if anything was.

const Bridge := preload("res://game/sim_bridge.gd")


## The cell, as much of it as the bench asks for.
class Cell extends Node:
	var trade: Trade
	var standing: Standing
	var sheet: Sheet
	var steel: Steel
	var hour := 10.0
	var day := 0
	var cell := "tarwalk_gull"
	var open_sky := true
	var moves: Array = []
	var after := ""

	func law() -> Dictionary:
		return {"trade": trade, "standing": standing, "sheet": sheet, "steel": steel, "cell": cell, "hour": hour,
				"day": day, "who": {"name": "Check"}, "open_sky": open_sky}

	func law_skip(seconds: int) -> void:
		var h := hour + seconds / 3600.0
		day += int(h / 24.0)
		hour = fposmod(h, 24.0)

	func law_move(file: String, spawn: String, says: String) -> void:
		moves.append([file, spawn, says])
		cell = file.get_file().get_basename()

	func law_new() -> void:
		after = "new"

	func law_load(slot: String) -> bool:
		after = "load " + slot
		return true


var wrong: PackedStringArray = []
var arrested: Array = []


func _init() -> void:
	_run.call_deferred()


func _fresh(skyrunner: bool) -> Array:
	var sim := Bridge.open()
	var who := {"origin": "own", "calling": "dockhand", "homeland": "trojian"}
	var cell := Cell.new()
	cell.sheet = Sheet.new()
	cell.sheet.start = who
	cell.sheet.bind(sim)
	cell.standing = Standing.new()
	cell.standing.start = who
	cell.standing.sheet = cell.sheet
	cell.standing.bind(sim)
	cell.trade = Trade.new()
	cell.trade.bind(sim)
	cell.trade.add_coin(100 - cell.trade.coin)
	var crimes := Crimes.new()
	crimes.bind(sim)
	if skyrunner:
		sim.call("skills_add", "skyrunning".to_utf8_buffer(), 40)
		cell.standing.add("skyrunners", 60)
		sim.call("standing_join", "skyrunners".to_utf8_buffer())
		if not cell.standing.member("skyrunners"):
			wrong.append("couldn't put you on the roofs' roll for the check")
	root.add_child(cell)
	var j := Justice.new()
	root.add_child(j)
	j.scene = cell
	if not j.bind(sim, crimes):
		wrong.append("the justice desk won't bind")
	return [sim, cell, j, crimes]


func _tongue(cell: Cell, to: int) -> void:
	cell.trade.sim.call("skills_add", "streetwise".to_utf8_buffer(), to - cell.sheet.level("streetwise"))


## Paper on you, taken, a plea, and the answer: the page as the bench put it up.
func _try(case: String, k: Array, plea: int, want: int) -> Dictionary:
	var cell: Cell = k[1]
	var j: Justice = k[2]
	var crimes: Crimes = k[3]
	if not crimes.warrant() and int(crimes.state()[Crimes.State.MURDERER]) == 0:
		crimes.heat_up(60 - crimes.heat())
	cell.cell = "tarwalk_gull"
	var t := j.arrest("Sergeant Vess")
	if t.is_empty() or not t["opened"]:
		wrong.append("%s: paper out, and the arrest didn't open a hearing (%s)" % [case, t])
		return {}
	j._to_the_bench()
	if cell.moves.is_empty() or cell.moves[-1][0] != Justice.MISSION or cell.moves[-1][1] != Justice.BENCH:
		wrong.append("%s: not walked to the bench (%s)" % [case, cell.moves])
	j.open_bench()
	if not j.court.open:
		wrong.append("%s: the bench didn't open" % case)
	var p := j.court.last
	if String(p.get("laid", "")) != "SERGEANT VESS LAYS THE PAPER ON THE TABLE.":
		wrong.append("%s: the paper was laid as '%s'" % [case, p.get("laid", "")])
	# the plea's row, pressed twice: armed, then said
	var row := 1 if plea == Justice.Plea.GUILTY else 2
	if plea == Justice.Plea.NO_PLEA:
		row = 1
	j.court.pick(row)
	if not String(j.court.last["rows"][row - 1]["label"]).ends_with("-- SURE?"):
		wrong.append("%s: the first press didn't arm the row (%s)" % [case, j.court.last["rows"]])
	j.court.pick(row)
	var h := j.hearing()
	if h[Justice.Hearing.STAGE] != Justice.Stage.JUDGED or h[Justice.Hearing.JUDGMENT] != want:
		wrong.append("%s: judged %s, wanted %s (scored %d)" % [case, Justice.Judgment.keys()[h[Justice.Hearing.JUDGMENT]],
				Justice.Judgment.keys()[want], h[Justice.Hearing.SCORED]])
	if not j.court.last.get("rows", []).is_empty():
		wrong.append("%s: the serve row was up before the hold ran" % case)
	j.court.offered = true
	j.court.refresh()
	p = j.court.last
	if String(p.get("verdict", "")) != Justice.verdict_word(want):
		wrong.append("%s: the badge reads '%s'" % [case, p.get("verdict", "")])
	return p


func _serve(case: String, k: Array) -> PackedInt32Array:
	var j: Justice = k[2]
	var purse := (k[1] as Cell).trade.coin
	var terms := j.terms(purse)
	j.court.pick(1)
	j.court.pick(1)
	if j.court.open and terms[Justice.Terms.ROPE] == 0:
		wrong.append("%s: the bench is still up after serving" % case)
	if j.pending():
		wrong.append("%s: the hearing's still open after serving" % case)
	return terms


func _run() -> void:
	if Bridge.open() == null:
		print("court check: no sim -- %s" % Bridge.why)
		quit(1)
		return
	Hooks.reset()
	Hooks.on.arrested.connect(func(charge: Dictionary) -> void: arrested.append(charge))

	# ---- the glance: paper, and a load in the pack
	var k := _fresh(false)
	var sim: Object = k[0]
	var cell: Cell = k[1]
	var j: Justice = k[2]
	var crimes: Crimes = k[3]
	var rule: PackedInt32Array = sim.call("justice_rules")
	if rule[Justice.Rule.LOOK] != 5 or rule[Justice.Rule.RECOGNISE] != 45 or rule[Justice.Rule.CLOSING] != 12 \
			or rule[Justice.Rule.SPARED] != 55 or rule[Justice.Rule.MERCY] != 24:
		wrong.append("the law's numbers came back %s" % [rule])
	var known := 0
	for n in 400:
		var g: PackedInt32Array = sim.call("watch_glance", 7, n, 99, 0, Justice.KIT, 1, 0, 0)
		if g[0] != Justice.Cause.NONE:
			known += 1
	if known != 0:
		wrong.append("no paper and nothing on you, and %d glances in 400 had cause" % known)
	crimes.heat_up(60)
	if not crimes.warrant():
		wrong.append("60 heat and no paper out")
	known = 0
	for n in 400:
		var g: PackedInt32Array = sim.call("watch_glance", 7, n, 99, 0, Justice.KIT, 1, 0, 0)
		if g[0] == Justice.Cause.WARRANT:
			known += 1
		if g[4] != 45:
			wrong.append("paper out, and a glance knows you at %d in a thousand" % g[4])
			break
	if known < 6 or known > 40:
		wrong.append("paper out, and %d glances in 400 put a name to the face (45 in a thousand)" % known)
	if int(sim.call("bouncer_grace", 0, 0, 0)) != 10:
		wrong.append("a house gives a man with paper %d seconds" % int(sim.call("bouncer_grace", 0, 0, 0)))
	crimes.quash()
	crimes.cool(1 << 20)

	# ---- the search at the door: no paper, jars on you
	k = _fresh(false)
	cell = k[1]
	j = k[2]
	crimes = k[3]
	# three jars of Quayfire, handed over by whatever keeps the goods
	var jars := [0, 3, 0, 0]
	var gone := [0]
	Justice.goods = func() -> Array: return jars
	Justice.impounded = func(n: int) -> void:
		gone[0] = n
		jars.fill(0)
	var load: PackedInt32Array = j._sack()
	if load[0] != 3 or load[1] != 3 * 24 or load[3] != 3:
		wrong.append("three jars in the sack read %s" % [load])
	var found := 0
	for n in 200:
		var g: PackedInt32Array = k[0].call("watch_glance", 3, n, 5, 0, Justice.KIT, 1, 0, 0)
		if g[0] == Justice.Cause.CONTRABAND:
			found += 1
	if found == 0:
		wrong.append("three jars on you and 200 frisks never found one")
	var unfrisked: PackedInt32Array = k[0].call("watch_glance", 3, 1, 5, 0, Justice.KIT, 0, 1, 0)
	if unfrisked[3] != 0 or unfrisked[0] != Justice.Cause.NONE:
		wrong.append("a face nobody frisks was frisked: %s" % [unfrisked])
	var before := cell.trade.coin
	var t := j.arrest("Cull")
	if t.is_empty() or t["opened"] or t["tier"] != Justice.Tier.FINED:
		wrong.append("no paper, and the arrest wasn't the search at the door: %s" % [t])
	elif t["seized"] != 3 or t["fine"] != 3 * 3 or cell.trade.coin != before - 9:
		wrong.append("the door's fine: %s, purse %d from %d" % [t, cell.trade.coin, before])
	if gone[0] != 3 or int(k[0].call("justice_stash")[0]) != 0:
		wrong.append("the jars weren't impounded (%d told, %s in the sack)" % [gone[0], k[0].call("justice_stash")])
	Justice.goods = Callable()
	Justice.impounded = Callable()
	if not j.taken_line.begins_with("Cull: ") or j.taken_line.length() < 10:
		wrong.append("the door's line was '%s'" % j.taken_line)
	if arrested.is_empty() or String(arrested[-1].get("by", "")) != "Cull" or int(arrested[-1].get("tier", 0)) != Justice.Tier.FINED:
		wrong.append("Hooks.on.arrested didn't say it: %s" % [arrested])

	# ---- HELD, then FINED, then BOUND, on the one man: the priors count
	k = _fresh(false)
	cell = k[1]
	j = k[2]
	crimes = k[3]
	crimes.note(Crimes.Act.LIFT, true)
	crimes.note(Crimes.Act.LIFT, true)
	crimes.note(Crimes.Act.BURGLE, true)
	_tongue(cell, 0)
	var p := _try("held", k, Justice.Plea.GUILTY, Justice.Judgment.HELD)
	if String(p.get("charge", "")) != "THE WARD HAS YOU FOR TWO LIFTS AND A CRACKED BOX.":
		wrong.append("the charge read '%s'" % p.get("charge", ""))
	if String(p.get("asks", "")) != "THE PAPER ASKS FOR A CELL.":
		wrong.append("the paper asked '%s'" % p.get("asks", ""))
	if not String(p.get("arithmetic", "")).begins_with("24 THE FLAME") or String(p.get("plea_term", "")) != "+ 6 CONFESSED MAKES %d" % j.hearing()[Justice.Hearing.SCORED]:
		wrong.append("the weighing read '%s' / '%s'" % [p.get("arithmetic", ""), p.get("plea_term", "")])
	if String(p.get("lines", "")) != "THE LINES: 38 FINED  14 HELD":
		wrong.append("the lines read '%s'" % p.get("lines", ""))
	var purse := cell.trade.coin
	var day := cell.day
	var hour := cell.hour
	var served := _serve("held", k)
	var nights := served[Justice.Terms.CELL_HOURS] / 24
	if nights < 1 or nights > 3 or served[Justice.Terms.FINE_PAID] <= 0 or cell.trade.coin != purse - served[Justice.Terms.FINE_PAID]:
		wrong.append("HELD: %d nights, %d paid, purse %d from %d" % [nights, served[Justice.Terms.FINE_PAID], cell.trade.coin, purse])
	if cell.day * 24 + cell.hour - (day * 24 + hour) != served[Justice.Terms.HOURS] or served[Justice.Terms.HOURS] < 24:
		wrong.append("HELD: the clock moved %.1f hours for %d" % [cell.day * 24 + cell.hour - (day * 24 + hour), served[Justice.Terms.HOURS]])
	if crimes.heat() != 12 or crimes.warrant():
		wrong.append("HELD: served, and the heat's %d, paper %s" % [crimes.heat(), crimes.warrant()])
	if cell.moves[-1][0] != Justice.TARWALK or not String(cell.moves[-1][2]).begins_with("TURNED LOOSE ON THE TARWALK. DAY "):
		wrong.append("HELD: let go %s" % [cell.moves[-1]])
	if int(crimes.state()[Crimes.State.ARRESTS]) != 1:
		wrong.append("HELD: %d on the record after" % int(crimes.state()[Crimes.State.ARRESTS]))

	_tongue(cell, 40)
	p = _try("fined", k, Justice.Plea.GUILTY, Justice.Judgment.FINED)
	if not String(p.get("arithmetic", "")).contains("- 10 TAKEN BEFORE"):
		wrong.append("FINED: a prior isn't weighed: '%s'" % p.get("arithmetic", ""))
	purse = cell.trade.coin
	day = cell.day
	served = _serve("fined", k)
	if served[Justice.Terms.FINE_PAID] <= 0 or cell.trade.coin != purse - served[Justice.Terms.FINE_PAID] or served[Justice.Terms.HOURS] != 0:
		wrong.append("FINED: %s, purse %d from %d" % [served, cell.trade.coin, purse])
	if cell.moves[-1][0] != Justice.MISSION or cell.moves[-1][1] != Justice.MISSION_DOOR \
			or not String(cell.moves[-1][2]).begins_with("TURNED LOOSE AT THE MISSION'S DOOR."):
		wrong.append("FINED: let go %s" % [cell.moves[-1]])

	_tongue(cell, 0)
	p = _try("bound", k, Justice.Plea.GUILTY, Justice.Judgment.BOUND)
	if String(p.get("sentence", "")) != "BONDSWORN 5 DAYS.":
		wrong.append("BOUND: the sentence read '%s'" % p.get("sentence", ""))
	day = cell.day
	purse = cell.trade.coin
	served = _serve("bound", k)
	if cell.day - day != 5 or cell.trade.coin != purse:
		wrong.append("BOUND: %d days went by and the purse is %d from %d" % [cell.day - day, cell.trade.coin, purse])

	# ---- a lie: HELD, doubled
	k = _fresh(false)
	cell = k[1]
	j = k[2]
	_tongue(cell, 0)
	p = _try("doubled", k, Justice.Plea.NOT_GUILTY, Justice.Judgment.HELD)
	var lie := j.terms(cell.trade.coin)
	if lie[Justice.Terms.DOUBLED] != 1 or lie[Justice.Terms.CELL_HOURS] % 48 != 0:
		wrong.append("a denial disbelieved wasn't doubled: %s" % [lie])
	if String(p.get("lines", "")) != "THE LINES: 55 SPARED  38 FINED  14 HELD":
		wrong.append("a denial's lines read '%s'" % p.get("lines", ""))
	_serve("doubled", k)

	# ---- SPARED: a quick tongue the Mission knows well, denying it
	k = _fresh(false)
	cell = k[1]
	j = k[2]
	_tongue(cell, 40)
	cell.standing.add("temple", 72 - cell.standing.standing("temple"))
	p = _try("spared", k, Justice.Plea.NOT_GUILTY, Justice.Judgment.SPARED)
	var phrases: Array = j.paper_phrases(j.hearing())
	if not phrases.has("THE MISSION KNOWS YOU WELL.") or not phrases.has("A QUICK TONGUE.") or not phrases.has("NEVER TAKEN BEFORE."):
		wrong.append("the paper in words: %s" % [phrases])
	if String(p.get("sentence", "")) != "NOTHING OWED.":
		wrong.append("SPARED: the sentence read '%s'" % p.get("sentence", ""))
	purse = cell.trade.coin
	day = cell.day
	_serve("spared", k)
	if cell.trade.coin != purse or cell.day != day or int(k[3].state()[Crimes.State.ARRESTS]) != 0:
		wrong.append("SPARED: it cost something (%d from %d, day %d)" % [cell.trade.coin, purse, cell.day])

	# ---- THE HAND: a Skyrunner's first
	k = _fresh(true)
	cell = k[1]
	j = k[2]
	crimes = k[3]
	_tongue(cell, 0)
	p = _try("hand", k, Justice.Plea.GUILTY, Justice.Judgment.HAND)
	if String(p.get("asks", "")) != "THE PAPER ASKS FOR THE HAND." or String(p.get("lines", "")) != "THE LINES: 38 HELD  14 THE HAND":
		wrong.append("THE HAND: '%s' / '%s'" % [p.get("asks", ""), p.get("lines", "")])
	if not String(p.get("sentence", "")).begins_with("THE HAND. "):
		wrong.append("THE HAND: the sentence read '%s'" % p.get("sentence", ""))
	var roofs := cell.standing.standing("skyrunners")
	_serve("hand", k)
	if int(crimes.state()[Crimes.State.MAIMED]) != 1 or int(crimes.state()[Crimes.State.TAKE_PERCENT]) != 50:
		wrong.append("THE HAND: maimed %d, the hands take %d%%" % [int(crimes.state()[Crimes.State.MAIMED]),
				int(crimes.state()[Crimes.State.TAKE_PERCENT])])
	if cell.standing.standing("skyrunners") <= roofs:
		wrong.append("THE HAND: the roofs didn't warm to the corrected man (%d from %d)" % [cell.standing.standing("skyrunners"), roofs])

	# ---- COMMUTED, then nothing to say, then the rope
	k = _fresh(false)
	cell = k[1]
	j = k[2]
	crimes = k[3]
	Justice.slain = "Old Hesk"
	Justice.slain_on_street = true
	_tongue(cell, 40)
	cell.standing.add("temple", 72 - cell.standing.standing("temple"))
	crimes.murder(3)
	p = _try("commuted", k, Justice.Plea.GUILTY, Justice.Judgment.COMMUTED)
	if String(p.get("charge", "")) != "THE WARD SAYS YOU PUT OLD HESK DOWN IN THE STREET. THREE SAW IT.":
		wrong.append("the blood's charge read '%s'" % p.get("charge", ""))
	if String(p.get("lines", "")) != "THE LINE: 24 MERCY":
		wrong.append("COMMUTED: the line read '%s'" % p.get("lines", ""))
	day = cell.day
	_serve("commuted", k)
	if cell.day - day != 12 or int(crimes.state()[Crimes.State.MAIMED]) != 1 or int(crimes.state()[Crimes.State.EXECUTED]) != 0:
		wrong.append("COMMUTED: %d days, maimed %d" % [cell.day - day, int(crimes.state()[Crimes.State.MAIMED])])
	crimes.murder(1)
	p = _try("rope", k, Justice.Plea.NO_PLEA, Justice.Judgment.ROPE)
	if String(p.get("verdict", "")) != "THE ROPE" or not String(p.get("sentence", "")).begins_with("THE SALTGATE POST. "):
		wrong.append("THE ROPE: '%s' / '%s'" % [p.get("verdict", ""), p.get("sentence", "")])
	if (p.get("rows", []) as Array).size() != 1 or String(p["rows"][0]["label"]) != "THE DROP.":
		wrong.append("THE ROPE: the row read %s" % [p.get("rows", [])])
	_serve("rope", k)
	if int(crimes.state()[Crimes.State.EXECUTED]) != 1:
		wrong.append("THE ROPE: not executed")
	if not j.plate_text.begins_with("HANGED AT THE SALTGATE POST.\nBY THE WARD. FOR OLD HESK.\nTHE "):
		wrong.append("THE ROPE: the plate read '%s'" % j.plate_text)
	if not j.rope_up() or j._rope_rows[-2][0] != "A NEW MAN" or j._rope_rows[-1][0] != "LEAVE":
		wrong.append("THE ROPE: the rows are %s" % [j._rope_rows])
	var n := j._rope_rows.size()
	j.rope_choose(n - 2)
	if cell.after != "":
		wrong.append("THE ROPE: a new man on the first press")
	j.rope_choose(n - 2)
	if cell.after != "new":
		wrong.append("THE ROPE: A NEW MAN went to '%s'" % cell.after)
	if not j.arrest("Cull").is_empty():
		wrong.append("THE ROPE: the Watch took a hanged man")
	# a hanged man's run, picked up again, is the plate
	var again: Justice = Justice.new()
	root.add_child(again)
	again.scene = cell
	again.bind(k[0], crimes)
	if not again._pick_up() or not again.rope_up():
		wrong.append("a hanged run picked up again wasn't the rope's plate")

	# ---- the rope at once: blood, and no tongue
	k = _fresh(false)
	Justice.slain = ""
	(k[3] as Crimes).murder(2)
	_try("rope at once", k, Justice.Plea.GUILTY, Justice.Judgment.ROPE)
	_serve("rope at once", k)
	if not (k[2] as Justice).plate_text.contains("BY THE WARD. FOR A MAN."):
		wrong.append("a nameless killing's rope read '%s'" % (k[2] as Justice).plate_text)

	# ---- an open list: another act's words go into the charge
	Justice.add_act(9, "KILLING", "KILLINGS")
	if Justice.act_phrase(9, 2) != "TWO KILLINGS" or Justice.act_phrase(0, 1) != "A LIFT":
		wrong.append("the charge's words: '%s' / '%s'" % [Justice.act_phrase(9, 2), Justice.act_phrase(0, 1)])

	paused = false
	if wrong.is_empty():
		print("court check: ok")
		quit(0)
	else:
		for w in wrong:
			print("court check: %s" % w)
		quit(1)
