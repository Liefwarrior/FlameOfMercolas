extends SceneTree
## Is the sim that's been built the one these scripts can talk to?
##
##     godot --headless --path godot --script res://tools/sim_check.gd
##
## Hands it a map small enough to check by hand -- three squares of floor, the third a ramp,
## three more a level up -- and asks the things the game asks. tools/build_sim.ps1 runs this
## last. Says "sim check: ok" or what was wrong, and exits 1 if anything was.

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
