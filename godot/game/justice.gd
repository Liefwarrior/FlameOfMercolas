class_name Justice
extends CanvasLayer
## The law. The Watch acting on paper, the search at the door, the walk to the Mission, the bench
## and the plea, the seven answers, the time served and the rope. The old build's taproom did all
## of it (tavern.cpp's tickWatch, arrestPlayer, plead, serveSentence; render/session_court.cpp's
## page); the rules came out of the Tavern into the sim's justice desk (sim/justice_desk.hpp) and
## cross the bridge in native/godot/gdext_justice.cpp. Nothing's weighed or rolled on this side.
##
##   THE WATCH'S GLANCE. Every five seconds the nearest watchman with eyes on you looks you over,
##   indoors and out: whether he finds the load (the dust, the jars, the flower and the pieces in
##   your pack, if the face you're wearing is one that gets frisked) and whether he puts a name to
##   the face (the paper on it, or on you, or the rope passed on you). Either and he says so
##   (watch.demand) and walks over. Get out of his sight for a second, or keep ahead of him twelve,
##   and he gives it up. He reaches you and you're taken.
##
##   A BLOW IN FRONT OF HIM. Hit somebody where a watchman can see it and it's the same walk, with
##   watch.halt for the first word.
##
##   TAKEN. No paper and it's the search at the door: the goods into the impound, the fine out of
##   your purse, and you're put out (on the Tarwalk if you were indoors). Paper and it's the walk to
##   the Mission: his line, the plate, and the bench at the hall, the hearing already open on the
##   ledger before you get there.
##
##   THE BENCH is game/court_panel.gd: the charge read off the ledger in words, the plea, the
##   weighing, the answer, and the row that serves it.
##
##   SERVED. The coin, the clock (the nights, the yard's days), the Mission and the roofs' standing,
##   the body mended if it was days, then the ledger closed -- after the clock, so the heat it leaves
##   isn't cooled away -- and you're turned loose at the Mission's door or on the Tarwalk.
##
##   THE ROPE. The end of the run: the plate (HANGED AT THE SALTGATE POST. / BY THE WARD. FOR ... /
##   THE NTH DAY. HH:MM.) and the rows. A run with a save on it can go back to the last one; the
##   old build had none and said that row goes first the day there was.
##
## The charge's words are an open list (acts): another act on the ledger -- a killing, when there
## is one -- adds its words with add_act(), and the man you put down is `slain`.

enum Rule { LOOK, SIGHT, RECOGNISE, CONDEMNED, CLOSING, HEAT_AFTER, HOLD, SPARED, FINED, HELD, MERCY,
		BOUND, COMMUTED, HOURS_PER_NIGHT, MAIMED_TAKE, GRACE, WARRANT_AT, SHORTFALL_ROYALS, SHORTFALL_DAYS }   # justice_rules()
enum Cause { NONE, WARRANT, CONTRABAND, BOTH, VIOLENCE }                       # watch.hpp's WatchCause
enum Tier { NONE, FINED, HELD, MAIMED, CONDEMNED }                             # watch.hpp's Sentence
enum Plea { NONE, GUILTY, NOT_GUILTY, NO_PLEA }                                # justice.hpp's Plea
enum Judgment { NONE, SPARED, FINED, HELD, BOUND, HAND, COMMUTED, ROPE }       # justice.hpp's Judgment
enum Stage { NONE, ARRAIGNED, JUDGED }                                         # HearingStage
enum Hearing { STAGE, TIER, BLOOD, WORST, HEAT, SEIZED, WITNESSES, PRIORS, SKYRUNNER, SECOND_RUNG,
		CONDEMNED_BEFORE, COMMUTED_BEFORE, STREETWISE, TEMPLE, REPUTATION, PLEA, JUDGMENT, BAND, WEIGHT,
		SCORED, DOUBLED, SINCE }                                                     # hearing(), SINCE is six long
enum Terms { SERVED, JUDGMENT, BAND, DOUBLED, FINE_ASKED, FINE_PAID, SHORTFALL, SHORTFALL_DAYS,
		CELL_HOURS, BOND_DAYS, HOURS, DAYS, HAND, ROPE, RELEASE_HERE, TEMPLE, ROOFS, MENDS }   # sentence_terms()
enum Taken { TIER, OPENED, SEIZED, FINE, HELD_HOURS, PURSE_AFTER, BARK, CARRIED, HEAT, WARRANT }   # watch_arrest()
enum Answer { HEARD, PLEA, WEIGHT, PLEA_TERM, SCORED, BAND, JUDGMENT, DOUBLED, TRAINS, TERMS }     # plead(), weigh()
enum Row { GUILTY, NOT_GUILTY, PAPER, BACK, NO_PLEA, SERVE }

## The priest's terms, by the number the bridge sends (justice.hpp's kTerm*).
const TERM_WORDS := ["THE FLAME", "TONGUE", "THE DOOR", "THE WARD", "TAKEN BEFORE", "HEAT", "BLOOD", "SAW IT",
		"THE ROOFS", "THE SECOND RUNG", "THE ROPE ONCE", "CONFESSED", "THE PRIEST IS A MAN"]
