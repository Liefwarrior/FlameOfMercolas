extends SceneTree
## Is the sim that's been built the one these scripts can talk to?
##
##     godot --headless --path godot --script res://tools/sim_check.gd
##
## Hands it a map small enough to check by hand -- three squares of floor, the third a ramp,
## three more a level up -- and asks the things the game asks. Then the fight's rules: the
## numbers the rhythm runs on, the wind pool, and a few hundred blows whose answers are known
## from the roll (a knife does 11 to 13, twice that thrown hard, and misses one roll in eight
## on a full pool). tools/build_sim.ps1 runs this last. Says "sim check: ok" or what was wrong, and exits 1 if anything was.

const Bridge := preload("res://game/sim_bridge.gd")   # by path, so this runs before any import has
# the sim's own numbers (content::TileForm, and what step_band says for "no")
const O := 1
const F := 2
const R := 4
const NONE := -9999


func _init() -> void:
	var wrong: PackedStringArray = []
	var sim := Bridge.open()
	if sim == null:
		print("sim check: no sim -- %s" % Bridge.why)
		quit(1)
		return
	# 6 east, 3 south, 4 up. The row that matters is south = 1.
	var sx := 6
	var sy := 3
	var sz := 4
	var forms := PackedByteArray()
	forms.resize(sx * sy * sz)
	forms.fill(O)
	for x in 3:
		forms[x + 1 * sx + 0 * sx * sy] = R if x == 2 else F
	for x in range(3, 6):
		forms[x + 1 * sx + 1 * sx * sy] = F
	var stands := int(sim.call("load_map", sx, sy, sz, forms))
	if stands != 6:
		wrong.append("it stands on %d squares of 6" % stands)
	var asks := [
		[[0, 1, 0, 1, 1], 0, "along the flat"],
		[[2, 1, 0, 3, 1], 1, "up off the ramp"],
		[[3, 1, 1, 2, 1], 0, "back down onto it"],
		[[1, 1, 0, 1, 0], NONE, "onto a square with no floor"],
		[[0, 1, 0, -1, 1], NONE, "off the edge of the map"],
	]
	for a: Array in asks:
		var got := int(sim.callv("step_band", a[0]))
		if got != a[1]:
			wrong.append("%s: step_band%s said %d, should be %d" % [a[2], a[0], got, a[1]])
	if int(sim.call("standable", 4, 1, 1)) != 1 or int(sim.call("standable", 4, 1, 0)) != 0:
		wrong.append("standable is wrong about the upper floor")
	var way: PackedInt32Array = sim.call("find", 0, 1, 0, 5, 1, 1, 0)
	if int(sim.call("found")) != 1 or way != PackedInt32Array([1, 1, 0, 2, 1, 0, 3, 1, 1, 4, 1, 1, 5, 1, 1]):
		wrong.append("find went %s" % [way])
	sim.call("find", 0, 1, 0, 0, 0, 0, 0)
	if int(sim.call("found")) != 0:
		wrong.append("find found a way to a square nobody can stand on")
	wrong.append_array(_the_fight(sim))
	# made and dropped a lot of times: Godot counts these, and a miscount shows up as a crash
	# here or as leaks in --verbose
	for i in 2000:
		var other := Bridge.open()
		other.call("load_map", sx, sy, sz, forms)
	if wrong.is_empty():
		print("sim check: ok (abi %d)" % int(sim.call("abi")))
	else:
		print("sim check: WRONG\n  " + "\n  ".join(wrong))
	sim = null
	quit(0 if wrong.is_empty() else 1)


## The fight's rules, asked the way game/steel.gd asks them.
func _the_fight(sim: Object) -> PackedStringArray:
	var wrong: PackedStringArray = []
	var rules: PackedInt32Array = sim.call("rules")
	var known := {0: 60, 1: 15, 2: 36, 3: 256, 4: 512, 5: 320, 6: 54, 10: 320, 12: 66, 23: 900}
	if rules.size() != 24:
		wrong.append("rules() gave %d numbers, the scripts name 24" % rules.size())
		return wrong
	for i: int in known:
		if rules[i] != known[i]:
			wrong.append("rule %d is %d, should be %d" % [i, rules[i], known[i]])
	var under: PackedInt32Array = sim.call("under_rules")
	if under.size() != 14 or under[0] != 6 or under[1] != 2 or under[3] != 90 or under[7] != 36 \
			or under[8] != 30 or under[10] != 90:
		wrong.append("the Outfall's clock is %s" % [under])
	var wind: PackedInt32Array = sim.call("wind_reset", 40, 40, 40)
	if wind != PackedInt32Array([160, 160, 0, 320]):
		wrong.append("a base sheet's wind is %s" % [wind])
	if int(sim.call("wind_spend", 10)) != 320:
		wrong.append("a swing off a full pool wasn't powered by a full pool")
	wind = sim.call("wind_step", 0, 0)
	if wind[0] != 150 or wind[3] >= 320:
		wrong.append("ten points spent left %s" % [wind])
	if int(sim.call("melee_bonus")) != 0:
		wrong.append("a base sheet's arm adds something")
	if int(sim.call("draw", 7, 1, 2, 3)) != int(sim.call("draw", 7, 1, 2, 3)) \
			or int(sim.call("draw", 7, 1, 2, 3)) == int(sim.call("draw", 7, 1, 2, 4)):
		wrong.append("draw isn't a function of its four numbers")
	var missed := 0
	var hards := 0
	for i in 400:
		var roll := int(sim.call("draw", 20261212, 0, 9, i))
		var open: PackedInt32Array = sim.call("strike", 4, 24, 24, roll, 0, 320, 256, -1)
		var hard: PackedInt32Array = sim.call("strike", 4, 24, 24, roll, 0, 320, 512, -1)
		var caught: PackedInt32Array = sim.call("strike", 4, 24, 24, roll, 0, 320, 256, 0)
		var should_miss := (roll & 7) == 0
		if (open[0] == 0) != should_miss:
			wrong.append("roll %d: landed %d" % [roll, open[0]])
			break
		if should_miss:
			missed += 1
			if open[1] != 0 or open[2] != 24:
				wrong.append("a miss did %d" % open[1])
				break
			continue
		if open[1] < 11 or open[1] > 13 or open[2] != 24 - open[1] or open[6] != 0:
			wrong.append("a knife did %s" % [open])
			break
		if hard[1] != open[1] * 2 or hard[4] != (1 if hard[1] >= 24 else 0):
			wrong.append("a knife thrown hard did %s against %s" % [hard, open])
			break
		if caught[6] != 1 or caught[1] < 1 or caught[1] >= open[1] or caught[2] != 24 - caught[1]:
			wrong.append("a guard kept %s of %s" % [caught, open])
			break
		var swing: PackedInt32Array = sim.call("npc_swing", roll, 0)
		hards += swing[0]
		if swing[2] != (30 if swing[0] == 1 else 18):
			wrong.append("an NPC's tell ran %d steps" % swing[2])
			break
	if missed < 25 or missed > 80:
		wrong.append("%d of 400 full-wind swings missed, wants about 50" % missed)
	if hards < 25 or hards > 100:
		wrong.append("%d of 400 NPC swings came hard, wants about 60" % hards)
	return wrong
