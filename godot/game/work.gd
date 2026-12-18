class_name Work
extends Node
## Work and what it makes of you: the old build's contract board, the errands people give you, the
## two guild lines past the oath, the favours a top rung buys, the Flame's tenure roll, and the
## legend the ward keeps on you. The rules are the sim's (native/godot/gdext_work.cpp over
## sim/contract, sim/questline, sim/legend and sim/compound); the people, the words and the page
## are here.
##
##   - contracts: three brokers, the old build's. Venn has the Merchant Row's work and wants you
##     not to be on the wrong side of the Row; Finch has the roofs' and wants you sworn; the
##     Watch's bounty is anybody's, from Watchman Cull or, since he's the Watch you can walk up
##     to, Sergeant Vess. A job's taken, carried and handed over before its night's out; the
##     broker's guild warms to you for it and the hands that carried it learn. Scalps want the
##     Flame's mark (the one game/contraband.gd's priest puts on them). A recovery job's piece
##     comes out of the first box you crack while it's on. The Watch taking the goods off you
##     takes the job with them.
##   - errands: what a shopkeeper, a watchman, a thief, the Flame's people want fetched or said,
##     four a day, off the people of the cell you're in (the old board drew off the whole ward;
##     a Godot cell has its own few dozen, so it draws off them). "Who needs a hand?" off anybody.
##   - the lines: the Disciple's Oath (Maell) and the Quiet Tenant (Finch), every stage after the
##     oath that game/standing.gd signs you on with. Counted stages count what you do once the
##     stage is the one you're on: a lift, a box, a bale, a sale to the fence, a lean off
##     Hooks.on.crime; a drink stood (tally("drinks")), a climb or a leap (tally("climbs"),
##     tally("leaps")) from whatever does those. The lamp is Maell's lesson; the forge stage
##     waits on forged().
##   - favours: the roofs' top rung (lair) has Finch put you to ground, heat and paper both gone;
##     the Watch's Sergeant (warrant) has Vess lose the file.
##   - the roll: any of the Flame's people will read you the roll of the charges, and a vacant one
##     can be petitioned for at the first quarter's charge-rent.
##   - the legend: five tracks off what you've done, a title off the best, a plate when one climbs
##     a rung, and the epilogue's last card (game/ending.gd).
##
## L opens the page (game/work_panel.gd): the jobs on you, the errands, the lines and their log,
## and the legend. The objective line comes up under the purse when it changes.
##
## One part of the save, "work": the sim's bytes, and the legend's rungs as last seen.

const PART := "work"
const BARKS := ["barks/contract_barks.json", "barks/legend_barks.json", "barks/roof_barks.json",
		"barks/flame_barks.json"]
const TRACKS := ["wire", "roofs", "flame", "trade", "law"]
const GOODS := ["scalp", "dust", "moonshine", "flower", "artifact"]

enum Deal { OFFERED, TAKEN, PAID, EXPIRED, SEIZED }                    # contract.hpp's ContractState
enum Took { TAKEN, NO_SUCH, NOT_OFFERED, HANDS_FULL }                   # TakeResult, RadiantTakeResult
enum Settled { PAID, NO_SUCH, NOT_YOURS, SHORT, LATE, NEEDS_SANCTION }  # TurnInResult
enum Kind { OATH, ALMS, TALK, TEACH, FORGE, UNKNOWN, TALLY }            # questline.hpp's StageKind
enum Tenure { GLEBE, CHARGED, PLEDGED, VACANT }
enum Petition { DONE, NO_SUCH, CANNOT_AFFORD, ALREADY_HELD, NO_CAUSE, NOT_VACANT }   # TenureResult

## What each act on your ledger counts toward, the old build's crimeTally.
const TALLY := {Crimes.Act.LIFT: "lifts", Crimes.Act.BURGLE: "cracks", Crimes.Act.SMUGGLE: "runs",
		Crimes.Act.FENCE: "fences", Crimes.Act.EXTORT: "leans", Crimes.Act.ROOF_RUN: "roofs"}
## Who keeps a broker's book here. The Watch's bounty is Cull's in the raws; he isn't in a cell yet,
## so the Sergeant keeps it too.
const BROKER_OF := {"venn": "venn", "finch": "finch", "cull": "cull", "vess": "cull"}
## A top rung's favour: the token, what it's called on the list, and what's said if the line's quiet.
const FAVOURS := [["lair", "Go to ground", "crime.ground", "GONE TO GROUND."],
		["warrant", "Lose the file", "crime.file", "THE FILE IS LOST."]]
## What a rung's tokens open, in so many words, for the sheet. A token nothing in the ward reads yet
## isn't here, and the sheet says so rather than promise it.
const OPENS := {"teaching": "Maell teaches you", "forge": "composing a crafting with Maell",
		"price": "the member's rate at their counters", "fence": "a better share at the fence",
		"roof": "a roof to sleep under", "lair": "going to ground with Finch",
		"grace": "a door's grace in a brawl", "warrant": "Vess losing the file", "bunk": "a bunk at the Mission"}
const OBJECTIVE_HOLD := 6.0
const PLATE_HOLD := 7.0

static var here: Work

