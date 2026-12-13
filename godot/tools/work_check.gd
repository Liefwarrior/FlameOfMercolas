extends SceneTree
## Does the work work? No art: the sim's contract board, questline journal, legend and tenure roll
## through the bridge (native/godot/gdext_work.cpp), the errands drawn off a cast of people, and
## game/work.gd's talk on top of them.
##
##     godot --headless --path godot --script res://tools/work_check.gd
##
## Venn will talk work with a stranger the Row isn't down on; Finch won't till you're sworn. A job
## taken, its goods in the sack, handed over: the purse, the Row's standing and the hands all move
## by the old build's numbers. The Watch's bounty wants the Flame's mark on its scalps. The Watch
## taking the goods takes the job. Maell's oath starts the Disciple's line, the night pot counts
## three drinks, the Captain and the letters are talk, the lamp is Maell's lesson, the forge waits
## on a crafting. Finch's line counts lifts. A Skyrunner can go to ground, and a box cracked on a
## recovery job gives up the piece. Errands come off the people you hand it. The legend climbs and
## puts up its plate; the roll lets the Gullet's charge. It all goes into a save and comes back.
## Says "work check: ok" or what was wrong, exit 1 if anything was.

const MAELL := {"id": "maell_0", "who": "maell", "job": "clergy", "call": "Priest of the Flame", "teaches": true, "known": true}
const VENN := {"id": "venn_1", "who": "venn", "job": "trade", "call": "Landlord", "known": true}
const FINCH := {"id": "finch_2", "who": "finch", "job": "trade", "call": "Quiet tenant", "known": true}
const VESS := {"id": "vess_3", "who": "vess", "job": "watch", "call": "Sergeant of the Watch", "known": true}
const WAKE := {"id": "wake_4", "who": "wake", "job": "maritime", "call": "Captain", "known": true}
const BRANN := {"id": "brann_5", "who": "brann", "job": "trade", "call": "Chandler", "known": true}
const SERF := {"id": "serf_6", "job": "serf", "call": "Stevedore"}
const SAILOR := {"id": "sailor_7", "job": "maritime", "call": "Sailor"}
const WATCHMAN := {"id": "watch_8", "job": "watch", "call": "Watchman"}
const LARK := {"id": "lark_9", "job": "wastrel", "call": "Mudlark"}
const CARTER := {"id": "carter_10", "job": "serf", "call": "Carter's man"}

var wrong: PackedStringArray = []


## Just enough of a cell: its clock and its casebook.
class Cell extends Node:
	var d := 0
	var _book: Casebook

	func law() -> Dictionary:
		return {"day": d}


func _init() -> void:
	_run.call_deferred()


func _run() -> void:
	Hooks.reset()
	var world := Node3D.new()
	root.add_child(world)
	var player := CharacterBody3D.new()
	world.add_child(player)
	var cam := Camera3D.new()
	player.add_child(cam)
	var steel := Steel.open(player, cam, func(_a: Variant = null) -> void: pass, "work_check", "Work check")
	if steel == null:
		print("work check: no sim -- %s" % SimBridge.why)
		quit(1)
		return
	world.add_child(steel)
	var sim := steel.sim
	if not sim.has_method("work_load"):
		print("work check: the sim has no work in it (rebuild the library)")
		quit(1)
		return
	var ring := Ring.new()
	ring.bind(sim)
	var crimes := ring.crimes
	var who := {"origin": "own", "calling": "dockhand", "homeland": "trojian"}
	var sheet := Sheet.new()
	sheet.start = who
	sheet.bind(sim)
	var trade := Trade.new()
	trade.bind(sim)
	var standing := Standing.new()
	standing.start = who
	standing.sheet = sheet
	if not standing.bind(sim):
		wrong.append("the standings won't bind")
	var talk := Talk.new()
	talk.load_all()
	talk.standing = standing
	var craft := Craft.new()
	craft.bind(sim)
	talk.craft = craft
	var cell := Cell.new()
	cell._book = Casebook.new()
	cell._book.load_all()
	world.add_child(cell)

	var w := Work.new()
	w.scene = cell
	w.steel = steel
	w.trade = trade
	w.standing = standing
	w.crimes = crimes
	w.talk = talk
	w.cell = "work_check"
	w.place = "THE GILDED GULL"
	w.run_seed = 77
	var n: PackedInt32Array = sim.call("work_load", Sheet.content_dir().to_utf8_buffer(), 77)
	if not w.bind(sim):
		wrong.append("work_load isn't across the bridge")
		_done()
		return
	world.add_child(w)
	var people: Array = []
	for t: Dictionary in [MAELL, VENN, FINCH, VESS, WAKE, BRANN, SERF, SAILOR, WATCHMAN, LARK, CARTER]:
		people.append({"tags": t})
	people.append({"tags": {"id": "rat_11", "call": "A rat"}})
	w.cast(people)
	w.open_cell()
	if n.size() < 5 or n[0] != 10 or n[1] != 3 or n[2] != 2 or n[4] != 5:
		wrong.append("the raws came across as %s (10 offers, 3 brokers, 2 lines, 5 plots)" % [n])
	if w.roll().size() != 5:
		wrong.append("the roll has %d plots" % w.roll().size())

	_contracts(w, cell, talk, trade, standing, sim, crimes)
	_lines(w, talk, standing, crimes)
	_roofs(w, cell, talk, standing, sim, crimes)
	_errands(w, cell, talk, trade, sim)
	_legend(w, cell, crimes)
	_roll(w, trade, talk)
	_save(w, sim, cell, steel, trade, standing, crimes, talk)
	_page(w)
	_done()


