extends SceneTree
## Does the Eviction case hold (game/eviction.gd, and the shelf in game/casebook.gd)? No cell, no
## art: the game's own raws, the sim for the skill and the pack.
##
##     godot --headless --path godot --script res://tools/eviction_check.gd
##
## The case is on the book's shelf and none of it is in the book till you're hired. Maell offers
## the writ and nobody else does. With an open hand under the bar he says the bar and your number
## and nothing's taken. Over it, the writ's lead is in the book and read, the gate's open, the writ
## letter's in your hand, and his topic's the walk-back. The door is an ordinary look till it's
## been read; then by day and after midnight nobody answers, and in the evening it's a knock and
## then the serve. Served, his topic's the writ come home: the book shuts on it and the Evictor's
## in the pack. Given back instead, the book shuts the other way and nothing's paid. The roof goes
## cold. The first case's book is none the wiser about any of it, and a save carries it.

const MAELL := {"id": "maell_0", "who": "maell", "job": "clergy", "call": "Priest of the Flame", "name": "Father Maell",
		"teaches": true, "known": true}
const VENN := {"id": "venn_1", "who": "venn", "job": "trade", "call": "Landlord", "known": true}

var wrong: PackedStringArray = []


## Just enough of a cell: what the case reaches for.
class Cell extends Node:
	var _book: Casebook
	var _talk: Talk
	var _sheet: Sheet
	var _trade: Trade
	var _hour := 12.0
	var _page: CasebookPanel


func _init() -> void:
	_run.call_deferred()


func _cell(sim: Object, sheet: Sheet, trade: Trade) -> Cell:
	var cell := Cell.new()
	cell._book = Casebook.new()
	cell._book.load_all()
	cell._book.begin()
	cell._talk = Talk.new()
	cell._talk.load_all()
	cell._talk.book = cell._book
	cell._sheet = sheet
	cell._trade = trade
	root.add_child(cell)
	return cell