const SAW_IT := 7
const CONFESSED := 11
const PRIEST_IS_A_MAN := 12
const MISSION := "res://licensed/scenes/mission.json"
const BENCH := "mission.hall"        # where the hearing sits you: the hall, at the priest's table
const MISSION_DOOR := "door"         # turned loose at the Mission's door
const TARWALK := "res://licensed/scenes/tarwalk_gull.json"
const TARWALK_AT := "mission.door"   # turned loose on the Tarwalk, at the Mission's steps
const PUT_OUT_AT := "gilded_gull.door"   # put out after a search indoors
const KIT := 25                      # a watchman's kit-keeping: Cull's, the one the old build authored
const STREETWISE := "streetwise"     # the tongue: what the frisk and the bench both read
const TEMPLE := "temple"
const ROOFS := "skyrunners"
const GOODS := ["dust", "moonshine", "flower", "artifact"]   # contraband.hpp's illicit four, the bridge's order
const ROPE_PLACE := "THE SALTGATE POST"
const ROPE_SECOND_RUNG := "THE SECOND RUNG"
const OFFICER_HOLD := 2.5            # kTakenOfficerSteps: his line, his hand on you, the room still there
const PLATE_HOLD := 1.75             # kTakenPlateSteps: the plate before the page
const REACH := 1.4                   # tiles: he's got you
const LOST := 1.0                    # seconds out of his sight and he's lost you
const NUMBERS := ["", "ONE", "TWO", "THREE", "FOUR", "FIVE", "SIX", "SEVEN", "EIGHT", "NINE", "TEN",
		"ELEVEN", "TWELVE"]
const ORDINALS := ["", "FIRST", "SECOND", "THIRD", "FOURTH", "FIFTH", "SIXTH", "SEVENTH", "EIGHTH",
		"NINTH", "TENTH", "ELEVENTH", "TWELFTH", "THIRTEENTH", "FOURTEENTH", "FIFTEENTH", "SIXTEENTH",
		"SEVENTEENTH", "EIGHTEENTH", "NINETEENTH"]
const TENS := ["", "", "TWENTY", "THIRTY", "FORTY", "FIFTY", "SIXTY", "SEVENTY", "EIGHTY", "NINETY"]
const TENTHS := ["", "", "TWENTIETH", "THIRTIETH", "FORTIETH", "FIFTIETH", "SIXTIETH", "SEVENTIETH",
		"EIGHTIETH", "NINETIETH"]
## Read first to last, a key a later file has taking the earlier's rows (contract_barks_short.json's
## rows are the ones the old page said).
const BARKS := ["barks/contract_barks.json", "barks/contract_barks_short.json", "barks/combat_barks.json",
		"barks/watch_voice_barks.json"]

## The charge's words for each act on the ledger, one and many: "A LIFT" / "TWO LIFTS". Open: a
## new act (a killing's own, say) adds its pair with add_act() and the reading picks it up.
static var acts := {
	Crimes.Act.LIFT: ["LIFT", "LIFTS"], Crimes.Act.BURGLE: ["CRACKED BOX", "CRACKED BOXES"],
	Crimes.Act.SMUGGLE: ["RUN", "RUNS"], Crimes.Act.FENCE: ["FENCED LOT", "FENCED LOTS"],
	Crimes.Act.EXTORT: ["LEAN", "LEANS"], Crimes.Act.ROOF_RUN: ["ROOF-RUN", "ROOF-RUNS"],
}
## Who you put down, for the blood's charge and the rope's reason, and whether it was out of doors.
## Whatever does the killing sets these.
static var slain := ""
static var slain_on_street := true
## The goods on you. The ledger's sack (the old build's CrimeLedger stash) is what the Watch frisks
## and the impound empties, and whatever keeps the contraband fills it. If that keeps them somewhere
## of its own instead, it sets `goods` (-> [dust, moonshine, flower, artifact]) and the sack's set
## from it before every look, and `impounded` is told when the Watch takes them. Hooks.on.arrested
## says "seized" too.
static var goods: Callable
static var impounded: Callable

var street: Street
var scene: Node              # the cell: law(), law_skip(), law_move() ... (scenes/synty_scene.gd)
var sim: Object
var crimes: Crimes
var rule := PackedInt32Array([5, 8, 45, 120, 12, 12, 90, 55, 38, 14, 24, 5, 12, 24, 50, 20, 60, 4, 7])
var court: CourtPanel
var now := 0.0
var tell := false
var taken_line := ""         # the last arrest's words, for a check or a drive to read
var plate_text := ""         # what's on the black plate now
var released := ""           # the last "TURNED LOOSE ..." line
var run_end: Dictionary = {} # the rope: {place, reason, day, hour}

var _barks: Dictionary = {}
var _law: Dictionary = {}    # the watchman on you for the law: {i, cause, since, lost, readback}
var _glance_at := 0.0
var _beat := -1.0            # an arrest's beat: seconds left of the officer's line and the plate
var _beat_line := ""
var _picked_up := false
var _shade: ColorRect
var _plate: Label
var _foot: Label
var _rope_rows: Array = []
var _rope_cursor := 0
var _rope_armed := -1
var _seed := 0


## A new act's words for the charge, one and many: add_act(Crimes.Act.SOMETHING, "KILLING", "KILLINGS").
static func add_act(act: int, one: String, many: String) -> void:
	acts[act] = [one, many]


func _ready() -> void:
	layer = 31   # over the cell's own dark (30), which a paused tree never lifts
	process_mode = Node.PROCESS_MODE_ALWAYS
	var serif := TalkPanel.face()
	_shade = ColorRect.new()
	_shade.color = TalkPanel.INK
	_shade.set_anchors_preset(Control.PRESET_FULL_RECT)
	_shade.mouse_filter = Control.MOUSE_FILTER_IGNORE
	_shade.visible = false
	add_child(_shade)
	_plate = Label.new()
	_plate.add_theme_font_override("font", serif)
	_plate.add_theme_font_size_override("font_size", 30)
	_plate.add_theme_color_override("font_color", TalkPanel.PAPER)
	_plate.horizontal_alignment = HORIZONTAL_ALIGNMENT_CENTER
	_plate.vertical_alignment = VERTICAL_ALIGNMENT_CENTER
	_plate.autowrap_mode = TextServer.AUTOWRAP_WORD_SMART
	_plate.set_anchors_preset(Control.PRESET_FULL_RECT)
	_shade.add_child(_plate)
	# his line, over the room with his hand on you: where the street's own lines go
	_foot = Label.new()
	_foot.add_theme_font_override("font", serif)
	_foot.add_theme_font_size_override("font_size", 26)
	_foot.add_theme_color_override("font_color", TalkPanel.PAPER)
	_foot.add_theme_color_override("font_outline_color", TalkPanel.INK)
	_foot.add_theme_constant_override("outline_size", 6)
	_foot.horizontal_alignment = HORIZONTAL_ALIGNMENT_CENTER
	_foot.autowrap_mode = TextServer.AUTOWRAP_WORD_SMART
	_foot.anchor_left = 0.15
	_foot.anchor_right = 0.85
	_foot.anchor_top = 0.78
	_foot.anchor_bottom = 0.9
	_foot.visible = false
	add_child(_foot)
	court = CourtPanel.new()
	court.justice = self
	add_child(court)


