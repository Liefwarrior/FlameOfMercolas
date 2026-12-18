class_name Casebook
extends RefCounted
## What you've been told to go and look at, and what you found when you did.
##
## Reads content/raws/quests/casebook.json and keeps a lead the way the sim's casebook does: not
## heard of, then heard of (OPEN -- the state that is the game), then looked at, and it either
## pointed somewhere (FOLLOWED) or it didn't (COLD, kept in the book, struck through).
##
## STAND-IN, same as talk.gd: the sim has the real one (native/include/granadad/sim/casebook.hpp).
## Two things this does that the sim doesn't, both so the case can be played by talking before
## there are sites to stand in:
##   - hearing of a topic puts its lead in the book (the sim only opens a lead off another lead);
##   - a lead with a person behind it is read by asking that person everything they have on it
##     (the sim reads it where it lies). A lead with nobody behind it still wants its site.
## When the sim comes in underneath, those two want an owner's yes or they go.
##
## The second one is already on its way out: once a cell has a clue for a lead (`sited`), that lead
## is read by standing at it and looking, the way the sim does it, and asking no longer reads it.
## The end of the trail is never read by asking either: it's a place you go into. In both cases
## the person is `heard_out` once they've said all they have, and the mark leaves them for the place.
##
## A dead end can turn around, the sim's way (`reopenedBy`): once the lead it names has been read, a
## cold one is back in the book as something to look at, and what you find there the second time is
## its reopen text. Whether it has turned is worked out from the other lead's state, never kept.

signal opened(lead: String)                 # heard of
signal looked(lead: String, fresh: Array)   # read; fresh is what that put in the book
signal turned(lead: String)                 # it went cold, and something you found since sends you back
signal changed

enum { UNKNOWN, OPEN, COLD, FOLLOWED }

var head: Dictionary = {}        # the case itself: title, hook
var leads: Dictionary = {}       # lead id -> record
var order: Array = []            # lead ids as the book lists them: in the order you came by them
var state: Dictionary = {}       # lead id -> OPEN / COLD / FOLLOWED
var told_by: Dictionary = {}     # lead id -> who or what pointed you at it
var sited: Dictionary = {}       # lead id -> true once you've been in a cell that has it to look at
var heard_out: Dictionary = {}   # lead id -> true once its person has nothing more and the rest is the place
var back: Dictionary = {}        # lead id -> true once it went cold and then turned around
var closed := false              # the case is shut: what did it is marked and gone

## The other cases the one book keeps (quests/<name>.json, and <name>_more.json laid over it). Their
## leads sit in `leads` with the rest, each marked with its `case`; the first case's have none.
const SHELF := ["eviction", "mission_sheet"]
var shelf: Dictionary = {}       # case id -> its head (title, hook, close)
var shut: Dictionary = {}        # case id -> true once that one's closed


func load_all() -> void:
	var text := FileAccess.get_file_as_string(Talk.raws().path_join("quests/casebook.json"))
	var data: Variant = JSON.parse_string(text) if not text.is_empty() else null
	if not data is Dictionary:
		push_warning("casebook: nothing to read")
		return
	head = data.get("case", {})
	for l in data.get("leads", []):
		leads[l["id"]] = l
	# content/ only gets new files: what the pages added since is laid over it from casebook_more.json
	var more_text := FileAccess.get_file_as_string(Talk.raws().path_join("quests/casebook_more.json"))
	var more: Variant = JSON.parse_string(more_text) if not more_text.is_empty() else null
	if more is Dictionary:
		head.merge(more.get("case", {}), true)
		for l: Dictionary in more.get("leads", []):
			if leads.has(l["id"]):
				(leads[l["id"]] as Dictionary).merge(l, true)
			else:
				leads[l["id"]] = l
		# a null in casebook_more.json takes the field away, the sim's rule (casebook.cpp, layOver)
		for d: Dictionary in [head] + leads.values():
			for k in d.keys():
				if d[k] == null:
					d.erase(k)
	for name: String in SHELF:
		_shelve(name)


