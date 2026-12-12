extends SceneTree
## The link meter (F8) and the crafting you step ashore with (R0). No cell, no art: a fight's hand
## over the sim, and C pressed over and over.
##
##     godot --headless --path godot --script res://tools/link_check.gd
##
## Knowing the mend without a lesson; the meter full at the start and its top off WIT; the mend
## opened back to back with nothing cooling, each one off the meter, till there isn't enough; the
## mend's doses coming in on the clock; the meter filling again a second at a time and over a wait;
## and all of it through a save.
## Says "link check: ok" or what was wrong, exit 1 if anything was.

const MEND := "knit_the_skin"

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
	var steel := Steel.open(player, cam, func(_a: Variant = null) -> void: pass, "link_check", "Link check")
	if steel == null:
		print("link check: no sim -- %s" % SimBridge.why)
		quit(1)
		return
	world.add_child(steel)
	var craft := steel.craft

	# the one you step ashore with
	if not craft.know(MEND) or craft.know(MEND) or craft.held != MEND or craft.quick.find(Quick.CRAFT + MEND) != 0:
		wrong.append("knowing the mend: known %s, held %s, bar %s" % [craft.known, craft.held, craft.quick.slots])
	if not craft.carries(MEND):
		wrong.append("this build can't carry the mend")

	# the meter: full, 2*WIT + 2*LINKCRAFT at the chargen base
	var m := craft.points()
	if m.y != 80 or m.x != m.y:
		wrong.append("the meter starts at %d of %d, wants 80 of 80" % [m.x, m.y])
	var cost := craft.cost(MEND)
	var sting := craft.cost("sting")
	if cost < 4 or sting < 4:
		wrong.append("the mend costs %d and a sting %d, under the floor" % [cost, sting])

	# back to back, nothing cooling, till it's short
	steel.hp = 1
	var opened := 0
	for k in 60:
		var before := craft.link
		steel.tick += 1
		steel._cast()
		if craft.link == before:
			break
		if before - craft.link != cost * 256:
			wrong.append("a cast took %d off, the mend costs %d" % [before - craft.link, cost * 256])
			break
		opened += 1
	if opened != 80 / cost:
		wrong.append("%d casts back to back off 80 at %d each" % [opened, cost])
	if craft.can_pay(MEND) or not steel.said.begins_with("NOT ENOUGH ON THE LINK"):
		wrong.append("short on the meter and it said \"%s\"" % steel.said)
	if craft.trickles.is_empty():
		wrong.append("no mend running on you after %d casts" % opened)

	# the mend's doses on the clock, and the meter coming back a second at a time
	var low := craft.link
	for k in 3600:   # a minute, at sixty steps a second
		steel.step(false, false, false, false)
	if steel.hp <= 1:
		wrong.append("a minute of the mend and you've %d" % steel.hp)
	if craft.link <= low:
		wrong.append("a minute up and about and the meter's at %d from %d" % [craft.link, low])

	# a wait fills it
	craft.rest(3600)
	if craft.link != craft.link_most:
		wrong.append("an hour's wait and the meter's at %d of %d" % [craft.link, craft.link_most])

	# through a save
	craft.link = 1000
	steel._cast()
	var kept := craft.keep()
	var back := Craft.new()
	back.take(JSON.parse_string(JSON.stringify(kept)))
	if int(back.link) != craft.link or back.known != craft.known or back.held != MEND:
		wrong.append("a save brought back %s" % [back.keep()])
	back.take({"known": [MEND], "held": MEND, "cool_until": 99})   # from before the meter
	if back.link != -1:
		wrong.append("an old save's meter came back at %d, wants it filled" % back.link)

	if wrong.is_empty():
		print("link check: ok (the mend %d, a sting %d, %d back to back)" % [cost, sting, opened])
		quit(0)
	else:
		for w in wrong:
			print("link check: ", w)
		quit(1)
