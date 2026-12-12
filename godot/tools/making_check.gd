extends SceneTree
## Does making somebody of your own work? No cell, no art: the pages, what they let you pick, and
## what the sheet they hand over comes to on the sim.
##
##     godot --headless --path godot --script res://tools/making_check.gd
##
## A woman from Trojia, born under the eclipse, with a calling of her own (the Hand, strong in
## agility and wit, seven of the Hand's skills) and one thing said of her past: the Mission taught
## her letters. Her numbers, her skills and where she stands with the guilds should all come out
## the way chargen_origin.hpp and character_build.cpp make them.
## Says "making check: ok" or what was wrong, exit 1 if anything was.

const Bridge := preload("res://game/sim_bridge.gd")
const HAND := ["grit", "kit_keeping", "open_hand", "heavy_arms", "shieldwall", "harness", "lancework"]

var wrong: PackedStringArray = []
var _chose: Array = []


func _init() -> void:
	_run.call_deferred()


func _run() -> void:
	var made := Making.new()

	# the raws: three omens, twelve questions, three leanings that share out every skill but the Flame
	if made.omens.size() != 3 or made.past.size() != 12 or made.axes.size() != 3 or made.skills.size() != 19:
		wrong.append("the raws give %d omens, %d questions, %d leanings, %d skills" % [made.omens.size(),
				made.past.size(), made.axes.size(), made.skills.size()])
	var shared := 0
	for a: Dictionary in made.axes:
		shared += (a["skills"] as Array).size()
	if shared != 19 or made.axis_of("grit") != "A" or made.axis_of("linkcraft") != "C" or made.axis_of("the_flame") != "":
		wrong.append("the leanings share out %d skills, grit under %s" % [shared, made.axis_of("grit")])
	if Making.he({"sex": "woman"}) != "she" or Making.his({}) != "his" or Making.him({"sex": "woman"}) != "her":
		wrong.append("he and she are off")
	if Making.VERBS.size() != 4:
		wrong.append("%d homelands have a thing they do" % Making.VERBS.size())

	# a calling of your own: two strong, seven taught, no more of either
	var own := {"axis": "", "favoured": [], "majors": []}
	if Making.wanting(own) != "Pick what you lean to.":
		wrong.append("an empty calling wants: %s" % Making.wanting(own))
	own["axis"] = "A"
	Making.favour(own, "AGI")
	Making.favour(own, "WIT")
	if Making.favour(own, "MGT") or own["favoured"] != ["AGI", "WIT"]:
		wrong.append("a third strong one went on: %s" % [own["favoured"]])
	for id: String in HAND:
		Making.teach(own, id)
	if Making.teach(own, "bladework") or Making.teach(own, "the_flame") or (own["majors"] as Array).size() != 7:
		wrong.append("an eighth went on: %s" % [own["majors"]])
	if not Making.wanting(own).is_empty():
		wrong.append("a whole calling still wants: %s" % Making.wanting(own))
	Making.teach(own, "lancework")   # off, and on again
	Making.teach(own, "lancework")
	if made.start_of(own, "grit") != 25 or made.start_of(own, "linkcraft") != 0:
		wrong.append("grit starts at %d, linkcraft %d" % [made.start_of(own, "grit"), made.start_of(own, "linkcraft")])
	if Making.own_adds(own) != {"AGI": 12, "WIT": 12}:
		wrong.append("strong in two puts on %s" % [Making.own_adds(own)])

	# the past and the homeland's trait, summed
	var trojia := Making.land("trojian")
	var sums := made.sums({"origin": "own", "past": {"B1": 1}}, trojia)
	if int(sums["factions"].get("watch", 0)) != 5 or int(sums["factions"].get("temple", 0)) != 4 \
			or int(sums["factions"].get("merchants", 0)) != -2 or int(sums["skills"].get("linkcraft", 0)) != 4:
		wrong.append("a Trojian the Mission taught comes to %s" % [sums])
	if made.sums({"origin": "hesk", "past": {"B1": 1}}, trojia)["factions"] != {}:
		wrong.append("Hesk got somebody else's past")
	if made.said(made.past[0]["answers"][0]["effects"]).is_empty():
		wrong.append("an answer says nothing of what it does")
	if int(made.sums({"origin": "own"}, Making.land("frandian"))["hp"]) != 4:
		wrong.append("a Frandian isn't harder to put down")

	# the pages
	var front := Front.new()
	root.add_child(front)
	front.chose.connect(func(what: String, arg: Variant) -> void: _chose.append([what, arg]))
	front.open_title("new")
	if not front.point("hesk") or not front.point("own"):
		wrong.append("who steps ashore has no Hesk or no somebody of your own")
	front.press()
	if front.page() != "make":
		wrong.append("somebody of your own opened %s" % front.page())
	for row in ["name", "sex", "homeland", "omen", "calling", "past", "begin"]:
		if not front.point(row):
			wrong.append("the making page has no %s" % row)
	front.set_row("name", "Ada")
	if not front.set_row("sex", "woman") or not front.set_row("omen", "eclipse") or not front.set_row("homeland", "trojian") \
			or not front.set_row("calling", "own"):
		wrong.append("the making page wouldn't take a woman, the eclipse, Trojia or a calling of her own")
	front.point("begin")
	front.press()
	if not _chose.is_empty() or front.page() != "make":
		wrong.append("stepped ashore with a calling not set up: %s" % [_chose])
	front.point("calling")
	front.press()
	if front.page() != "own":
		wrong.append("E on a calling of your own opened %s" % front.page())
	front.point("axis")
	front.press()   # nothing picked: the first
	for a: String in ["fav-AGI", "fav-WIT", "fav-MGT"]:
		front.point(a)
		front.press()
	front.point("taught-A")
	front.press()
	if front.page() != "taught":
		wrong.append("the Hand's skills opened %s" % front.page())
	for id: String in HAND + ["bladework"]:
		if not front.point("major-" + id):
			wrong.append("the Hand's page has no %s" % id)
		front.press()
	front.back()
	front.back()
	front.point("past")
	front.press()
	front.point("q-B1")
	front.press()
	if front.page() != "question" or not front.point("a-1"):
		wrong.append("the first question opened %s" % front.page())
	front.press()
	if front.page() != "past":
		wrong.append("an answer went back to %s" % front.page())
	front.point("q-B2")   # said, and then unsaid
	front.press()
	front.point("a-0")
	front.press()
	front.point("q-B2")
	front.press()
	front.point("unsay")
	front.press()
	front.back()
	front.point("begin")
	front.press()
	if _chose.size() != 1 or _chose[0][0] != "new":
		wrong.append("stepping ashore sent %s" % [_chose])
		_done()
		return
	var sheet: Dictionary = _chose[0][1]
	if sheet.get("sex") != "woman" or sheet.get("omen") != "eclipse" or sheet.get("homeland") != "trojian" \
			or sheet.get("calling") != Making.OWN or sheet.get("past") != {"B1": 1}:
		wrong.append("the sheet came out %s" % [sheet])
	if (sheet.get("own", {}) as Dictionary).get("favoured") != ["AGI", "WIT"] \
			or ((sheet.get("own", {}) as Dictionary).get("majors", []) as Array).size() != 7:
		wrong.append("her calling came out %s" % [sheet.get("own")])
	if int(sheet["agility"]) != 52 or int(sheet["wit"]) != 52 or int(sheet["vigor"]) != 42 or int(sheet["might"]) != 41:
		wrong.append("her numbers are %s" % [sheet])

	# what it comes to on the sim
	var sim := Bridge.open()
	if sim == null:
		print("making check: no sim -- %s" % Bridge.why)
	else:
		var skills := Sheet.new()
		skills.start = sheet
		if not skills.bind(sim):
			wrong.append("the sim has no skills in it")
		elif skills.level("grit") != 25 or skills.level("shieldwall") != 28 or skills.level("linkcraft") != 4 \
				or skills.level("channeling") != 2 or skills.level("bladework") != 0:
			wrong.append("her skills: grit %d, shieldwall %d, linkcraft %d, channeling %d, bladework %d" % [
					skills.level("grit"), skills.level("shieldwall"), skills.level("linkcraft"),
					skills.level("channeling"), skills.level("bladework")])
		var standing := Standing.new()
		standing.start = sheet
		standing.sheet = skills
		if not standing.bind(sim):
			wrong.append("the sim has no standings in it")
		elif standing.standing("watch") != 5 or standing.standing("temple") != 4 or standing.standing("skyrunners") != -2:
			wrong.append("she stands %d with the Watch, %d with the Temple, %d with the Skyrunners" % [
					standing.standing("watch"), standing.standing("temple"), standing.standing("skyrunners")])
	_done()


func _done() -> void:
	if wrong.is_empty():
		print("making check: ok")
		quit(0)
	else:
		for w in wrong:
			print("making check: ", w)
		quit(1)