var sim: Object
var scene: Node
var trade: Trade
var standing: Standing
var crimes: Crimes
var talk: Talk
var steel: Steel
var cell := ""
var place := ""                  # what the cell's called, the way an errand's brief names it
var run_seed := 1
var said := ""                   # the last line, for a check
var forge_done := false          # the forge stage's crafting's been composed (forged())
var _barks: Dictionary = {}
var _lines: Array = []           # questline ids, the sim's order
var _brokers := 0
var _actors: Dictionary = {}     # Ward.key_of -> the errand board's id for them
var _image: Array = []
var _rungs: Array = []           # the legend's rungs as last seen; empty till it's been read once
var _sack_was := PackedInt32Array()
var _goal_was := ""
var _goal_t := 0.0
var _plate_t := 0.0
var _plates: Array = []          # [head, body] waiting for the glass to be free
var _layer: CanvasLayer
var _goal: Plate
var _goal_line: Label
var _plate: Plate
var _plate_head: Label
var _plate_body: Label
var _panel: WorkPanel
var _legend_t := 0.0


## Onto a cell, after its standing and its brawl are bound (scenes/synty_scene.gd). Null if the
## sim hasn't the work in it.
static func attach(cell_scene: Node) -> Work:
	here = null
	var st: Steel = cell_scene.get("_steel")
	if st == null or st.sim == null or not st.sim.has_method("work_load"):
		return null
	var w := Work.new()
	w.name = "Work"
	w.scene = cell_scene
	w.steel = st
	w.trade = cell_scene.get("_trade")
	w.standing = cell_scene.get("_standing")
	w.crimes = cell_scene.get("_crimes")
	w.talk = cell_scene.get("_talk")
	w.cell = String(cell_scene.get("_here")).get_file().get_basename()
	w.place = String(cell_scene.get("_title")).to_upper()
	w.run_seed = absi(hash(JSON.stringify(cell_scene.get("_who")))) + 1
	if not w.bind(st.sim):
		return null
	cell_scene.add_child(w)
	w.cast(cell_scene.get("_people"))
	w.open_cell()
	return w


## The sim's boards, empty, then whatever came through the door. False if it hasn't the calls.
func bind(s: Object) -> bool:
	sim = s
	if s == null or not s.has_method("work_load"):
		return false
	var n: PackedInt32Array = s.call("work_load", Sheet.content_dir().to_utf8_buffer(), run_seed)
	if n.size() < 5:
		return false
	_lines.clear()
	_brokers = n[1]
	for i in n[2]:
		_lines.append(_text(2, i, 0))
	if _barks.is_empty():
		_read_barks()
	if not _image.is_empty():
		s.call("work_take_back", PackedByteArray(_image))
	here = self
	return true


func live() -> bool:
	return sim != null and sim.has_method("work_load")


func open_cell() -> void:
	here = self
	Saves.part(PART, keep, take)
	Hooks.on.crime.connect(_on_crime)
	Hooks.on.arrested.connect(_on_arrested)
	Talk.provide(self)
	_build_glass()
	_panel = WorkPanel.new()
	_panel.work = self
	_panel.closed.connect(_on_page_closed)
	add_child(_panel)
	_sworn()
	refresh()


func keep() -> Dictionary:
	if live():
		_image = Array(sim.call("work_keep"))
	return {"sim": _image.duplicate(), "rungs": _rungs.duplicate(), "forged": forge_done}


func take(d: Variant) -> void:
	if not d is Dictionary:
		return
	_image = (d as Dictionary).get("sim", []) if (d as Dictionary).get("sim") is Array else []
	_rungs = (d as Dictionary).get("rungs", []).duplicate() if (d as Dictionary).get("rungs") is Array else []
	forge_done = bool((d as Dictionary).get("forged", false))
	if live() and not _image.is_empty():
		sim.call("work_take_back", PackedByteArray(_image))
	_sworn()


func _read_barks() -> void:
	for file: String in BARKS:
		var doc: Variant = JSON.parse_string(FileAccess.get_file_as_string(Talk.raws().path_join(file)))
		if not doc is Dictionary:
			continue
		for t: Variant in (doc as Dictionary).get("tables", []):
			if t is Dictionary and not _barks.has(String(t.get("key", ""))):
				_barks[String(t.get("key", ""))] = t.get("rows", [])


## The first of `keys` with a line, `turn` picking the row. "" if none has.
func bark(keys: Array, turn: int = 0) -> String:
	for k: String in keys:
		var rows: Array = _barks.get(k, [])
		if not rows.is_empty():
			return String(rows[absi(turn) % rows.size()])
	return ""


func _text(kind: int, id: int, what: int) -> String:
	if not live():
		return ""
	var codes: PackedInt32Array = sim.call("work_text", kind, id, what)
	var bytes := PackedByteArray()
	bytes.resize(codes.size())
	for i in codes.size():
		bytes[i] = codes[i]
	return bytes.get_string_from_utf8()


## The day off the cell's clock.
func day() -> int:
	if scene != null and scene.has_method("law"):
		return int(scene.call("law").get("day", 0))
	return 0


## Tonight's board, and this cell's errands, drawn if the day's turned since they last were.
func refresh() -> void:
	if not live():
		return
	sim.call("work_day", day(), run_seed)
	sim.call("work_errands_day", day(), run_seed + absi(hash(cell)) % 100000)


# ---------------------------------------------------------------- who's who
## The cell's people as the errand board's cast: who they are to an errand (the sim's WardType)
## and what the brief calls them.
func cast(people: Variant) -> void:
	if not live():
		return
	sim.call("work_cast_clear")
	_actors.clear()
	if not people is Array:
		return
	for p: Variant in people:
		if not p is Dictionary or not (p as Dictionary).get("tags") is Dictionary:
			continue
		var tags: Dictionary = p["tags"]
		var type := type_of(tags)
		if type < 0:
			continue
		var key := Ward.key_of(cell, tags)
		var id := absi(hash(key)) % 900000 + 1
		_actors[key] = id
		sim.call("work_cast_add", id, type, called(tags).to_utf8_buffer(), place.to_utf8_buffer())