## Onto the cell's sim and its ledger. False if there's no sim, and then the law does nothing.
func bind(s: Object, c: Crimes) -> bool:
	sim = s
	crimes = c
	if s == null or not s.has_method("justice_rules") or c == null:
		sim = null
		return false
	rule = s.call("justice_rules")
	_load_barks()
	return true


func live() -> bool:
	return sim != null and crimes != null


# ---------------------------------------------------------------- the words
func _load_barks() -> void:
	if not _barks.is_empty():
		return
	for file: String in BARKS:
		var doc: Variant = JSON.parse_string(FileAccess.get_file_as_string(Talk.raws().path_join(file)))
		if doc is Dictionary:
			for t: Dictionary in doc.get("tables", []):
				var key := String(t.get("key", ""))
				if key.begins_with("watch.") or key.begins_with("court."):
					_barks[key] = t.get("rows", [])


## The row of `key` at `index`, wrapped the old way (BarkTables::line). "" if nobody wrote one.
func line(key: String, index: int) -> String:
	var rows: Array = _barks.get(key, [])
	if rows.is_empty():
		return ""
	return String(rows[((index % rows.size()) + rows.size()) % rows.size()])


## First of the keys that has rows (the old resolve chain).
func line_of(keys: Array, index: int) -> String:
	for k: String in keys:
		if not (_barks.get(k, []) as Array).is_empty():
			return line(k, index)
	return ""


static func count_word(n: int) -> String:
	return NUMBERS[n] if n >= 1 and n <= 12 else str(n)


static func ordinal(day: int) -> String:
	if day >= 1 and day < 20:
		return ORDINALS[day]
	if day >= 20 and day < 100:
		return TENTHS[day / 10] if day % 10 == 0 else "%s-%s" % [TENS[day / 10], ORDINALS[day % 10]]
	return "%dTH" % day


static func clock(hour: float) -> String:
	var h := fposmod(hour, 24.0)
	var m := int(round(h * 60.0)) % (24 * 60)
	return "%02d:%02d" % [m / 60, m % 60]


## "A LIFT", "TWO CRACKED BOXES", in the act's own words.
static func act_phrase(act: int, n: int) -> String:
	var w: Array = acts.get(act, ["OFFENCE", "OFFENCES"])
	return ("A %s" % w[0]) if n == 1 else "%s %s" % [count_word(n), w[1]]


# ---------------------------------------------------------------- the ledger's side
## The hearing on the ledger, by Hearing (empty without a sim).
func hearing() -> PackedInt32Array:
	return sim.call("hearing") if live() else PackedInt32Array()


func pending() -> bool:
	var h := hearing()
	return h.size() > Hearing.STAGE and h[Hearing.STAGE] != Stage.NONE


func executed() -> bool:
	return live() and int(crimes.state()[Crimes.State.EXECUTED]) == 1


func officer() -> String:
	if not live():
		return ""
	var b := PackedByteArray()
	for c: int in sim.call("hearing_officer"):
		b.append(c)
	return b.get_string_from_utf8()


## The weighing as the bench did it, on the plea the hearing took (or `plea`): {terms, weight,
## plea_term, scored, judgment, band, doubled, plea}.
func weighing(plea: int = Plea.NONE) -> Dictionary:
	var h := hearing()
	if plea == Plea.NONE and h.size() > Hearing.PLEA:
		plea = h[Hearing.PLEA]
	var v: PackedInt32Array = sim.call("weigh", plea) if live() else PackedInt32Array()
	return _answer(v)


func _answer(v: PackedInt32Array) -> Dictionary:
	if v.size() < Answer.TERMS:
		return {"heard": false, "terms": []}
	var terms: Array = []
	for k in range(Answer.TERMS, v.size() - 2, 3):
		terms.append({"term": v[k], "value": v[k + 1], "count": v[k + 2]})
	return {"heard": v[Answer.HEARD] == 1, "plea": v[Answer.PLEA], "weight": v[Answer.WEIGHT],
			"plea_term": v[Answer.PLEA_TERM], "scored": v[Answer.SCORED], "band": v[Answer.BAND],
			"judgment": v[Answer.JUDGMENT], "doubled": v[Answer.DOUBLED] == 1, "trains": v[Answer.TRAINS] == 1,
			"terms": terms}


## What serving it costs out of `purse`, by Terms.
func terms(purse: int) -> PackedInt32Array:
	return sim.call("sentence_terms", maxi(0, purse)) if live() else PackedInt32Array()


# ---------------------------------------------------------------- what the cell has
func _cell() -> Dictionary:
	return scene.call("law") if scene != null and scene.has_method("law") else {}


func _purse() -> int:
	var t: Trade = _cell().get("trade")
	return t.coin if t != null else 0


func _hour() -> float:
	return float(_cell().get("hour", 0.0))


func _day() -> int:
	return int(_cell().get("day", 0))


func _streetwise() -> int:
	var s: Sheet = _cell().get("sheet")
	return s.level(STREETWISE) if s != null else 0


## Who's got eyes on you of the Watch, nearest first (the street's look).
func _watchmen() -> Array:
	if street == null:
		return []
	return street.law_eyes()


