class_name Tenant
extends Node
## THE QUIET TENANT, the second case (content/raws/quests/mission_sheet.json): a sheet out of the
## Mission, put in your hand on the quay, that wants Finch taken out of the Gull at night and
## brought to Maell's back room.
##
## The old build ran it in session_cases.cpp. Same rules here:
##   - six seconds into a new run Onna's at your elbow with the sheet: the Gull's lead goes in the
##     book and the letter's under Letters already (it's `handed`). Six more and you're told so;
##   - the Gull and his place on the settle are leads like any other, read by standing at them.
##     The box upstairs is read by getting its lid up (it's one of the Gull's strongboxes, lock and
##     all). It isn't asked for, and the close doesn't wait on it;
##   - he's in the Gull's corner from ten at night to three. Put him on the boards with your
##     hands (steel kills, and a dead man is no use to anybody) and while he's down E takes him up;
##   - carry him in through the Mission's door and it's done. The book shuts, and for the rest of
##     the run there's no Finch in the Gullet or the Gull: nobody to fence to, no roofs to join
##     through him, no work off him.
##
## The book is the scene's one casebook: the case sits on its shelf (Casebook.SHELF). The lines said
## on the glass were code in the old build too (session_cases.cpp), so they're here and not in barks:
## its words, set in sentence case so the Mission keeps its capital.

const CASE := "mission_sheet"
const QUARRY := "finch"
const HALL := "mission"          # the cell you carry him home to
const BOX := ["gull_rooms", "box_sw"]   # the travelling box: the strongbox in the south room over the corner
const PART := "tenant"
const WAIT := 6.0                # kCourierDelaySteps: six seconds, and six again
const REACH := 2.2               # kTakeReachTiles: a body you're stood over
const HELD := 1 << 30            # steps on the boards for a man who's been taken up: he doesn't rise

const HAIL := "Onna, at your elbow: paper for you, out of the Mission. It could not wait."
const HAIL_AFTER := "The sheet is in your letters. Maell does not write twice."
const DOWN := "Finch is on the boards."
const TAKE := "Take him up"
const TAKEN := "Finch, over your shoulder. The Mission's back room."
const PLATE_SHEET := "A Mission sheet"
const PLATE_PAID := "The errand is paid"

static var here: Tenant

var scene: Node
var book: Casebook
var stage := 0                   # 0 the sheet's not come, 1 it's in your hand, 2 and you've been told where it is
var carry := false               # he's over your shoulder
var said := ""                   # the last line, for a check
var _t := 0.0
var _told_down := false


## Onto a cell, once its book is there (scenes/synty_scene.gd). Null if these raws haven't the case.
static func attach(cell_scene: Node) -> Tenant:
	here = null
	var b: Casebook = cell_scene.get("_book")
	if b == null or not b.shelf.has(CASE):
		return null
	var t := Tenant.new()
	t.name = "Tenant"
	t.scene = cell_scene
	t.book = b
	cell_scene.add_child(t)
	here = t
	Saves.part(PART, t.keep, t.take)
	Hooks.add_interact(t, true)
	Hooks.on.opened.connect(t.lid_up)
	t._arrive.call_deferred()
	return t


func _exit_tree() -> void:
	Hooks.remove_interact(self)
	if here == self:
		here = null


## Is this somebody the cells shouldn't stand up any more? Finch, once he's on your shoulder or in
## the back room.
static func gone(who: String) -> bool:
	return who == QUARRY and here != null and (here.carry or here.over())


## Is this the man the sheet wants brought in breathing? While it's live he doesn't mean you harm
## when you go for him: he shoves and covers up, so it stays a bar fight however bloodied he gets,
## and a man put down in a bar fight is only down (game/nemesis.gd asks, on the blow).
static func wanted_alive(who: String) -> bool:
	return who == QUARRY and here != null and here.live() and not here.carry


# ---------------------------------------------------------------- where it stands
func live() -> bool:
	return book.live(CASE)


func over() -> bool:
	return book.shut.has(CASE)


# ---------------------------------------------------------------- the courier
func _process(delta: float) -> void:
	if stage < 2 and not over() and _in_play():
		_t += delta
		if _t >= WAIT:
			_t = 0.0
			if stage == 0:
				deliver()
			else:
				_after()
	var f := quarry_down()
	if f.is_empty() or carry:
		_told_down = false
	elif not _told_down and live():
		_told_down = true
		_say(DOWN)