## sim/ward_actors.hpp's WardType for somebody by the job and the word the cell gives them: -1 for
## something that isn't anybody's to send on an errand (a rat).
static func type_of(tags: Dictionary) -> int:
	var job := String(tags.get("job", ""))
	var call := String(tags.get("call", "")).to_lower()
	var who := String(tags.get("who", ""))
	if who == "finch" or call.contains("knife") or call.contains("oil-runner") or call == "quiet tenant":
		return 8    # Thief
	match job:
		"clergy":
			return 9 if call.contains("priest") else 10   # PriestOfTheFlame, DiscipleOfTheFlame
		"watch":
			return 5    # MilitiaWatch
		"trade":
			return 1    # Shopkeeper
		"maritime":
			return 3 if (call.contains("fish") or call.contains("eel") or call.contains("boat")) else 2   # Fisher, Sailor
		"serf":
			if call.contains("carter"):
				return 4    # Carter
			if call.contains("rat-catcher") or call.contains("yard"):
				return 11   # AnimalKeeper
			return 0    # Serf
		"wastrel":
			return 7 if (call.contains("lark") or call.contains("boy")) else 6   # Urchin, Wastrel
	return -1


## What an errand calls somebody: their name if the ward has one for them, else what they are.
func called(tags: Dictionary) -> String:
	var who := String(tags.get("who", ""))
	if talk != null and talk.notables.has(who):
		return String(talk.notables[who]["name"])
	if tags.has("name"):
		return String(tags["name"])
	return "the " + String(tags.get("call", "stranger")).to_lower()


func actor_of(tags: Dictionary) -> int:
	return int(_actors.get(Ward.key_of(cell, tags), -1))


## Which broker's book this person keeps, -1 for none.
func broker_of(tags: Dictionary) -> int:
	var id := String(BROKER_OF.get(String(tags.get("who", "")), ""))
	if id.is_empty():
		return -1
	for i in _brokers:
		if _text(7, i, 0) == id:
			return i
	return -1


## Whether a broker will talk work with you: the old dialogue's brokerWillTalk. A public bounty is
## anybody's; a landlord wants you not on the wrong side of his guild (the old build read the
## person's own mind of you; there's no such ledger here yet, so it's his guild's); a guild's own
## work wants you sworn.
func will_talk(broker: int) -> bool:
	var needs := _text(7, broker, 3)
	var guild := _text(7, broker, 1)
	if needs == "none" or needs.is_empty():
		return true
	if standing == null:
		return false
	if needs == "acquaintance":
		return standing.standing(guild) >= 0
	return standing.member(guild)


# ---------------------------------------------------------------- the boards, read
## The contracts on the board: {id, broker, state, good, units, pay, posted, due, sanctioned,
## needs_mark, recovered, have, label, brief, broker_id, thing}.
func contracts() -> Array:
	var out: Array = []
	if not live():
		return out
	var v: PackedInt32Array = sim.call("work_contracts")
	for i in range(0, v.size() - 11, 12):
		var id := v[i]
		out.append({"id": id, "broker": v[i + 1], "state": v[i + 2], "good": v[i + 3], "units": v[i + 4],
				"pay": v[i + 5], "posted": v[i + 6], "due": v[i + 7], "sanctioned": v[i + 8] == 1,
				"needs_mark": v[i + 9] == 1, "recovered": v[i + 10], "have": v[i + 11],
				"label": _text(0, id, 0), "brief": _text(0, id, 1), "broker_id": _text(0, id, 2),
				"thing": _text(0, id, 5)})
	return out


## The errands: {id, fetch, giver, target, good, units, pay, state, posted, have, verb, brief,
## giver_name, target_name}.
func errands() -> Array:
	var out: Array = []
	if not live():
		return out
	var v: PackedInt32Array = sim.call("work_errands")
	for i in range(0, v.size() - 9, 10):
		var id := v[i]
		out.append({"id": id, "fetch": v[i + 1] == 0, "giver": v[i + 2], "target": v[i + 3], "good": v[i + 4],
				"units": v[i + 5], "pay": v[i + 6], "state": v[i + 7], "posted": v[i + 8], "have": v[i + 9],
				"verb": _text(1, id, 0), "brief": _text(1, id, 1), "giver_name": _text(1, id, 2),
				"target_name": _text(1, id, 4)})
	return out


## A questline where it stands: {index, id, title, faction, started, stage, counter, done, stages,
## kind, count, key, party, label, objective, counter_of}.
func quest(i: int) -> Dictionary:
	if not live():
		return {}
	var v: PackedInt32Array = sim.call("work_quest", i)
	if v.size() < 10:
		return {}
	var at := v[1]
	return {"index": i, "id": _text(2, i, 0), "title": _text(2, i, 1), "faction": _text(2, i, 2),
			"started": v[0] == 1, "stage": at, "counter": v[2], "done": v[3] == 1, "stages": v[4],
			"kind": v[5], "count": v[6], "key": _text(3, i * 64 + at, 0), "party": _text(3, i * 64 + at, 2),
			"label": _text(3, i * 64 + at, 3), "objective": _text(3, i * 64 + at, 4),
			"bark": _text(3, i * 64 + at, 6), "counts": _text(3, i * 64 + at, 7)}


