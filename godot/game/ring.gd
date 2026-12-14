class_name Ring
extends RefCounted
## The Ring of Illusion: the faces it has to give, the one that's up, and what the Watch has
## heard about each of them.
##
## Whose name a seen act goes down under, and what breaks a face, is the sim's one rule
## (persona.hpp, judgeAct). It's asked across the bridge (native/godot/gdext_ring.cpp:
## faces_load, put_face, street_act, face_heat), and so are the Watch's numbers for the street:
## how far a watchman sees, how long he gives a raised blade, what ignoring him costs. What a face
## is called and what the ring says are content/raws/persona/guises.json (and guises_extra.json for
## the faces added since). What the street says
## back is content/raws/barks/street_barks.json. Nothing here makes up a line.
##
## What's kept here is what goes with you from cell to cell and into a save: the sim's own image
## of the persona, a byte to a number. What's on the sheet under your own name isn't the ring's:
## it's the sim's crime ledger (game/crimes.gd), and an act that goes down to you goes on it --
## the old build's Tavern::noteCrimeUnderPersona. A save from before the ledger kept that heat
## here by hand; it's put on a clean ledger the first time the ring's bound.
##
## WHO sees you, and when, is game/street.gd's: it has the bodies.

enum Face { OWN, DOCKHAND, WATCHMAN, PRIEST, SHOPKEEPER, SKYRUNNER }                        # persona.hpp's Guise
enum Act { LIFT, BURGLE, SMUGGLE, FENCE, EXTORT, ROOF_RUN, BRAWL, STEEL, KILLING, PICK }    # GuiseAct
enum Posture { NONE, PART, REVERE }                                                         # StreetPosture
enum Seer { STRANGER, PRIEST, WIELDER }
enum Report { NOBODY, FACE, TRUE }                                                          # ActReport
enum Break { NONE, OUT_OF_CHARACTER, PIERCED, BENCH }                                       # GuiseBreak
enum Rule { GRACE, OFFENCE_HEAT, SIGHT_TILES, HEAT_MAX, WARRANT_AT, WARRANT_LAPSES, COOL_SECONDS, CLOSING }   # street_rules()
enum Row { FACE, FITS, FRISKED, WATCH_KIN, POSTURE }                                        # face_row()

const ID := "ring_of_illusion"
const FILE := "persona/guises.json"
const EXTRA := "persona/guises_extra.json"   # faces added since: the Skyrunner's
# street_barks_more.json straight after street_barks.json: a key it has takes the table's place whole
const BARKS := ["barks/street_barks.json", "barks/street_barks_more.json", "barks/watch_voice_barks.json",
		"barks/lift_barks.json"]
const ITEMS := "items/items_artifacts.json"
const DROPPED := "YOU DROP THE FACE. BACK TO YOUR OWN."   # the sim's own line for it (tavern.cpp, setGuise)

var sim: Object
var rule := PackedInt32Array([6, 10, 8, 100, 60, 20, 300, 12])
var faces: Array = []        # the raws' rows, in their order: {face, name, line, fits, frisked, kin, posture}
var says: Dictionary = {}    # the ring's own lines: menuLine, breakLine, pierceLine
var called := "RING OF ILLUSION"   # what the item raws call it
var up := 0                  # the face that's up. 0 is your own
var image: Array = []        # the persona as the sim saves it
var crimes: Crimes          # your own name's ledger; the scene's, or one of the ring's own if it's handed none
var breaks := 0              # how many times a face has come off you in front of somebody
var _was: Dictionary = {}    # an old save's own-name heat, by hand: {own, wanted, cooled}
var _barks: Dictionary = {}  # key -> rows
var _he: RegEx


## Put the faces on this cell's sim and the persona back the way it was. False if the sim isn't
## built or the raws aren't there, and then there's no ring to turn.
func bind(s: Object) -> bool:
	sim = s
	faces.clear()
	if s == null or not s.has_method("faces_load"):
		return false
	var text := FileAccess.get_file_as_string(Talk.raws().path_join(FILE))
	var doc = JSON.parse_string(text)
	var more = JSON.parse_string(FileAccess.get_file_as_string(Talk.raws().path_join(EXTRA)))
	if doc is Dictionary and more is Dictionary:   # one table: the extra faces go on after
		(doc["guises"] as Array).append_array(more.get("guises", []))
		text = JSON.stringify(doc)
	if not (doc is Dictionary) or int(s.call("faces_load", text.to_utf8_buffer())) <= 0:
		return false
	for key: String in ["menuLine", "breakLine", "pierceLine"]:
		says[key] = String(doc.get(key, ""))
	var written: Array = doc.get("guises", [])
	for i in written.size():
		var row: PackedInt32Array = s.call("face_row", i)
		if row.is_empty():
			break
		var w: Dictionary = written[i]
		faces.append({"face": row[Row.FACE], "id": String(w.get("id", "")), "name": String(w.get("name", "")),
				"line": String(w.get("line", "")),
				"fits": row[Row.FITS], "frisked": row[Row.FRISKED] == 1, "kin": row[Row.WATCH_KIN] == 1,
				"posture": row[Row.POSTURE]})
	rule = s.call("street_rules")
	if crimes == null:
		crimes = Crimes.new()
	if crimes.sim != s:
		crimes.bind(s)
	if not _was.is_empty():
		crimes.seed(int(_was.get("own", 0)), bool(_was.get("wanted", false)), int(_was.get("cooled", 0)))
		_was = {}
	if not image.is_empty():
		s.call("faces_take", PackedByteArray(image))
	up = int(s.call("face"))
	breaks = int((s.call("face_heat", 0) as PackedInt32Array)[2])
	var things = JSON.parse_string(FileAccess.get_file_as_string(Talk.raws().path_join(ITEMS)))
	if things is Dictionary:
		for thing: Dictionary in things.get("items", []):
			if String(thing.get("id", "")) == ID:
				called = String(thing.get("name", called))
	if _barks.is_empty():
		for file: String in BARKS:
			var b = JSON.parse_string(FileAccess.get_file_as_string(Talk.raws().path_join(file)))
			if b is Dictionary:
				for t: Dictionary in b.get("tables", []):
					_barks[String(t.get("key", ""))] = t.get("rows", [])
	return not faces.is_empty()


