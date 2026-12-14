class_name Standing
extends RefCounted
## Where you stand with the ward's five guilds: the Watch, the Skyrunners, the Temple, the Merchant
## Row and the dockhands. The numbers live in the cell's sim (faction.hpp's FactionLedger, the same
## one the old build's tavern kept), and come through a door and into a save as the sim's own bytes.
##
## How it moves, same as the old build: anything you do to one of theirs, they hear about
## secondhand (a fair haggle warms them a little, a hard one cools them), and their rivals take half
## of it the other way. Every rung is earned, the first one included: so much standing with them and
## a level in the ladder's own skill off your sheet. You ask the guild's recruiter to sign on, and
## the same person to be made the next rung up. What a rung opens is by name: the Temple's first
## rung, Disciple, is what gets Father Maell teaching you.
##
## A new body's homeland starts some of the rows off already (the old build's character_build.cpp).

const FACTIONS := "factions/factions.json"
const RANKS := "factions/ranks.json"
const BARKS := ["barks/flame_barks.json", "barks/roof_barks.json"]
const QUESTS := "quests"

## social.hpp's Deed. Append-only over there, so these don't move.
enum Deed { SPOKE, BOUGHT_DRINK, PAID_ASKING, HAGGLED_FAIR, HAGGLED_HARD, LOWBALLED, WALKED_OUT, ROBBED,
		STRUCK, DREW_STEEL, LISTENED, SPOKE_POLITELY, SPOKE_BLUNTLY, SLEW }

## faction.hpp's LadderResult.
enum Ladder { GRANTED, NO_LADDER, ALREADY_THERE, NEEDS_STANDING, NEEDS_SKILL, NOT_A_MEMBER }
const REFUSED := ["GRANTED", "NO LADDER", "ALREADY THERE", "NEEDS STANDING", "NEEDS SKILL", "NOT A MEMBER"]

## Who speaks for which roll. The old tavern's roster had these by hand too (tavern.cpp's
## recruitsFor): Venn for the Merchant Row, Maell for the Temple, Finch for the Skyrunners, Cull for
## the Watch and Captain Wake for the dockhands. Sergeant Vess signs for the Watch here as well,
## since he's the Watch you can actually walk up to on the Tarwalk.
const RECRUITERS := {"venn": "merchants", "maell": "temple", "finch": "skyrunners", "cull": "watch",
		"vess": "watch", "wake": "dockhands"}

const JOIN := "guild.join"
const RISE := "guild.rise"

var sim: Object
var start: Dictionary = {}     # who stepped ashore (front.gd's sheet): origin, homeland
var sheet: Sheet               # for the ladder's skill, to say what's short
var _image: Array = []         # the sim's bytes for them, what goes through a door
var _order: Array = []         # faction ids, sorted, the sim's own index order
var _called: Dictionary = {}   # id -> "The Watch"
var _ladder: Dictionary = {}   # id -> {skill, ranks: [{title, standing, skillLevel, unlocks}]}
var _lines: Dictionary = {}    # "faction.temple.join" -> [rows], and the quest lines' barks
var _oath: Dictionary = {}     # recruiter's notable id -> their line's oath stage, plus "faction"
var _said := 0


func _init() -> void:
	for f: Variant in _rows(FACTIONS, "factions"):
		if f is Dictionary and (f as Dictionary).has("id"):
			_order.append(String(f["id"]))
			_called[String(f["id"])] = String(f.get("displayName", f["id"]))
	_order.sort()
	for l: Variant in _rows(RANKS, "ladders"):
		if l is Dictionary and (l as Dictionary).has("faction"):
			_ladder[String(l["faction"])] = l
	for file: String in BARKS:
		for t: Variant in _rows(file, "tables"):
			var key := String(t.get("key", "")) if t is Dictionary else ""
			if key.begins_with("faction.") or key.begins_with("quest."):
				_lines[key] = t.get("rows", [])
	# A guild with a written line signs you on with its first stage, the oath, the way the old build
	# did (dialogue.cpp's completeStage): the stage's standing first, then the rung it hands you.
	for f: String in DirAccess.get_files_at(Talk.raws().path_join(QUESTS)):
		if not f.ends_with(".json"):
			continue
		var doc: Variant = JSON.parse_string(FileAccess.get_file_as_string(Talk.raws().path_join(QUESTS).path_join(f)))
		if not doc is Dictionary or not (doc as Dictionary).get("stages") is Array:
			continue
		var stages: Array = doc["stages"]
		if stages.is_empty() or not stages[0] is Dictionary:
			continue
		var first: Dictionary = stages[0]
		if String(first.get("kind", "")) == "oath" and int(first.get("grantsRank", 0)) > 0:
			var oath := first.duplicate()
			oath["faction"] = String(doc.get("faction", ""))
			_oath[String(first.get("party", doc.get("giver", "")))] = oath


