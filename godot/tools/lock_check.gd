extends SceneTree
## Do locks work from the keys? No cell, no art: the lock page over the sim's own Lockpicking, the
## stashes out of the raws, and the keys a hand would press, sent through Godot's own input.
##
##     godot --headless --path godot --script res://tools/lock_check.gd
##
## A fresh body has its five picks. The parlour's camp chest says STOUT LOCK and won't open
## without the wire; it's picked blind (no feel yet, so it's a sweep, pin by pin, starting over
## when a pick snaps) till it gives. The hold's crate gets the boot: open, loud, half of it gone.
## A master's lock on one pick jams, and then it's the boot or nothing. Through a door a picked
## lock stays picked. Says "lock check: ok" or what was wrong, exit 1 if anything was.

const Bridge := preload("res://game/sim_bridge.gd")

var wrong: PackedStringArray = []
var got := ["", ""]   # the last opened(key, line)
var shut := [false]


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


func _stash(search: Search, cell: String, name: String) -> String:
	for rec: Dictionary in search.stashes(cell):
		if rec["name"] == name:
			return search.stash(cell, rec)
	wrong.append("no %s in %s's raws" % [name, cell])
	return ""


func _run() -> void:
	var sim := Bridge.open()
	if sim == null:
		print("lock check: no sim -- %s" % Bridge.why)
		quit(1)
		return
	var trade := Trade.new()
	if not trade.bind(sim):
		print("lock check: the sim has no pack in it")
		quit(1)
		return
	if trade.count("picks") != Trade.START_PICKS:
		wrong.append("a fresh body carries %d picks, not %d" % [trade.count("picks"), Trade.START_PICKS])
	var search := Search.new()
	var panel := LockPanel.new()
	panel.search = search
	panel.trade = trade
	root.add_child(panel)
	await process_frame
	panel.opened.connect(func(k: String, line: String) -> void: got[0] = k; got[1] = line)
	panel.closed.connect(func() -> void: shut[0] = true)

	# the parlour's chest: stout, shut, and picked blind
	var chest := _stash(search, "parlour", "camp_chest")
	if not search.locked(chest) or search.lock_word(chest) != "STOUT LOCK":
		wrong.append("the camp chest is %s, locked %s" % [search.lock_word(chest), search.locked(chest)])
	for n in 40:
		trade.give("picks")
	panel.begin(chest, "A camp chest")
	await process_frame
	if not panel._said.text.begins_with("WIRE IN. 3 PINS,"):
		wrong.append("the wire going in said %s" % panel._said.text)
	var known: Array[int] = []       # the pins found so far, their depths
	var tried: Array[int] = []       # depths tried for the pin being worked on
	var probes := 0
	while panel.open and probes < 400:
		var pin: int = panel._set
		var want := -1
		if pin < known.size():
			want = known[pin]   # a snap dropped them all: put them back
		else:
			for d in LockPanel.DEPTHS:
				if not tried.has(d):
					want = d
					break
		if want < 0:
			wrong.append("pin %d took no depth at all" % pin)
			break
		while panel._depth < want:
			await _key(KEY_S)
		while panel._depth > want:
			await _key(KEY_W)
		await _key(KEY_E)
		probes += 1
		if panel.open and panel._set > pin and pin >= known.size():
			known.append(want)
			tried.clear()
		elif pin >= known.size() and panel._set <= pin:
			tried.append(want)
	if panel.open or got[0] != chest or got[1] != "IT GIVES. THE BOX IS OPEN." or search.locked(chest):
		wrong.append("picking the chest: %d probes, open %s, said %s, locked %s" % [probes, panel.open, got[1],
				search.locked(chest)])
	if trade.count("picks") > Trade.START_PICKS + 40:
		wrong.append("%d picks after picking it" % trade.count("picks"))

	# the hold's crate: the boot
	var crate := _stash(search, "drowned_hold", "hold_crate")
	if search.lock_word(crate) != "PLAIN LOCK":
		wrong.append("the hold's crate is %s" % search.lock_word(crate))
	got[0] = ""
	panel.begin(crate, "A crate")
	await process_frame
	await _key(KEY_F)
	if got[0] != crate or got[1] != "THE LID GOES. LOUDLY." or search.locked(crate):
		wrong.append("forcing the crate said %s, locked %s" % [got[1], search.locked(crate)])
	if search.coin(crate) != 2 or search.rows(crate).size() != 1 or search.rows(crate)[0]["id"] != "bandage":
		wrong.append("after the boot the crate holds %dc and %s" % [search.coin(crate), search.rows(crate)])

	# a master's lock on the last pick: it jams, and then it's the boot or nothing
	search.holds["x/stash:strongbox"] = {"items": [["bread", 1, 0]], "coin": 0,
			"lock": {"wards": 3, "open": false, "jammed": false}}
	var box := "x/stash:strongbox"
	if search.lock_word(box) != "MASTER'S LOCK":
		wrong.append("a three-ward box is a %s" % search.lock_word(box))
	trade.drop("picks", trade.count("picks"))
	trade.give("picks")
	got[0] = ""
	panel.begin(box, "A strongbox")
	await process_frame
	var n := 0
	while not search.jammed(box) and panel.open and n < 100:
		await _key(KEY_E if n % 2 == 0 else KEY_S)
		n += 1
	if not search.jammed(box) or trade.count("picks") != 0 or panel._said.text != "THE LAST PICK SNAPS OFF IN THE WARDS.":
		wrong.append("on one pick: jammed %s, %d picks left, said %s" % [search.jammed(box), trade.count("picks"),
				panel._said.text])
	shut[0] = false
	await _key(KEY_ESCAPE)
	if panel.open or not shut[0] or not search.locked(box):
		wrong.append("Esc off a jammed box: open %s, shut %s, locked %s" % [panel.open, shut[0], search.locked(box)])
	trade.give("picks")
	panel.begin(box, "A strongbox")
	await process_frame
	if panel._said.text != "THE WARDS ARE RUINED. FORCE IT OR LEAVE IT.":
		wrong.append("back at the jammed box it said %s" % panel._said.text)
	await _key(KEY_E)
	if not panel.open or not search.locked(box):
		wrong.append("E on a jammed box did something")
	await _key(KEY_F)
	if search.locked(box) or got[1] != "THE LID GOES. LOUDLY.":
		wrong.append("the boot on the jammed box: locked %s, said %s" % [search.locked(box), got[1]])

	# no wire on you at all
	search.holds["x/stash:other"] = {"items": [], "coin": 3, "lock": {"wards": 0, "open": false, "jammed": false}}
	trade.drop("picks", trade.count("picks"))
	panel.begin("x/stash:other", "A box")
	await process_frame
	if panel._said.text != "NO WIRE LEFT.":
		wrong.append("with no picks it said %s" % panel._said.text)
	await _key(KEY_ESCAPE)

	# through a door: picked stays picked, shut stays shut
	var after := Search.new()
	after.take_back(search.keep())
	if after.locked(chest) or not after.locked("x/stash:other") or after.coin(crate) != 2:
		wrong.append("through a door: chest locked %s, the other locked %s, crate %dc" % [after.locked(chest),
				after.locked("x/stash:other"), after.coin(crate)])

	# a carried pack with no picks in it doesn't get the start's five again
	var kept := trade.keep()
	var next := Trade.new()
	next.take(kept)
	next.bind(sim)
	if next.count("picks") != 0:
		wrong.append("through a door with no picks, %d turned up" % next.count("picks"))
	_done()


func _done() -> void:
	if wrong.is_empty():
		print("lock check: ok")
		quit(0)
	else:
		for w in wrong:
			print("lock check: " + w)
		quit(1)
