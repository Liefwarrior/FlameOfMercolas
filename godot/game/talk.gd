class_name Talk
extends RefCounted
## What people say, and what you've heard.
##
## Reads the game's own dialogue raws (content/raws/dialogue, content/raws/names) and answers in the
## order the sim does: the person's own answer, then their trade's, then common talk, then a
## brush-off. A {topic-id|words} marker in a line is a keyword -- hearing it is how a topic gets
## onto your list.
##
## STAND-IN. The sim already does all of this in C++ (native/include/granadad/sim/dialogue_topics.hpp),
## with attitude and faction on top. Once the sim is wired in under Godot this file turns into one
## call across. Same files, same order, so nothing written against it has to change.

const START_TOPICS := ["the-bloodletter"]   # why you were sent: you step ashore knowing this much

var topics: Dictionary = {}      # topic id -> its record
var order: Array = []            # topic ids in file order
var notables: Dictionary = {}    # person id -> record
var _person: Dictionary = {}     # "topic/person" -> text
var _job: Dictionary = {}        # "topic/job" -> text
var _greet_person: Dictionary = {}
var _greet_job: Dictionary = {}
var _call: Dictionary = {}         # "topic/Counter-hand" -> text: a place in the scene, not a trade
var _greet_call: Dictionary = {}   # by what the scene calls them: "Counter-hand"
var _shrug: Dictionary = {}      # job -> [lines], "" -> anybody's
var known: Dictionary = {}       # topic id -> who you first heard it from
var fresh: Dictionary = {}       # learned, never yet asked about
var asked: Dictionary = {}       # "who/topic" -> true
var met: Dictionary = {}         # who -> true, once you've spoken
var book: Casebook               # told what you hear, if there is one


static func raws() -> String:
	return ProjectSettings.globalize_path("res://").path_join("../content/raws").simplify_path()


func _rows(file: String, key: String) -> Array:
	var text := FileAccess.get_file_as_string(raws().path_join(file))
	if text.is_empty():
		push_warning("talk: nothing at %s" % file)
		return []
	var data: Variant = JSON.parse_string(text)
	return data.get(key, []) if data is Dictionary else []


func load_all() -> void:
	for t in _rows("dialogue/topics.json", "topics"):
		topics[t["id"]] = t
		order.append(t["id"])
	for a in _rows("dialogue/answers_person.json", "answers"):
		_person["%s/%s" % [a["topic"], a["person"]]] = a["text"]
	for a in _rows("dialogue/answers_job.json", "answers"):
		_job["%s/%s" % [a["topic"], a["job"]]] = a["text"]
	for g in _rows("dialogue/greetings.json", "greetings"):
		if g.has("person"):
			_greet_person[g["person"]] = g
		elif g.has("call"):
			_greet_call[g["call"]] = g
			var says: Dictionary = g.get("says", {})
			for topic in says:
				_call["%s/%s" % [topic, g["call"]]] = says[topic]
		else:
			_greet_job[g["job"]] = g
	for d in _rows("dialogue/deflections.json", "deflections"):
		if d.get("attitude", "neutral") == "neutral" and d.get("tone", "normal") == "normal":
			var fam: String = d.get("family", d.get("job", ""))
			if not _shrug.has(fam):
				_shrug[fam] = []
			_shrug[fam].append(d["text"])
	for n in _rows("names/notables.json", "notables"):
		notables[n["id"]] = n
	for t in START_TOPICS:
		known[t] = ""


## What to call somebody: their name once it's yours to use, what they look like until then.
func name_of(tags: Dictionary) -> String:
	var who: String = tags.get("who", "")
	if notables.has(who) and (met.has(who) or tags.get("known", false)):
		return notables[who]["name"]
	return tags.get("call", "Stranger")


func title_of(topic: String) -> String:
	var t: Dictionary = topics.get(topic, {})
	if t.has("ask"):
		return t["ask"]
	var words := String(t.get("title", topic)).to_lower().split(" ")
	for i in words.size():
		if i == 0 or not words[i] in ["of", "the", "and", "at"]:
			words[i] = words[i].substr(0, 1).to_upper() + words[i].substr(1)
	return " ".join(words)


