extends SceneTree
## Do the hung who aren't dead stay on their chains till you're clear of the door, then come off
## them one after another and at you (F7)? No cell, no art: a fight's hand over the sim and three
## of them hung.
##
##     godot --headless --path godot --script res://tools/trap_check.gd
##
## Says "trap check: ok" or what was wrong, exit 1 if anything was.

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
	var steel := Steel.open(player, cam, func(_a: Variant = null) -> void: pass, "trap_check", "Trap check")
	if steel == null:
		print("trap check: no sim -- %s" % SimBridge.why)
		quit(1)
		return
	world.add_child(steel)
	var unhooked: Array = []
	steel.unhook = func(at: Array) -> void: unhooked.append(at)
	var door := [20.0, 0.0]
	player.global_position = Vector3(door[0], 0.0, door[1])
	for k in 3:
		var man := Node3D.new()
		world.add_child(man)
		man.global_position = Vector3(10.0 - k * 2.0, 0.0, 1.0)
		var hook := [10.0 - k * 2.0, 2.9, 0.3]
		steel.add_foe(k, man, null, "one of the hung", {"kind": "knife", "hp": 14,
				"trap": {"hook": hook, "door": door, "clear": 6.0, "apart": 50}}, null)
	for f: Dictionary in steel.foes:
		if (f["node"] as Node3D).visible or f["sprung"]:
			wrong.append("one of them was off his chain before anything happened")

	# in the doorway, a while: nothing moves
	for t in 300:
		steel.step(false, false, false, false)
	if not unhooked.is_empty() or steel.standing() != 0:
		wrong.append("in the doorway and %d came down" % unhooked.size())

	# a step in: still nothing. Clear of the door: the first now, the rest after
	player.global_position = Vector3(door[0] - 4.0, 0.0, door[1])
	for t in 60:
		steel.step(false, false, false, false)
	if not unhooked.is_empty():
		wrong.append("four metres in and one came down")
	player.global_position = Vector3(door[0] - 7.0, 0.0, door[1])
	steel.step(false, false, false, false)
	if unhooked.size() != 1 or not steel.foes[0]["awake"] or not (steel.foes[0]["node"] as Node3D).visible:
		wrong.append("clear of the door and the first didn't come down (%d off)" % unhooked.size())
	if steel.foes[1]["sprung"] or steel.foes[2]["sprung"]:
		wrong.append("they came down all at once")
	for t in 120:
		steel.step(false, false, false, false)
	if unhooked.size() != 3 or steel.standing() != 3:
		wrong.append("after a while %d off their chains, %d up" % [unhooked.size(), steel.standing()])
	if unhooked.size() == 3 and unhooked[2] != [6.0, 2.9, 0.3]:
		wrong.append("the third off the wrong hook: %s" % [unhooked[2]])

	# a dead one stays off his chain coming back in
	var fresh := Steel.open(player, cam, func(_a: Variant = null) -> void: pass, "trap_check", "Trap check")
	world.add_child(fresh)
	var again: Array = []
	fresh.unhook = func(at: Array) -> void: again.append(at)
	var man2 := Node3D.new()
	world.add_child(man2)
	fresh.add_foe(7, man2, null, "one of the hung", {"kind": "knife", "trap": {"hook": [1.0, 2.9, 1.0], "door": door}}, null)
	fresh.fallen = {"trap_check": {"down": {7: man2.global_transform}, "left": []}}
	fresh._lay_fallen()
	if again != [[1.0, 2.9, 1.0]] or not man2.visible:
		wrong.append("a dead one came back on his chain")

	if wrong.is_empty():
		print("trap check: ok")
		quit(0)
	else:
		for w in wrong:
			print("trap check: ", w)
		quit(1)