func _ask(talk: Talk, tags: Dictionary, topic: String) -> Dictionary:
	if not talk.topics_for(tags).has(topic):
		wrong.append("%s has no %s on the list: %s" % [tags.get("who", tags.get("call")), topic, talk.topics_for(tags)])
		return {"text": ""}
	return talk.ask(tags, topic)


func _topic(talk: Talk, tags: Dictionary, prefix: String) -> String:
	for t: String in talk.topics_for(tags):
		if t.begins_with(prefix):
			return t
	return ""


func _contracts(w: Work, cell: Cell, talk: Talk, trade: Trade, standing: Standing, sim: Object, crimes: Crimes) -> void:
	w.refresh()
	var board := w.contracts()
	if board.size() != 4:
		wrong.append("night 0's board has %d jobs on it, not 4" % board.size())
	# Finch won't talk work to a stranger; Venn will, the Row not being down on you
	var finch := talk.topics_for(FINCH)
	for t: String in finch:
		if t.begins_with("work.offer."):
			wrong.append("Finch offered a stranger %s" % talk.title_of(t))
	if not finch.has("work.ask") or talk.ask(FINCH, "work.ask").get("ok", true):
		wrong.append("Finch's list for a stranger is %s" % [finch])
	# a night with Venn's spirits on it
	var job: Dictionary = {}
	for d in 12:
		cell.d = d
		w.refresh()
		for c: Dictionary in w.contracts():
			if String(c["broker_id"]) == "venn" and int(c["state"]) == Work.Deal.OFFERED:
				job = c
				break
		if not job.is_empty():
			break
	if job.is_empty():
		wrong.append("Venn had no work in twelve nights")
		return
	var topic := "work.offer.%d" % int(job["id"])
	if not talk.topics_for(VENN).has(topic) or talk.title_of(topic) != Work._sentence(String(job["label"])):
		wrong.append("Venn's job reads %s on the list" % talk.title_of(topic))
	var got := _ask(talk, VENN, topic)
	if not String(got["text"]).contains(String(job["brief"])) or int(w._contract(int(job["id"]))["state"]) != Work.Deal.TAKEN:
		wrong.append("taking Venn's job said %s" % got["text"])
	if not w.objective().begins_with(String(job["label"])):
		wrong.append("the objective line is %s" % w.objective())
	var turn := "work.in.%d" % int(job["id"])
	got = _ask(talk, VENN, turn)
	if got.get("ok", false) or String(got["text"]).is_empty():
		wrong.append("an empty sack was paid: %s" % got)
	var units := int(job["units"])
	sim.call("sack_add", int(job["good"]), units)
	var coin := trade.coin
	var row := standing.standing("merchants")
	got = _ask(talk, VENN, turn)
	if not got.get("ok", false) or trade.coin != coin + int(job["pay"]) or not String(got["text"]).ends_with("(%dC)" % int(job["pay"])):
		wrong.append("handing over %d paid %d (the job said %d): %s" % [units, trade.coin - coin, int(job["pay"]), got["text"]])
	if standing.standing("merchants") != row + 2 + units / 2:
		wrong.append("the Row went %d -> %d for %d units (2 + units/2)" % [row, standing.standing("merchants"), units])
	var b: PackedInt32Array = sim.call("work_board")
	if b[2] != 1 or b[4] != int(job["pay"]):
		wrong.append("the board's paid tally reads %s" % [b])

	# the Watch's bounty, off Sergeant Vess: scalps want the Flame's mark
	var bounty: Dictionary = {}
	for d in range(cell.d + 1, cell.d + 20):
		cell.d = d
		w.refresh()
		for c: Dictionary in w.contracts():
			if String(c["broker_id"]) == "cull" and int(c["state"]) == Work.Deal.OFFERED:
				bounty = c
				break
		if not bounty.is_empty():
			break
	if bounty.is_empty():
		wrong.append("the Watch had no bounty in twenty nights")
		return
	_ask(talk, VESS, "work.offer.%d" % int(bounty["id"]))
	sim.call("sack_add", Contraband.Good.SCALP, int(bounty["units"]))
	got = _ask(talk, VESS, "work.in.%d" % int(bounty["id"]))
	if got.get("ok", true) or String(got["text"]) != "THE FLAME HAS NOT SIGNED FOR THESE.":
		wrong.append("unmarked scalps said %s" % got["text"])
	var marks := Contraband.new()
	marks.marked = int(bounty["units"])
	Contraband.here = marks
	coin = trade.coin
	got = _ask(talk, VESS, "work.in.%d" % int(bounty["id"]))
	if not got.get("ok", false) or trade.coin != coin + int(bounty["pay"]) or marks.marked != 0:
		wrong.append("marked scalps said %s, paid %d, %d marks left" % [got["text"], trade.coin - coin, marks.marked])
	Contraband.here = null
	marks.free()

	# the Watch takes the goods, and the job with them
	var run: Dictionary = {}
	for d in range(cell.d + 1, cell.d + 20):
		cell.d = d
		w.refresh()
		for c: Dictionary in w.contracts():
			if String(c["broker_id"]) == "venn" and int(c["state"]) == Work.Deal.OFFERED:
				run = c
				break
		if not run.is_empty():
			break
	if run.is_empty():
		wrong.append("no second job off Venn")
		return
	_ask(talk, VENN, "work.offer.%d" % int(run["id"]))
	sim.call("sack_add", int(run["good"]), 1)
	w._process(0.0)
	sim.call("sack_take", int(run["good"]), 1)
	Hooks.on.arrested.emit({"seized": 1})
	if int(w._contract(int(run["id"]))["state"]) != Work.Deal.SEIZED or int(sim.call("work_board")[3]) != 1:
		wrong.append("the Watch took the goods and the job's %s" % [w._contract(int(run["id"]))])
	# a job that's run out of nights
	var late: Dictionary = {}
	for d in range(cell.d + 1, cell.d + 20):
		cell.d = d
		w.refresh()
		for c: Dictionary in w.contracts():
			if String(c["broker_id"]) == "venn" and int(c["state"]) == Work.Deal.OFFERED:
				late = c
				break
		if not late.is_empty():
			break
	if late.is_empty():
		wrong.append("no third job off Venn")
		return
	_ask(talk, VENN, "work.offer.%d" % int(late["id"]))
	sim.call("sack_add", int(late["good"]), int(late["units"]))
	cell.d = int(late["due"]) + 1
	w.refresh()
	if talk.topics_for(VENN).has("work.in.%d" % int(late["id"])) \
			or int(w._contract(int(late["id"])).get("state", Work.Deal.EXPIRED)) != Work.Deal.EXPIRED:
		wrong.append("a job past its night's still on you: %s" % [w._contract(int(late["id"]))])
	sim.call("sack_take", int(late["good"]), int(late["units"]))
	if crimes == null:
		wrong.append("no ledger")


