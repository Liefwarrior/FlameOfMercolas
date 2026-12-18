class_name Talk
extends RefCounted
## What people say, and what you've heard.
##
## Reads the game's own dialogue raws (content/raws/dialogue, content/raws/names) and answers in the
## order the sim does: the person's own answer, then their trade's, then common talk, then a
## brush-off. A {topic-id|words} marker in a line is a keyword -- hearing it is how a topic gets
## onto your list.
##
## Topics that aren't the raws' -- a charge to answer, a job somebody's offering -- come from a
## provider: anything that says Talk.provide(itself) and has
##
##   topics_for(tags) -> Array            the topic ids it has for this person, [] for none
##   title_of(topic, tags) -> String      what the list calls one
##   answer(topic, tags) -> Variant       asked: the raw line ({id|words} keywords and all), or
##                                        {text, ...} with whatever else the panel should get back
##   is_new(topic, tags) -> bool          optional: lit on the list (else till it's asked)
##
## They go on the list after everything of the raws', in the order they were provided. Every cell
## starts with none (Hooks.reset).
##
## Past the person's own words, their trade's and their scene's, it's the sim's (game/social.gd, on
## the DialogueDirector): their guild's answer if they think well enough of you, the ward's talk if
## they're one to repeat it, and a brush-off by what they think of you and how you asked. The same
## takes the TELL ME ABOUT tree, a drink stood, the tone dial, and the journal. With no sim up
## (a check, a cell with no steel) it's the old order: common talk, then a shrug.

const START_TOPICS := ["the-bloodletter"]   # why you were sent: you step ashore knowing this much
## Not a topic: the ask somebody who teaches has for as long as you've a crafting book to put it in.
const LESSON := "lesson"
## Not a topic either: what you ask somebody who keeps a counter, and it opens their shelf.
const TRADE := "trade"
const ROOM := Lodging.ROOM   # a night upstairs, at the Gull's counter
## The root list's own, when the sim's talking (game/social.gd): the tree, a drink, the dial.
const ABOUT := "about"
const DRINK := Social.DRINK
const TONE := "tone"
const TREE := "tree:"   # + the director's index: one off the tree's list
## Which of his lines go with the first lesson, the second, the third: [teaching.offered, teaching.taken].
const LESSON_ROWS := [[1, 0], [0, 2], [2, 1]]
## Each answer raw and the pages laid over it, in order: the later page's row wins.
const PAGES_PERSON := ["dialogue/answers_person.json", "dialogue/answers_person_more.json",
	"dialogue/answers_person_short.json", "dialogue/answers_person_said.json"]
const PAGES_JOB := ["dialogue/answers_job.json", "dialogue/answers_job_more.json",
	"dialogue/answers_job_short.json", "dialogue/answers_job_said.json"]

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
var craft: Craft                 # handed what you're taught, if there is one (it needs the sim built)
var trade: Trade                 # the counters, if this cell's sim has them on it
var standing: Standing           # the guilds, if this cell's sim has them on it
var lodging: Lodging             # the Gull's rooms, if there's anybody to let them
var _guild_title: Dictionary = {}   # the guild topic on the list now -> what it's called
var _teach: Dictionary = {}      # "offered" / "taken" / "beyond" -> the priest's lines
var _turned_away := 0
var _provided: Dictionary = {}   # a provider's topic on the list now -> [provider, title]
var social: Social               # this cell's ledger and director, if it has one (it sets this)
var tree: Array = []             # the TELL ME ABOUT list that's up: [{i, kind, arg, label}], [] at the root
var _opened: Dictionary = {}     # what the director said opening on whoever's in front of you

static var _providers: Array = []


## Topics from somewhere other than the raws (see the top).
static func provide(p: Object) -> void:
	if not _providers.has(p):
		_providers.append(p)


static func unprovide(p: Object) -> void:
	_providers.erase(p)


static func forget_providers() -> void:
	_providers.clear()


static func raws() -> String:
	return home().path_join("../content/raws").simplify_path()


## The folder the game's in on disk. Run from the editor it's godot/; a build is the folder the
## exe's in, and the raws sit beside that, in ../content, the same as they do in the repo.
static func home() -> String:
	var res := ProjectSettings.globalize_path("res://")
	if res.is_empty() or OS.has_feature("template"):
		return OS.get_executable_path().get_base_dir()
	return res


## Which greeting row a page row goes over: the same person, call or job.
static func _greet_id(g: Dictionary) -> String:
	if g.has("person"):
		return "person/" + String(g["person"])
	if g.has("call"):
		return "call/" + String(g["call"])
	return "job/" + String(g.get("job", ""))