func quests() -> Array:
	var out: Array = []
	for i in _lines.size():
		out.append(quest(i))
	return out


## The journal's log, oldest first.
func journal() -> Array:
	var out: Array = []
	if not live():
		return out
	for i in int(sim.call("work_journal")):
		out.append(_text(4, i, 0))
	return out


## The good's word for so many of it: "3 SCALPS".
func goods(good: int, n: int) -> String:
	return "%d %s" % [n, _text(8, good, n)]


## What you're doing, in one line: the soonest-due job on you, else the first line's next stage.
## The old HUD's objective line.
func objective() -> String:
	var soonest: Dictionary = {}
	for c: Dictionary in contracts():
		if int(c["state"]) == Deal.TAKEN and (soonest.is_empty() or int(c["due"]) < int(soonest["due"])):
			soonest = c
	if not soonest.is_empty():
		return "%s  %d/%d" % [String(soonest["label"]), mini(int(soonest["have"]), int(soonest["units"])),
				int(soonest["units"])]
	for q: Dictionary in quests():
		if q.get("started", false) and not q.get("done", true):
			return String(q["label"])
	return ""


# ---------------------------------------------------------------- the legend
## {rows: [{track, name, rung, score, next, title}], best, total, title, picks, look, price}.
func legend() -> Dictionary:
	if not live():
		return {}
	var read := 0
	var cold := 0
	var closed := false
	var book: Casebook = scene.get("_book") if scene != null else null
	if book != null:
		closed = book.closed
		for id: String in book.order:
			var s := book.state_of(id)
			if s == Casebook.COLD or s == Casebook.FOLLOWED:
				read += 1
			if s == Casebook.COLD:
				cold += 1
	var v: PackedInt32Array = sim.call("work_legend", read, cold, 1 if closed else 0)
	if v.size() < 20:
		return {}
	var rows: Array = []
	for t in 5:
		rows.append({"track": TRACKS[t], "name": _text(5, t * 8, 1), "rung": v[t * 3], "score": v[t * 3 + 1],
				"next": v[t * 3 + 2], "title": _text(5, t * 8 + v[t * 3], 0)})
	var best := v[15]
	return {"rows": rows, "best": best, "total": v[16], "title": String(rows[best]["title"]) if v[16] > 0 else "NOBODY",
			"picks": v[17], "look": v[18], "price": v[19]}


# ---------------------------------------------------------------- what's done out there
func _on_crime(act: int, _witnessed: bool, _heat: int) -> void:
	tally(String(TALLY.get(act, "")))
	if act == Crimes.Act.BURGLE and live():
		var id := int(sim.call("work_recover"))
		if id >= 0:
			var thing := _text(0, id, 5)
			_say("IN THE BOX: %s." % (thing.to_upper() if not thing.is_empty() else "THE PIECE THEY ASKED FOR"))


## The Watch has you. What they found was in the sack before it went: a job whose goods were in it
## goes with them.
func _on_arrested(charge: Dictionary) -> void:
	if not live() or int(charge.get("seized", 0)) <= 0 or _sack_was.size() < 5:
		return
	var lost := int(sim.call("work_seize", _sack_was[0], _sack_was[1], _sack_was[2], _sack_was[3], _sack_was[4]))
	if lost > 0:
		_say("THE WORK WENT WITH THE GOODS. %d %s." % [lost, "JOB" if lost == 1 else "JOBS"])


## One more of something a line's counted stage counts ("drinks", "climbs", "leaps"): whatever does
## the thing says so. How many lines it counted toward.
func tally(counter: String) -> int:
	if not live() or counter.is_empty():
		return 0
	return int(sim.call("work_tally", counter.to_utf8_buffer()))


static func count(counter: String) -> void:
	if here != null:
		here.tally(counter)


## A crafting of your own's been composed: the Disciple's last stage can be put to Maell.
static func forged() -> void:
	if here != null:
		here.forge_done = true


## Signed on through game/standing.gd: the guild's line has its oath behind it. And a body that's
## a member already (a save from before there was a journal) has its oath behind it too.
func _sworn() -> void:
	if not live() or standing == null:
		return
	for q: Dictionary in quests():
		if q.is_empty() or q["started"] or String(q["faction"]).is_empty():
			continue
		if standing.member(String(q["faction"])) and int(q["kind"]) == Kind.OATH:
			sim.call("work_quest_complete", int(q["index"]), 0, 0)


static func sworn(_faction: String) -> void:
	if here != null:
		here._sworn()


