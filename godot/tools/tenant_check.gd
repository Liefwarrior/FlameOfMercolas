extends SceneTree
## Does the Quiet Tenant hold (game/tenant.gd, and the shelf in game/casebook.gd)? No cell, no art,
## no sim: the game's own raws, and a man stood on a floor.
##
##     godot --headless --path godot --script res://tools/tenant_check.gd
##
## The case is on the book's shelf and none of it is in the book till the sheet's come. Six
## seconds into a run Onna's handed it over: the Gull's lead is open, the letter's in your hand
## unread leads or no, and six more gets you told where it is. A title or a set of frames gets no
## courier. Reading the Gull opens the box and the man, and the box is read by getting the lid
## up on the right strongbox. Finch stood up is nobody to take; on the
## boards, in reach, he's E's; dead he isn't. Taken up he's not there to see, he doesn't rise,
## and no hour has him. Any door but the Mission's changes nothing. The Mission's shuts the
## book with the back room read, and he stays gone. The first case's book is none the wiser, the
## Eviction's none the wiser either, and a save carries the lot.

var wrong: PackedStringArray = []


class Fight extends Node:
	var foes: Array = []
	var told: PackedStringArray = []

	func say(text: String, _hold: float = 2.6, _about := "") -> void:
		told.append(text)


## Just enough of a cell: what the case reaches for.
class Cell extends Node:
	var _book: Casebook
	var _steel: Fight
	var _people: Array = []
	var _args: Dictionary = {}
	var _titled := false
	var _with := -1
	var _paged := false
	var _page: CasebookPanel
	var key := "gilded_gull"
	var shown := 0

	func _cell_key() -> String:
		return key

	func _show_hours() -> void:
		shown += 1


func _init() -> void:
	_run.call_deferred()


func _cell(key: String) -> Cell:
	var cell := Cell.new()
	cell.key = key
	cell._book = Casebook.new()
	cell._book.load_all()
	cell._book.begin()
	cell._steel = Fight.new()
	cell.add_child(cell._steel)
	root.add_child(cell)
	return cell


