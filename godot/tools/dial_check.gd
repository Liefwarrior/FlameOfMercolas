extends SceneTree
## Does the difficulty dial do what the sim says, both ways? No cell, no art: a fight's hand over
## the sim and a man stood in front of you.
##
##     godot --headless --path godot --script res://tools/dial_check.gd
##
## FAIR is the game as tuned, to the bit. BRUTAL doubles what lands on you and takes a quarter off
## what you land, GENTLE halves yours and adds half to his. A caught blow on the hard side walks to
## the hard guard's smaller end. The Outfall's tell and the tavern's wind-up stretch on the gentle
## side and shorten on the hard one. The settings page lists every stop in the sim's words.
## Says "dial check: ok" or what was wrong, exit 1 if anything was.

var wrong: PackedStringArray = []
var steel: Steel


func _init() -> void:
	_run.call_deferred()


func _run() -> void:
	var world := Node3D.new()
	root.add_child(world)
	var player := CharacterBody3D.new()
	world.add_child(player)
	var cam := Camera3D.new()
	player.add_child(cam)
	steel = Steel.open(player, cam, func(_a: Variant = null) -> void: pass, "dial_check", "Dial check")
	if steel == null:
		print("dial check: no sim -- %s" % SimBridge.why)
		quit(1)
		return
	world.add_child(steel)
	var sim: Object = steel.sim

	# the stops, and their words
	var rules: PackedInt32Array = sim.call("dial_rules")
	if rules != PackedInt32Array([-100, 100, 10]):
		wrong.append("the dial's reach is %s" % [rules])
	var front := Front.new()
	var stops: Array = front._dials()
	front.free()
	if stops.size() != 21 or stops[10] != [0, "Fair"] or String(stops[15][1]) != "Hard +50" or not String(stops[0][1]).begins_with("Gentle"):
		wrong.append("the settings page's stops are %s" % [stops])

	# a man in front of you, and a blow of his that lands
	var man := Node3D.new()
	world.add_child(man)
	man.position = Vector3(0.0, 0.0, -0.8)
	steel.add_foe(0, man, null, "a dockhand", {"weapon": "cudgel"}, null)
	var f: Dictionary = steel.foes[0]
	f["roll"] = _landing_roll(f)
	if f["roll"] < 0:
		wrong.append("no roll lands a blow")
		_done()
		return
	var fair := _on_you(f, 0)
	var brutal := _on_you(f, 100)
	var gentle := _on_you(f, -100)
	if fair <= 0 or brutal != fair * 2 or gentle != maxi(1, (fair + 1) / 2):
		wrong.append("on you: %d fair, %d brutal, %d gentle" % [fair, brutal, gentle])
	steel.guarding = true
	var caught_fair := _on_you(f, 0)
	var caught_hard := _on_you(f, 100)
	steel.guarding = false
	if caught_fair <= 0 or caught_hard != int(sim.call("dial_scale", 1, caught_fair, 100, 0)) or caught_hard >= caught_fair * 2:
		wrong.append("on your guard: %d fair, %d brutal" % [caught_fair, caught_hard])

	# a blow of yours that lands, the same roll at each end
	var at := _landing_tick(f)
	if at < 0:
		wrong.append("none of your swings landed")
	else:
		var mine := _yours(f, at, 0)
		var mine_brutal := _yours(f, at, 100)
		var mine_gentle := _yours(f, at, -100)
		if mine <= 0 or mine_brutal != int(sim.call("dial_scale", 2, mine, 100, 0)) or mine_brutal >= mine \
				or mine_gentle <= mine:
			wrong.append("yours: %d fair, %d brutal, %d gentle" % [mine, mine_brutal, mine_gentle])

	# the wind-ups
	steel.set_dial(0)
	var tell: int = steel.under[Steel.Under.TELL]
	var windup: int = steel.under[Steel.Under.WINDUP]
	steel.set_dial(50)
	var hard_tell: int = steel.under[Steel.Under.TELL]
	steel.set_dial(-100)
	if hard_tell >= tell or steel.under[Steel.Under.TELL] <= tell or steel.under[Steel.Under.WINDUP] <= windup \
			or steel.under[Steel.Under.TELL] >= steel.under[Steel.Under.WINDUP]:
		wrong.append("the Outfall's tell: %d fair, %d hard, %d gentle (wind-up %d)" % [tell, hard_tell,
				steel.under[Steel.Under.TELL], steel.under[Steel.Under.WINDUP]])
	steel.set_dial(0)
	if steel.under != steel._under0:
		wrong.append("back at FAIR and the Outfall's clock isn't the one it started with")
	if steel._dialled(3, 30) != 30:
		wrong.append("a tavern wind-up moved at FAIR")
	steel.set_dial(100)
	var short := steel._dialled(3, 30)
	steel.set_dial(-100)
	if short >= 30 or steel._dialled(3, 30) <= 30:
		wrong.append("a tavern wind-up of 30: %d brutal, %d gentle" % [short, steel._dialled(3, 30)])
	_done()


## What his landing blow takes off you, at this stop.
func _on_you(f: Dictionary, dial: int) -> int:
	steel.set_dial(dial)
	steel.hp = steel.hp_max
	steel.down = false
	steel.broken = 0
	steel._lands(f, true)
	return steel.hp_max - steel.hp


## A roll the dockhand's blow lands on, and doesn't crown.
func _landing_roll(f: Dictionary) -> int:
	for roll in range(0, 4000, 37):
		var r: PackedInt32Array = steel.sim.call("strike", f["weapon"], 100, 100, roll, 0, steel.rule[Steel.Rule.TERM_FULL],
				steel.rule[Steel.Rule.CHARGE], -1)
		if r[0] != 0 and r[1] >= 6 and r[5] == 0:
			return roll
	return -1


## A tick your swing lands on at FAIR, without killing him.
func _landing_tick(f: Dictionary) -> int:
	for t in range(1, 200):
		var d := _yours(f, t, 0)
		if d > 3 and d < int(f["hp_max"]):
			return t
	return -1


## What your swing at this tick takes off him, at this stop.
func _yours(f: Dictionary, at: int, dial: int) -> int:
	steel.set_dial(dial)
	steel.wind = steel.sim.call("wind_reset", 40, 40, 40)
	f["awake"] = true
	f["dead"] = false
	f["hp"] = f["hp_max"]
	f["guard"] = false
	f["stagger"] = 0
	f["windup"] = 0
	steel.state = Steel.CHARGING
	steel.charge = 0
	steel.tick = at
	steel.swings = 0
	steel._swing()
	return int(f["hp_max"]) - int(f["hp"])


func _done() -> void:
	if wrong.is_empty():
		print("dial check: ok")
		quit(0)
	else:
		for w in wrong:
			print("dial check: ", w)
		quit(1)
