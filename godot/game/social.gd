class_name Social
extends Node
## Who remembers you, and what they saw: the old build's social ledger (social.hpp), and the
## DialogueDirector that reads it (native/godot/gdext_talk.cpp), on this cell's sim.
##
## Everybody you've dealt with keeps a number on you: a drink stood moves it up, a hard haggle
## down, a hand in their coat a long way down. Seeing it done to somebody else moves it too, by
## less, and the ward as a whole hears a quarter of everything seen: that's your name about the
## place (WELL SPOKEN OF, A KNOWN QUANTITY, TROUBLE...). What they think of you is how they
## greet you, whether they'll tell you what their guild knows, what they charge you at a counter
## and how they see you off.
##
## The talk itself (game/talk.gd) asks through here for the deeper end of it: the TELL ME ABOUT
## tree, a drink, the tone dial, an answer by faction and attitude, and the journal.
##
## One per cell, made by attach() like Contraband: listens on Hooks.on.crime (whoever the act's
## doer put in Crimes.seers and Crimes.victim) and Hooks.on.struck, and keeps it all in the save's
## "social" part. For law and thievery:
##
##   Social.here.feels(tags)      {known, disposition, attitude, favours, injuries, talks, last}
##   Social.here.saw(tags)        [{act, day}]: the crimes they saw you at, oldest first
##   Social.here.witnesses(act)   the keys of everybody who saw you at that act
##   Social.reputation()          the ward's word on you, -100 (feared) to 100, 0 with no cell up
##   Social.here.ward_label()     how the ward puts it

const PART := "social"
const DRINK := "drink"   # Talk's topic for standing somebody one
## barks.hpp's Attitude and Tone, social.hpp's Deed (Standing.Deed's the same list).
enum Attitude { HOSTILE, COLD, NEUTRAL, WARM, FRIEND, KIN }
enum Tone { POLITE, NORMAL, BLUNT }
const ATTITUDES := ["hostile", "cold", "neutral", "warm", "friend", "kin"]
const TONES := ["Polite", "Normal", "Blunt"]
## TopicKind, the ones the talk plays.
enum Kind { PERSONAL = 0, WARD_TALK = 1, HISTORY = 2, QUEST = 3, MASTERY = 4, DRINK = 6, ASK = 22,
		CATEGORY = 23, LOCATION = 24, THING = 25, BACK = 26, TONE = 38 }
## What the tree shows of the director's list: the talk. Errands and quest stages it'd offer are
## the sim's boards, not this build's (the casebook and the boards have those).
const TREE_KINDS := [Kind.PERSONAL, Kind.WARD_TALK, Kind.HISTORY, Kind.QUEST, Kind.MASTERY, Kind.CATEGORY,
		Kind.LOCATION, Kind.THING, Kind.BACK]
## TopicAnswerTier.
enum Tier { NONE, PERSON, JOB, FACTION, GENERAL, DEFLECTION }
## The crimes somebody who saw them holds against you, as the deed it is to whoever saw it: a hand
## in a coat or a lid forced is a robbery seen, leaning a robbery too. The rest they only remember.
const SEEN_AS := {Crimes.Act.LIFT: Standing.Deed.ROBBED, Crimes.Act.BURGLE: Standing.Deed.ROBBED,
		Crimes.Act.EXTORT: Standing.Deed.ROBBED}

static var here: Social

var sim: Object
var people: Array = []     # the scene's, {node, tags, ...}
var cell := ""
var talk: Talk
var trade: Trade
var _scene: Node
var page: JournalPanel       # the journal's page, this cell's
var _seen: Dictionary = {}   # key -> [{act, day}]
var _open := ""              # the key of whoever's talking to you, "" for nobody
var _image := PackedByteArray()   # the sim's, kept for a door with no sim on the far side