func _rows(file: String, key: String, optional := false) -> Array:
	var text := FileAccess.get_file_as_string(raws().path_join(file))
	if text.is_empty():
		if not optional:
			push_warning("talk: nothing at %s" % file)
		return []
	var data: Variant = JSON.parse_string(text)
	return data.get(key, []) if data is Dictionary else []


func load_all() -> void:
	for t in _rows("dialogue/topics.json", "topics"):
		topics[t["id"]] = t
		order.append(t["id"])
	# content/ only gets new files, so what's been rewritten since is in pages beside each: _more,
	# then _short (the 2026-12-13 pass on how much people say), then _said (the 2026-12-17 pass on
	# how they say it), each laid over what came before it. A topic's changed fields go over its row;
	# an answer by topic and who takes the old one's place.
	for file in ["dialogue/topics_more.json", "dialogue/topics_short.json", "dialogue/topics_said.json"]:
		for t: Dictionary in _rows(file, "topics", true):
			if topics.has(t["id"]):
				(topics[t["id"]] as Dictionary).merge(t, true)
			else:
				topics[t["id"]] = t
				order.append(t["id"])
	for file in PAGES_PERSON:
		for a in _rows(file, "answers", file != PAGES_PERSON[0]):
			_person["%s/%s" % [a["topic"], a["person"]]] = a["text"]
	for file in PAGES_JOB:
		for a in _rows(file, "answers", file != PAGES_JOB[0]):
			_job["%s/%s" % [a["topic"], a["job"]]] = a["text"]
	# A greeting's page row goes over the row for the same person, call or job field by field, and
	# its says over the old says topic by topic.
	var greets: Dictionary = {}
	for file in ["dialogue/greetings.json", "dialogue/greetings_short.json", "dialogue/greetings_said.json",
			"dialogue/greetings_keepers.json"]:
		for g: Dictionary in _rows(file, "greetings", file != "dialogue/greetings.json"):
			var id := _greet_id(g)
			if not greets.has(id):
				greets[id] = g.duplicate(true)
				continue
			var old: Dictionary = greets[id]
			var says: Dictionary = old.get("says", {}).duplicate()
			says.merge(g.get("says", {}), true)
			old.merge(g, true)
			if not says.is_empty():
				old["says"] = says
	for g: Dictionary in greets.values():
		if g.has("person"):
			_greet_person[g["person"]] = g
		elif g.has("call"):
			_greet_call[g["call"]] = g
			var says: Dictionary = g.get("says", {})
			for topic in says:
				_call["%s/%s" % [topic, g["call"]]] = says[topic]
		else:
			_greet_job[g["job"]] = g
	# A deflection's page row takes the place of the one with its attitude, tone and family.
	var shrugs: Dictionary = {}
	for file in ["dialogue/deflections.json", "dialogue/deflections_short.json", "dialogue/deflections_said.json"]:
		for d: Dictionary in _rows(file, "deflections", file != "dialogue/deflections.json"):
			var fam: String = d.get("family", d.get("job", ""))
			shrugs["%s/%s/%s" % [d.get("attitude", "neutral"), d.get("tone", "normal"), fam]] = d
	for d: Dictionary in shrugs.values():
		if d.get("attitude", "neutral") == "neutral" and d.get("tone", "normal") == "normal":
			var fam: String = d.get("family", d.get("job", ""))
			if not _shrug.has(fam):
				_shrug[fam] = []
			_shrug[fam].append(d["text"])
	for n in _rows("names/notables.json", "notables"):
		notables[n["id"]] = n
	for t in _rows("barks/flame_barks.json", "tables"):
		if String(t.get("key", "")).begins_with("teaching."):
			_teach[String(t["key"]).trim_prefix("teaching.")] = t.get("rows", [])
	for t in START_TOPICS:
		known[t] = ""


## What to call somebody: their name once it's yours to use, what they look like until then.
func name_of(tags: Dictionary) -> String:
	var who: String = tags.get("who", "")
	if notables.has(who) and (met.has(who) or tags.get("known", false)):
		return notables[who]["name"]
	return tags.get("call", "Stranger")