# ---------------------------------------------------------------- talk (Talk.provide)
func topics_for(tags: Dictionary) -> Array:
	var out: Array = []
	if not live():
		return out
	refresh()
	var who := String(tags.get("who", ""))
	var b := broker_of(tags)
	if b >= 0:
		var bid := _text(7, b, 0)
		var offered := 0
		for c: Dictionary in contracts():
			if String(c["broker_id"]) != bid:
				continue
			if int(c["state"]) == Deal.TAKEN:
				out.append("work.in.%d" % int(c["id"]))
			elif int(c["state"]) == Deal.OFFERED and will_talk(b):
				out.append("work.offer.%d" % int(c["id"]))
				offered += 1
		if offered == 0:
			out.append("work.ask")
	var me := actor_of(tags)
	if me >= 0:
		var faction := standing.faction_of(tags) if standing != null else ""
		var warm := faction.is_empty() or standing == null or standing.standing(faction) >= 0
		var others := false
		for e: Dictionary in errands():
			var st := int(e["state"])
			if st == 1 and ((e["fetch"] and int(e["giver"]) == me) or (not e["fetch"] and int(e["target"]) == me)):
				out.append("work.settle.%d" % int(e["id"]))
			elif st == 0 and int(e["giver"]) == me and warm:
				out.append("work.errand.%d" % int(e["id"]))
			elif st == 0 and int(e["giver"]) != me:
				others = true
		if others:
			out.append("work.hand")
	for q: Dictionary in quests():
		if q.is_empty() or not q["started"] or q["done"] or String(q["party"]) != who or who.is_empty():
			continue
		match int(q["kind"]):
			Kind.ALMS, Kind.TALLY, Kind.TALK:
				out.append("work.beat.%d" % int(q["index"]))
			Kind.TEACH:
				if standing != null and standing.unlocked(String(q["faction"]), "teaching"):
					out.append("work.beat.%d" % int(q["index"]))
			Kind.FORGE:
				if standing != null and standing.unlocked(String(q["faction"]), "forge"):
					out.append("work.beat.%d" % int(q["index"]))
	if standing != null:
		var g := standing.recruits(tags)
		if not g.is_empty() and not _favour(g).is_empty():
			out.append("work.favour")
	if String(tags.get("job", "")) == "clergy":
		out.append("work.roll")
		if _vacant() >= 0:
			out.append("work.petition")
	return out


func title_of(topic: String, tags: Dictionary) -> String:
	var bits := topic.split(".")
	match bits[1] if bits.size() > 1 else "":
		"offer":
			return _sentence(_text(0, int(bits[2]), 0))
		"in":
			var c := _contract(int(bits[2]))
			return "Hand over %s" % goods(int(c.get("good", 0)), int(c.get("units", 0))).to_lower()
		"ask":
			return "Ask about work"
		"errand":
			var e := _errand(int(bits[2]))
			if e.get("fetch", true):
				return "%s %s" % [_sentence(String(e.get("verb", ""))), goods(int(e.get("good", 0)), int(e.get("units", 0))).to_lower()]
			return "%s to %s" % [_sentence(String(e.get("verb", ""))), String(e.get("target_name", ""))]
		"settle":
			var e := _errand(int(bits[2]))
			if e.get("fetch", true):
				return "Hand over %s" % goods(int(e.get("good", 0)), int(e.get("units", 0))).to_lower()
			return "Pass the word from %s" % String(e.get("giver_name", ""))
		"hand":
			return "Who needs a hand?"
		"beat":
			var q := quest(int(bits[2]))
			var label := _sentence(String(q.get("label", "")))
			if int(q.get("kind", -1)) in [Kind.ALMS, Kind.TALLY]:
				label += " (%d/%d)" % [mini(int(q["counter"]), int(q["count"])), int(q["count"])]
			return label
		"favour":
			var f := _favour(standing.recruits(tags)) if standing != null else []
			return String(f[1]) if not f.is_empty() else ""
		"roll":
			return "Ask to see the roll"
		"petition":
			return "Petition for %s" % _sentence(_text(6, _vacant(), 1))
	return topic


## A shout as a line in a list: "THE NIGHT POT" -> "The night pot".
static func _sentence(s: String) -> String:
	var low := s.to_lower()
	return low.left(1).to_upper() + low.substr(1)


func is_new(topic: String, _tags: Dictionary) -> bool:
	return topic.begins_with("work.in.") or topic.begins_with("work.settle.") or topic.begins_with("work.beat.")


func answer(topic: String, tags: Dictionary) -> Variant:
	var bits := topic.split(".")
	var out: Dictionary
	match bits[1] if bits.size() > 1 else "":
		"offer":
			out = take_contract(int(bits[2]), tags)
		"ask":
			out = ask_work(tags)
		"in":
			out = hand_over(int(bits[2]))
		"errand":
			out = take_errand(int(bits[2]))
		"settle":
			out = settle(int(bits[2]))
		"hand":
			out = who_needs_a_hand(tags)
		"beat":
			out = beat(int(bits[2]), tags)
		"favour":
			out = favour(tags)
		"roll":
			out = {"text": roll_read(), "ok": true}
		"petition":
			out = petition()
		_:
			out = {"text": "", "ok": false}
	said = String(out.get("text", ""))
	_goal_check()
	return out


func _dim(text: String) -> String:
	return "[i][color=#%s]%s[/color][/i]" % [TalkPanel.DIM.to_html(false), text]


func _contract(id: int) -> Dictionary:
	for c: Dictionary in contracts():
		if int(c["id"]) == id:
			return c
	return {}


func _errand(id: int) -> Dictionary:
	for e: Dictionary in errands():
		if int(e["id"]) == id:
			return e
	return {}


## A job off the board. {text, ok}.
func take_contract(id: int, tags: Dictionary) -> Dictionary:
	var b := broker_of(tags)
	var bid := _text(7, b, 0) if b >= 0 else ""
	if b < 0 or not will_talk(b):
		var no := bark(["contract.blocked." + bid, "contract.blocked"])
		return {"text": no if not no.is_empty() else "NOTHING FOR YOU.", "ok": false}
	var got := int(sim.call("work_take", id))
	if got != Took.TAKEN:
		var full := bark(["contract.short"])
		return {"text": "YOU ARE CARRYING ENOUGH ALREADY." if full.is_empty() or got == Took.HANDS_FULL else full, "ok": false}
	var line := bark(["contract.take." + bid, "contract.take"], id)
	return {"text": "%s\n\n%s" % [line if not line.is_empty() else "TAKEN.", _dim(_text(0, id, 1))], "ok": true}