## This cell's: on the scene's sim, after the counters and the guilds.
static func attach(scene: Node) -> Social:
	here = null
	var steel: Variant = scene.get("_steel")
	if steel == null or not (steel as Object).get("sim") is Object:
		return null
	var s := Social.new()
	s.name = "Social"
	s.people = scene.get("_people")
	s.cell = String(scene.get("_here")).get_file().get_basename()
	s.talk = scene.get("_talk")
	s.trade = scene.get("_trade")
	s._scene = scene
	if not s.bind((steel as Object).get("sim")):
		return null
	scene.add_child(s)
	s.open_cell()
	# and the journal's page, off the street's key or the casebook's page
	var page := JournalPanel.new()
	page.journal = Journal.new()
	page.journal.social = s
	page.journal.talk = s.talk
	page.journal.book = scene.get("_book")
	page.journal.letters = Letters.new()
	page.journal.letters.load_all()
	if page.journal.book != null:
		page.journal.book.looked.connect(page._on_looked)
	page.casebook = scene.get("_page")
	page.scene = scene
	scene.add_child(page)
	s.page = page
	return s


## The raws onto the sim. False if it hasn't the talk in it.
func bind(s: Object) -> bool:
	if s == null or not s.has_method("talk_load"):
		return false
	sim = s
	var n: PackedInt32Array = sim.call("talk_load", Sheet.content_dir().to_utf8_buffer())
	return n.size() >= 3 and n[0] > 0


func open_cell() -> void:
	here = self
	Saves.part(PART, keep, take)
	Hooks.on.crime.connect(_on_crime)
	Hooks.on.struck.connect(_on_struck)
	if talk != null:
		talk.social = self


func keep() -> Dictionary:
	if sim != null:
		_image = PackedByteArray(Array(sim.call("talk_keep")))
	return {"image": Marshalls.raw_to_base64(_image), "seen": _seen}


func take(d: Variant) -> void:
	if not d is Dictionary:
		return
	var image := Marshalls.base64_to_raw(String((d as Dictionary).get("image", "")))
	if not image.is_empty() and sim != null and int(sim.call("talk_take", image)) == 1:
		_image = image
	var seen: Variant = (d as Dictionary).get("seen", {})
	_seen = (seen as Dictionary).duplicate(true) if seen is Dictionary else {}


## Somebody's key: the notable's id, or the cell and their name in it (Ward's).
func key_of(tags: Dictionary) -> String:
	return Ward.key_of(cell, tags)


## Sim seconds: the day and the hour this cell's on.
func now() -> int:
	if _scene == null:
		return 0
	var run: Variant = _scene.get("_run")
	var day := int((run as Dictionary).get("day", 0)) if run is Dictionary else 0
	return day * 86400 + int(maxf(float(_scene.get("_hour")), 0.0) * 3600.0)


# ---------------------------------------------------------------- the ledger
## What they think of you. A body you've never dealt with's a clean slate: 0, NEUTRAL.
func feels(tags: Dictionary) -> Dictionary:
	return feels_key(key_of(tags))


func feels_key(key: String) -> Dictionary:
	var v: PackedInt32Array = sim.call("social_of", key.to_utf8_buffer()) if sim != null else PackedInt32Array()
	if v.size() < 7:
		return {"known": false, "disposition": 0, "attitude": Attitude.NEUTRAL, "favours": 0, "injuries": 0,
				"talks": 0, "last": -1}
	return {"known": v[0] == 1, "disposition": v[1], "attitude": v[2], "favours": v[3], "injuries": v[4],
			"talks": v[5], "last": v[6] if v[0] == 1 else -1}


func attitude_of(tags: Dictionary) -> int:
	return int(feels(tags)["attitude"])


## A deed done to them (Standing.Deed). Their disposition after.
func record(tags: Dictionary, deed: int) -> int:
	return record_key(key_of(tags), deed)


func record_key(key: String, deed: int) -> int:
	return int(sim.call("social_record", key.to_utf8_buffer(), deed)) if sim != null else 0


## A deed they saw done to somebody else. Their disposition after; the ward hears a quarter.
func witness(tags: Dictionary, deed: int) -> int:
	return int(sim.call("social_witness", key_of(tags).to_utf8_buffer(), deed)) if sim != null else 0


## The crimes they saw you at.
func saw(tags: Dictionary) -> Array:
	return (_seen.get(key_of(tags), []) as Array).duplicate(true)


## Everybody who saw you at an act (Crimes.Act), by key.
func witnesses(act: int) -> Array:
	var out: Array = []
	for k: String in _seen:
		for e: Dictionary in _seen[k]:
			if int(e["act"]) == act:
				out.append(k)
				break
	return out


## [reputation, the ward's attitude, deeds done, people who remember you].
func ward() -> PackedInt32Array:
	return sim.call("social_ward") if sim != null else PackedInt32Array([0, Attitude.NEUTRAL, 0, 0])