## A run that's being played: not the title, not a set of frames. And not while you're talking to
## somebody or have a page up -- Onna waits at your elbow till you've done.
func _in_play() -> bool:
	if scene == null or scene.get("_steel") == null:
		return false
	var with: Variant = scene.get("_with")
	if (with != null and int(with) >= 0) or bool(scene.get("_paged")):
		return false
	var args: Variant = scene.get("_args")
	return not bool(scene.get("_titled")) and not (args is Dictionary and (args as Dictionary).has("shots"))


## Onna's hail: the sheet's in your hand, and the Gull's in the book.
func deliver() -> void:
	if stage != 0 or over():
		return
	stage = 1
	book.hear_of("gull-door", "Onna")
	_say(HAIL)
	_plate(PLATE_SHEET)


func _after() -> void:
	stage = 2
	_say(HAIL_AFTER)


# ---------------------------------------------------------------- taking him up (Hooks.add_interact)
## Finch's record in the steel, if he's on the boards in this cell and not dead: {} if he isn't.
func quarry_down() -> Dictionary:
	var steel: Variant = scene.get("_steel") if scene != null else null
	var people: Variant = scene.get("_people") if scene != null else null
	if steel == null or not people is Array:
		return {}
	var node: Node3D = null
	for p: Dictionary in people:
		if String((p.get("tags", {}) as Dictionary).get("who", "")) == QUARRY:
			node = p["node"]
	if node == null:
		return {}
	for f: Dictionary in steel.get("foes"):
		if f.get("node") == node and not f.get("dead", false) and int(f.get("floored", 0)) > 0:
			return f
	return {}


func _near(at: Dictionary, f: Dictionary) -> bool:
	var you: Variant = at.get("player")
	return you is Node3D and is_instance_valid(f.get("node")) \
			and (you as Node3D).global_position.distance_to((f["node"] as Node3D).global_position) <= REACH


func prompt(at: Dictionary) -> String:
	if not live() or carry:
		return ""
	var f := quarry_down()
	return TAKE if not f.is_empty() and _near(at, f) else ""


func interact(at: Dictionary) -> bool:
	if prompt(at).is_empty():
		return false
	take_up(quarry_down())
	return true


## Over your shoulder. He's off the boards and out of the room; the lead that was him is read, and
## the back room's the one that's left.
func take_up(f: Dictionary) -> void:
	if f.is_empty() or carry or not live():
		return
	carry = true
	f["floored"] = HELD
	if is_instance_valid(f.get("node")):
		(f["node"] as Node3D).visible = false
	book.hear_of("snug-stool")
	book.look("snug-stool")
	if scene.has_method("_show_hours"):
		scene.call("_show_hours")
	_say(TAKEN)


# ---------------------------------------------------------------- the box
## A stash's lid came up. If it's his, and the Gull's told you it's there, that's the lead read.
func lid_up(cell: String, stash: String) -> void:
	if cell == BOX[0] and stash == BOX[1] and live() and book.state_of("stair-box") == Casebook.OPEN:
		book.look("stair-box")
		said = book.text("stair-box", "found")


# ---------------------------------------------------------------- the back room
func _arrive() -> void:
	if not is_inside_tree() or scene == null:
		return
	if gone(QUARRY) and scene.has_method("_show_hours"):
		scene.call("_show_hours")   # the save's parts are back: he's not stood about if you've got him
	if scene.has_method("_cell_key"):
		walked_in(String(scene.call("_cell_key")))


## Into a cell. With him on your shoulder and the Mission's floor under you, it's done: the words
## that went up, or "" when this isn't that.
func walked_in(cell: String) -> String:
	if cell != HALL or not carry or not live():
		return ""
	carry = false
	book.hear_of("bring-him-in")
	book.look("bring-him-in")
	book.shut_case(CASE)
	said = book.text("bring-him-in", "found")
	_plate(PLATE_PAID, said)
	return said


# ---------------------------------------------------------------- saying it
func _say(text: String) -> void:
	said = text
	var steel: Variant = scene.get("_steel") if scene != null else null
	if steel != null and steel.has_method("say"):
		steel.call("say", text, 4.0)


func _plate(line: String, under := "") -> void:
	var page: Variant = scene.get("_page") if scene != null else null
	if page is CasebookPanel and (page as CasebookPanel).is_inside_tree():
		(page as CasebookPanel).say(book.shelf_text(CASE, "title").to_upper(), line, under)


# ---------------------------------------------------------------- saves
func keep() -> Dictionary:
	return {"stage": stage, "carry": carry}


func take(d: Variant) -> void:
	if not d is Dictionary:
		return
	stage = int((d as Dictionary).get("stage", 0))
	carry = bool((d as Dictionary).get("carry", false))