# ---------------------------------------------------------------- one step, the street's
## Called by the street every physics frame it steps. A hearing that's open with no bench under
## it puts you at the bench; a watchman on you walks.
func step(delta: float) -> void:
	now += delta
	if not live() or street == null or _beat >= 0.0 or court.open or _shade.visible:
		return
	if not Hooks.on.struck.is_connected(struck):
		Hooks.on.struck.connect(struck)
	if not _picked_up:
		_picked_up = true
		if _pick_up():
			return
	if executed():
		return
	if not _law.is_empty():
		_close(delta)
		return
	if now < _glance_at or street.busy():
		return
	_glance_at = now + rule[Rule.LOOK]
	_glance()


## The run came back between the arrest and the bench, or the rope: where it left off.
func _pick_up() -> bool:
	if executed():
		_rope(true)
		return true
	if not pending():
		return false
	if String(_cell().get("cell", "")) == "mission":
		open_bench()
	else:
		_to_the_bench()
	return true


## The glance. Your sack set to what's in your pack, then the sim's look.
func _glance() -> void:
	var eyes := _watchmen()
	if eyes.is_empty():
		return
	var i: int = eyes[0]
	_sack()
	var face := street.ring.up if street.ring != null else 0
	var row: Dictionary = street.ring.row_of(face) if street.ring != null else {}
	var frisked := face == 0 or bool(row.get("frisked", true))
	var wanted := face != 0 and bool(street.ring.heard(face)[1])
	var v: PackedInt32Array = sim.call("watch_glance", _seed_of(), int(now * 60.0), _key(i), _streetwise(), KIT,
			1 if frisked else 0, 1 if face != 0 else 0, 1 if wanted else 0)
	if v.size() < 5 or v[0] == Cause.NONE:
		return
	_start(i, v[0], "watch.demand")


## A blow you landed where the Watch could see it: the halt, and the same walk.
func struck(target: Dictionary, _damage: int, _downed: bool) -> void:
	if not live() or not _law.is_empty() or _beat >= 0.0 or court.open or executed() or pending():
		return
	if street == null or (street.ring != null and street.ring.kin()):
		return   # the Watch's own coat isn't taken for it
	var i := int(target.get("i", -1))
	if i < 0 or (street.steel != null and not street.steel.foe_of(i).is_empty()):
		return   # a fight that came at you isn't a blow in the street: only one of its common sort is
	var eyes := _watchmen()
	if eyes.is_empty():
		return
	_start(eyes[0], Cause.VIOLENCE, "watch.halt")


func _start(i: int, cause: int, first: String) -> void:
	_law = {"i": i, "cause": cause, "since": now, "lost": 0.0, "readback": false}
	var said := line_of([first, "watch.demand"], int(now / rule[Rule.LOOK]))
	street.law_say(i, said)
	_tell("%s has you (%s): %s" % [street.law_name(i), Cause.keys()[cause], said])


## He walks at you. Out of his sight a second, or twelve seconds of it, and he's given it up.
func _close(delta: float) -> void:
	var i: int = _law["i"]
	if not street.law_eyes().has(i):
		_law["lost"] = float(_law["lost"]) + delta
	else:
		_law["lost"] = 0.0
	if float(_law["lost"]) > LOST or now - float(_law["since"]) > rule[Rule.CLOSING]:
		_tell("%s gives it up" % street.law_name(i))
		street.law_let_go(i)
		_law = {}
		return
	if not _law["readback"] and now - float(_law["since"]) > 2.5:
		_law["readback"] = true
		var c := int(_law["cause"])
		var key := "watch.approach.goods" if c == Cause.CONTRABAND else \
				("watch.approach.violence" if c == Cause.VIOLENCE else "watch.approach.paper")
		var said := line_of([key, "watch.approach"], int(now))
		if not said.is_empty():
			street.law_say(i, said)
	if street.law_walk(i, delta, REACH):
		var who := street.law_name(i)
		_law = {}
		arrest(who, i)
		street.law_let_go(i)


func _seed_of() -> int:
	if _seed == 0:
		_seed = absi(hash(JSON.stringify(_cell().get("who", {})))) + 1
	return _seed


func _key(i: int) -> int:
	return absi(hash(street.law_id(i))) if street != null else i


## What's in the ledger's sack, for the frisk and the impound: [units, drams, dust, moonshine,
## flower, artifact]. Set from `goods` first if something keeps them elsewhere.
func _sack() -> PackedInt32Array:
	if goods.is_valid():
		var n: Array = goods.call()
		if n.size() >= 4:
			return sim.call("justice_sack", int(n[0]), int(n[1]), int(n[2]), int(n[3]))
	return sim.call("justice_stash")