## The ward's word on you: -100 to 100. 0 when there's no cell up to have heard anything.
static func reputation() -> int:
	if here == null or not is_instance_valid(here) or here.sim == null:
		return 0
	return int(here.ward()[0])


func ward_label() -> String:
	return _said(5)


func _remember(key: String, act: int) -> void:
	if not _seen.has(key):
		_seen[key] = []
	(_seen[key] as Array).append({"act": act, "day": now() / 86400})


## An act on the ledger: whoever it was done to and whoever saw it remember, if it went down to
## you (a face that wasn't yours is who they'll remember instead).
func _on_crime(act: int, witnessed: bool, _heat: int) -> void:
	var crimes := Crimes.here
	if crimes == null or not witnessed:
		return
	var deed: int = SEEN_AS.get(act, -1)
	if crimes.victim >= 0 and crimes.victim < people.size():
		var tags: Dictionary = people[crimes.victim]["tags"]
		_remember(key_of(tags), act)
		if deed >= 0:
			record(tags, deed)
	for e: Variant in crimes.seers:
		var i := int(e)
		if i == crimes.victim or i < 0 or i >= people.size():
			continue
		var tags: Dictionary = people[i]["tags"]
		_remember(key_of(tags), act)
		if deed >= 0:
			witness(tags, deed)


## Steel on somebody: they don't forget it.
func _on_struck(target: Dictionary, _damage: int, _downed: bool) -> void:
	var i := int(target.get("i", -1))
	if i >= 0 and i < people.size():
		record(people[i]["tags"], Standing.Deed.STRUCK)


# ---------------------------------------------------------------- the talk
## Somebody's turned to you: the director opens on them. {} if it can't.
## {attitude, disposition, tree, drink, talks}: tree is whether TELL ME ABOUT has anything behind
## it, drink what it costs to stand them one (-1 not on offer).
func open(tags: Dictionary) -> Dictionary:
	if sim == null:
		return {}
	var coin := trade.coin if trade != null else 0
	var v: PackedInt32Array = sim.call("talk_open", key_of(tags).to_utf8_buffer(),
			String(tags.get("name", tags.get("call", ""))).to_utf8_buffer(),
			String(tags.get("who", "")).to_utf8_buffer(), String(tags.get("job", "")).to_utf8_buffer(),
			now() % 86400, coin)
	if v.size() < 5:
		_open = ""
		return {}
	_open = key_of(tags)
	return {"attitude": v[0], "disposition": v[1], "tree": v[2] == 1, "drink": v[3], "talks": v[4]}


func close() -> void:
	if sim != null:
		sim.call("talk_close")
	_open = ""


func opened(tags: Dictionary) -> bool:
	return not _open.is_empty() and _open == key_of(tags)


## What the director said: 0 the greeting, 1 its key, 2 the last pick, 3 the goodbye, 4 what's
## thrown after you walking off, 5 the ward's word on you, 6 the goodbye's key.
func _said(what: int) -> String:
	if sim == null:
		return ""
	var codes: PackedInt32Array = sim.call("talk_said", what)
	return PackedByteArray(Array(codes)).get_string_from_utf8()


func greeting() -> String:
	return _said(0)


func greeting_key() -> String:
	return _said(1)


func farewell(walked := false) -> String:
	return _said(4 if walked else 3)


func tone() -> int:
	return int(sim.call("talk_tone", -1)) if sim != null else Tone.NORMAL


func set_tone(t: int) -> int:
	return int(sim.call("talk_tone", t)) if sim != null else Tone.NORMAL


func tone_name() -> String:
	return TONES[clampi(tone(), 0, 2)]


func _reply(v: PackedInt32Array) -> Dictionary:
	if v.size() < 8:
		return {"ok": false, "kind": -1, "menu": 0, "line": "", "report": false, "coin": 0}
	if v[6] != 0 and trade != null:
		trade.coin = int(trade.sim.call("purse", 0)) if trade.sim != null else maxi(0, trade.coin + v[6])
	return {"ok": v[0] == 1, "kind": v[1], "menu": v[2], "before": v[3], "after": v[4], "attitude": v[5],
			"coin": v[6], "report": v[7] == 1, "line": _said(2)}


