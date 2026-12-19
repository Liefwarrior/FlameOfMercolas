extends SceneTree
## Do the letters hold (game/letters.gd, and the journal's Letters tab in game/journal.gd)? No
## cell, no art, no sim: the casebook and the raws.
##
##     godot --headless --path godot --script res://tools/letters_check.gd
##
## The shelf's what the raws have with the `_more` page laid over it: the shelved one's off, the
## address line that got changed is the changed one. A new book has no paper, and a lead you've
## only heard of gives none either. Stand over the Mission's flagstones and Maell's three are
## yours, numbered, in the journal under Letters and under All, linked off the lead and back to
## it, and the corner says so once. A letter put in your hand reads as soon as its lead's in the
## book. Every letter hangs off a lead some book has, and reads as a letter.

var wrong: PackedStringArray = []


func _init() -> void:
	_run.call_deferred()


func _run() -> void:
	var book := Casebook.new()
	book.load_all()
	var letters := Letters.new()
	letters.load_all()
	var j := Journal.new()
	j.book = book
	j.letters = letters
	var tab := Journal.FILTERS.find("Letters")
	if tab != Journal.Kind.LETTER + 1 or Journal.FILTERS.find("Leads") != Journal.Kind.LEAD + 1:
		wrong.append("the journal's tabs moved: %s" % [Journal.FILTERS])

	# the shelf
	# the Bloodletter's five, and the shelf's: three that come with the Eviction and the Mission's sheet
	var ours := letters.rows.filter(func(l: Dictionary) -> bool:
		return book.leads.has(String(l["lead"])) and book.case_of(String(l["lead"])).is_empty())
	var side := letters.rows.filter(func(l: Dictionary) -> bool: return not book.case_of(String(l["lead"])).is_empty())
	if ours.size() != 5 or side.size() != 4 or letters.rows.size() < ours.size() + side.size():
		wrong.append("%d letters on this book's shelf and %d on a side case's, of %d read" % [ours.size(), side.size(), letters.rows.size()])
	# Gabri's dispatch is on it, written from away on the apprentice's word: the one down the cellar is you
	var dispatch := letters.find("gabri-dispatch")
	var said := "\n".join(PackedStringArray(dispatch.get("body", [])))
	if dispatch.is_empty() or String(dispatch.get("dateline", "")).contains("Drowned Hold") or (dispatch.get("body", []) as Array).size() != 5 \
			or not said.contains("my apprentice") or said.contains("I am going down") or String(dispatch.get("closing", "")) != "That is the whole of it.":
		wrong.append("Gabri's dispatch isn't the one written from away: %s" % dispatch.get("dateline", "not on the shelf"))
	# the Mission's sheet doesn't make Finch the thin fellow: there's one of those, and he's under the Outfall
	var asked := "\n".join(PackedStringArray(letters.find("the-mission-sheet").get("body", [])))
	if asked.is_empty() or asked.contains("That was Finch") or asked.contains("gap no man") or not asked.contains("Finch was paid") \
			or (letters.find("the-mission-sheet").get("body", []) as Array).size() != 6:
		wrong.append("the Mission's sheet still has Finch walking through the gap, or lost a paragraph")
	var memo := letters.find("crell-memo")
	if memo.is_empty() or String(memo.get("to", "")).contains(" his ") or not String(memo.get("to", "")).contains("Wielder"):
		wrong.append("Crell's memo is addressed: %s" % memo.get("to", ""))
	if (memo.get("body", []) as Array).size() != 3:
		wrong.append("the page laid over Crell's memo took its body")
	for l: Dictionary in letters.rows:
		if (l.get("body", []) as Array).is_empty() or String(l.get("signature", "")).is_empty():
			wrong.append("%s isn't a letter" % l["id"])
		var text := Letters.body(l)
		for p: Variant in l["body"]:
			if not text.contains(String(p)):
				wrong.append("%s lost a paragraph on the page" % l["id"])

	# nothing till you've stood over it
	if not letters.held(book).is_empty() or not j.entries(tab, "").is_empty():
		wrong.append("a new book has paper in it")
	if not Journal.nothing(tab).contains("paper") or Journal.nothing(0) == Journal.nothing(tab):
		wrong.append("the empty Letters tab says: %s" % Journal.nothing(tab))
	book._open("mission-flagstones", "Onna")
	if not letters.held(book).is_empty() or not letters.news("mission-flagstones", book).is_empty():
		wrong.append("a lead only heard of gives up its paper")
	var lead_row: Array = j.entries(Journal.Kind.LEAD + 1, "").filter(func(e: Dictionary) -> bool: return e["key"] == "mission-flagstones")
	if lead_row.size() != 1 or not (lead_row[0]["links"] as Array).is_empty():
		wrong.append("the lead links paper you haven't got: %s" % [lead_row])

	# stood over
	book.look("mission-flagstones")
	var got := letters.held(book)
	if got.size() != 3:
		wrong.append("the flagstones give %d letters" % got.size())
	var titles: Array = got.map(func(l: Dictionary) -> String: return letters.title(l))
	if titles != ["Father Maell, 1 of 3", "Father Maell, 2 of 3", "Father Maell, 3 of 3"]:
		wrong.append("Maell's three are called %s" % [titles])
	var note := letters.news("mission-flagstones", book)
	if note.size() != 3 or not String(note[2]).contains("3 letters") or not String(note[2]).contains("under Letters"):
		wrong.append("the corner says: %s" % [note])
	if not letters.news("mission-flagstones", book).is_empty():
		wrong.append("the corner says it twice")
	if not letters.news("the-outfall", book).is_empty():
		wrong.append("a lead with no paper has news")

	# in the journal
	var shown := j.entries(tab, "")
	if shown.size() != 3 or shown.any(func(e: Dictionary) -> bool: return int(e["kind"]) != Journal.Kind.LETTER):
		wrong.append("the Letters tab has %d" % shown.size())
	else:
		var page := j.page(shown[0])
		if not page.contains("LETTER") or not page.contains("Minister John,") or not page.contains("KEPT AT") \
				or not page.contains("[url=%d/mission-flagstones]" % Journal.Kind.LEAD) or not page.contains("[right]Maell[/right]"):
			wrong.append("the first letter's page reads: %s" % page)
	var all := j.entries(0, "")
	if all.filter(func(e: Dictionary) -> bool: return int(e["kind"]) == Journal.Kind.LETTER).size() != 3:
		wrong.append("All hasn't the letters in it")
	for i in range(1, all.size()):
		if Journal.sort_key(String(all[i - 1]["title"])) > Journal.sort_key(String(all[i]["title"])):
			wrong.append("All's out of order at %s" % all[i]["title"])
	if j.entries(Journal.Kind.LEAD + 1, "").any(func(e: Dictionary) -> bool: return int(e["kind"]) != Journal.Kind.LEAD):
		wrong.append("Leads has something else in it")
	if j.entries(tab, "maell").size() != 3 or not j.entries(tab, "crell").is_empty():
		wrong.append("looking for a name under Letters: %d, %d" % [j.entries(tab, "maell").size(), j.entries(tab, "crell").size()])
	lead_row = j.entries(Journal.Kind.LEAD + 1, "").filter(func(e: Dictionary) -> bool: return e["key"] == "mission-flagstones")
	if lead_row.size() != 1 or (lead_row[0]["links"] as Array).size() != 3 or not j.page(lead_row[0]).contains("PAPER WITH IT"):
		wrong.append("the lead's page doesn't point at its paper")

	# the rest of this book's, however each lead ends up
	for id: String in ["weighhouse-ledger"]:
		book.look(id)
	if letters.held(book).size() != 4 or j.entries(tab, "crell").size() != 1:
		wrong.append("the ledger looked at: %d letters" % letters.held(book).size())
	if letters.title(memo) != "Ottavan Crell, Harbormaster":
		wrong.append("a lead's only letter is numbered: %s" % letters.title(memo))

	# put in your hand
	var sheet := {"id": "x", "lead": "the-outfall", "handed": true, "from": "A", "to": "Put into your hand", "body": ["B"], "signature": "A"}
	var kept := {"id": "y", "lead": "the-outfall", "from": "A", "to": "Somebody", "body": ["B"], "signature": "A"}
	if book.state_of("the-outfall") == Casebook.UNKNOWN:
		if letters.has(sheet, book):
			wrong.append("a handed sheet reads before its lead's in the book")
		book._open("the-outfall", "Onna")
	if book.state_of("the-outfall") == Casebook.OPEN and (not letters.has(sheet, book) or letters.has(kept, book)):
		wrong.append("handed and kept at an open lead: %s, %s" % [letters.has(sheet, book), letters.has(kept, book)])
	if Letters.body(sheet).contains("To Put") or not Letters.body(kept).contains("To Somebody"):
		wrong.append("the address line on a handed sheet")

	if wrong.is_empty():
		print("letters check: ok")
		quit(0)
	else:
		for w in wrong:
			print("letters check: ", w)
		quit(1)