## Does this person have an answer of their own on it (not their trade's, not common talk)?
func has_own_answer(who: String, topic: String) -> bool:
	return _person.has("%s/%s" % [topic, who])


## How the book writes down who told you: a name if they have one, "a boatman" if they don't.
func source_of(tags: Dictionary) -> String:
	var who: String = tags.get("who", "")
	if notables.has(who):
		return notables[who]["name"]
	var what := String(tags.get("call", "somebody")).to_lower()
	return ("an " if what.substr(0, 1) in "aeiou" else "a ") + what


func _answer(tags: Dictionary, topic: String) -> String:
	var who: String = tags.get("who", "")
	if _person.has("%s/%s" % [topic, who]):
		return _person["%s/%s" % [topic, who]]
	var call: String = tags.get("call", "")
	if _call.has("%s/%s" % [topic, call]):
		return _call["%s/%s" % [topic, call]]
	if tags.get("only", false):
		return ""   # somebody who says what was written for them and nothing the ward says
	var job: String = tags.get("job", "")
	if _job.has("%s/%s" % [topic, job]):
		return _job["%s/%s" % [topic, job]]
	var t: Dictionary = topics.get(topic, {})
	if t.get("publicRumor", false) and t.has("general"):
		return t["general"]
	return ""


## The topics on your list this person has something to say about, newest knowledge last.
func topics_for(tags: Dictionary) -> Array:
	var out: Array = []
	for id in order:
		if known.has(id) and not _answer(tags, id).is_empty():
			out.append(id)
	return out


func is_new(tags: Dictionary, topic: String) -> bool:
	return not asked.has("%s/%s" % [_key(tags), topic])


func _key(tags: Dictionary) -> String:
	return tags.get("who", tags.get("id", "?"))


## Somebody's first words. Returns {text, learned}.
func greet(tags: Dictionary) -> Dictionary:
	var who: String = tags.get("who", "")
	var g: Dictionary = _greet_person.get(who, _greet_call.get(tags.get("call", ""), _greet_job.get(tags.get("job", ""), {})))
	var line: String = g.get("again", g.get("text", "")) if met.has(_key(tags)) else g.get("text", "")
	met[_key(tags)] = true
	if notables.has(who):
		met[who] = true
	return _heard(line, tags)


## Ask about a topic. Returns {text, learned}; text is empty only if they have nothing at all.
func ask(tags: Dictionary, topic: String) -> Dictionary:
	asked["%s/%s" % [_key(tags), topic]] = true
	fresh.erase(topic)
	var line := _answer(tags, topic)
	if line.is_empty():
		var pool: Array = _shrug.get(tags.get("job", ""), _shrug.get("", ["I've nothing for you on that."]))
		line = pool[absi(hash(_key(tags) + topic)) % pool.size()]
	var got := _heard(line, tags)
	if book != null:
		book.asked(tags.get("who", ""), topic, self)
	return got


## Words that are nobody's: what a thing you looked at shows you. `what` is how the book names it.
func seen(raw: String, what: String) -> Dictionary:
	return _take(raw, what, what)


func _heard(raw: String, tags: Dictionary) -> Dictionary:
	return _take(raw, name_of(tags), source_of(tags))


## Turn a raw line into rich text with its keywords as links, and note what it taught you.
func _take(raw: String, from: String, from_book: String) -> Dictionary:
	var learned: Array = []
	var out := ""
	var pos := 0
	while pos < raw.length():
		var open := raw.find("{", pos)
		if open < 0:
			out += raw.substr(pos)
			break
		var close := raw.find("}", open)
		if close < 0:
			out += raw.substr(pos)
			break
		out += raw.substr(pos, open - pos)
		var inner := raw.substr(open + 1, close - open - 1).split("|", true, 1)
		var id: String = inner[0]
		var words: String = inner[1] if inner.size() > 1 else String(topics.get(id, {}).get("title", id)).to_lower()
		if topics.has(id):
			if not known.has(id):
				known[id] = from
				fresh[id] = true
				learned.append(id)
			if book != null:
				book.hear(topics[id], from_book)
			out += "[url=%s]%s[/url]" % [id, words]
		else:
			out += words
		pos = close + 1
	return {"text": out, "learned": learned}