# ---------------------------------------------------------------- taken
## The Watch has you, `by` him. The search at the door or the walk to the bench: the sim's
## takeIntoCustody, with what the cell has. {} if there's nobody to take.
func arrest(by: String, i: int = -1) -> Dictionary:
	if not live() or executed() or pending():
		return {}
	var c := _cell()
	var standing: Standing = c.get("standing")
	var t: Trade = c.get("trade")
	_sack()
	var purse := t.coin if t != null else 0
	# what the ward's heard of you (the old Tavern's social ledger, game/social.gd) goes to the bench
	var v: PackedInt32Array = sim.call("watch_arrest", _seed_of(), int(_day() * 86400 + _hour() * 3600.0),
			1 if standing != null and standing.member(ROOFS) else 0, _streetwise(),
			standing.standing(TEMPLE) if standing != null else 0, Social.reputation(), purse, by.to_utf8_buffer())
	if v.size() < Taken.size():
		return {}
	crimes.keep()
	if street != null and street.ring != null and int(v[Taken.CARRIED]) >= 0:
		street.ring.put(0)   # the bench pierces any face: whatever the Watch had on it is yours now
	# what was found is in the impound now (the sim emptied the sack); a keeper of its own hears it
	if v[Taken.SEIZED] > 0 and impounded.is_valid():
		impounded.call(int(v[Taken.SEIZED]))
	var h := hearing()
	var out := {"tier": v[Taken.TIER], "opened": v[Taken.OPENED] == 1, "seized": v[Taken.SEIZED],
			"fine": v[Taken.FINE], "purse": v[Taken.PURSE_AFTER], "heat": v[Taken.HEAT], "by": by}
	var table: String = ["", "watch.fined", "watch.held", "watch.maimed", "watch.condemned"][clampi(v[Taken.TIER], 0, 4)]
	var said := line(table, v[Taken.BARK])
	taken_line = "%s: %s" % [by, said]
	Hooks.on.arrested.emit({"act": h[Hearing.WORST] if out["opened"] and h.size() > Hearing.WORST else _worst_on_record(),
			"heat": v[Taken.HEAT], "by": by, "tier": v[Taken.TIER], "seized": v[Taken.SEIZED], "fine": v[Taken.FINE],
			"blood": out["opened"] and h.size() > Hearing.BLOOD and h[Hearing.BLOOD] == 1})
	_tell("taken by %s: %s" % [by, taken_line])
	if not out["opened"]:
		if t != null:
			t.add_coin(int(v[Taken.PURSE_AFTER]) - purse)
		if v[Taken.HELD_HOURS] > 0:
			_skip(int(v[Taken.HELD_HOURS]) * 3600)
		_searched(i, said)
		return out
	_beat = OFFICER_HOLD + PLATE_HOLD
	_beat_line = taken_line
	_foot.text = taken_line
	_foot.visible = true
	get_tree().paused = true
	return out


func _worst_on_record() -> int:
	var t := crimes.tallies()
	var worst := -1
	for a in t.size():
		if t[a] > 0 and (worst < 0 or crimes.heat_of(a) >= crimes.heat_of(worst)):
			worst = a
	return worst


## The search at the door: his line, and out. Indoors, out onto the Tarwalk.
func _searched(i: int, said: String) -> void:
	if street != null:
		street.law_say(i, said if i >= 0 else taken_line)
	if not bool(_cell().get("open_sky", true)) and scene != null and scene.has_method("law_move"):
		released = taken_line
		_shade_in()
		scene.call("law_move", TARWALK, PUT_OUT_AT, taken_line)


func _process(delta: float) -> void:
	if _beat >= 0.0:
		_beat -= delta
		if _beat <= PLATE_HOLD and _foot.visible:
			_foot.visible = false
			_show_plate("TAKEN TO THE MISSION. %s." % clock(_hour()))
		if _beat < 0.0:
			_to_the_bench()


func _to_the_bench() -> void:
	_beat = -1.0
	if String(_cell().get("cell", "")) == "mission":
		open_bench()
		return
	_show_plate("TAKEN TO THE MISSION. %s." % clock(_hour()))
	if scene != null and scene.has_method("law_move"):
		scene.call("law_move", MISSION, BENCH, "")


func _show_plate(text: String) -> void:
	plate_text = text
	_plate.text = text
	_shade.visible = true
	_shade.color.a = 1.0


func _shade_in() -> void:
	_shade.visible = true
	_plate.text = ""


# ---------------------------------------------------------------- the bench
func open_bench() -> void:
	if not pending():
		return
	_shade.visible = false
	_foot.visible = false
	get_tree().paused = true
	court.begin()
	_tell("at the bench: %s" % "  /  ".join(page(0, -1, false).get("rows", []).map(func(r: Dictionary) -> String: return r["label"])))


## The rows the bench offers now, by Row.
func rows(paper_open: bool, offered: bool) -> Array:
	var h := hearing()
	if h.size() <= Hearing.STAGE:
		return []
	if h[Hearing.STAGE] == Stage.ARRAIGNED:
		if h[Hearing.TIER] == Tier.CONDEMNED and h[Hearing.COMMUTED_BEFORE] == 1:
			return [Row.NO_PLEA]
		var out := [Row.GUILTY, Row.NOT_GUILTY, Row.PAPER]
		if paper_open:
			out.append(Row.BACK)
		return out
	if h[Hearing.STAGE] == Stage.JUDGED and offered:
		return [Row.SERVE]
	return []


## The plea. {heard, judgment, ...} as the sim weighed it; the tongue's trained for it either way.
func plead(plea: int) -> Dictionary:
	if not live():
		return {}
	var a := _answer(sim.call("plead", plea))
	if not a["heard"]:
		return a
	if a["trains"]:
		var s: Sheet = _cell().get("sheet")
		if s != null:
			var rose := s.use(STREETWISE)
			if not rose.is_empty():
				a["rose"] = rose
	crimes.keep()
	_tell("pleaded %s: %s (%d)" % [Plea.keys()[plea], Judgment.keys()[int(a["judgment"])], int(a["scored"])])
	return a