func _lines(w: Work, talk: Talk, standing: Standing, crimes: Crimes) -> void:
	var flame := w._lines.find("flame-disciple")
	if flame < 0 or w._lines.find("skyrunner-tenant") < 0:
		wrong.append("the lines are %s" % [w._lines])
		return
	if w.quest(flame)["started"]:
		wrong.append("the Disciple's line started before the oath")
	var got := talk.ask(MAELL, Standing.JOIN)
	var q := w.quest(flame)
	if not got.get("ranked", false) or not q["started"] or int(q["stage"]) != 1 or String(q["key"]) != "nightpot":
		wrong.append("after the oath the line's at %s" % [q])
	var beat := "work.beat.%d" % flame
	if not talk.topics_for(MAELL).has(beat) or talk.title_of(beat) != "The night pot (0/3)":
		wrong.append("the night pot reads %s" % talk.title_of(beat))
	got = talk.ask(MAELL, beat)
	if got.get("ok", true) or int(w.quest(flame)["stage"]) != 1:
		wrong.append("the night pot was done with no drinks stood")
	var temple := standing.standing("temple")
	for i in 3:
		Work.count("drinks")
	got = _ask(talk, MAELL, beat)
	if not got.get("ok", false) or int(w.quest(flame)["stage"]) != 2 or standing.standing("temple") != temple + 14:
		wrong.append("three drinks: %s, the Temple %d -> %d" % [got.get("text"), temple, standing.standing("temple")])
	if w.journal().size() != 2:
		wrong.append("the journal has %d lines after two stages" % w.journal().size())
	if talk.topics_for(MAELL).has(beat):
		wrong.append("Maell has the Captain's stage")
	got = _ask(talk, WAKE, beat)
	got = _ask(talk, MAELL, beat)
	if int(w.quest(flame)["stage"]) != 4 or String(w.quest(flame)["key"]) != "lamp":
		wrong.append("past the Captain and the letters the line's at %s" % w.quest(flame)["key"])
	var known := talk.craft.known.size()
	got = _ask(talk, MAELL, beat)
	if not got.get("ok", false) or talk.craft.known.size() != known + 1 or String(w.quest(flame)["key"]) != "forge":
		wrong.append("the lamp: %s, %d craftings" % [got.get("text"), talk.craft.known.size()])
	if talk.topics_for(MAELL).has(beat):
		wrong.append("the forge stage is on the list for a Disciple (it wants Acolyte)")
	if crimes == null:
		return