## Asking a broker for work there's none of tonight, or none for you.
func ask_work(tags: Dictionary) -> Dictionary:
	var b := broker_of(tags)
	var bid := _text(7, b, 0) if b >= 0 else ""
	if b >= 0 and not will_talk(b):
		var no := bark(["contract.blocked." + bid, "contract.blocked"])
		return {"text": no if not no.is_empty() else "NOTHING FOR YOU.", "ok": false}
	var none := bark(["contract.none." + bid, "contract.none"])
	return {"text": none if not none.is_empty() else "NOTHING TONIGHT.", "ok": false}


## The goods across the table. The Flame's mark on scalps is the one game/contraband.gd's priest
## put on them: what it marked goes on the job, and comes off the mark when they're handed over.
func hand_over(id: int) -> Dictionary:
	var c := _contract(id)
	if c.is_empty() or int(c["state"]) != Deal.TAKEN:
		return {"text": "NOT MY BUSINESS.", "ok": false}
	var marks: Object = Contraband.here
	if c["needs_mark"] and marks != null and int(marks.get("marked")) >= int(c["units"]):
		sim.call("work_sanction")
	var v: PackedInt32Array = sim.call("work_turn_in", id)
	var got := v[0] if v.size() >= 3 else Settled.NO_SUCH
	match got:
		Settled.PAID:
			if c["needs_mark"] and marks != null:
				marks.set("marked", maxi(0, int(marks.get("marked")) - v[2]))
			if trade != null:
				trade.add_coin(v[1])
			var line := bark(["contract.paid." + String(c["broker_id"]), "contract.paid"], id)
			_sack_was = sim.call("sack")
			return {"text": "%s (%dC)" % [line if not line.is_empty() else "COUNTED.", v[1]], "ok": true, "coin": v[1]}
		Settled.LATE:
			var late := bark(["contract.late"], id)
			return {"text": late if not late.is_empty() else "TOO LATE.", "ok": false}
		Settled.NEEDS_SANCTION:
			return {"text": "THE FLAME HAS NOT SIGNED FOR THESE.", "ok": false}
		Settled.SHORT:
			var short := bark(["contract.short"], id)
			return {"text": short if not short.is_empty() else "NOT THE NUMBER.", "ok": false}
	return {"text": "NOT MY BUSINESS.", "ok": false}


func take_errand(id: int) -> Dictionary:
	var got := int(sim.call("work_errand_take", id))
	if got != Took.TAKEN:
		return {"text": "YOU ARE CARRYING ENOUGH ALREADY." if got == Took.HANDS_FULL else "NOT MINE TO GIVE.", "ok": false}
	var line := bark(["radiant.take", "contract.take"], id)
	return {"text": "%s\n\n%s" % [line if not line.is_empty() else "TAKEN.", _dim(_text(1, id, 1))], "ok": true}


func settle(id: int) -> Dictionary:
	var v: PackedInt32Array = sim.call("work_errand_settle", id)
	if v.size() < 3 or v[0] != 0:
		var short := bark(["contract.short"], id)
		return {"text": short if not short.is_empty() else "NOT THE NUMBER.", "ok": false}
	if trade != null:
		trade.add_coin(v[1])
	_sack_was = sim.call("sack")
	var line := bark(["radiant.paid", "contract.paid"], id)
	return {"text": "%s (%dC)" % [line if not line.is_empty() else "COUNTED.", v[1]], "ok": true, "coin": v[1]}


## Who else on the street wants something done, off somebody who isn't them.
func who_needs_a_hand(tags: Dictionary) -> Dictionary:
	var me := actor_of(tags)
	for e: Dictionary in errands():
		if int(e["state"]) != 0 or int(e["giver"]) == me:
			continue
		var what := goods(int(e["good"]), int(e["units"])) if e["fetch"] else "TO " + String(e["target_name"]).to_upper()
		return {"text": "%s, AT %s, WANTS SOMEBODY TO %s %s." % [String(e["giver_name"]).to_upper(),
				place if not place.is_empty() else "THE QUAY", String(e["verb"]), what], "ok": true}
	return {"text": "NOT THAT I HAVE HEARD. ASK AGAIN TOMORROW.", "ok": false}


