class_name Making
extends RefCounted
## Somebody of your own, past the name and the homeland: man or woman, what you were born under,
## the homeland's trait and the thing it lets you do, a calling of your own if none of the trades
## fit, and your past if you care to answer for it. The raws are the old build's (chargen/), the
## arithmetic is chargen_origin.hpp's, and this is the GDScript end of it: what the pages offer,
## and what a finished sheet comes to.
##
## The sheet (front.gd's) carries the picks, not the sums: sex, omen, the calling of your own as
## {axis, favoured, majors}, and the past as question id -> which answer. Anything that wants a
## number off it folds it here, so a save keeps what you chose and the arithmetic stays in one place.

const OWN := "own"                # the trade id for a calling of your own
const MAJORS := 7                 # chargen_origin.hpp's kCustomMajorCount
const FAVOURED := 2               # kCustomFavouredCount
const MAJOR_START := 20           # kCustomMajorStart
const REGISTER_BONUS := 5         # kCustomRegisterBonus
const FAVOURED_BONUS := 12        # kCustomFavouredBonus
const ATTRS := [["MGT", "Might"], ["AGI", "Agility"], ["VIG", "Vigor"], ["WIT", "Wit"]]
const SEXES := [{"id": "man", "name": "Man"}, {"id": "woman", "name": "Woman"}]

## Each homeland's trait does something too, once a day like the omens, on top of what it already
## gave you. [what it's called, what it does, what you hear when it goes].
const VERBS := {
	"trojian": ["SHIELD DRILL", "Once a day, the first blow that would land on you, you take on your guard.",
			"THE DRILL HOLDS."],
	"mercian": ["A STEADY DRAW", "Once a day, your first blow on somebody who hasn't marked you lands twice as hard.",
			"THE DRAW. CLEAN."],
	"reman": ["A SMALL MACHINE", "Once a day, the pick that would snap in a lock holds.",
			"THE PICK HOLDS."],
	"frandian": ["BLOOD UP", "Once a day, when a blow takes you under half, the next one you land counts double.",
			"BLOOD UP."],
}

var omens: Array = []             # omens.json's, in order
var past: Array = []              # biography.json's twelve questions
var axes: Array = []              # [{code, name, meaning, skills}] -- the quiz's three, the registers' skills
var skills: Array = []            # [{id, name}] that a calling of your own can be taught: all but the Flame
var _skill_name: Dictionary = {}
var _faction_name: Dictionary = {}


func _init() -> void:
	omens = _json("chargen/omens.json").get("omens", [])
	past = _json("chargen/biography.json").get("questions", [])
	var names := {}
	for a: Dictionary in _json("chargen/questions.json").get("axes", []):
		names[String(a.get("code", ""))] = String(a.get("name", ""))
	for r: Dictionary in _json("chargen/specialisations.json").get("registers", []):
		var code := String(r.get("axis", ""))
		axes.append({"code": code, "name": String(names.get(code, code)), "meaning": String(r.get("meaning", "")),
				"skills": Array(r.get("skills", []))})
	for s: Dictionary in _json("skills/skills.json").get("skills", []):
		_skill_name[String(s["id"])] = String(s.get("displayName", s["id"]))
		if String(s["id"]) != "the_flame":
			skills.append({"id": String(s["id"]), "name": String(s.get("displayName", s["id"]))})
	for f: Dictionary in _json("factions/factions.json").get("factions", []):
		_faction_name[String(f["id"])] = String(f.get("displayName", f["id"]))


static func _json(rel: String) -> Dictionary:
	var file := Talk.raws().path_join(rel)
	if not FileAccess.file_exists(file):
		return {}
	var got: Variant = JSON.parse_string(FileAccess.get_file_as_string(file))
	return got if got is Dictionary else {}


# ---------------------------------------------------------------- he and she
## How the world speaks of who stepped ashore. Hesk's a man.
static func he(sheet: Dictionary) -> String:
	return "she" if String(sheet.get("sex", "man")) == "woman" else "he"


static func him(sheet: Dictionary) -> String:
	return "her" if String(sheet.get("sex", "man")) == "woman" else "him"


static func his(sheet: Dictionary) -> String:
	return "her" if String(sheet.get("sex", "man")) == "woman" else "his"


## The one word for what they are: a man, a woman.
static func sort_of(sheet: Dictionary) -> String:
	return "woman" if String(sheet.get("sex", "man")) == "woman" else "man"


# ---------------------------------------------------------------- the omen
func omen(id: String) -> Dictionary:
	for o: Dictionary in omens:
		if String(o.get("id", "")) == id:
			return o
	return {}


# ---------------------------------------------------------------- a calling of your own
func axis(code: String) -> Dictionary:
	for a: Dictionary in axes:
		if a["code"] == code:
			return a
	return {}


func axis_of(skill: String) -> String:
	for a: Dictionary in axes:
		if (a["skills"] as Array).has(skill):
			return String(a["code"])
	return ""


func skill_name(id: String) -> String:
	return String(_skill_name.get(id, id.capitalize()))