func title_of(topic: String) -> String:
	if _provided.has(topic):
		return String(_provided[topic][1])
	if topic == LESSON:
		return "Learn a crafting"
	if topic == TRADE:
		return "Trade"
	if topic == ROOM and lodging != null:
		return "%s (%dc)" % [lodging.ask, lodging.price]
	if topic == ABOUT:
		return "Tell me about..."
	if topic == DRINK:
		return "Buy them a drink (%dc)" % int(_opened.get("drink", 2))
	if topic == TONE:
		return "Tone: %s" % (_s().tone_name() if _s() != null else "Normal")
	if topic.begins_with(TREE):
		return _tree_title(topic)
	if _guild_title.has(topic):
		return _guild_title[topic]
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
	if _s() != null and _s().opened(tags):
		# their guild's, the ward's if they'll repeat it: the sim's, by what they think of you
		var r := _s().resolve(topic)
		return r["raw"] if int(r["tier"]) in [Social.Tier.FACTION, Social.Tier.GENERAL] else ""
	var t: Dictionary = topics.get(topic, {})
	if t.get("publicRumor", false) and t.has("general"):
		return t["general"]
	return ""


## The topics on your list this person has something to say about, newest knowledge last.
func topics_for(tags: Dictionary) -> Array:
	if not tree.is_empty():
		return tree.map(func(e: Dictionary) -> String: return TREE + str(e["i"]))
	var out: Array = []
	if trade != null and not trade.counter_of(tags).is_empty():
		out.append(TRADE)   # first, because it's what you came to a counter for
	if lodging != null and lodging.lets(tags):
		out.append(ROOM)
	for id in order:
		if known.has(id) and not _answer(tags, id).is_empty():
			out.append(id)
	if teaches(tags):
		out.append(LESSON)
	if standing != null:
		var g := standing.topic_for(tags)
		if not g.is_empty():
			_guild_title[g] = standing.title_of(g, tags)
			out.append(g)
	for p: Object in _providers:
		if not is_instance_valid(p):
			continue
		for topic: Variant in p.call("topics_for", tags):
			var id := String(topic)
			if id.is_empty() or out.has(id):
				continue
			_provided[id] = [p, String(p.call("title_of", id, tags))]
			out.append(id)
	if _s() != null and _s().opened(tags):
		if _opened.get("tree", false):
			out.append(ABOUT)
		if int(_opened.get("drink", -1)) >= 0:
			out.append(DRINK)
		out.append(TONE)
	return out


## Whether this one teaches you: a priest who teaches, and you on the rung of his guild that opens it
## (the Temple's Disciple, standing 10: the old build's 'teaching' unlock).
func teaches(tags: Dictionary) -> bool:
	if craft == null or not tags.get("teaches", false) or standing == null:
		return false
	return standing.unlocked(standing.faction_of(tags), "teaching")


func is_new(tags: Dictionary, topic: String) -> bool:
	if _provided.has(topic):
		var p: Object = _provided[topic][0]
		if is_instance_valid(p) and p.has_method("is_new"):
			return bool(p.call("is_new", topic, tags))
		return not asked.has("%s/%s" % [_key(tags), topic])
	if topic == LESSON:
		return craft != null and not craft.lessons().is_empty()
	if topic == TRADE or topic == ROOM or topic == DRINK or topic == TONE or topic.begins_with(TREE):
		return false
	if topic == ABOUT:
		return true
	if topic == Standing.JOIN or topic == Standing.RISE:
		return true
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
	tree = []
	_opened = _s().open(tags) if _s() != null else {}
	if not _opened.is_empty():
		_guild_deed(tags, Standing.Deed.SPOKE)
		# somebody who's no stranger to you any more says so: the director's greeting, by what they
		# think of you, the hour and how you're asking (greet.<family>.<attitude>.<band>)
		var theirs := _s().greeting()
		if int(_opened["attitude"]) != Social.Attitude.NEUTRAL and not theirs.is_empty():
			line = theirs
	return _heard(line, tags)


## The talk's over: the director lets go of them.
func bye(_tags: Dictionary = {}) -> void:
	tree = []
	_opened = {}
	if _s() != null:
		_s().close()


## This cell's ledger, if it's still about (Talk's carried through doors; a cell's Social isn't).
func _s() -> Social:
	return social if social != null and is_instance_valid(social) and social.sim != null else null


## The guild hears what you did to one of theirs (the director's recordDeed: one deed, both books).
func _guild_deed(tags: Dictionary, deed: int) -> void:
	if standing != null:
		var g := standing.faction_of(tags)
		if not g.is_empty():
			standing.deed(g, deed)


## How you heard them out, by the dial: politely, plainly, or flat (toneListenDeed).
func _listen_deed() -> int:
	var t := _s().tone() if _s() != null else Social.Tone.NORMAL
	return [Standing.Deed.SPOKE_POLITELY, Standing.Deed.LISTENED, Standing.Deed.SPOKE_BLUNTLY][clampi(t, 0, 2)]


