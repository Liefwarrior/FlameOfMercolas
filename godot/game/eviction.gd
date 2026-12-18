class_name Eviction
extends Node
## EVICTION, the third case (content/raws/quests/eviction.json): the Mission hires a good pair of
## hands to serve a writ on a house in the Netters', and you serve it or you carry it back.
##
## The old build ran it in session_cases.cpp and dialogue.cpp. Same rules here:
##   - the hire is Father Maell's and nobody else's, and it's the one skill check that's said out
##     loud: open hand at 15 of the hundred, his number and yours both in the refusal;
##   - taking it puts the writ's lead in the book already read (it was said to your face), which
##     opens the gate, which opens the door, which opens the roof, which opens nothing;
##   - the Marrow door answers a knock from six in the evening to midnight. Knock, then serve: two
##     presses, and the second's never forced;
##   - served, you carry it back, and it's done the moment you're through the Mission's door:
##     the shelf pays in oak (the_evictor, into the pack) and nobody has to be asked;
##   - or you give it back unserved: he pays nothing and it's a deal walked out on, in his ledger.
##
## The book is the scene's one casebook: the case sits on its shelf (Casebook.SHELF). The words are
## barks/eviction_barks.json. Still not here, as in the old build: nobody stands in the doorway.

const CASE := "eviction"
const PRIEST := "maell"
const SKILL := "open_hand"
const BAR := 15                  # dialogue.hpp, kEvictionOpenHandBar
const HOME_FROM := 18.0          # session_cases.cpp: on the quay to six, abed by midnight
const HOME_UNTIL := 24.0
const DOOR := "marrow"           # the `act` a cell's clue carries to be this door
const REWARD := "the_evictor"
const HALL := "mission"          # the cell you carry it home to
const PART := "eviction"

const TAKE := "eviction.take"
const YIELD := "eviction.yield"
const TITLES := {TAKE: "The Mission's writ", YIELD: "Give the writ back"}

static var here: Eviction

var scene: Node
var book: Casebook
var knocked := false             # tonight, at this standing at the door
var ever_knocked := false
var served := false
var said := ""                   # the last line, for a check
var _lines: Dictionary = {}


## Onto a cell, once its book and its talk are there (scenes/synty_scene.gd). Null if these raws
## haven't the case.
static func attach(cell_scene: Node) -> Eviction:
	here = null
	var b: Casebook = cell_scene.get("_book")
	if b == null or not b.shelf.has(CASE):
		return null
	var e := Eviction.new()
	e.name = "Eviction"
	e.scene = cell_scene
	e.book = b
	e._read()
	cell_scene.add_child(e)
	here = e
	Saves.part(PART, e.keep, e.take)
	Talk.provide(e)
	e._arrive.call_deferred()
	return e


func _exit_tree() -> void:
	Talk.unprovide(self)
	if here == self:
		here = null


func _read() -> void:
	var doc: Variant = JSON.parse_string(FileAccess.get_file_as_string(Talk.raws().path_join("barks/eviction_barks.json")))
	if doc is Dictionary:
		for t: Variant in (doc as Dictionary).get("tables", []):
			if t is Dictionary and not ((t as Dictionary).get("rows", []) as Array).is_empty():
				_lines[String(t["key"])] = String(t["rows"][0])


func line(key: String) -> String:
	return String(_lines.get(key, ""))


# ---------------------------------------------------------------- where it stands
## Hired, and the book not shut on it.
func live() -> bool:
	return book.live(CASE)


func over() -> bool:
	return book.shut.has(CASE)


func at_home(hour: float) -> bool:
	return hour >= HOME_FROM and hour < HOME_UNTIL


func _hour() -> float:
	var h: Variant = scene.get("_hour") if scene != null else null
	return fposmod(float(h), 24.0) if (h is float or h is int) and float(h) >= 0.0 else 12.0


func hand() -> int:
	var sheet: Variant = scene.get("_sheet") if scene != null else null
	return (sheet as Sheet).level(SKILL) if sheet is Sheet else 0


# ---------------------------------------------------------------- talk (Talk.provide)
func topics_for(tags: Dictionary) -> Array:
	if String(tags.get("who", "")) != PRIEST or over():
		return []
	if not live():
		return [TAKE]
	return [] if served else [YIELD]   # served, there's nothing left to ask him for: it's paid at the door