func _rows(file: String, key: String) -> Array:
	var doc: Variant = JSON.parse_string(FileAccess.get_file_as_string(Talk.raws().path_join(file)))
	return (doc as Dictionary).get(key, []) if doc is Dictionary else []


## Put your standings on this cell's sim: the ones you came in with, or a new body's.
## False if the sim hasn't the standing calls in it.
func bind(s: Object) -> bool:
	sim = s
	if sim == null or not sim.has_method("standings_load"):
		return false
	var dir := Sheet.content_dir().to_utf8_buffer()
	sim.call("standings_load", dir)
	if not _image.is_empty() and int(sim.call("standings_take", PackedByteArray(_image))) == 1:
		return true
	if String(start.get("origin", "hesk")) == "own":
		if sim.has_method("standing_seed"):
			# the homeland's trait and the past together, summed, each row written once
			var made := Making.new()
			var rows: Dictionary = made.sums(start, Making.land(String(start.get("homeland", ""))))["factions"]
			for id: String in rows:
				if int(rows[id]) != 0:
					sim.call("standing_seed", id.to_utf8_buffer(), int(rows[id]))
		else:
			sim.call("standings_seed", dir, String(start.get("homeland", "")).to_utf8_buffer())
	_image = Array(sim.call("standings_keep"))
	return true


func keep() -> Dictionary:
	if sim != null:
		_image = Array(sim.call("standings_keep"))
	return {"standings": _image.duplicate()}


func take(d: Dictionary) -> void:
	_image = d.get("standings", []) if d.get("standings") is Array else []
	if sim != null:
		bind(sim)


## Faction ids, in the order the sheet lists them.
func ids() -> Array:
	return _order


## "The Watch".
func name_of(id: String) -> String:
	return String(_called.get(id, id.capitalize()))


## The ladder's own skill ("linkcraft" for the Temple), "" for no ladder.
func skill_of(id: String) -> String:
	return String(_ladder.get(id, {}).get("skill", ""))


## {member, rank, title, standing, influence, next_title, next_standing, next_skill}; empty for no
## such guild. next_* are the rung above, or "" / -1 at the top.
func row(id: String) -> Dictionary:
	if sim == null:
		return {}
	var v: PackedInt32Array = sim.call("standing", id.to_utf8_buffer())
	if v.size() < 7:
		return {}
	var ranks: Array = _ladder.get(id, {}).get("ranks", [])
	var rank := v[2]
	return {"member": v[1] != 0, "rank": rank, "standing": v[3], "influence": v[4],
			"title": String(ranks[rank - 1].get("title", "")) if rank >= 1 and rank <= ranks.size() else "",
			"next_title": String(ranks[rank].get("title", "")) if rank < ranks.size() else "",
			"next_standing": v[5], "next_skill": v[6]}


func member(id: String) -> bool:
	return bool(row(id).get("member", false))


func standing(id: String) -> int:
	return int(row(id).get("standing", 0))


## Whether a rung you hold opens `token` ("teaching", "price", "bunk").
func unlocked(id: String, token: String) -> bool:
	return sim != null and int(sim.call("standing_unlocked", id.to_utf8_buffer(), token.to_utf8_buffer())) == 1


## The guild somebody belongs to, by the job the scene gives them ("trade" is the Merchant Row's,
## "clergy" the Temple's), out of the owner's factions.json. "" for nobody's.
func faction_of(tags: Dictionary) -> String:
	if sim == null:
		return ""
	var i := int(sim.call("faction_for_job", String(tags.get("job", "")).to_utf8_buffer()))
	return String(_order[i]) if i >= 0 and i < _order.size() else ""


## The roll this person can sign you onto, "" if they can't.
func recruits(tags: Dictionary) -> String:
	return String(RECRUITERS.get(String(tags.get("who", "")), ""))


## A thing done to one of theirs. Returns the standing after.
func deed(id: String, what: int) -> int:
	if sim == null or id.is_empty():
		return 0
	return int(sim.call("standing_deed", id.to_utf8_buffer(), what))