func _tree_title(topic: String) -> String:
	var i := int(topic.trim_prefix(TREE))
	for e: Dictionary in tree:
		if int(e["i"]) != i:
			continue
		var label := String(e["label"])
		if int(e["kind"]) == Social.Kind.BACK:
			return "Back"
		var words := label.to_lower().split(" ")
		var sentence := int(e["kind"]) in [Social.Kind.CATEGORY, Social.Kind.PERSONAL, Social.Kind.WARD_TALK]
		for w in words.size():
			if w == 0 or (not sentence and not words[w] in ["of", "the", "and", "at", "a", "on", "in"]):
				words[w] = words[w].substr(0, 1).to_upper() + words[w].substr(1)
		return " ".join(words)
	return topic


## Something that happened rather than something said: dim, in italics, under whatever's above.
static func report(text: String) -> String:
	return "[i][color=#%s]%s[/color][/i]" % [TalkPanel.DIM.to_html(false), text]


## The root's own verbs and the tree: {text, learned}, and quiet when there's nothing to put down.
func _ask_sim(tags: Dictionary, topic: String) -> Dictionary:
	var s := _s()
	if topic == ABOUT:
		s.verb(Social.Kind.ASK)
		tree = s.tree()
		return {"text": "", "learned": [], "quiet": true}
	if topic == DRINK or topic == TONE:
		var r := s.verb(Social.Kind.DRINK if topic == DRINK else Social.Kind.TONE)
		if topic == DRINK and r["ok"]:
			_guild_deed(tags, Standing.Deed.BOUGHT_DRINK)
			Work.count("drinks")   # the Disciple's night pot counts them
		return {"text": report(String(r["line"])), "learned": [], "coin": r["coin"]}
	var r := s.pick(int(topic.trim_prefix(TREE)))
	tree = s.tree() if int(r["menu"]) != 0 else []
	if not r["ok"] or String(r["line"]).is_empty():
		return {"text": "", "learned": [], "quiet": true}   # a step in or out of the tree
	_guild_deed(tags, _listen_deed())   # the director's put it on their ledger already
	return _heard(String(r["line"]), tags)


## Ask about a topic. Returns {text, learned}; text is empty only if they have nothing at all.
func ask(tags: Dictionary, topic: String) -> Dictionary:
	if _provided.has(topic) and is_instance_valid(_provided[topic][0]):
		return _ask_provided(tags, topic)
	if topic == LESSON and teaches(tags):
		return _lesson(tags)
	if (topic == ROOM or topic == DRINK) and Nemesis.barred():
		return {"text": report(Nemesis.PUT_OUT), "learned": []}   # no bed and no cup till the door's forgotten you
	if topic == ROOM and lodging != null and lodging.lets(tags):
		return _heard(lodging.rent(trade), tags)
	if (topic == Standing.JOIN or topic == Standing.RISE) and standing != null:
		return _guild(tags, topic)
	if (topic == ABOUT or topic == DRINK or topic == TONE or topic.begins_with(TREE)) and _s() != null:
		return _ask_sim(tags, topic)
	asked["%s/%s" % [_key(tags), topic]] = true
	fresh.erase(topic)
	var line := _answer(tags, topic)
	var tier := _tier_of(tags, topic) if not line.is_empty() else Social.Tier.DEFLECTION
	if line.is_empty() and _s() != null and _s().opened(tags) and not tags.get("only", false):
		# nothing they'll tell you: how they turn you down goes by what they think of you and how
		# you asked (deflections.json, attitude by tone by trade)
		var r := _s().resolve(topic)
		if int(r["tier"]) == Social.Tier.DEFLECTION:
			line = r["raw"]
	if line.is_empty():
		var pool: Array = _shrug.get(tags.get("job", ""), _shrug.get("", ["I've nothing for you on that."]))
		line = pool[absi(hash(_key(tags) + topic)) % pool.size()]
	if _s() != null:
		if known.has(topic):   # heard of before the journal was keeping: it goes in as it was heard
			var from := String(known[topic])
			_s().note(topic, from if not from.is_empty() else "your own notes", not from.is_empty())
		_s().seen_topic(topic)
		if _s().opened(tags) and tier != Social.Tier.DEFLECTION:
			_s().record(tags, _listen_deed())   # heard out, and how
			_guild_deed(tags, _listen_deed())
		_s().log_ask(tags, name_of(tags), topic, tier, line)
	var got := _heard(line, tags)
	if book != null:
		book.asked(tags.get("who", ""), topic, self)
	return got


