class_name Sheet
extends RefCounted
## Your skills. The levels live in the cell's sim (social.hpp's SkillTrack, the same one the
## tavern levels: you get better at a thing by doing it), and come through a door and into a save
## as the sim's own bytes. This is the GDScript end: start a new body's skills off who stepped
## ashore, read a skill, use one, and the order and names the raws give them.
##
## A new body: Hesk's skills are hesk.json's whole; somebody of your own gets their trade's
## Primary at 30, Major at 15 and Minor at 5 (or a calling of their own's seven at 20, 25 in what
## they lean to), with their homeland's leanings and their past on top (the old build's
## character_build.cpp, the same sim calls).

const FILE := "skills/skills.json"
const ATTRS := ["MGT", "AGI", "VIG", "WIT"]   # attributes.hpp's order: a skill's governing index

var sim: Object
var start: Dictionary = {}     # who stepped ashore (front.gd's sheet): origin, calling, homeland
var _image: Array = []         # the sim's bytes for them, what goes through a door
var _order: Array = []         # ids, the raws' order
var _name: Dictionary = {}     # id -> what the raws call it


func _init() -> void:
	var doc: Variant = JSON.parse_string(FileAccess.get_file_as_string(Talk.raws().path_join(FILE)))
	if doc is Dictionary:
		for r: Variant in (doc as Dictionary).get("skills", []):
			if r is Dictionary and r.has("id"):
				_order.append(String(r["id"]))
				_name[String(r["id"])] = String(r.get("displayName", r["id"]))


## The folder the sim reads the raws from: the one with raws/ in it.
static func content_dir() -> String:
	return Talk.raws().get_base_dir()


## Put your skills on this cell's sim: the ones you came in with, or a new body's.
## False if the sim hasn't the skill calls in it.
func bind(s: Object) -> bool:
	sim = s
	if sim == null or not sim.has_method("skills_load"):
		return false
	var dir := content_dir().to_utf8_buffer()
	if not _image.is_empty():
		sim.call("skills_load", dir)
		if int(sim.call("skills_take", PackedByteArray(_image))) == 1:
			return true
	var hesk := String(start.get("origin", "hesk")) != "own"
	var calling := "" if hesk else String(start.get("calling", ""))
	var mine := calling == Making.OWN
	sim.call("skills_start", dir, ("hesk" if hesk else "").to_utf8_buffer(),
			("" if mine else calling).to_utf8_buffer(),
			("" if hesk else String(start.get("homeland", ""))).to_utf8_buffer())
	if not hesk and sim.has_method("skills_add"):
		# a calling of your own: the seven you were taught at where they start, on top of the homeland's
		# leanings; then whatever your past put on any of them
		var made := Making.new()
		if mine:
			var own: Dictionary = start.get("own", {})
			for id: String in own.get("majors", []):
				sim.call("skills_add", id.to_utf8_buffer(), made.start_of(own, id))
		var past: Dictionary = Making.fold(made.past_effects(start.get("past", {})))["skills"]
		for id: String in past:
			sim.call("skills_add", id.to_utf8_buffer(), int(past[id]))
	_image = Array(sim.call("skills_keep"))
	return true


func keep() -> Dictionary:
	if sim != null:
		_image = Array(sim.call("skills_keep"))
	return {"skills": _image.duplicate()}


func take(d: Dictionary) -> void:
	_image = d.get("skills", []) if d.get("skills") is Array else []
	if sim != null:
		bind(sim)


func ids() -> Array:
	return _order


func name_of(id: String) -> String:
	return String(_name.get(id, id.capitalize()))


## {level, uses, need, governs ("MGT".."WIT" or "--")}, empty for no such skill.
func row(id: String) -> Dictionary:
	if sim == null:
		return {}
	var v: PackedInt32Array = sim.call("skill", id.to_utf8_buffer())
	if v.size() < 5:
		return {}
	return {"level": v[0], "uses": v[1], "need": v[2], "governs": ATTRS[v[3]] if v[3] >= 0 and v[3] < 4 else "--"}


func level(id: String) -> int:
	return int(row(id).get("level", 0))


## You did the thing: `effort` uses toward the next level. The line to say if that was the one
## that did it ("CRACKSMANSHIP RISES TO 6."), else "".
func use(id: String, effort: int = 1) -> String:
	if sim == null:
		return ""
	var v: PackedInt32Array = sim.call("skill_use", id.to_utf8_buffer(), effort)
	if v.size() < 4 or v[0] == 0:
		return ""
	return "%s RISES TO %d." % [name_of(id).to_upper(), v[1]]