## The page, as words: everything game/court_panel.gd draws, off the ledger. `cursor` and `armed`
## are the panel's; `paper_open` whether HEAR THE PAPER is up; `offered` whether the hold's run.
func page(cursor: int, armed: int, paper_open: bool, offered: bool = false) -> Dictionary:
	var h := hearing()
	var out := {"readout": "DAY %d  %s" % [_day() + 1, clock(_hour())], "rows": [], "paper": [],
			"view": "none"}
	if h.size() <= Hearing.SINCE:
		return out
	var by := officer()
	out["laid"] = "%s LAYS THE PAPER ON THE TABLE." % (by.to_upper() if not by.is_empty() else "THE WATCH")
	out["charge"] = _charge(h)
	out["asks"] = {Tier.MAIMED: "THE PAPER ASKS FOR THE HAND.", Tier.CONDEMNED: "THE PAPER ASKS FOR THE ROPE."} \
			.get(h[Hearing.TIER], "THE PAPER ASKS FOR A CELL.")
	var hearings := int(crimes.state()[Crimes.State.HEARINGS])
	var kinds := rows(paper_open, offered)
	cursor = clampi(cursor, 0, maxi(0, kinds.size() - 1))
	out["cursor"] = cursor
	out["armed"] = armed
	var printed := 0
	for k in kinds.size():
		var kind: int = kinds[k]
		var r := {"kind": kind, "key": "", "label": ""}
		match kind:
			Row.GUILTY:
				r["label"] = "I DID IT."
			Row.NOT_GUILTY:
				r["label"] = "I DID NOT."
			Row.PAPER:
				r["label"] = "HEAR THE PAPER"
			Row.BACK:
				r["label"] = "BACK"
				r["key"] = "0"
			Row.NO_PLEA:
				r["label"] = "I HAVE NOTHING TO SAY."
			Row.SERVE:
				r["label"] = {Judgment.SPARED: "WALK OUT.", Judgment.FINED: "PAY IT.", Judgment.ROPE: "THE DROP."} \
						.get(h[Hearing.JUDGMENT], "SERVE IT.")
		if kind != Row.BACK:
			printed += 1
			r["key"] = str(printed)
		if k == armed:
			r["label"] += " -- SURE?"
		(out["rows"] as Array).append(r)
	if h[Hearing.STAGE] == Stage.ARRAIGNED:
		out["view"] = "paper" if paper_open else "plea"
		if not by.is_empty():
			out["officer"] = by.to_upper()
			out["officer_says"] = line("court.taken", hearings)
		var opening := "court.paper.door" if h[Hearing.TEMPLE] > 0 else "court.paper"
		if h[Hearing.TIER] == Tier.CONDEMNED and h[Hearing.COMMUTED_BEFORE] == 1:
			opening = "court.nothing"
		elif h[Hearing.BLOOD] == 1:
			opening = "court.blood"
		elif h[Hearing.SKYRUNNER] == 1 and h[Hearing.SECOND_RUNG] == 1:
			opening = "court.roofs.rope"
		elif h[Hearing.SKYRUNNER] == 1 and h[Hearing.TIER] == Tier.MAIMED:
			opening = "court.roofs.hand"
		out["priest"] = line(opening, hearings)
		if armed >= 0 and armed < kinds.size() and (kinds[armed] == Row.GUILTY or kinds[armed] == Row.NOT_GUILTY):
			out["priest"] = line("court.plead", hearings)
		if not kinds.is_empty():
			out["consequence"] = consequence(kinds[cursor], h[Hearing.TIER])
		out["paper"] = paper_phrases(h)
		return out
	# judged: the weighing again, the answer, what it costs
	out["view"] = "judged"
	var a := weighing()
	var line_terms: Array = []
	for t: Dictionary in a["terms"]:
		var term: int = t["term"]
		if term == CONFESSED or term == PRIEST_IS_A_MAN or term < 0:
			continue
		var name: String = TERM_WORDS[term]
		if term == SAW_IT:
			name = "%s %s" % [count_word(int(t["count"])), name]
		if line_terms.is_empty():
			line_terms.append("%d %s" % [int(t["value"]), name])
		else:
			line_terms.append("%s %d %s" % ["+" if int(t["value"]) >= 0 else "-", absi(int(t["value"])), name])
	if not line_terms.is_empty():
		line_terms.append("MAKES %d" % int(a["weight"]))
	out["arithmetic"] = " ".join(line_terms)
	var plea_line := ""
	if int(a.get("plea", 0)) == Plea.GUILTY:
		plea_line = "+ %d %s MAKES %d" % [int(a["plea_term"]), TERM_WORDS[CONFESSED], int(a["scored"])]
	elif int(a.get("plea", 0)) == Plea.NOT_GUILTY:
		plea_line = "%s %d %s MAKES %d" % ["+" if int(a["plea_term"]) >= 0 else "-", absi(int(a["plea_term"])),
				TERM_WORDS[PRIEST_IS_A_MAN], int(a["scored"])]
	out["plea_term"] = plea_line
	if int(a.get("plea", 0)) == Plea.GUILTY or int(a.get("plea", 0)) == Plea.NOT_GUILTY:
		if h[Hearing.TIER] == Tier.CONDEMNED:
			out["lines"] = "THE LINE: %d MERCY" % rule[Rule.MERCY]
		else:
			var hand := h[Hearing.TIER] == Tier.MAIMED
			var l := "THE LINES: "
			if int(a["plea"]) == Plea.NOT_GUILTY:
				l += "%d SPARED  " % rule[Rule.SPARED]
			l += "%d %s  %d %s" % [rule[Rule.FINED], "HELD" if hand else "FINED", rule[Rule.HELD], "THE HAND" if hand else "HELD"]
			out["lines"] = l
	var j: int = h[Hearing.JUDGMENT]
	out["verdict"] = verdict_word(j)
	out["judgment"] = j
	out["sentence"] = sentence_line(terms(_purse()))
	if j == Judgment.ROPE:
		out["sentence"] = "%s. %s." % [ROPE_PLACE, clock(_hour())]
	var rotation := maxi(0, hearings - 1)
	out["priest"] = line("court.lie", rotation) if h[Hearing.DOUBLED] == 1 else \
			line(["", "court.spared", "court.fined", "court.held", "court.bound", "court.hand", "court.commuted",
					"court.rope"][clampi(j, 0, 7)], rotation)
	return out