func _roofs(w: Work, cell: Cell, talk: Talk, standing: Standing, sim: Object, crimes: Crimes) -> void:
	var tenant := w._lines.find("skyrunner-tenant")
	var got := talk.ask(FINCH, Standing.JOIN)
	if not got.get("ranked", false) or String(w.quest(tenant)["key"]) != "hands":
		wrong.append("Finch's oath: %s, the line's at %s" % [got.get("text"), w.quest(tenant)["key"]])
	crimes.note(Crimes.Act.LIFT, false)
	crimes.note(Crimes.Act.SMUGGLE, false)   # not what this stage counts
	if int(w.quest(tenant)["counter"]) != 1:
		wrong.append("a lift and a run counted %d toward two purses" % int(w.quest(tenant)["counter"]))
	crimes.note(Crimes.Act.LIFT, false)
	got = _ask(talk, FINCH, "work.beat.%d" % tenant)
	if not got.get("ok", false) or String(w.quest(tenant)["key"]) != "box":
		wrong.append("two purses: %s" % got.get("text"))
	# up the roofs' ladder to the top: the lair, and the work a Robber's sent on
	sim.call("skills_add", "skyrunning".to_utf8_buffer(), 18)
	sim.call("standing_seed", "skyrunners".to_utf8_buffer(), 72)
	for i in 3:
		standing.ask(Standing.RISE, FINCH)
	if not standing.unlocked("skyrunners", "lair"):
		wrong.append("a Skyrunner hasn't the lair: %s" % [standing.row("skyrunners")])
	crimes.note(Crimes.Act.LIFT, true)
	crimes.note(Crimes.Act.BURGLE, true)
	if crimes.heat() <= 0:
		wrong.append("a seen box put no heat on you")
	if not talk.topics_for(FINCH).has("work.favour") or talk.title_of("work.favour") != "Go to ground":
		wrong.append("Finch has no favour for a Skyrunner")
	got = _ask(talk, FINCH, "work.favour")
	if not got.get("ok", false) or crimes.heat() != 0 or crimes.warrant():
		wrong.append("going to ground: %s, heat %d" % [got.get("text"), crimes.heat()])
	if talk.topics_for(VESS).has("work.favour"):
		wrong.append("Vess has a favour for somebody the Watch hasn't made Sergeant")
	# a recovery job, and the box that gives up its piece
	var piece: Dictionary = {}
	for d in range(cell.d + 1, cell.d + 40):
		cell.d = d
		w.refresh()
		for c: Dictionary in w.contracts():
			if int(c["good"]) == Contraband.Good.ARTIFACT and int(c["state"]) == Work.Deal.OFFERED:
				piece = c
				break
		if not piece.is_empty():
			break
	if piece.is_empty():
		wrong.append("a Robber saw no recovery work in forty nights")
		return
	_ask(talk, FINCH, "work.offer.%d" % int(piece["id"]))
	var had := int(sim.call("sack")[Contraband.Good.ARTIFACT])
	crimes.note(Crimes.Act.BURGLE, false)
	var now := w._contract(int(piece["id"]))
	if int(now["recovered"]) != 1 or int(sim.call("sack")[Contraband.Good.ARTIFACT]) != had + 1:
		wrong.append("a box on a recovery job gave %d pieces, recovered %d" % [int(sim.call("sack")[Contraband.Good.ARTIFACT]) - had, int(now["recovered"])])
	if not w.said.begins_with("IN THE BOX:"):
		wrong.append("the box's piece said %s" % w.said)