func _note() -> void:
	up = int(sim.call("face"))
	image = Array(sim.call("faces_keep"))
	breaks = int((sim.call("face_heat", 0) as PackedInt32Array)[2])


## Turn the ring to a face, or back to your own (0). Answers with the face that's up after.
func put(face: int) -> int:
	sim.call("put_face", face)
	_note()
	return up


func row_of(face: int) -> Dictionary:
	for f: Dictionary in faces:
		if int(f["face"]) == face:
			return f
	return {}


func name_of(face: int) -> String:
	return String(row_of(face).get("name", ""))


func posture() -> int:
	return int(row_of(up).get("posture", Posture.NONE))


## The Watch's own don't get told to put it away.
func kin() -> bool:
	return bool(row_of(up).get("kin", false))


func fits(face: int, act: int) -> bool:
	return (int(row_of(face).get("fits", 0)) >> act) & 1 == 1


## Something you did, and whether anybody saw. The sim says whose name it goes under: nobody's,
## the face's, or yours -- and if it's yours with a face up, the face is gone when this comes
## back. {report, breaks, face (the one that was up), heat (what that name has on it after)}.
## `crime` is the ledger's act (Crimes.Act) if it's one of those: then it's on the ledger whoever
## it went down to, the tally either way and the heat only if it's yours (noteCrimeUnderPersona).
## Anything else that's yours is just heat on your name (noteStreetAct).
func act(what: int, heat: int, witnessed: bool, seer: int, crime: int = -1) -> Dictionary:
	var v: PackedInt32Array = sim.call("street_act", what, heat, 1 if witnessed else 0, seer)
	if v.is_empty():
		return {"report": Report.NOBODY, "breaks": Break.NONE, "face": up, "heat": 0}
	var out := {"report": v[0], "breaks": v[1], "face": v[2], "heat": v[3]}
	if crime >= 0:
		crimes.note(crime, v[0] == Report.TRUE)
	elif v[0] == Report.TRUE:
		crimes.heat_up(heat)
	if v[0] == Report.TRUE:
		out["heat"] = crimes.heat()
	_note()
	return out


## Heat on your own name that came from before the ward knew you: a past the Watch remembers.
func raise(by: int) -> void:
	if by != 0:
		crimes.heat_up(by)
		_note()


## [heat, paper out] for a face, or for your own name (0).
func heard(face: int) -> Array:
	if face == Face.OWN:
		return [crimes.heat(), crimes.warrant()] if crimes != null else [0, false]
	var h: PackedInt32Array = sim.call("face_heat", face)
	return [h[0], h[1] == 1]


## The ward forgets, a point at a time. `second` is the run's clock.
func cool(second: int) -> void:
	if sim == null:
		return
	sim.call("faces_cool", second)
	if crimes != null:
		crimes.cool(second)
	image = Array(sim.call("faces_keep"))


## What the ring's page has to say about a face: its own line, and what the Watch has on it.
func about(face: int) -> Array:
	var h := heard(face)
	var word := ""
	if h[1]:
		word = "There is paper out on this face." if face != Face.OWN else "There is paper out on you."
	elif int(h[0]) > 0:
		word = "The Watch has heard of this face." if face != Face.OWN else "The Watch has heard of you."
	return [String(row_of(face).get("line", "")), word]


## One of the street's lines for `key`, and always the same one or two out of the same mouth:
## a row belongs to whoever says it. Empty if nobody wrote any. `of_you` is for a line said about
## the one under the face: you can be anybody in this build, so a row that calls you "he" is
## passed over.
func bark(key: String, mouth: String, turn: int = 0, of_you: bool = false) -> String:
	var rows: Array = _barks.get(key, [])
	if of_you:
		if _he == null:
			_he = RegEx.create_from_string("(?i)\\b(he|his|him)\\b")
		rows = rows.filter(func(r: Variant) -> bool: return _he.search(String(r)) == null)
	if rows.is_empty():
		return ""
	var h := absi(hash(mouth + "/" + key))
	var first := h % rows.size()
	var second := (first + 1 + int(h / float(rows.size())) % maxi(rows.size() - 1, 1)) % rows.size()
	return String(rows[first if turn % 2 == 0 else second])


## The persona. Your own name's heat goes in with the ledger, its own part of the save.
func keep() -> Dictionary:
	return {"image": image}


func take(d: Dictionary) -> void:
	image = []
	for b in d.get("image", []):
		image.append(int(b))
	if d.has("own"):   # from before the ledger: seeded onto it at bind, if it's a clean one
		_was = {"own": int(d.get("own", 0)), "wanted": bool(d.get("wanted", false)), "cooled": int(d.get("cooled", 0))}
	if sim != null and sim.has_method("faces_take"):
		sim.call("faces_take", PackedByteArray(image))
		_note()
		if crimes != null and not _was.is_empty():
			crimes.seed(int(_was["own"]), bool(_was["wanted"]), int(_was["cooled"]))
			_was = {}
