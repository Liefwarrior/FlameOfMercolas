class_name Journal
extends RefCounted
## The journal's index (the old build's, journal_index.hpp): everything you've heard of, everybody
## you've asked about it and what they said, the places, and the casebook's leads, in one list
## you can filter and search. The sim builds it off what the talk keeps (game/social.gd); the
## leads are this build's casebook (game/casebook.gd) laid in beside them.
##
## An entry: {kind, key, title, new, from, said: [{who, title, no, text}], refused: [titles],
## talk, links: [{kind, key, title, refused}], back: [...], lead}.

enum Kind { TOPIC, PERSON, PLACE, LEAD }
const FILTERS := ["All", "Topics", "People", "Places", "Leads"]   # journal_index.hpp's JournalFilter

var social: Social
var talk: Talk
var book: Casebook


## A journal off a save from before it kept one: what you knew then goes in as your own notes.
func catch_up() -> void:
	if social == null or talk == null:
		return
	if int(social.index(0, "").get("total", 0)) > 0:
		return
	for id: String in talk.known:
		var from := String(talk.known[id])
		social.note(id, from if not from.is_empty() else "your own notes", not from.is_empty())


## What the filter and the search let through, in the journal's order: alphabetical, a leading
## THE let go of.
func entries(filter: int, search: String) -> Array:
	var out: Array = []
	if social != null and filter != Kind.LEAD + 1:
		out = social.index(filter, search).get("entries", [])
	if book != null and (filter == 0 or filter == Kind.LEAD + 1):
		var needle := Social._plain(search).to_upper()
		for id: String in book.order:
			var title := book.text(id, "place")
			if needle.is_empty() or Social._plain(title).to_upper().contains(needle):
				out.append({"kind": Kind.LEAD, "key": id, "title": title, "new": book.state_of(id) == Casebook.OPEN,
						"lead": book.text(id, "what"), "state": book.state_of(id), "said": [], "refused": [],
						"links": [], "back": [], "from": String(book.told_by.get(id, "")), "talk": ""})
		out.sort_custom(func(a: Dictionary, b: Dictionary) -> bool:
			return sort_key(String(a["title"])) < sort_key(String(b["title"])))
	return out


## journalSortKey: folded, upper, a leading THE dropped.
static func sort_key(title: String) -> String:
	var k := Social._plain(title).to_upper()
	return k.trim_prefix("THE ")


## The letter an entry files under.
static func letter(e: Dictionary) -> String:
	var k := sort_key(String(e.get("title", "")))
	return k.substr(0, 1) if not k.is_empty() else ""


## An entry written out for the page: rich text, its links [url]'d to what they point at.
func page(e: Dictionary) -> String:
	var dim := TalkPanel.DIM.to_html(false)
	var amber := TalkPanel.AMBER.to_html(false)
	var bb := "[font_size=42][color=#%s]%s[/color][/font_size]\n" % [amber, e["title"]]
	var kind := int(e["kind"])
	bb += "[font_size=20][color=#%s]%s[/color][/font_size]\n\n" % [dim, ["TOPIC", "PERSON", "PLACE", "LEAD"][clampi(kind, 0, 3)]]
	if kind == Kind.LEAD:
		bb += "[i]%s[/i]\n\n" % e["lead"]
		var st := int(e.get("state", Casebook.OPEN))
		bb += book.text(String(e["key"]), "found") if st != Casebook.OPEN and book != null else "[i][color=#%s]Not yet looked at.[/color][/i]" % dim
		return bb
	if not String(e.get("from", "")).is_empty():
		bb += "[i][color=#%s]Heard of from %s.[/color][/i]\n\n" % [dim, e["from"]]
	for s: Dictionary in e.get("said", []):
		var head := String(s["who"]) if kind != Kind.PERSON else String(s["title"])
		bb += "[font_size=21][color=#%s]%s%s[/color][/font_size]\n" % [dim, head.to_upper(), "  (TURNED YOU DOWN)" if s["no"] else ""]
		bb += ("[color=#%s]%s[/color]" % [dim, s["text"]] if s["no"] else String(s["text"])) + "\n\n"
	if e.get("said", []).is_empty() and kind != Kind.PERSON:
		bb += "[i][color=#%s]Nobody's said anything on it yet.[/color][/i]\n\n" % dim
	if not String(e.get("talk", "")).is_empty() and kind != Kind.PERSON:
		bb += "[font_size=21][color=#%s]ASK[/color][/font_size]\n%s\n\n" % [dim, e["talk"]]
	var links: Array = (e.get("links", []) as Array) + (e.get("back", []) as Array)
	var seen: Dictionary = {}
	var named: Array = []
	for l: Dictionary in links:
		var id := "%d/%s" % [int(l["kind"]), l["key"]]
		if seen.has(id):
			continue
		seen[id] = true
		named.append("[url=%s][color=#%s]%s[/color][/url]" % [id, amber, l["title"]])
	if not named.is_empty():
		bb += "[font_size=21][color=#%s]SEE ALSO[/color][/font_size]\n%s" % [dim, ",  ".join(named)]
	return bb
