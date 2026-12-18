extends SceneTree
## Does searching work from the keys? No cell, no art: the search page over the sim's pack, a body
## and a stash out of the raws, and the keys a hand would press, sent through Godot's own input.
##
##     godot --headless --path godot --script res://tools/search_check.gd
##
## Searches one of the Old Stone's knives (his coin, then his bandage, puts it back, takes it all),
## empties the pair's crate with R, finds a bouncer's boots but not the cudgel already on the floor
## by him, carries it all through a door, and finds the load says no when you're full. Says
## "search check: ok" or what was wrong, exit 1 if anything was.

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


func _has(trade: Trade, id: String) -> int:
	for c: Dictionary in trade.carried():
		if c["id"] == id:
			return int(c["count"])
	return 0


func _run() -> void:
	var sim := Bridge.open()
	if sim == null:
		print("search check: no sim -- %s" % Bridge.why)
		quit(1)
		return
	var trade := Trade.new()
	if not trade.bind(sim):
		print("search check: the sim has no pack in it")
		quit(1)
		return
	var search := Search.new()
	var panel := SearchPanel.new()
	panel.search = search
	panel.trade = trade
	root.add_child(panel)
	await process_frame
	var shut := [false]
	panel.closed.connect(func() -> void: shut[0] = true)

	# one of the Old Stone's knives: his knife's on the floor already, the raws give him coin and a bandage
	var knife := {"i": 3, "call": "A one-scar knife", "kind": "knife", "item": "knife"}
	var key := search.body("old_stone", knife)
	if search.coin(key) != 4 or search.rows(key).size() != 1 or search.rows(key)[0]["id"] != "bandage":
		wrong.append("the knife's body holds %dc and %s" % [search.coin(key), search.rows(key)])
	panel.begin(key, "A one-scar knife", true)
	await process_frame
	var purse := trade.coin
	await _key(KEY_E)   # the loose coin, top row
	if trade.coin != purse + 4 or search.coin(key) != 0:
		wrong.append("E on his coin left %dc in the purse (was %d) and %d on him" % [trade.coin, purse, search.coin(key)])
	await _key(KEY_E)   # the bandage, which is the top row now
	if _has(trade, "bandage") != 1 or not panel._said.text.begins_with("TAKEN - BANDAGE. 4 DRAMS."):
		wrong.append("E on his bandage: %d in the pack, said %s" % [_has(trade, "bandage"), panel._said.text])
	await _key(KEY_D)   # over to the pack
	var at := -1
	for i in (panel._rows[1] as Array).size():
		if panel._rows[1][i]["id"] == "bandage":
			at = i
	for n in at:
		await _key(KEY_S)
	await _key(KEY_E)   # put it back
	if _has(trade, "bandage") != 0 or search.rows(key).size() != 1 or not panel._said.text.begins_with("PUT BACK - BANDAGE."):
		wrong.append("putting the bandage back: %d in the pack, %s on him, said %s" % [_has(trade, "bandage"),
				search.rows(key), panel._said.text])
	await _key(KEY_A)
	await _key(KEY_R)   # all of it
	if not search.empty(key) or _has(trade, "bandage") != 1 or panel._said.text != "TAKEN - ALL OF IT. 1 THING.":
		wrong.append("R on the body: %s left, said %s" % [search.rows(key), panel._said.text])
	await _key(KEY_R)
	if panel._said.text != "NOTHING LEFT TO TAKE.":
		wrong.append("R on an empty body said %s" % panel._said.text)
	await _key(KEY_ESCAPE)
	if panel.open or not shut[0]:
		wrong.append("Esc didn't shut the search page")

	# the pair's crate in the Old Stone, emptied with one key
	var crates := search.stashes("old_stone")
	if crates.is_empty():
		wrong.append("the Old Stone has no stash in the raws")
	else:
		var box := search.stash("old_stone", crates[0])
		panel.begin(box, String(crates[0]["label"]), false)
		await process_frame
		await _key(KEY_R)
		if not search.empty(box) or _has(trade, "bread") != 1 or _has(trade, "ale") != 1:
			wrong.append("R on the crate: %s left in it, said %s" % [search.rows(box), panel._said.text])
		await _key(KEY_ESCAPE)

	# the Outfall's two: the Cut's sacks and the bedroll in the Holdout, everything in them a thing the pack knows
	var under := search.stashes("outfall")
	if under.size() != 2:
		wrong.append("the Outfall has %d stashes in the raws, not 2" % under.size())
	for rec: Dictionary in under:
		var had := {}
		for id: String in rec["items"]:
			had[id] = _has(trade, id)
		var hold := search.stash("outfall", rec)
		panel.begin(hold, String(rec["label"]), false)
		await process_frame
		await _key(KEY_R)
		if not search.empty(hold):
			wrong.append("R on %s: %s left in it, said %s" % [rec["name"], search.rows(hold), panel._said.text])
		for id: String in had:
			if _has(trade, id) != int(had[id]) + 1:
				wrong.append("%s: %s didn't go in the pack" % [rec["name"], id])
		await _key(KEY_ESCAPE)

	# a bouncer, by his job: the raws' kit is a cudgel and boots, and the cudgel fell out of his hand
	var bouncer := search.body("gilded_gull", {"i": 5, "call": "A big man", "kind": "", "item": "cudgel"}, "bouncer")
	if search.rows(bouncer).size() != 1 or search.rows(bouncer)[0]["id"] != "boots":
		wrong.append("the bouncer's body holds %s" % [search.rows(bouncer)])

	# through a door: a new Search takes it back as it was
	var after := Search.new()
	after.take_back(search.keep())
	if not after.empty(key) or after.rows(bouncer).size() != 1:
		wrong.append("through a door the knife's body holds %s and the bouncer's %s" % [after.rows(key), after.rows(bouncer)])

	# full up: rope till it won't go, bread into what's left, then the boots won't go either
	for n in 40:
		if not trade.give("rope"):
			break
	for n in 200:
		if not trade.give("bread"):
			break
	panel.begin(bouncer, "A big man", true)
	await process_frame
	await _key(KEY_E)
	if not panel._said.text.begins_with("TOO MUCH ON YOU ALREADY.") or search.rows(bouncer).size() != 1:
		wrong.append("E on the boots, full up: said %s, %s left" % [panel._said.text, search.rows(bouncer)])
	await _key(KEY_ESCAPE)
	# a cell off the short list of interiors carries its own boxes, and the raws' rows win over them
	var kit := Search.new()
	kit.add("sailmakers_loft", [{"name": "strongbox", "label": "The loft's strongbox", "pos": [0, 0, 0],
			"items": ["letter"], "coin": 14, "lock": "plain", "room": "sailmakers_loft"}])
	var mine: Array = kit.stashes("sailmakers_loft")
	if mine.size() != 1 or String(mine[0]["name"]) != "strongbox":
		wrong.append("a cell's own stash rows weren't taken: %s" % [mine])
	else:
		var k := kit.stash("sailmakers_loft", mine[0])
		if not kit.locked(k):
			wrong.append("the loft's strongbox came without its lock")
		if not bool(kit.holds[k].get("owned", false)):
			wrong.append("the loft's strongbox isn't anybody's")
	var before: int = kit.stashes("old_stone").size()
	kit.add("old_stone", [{"name": "x", "label": "X", "pos": [0, 0, 0]}])
	if before == 0 or kit.stashes("old_stone").size() != before:
		wrong.append("a cell's rows went over the raws' for old_stone (%d, then %d)" % [before, kit.stashes("old_stone").size()])
	_done()


func _done() -> void:
	if wrong.is_empty():
		print("search check: ok")
		quit(0)
	else:
		for w in wrong:
			print("search check: " + w)
		quit(1)