## What's still wanting, the order the page asks it: "" when it's whole.
static func wanting(own: Dictionary) -> String:
	if String(own.get("axis", "")).is_empty():
		return "Pick what you lean to."
	var fav: Array = own.get("favoured", [])
	if fav.size() < FAVOURED:
		return "Pick %d you're strong in. %d to go." % [FAVOURED, FAVOURED - fav.size()]
	var majors: Array = own.get("majors", [])
	if majors.size() < MAJORS:
		return "Pick %d you were taught. %d to go." % [MAJORS, MAJORS - majors.size()]
	return ""


## Strong in: on, or off. False if it's a third.
static func favour(own: Dictionary, attr: String) -> bool:
	var fav: Array = own.get("favoured", [])
	if fav.has(attr):
		fav.erase(attr)
	elif fav.size() >= FAVOURED:
		return false
	else:
		fav.append(attr)
	own["favoured"] = fav
	return true


## Taught: on, or off. False if it's an eighth.
static func teach(own: Dictionary, skill: String) -> bool:
	var majors: Array = own.get("majors", [])
	if majors.has(skill):
		majors.erase(skill)
	elif majors.size() >= MAJORS or skill == "the_flame":
		return false
	else:
		majors.append(skill)
	own["majors"] = majors
	return true


## Where a skill starts on a calling of your own: 0 if it isn't one you were taught, and more
## inside what you lean to.
func start_of(own: Dictionary, skill: String) -> int:
	if not (own.get("majors", []) as Array).has(skill):
		return 0
	return MAJOR_START + (REGISTER_BONUS if axis_of(skill) == String(own.get("axis", "")) else 0)


## What a calling of your own puts on the four numbers: twelve on each you're strong in.
static func own_adds(own: Dictionary) -> Dictionary:
	var out := {}
	for a: String in own.get("favoured", []):
		out[a] = FAVOURED_BONUS
	return out


# ---------------------------------------------------------------- the past
## The effects of the answers given, in the questions' order. A question not answered gives nothing.
func past_effects(answers: Dictionary) -> Array:
	var out: Array = []
	for q: Dictionary in past:
		var id := String(q.get("id", ""))
		if not answers.has(id):
			continue
		var given: Array = q.get("answers", [])
		var k := int(answers[id])
		if k >= 0 and k < given.size():
			out.append_array((given[k] as Dictionary).get("effects", []))
	return out


## A homeland by its id: its leanings, its trait. {} for none.
static func land(id: String) -> Dictionary:
	if id.is_empty():
		return {}
	var dir := Talk.raws().path_join("chargen/homelands")
	for f: String in DirAccess.get_files_at(dir):
		if f.ends_with(".json"):
			var it := _json("chargen/homelands".path_join(f))
			if String(it.get("id", "")) == id:
				return it
	return {}


## What a homeland's trait does on the sheet, as effects (the same vocabulary as the past's).
static func trait_effects(land: Dictionary) -> Array:
	return ((land.get("trait", {}) as Dictionary).get("effects", []) as Array).duplicate()


## Everything a list of effects comes to, summed: {skills, coin, heat, hp, factions, people}.
static func fold(effects: Array) -> Dictionary:
	var out := {"skills": {}, "coin": 0, "heat": 0, "hp": 0, "factions": {}, "people": {}}
	for e: Dictionary in effects:
		var amount := int(e.get("amount", 0))
		var target := String(e.get("target", ""))
		match String(e.get("kind", "")):
			"skillDelta":
				out["skills"][target] = int(out["skills"].get(target, 0)) + amount
			"coinDelta":
				out["coin"] = int(out["coin"]) + amount
			"heat":
				out["heat"] = int(out["heat"]) + amount
			"hpMax":
				out["hp"] = int(out["hp"]) + amount
			"factionStanding":
				out["factions"][target] = int(out["factions"].get(target, 0)) + amount
			"actorDisposition":
				out["people"][target] = int(out["people"].get(target, 0)) + amount
	return out


## What a new body of your own comes to past the four numbers and the trade: the homeland's trait
## and the past together. Hesk's and an old save's come to nothing.
func sums(sheet: Dictionary, land: Dictionary) -> Dictionary:
	if String(sheet.get("origin", "")) != "own":
		return fold([])
	var all: Array = trait_effects(land)
	all.append_array(past_effects(sheet.get("past", {})))
	return fold(all)


## One answer's effects, said short: "Linkcraft +4, 5 coin, the Temple warmer".
func said(effects: Array) -> String:
	var parts: Array = []
	var f := fold(effects)
	for id: String in f["skills"]:
		parts.append("%s %+d" % [skill_name(id), int(f["skills"][id])])
	if int(f["coin"]) != 0:
		parts.append("%+d coin" % int(f["coin"]))
	if int(f["hp"]) != 0:
		parts.append("%+d health" % int(f["hp"]))
	if int(f["heat"]) != 0:
		parts.append("the Watch knows your face")
	for id: String in f["factions"]:
		var v := int(f["factions"][id])
		parts.append("%s %s" % [_faction_name.get(id, id.capitalize()), "warmer" if v > 0 else "cooler"])
	for id: String in f["people"]:
		parts.append("%s %s" % [id.capitalize(), "remembers you kindly" if int(f["people"][id]) > 0 else "has it in for you"])
	return ", ".join(parts)