func _run() -> void:
	Hooks.reset()
	var cell := _cell("tarwalk_gull")
	var book := cell._book
	if not book.shelf.has(Tenant.CASE) or book.shelf_text(Tenant.CASE, "title") != "The Quiet Tenant":
		wrong.append("the sheet's case should be on the shelf under its own name, and it's '%s'" % book.shelf_text(Tenant.CASE, "title"))
	if book.taken(Tenant.CASE) or book.live(Tenant.CASE):
		wrong.append("nothing of it should be in the book before the sheet's come")
	for id: String in ["gull-door", "stair-box", "snug-stool", "bring-him-in"]:
		if book.case_of(id) != Tenant.CASE or book.text(id, "found").is_empty() or book.text(id, "found") == book.text(id, "found").to_upper():
			wrong.append("%s should be the sheet's lead, in the book's own casing" % id)
	var first_order := book.order.duplicate()

	var t := Tenant.attach(cell)
	if t == null or Tenant.here != t:
		wrong.append("the case should attach to a cell with a book")
		_done()
		return
	# the title, and a set of frames, get no courier
	cell._titled = true
	t._process(20.0)
	cell._titled = false
	cell._args = {"shots": "x"}
	t._process(20.0)
	cell._args = {}
	if t.stage != 0 or book.taken(Tenant.CASE):
		wrong.append("no courier on the title or in a set of frames")
	# nor over a talk, nor over a page: she waits till you've done
	cell._with = 2
	t._process(20.0)
	cell._with = -1
	cell._paged = true
	t._process(20.0)
	cell._paged = false
	if t.stage != 0 or book.taken(Tenant.CASE):
		wrong.append("Onna spoke over a talk or a page")
	t._process(3.0)
	if t.stage != 0:
		wrong.append("three seconds in is too soon for Onna")
	t._process(3.1)
	if t.stage != 1 or book.state_of("gull-door") != Casebook.OPEN or not book.live(Tenant.CASE) \
			or cell._steel.told.size() != 1 or cell._steel.told[0] != Tenant.HAIL:
		wrong.append("six seconds in the sheet's in your hand and the Gull's in the book: stage %d, %s" % [t.stage, cell._steel.told])
	if String(book.told_by.get("gull-door", "")) != "Onna":
		wrong.append("it was Onna put it in your hand")
	var letters := Letters.new()
	letters.load_all()
	var held := letters.held(book).filter(func(l: Dictionary) -> bool: return String(l["id"]) == "the-mission-sheet")
	if held.size() != 1:
		wrong.append("the sheet should be under Letters the moment it's handed over")
	t._process(6.1)
	if t.stage != 2 or cell._steel.told.size() != 2 or cell._steel.told[1] != Tenant.HAIL_AFTER:
		wrong.append("six more and you're told where the sheet is")
	t._process(60.0)
	if cell._steel.told.size() != 2:
		wrong.append("and that's all Onna has to say")

	# the Gull: reading the snug opens the box and the man
	book.look("gull-door")
	if book.state_of("stair-box") != Casebook.OPEN or book.state_of("snug-stool") != Casebook.OPEN \
			or book.state_of("bring-him-in") != Casebook.UNKNOWN:
		wrong.append("the Gull read should open the box and the tenant, and not the back room")

	# the box upstairs: somebody else's lid is nothing, his is the lead read
	Hooks.on.opened.emit("gull_rooms", "box_ne")
	Hooks.on.opened.emit("mission", "box_sw")
	if book.state_of("stair-box") != Casebook.OPEN:
		wrong.append("another box's lid shouldn't read his")
	Hooks.on.opened.emit("gull_rooms", "box_sw")
	if book.state_of("stair-box") != Casebook.FOLLOWED or not t.said.begins_with("A travelling box"):
		wrong.append("his lid up is the box read: '%s'" % t.said)

	# Finch, stood in the corner
	var you := Node3D.new()
	root.add_child(you)
	var finch := Node3D.new()
	root.add_child(finch)
	finch.position = Vector3(1.0, 0.0, 0.0)
	var venn := Node3D.new()
	root.add_child(venn)
	cell._people = [{"node": venn, "tags": {"who": "venn"}}, {"node": finch, "tags": {"who": "finch"}}]
	var rec := {"node": finch, "folk": true, "dead": false, "floored": 0}
	var other := {"node": venn, "folk": true, "dead": false, "floored": 200}
	cell._steel.foes = [other, rec]
	var at := {"player": you, "people": cell._people, "scene": cell}
	if not t.prompt(at).is_empty() or not t.quarry_down().is_empty():
		wrong.append("a man on his feet isn't there to take up, and neither is the landlord on the floor")
	rec["floored"] = 300
	if t.prompt(at) != Tenant.TAKE or Hooks.offer(at, true).is_empty():
		wrong.append("Finch on the boards in arm's reach is E's, ahead of anything else")
	t._process(0.1)
	if cell._steel.told.size() != 3 or cell._steel.told[2] != Tenant.DOWN:
		wrong.append("you should be told he's down, once")
	t._process(0.1)
	if cell._steel.told.size() != 3:
		wrong.append("once")
	you.position = Vector3(-4.0, 0.0, 0.0)
	if not t.prompt(at).is_empty():
		wrong.append("five metres off is no reach at all")
	you.position = Vector3.ZERO
	rec["dead"] = true
	if not t.prompt(at).is_empty():
		wrong.append("a dead man's no use to the Mission")
	rec["dead"] = false
	if Tenant.gone("finch"):
		wrong.append("he's not gone till he's taken")
	if not t.interact(at) or not t.carry:
		wrong.append("E should take him up")
	if finch.visible or int(rec["floored"]) < 100000 or not Tenant.gone("finch") or Tenant.gone("venn") or cell.shown < 1:
		wrong.append("taken up, he's not there to see, he doesn't rise, and no hour has him")
	if book.state_of("snug-stool") != Casebook.FOLLOWED or book.state_of("bring-him-in") != Casebook.OPEN:
		wrong.append("taking him reads the tenant and opens the back room")
	if not t.prompt(at).is_empty() or t.interact(at):
		wrong.append("there's one of him")

	# out through a door: the save's parts, and a new cell
	var kept := t.keep()
	var saved := book.keep()
	if not t.walked_in("tarwalk_gull").is_empty() or not book.live(Tenant.CASE):
		wrong.append("the Tarwalk isn't where he's wanted")
	cell.queue_free()
	Hooks.reset()
	var hall := _cell("mission")
	hall._book.take(saved)
	var t2 := Tenant.attach(hall)
	t2.take(kept)
	if not t2.carry or t2.stage != 2 or not Tenant.gone("finch"):
		wrong.append("a door should carry him, and the courier's done")
	var done := t2.walked_in(hall.key)
	if not done.begins_with("Done.") or not hall._book.shut.has(Tenant.CASE) or hall._book.live(Tenant.CASE) \
			or hall._book.state_of("bring-him-in") != Casebook.FOLLOWED or t2.carry:
		wrong.append("through the Mission's door it's done: '%s'" % done)
	if not Tenant.gone("finch"):
		wrong.append("and he stays gone")
	if not t2.walked_in(hall.key).is_empty():
		wrong.append("it's paid once")
	t2._process(60.0)
	if not hall._steel.told.is_empty():
		wrong.append("nobody hails you with a sheet that's been answered")
	# the other books are none the wiser
	if hall._book.closed or hall._book.shut.has(Eviction.CASE) or hall._book.taken(Eviction.CASE):
		wrong.append("the first case and the Eviction should be none the wiser")
	for id: String in first_order:
		if not hall._book.order.has(id):
			wrong.append("the first case lost %s" % id)

	# a run that never saw the courier, loaded: he's at his hut
	Hooks.reset()
	var fresh := _cell("east_end")
	var t3 := Tenant.attach(fresh)
	if Tenant.gone("finch") or t3.carry or t3.stage != 0:
		wrong.append("a new run has its Finch")
	_done()


func _done() -> void:
	if wrong.is_empty():
		print("tenant check: ok")
		quit(0)
	else:
		for w in wrong:
			print("tenant check: ", w)
		quit(1)