func _run() -> void:
	Hooks.reset()
	Talk.forget_providers()
	var world := Node3D.new()
	root.add_child(world)
	var player := CharacterBody3D.new()
	world.add_child(player)
	var cam := Camera3D.new()
	player.add_child(cam)
	var steel := Steel.open(player, cam, func(_a: Variant = null) -> void: pass, "eviction_check", "Eviction check")
	if steel == null:
		print("eviction check: no sim -- %s" % SimBridge.why)
		quit(1)
		return
	world.add_child(steel)
	var sim := steel.sim
	var sheet := Sheet.new()
	sheet.start = {"origin": "own", "calling": "copy_clerk", "homeland": "trojian"}
	sheet.bind(sim)
	var trade := Trade.new()
	if not trade.bind(sim):
		wrong.append("the pack won't bind")

	var cell := _cell(sim, sheet, trade)
	var book := cell._book
	var first := book.order.duplicate()
	if not book.shelf.has(Eviction.CASE) or not book.shelved().is_empty() or book.live(Eviction.CASE):
		wrong.append("the case should be on the shelf and not in the book: shelf %s, in it %s" % [book.shelf.keys(), book.shelved()])
	if book.case_of("writ-in-hand") != Eviction.CASE or not book.case_of("mission-backroom").is_empty():
		wrong.append("the leads don't know whose they are")
	if book.text("family-door", "place") != "The Netters' Compound" or book.shelf_text(Eviction.CASE, "title") != "Eviction":
		wrong.append("the case's words aren't the page's: %s / %s" % [book.text("family-door", "place"), book.shelf_text(Eviction.CASE, "title")])

	var e := Eviction.attach(cell)
	if e == null:
		print("eviction check: the case won't attach")
		quit(1)
		return
	var talk := cell._talk
	if not talk.topics_for(MAELL).has(Eviction.TAKE) or talk.topics_for(VENN).has(Eviction.TAKE):
		wrong.append("the writ should be Maell's to offer and nobody else's")
	if talk.title_of(Eviction.TAKE) != "The Mission's writ":
		wrong.append("the hire's called %s" % talk.title_of(Eviction.TAKE))

	# under the bar: said out loud, both numbers, nothing taken
	var mine := e.hand()
	if mine >= Eviction.BAR:
		wrong.append("a copy clerk's open hand reads %d: pick somebody under the bar for this" % mine)
	else:
		var no: String = talk.ask(MAELL, Eviction.TAKE)["text"]
		if not no.contains(str(Eviction.BAR)) or not no.contains("reads %d" % mine) or e.live():
			wrong.append("the refusal should say the bar and your number and take nothing: %s" % no)
		if not talk.topics_for(MAELL).has(Eviction.TAKE):
			wrong.append("refused, the topic should stand for when you come back")
	# a lead of the case come by early isn't the hire: the door's still a door, and he still offers the writ
	book.hear_of("netters-gate")
	if book.taken(Eviction.CASE) or e.live() or e.door_live() or not talk.topics_for(MAELL).has(Eviction.TAKE):
		wrong.append("a lead come by before the hire shouldn't be the hire")
	sim.call("skills_add", Eviction.SKILL.to_utf8_buffer(), Eviction.BAR - mine)
	if e.hand() < Eviction.BAR:
		wrong.append("open hand wouldn't come up to the bar: %d" % e.hand())

	# hired
	var yes: String = talk.ask(MAELL, Eviction.TAKE)["text"]
	if not yes.contains("nothing edged") or not e.live():
		wrong.append("over the bar he should hire you: %s" % yes)
	if book.state_of("writ-in-hand") != Casebook.FOLLOWED or book.state_of("netters-gate") != Casebook.OPEN:
		wrong.append("the writ should be read and the gate open: %d, %d" % [book.state_of("writ-in-hand"), book.state_of("netters-gate")])
	if book.shelved() != [Eviction.CASE]:
		wrong.append("the book should have the one more case in it: %s" % [book.shelved()])
	var letters := Letters.new()
	letters.load_all()
	if not letters.held(book).any(func(l: Dictionary) -> bool: return l["id"] == "the-writ-of-distraint"):
		wrong.append("the writ should be in your hand, under Letters")
	if talk.topics_for(MAELL).has(Eviction.TAKE) or not talk.topics_for(MAELL).has(Eviction.YIELD):
		wrong.append("hired, his topic should be the walk-back: %s" % [talk.topics_for(MAELL)])

	# the door: a look till it's been read
	book.look("netters-gate")
	if book.state_of("family-door") != Casebook.OPEN or not e.verb().is_empty() or not e.act().is_empty():
		wrong.append("the door should be an ordinary look till it's read")
	book.look("family-door")
	book.look("roof-lodgers")
	if book.state_of("roof-lodgers") != Casebook.COLD:
		wrong.append("the roof should go cold")
	cell._hour = 12.0
	if e.verb() != "Knock" or e.act() != e.line("door.day") or e.knocked:
		wrong.append("by day nobody should answer")
	cell._hour = 3.0
	if e.act() != e.line("door.night") or e.knocked:
		wrong.append("after midnight nobody should answer")
	cell._hour = 19.5
	if e.act() != e.line("door.knock") or not e.knocked or e.served or e.verb() != "Serve the writ":
		wrong.append("in the evening the first press should be the knock")
	var kept := e.keep()
	if e.act() != e.line("door.serve") or not e.served or book.state_of("served") != Casebook.OPEN:
		wrong.append("the second press should serve it and point the book back at the Mission")
	if not e.verb().is_empty() or not e.act().is_empty():
		wrong.append("served, the door's a door again")
	if not book.wants("maell") or not e.topics_for(MAELL).is_empty():
		wrong.append("served, the book should point at Maell and he's nothing to be asked: %s" % [e.topics_for(MAELL)])
	if not e.walked_in("netters").is_empty() or e.over():
		wrong.append("it's the Mission's door that ends it, not any door")

	# home signed
	var had := trade.count(Eviction.REWARD)
	var paid := e.walked_in(Eviction.HALL)
	if not paid.contains("Done is done") or not e.over() or e.live() or book.state_of("served") != Casebook.FOLLOWED:
		wrong.append("handing it in should shut the book on it: %s" % paid)
	if trade.count(Eviction.REWARD) != had + 1:
		wrong.append("the Evictor should be in the pack: %d" % trade.count(Eviction.REWARD))
	if not e.topics_for(MAELL).is_empty() or book.state_of("stood-down") != Casebook.UNKNOWN:
		wrong.append("shut, there's nothing more of it to ask")
	if book.closed or first.any(func(id: String) -> bool: return not book.order.has(id)):
		wrong.append("the first case shouldn't have felt any of that")
	var saved := book.keep()

	# the other way: knocked, and carried back
	Talk.unprovide(e)
	cell.queue_free()
	var cell2 := _cell(sim, sheet, trade)
	var e2 := Eviction.attach(cell2)
	e2.take(kept)
	if e2.knocked or e2.served or not e2.ever_knocked:
		wrong.append("a save should keep that you knocked once, and not that you're on the step")
	var book2 := cell2._book
	cell2._talk.topics_for(MAELL)   # his list, made the way opening the talk makes it
	cell2._talk.ask(MAELL, Eviction.TAKE)
	if not cell2._talk.topics_for(MAELL).has(Eviction.YIELD):
		wrong.append("the second hire didn't take")
	had = trade.count(Eviction.REWARD)
	var back: String = cell2._talk.ask(MAELL, Eviction.YIELD)["text"]
	if not back.contains("harder hands") or not e2.over() or book2.state_of("stood-down") != Casebook.FOLLOWED \
			or book2.state_of("served") != Casebook.UNKNOWN:
		wrong.append("giving it back should shut the book the other way: %s" % back)
	if trade.count(Eviction.REWARD) != had:
		wrong.append("giving it back pays nothing")
	book2.take(saved)
	if not book2.shut.has(Eviction.CASE) or book2.state_of("served") != Casebook.FOLLOWED:
		wrong.append("a save should carry the shelf")

	if wrong.is_empty():
		print("eviction check: ok")
		quit(0)
	else:
		for w in wrong:
			print("eviction check: ", w)
		quit(1)