## One of the root list's own: TELL ME ABOUT (Kind.ASK), a drink (Kind.DRINK), the dial (Kind.TONE).
func verb(kind: int) -> Dictionary:
	if sim == null:
		return _reply(PackedInt32Array())
	return _reply(sim.call("talk_verb", kind))


## The tree's list that's up: [{i, kind, arg, label}], [] at the root.
func tree() -> Array:
	if sim == null:
		return []
	var text := PackedByteArray(Array(sim.call("talk_tree"))).get_string_from_utf8()
	var out: Array = []
	var i := 0
	for line: String in text.split("\n", false):
		var f := line.split("\t")
		if f.size() >= 3 and int(f[0]) in TREE_KINDS:
			out.append({"i": i, "kind": int(f[0]), "arg": f[1], "label": f[2]})
		i += 1
	return out


func pick(i: int) -> Dictionary:
	return _reply(sim.call("talk_pick", i)) if sim != null else _reply(PackedInt32Array())


## A keyword as the sim answers it for whoever's open, nothing moved: {tier, raw}.
func resolve(topic: String) -> Dictionary:
	if sim == null or _open.is_empty():
		return {"tier": Tier.NONE, "raw": ""}
	var v: PackedInt32Array = sim.call("talk_resolve", topic.to_utf8_buffer())
	if v.is_empty():
		return {"tier": Tier.NONE, "raw": ""}
	return {"tier": v[0], "raw": PackedByteArray(Array(v.slice(1))).get_string_from_utf8()}


# ---------------------------------------------------------------- the journal
## A topic learned off somebody. True if it's new to the journal.
func learn(topic: String, tags: Dictionary, from_name: String) -> bool:
	if sim == null:
		return false
	return int(sim.call("journal_learn", topic.to_utf8_buffer(), now(), key_of(tags).to_utf8_buffer() if not tags.is_empty() else PackedByteArray(),
			_plain(from_name).to_utf8_buffer(), 0)) == 1


## A topic learned off nobody in front of you: what you came ashore knowing, or saw for yourself
## (source 2, your own notes), or heard before the journal was keeping (source 0, said to you).
func note(topic: String, from_name: String, said := false) -> bool:
	if sim == null:
		return false
	return int(sim.call("journal_learn", topic.to_utf8_buffer(), now(), PackedByteArray(), _plain(from_name).to_utf8_buffer(),
			0 if said else 2)) == 1


func seen_topic(topic: String) -> void:
	if sim != null:
		sim.call("journal_seen", topic.to_utf8_buffer())


## One keyword ask, answered or turned down: the raw line, markers and all.
func log_ask(tags: Dictionary, who: String, topic: String, tier: int, raw: String) -> bool:
	if sim == null or tier <= Tier.NONE:
		return false
	var at := Vector3.ZERO
	if _scene != null:
		var p: Variant = _scene.get("_player")
		if p is Node3D:
			at = (p as Node3D).global_position
	return int(sim.call("journal_log", now(), key_of(tags).to_utf8_buffer(), _plain(who).to_utf8_buffer(),
			topic.to_utf8_buffer(), tier, _plain(raw).to_utf8_buffer(), int(at.x), int(at.z))) == 1


## The journal's index: {total, entries: [...]} (journal_index.hpp's JournalEntry, as JSON).
func index(filter: int, search: String) -> Dictionary:
	if sim == null:
		return {"total": 0, "entries": []}
	var text := PackedByteArray(Array(sim.call("journal_index", filter, _plain(search).to_utf8_buffer()))).get_string_from_utf8()
	var doc: Variant = JSON.parse_string(text)
	return doc if doc is Dictionary else {"total": 0, "entries": []}


## The journal keeps what the HUD's font can draw: plain ASCII, the odd mark folded.
static func _plain(s: String) -> String:
	var out := ""
	for c in s:
		var u := c.unicode_at(0)
		if u >= 32 and u < 127:
			out += c
		elif u == 0x2018 or u == 0x2019:
			out += "'"
		elif u == 0x201C or u == 0x201D:
			out += "\""
		elif u == 0x2013 or u == 0x2014:
			out += "-"
		elif u == 0x2026:
			out += "..."
		elif u in [0xE9, 0xE8, 0xEA]:
			out += "e"
		else:
			out += " "
	return out
