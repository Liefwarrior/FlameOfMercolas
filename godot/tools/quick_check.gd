extends SceneTree
## Does the quick bar work? No cell, no art: the bar's own sums, a crafting going on it the moment
## it's taught, things going on and off it from the pack page's number keys, what picking each
## slot does, the bar going into a save and back, and the strip coming up and going.
##
##     godot --headless --path godot --script res://tools/quick_check.gd
##
## Says "quick check: ok" or what was wrong, exit 1 if anything was.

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


func _on(id: String) -> void:
	for i in pack._rows.size():
		var r: Dictionary = pack._rows[i]
		if String(r.get("id", "")) == id and not r.has("slot"):
			pack._sel = i
			return
	wrong.append("no %s row in the pack" % id)


func _run() -> void:
	# the bar's own sums
	if Quick.digit(0) != "1" or Quick.digit(8) != "9" or Quick.digit(9) != "0":
		wrong.append("the slots sit on %s, %s, %s" % [Quick.digit(0), Quick.digit(8), Quick.digit(9)])
	if Quick.slot_of(KEY_1) != 0 or Quick.slot_of(KEY_0) != 9 or Quick.slot_of(KEY_Q) != -1:
		wrong.append("the number row reads %d, %d, %d" % [Quick.slot_of(KEY_1), Quick.slot_of(KEY_0), Quick.slot_of(KEY_Q)])
	var q := Quick.new()
	if q.fill("craft:a") != 0 or q.fill("craft:b") != 1 or q.fill("craft:a") != 0:
		wrong.append("filling puts things at %s" % [q.slots])
	if not q.bind(5, "craft:a") or q.slots[0] != "" or q.slots[5] != "craft:a":
		wrong.append("moving a thing along the bar leaves %s" % [q.slots])
	if q.bind(5, "craft:a") or q.slots[5] != "":
		wrong.append("the same number twice doesn't take it off")
	q.sel = 9
	if q.step(1) != 0 or q.step(-1) != 9:
		wrong.append("the wheel doesn't wrap")
	var back := Quick.new()
	back.take(q.keep())
	if back.slots != q.slots or back.sel != q.sel:
		wrong.append("the bar doesn't come back out of a save")

	# a fight's hand over the sim, and the pack over that
	var world := Node3D.new()
	root.add_child(world)
	var player := CharacterBody3D.new()
	world.add_child(player)
	var cam := Camera3D.new()
	player.add_child(cam)
	steel = Steel.open(player, cam, func(_a: Variant = null) -> void: pass, "quick_check", "Quick check")
	if steel == null:
		print("quick check: no sim -- %s" % SimBridge.why)
		quit(1)
		return
	world.add_child(steel)
	trade = Trade.new()
	if not trade.bind(steel.sim):
		print("quick check: the sim has no pack in it")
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

	# taught, and straight onto the bar
	var craft := steel.craft
	var first := craft.learn()
	var second := craft.learn()
	if first.is_empty() or second.is_empty():
		wrong.append("the shelf handed over '%s' and '%s'" % [first, second])
	elif craft.quick.slots[0] != Quick.CRAFT + first or craft.quick.slots[1] != Quick.CRAFT + second:
		wrong.append("taught two, the bar holds %s" % [craft.quick.slots])
	if not second.is_empty():
		var line := Quick.pick(1, steel, trade, pack)
		if craft.held != second or not line.is_empty() or craft.quick.sel != 1:
			wrong.append("picking 2 holds '%s' and says %s" % [craft.held, line])

	# things on and off from the pack page
	for id: String in ["bread", "coat", "cudgel"]:
		if not trade.give(id):
			wrong.append("couldn't put a %s in the pack" % id)
	pack.begin()
	await process_frame
	_on("cudgel")
	await _key(KEY_3)
	if craft.quick.slots[2] != "item:cudgel" or pack._said.text != "SLOT 3 - CUDGEL.":
		wrong.append("3 on the cudgel: the bar holds %s and it said %s" % [craft.quick.slots, pack._said.text])
	_on("cudgel")
	if not pack._line(pack._rows[pack._sel]).ends_with("[3]"):
		wrong.append("the cudgel's row doesn't say it's on 3: %s" % pack._line(pack._rows[pack._sel]))
	_on("coat")
	await _key(KEY_4)
	if craft.quick.slots[3] != "" or pack._said.text != "THE COAT DOESN'T GO ON THE BAR.":
		wrong.append("4 on the coat: the bar holds %s and it said %s" % [craft.quick.slots, pack._said.text])
	_on("bread")
	await _key(KEY_5)
	if craft.quick.slots[4] != "item:bread":
		wrong.append("5 on the bread: the bar holds %s" % [craft.quick.slots])
	_on("bread")
	await _key(KEY_5)
	if craft.quick.slots[4] != "" or pack._said.text != "SLOT 5 - EMPTY.":
		wrong.append("5 on the bread again: the bar holds %s and it said %s" % [craft.quick.slots, pack._said.text])
	_on("bread")
	await _key(KEY_5)
	pack.end()
	await process_frame

	# picking: the cudgel to hand, the bread eaten, then not on you, an empty slot said
	var line3 := Quick.pick(2, steel, trade, pack)
	if String(trade.worn()[Trade.Slot.HAND]) != "cudgel" or steel.item != "cudgel" or not line3.begins_with("IN HAND"):
		wrong.append("3 put '%s' in the hand and said %s" % [trade.worn()[Trade.Slot.HAND], line3])
	if not Quick.pick(2, steel, trade, pack).is_empty():
		wrong.append("3 again with the cudgel already in hand said something")
	steel.hp = steel.hp_max / 2
	var was := steel.hp
	var line5 := Quick.pick(4, steel, trade, pack)
	if steel.hp <= was or not line5.begins_with("ATE"):
		wrong.append("5 left %d blood (was %d) and said %s" % [steel.hp, was, line5])
	var gone := Quick.pick(4, steel, trade, pack)
	if gone != "SLOT 5 - BREAD. NOT ON YOU.":
		wrong.append("5 with no bread left said %s" % gone)
	if Quick.pick(7, steel, trade, pack) != "SLOT 8 - EMPTY. THE PACK BINDS.":
		wrong.append("an empty slot said %s" % Quick.pick(7, steel, trade, pack))

	# into a save and back, and a save from before the bar
	var kept := Craft.new()
	kept.take(craft.keep())
	if kept.quick.slots != craft.quick.slots:
		wrong.append("the bar came out of the save as %s" % [kept.quick.slots])
	var old := craft.keep()
	old.erase("quick")
	var older := Craft.new()
	older.take(old)
	if not first.is_empty() and (older.quick.slots[0] != Quick.CRAFT + first or older.quick.slots[1] != Quick.CRAFT + second):
		wrong.append("a save from before the bar puts %s on it" % [older.quick.slots])

	# the strip: up when picked, the wheel line twice, then gone
	var hud := Hud.new()
	root.add_child(hud)
	var names := ["WISP", "", "CUDGEL", "", "", "", "", "", "", ""]
	for n in 3:
		hud.show_bar(names, 2)
		if not hud.bar_up() or hud.bar_text(2) != "CUDGEL" or hud.bar_text(1) != "-":
			wrong.append("the strip reads %s / %s" % [hud.bar_text(2), hud.bar_text(1)])
		if hud.hint_up() != (n < Hud.TOLD):
			wrong.append("rising %d, the wheel line is %s" % [n + 1, "up" if hud.hint_up() else "down"])
		hud._process(Hud.NEWS + 0.1)
		if hud.bar_up():
			wrong.append("the strip doesn't go")

	if wrong.is_empty():
		print("quick check: ok")
		quit(0)
	else:
		for w in wrong:
			print("quick check: %s" % w)
		quit(1)