func _errands(w: Work, cell: Cell, talk: Talk, trade: Trade, sim: Object) -> void:
	var fetch := _errand_of(w, cell, true)
	if fetch.is_empty():
		wrong.append("forty days of errands had nobody wanting anything fetched")
		return
	if not String(fetch["brief"]).contains(String(fetch["giver_name"])):
		wrong.append("an errand's brief doesn't name its giver: %s" % fetch["brief"])
	var giver := _giver(w, int(fetch["giver"]))
	if giver.is_empty():
		wrong.append("nobody in the cast gives errand %d" % int(fetch["id"]))
		return
	var got := _ask(talk, giver, "work.errand.%d" % int(fetch["id"]))
	if not got.get("ok", false):
		wrong.append("taking an errand said %s" % got.get("text"))
	sim.call("sack_add", int(fetch["good"]), int(fetch["units"]))
	var coin := trade.coin
	got = _ask(talk, giver, "work.settle.%d" % int(fetch["id"]))
	if not got.get("ok", false) or trade.coin != coin + int(fetch["pay"]):
		wrong.append("settling a fetch: %s, %d coin" % [got.get("text"), trade.coin - coin])
	var word := _errand_of(w, cell, false)
	if word.is_empty():
		wrong.append("forty days of errands had no word to carry")
		return
	var from := _giver(w, int(word["giver"]))
	var to := _giver(w, int(word["target"]))
	_ask(talk, from, "work.errand.%d" % int(word["id"]))
	coin = trade.coin
	got = _ask(talk, to, "work.settle.%d" % int(word["id"]))
	if not got.get("ok", false) or trade.coin != coin + int(word["pay"]):
		wrong.append("carrying word: %s" % got.get("text"))
	var hand := talk.topics_for(SERF)
	if hand.has("work.hand") and not String(talk.ask(SERF, "work.hand")["text"]).contains("WANTS SOMEBODY TO"):
		wrong.append("who needs a hand said nothing of anybody")


## The first day from tomorrow with an errand of that kind on offer, and the errand.
func _errand_of(w: Work, cell: Cell, fetch: bool) -> Dictionary:
	for d in range(cell.d + 1, cell.d + 40):
		cell.d = d
		w.refresh()
		for e: Dictionary in w.errands():
			if int(e["state"]) == 0 and e["fetch"] == fetch:
				return e
	return {}


func _giver(w: Work, id: int) -> Dictionary:
	for t: Dictionary in [MAELL, VENN, FINCH, VESS, WAKE, BRANN, SERF, SAILOR, WATCHMAN, LARK, CARTER]:
		if w.actor_of(t) == id:
			return t
	return {}


func _legend(w: Work, cell: Cell, crimes: Crimes) -> void:
	var l := w.legend()
	if l.is_empty() or l["rows"].size() != 5:
		wrong.append("the legend reads %s" % [l])
		return
	var wire := int(l["rows"][0]["score"])
	crimes.note(Crimes.Act.LIFT, false)
	if int(w.legend()["rows"][0]["score"]) != wire + 2:
		wrong.append("a lift moved the Wire %d -> %d (two a purse)" % [wire, int(w.legend()["rows"][0]["score"])])
	var flame := int(l["rows"][2]["score"])
	cell._book.closed = true
	if int(w.legend()["rows"][2]["score"]) != flame + 30:
		wrong.append("a shut case moved the Flame %d -> %d" % [flame, int(w.legend()["rows"][2]["score"])])
	cell._book.closed = false
	w._rungs = [0, 0, 0, 0, 0]
	w._plates.clear()
	w._watch_legend()
	if w._plates.is_empty() or not String(w._plates[0][0]).begins_with("THE WIRE  --  "):
		wrong.append("the legend climbed and the plate says %s" % [w._plates])
	var called := Ending.called(w.legend())
	if not called.begins_with("The quay calls you ") or called == Ending.NOBODY:
		wrong.append("the last card reads %s" % called)
	if Ending.titled("THE WARD'S OWN SHADOW") != "the Ward's Own Shadow" or Ending.titled("ROOF-WALKER") != "Roof-Walker":
		wrong.append("titles come out %s and %s" % [Ending.titled("THE WARD'S OWN SHADOW"), Ending.titled("ROOF-WALKER")])
	if Ending.called({}) != Ending.NOBODY:
		wrong.append("no legend isn't nobody")