## Another case onto the shelf: its head, and its leads in with the rest under its name.
func _shelve(name: String) -> void:
	var text := FileAccess.get_file_as_string(Talk.raws().path_join("quests/%s.json" % name))
	var data: Variant = JSON.parse_string(text) if not text.is_empty() else null
	if not data is Dictionary:
		return   # no such case in these raws: nothing on the shelf, and nobody offers it
	var id := String((data as Dictionary).get("id", name))
	var top: Dictionary = (data as Dictionary).get("case", {})
	var own: Array = []
	for l: Dictionary in (data as Dictionary).get("leads", []):
		if leads.has(l["id"]):
			continue   # the first case's lead of that name stands
		l["case"] = id
		leads[l["id"]] = l
		own.append(l)
	var more_text := FileAccess.get_file_as_string(Talk.raws().path_join("quests/%s_more.json" % name))
	var more: Variant = JSON.parse_string(more_text) if not more_text.is_empty() else null
	if more is Dictionary:
		top.merge((more as Dictionary).get("case", {}), true)
		for l: Dictionary in (more as Dictionary).get("leads", []):
			if leads.has(l["id"]) and String(leads[l["id"]].get("case", "")) == id:
				(leads[l["id"]] as Dictionary).merge(l, true)
		for d: Dictionary in [top] + own:
			for k in d.keys():
				if d[k] == null:
					d.erase(k)
	shelf[id] = top


## The book opens on why you were sent.
func begin() -> void:
	for id in leads:
		if leads[id].get("start", false):
			_open(id, "")


func state_of(id: String) -> int:
	return state.get(id, UNKNOWN)


## A lead's words as the book writes them. key: place, what, found, detail.
func text(id: String, key: String) -> String:
	var l: Dictionary = leads.get(id, {})
	var b: Dictionary = l.get("book", {})
	if (key == "found" or key == "detail") and reopened(id) and b.has("reopen" + key.capitalize()):
		return b["reopen" + key.capitalize()]   # reopenFound, reopenDetail
	return b.get(key, String(l.get(key, "")).capitalize())


## What it said the first time, whatever has happened since.
func first_found(id: String) -> String:
	var l: Dictionary = leads.get(id, {})
	return l.get("book", {}).get("found", String(l.get("found", "")).capitalize())


## What you see standing at it: its own words if it has them, the second lot once it has turned around.
func sight(id: String) -> String:
	var b: Dictionary = leads.get(id, {}).get("book", {})
	if reopened(id) and b.has("reopenSee"):
		return b["reopenSee"]
	return b.get("see", text(id, "found"))


## The dead end that turns around: true once the lead named in this one's `reopenedBy` has been read.
func reopened(id: String) -> bool:
	var by: String = leads.get(id, {}).get("reopenedBy", "")
	return not by.is_empty() and (state_of(by) == COLD or state_of(by) == FOLLOWED)


func title() -> String:
	return head.get("book", {}).get("title", String(head.get("title", "")).capitalize())


func hook() -> String:
	return head.get("book", {}).get("hook", head.get("hook", ""))


## The line the book shuts on.
func closing() -> String:
	return head.get("book", {}).get("close", "")


## Which case a lead is in: "" for the first one, else the shelf's name for it.
func case_of(id: String) -> String:
	return String(leads.get(id, {}).get("case", ""))


## The shelf's cases you've a lead of in the book, in the order you came by them.
func shelved() -> Array:
	var out: Array = []
	for id: String in order:
		var c := case_of(id)
		if not c.is_empty() and not out.has(c):
			out.append(c)
	return out


## A shelved case's words: title, hook or close.
func shelf_text(c: String, key: String) -> String:
	var top: Dictionary = shelf.get(c, {})
	return top.get("book", {}).get(key, String(top.get(key, "")).capitalize())


## Is a shelved case in the book and not yet shut?
func live(c: String) -> bool:
	return not shut.has(c) and taken(c)