## A stage put to its party. A counted stage that's short has the task said again.
func beat(line: int, tags: Dictionary) -> Dictionary:
	var q := quest(line)
	if q.is_empty() or q["done"]:
		return {"text": "...", "ok": false}
	var stage := int(q["stage"])
	var kind := int(q["kind"])
	var lesson := ""
	if kind == Kind.TEACH:
		if talk == null or not talk.teaches(tags):
			return {"text": bark(["faction.%s.blocked" % q["faction"], "faction.blocked"]), "ok": false}
		var got := talk.ask(tags, Talk.LESSON)
		if String(got.get("taught", "")).is_empty():
			return {"text": String(got.get("text", "NOT YET.")), "ok": false}
		lesson = String(got.get("text", ""))
	elif kind == Kind.FORGE and not forge_done:
		return {"text": _dim(String(q["objective"])), "ok": false}
	elif kind in [Kind.ALMS, Kind.TALLY] and int(q["counter"]) < int(q["count"]):
		return {"text": bark([String(q["bark"])], stage) + "\n\n" + _dim(String(q["objective"])), "ok": false}
	var r: PackedInt32Array = sim.call("work_quest_complete", line, stage, 1)
	if r.size() < 3 or r[0] != 1:
		var no := bark(["faction.%s.blocked" % q["faction"], "faction.blocked"])
		return {"text": no if not no.is_empty() else "NOT YET.", "ok": false}
	var text := bark([String(q["bark"])], stage)
	if not lesson.is_empty():
		text += "\n\n" + lesson
	if r[1] == 1 and standing != null:
		var row := standing.row(String(q["faction"]))
		text += "\n\n" + _dim("YOU ARE %s OF %s." % [String(row.get("title", "")).to_upper(),
				standing.name_of(String(q["faction"])).to_upper()])
	var kept := journal()
	if not kept.is_empty():
		text += "\n\n" + _dim(String(kept[-1]))
	return {"text": text if not text.is_empty() else "...", "ok": true, "ranked": r[1] == 1}


## The token a guild's top rung gives, if this one has it: [token, list title, bark, plain line].
func _favour(guild: String) -> Array:
	if standing == null or guild.is_empty():
		return []
	for f: Array in FAVOURS:
		if standing.unlocked(guild, String(f[0])):
			return f
	return []


## What a top rung is for: the roofs put you somewhere for a week, the Sergeant loses the paper.
func favour(tags: Dictionary) -> Dictionary:
	var g := standing.recruits(tags) if standing != null else ""
	var f := _favour(g)
	if f.is_empty() or crimes == null:
		var no := bark(["faction.%s.blocked" % g, "faction.blocked"])
		return {"text": no if not no.is_empty() else "NOT SOMETHING YOU CAN ASK FOR.", "ok": false}
	if String(f[0]) == "lair":
		crimes.lie_low()
	else:
		crimes.quash()
	var line := bark([String(f[2])], crimes.heat())
	return {"text": line if not line.is_empty() else String(f[3]), "ok": true}


# ---------------------------------------------------------------- the roll
## The roll: [{index, id, name, tenure, yours, rent, penny, holder}].
func roll() -> Array:
	var out: Array = []
	if not live():
		return out
	var v: PackedInt32Array = sim.call("work_roll", day(), trade.coin if trade != null else 0)
	for i in range(0, v.size() - 3, 4):
		var at := i / 4
		out.append({"index": at, "id": _text(6, at, 0), "name": _text(6, at, 1), "tenure": v[i],
				"yours": v[i + 1] == 1, "rent": v[i + 2], "penny": v[i + 3], "holder": _text(6, at, 2)})
	return out


## The first charge on the roll that stands vacant and isn't yours, -1 for none.
func _vacant() -> int:
	for p: Dictionary in roll():
		if int(p["tenure"]) == Tenure.VACANT and not p["yours"]:
			return int(p["index"])
	return -1


## The roll as a priest reads it you, a charge a line (the old build read the one underfoot).
func roll_read() -> String:
	var lines: Array = []
	for p: Dictionary in roll():
		var line := String(p["name"]).to_upper() + ". "
		match int(p["tenure"]):
			Tenure.GLEBE:
				line += "GLEBE -- CHURCH GROUND, NEVER LET."
			Tenure.VACANT:
				line += "THE CHARGE IS VACANT. THE FIRST QUARTER'S CHARGE-RENT IS %d." % int(p["rent"])
			_:
				if p["yours"]:
					line += "YOU HOLD THE CHARGE. THE GROUND PENNY UNDER YOUR HOUSES IS %d A QUARTER." % int(p["penny"])
				else:
					var holder := String(p["holder"])
					line += "THE CHARGE IS HELD." if holder.is_empty() else "%s HOLDS THE CHARGE." % holder.to_upper()
					if int(p["tenure"]) == Tenure.PLEDGED:
						line += " THE PAPER ON IT IS PLEDGED."
		lines.append(line)
	return "\n".join(lines) if not lines.is_empty() else "THE ROLL DOES NOT NAME THIS GROUND."


func petition() -> Dictionary:
	var at := _vacant()
	if at < 0:
		return {"text": "NO CHARGE ON THE ROLL STANDS VACANT.", "ok": false}
	var plot_name := _text(6, at, 1).to_upper()
	var v: PackedInt32Array = sim.call("work_petition", at, trade.coin if trade != null else 0)
	var got := v[0] if v.size() >= 2 else Petition.NO_SUCH
	match got:
		Petition.DONE:
			if trade != null:
				trade.add_coin(-v[1])
			return {"text": "THE FLAME RE-LETS THE CHARGE. YOU ARE DEN DUKE OF %s. FIRST QUARTER PAID: %d." % [plot_name, v[1]],
					"ok": true, "coin": -v[1]}
		Petition.CANNOT_AFFORD:
			var rent := 0
			for p: Dictionary in roll():
				if int(p["index"]) == at:
					rent = int(p["rent"])
			return {"text": "THE FIRST QUARTER'S CHARGE-RENT IS %d. YOU DO NOT CARRY IT." % rent, "ok": false}
		Petition.NOT_VACANT:
			return {"text": "THE CHARGE IS HELD. THERE IS NOTHING TO PETITION FOR.", "ok": false}
		Petition.ALREADY_HELD:
			return {"text": "THE ROLL ALREADY NAMES YOU.", "ok": false}
		Petition.NO_CAUSE:
			return {"text": "CHURCH GROUND. IT IS NEVER LET.", "ok": false}
	return {"text": "THE ROLL DOES NOT NAME THIS GROUND.", "ok": false}