## Straight onto the row, the rivals taking half of it the other way. Returns the standing after.
func add(id: String, delta: int) -> int:
	if sim == null or id.is_empty():
		return 0
	return int(sim.call("standing_add", id.to_utf8_buffer(), delta))


## What a counter run by one of theirs moves its prices for you, in percent.
func price(id: String) -> int:
	if sim == null or id.is_empty():
		return 0
	return int(sim.call("standing_price", id.to_utf8_buffer()))


## The talk topic this person has on the guild, if any: JOIN off the roll, RISE on it with a rung
## left to climb. "" otherwise.
func topic_for(tags: Dictionary) -> String:
	var id := recruits(tags)
	if id.is_empty() or not _ladder.has(id):
		return ""
	var r := row(id)
	if r.is_empty():
		return ""
	if not r["member"]:
		return JOIN
	return RISE if not String(r["next_title"]).is_empty() else ""


## What the topic's called on the list: "Sign on: the Temple of the Flame", "Ask to be made Almsbearer".
func title_of(topic: String, tags: Dictionary) -> String:
	var id := recruits(tags)
	if topic == JOIN:
		var oath: Dictionary = _oath_of(tags)
		if not oath.is_empty():
			var said := String(oath.get("label", "")).to_lower()
			return said.left(1).to_upper() + said.substr(1)
		return "Sign on: %s" % name_of(id)
	return "Ask to be made %s" % String(row(id).get("next_title", ""))


## Ask to sign on, or to climb. Returns {ok, line, said}: line is theirs, out of the barks, and said
## is the plain word on what happened ("YOU ARE A DISCIPLE OF THE TEMPLE OF THE FLAME." or what's short).
func ask(topic: String, tags: Dictionary) -> Dictionary:
	var id := recruits(tags)
	if id.is_empty() or sim == null:
		return {"ok": false, "line": "", "said": ""}
	var oath: Dictionary = _oath_of(tags) if topic == JOIN else {}
	if not oath.is_empty():
		add(id, int(oath.get("standing", 0)))
	var before := row(id)
	var verdict := int(sim.call("standing_join" if topic == JOIN else "standing_advance", id.to_utf8_buffer()))
	var ok := verdict == Ladder.GRANTED
	var verb := "blocked"
	if ok:
		verb = "join" if topic == JOIN else "rank"
	var line := _line(id, verb)
	if ok and not oath.is_empty():
		var own: Array = _lines.get(String(oath.get("barkKey", "")), [])
		if not own.is_empty():
			line = String(own[0])
		Work.sworn(id)   # the line's oath is behind you: its next stage is on (game/work.gd)
	var said := ""
	if ok:
		said = "YOU ARE %s OF %s." % [_a(String(row(id)["title"])).to_upper(), name_of(id).to_upper()]
	else:
		said = _short(id, verdict, before)
	return {"ok": ok, "line": line, "said": said}


## This person's guild's oath, if their guild has a written line and it's theirs to give.
func _oath_of(tags: Dictionary) -> Dictionary:
	var oath: Dictionary = _oath.get(String(tags.get("who", "")), {})
	return oath if String(oath.get("faction", "")) == recruits(tags) else {}


func _a(title: String) -> String:
	return ("AN " if "AEIOU".contains(title.left(1).to_upper()) else "A ") + title


## What's wanting, in the ladder's own numbers.
func _short(id: String, verdict: int, r: Dictionary) -> String:
	match verdict:
		Ladder.NEEDS_STANDING:
			return "THEY WANT STANDING %d WITH %s. YOU HAVE %d." % [int(r["next_standing"]),
					name_of(id).to_upper(), int(r["standing"])]
		Ladder.NEEDS_SKILL:
			var skill := skill_of(id)
			var called := sheet.name_of(skill) if sheet != null else skill.capitalize()
			var have := sheet.level(skill) if sheet != null else 0
			return "THEY WANT %s %d. YOU HAVE %d." % [called.to_upper(), int(r["next_skill"]), have]
	return String(REFUSED[clampi(verdict, 0, REFUSED.size() - 1)]) + "."


func _line(id: String, verb: String) -> String:
	var rows: Array = _lines.get("faction.%s.%s" % [id, verb], _lines.get("faction." + verb, []))
	if rows.is_empty():
		return ""
	_said += 1
	return String(rows[(_said - 1) % rows.size()])
