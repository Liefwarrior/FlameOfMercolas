extends SceneTree
## Does the Parlour duel teach itself the once, like the old build did (R16)? His first draw-back
## holds the fight and asks for your guard, his blade turning on it asks for the answer, the
## answer landing says that's the whole of it, and it never asks again. No cell, no art: a fight's
## hand over the sim and the Thin Fellow stood in front of you.
##
##     godot --headless --path godot --script res://tools/duel_check.gd
##
## Says "duel check: ok" or what was wrong, exit 1 if anything was.

var wrong: PackedStringArray = []


func _init() -> void:
	_run.call_deferred()


func _run() -> void:
	var world := Node3D.new()
	root.add_child(world)
	var player := CharacterBody3D.new()
	world.add_child(player)
	var cam := Camera3D.new()
	player.add_child(cam)
	var steel := Steel.open(player, cam, func(_a: Variant = null) -> void: pass, "duel_check", "Duel check")
	if steel == null:
		print("duel check: no sim -- %s" % SimBridge.why)
		quit(1)
		return
	world.add_child(steel)
	var man := Node3D.new()
	world.add_child(man)
	man.global_position = Vector3(0.0, 0.0, -1.5)
	steel.add_foe(0, man, null, "the Thin Fellow", {"kind": "thin"}, null)
	var thin: Dictionary = steel.foes[0]
	thin["awake"] = true
	thin["provoked"] = true

	# not drawn back yet: nothing asked
	steel.step(false, false, false, false)
	if steel.lesson != 0:
		wrong.append("it asked before he drew back (stage %d)" % steel.lesson)

	# he draws back: the fight holds and it asks for the guard
	thin["telling"] = true
	steel.step(false, false, false, false)
	if steel.lesson != 1 or steel._lesson_hold <= 0:
		wrong.append("his draw-back didn't hold the fight for the guard (stage %d, hold %d)" % [steel.lesson, steel._lesson_hold])
	var held: int = steel._lesson_hold
	for t in 20:
		steel.step(false, false, false, false)
	if steel._lesson_hold != held - 20:
		wrong.append("the hold didn't count down (%d after 20 from %d)" % [steel._lesson_hold, held])
	if not thin["telling"]:
		wrong.append("he swung while the fight was held")

	# the guard comes up: he's let swing
	steel.step(false, true, false, false)
	steel.step(false, true, false, false)
	if steel._lesson_hold != 0:
		wrong.append("the guard came up and the fight stayed held (%d)" % steel._lesson_hold)

	# his blade turns on yours, he's open: the fight holds again and asks for the answer
	thin["telling"] = false
	thin["open"] = 40
	steel.step(false, true, false, false)
	if steel.lesson != 2 or steel._lesson_hold <= 0:
		wrong.append("him open didn't ask for the answer (stage %d, hold %d)" % [steel.lesson, steel._lesson_hold])

	# the window shuts unanswered: back to the guard, nothing held
	thin["open"] = 0
	thin["stagger"] = 0
	steel.step(false, false, false, false)
	if steel.lesson != 1 or steel._lesson_hold != 0:
		wrong.append("the window shut and it didn't go back to the guard unheld (stage %d, hold %d)" % [steel.lesson, steel._lesson_hold])

	# open again: asks again, but the fight's held only the once
	thin["open"] = 40
	steel.step(false, false, false, false)
	if steel.lesson != 2 or steel._lesson_hold != 0:
		wrong.append("open the second time and the fight held again (stage %d, hold %d)" % [steel.lesson, steel._lesson_hold])

	# the answer lands: that's the whole of it, up a while, then gone
	steel._land_under(thin, int(thin["hp"]) - 1, false, true)
	if steel.lesson != 3 or steel._lesson_show <= 0:
		wrong.append("the answer landed and it didn't say so (stage %d, show %d)" % [steel.lesson, steel._lesson_show])
	steel._show()
	if not steel._plate.visible:
		wrong.append("the last word isn't up")
	for t in Steel.LESSON_SHOW + 5:
		steel.step(false, false, false, false)
	if steel._plate.visible:
		wrong.append("the last word stayed up")

	# learned is learned: a fresh fight carrying it never asks
	var again := Steel.open(player, cam, func(_a: Variant = null) -> void: pass, "duel_check", "Duel check")
	world.add_child(again)
	again.carry_in(steel.carried())
	var man2 := Node3D.new()
	world.add_child(man2)
	again.add_foe(0, man2, null, "the Thin Fellow", {"kind": "thin"}, null)
	again.foes[0]["awake"] = true
	again.foes[0]["provoked"] = true
	again.foes[0]["telling"] = true
	again.step(false, false, false, false)
	if again.lesson != 3 or again._lesson_hold != 0:
		wrong.append("carried over and it asked again (stage %d, hold %d)" % [again.lesson, again._lesson_hold])
	var kept: Dictionary = steel.keep()
	if int(kept.get("lesson", 0)) != 3:
		wrong.append("the save doesn't keep it learned")

	# half through doesn't carry: it starts over
	var half := Steel.open(player, cam, func(_a: Variant = null) -> void: pass, "duel_check", "Duel check")
	world.add_child(half)
	half.carry_in({"lesson": 2})
	if half.lesson != 0:
		wrong.append("a lesson half through carried as stage %d" % half.lesson)

	if wrong.is_empty():
		print("duel check: ok")
		quit(0)
	else:
		for w in wrong:
			print("duel check: ", w)
		quit(1)