## Has a shelved case been taken up? Its first lead is the hire, and that's what says so. The
## rest of its leads are things in the world, there to look at whether you've the job or not.
func taken(c: String) -> bool:
	for id: String in leads:
		if String(leads[id].get("case", "")) == c:
			return state_of(id) != UNKNOWN
	return false


## Shut a shelved case. False if it was shut already, or there's no such case.
func shut_case(c: String) -> bool:
	if not shelf.has(c) or shut.has(c):
		return false
	shut[c] = true
	changed.emit()
	return true


## Shut it. False if it was shut already.
func close() -> bool:
	if closed:
		return false
	closed = true
	changed.emit()
	return true


## Somebody said a thing that has a lead behind it.
func hear(topic: Dictionary, from: String) -> void:
	var id: String = topic.get("linkedLead", "")
	if leads.has(id) and state_of(id) == UNKNOWN:
		_open(id, from)


## A lead put in the book by something that happened, not by anything said.
func hear_of(id: String, from := "") -> void:
	if leads.has(id) and state_of(id) == UNKNOWN:
		_open(id, from)


## You asked `who` about a topic. If they are the one behind its lead, and that was the last thing
## they had on it, the lead is read.
func asked(who: String, topic: String, talk: Talk) -> void:
	var id: String = talk.topics.get(topic, {}).get("linkedLead", "")
	if who.is_empty() or not leads.has(id) or leads[id].get("who", "") != who:
		return
	if state_of(id) == COLD or state_of(id) == FOLLOWED or heard_out.has(id) or back.has(id):
		return
	for t in talk.order:
		if talk.topics[t].get("linkedLead", "") == id and talk.has_own_answer(who, t) and not talk.asked.has("%s/%s" % [who, t]):
			return   # they are still sitting on something
	if sited.has(id) or leads[id].get("endsTrail", false):
		if state_of(id) == UNKNOWN:
			_open(id, talk.notables.get(who, {}).get("name", ""))
		heard_out[id] = true   # what's left of it is where it lies
		changed.emit()
		return
	look(id)


## Read a lead: it goes cold or it opens what it points at.
func look(id: String) -> void:
	if not leads.has(id):
		return
	var l: Dictionary = leads[id]
	if state_of(id) == UNKNOWN:
		order.append(id)
	state[id] = COLD if l.get("deadEnd", false) and not reopened(id) else FOLLOWED
	var fresh: Array = []
	for next in l.get("opens", []):
		if leads.has(next) and state_of(next) == UNKNOWN:
			state[next] = OPEN
			order.append(next)
			fresh.append(next)
	looked.emit(id, fresh)
	for other: String in order:   # what you just read may send you back to one that went cold
		if state[other] == COLD and reopened(other):
			state[other] = OPEN
			back[other] = true
			turned.emit(other)
	changed.emit()


## Is there an open lead waiting on this person?
func wants(who: String) -> bool:
	if who.is_empty():
		return false
	for id in order:
		if state[id] == OPEN and leads[id].get("who", "") == who and not heard_out.has(id) and not back.has(id):
			return true
	return false


## The leads you've read that point at this one.
func pointed_from(id: String) -> Array:
	var out: Array = []
	for other in order:
		if state[other] != OPEN and id in leads[other].get("opens", []):
			out.append(other)
	return out


func _open(id: String, from: String) -> void:
	state[id] = OPEN
	order.append(id)
	if not from.is_empty():
		told_by[id] = from
	opened.emit(id)
	changed.emit()


## What a save holds of the book: everything but the words, which are the raws'.
func keep() -> Dictionary:
	return {"order": order, "state": state, "told_by": told_by, "sited": sited, "heard_out": heard_out,
			"back": back, "closed": closed, "shut": shut}


func take(d: Dictionary) -> void:
	order = d.get("order", [])
	state = d.get("state", {})
	told_by = d.get("told_by", {})
	sited = d.get("sited", {})
	heard_out = d.get("heard_out", {})
	back = d.get("back", {})
	shut = d.get("shut", {})
	closed = bool(d.get("closed", false))