## Which tier an answer came from, for the journal: their own, their trade's (or their scene's), or
## common talk (the guild's and the ward's are the sim's own to say).
func _tier_of(tags: Dictionary, topic: String) -> int:
	if _person.has("%s/%s" % [topic, tags.get("who", "")]):
		return Social.Tier.PERSON
	if _call.has("%s/%s" % [topic, tags.get("call", "")]) or _job.has("%s/%s" % [topic, tags.get("job", "")]):
		return Social.Tier.JOB
	if _s() != null and _s().opened(tags):
		var r := _s().resolve(topic)
		if int(r["tier"]) in [Social.Tier.FACTION, Social.Tier.GENERAL]:
			return int(r["tier"])
	return Social.Tier.GENERAL


## A provider's topic: its answer, heard the way any line is (its keywords go on your list), with
## whatever else it handed back laid on top.
func _ask_provided(tags: Dictionary, topic: String) -> Dictionary:
	asked["%s/%s" % [_key(tags), topic]] = true
	var said: Variant = (_provided[topic][0] as Object).call("answer", topic, tags)
	var more: Dictionary = said if said is Dictionary else {"text": String(said)}
	var got := _heard(String(more.get("text", "")), tags)
	for k: Variant in more:
		if k != "text" and k != "learned":
			got[k] = more[k]
	return got


## A lesson: the next crafting off the shelf in the order the sim's priest hands them over, in his
## own words for it (barks/flame_barks.json), or his word that there's nothing more for you yet.
## Returns {text, learned, taught}; taught is the crafting's id, "" if he turned you away.
func _lesson(tags: Dictionary) -> Dictionary:
	var had := craft.known.size()
	var id := craft.learn()
	var got: Dictionary
	if id.is_empty():
		var no: Array = _teach.get("beyond", [])
		got = _heard(String(no[_turned_away % no.size()]) if not no.is_empty() else "Not yet.", tags)
		_turned_away += 1
	else:
		var pair: Array = LESSON_ROWS[had % LESSON_ROWS.size()]
		var sat: Array = _teach.get("offered", [])
		var took: Array = _teach.get("taken", [])
		var line := ""
		if sat.size() > pair[0] and took.size() > pair[1]:
			line = "%s %s" % [sat[pair[0]], took[pair[1]]]
		got = _heard(line, tags)
		# not his voice: what's in your hands now, and the key for it
		got["text"] = "%s%s[i][color=#%s]%s. %s[/color][/i]" % [got["text"], "" if line.is_empty() else "\n\n",
				TalkPanel.DIM.to_html(false), craft.name_of(id),
				"C opens it." if had == 0 else "X turns to it, C opens it."]
	got["taught"] = id
	return got


## Signing on with a guild, or asking to climb it: their words, and under them in the dim what
## happened ("YOU ARE A DISCIPLE OF THE TEMPLE OF THE FLAME.") or what's wanting.
func _guild(tags: Dictionary, topic: String) -> Dictionary:
	var said := standing.ask(topic, tags)
	var got := _heard(String(said["line"]), tags)
	got["text"] = "%s%s[i][color=#%s]%s[/color][/i]" % [got["text"], "" if String(said["line"]).is_empty() else "\n\n",
			TalkPanel.DIM.to_html(false), said["said"]]
	got["ranked"] = said["ok"]
	return got


## Words that are nobody's: what a thing you looked at shows you. `what` is how the book names it.
func seen(raw: String, what: String) -> Dictionary:
	return _take(raw, what, what, {})


func _heard(raw: String, tags: Dictionary) -> Dictionary:
	return _take(raw, name_of(tags), source_of(tags), tags)


## Turn a raw line into rich text with its keywords as links, and note what it taught you.
func _take(raw: String, from: String, from_book: String, tags: Dictionary = {}) -> Dictionary:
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
			if _s() != null:   # the journal: off whom, or off your own eyes
				if tags.is_empty():
					_s().note(id, from)
				else:
					_s().learn(id, tags, from)
			if book != null:
				book.hear(topics[id], from_book)
			out += "[url=%s]%s[/url]" % [id, words]
		else:
			out += words
		pos = close + 1
	return {"text": out, "learned": learned}


## What a save holds of this: what you've heard, what you haven't asked about yet, who you've
## asked what, and who you've met.
func keep() -> Dictionary:
	return {"known": known, "fresh": fresh, "asked": asked, "met": met, "turned": _turned_away}


func take(d: Dictionary) -> void:
	known = d.get("known", known)
	fresh = d.get("fresh", {})
	asked = d.get("asked", {})
	met = d.get("met", {})
	_turned_away = int(d.get("turned", 0))