func _roll(w: Work, trade: Trade, talk: Talk) -> void:
	var gullet := -1
	for p: Dictionary in w.roll():
		if String(p["id"]) == "C4_GULLET":
			gullet = int(p["index"])
			if int(p["tenure"]) != Work.Tenure.VACANT or int(p["rent"]) != 700:
				wrong.append("the Gullet's on the roll as %s" % [p])
	if gullet < 0:
		wrong.append("the Gullet isn't on the roll")
		return
	var roll := String(_ask(talk, MAELL, "work.roll")["text"])
	if not roll.contains("THE GULLET. THE CHARGE IS VACANT. THE FIRST QUARTER'S CHARGE-RENT IS 700.") or not roll.contains("GLEBE -- CHURCH GROUND, NEVER LET."):
		wrong.append("the roll reads %s" % roll)
	trade.add_coin(-trade.coin)
	trade.add_coin(100)
	var got := _ask(talk, MAELL, "work.petition")
	if got.get("ok", true) or String(got["text"]) != "THE FIRST QUARTER'S CHARGE-RENT IS 700. YOU DO NOT CARRY IT.":
		wrong.append("a petition with 100 said %s" % got.get("text"))
	trade.add_coin(700)
	got = _ask(talk, MAELL, "work.petition")
	if not got.get("ok", false) or trade.coin != 100 or not String(got["text"]).contains("YOU ARE DEN DUKE OF THE GULLET"):
		wrong.append("a petition with 800 said %s, left %d" % [got.get("text"), trade.coin])
	if not w.roll()[gullet]["yours"] or talk.topics_for(MAELL).has("work.petition"):
		wrong.append("the Gullet isn't yours on the roll")


func _save(w: Work, sim: Object, cell: Cell, steel: Steel, trade: Trade, standing: Standing, crimes: Crimes, talk: Talk) -> void:
	var kept := w.keep()
	var before := [w.contracts(), w.errands(), w.quests(), w.journal(), w.roll()]
	var back := Work.new()
	back.scene = cell
	back.steel = steel
	back.trade = trade
	back.standing = standing
	back.crimes = crimes
	back.talk = talk
	back.cell = "work_check"
	back.run_seed = 77
	back.bind(sim)
	back.take(JSON.to_native(JSON.from_native(kept)))
	var after := [back.contracts(), back.errands(), back.quests(), back.journal(), back.roll()]
	for i in before.size():
		if JSON.stringify(before[i]) != JSON.stringify(after[i]):
			wrong.append("part %d of the work didn't come back: %s\n  vs %s" % [i, before[i], after[i]])
	back.free()


func _page(w: Work) -> void:
	var cols := WorkPanel.columns_of(w)
	var heads: Array = []
	for c: Array in cols:
		for r: Dictionary in c:
			if r.has("head"):
				heads.append(r["head"])
	for h: String in ["ON YOU", "THE LINES", "THE JOURNAL", "THE LEGEND", "THE QUAY CALLS YOU"]:
		if not heads.has(h):
			wrong.append("the work page has no %s: %s" % [h, heads])
	w.open_page()
	var rows := 0
	for c: VBoxContainer in w._panel._cols:
		rows += c.get_child_count()
	if not w._panel.open or not w.get_tree().paused or rows == 0:
		wrong.append("the work page came up open %s, the world stopped %s, %d rows on it" % [w._panel.open, w.get_tree().paused, rows])
	w._panel.end()
	if w._panel.open or w.get_tree().paused:
		wrong.append("shutting the work page left the world stopped")
	var o := false
	for e: InputEvent in InputMap.action_get_events(&"work"):
		if e is InputEventKey and (e as InputEventKey).physical_keycode == KEY_L:
			o = true
	if not o:
		wrong.append("L isn't the work page's key")
	var listed := false
	for row: Array in Controls.ROWS:
		if row[0] == &"work":
			listed = true
	if not listed:
		wrong.append("the controls page doesn't list the work page")


func _done() -> void:
	if wrong.is_empty():
		print("work check: ok")
		quit(0)
	else:
		for x in wrong:
			print("work check: " + x)
		quit(1)
