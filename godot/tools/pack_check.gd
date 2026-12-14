extends SceneTree
## Does the pack work from the keys? No cell, no art: a fight's hand on a bare camera, the pack
## over the sim, and the keys a hand would press, sent through Godot's own input.
##
##     godot --headless --path godot --script res://tools/pack_check.gd
##
## Eats bread with half the blood gone, drinks an ale and gets its hold, puts the coat on and off,
## takes up the knife then the cudgel (the knife goes back in the pack, not on the floor), puts the
## cudgel down at your feet and picks it back up. Says "pack check: ok" or what was wrong, exit 1
## if anything was.

var wrong: PackedStringArray = []
var trade: Trade
var steel: Steel
var pack: PackPanel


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


## S down the list till the row is `id` (or W up, if it's above). False if it never comes.
func _to(id: String) -> bool:
	for n in 40:
		var r: Dictionary = pack._rows[pack._sel] if pack._sel >= 0 else {}
		if String(r.get("id", "")) == id and not r.has("slot"):
			return true
		await _key(KEY_S)
	return false


func _said() -> String:
	return pack._said.text


func _run() -> void:
	var world := Node3D.new()
	root.add_child(world)
	var player := CharacterBody3D.new()
	world.add_child(player)
	var cam := Camera3D.new()
	player.add_child(cam)
	steel = Steel.open(player, cam, func(_a: Variant = null) -> void: pass, "pack_check", "Pack check")
	if steel == null:
		print("pack check: no sim -- %s" % SimBridge.why)
		quit(1)
		return
	world.add_child(steel)
	trade = Trade.new()
	if not trade.bind(steel.sim):
		print("pack check: the sim has no pack in it")
		quit(1)
		return
	pack = PackPanel.new()
	pack.trade = trade
	pack.steel = steel
	pack.make_arm = func(id: String) -> Node3D:
		var n := Node3D.new()
		n.set_meta("made", {"plain": id})
		return n
	root.add_child(pack)
	await process_frame
	for id: String in ["bread", "ale", "coat", "knife", "cudgel"]:
		if not trade.give(id):
			wrong.append("couldn't put a %s in the pack" % id)

	pack.begin()
	await process_frame
	if not pack.open:
		wrong.append("the pack didn't open")

	# bread, half the blood gone: it mends, and says so the tavern's way
	steel.hp = steel.hp_max / 2
	var was := steel.hp
	if not await _to("bread"):
		wrong.append("no bread row")
	await _key(KEY_E)
	if steel.hp <= was or not _said().begins_with("ATE"):
		wrong.append("eating the bread left %d blood (was %d) and said %s" % [steel.hp, was, _said()])
	if trade.carried().any(func(c: Dictionary) -> bool: return c["id"] == "bread"):
		wrong.append("the bread's still in the pack after eating it")

	# ale: whatever it holds up, it's on the craft's running list after
	var wind_was := steel.wind.duplicate()
	pack._sel = -1
	if not await _to("ale"):
		wrong.append("no ale row")
	var ale := trade.info("ale")
	await _key(KEY_E)
	var holds := trade.use("ale", steel.hp, steel.hp_max)   # nothing left: one was all there was
	if holds["done"]:
		wrong.append("two ales out of one")
	if _said().is_empty():
		wrong.append("drinking the ale said nothing")
	if not String(ale["says"]).is_empty() and steel.wind == wind_was and steel.hp == was:
		wrong.append("the ale did nothing at all")

	# the coat on, then off again: the body row says so and the DR goes up and back
	pack._sel = -1
	if not await _to("coat"):
		wrong.append("no coat row")
	await _key(KEY_E)
	if String(trade.worn()[Trade.Slot.BODY]) != "coat" or not _said().ends_with("ON."):
		wrong.append("E on the coat: body is '%s', said %s" % [trade.worn()[Trade.Slot.BODY], _said()])

	# the knife into the hand, then the cudgel over it: the fight's hand follows the pack's
	pack._sel = -1
	if not await _to("knife"):
		wrong.append("no knife row")
	await _key(KEY_E)
	if steel.item != "knife" or steel.held() == null:
		wrong.append("E on the knife left '%s' in the fight's hand" % steel.item)
	pack._sel = -1
	if not await _to("cudgel"):
		wrong.append("no cudgel row")
	await _key(KEY_E)
	if steel.item != "cudgel" or String(trade.worn()[Trade.Slot.HAND]) != "cudgel":
		wrong.append("E on the cudgel left '%s' held and '%s' worn" % [steel.item, trade.worn()[Trade.Slot.HAND]])
	if not trade.carried().any(func(c: Dictionary) -> bool: return c["id"] == "knife"):
		wrong.append("the knife fell out of the pack when the cudgel came up")
	if not steel.lying.is_empty():
		wrong.append("something ended up on the floor swapping hands: %s" % [steel.lying])

	# the cudgel down at your feet: fists after, and it lies there as itself
	await _key(KEY_X)
	if steel.item != "" or steel.lying.size() != 1 or steel.lying[0]["item"] != "cudgel":
		wrong.append("X on the cudgel: hand '%s', floor %s, said %s" % [steel.item, steel.lying, _said()])
	if not _said().begins_with("DROPPED"):
		wrong.append("dropping the cudgel said %s" % _said())
	if trade.carried().any(func(c: Dictionary) -> bool: return c["id"] == "cudgel"):
		wrong.append("the cudgel's down and still in the pack")

	# shut it, and pick the cudgel up the way E on the floor does in a cell
	await _key(KEY_I)
	if pack.open:
		wrong.append("I didn't shut the pack")
	if trade.give("cudgel"):
		trade.wear("cudgel")
		steel.take(0, true)
	if steel.item != "cudgel" or not steel.lying.is_empty():
		wrong.append("picking the cudgel back up: hand '%s', floor %s" % [steel.item, steel.lying])
	_done()


func _done() -> void:
	if wrong.is_empty():
		print("pack check: ok")
		quit(0)
	else:
		for w in wrong:
			print("pack check: " + w)
		quit(1)
