extends SceneTree
## Do the skills and the sheet work? No cell, no art: the sim's own SkillTrack through the bridge,
## the sheet page over it, and the keys a hand would press, sent through Godot's own input.
##
##     godot --headless --path godot --script res://tools/sheet_check.gd
##
## Hesk starts with hesk.json's skills to the point. A dockhand from Trojia starts with the
## trade's Primary at 30, Major at 15, Minor at 5 and the homeland's leanings on top. Working a
## skill raises it and says so. The skills go through a door as they were. The sheet's major
## skills are the six best, K shuts it, and the lock and the haggle read the sheet.
## Says "sheet check: ok" or what was wrong, exit 1 if anything was.

const Bridge := preload("res://game/sim_bridge.gd")

var wrong: PackedStringArray = []


func _init() -> void:
	_run.call_deferred()


func _key(code: Key) -> void:
	var ev := InputEventKey.new()
	ev.physical_keycode = code
	ev.keycode = code
	ev.pressed = true
	Input.parse_input_event(ev)
	await process_frame
	var up := ev.duplicate() as InputEventKey
	up.pressed = false
	Input.parse_input_event(up)
	await process_frame


func _want(sheet: Sheet, who: String, levels: Dictionary) -> void:
	for id: String in levels:
		if sheet.level(id) != int(levels[id]):
			wrong.append("%s's %s is %d, not %d" % [who, id, sheet.level(id), levels[id]])


func _run() -> void:
	var sim := Bridge.open()
	if sim == null:
		print("sheet check: no sim -- %s" % Bridge.why)
		quit(1)
		return

	# Hesk: hesk.json's sheet, Gabri's own build
	var hesk := Sheet.new()
	hesk.start = {"origin": "hesk"}
	if not hesk.bind(sim):
		print("sheet check: the sim has no skills in it")
		quit(1)
		return
	if hesk.ids().size() != 20:
		wrong.append("the raws give %d skills, not 20" % hesk.ids().size())
	_want(hesk, "Hesk", {"grit": 30, "bladework": 30, "harness": 30, "open_hand": 15, "kit_keeping": 15,
			"channeling": 15, "sidearms": 5, "shieldwall": 5, "cracksmanship": 0, "streetwise": 0})
	if hesk.row("bladework").get("governs", "") != "AGI":
		wrong.append("bladework is governed by %s" % hesk.row("bladework").get("governs", ""))

	# somebody of your own: a dockhand from Trojia
	var own := Sheet.new()
	own.start = {"origin": "own", "calling": "dockhand", "homeland": "trojian"}
	own.bind(sim)
	_want(own, "the dockhand", {"grit": 30, "kit_keeping": 30, "open_hand": 30, "heavy_arms": 15, "fieldcraft": 15,
			"shieldwall": 18, "lancework": 8, "streetwise": 5, "bladework": 0})

	# working at it: cracksmanship from nothing, a use at a time, till it rises
	var rose := ""
	var n := 0
	while rose.is_empty() and n < 50:
		rose = own.use("cracksmanship")
		n += 1
	if rose != "CRACKSMANSHIP RISES TO 1." or own.level("cracksmanship") != 1:
		wrong.append("%d uses of cracksmanship said %s, level %d" % [n, rose, own.level("cracksmanship")])
	own.use("cracksmanship")
	var uses := int(own.row("cracksmanship")["uses"])

	# through a door: the same sim starts over, and takes them back
	var kept := own.keep()
	var after := Sheet.new()
	after.start = {"origin": "hesk"}   # what you started as doesn't matter once you've got skills
	after.take(kept)
	after.bind(sim)
	if after.level("cracksmanship") != 1 or int(after.row("cracksmanship")["uses"]) != uses or after.level("grit") != 30 \
			or after.level("bladework") != 0:
		wrong.append("through a door: cracksmanship %d (%d uses), grit %d, bladework %d" % [after.level("cracksmanship"),
				int(after.row("cracksmanship")["uses"]), after.level("grit"), after.level("bladework")])

	# the haggle and the lock read it
	var trade := Trade.new()
	trade.bind(sim)
	trade.sheet = after
	if trade.haggle_skill() != 5:
		wrong.append("the haggle reads %d, not the dockhand's streetwise of 5" % trade.haggle_skill())

	# the sheet on the page
	var panel := SheetPanel.new()
	panel.sheet = after
	panel.trade = trade
	panel.who = {"name": "Tam", "might": 44, "agility": 40, "vigor": 46, "wit": 40}
	root.add_child(panel)
	await process_frame
	var shut := [false]
	panel.closed.connect(func() -> void: shut[0] = true)
	panel.begin()
	await process_frame
	var cols := panel.columns()
	var major: Array = []
	var at := -1
	for i in (cols[1] as Array).size():
		var r: Dictionary = cols[1][i]
		if r.get("head", "") == "MAJOR SKILLS":
			at = i
		elif at >= 0 and r.has("name") and major.size() < 6 and i <= at + 6:
			major.append(r["name"])
	if major.size() != 6 or not major.has("GRIT") or not major.has("SHIELDWALL") or major.has("STREETWISE"):
		wrong.append("the major skills read %s" % [major])
	var heads: Array = []
	for c: Array in cols:
		for r: Dictionary in c:
			if r.has("head"):
				heads.append(r["head"])
	for h: String in ["ATTRIBUTES", "MAJOR SKILLS", "MINOR SKILLS", "OTHER SKILLS", "STANDING", "THE WARD"]:
		if not heads.has(h):
			wrong.append("the sheet has no %s" % h)
	if panel._title.text != "TAM":
		wrong.append("the sheet's headed %s" % panel._title.text)
	await _key(KEY_K)
	if panel.open or not shut[0]:
		wrong.append("K didn't shut the sheet")

	# the lock: picking it works the skill
	var search := Search.new()
	search.holds["x/stash:box"] = {"items": [], "coin": 1, "lock": {"wards": 0, "open": false, "jammed": false}}
	trade.give("picks", 3)
	var lock := LockPanel.new()
	lock.search = search
	lock.trade = trade
	lock.sheet = after
	root.add_child(lock)
	await process_frame
	var before := int(after.row("cracksmanship")["uses"])
	var lvl := after.level("cracksmanship")
	lock.begin("x/stash:box", "A box")
	await process_frame
	await _key(KEY_E)
	if int(after.row("cracksmanship")["uses"]) == before and after.level("cracksmanship") == lvl:
		wrong.append("a probe didn't work cracksmanship")
	await _key(KEY_ESCAPE)
	_done()


func _done() -> void:
	if wrong.is_empty():
		print("sheet check: ok")
		quit(0)
	else:
		for w in wrong:
			print("sheet check: " + w)
		quit(1)