# ---------------------------------------------------------------- on the glass
func _build_glass() -> void:
	_layer = CanvasLayer.new()
	_layer.layer = 6
	add_child(_layer)
	_goal = Plate.new()
	_goal.most = 560.0
	_goal.pin(0.5, 0.0, Vector2(0, 104), Control.GROW_DIRECTION_BOTH, Control.GROW_DIRECTION_END)
	_goal_line = _goal.line(17, TalkPanel.PAPER, true, true)
	_goal.visible = false
	_layer.add_child(_goal)
	_plate = Plate.new()
	_plate.most = 720.0
	_plate.pin(0.5, 0.0, Vector2(0, 150), Control.GROW_DIRECTION_BOTH, Control.GROW_DIRECTION_END)
	_plate_head = _plate.line(22, TalkPanel.AMBER, false, true)
	_plate_body = _plate.line(18, TalkPanel.PAPER, true, true)
	_plate.visible = false
	_layer.add_child(_plate)
	# a page that stops the world stops _process too, and what was on the glass sat there under it,
	# showing through the page's shade. So this is asked every frame, stopped or not
	get_tree().process_frame.connect(_under_a_page)


func _under_a_page() -> void:
	if _layer != null and is_inside_tree():   # a door takes the cell out of the tree a frame before it's gone
		_layer.visible = not get_tree().paused


## Whether nothing's over the world: no page, no talk, no menu.
func _world_free() -> bool:
	if scene == null:
		return true
	var hud: Variant = scene.get("_hud")
	var front: Variant = scene.get("_front")
	if hud is CanvasLayer and not (hud as CanvasLayer).visible:
		return false
	if front != null and bool(front.get("open")):
		return false
	if _panel != null and _panel.open:
		return false
	return not get_tree().paused


func _say(text: String) -> void:
	said = text
	if steel != null:
		steel.say_after(text, 3.0)


func _goal_check() -> void:
	var now := objective()
	if now != _goal_was:
		_goal_was = now
		_goal_t = OBJECTIVE_HOLD if not now.is_empty() else 0.0
		if _goal_line != null:
			_goal_line.text = Front.cased(now) if not now.is_empty() else ""
			_goal.fit()


func _process(delta: float) -> void:
	if not live():
		return
	_sack_was = sim.call("sack")   # what the Watch would find, the moment before they find it
	_legend_t -= delta
	if _legend_t <= 0.0:
		_legend_t = 1.0
		_watch_legend()
		_goal_check()
	var clear := _world_free()
	_goal_t = maxf(0.0, _goal_t - delta) if clear else _goal_t
	if _goal != null:
		_goal.visible = clear and _goal_t > 0.0 and not _goal_was.is_empty()
	if _plate == null:
		return
	if _plate_t > 0.0:
		if not clear:
			_plate_t = 0.0   # a page came up over it: it's been and gone
			_plate.visible = false
		else:
			_plate_t -= delta
			if _plate_t <= 0.0:
				_plate.visible = false
	elif clear and not _plates.is_empty():
		var p: Array = _plates.pop_front()
		_plate_head.text = Front.cased(String(p[0]))
		_plate_body.text = String(p[1])
		_plate.fit()
		_plate.visible = true
		_plate_t = PLATE_HOLD
		Sound.play("LegendRung")


## A rung climbed on a track since the legend was last read: its plate, in the ward's words. The
## first read only notes where things are.
func _watch_legend() -> void:
	var l := legend()
	if l.is_empty():
		return
	var now: Array = []
	for r: Dictionary in l["rows"]:
		now.append(int(r["rung"]))
	if _rungs.size() == now.size():
		for t in now.size():
			if int(now[t]) > int(_rungs[t]):
				plate_for(t, int(now[t]), String(l["rows"][t]["name"]), String(l["rows"][t]["title"]))
	_rungs = now


func plate_for(track: int, rung: int, track_name: String, title: String) -> void:
	var body := bark(["legend.%s.%d" % [TRACKS[track], rung]])
	if rung >= 4:
		var top := bark(["legend.top"])
		if not top.is_empty():
			body = (body + " " + top).strip_edges()
	_plates.append(["%s  --  %s" % [track_name, title], body])


# ---------------------------------------------------------------- the page
func _unhandled_input(event: InputEvent) -> void:
	if _panel == null or _panel.open or not Actions.pressed(event, &"work"):
		return
	if not _world_free() or (steel != null and (steel.down or steel.standing() > 0)):
		return
	open_page()
	get_viewport().set_input_as_handled()


func open_page() -> void:
	if _panel == null:
		return
	refresh()
	var page: Variant = scene.get("_page") if scene != null else null
	if page is CanvasLayer:   # the casebook's corner note comes off the glass
		(page as CanvasLayer).visible = false
	if steel != null:
		steel.hush()
	get_tree().paused = true
	Input.mouse_mode = Input.MOUSE_MODE_VISIBLE
	_panel.begin()


func _on_page_closed() -> void:
	var page: Variant = scene.get("_page") if scene != null else null
	if page is CanvasLayer:
		(page as CanvasLayer).visible = true
	get_tree().paused = false
	Input.mouse_mode = Input.MOUSE_MODE_CAPTURED
