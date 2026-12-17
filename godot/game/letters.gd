class_name Letters
extends RefCounted
## The paper the case turns up (the old build's letters shelf, sim/letters.hpp and
## session_panels.cpp): Maell's three to the Cathedral that nobody answered, Crell's memo on the
## struck line. Other people's post, read and not received. It's in the journal, under Letters
## (game/journal.gd), and each one hangs off the lead that keeps it.
##
## The gate's the old one. A letter's yours to read once you've stood over its lead -- looked at
## or gone cold, never just heard of -- because the lead's own words are what say the paper's
## there, and you haven't read those till then. One marked `handed` was put in your own hand, so
## that's readable the moment its lead's in the book at all.
##
## Reads content/raws/quests/*_letters.json, and a `_more` page laid over each by id (only the
## fields it gives). `shelved` on a row keeps it off the shelf. The mission sheet's and the
## eviction's files are read too, but their leads are in books this build doesn't run yet, so
## nothing of theirs comes up.

const FILES := ["bloodletter_letters", "mission_sheet_letters", "eviction_letters"]

var rows: Array = []          # every letter, in file order
var told: Dictionary = {}     # lead id -> true once the corner's said its paper's in (this sitting)


func load_all() -> void:
	rows.clear()
	for name: String in FILES:
		var got := _read(name)
		var over: Dictionary = {}
		for o: Dictionary in _read(name + "_more"):
			over[String(o.get("id", ""))] = o
		for l: Dictionary in got:
			var id := String(l.get("id", ""))
			if id.is_empty() or String(l.get("lead", "")).is_empty():
				continue
			if over.has(id):
				l = l.duplicate()
				l.merge(over[id], true)
			if not l.get("shelved", false):
				rows.append(l)


func _read(name: String) -> Array:
	var path := Talk.raws().path_join("quests/%s.json" % name)
	if not FileAccess.file_exists(path):   # a `_more` page that isn't there is nothing laid over
		return []
	var doc: Variant = JSON.parse_string(FileAccess.get_file_as_string(path))
	if not (doc is Dictionary) or not ((doc as Dictionary).get("letters") is Array):
		return []
	return ((doc as Dictionary)["letters"] as Array).filter(func(l: Variant) -> bool: return l is Dictionary)


## Is this one yours to read yet?
func has(l: Dictionary, book: Casebook) -> bool:
	if book == null:
		return false
	var st := book.state_of(String(l.get("lead", "")))
	return st == Casebook.COLD or st == Casebook.FOLLOWED or (st == Casebook.OPEN and l.get("handed", false))


## What you can read, in the order it was filed.
func held(book: Casebook) -> Array:
	return rows.filter(func(l: Dictionary) -> bool: return has(l, book))


## Everything a lead keeps, read or not.
func of(lead: String) -> Array:
	return rows.filter(func(l: Dictionary) -> bool: return String(l.get("lead", "")) == lead)


func find(id: String) -> Dictionary:
	for l: Dictionary in rows:
		if String(l.get("id", "")) == id:
			return l
	return {}


## What the list calls it: who wrote it, and which of theirs if the lead keeps more than one
## (Maell's three share a name).
func title(l: Dictionary) -> String:
	var from := String(l.get("from", ""))
	var kin := of(String(l.get("lead", "")))
	var name := from if not from.is_empty() else "A letter"
	return name if kin.size() < 2 else "%s, %d of %d" % [name, kin.find(l) + 1, kin.size()]


## The letter laid out to be read: who to, where from, the body a paragraph at a time, the hand.
static func body(l: Dictionary) -> String:
	var dim := TalkPanel.DIM.to_html(false)
	var bb := ""
	var head: PackedStringArray = []
	if not String(l.get("to", "")).is_empty():
		head.append(("To " if not l.get("handed", false) else "") + String(l["to"]))
	if not String(l.get("dateline", "")).is_empty():
		head.append(String(l["dateline"]))
	if not head.is_empty():
		bb += "[i][color=#%s]%s[/color][/i]\n\n" % [dim, "\n".join(head)]
	if not String(l.get("salutation", "")).is_empty():
		bb += String(l["salutation"]) + "\n\n"
	for p: Variant in l.get("body", []):
		bb += String(p) + "\n\n"
	if not String(l.get("closing", "")).is_empty():
		bb += "[i]%s[/i]\n" % l["closing"]
	if not String(l.get("signature", "")).is_empty():
		bb += "[right]%s[/right]\n" % l["signature"]
	return bb


## The corner's words the first time a lead's paper comes to hand: [head, line, sub], or [] if
## it keeps none, you can't read it yet, or you've been told.
func news(lead: String, book: Casebook) -> Array:
	if told.has(lead):
		return []
	var got := of(lead).filter(func(l: Dictionary) -> bool: return has(l, book))
	if got.is_empty():
		return []
	told[lead] = true
	var who := String(got[0].get("from", ""))
	var key := OS.get_keycode_string(Actions.key(&"journal"))
	return ["PAPER WITH IT", who if not who.is_empty() else "A letter",
			("%d letters" % got.size() if got.size() > 1 else "One letter") + ". %s, under Letters." % key]
