extends SceneTree
## Does creeping up on people work (R15)? No cell, no art: the sim's notice rule across the bridge,
## the street's eyes run through it, and a knife under the ward who hears an upright step and not
## a crouched one.
##
##     godot --headless --path godot --script res://tools/stealth_check.gd
##
## Says "stealth check: ok" or what was wrong, exit 1 if anything was.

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
	var steel := Steel.open(player, cam, func(_a: Variant = null) -> void: pass, "stealth_check", "Stealth check")
	if steel == null:
		print("stealth check: no sim -- %s" % SimBridge.why)
		quit(1)
		return
	world.add_child(steel)
	var sim := steel.sim

	# the sim's numbers, as stealth.hpp has them
	var r: PackedInt32Array = sim.call("stealth_rules")
	if r.size() < 10 or r[0] != 30 or r[1] != 55 or r[2] != 9 or r[3] != 50 or r[5] != 8 or r[9] != 18:
		wrong.append("the stealth rules came over as %s" % [r])
	var noon: int = sim.call("sky_light", 43200, 0)
	var night: int = sim.call("sky_light", 0, 0)
	var inside: int = sim.call("sky_light", 43200, 1)
	if noon != 55 or night != 0 or inside != 13:
		wrong.append("the sky's %d at noon, %d at midnight, %d at noon indoors" % [noon, night, inside])

	# the rule itself: in his face in the light, he sees you; crouched in the dark behind him, he doesn't
	var face: PackedInt32Array = sim.call("notice", 256, 1, 1, 80, 30, 0, 0, 0)
	var back: PackedInt32Array = sim.call("notice", 5 * 256, 1, 0, 0, 0, 0, 1, 0)
	if face[3] != 1 or back[3] != 0:
		wrong.append("notice: up close lit %s, crouched in the dark behind %s" % [face, back])
	var watch: PackedInt32Array = sim.call("notice", 4 * 256, 1, 1, 10, 0, 0, 1, 1)
	var lout: PackedInt32Array = sim.call("notice", 4 * 256, 1, 1, 10, 0, 0, 1, 0)
	if watch[0] <= lout[0]:
		wrong.append("the Watch reads you no better than anybody (%d, %d)" % [watch[0], lout[0]])

	# the street: two people, one in front of you under a lamp, one with his back to you in the dark
	var ring := Ring.new()
	if not ring.bind(sim):
		wrong.append("the ring won't bind")
	var street := Street.new()
	street.ring = ring
	street.steel = steel
	world.add_child(street)
	var near := Node3D.new()
	world.add_child(near)
	near.global_position = Vector3(0, 0, 1.0)
	near.rotation.y = PI          # facing -z, at you
	var far := Node3D.new()
	world.add_child(far)
	far.global_position = Vector3(0, 0, -5.0)
	far.rotation.y = PI           # facing -z too: you're behind him
	street._people = [{"node": near, "tags": {}}, {"node": far, "tags": {}}]
	street._player = player
	street._sight = [0, 1]
	var lit := [70]   # in an array, so the lambda reads it as it changes
	street.light_on = func() -> int: return lit[0]
	street.noise = 30
	var eyes := street.made_out(0)
	if eyes != [0, 1]:
		wrong.append("upright, walking, lit: made out by %s, not both" % [eyes])
	lit[0] = 0
	street.noise = 0
	street.crouched = true
	eyes = street.made_out(0)
	if eyes != [0]:
		wrong.append("crouched and still in the dark: made out by %s, not just the one in your face" % [eyes])
	if street.made_out(18).size() < eyes.size():
		wrong.append("a probe in the lock made you harder to see")

	# under the ward: a knife with his back to you, close. Upright he hears you; crouched he doesn't
	for crouched in [false, true]:
		var s2 := Steel.open(player, cam, func(_a: Variant = null) -> void: pass, "stealth_check", "Stealth check")
		world.add_child(s2)
		var man := Node3D.new()
		world.add_child(man)
		man.global_position = Vector3(10, 0, 10)
		man.rotation.y = 0.0      # facing +z
		player.global_position = Vector3(10, 0, 8.9)   # behind him, a step and a bit
		s2.add_foe(0, man, null, "a sleeve-knife", {"kind": "knife"}, null)
		s2.crouched = crouched
		for t in 30:
			s2.step(false, false, false, false)
		if bool(s2.foes[0]["awake"]) == crouched:
			wrong.append("%s behind a knife and he %s" % ["crouched" if crouched else "upright",
					"woke" if crouched else "never heard you"])
		s2.queue_free()
		man.queue_free()

	if wrong.is_empty():
		print("stealth check: ok")
		quit(0)
	else:
		for w in wrong:
			print("stealth check: ", w)
		quit(1)