func title_of(topic: String, _tags: Dictionary) -> String:
	return String(TITLES.get(topic, topic))


func is_new(topic: String, _tags: Dictionary) -> bool:
	return topic == TAKE and hand() >= BAR


func answer(topic: String, tags: Dictionary) -> Variant:
	match topic:
		TAKE:
			return {"text": take_writ()}
		YIELD:
			return {"text": yield_writ(tags)}
	return {"text": ""}


## The hire. His refusal, with both numbers in it, if your open hand reads under the bar.
func take_writ() -> String:
	if live() or over():
		return ""
	var mine := hand()
	if mine < BAR:
		said = line("maell.short") % [BAR, mine]
		return said
	book.hear_of("writ-in-hand", "Father Maell")
	book.look("writ-in-hand")   # read to your face, with the paper in your hand: that's what opens the gate
	_plate("plate.taken")
	said = line("maell.take")
	return said


## The walk-back: the book shuts on the writ unserved, and he remembers it the way anybody
## remembers a deal walked out on.
func yield_writ(tags: Dictionary) -> String:
	if not live() or served:
		return ""
	book.hear_of("stood-down")
	book.look("stood-down")
	book.shut_case(CASE)
	var talk: Variant = scene.get("_talk") if scene != null else null
	if talk is Talk and (talk as Talk).social != null and is_instance_valid((talk as Talk).social):
		(talk as Talk).social.record(tags, Standing.Deed.WALKED_OUT)
	knocked = false
	_plate("plate.yielded")
	said = line("maell.yield")
	return said


## Through a door, and everything that was kept is back: is this the Mission, with the writ served?
func _arrive() -> void:
	if is_inside_tree() and scene != null and scene.has_method("_cell_key"):
		walked_in(String(scene.call("_cell_key")))


## Into a cell. The old build shut the errand on the Mission's own floor, and so does this: the
## words that went up, or "" when this isn't that.
func walked_in(cell: String) -> String:
	if cell != HALL or not live() or not served:
		return ""
	return hand_in()


## The writ come home signed: the roll's squared and the shelf pays.
func hand_in() -> String:
	if not live() or not served:
		return ""
	book.look("served")
	book.shut_case(CASE)
	var trade: Variant = scene.get("_trade") if scene != null else null
	if trade is Trade:
		(trade as Trade).give(REWARD)
	said = line("maell.served")
	_plate("plate.served", said)
	return said


# ---------------------------------------------------------------- the door
## Is the writ out and not yet served, so the door's a thing to knock at?
func door_live() -> bool:
	return live() and not served


## What E does at the Marrow door now, for the prompt: "" for the ordinary look.
func verb() -> String:
	if not door_live() or book.state_of("family-door") == Casebook.OPEN:
		return ""
	return "Serve the writ" if knocked else "Knock"


## E at the Marrow door. The words that go up, or "" for the ordinary look (the first time, when
## the door's a lead you haven't read, and whenever there's no writ out).
func act() -> String:
	if not door_live() or book.state_of("family-door") == Casebook.OPEN:
		return ""
	var hour := _hour()
	if not at_home(hour):
		knocked = false
		said = line("door.day" if hour >= 6.0 else "door.night")
		return said
	if not knocked:
		knocked = true
		ever_knocked = true
		said = line("door.knock")
		return said
	served = true
	book.hear_of("served")   # the book learns where the errand ends the moment the paper's served
	said = line("door.serve")
	return said


func _plate(key: String, under := "") -> void:
	var page: Variant = scene.get("_page") if scene != null else null
	if page is CasebookPanel and (page as CasebookPanel).is_inside_tree():
		(page as CasebookPanel).say(book.shelf_text(CASE, "title").to_upper(), line(key), under)


# ---------------------------------------------------------------- saves
## The knock isn't kept: it's a fact about one standing at the door, and a door or a save between
## is you gone off the step.
func keep() -> Dictionary:
	return {"ever": ever_knocked, "served": served}


func take(d: Variant) -> void:
	if not d is Dictionary:
		return
	knocked = false
	ever_knocked = bool((d as Dictionary).get("ever", false))
	served = bool((d as Dictionary).get("served", false))
