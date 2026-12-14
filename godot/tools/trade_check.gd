extends SceneTree
## Does a counter work from the keys? No cell, no art: Brann in the talk panel, and the keys a hand
## would press, sent through Godot's own input.
##
##     godot --headless --path godot --script res://tools/trade_check.gd
##
## Talks to Brann, picks Trade, buys a lantern at his price, haggles a rope down, pushes too far on
## the next, steps back to the talk, then sells a dagger to Fenner and carries it all through a door. Says "trade check: ok" or what was wrong, exit 1 if anything was.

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


func _run() -> void:
	var sim := Bridge.open()
	if sim == null:
		print("trade check: no sim -- %s" % Bridge.why)
		quit(1)
		return
	var talk := Talk.new()
	talk.load_all()
	var trade := Trade.new()
	if not trade.bind(sim):
		print("trade check: the sim has no counters in it")
		quit(1)
		return
	talk.trade = trade
	var panel := TalkPanel.new()
	panel.talk = talk
	var shop := TradePanel.new()
	shop.trade = trade
	panel.shop = shop
	root.add_child(panel)
	root.add_child(shop)
	await process_frame

	var brann := {"who": "brann", "call": "Chandler", "job": "shopkeeper"}
	if talk.topics_for(brann).is_empty() or talk.topics_for(brann)[0] != Talk.TRADE:
		wrong.append("Brann has no Trade at the top of his list: %s" % [talk.topics_for(brann)])
	if talk.topics_for({"who": "maell"}).has(Talk.TRADE):
		wrong.append("a priest keeps a counter")
	panel.begin(brann)
	await process_frame
	await _key(KEY_E)   # Trade
	if not shop.open or shop.counter != "branns":
		wrong.append("E on Trade didn't open Brann's counter")
		_done()
		return
	# the lantern's first on his shelf, at what he asks a stranger, and you came ashore with 40
	var shelf := trade.wares(shop.counter)
	var lantern: int = shelf[0]["price"]
	await _key(KEY_E)
	var purse := 40 - lantern
	if shelf[0]["id"] != "lantern" or trade.coin != purse or not trade.carried().any(func(r: Dictionary) -> bool: return r["id"] == "lantern"):
		wrong.append("buying the lantern at his price left %dc and %s" % [trade.coin, trade.carried()])
	# the rope, next down, haggled: four presses of D is as far as a stranger gets with Brann
	await _key(KEY_S)
	for n in 4:
		await _key(KEY_D)
	if shop.slider != 40:
		wrong.append("four presses of D left the slider at %d" % shop.slider)
	var rope := trade.deal(shop.counter, shelf[1], true, 40)
	if not rope["struck"] or rope["price"] >= shelf[1]["price"]:
		wrong.append("a haggle of 40 on the rope should land under his %dc: %s" % [shelf[1]["price"], rope])
	await _key(KEY_E)
	purse -= int(rope["price"])
	if trade.coin != purse:
		wrong.append("the haggled rope left %dc, not %dc" % [trade.coin, purse])
	# one more press is past how far he'll go: no deal, nothing moves
	await _key(KEY_S)
	for n in 5:
		await _key(KEY_D)
	await _key(KEY_E)
	if trade.coin != purse or shop._said.text != "NOT THAT FAR.":
		wrong.append("a haggle past his reach went through: %dc, '%s'" % [trade.coin, shop._said.text])
	# Brann doesn't buy: Tab stays on his shelf
	await _key(KEY_TAB)
	if shop.selling:
		wrong.append("Tab put a counter that doesn't buy on the sell side")
	await _key(KEY_ESCAPE)
	if shop.open or not panel.open:
		wrong.append("Esc at the counter didn't step back into the talk")
	await _key(KEY_ESCAPE)
	if panel.open:
		wrong.append("Esc in the talk didn't end it")

	# Fenner: a dagger for what he offers a stranger
	trade.give("dagger")
	panel.begin({"who": "fenner", "call": "Pawnbroker", "job": "shopkeeper"})
	await process_frame
	await _key(KEY_E)
	await _key(KEY_TAB)
	if not shop.selling or shop._rows.is_empty():
		wrong.append("Tab at Fenner's didn't turn to what you've got")
	else:
		var offer: int = trade.wanted(shop.counter).filter(func(r: Dictionary) -> bool: return r["id"] == "dagger")[0]["offer"]
		purse += offer
		var at := shop._rows.map(func(r: Dictionary) -> String: return r["id"]).find("dagger")
		for n in at:
			await _key(KEY_S)
		await _key(KEY_E)
		if trade.coin != purse or trade.carried().any(func(r: Dictionary) -> bool: return r["id"] == "dagger"):
			wrong.append("selling Fenner the dagger left %dc and %s" % [trade.coin, trade.carried()])
	await _key(KEY_ESCAPE)
	await _key(KEY_ESCAPE)

	# through a door: the purse and the pack go with you into another cell's sim
	var kept := trade.keep()
	var next := Trade.new()
	next.take(kept)
	next.bind(Bridge.open())
	if next.coin != purse or next.carried() != trade.carried():
		wrong.append("through a door the purse is %dc and the pack %s" % [next.coin, next.carried()])
	_done()


func _done() -> void:
	if wrong.is_empty():
		print("trade check: ok")
		quit(0)
	else:
		for w in wrong:
			print("trade check: %s" % w)
		quit(1)