## THE WARD HAS YOU FOR TWO LIFTS AND A CRACKED BOX.
func _charge(h: PackedInt32Array) -> String:
	if h[Hearing.BLOOD] == 1:
		var said := "THE WARD SAYS YOU PUT %s DOWN IN %s." % [slain.to_upper() if not slain.is_empty() else "A MAN",
				"THE STREET" if slain_on_street else "THE GILDED GULL"]
		if h[Hearing.WITNESSES] > 0:
			said += " %s SAW IT." % count_word(h[Hearing.WITNESSES])
		return said
	var parts: Array = []
	for a in 6:
		if h[Hearing.SINCE + a] > 0:
			parts.append(act_phrase(a, h[Hearing.SINCE + a]))
	if parts.is_empty():
		return "THE WARD HAS YOU FOR THE ROOFS, A SECOND TIME." if h[Hearing.SECOND_RUNG] == 1 else "THE WARD HAS PAPER ON YOU."
	var list := ""
	for k in parts.size():
		if k > 0:
			list += " AND " if k + 1 == parts.size() else ", "
		list += parts[k]
	return "THE WARD HAS YOU FOR %s." % list


## The sheet as phrases, never numbers: what the priest will weigh, before you speak.
func paper_phrases(h: PackedInt32Array) -> Array:
	var out: Array = []
	if h[Hearing.BLOOD] == 1:
		out.append("BLOOD ON THE PAPER.")
		if h[Hearing.WITNESSES] > 0:
			out.append("%s SAW IT." % count_word(h[Hearing.WITNESSES]))
	if h[Hearing.SECOND_RUNG] == 1:
		out.append("THE ROOFS, A SECOND TIME.")
	elif h[Hearing.SKYRUNNER] == 1 and h[Hearing.TIER] == Tier.MAIMED:
		out.append("A SKYRUNNER'S FIRST.")
	var p := h[Hearing.PRIORS]
	out.append("NEVER TAKEN BEFORE." if p <= 0 else ("TAKEN ONCE BEFORE." if p == 1 else
			("TAKEN TWICE BEFORE." if p == 2 else "TAKEN %s TIMES BEFORE." % count_word(p))))
	if h[Hearing.HEAT] - rule[Rule.WARRANT_AT] >= 16:
		out.append("THE PAPER IS HOT.")
	var temple := h[Hearing.TEMPLE]
	out.append("THE MISSION KNOWS YOU WELL." if temple >= 52 else
			("THE MISSION KNOWS YOUR NAME." if temple > 0 else "THE MISSION DOES NOT KNOW YOU."))
	if h[Hearing.REPUTATION] >= 10:
		out.append("THE WARD THINKS WELL OF YOU.")
	elif h[Hearing.REPUTATION] <= -10:
		out.append("THE WARD THINKS ILL OF YOU.")
	if h[Hearing.STREETWISE] >= 20:
		out.append("A QUICK TONGUE.")
	elif h[Hearing.STREETWISE] <= 0:
		out.append("NO TONGUE TO SPEAK OF.")
	if h[Hearing.CONDEMNED_BEFORE] == 1:
		out.append("THE ROPE PASSED YOU ONCE.")
	if h[Hearing.COMMUTED_BEFORE] == 1:
		out.append("MERCY WAS GIVEN ONCE.")
	return out


## What the row you're on does, beside it: the old page's own words.
static func consequence(kind: int, tier: int) -> String:
	var rope := tier == Tier.CONDEMNED
	match kind:
		Row.GUILTY:
			return "A CONFESSION IS WEIGHED AS IT IS GIVEN. THE FLAME'S ANSWER IS FIXED BEFORE YOU SPEAK IT. " + \
					("MERCY OR THE ROPE, AND NOTHING ELSE." if rope else "NEVER DOUBLED, AND NEVER SPARED.")
		Row.NOT_GUILTY:
			return "A DENIAL IS WEIGHED WITH THE PRIEST'S OWN DOUBT IN IT. TEN POINTS EITHER WAY. " + \
					("MERCY OR THE ROPE, AND NEVER SPARED." if rope else
					"DENIED AND DISBELIEVED, THE SENTENCE DOUBLES AND THE MISSION REMEMBERS THE LIE.")
		Row.PAPER:
			return "THE CHARGE, WHAT THE PAPER ASKS, AND WHAT THE PRIEST WILL WEIGH -- IN WORDS, BEFORE YOU SPEAK."
		Row.BACK:
			return "BACK TO THE ROWS."
		Row.NO_PLEA:
			return "MERCY WAS GIVEN ONCE. NOTHING IS WEIGHED: THE PRIEST SPEAKS, AND THE WARD HAS YOU."
	return ""


static func verdict_word(j: int) -> String:
	return ["", "SPARED", "FINED", "HELD", "BOUND", "THE HAND", "COMMUTED", "THE ROPE"][clampi(j, 0, 7)]


static func _nights(cell_hours: int) -> String:
	var n := maxi(1, cell_hours / 24)
	return "%s %s" % [count_word(n), "NIGHT." if n == 1 else "NIGHTS."]


static func _days(days: int) -> String:
	return "BONDSWORN %d %s" % [days, "DAY." if days == 1 else "DAYS."]


## The sentence in numbers: "TWO NIGHTS. 17 ROYALS." / "BONDSWORN 5 DAYS." / "THE HAND. ..."
static func sentence_line(t: PackedInt32Array) -> String:
	if t.size() < Terms.size() or t[Terms.SERVED] == 0:
		return ""
	var coin := "%d ROYALS." % t[Terms.FINE_PAID]
	var out := ""
	match t[Terms.JUDGMENT]:
		Judgment.SPARED:
			return "NOTHING OWED."
		Judgment.FINED:
			out = coin
		Judgment.HELD:
			out = "%s %s" % [_nights(t[Terms.CELL_HOURS]), coin]
		Judgment.BOUND:
			return _days(t[Terms.BOND_DAYS])
		Judgment.HAND:
			if t[Terms.BAND] == Judgment.BOUND:
				return "THE HAND. " + _days(t[Terms.BOND_DAYS])
			out = "THE HAND. %s %s" % [_nights(t[Terms.CELL_HOURS]), coin]
		Judgment.COMMUTED:
			return "THE HAND. " + _days(t[Terms.BOND_DAYS])
		_:
			return ""
	if t[Terms.SHORTFALL_DAYS] > 0:
		out += " " + _days(t[Terms.SHORTFALL_DAYS])
	return out


# ---------------------------------------------------------------- served
## The answer, served: the coin, the clock, the guilds, the body, then the ledger. The rope's the
## end of the run. Back is the terms that were served (by Terms).
func serve() -> PackedInt32Array:
	if not live():
		return PackedInt32Array()
	var c := _cell()
	var t: Trade = c.get("trade")
	var purse := t.coin if t != null else 0
	var v := terms(purse)
	if v.size() < Terms.size() or v[Terms.SERVED] == 0:
		return PackedInt32Array()
	if v[Terms.ROPE] == 1:
		run_end = {"place": ROPE_PLACE, "reason": slain.to_upper() if hearing()[Hearing.BLOOD] == 1 and not slain.is_empty()
				else ("A MAN" if hearing()[Hearing.BLOOD] == 1 else ROPE_SECOND_RUNG),
				"day": _day(), "hour": _hour()}
		var closed: PackedInt32Array = sim.call("sentence_close", purse)
		crimes.keep()
		_tell("the drop at %s" % clock(_hour()))
		_rope(false)
		return closed
	if t != null and v[Terms.FINE_PAID] > 0:
		t.add_coin(-v[Terms.FINE_PAID])
	if v[Terms.HOURS] > 0:
		_skip(v[Terms.HOURS] * 3600)
	var standing: Standing = c.get("standing")
	if standing != null:
		if v[Terms.TEMPLE] != 0:
			standing.add(TEMPLE, v[Terms.TEMPLE])
		if v[Terms.ROOFS] != 0:
			standing.add(ROOFS, v[Terms.ROOFS])
	var steel: Steel = c.get("steel")
	if steel != null and v[Terms.MENDS] == 1:
		steel.hp = steel.hp_max
	var done: PackedInt32Array = sim.call("sentence_close", purse)
	crimes.keep()
	var when := "DAY %d. %s." % [_day() + 1, clock(_hour())]
	var here := v[Terms.RELEASE_HERE] == 1
	released = ("TURNED LOOSE AT THE MISSION'S DOOR. " if here else "TURNED LOOSE ON THE TARWALK. ") + when
	_tell("served %s: %s" % [verdict_word(v[Terms.JUDGMENT]), released])
	court.end()
	_show_plate(released)
	if scene != null and scene.has_method("law_move"):
		scene.call("law_move", MISSION if here else TARWALK, MISSION_DOOR if here else TARWALK_AT, released)
	else:
		get_tree().paused = false
	return done


func _skip(seconds: int) -> void:
	if scene != null and scene.has_method("law_skip"):
		scene.call("law_skip", seconds)


# ---------------------------------------------------------------- the rope
func _rope(again: bool) -> void:
	court.end()
	get_tree().paused = true
	if again and run_end.is_empty():
		run_end = {"place": ROPE_PLACE, "reason": ROPE_SECOND_RUNG, "day": _day(), "hour": _hour()}
	var reason := String(run_end.get("reason", ROPE_SECOND_RUNG))
	_rope_rows = []
	var saves := Saves.all()
	if not saves.is_empty():
		_rope_rows.append(["THE LAST SAVE", String(saves[0]["slot"])])
	_rope_rows.append(["A NEW MAN", "new"])
	_rope_rows.append(["LEAVE", "leave"])
	_rope_cursor = 0
	_rope_armed = -1
	_show_plate(_rope_text())
	plate_text = "HANGED AT %s.\nBY THE WARD. FOR %s.\nTHE %s DAY. %s." % [run_end["place"], reason,
			ordinal(int(run_end["day"]) + 1), clock(float(run_end["hour"]))]


func _rope_text() -> String:
	var t := "HANGED AT %s.\nBY THE WARD. FOR %s.\nTHE %s DAY. %s.\n\n" % [run_end.get("place", ROPE_PLACE),
			run_end.get("reason", ROPE_SECOND_RUNG), ordinal(int(run_end.get("day", 0)) + 1),
			clock(float(run_end.get("hour", 0.0)))]
	for k in _rope_rows.size():
		t += "\n%s%d - %s%s" % ["> " if k == _rope_cursor else "  ", k + 1, _rope_rows[k][0],
				" -- SURE?" if k == _rope_armed else ""]
	return t


## The rope's rows: true if `k` was the second press and it's done.
func rope_choose(k: int) -> bool:
	if _rope_rows.is_empty() or k < 0 or k >= _rope_rows.size():
		return false
	if _rope_armed != k:
		_rope_armed = k
		_rope_cursor = k
		_plate.text = _rope_text()
		Sound.play("UiTick")
		return false
	var what := String(_rope_rows[k][1])
	_tell("after the rope: %s" % what)
	if scene == null:
		return true
	if what == "leave":
		get_tree().quit()
	elif what == "new":
		scene.call("law_new")
	else:
		scene.call("law_load", what)
	return true


func rope_up() -> bool:
	return not _rope_rows.is_empty() and _shade.visible


func _unhandled_input(event: InputEvent) -> void:
	if not rope_up() or not (event is InputEventKey and event.pressed):
		return
	var slot := Actions.slot(event)
	if slot >= 0:
		rope_choose(slot)
	elif Actions.pressed(event, &"page_up", true) or Actions.pressed(event, &"page_down", true):
		_rope_cursor = posmod(_rope_cursor + (-1 if Actions.pressed(event, &"page_up", true) else 1), _rope_rows.size())
		_rope_armed = -1
		_plate.text = _rope_text()
		Sound.play("UiTick")
	elif Actions.pressed(event, &"page_take"):
		rope_choose(_rope_cursor)
	elif Actions.pressed(event, &"page_back"):
		_rope_armed = -1
		_plate.text = _rope_text()
	if is_inside_tree():   # a row that moved you on has the cell gone already
		get_viewport().set_input_as_handled()


func _tell(text: String) -> void:
	if tell:
		print("justice: %s" % text)
