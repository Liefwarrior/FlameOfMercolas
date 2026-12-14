extends SceneTree
## Do the omens and the homelands' gifts go off, once a day each? No cell, no art: a fight's hand
## over the sim, a man stood in front of you, and the blows.
##
##     godot --headless --path godot --script res://tools/gifts_check.gd
##
## The day: a gift goes once and not again till the calendar turns. SHIELD DRILL takes the blow
## that'd land on your guard; the offering night leaves you on your last breath; BLOOD UP and A
## STEADY DRAW land the next blow twice; the almighty gives your wind back whole; and Hesk has
## none of them.
## Says "gifts check: ok" or what was wrong, exit 1 if anything was.

var wrong: PackedStringArray = []
var steel: Steel


func _init() -> void:
	_run.call_deferred()


func _run() -> void:
	# the day
	var g := Gifts.new()
	g.omen = "eclipse"
	g.land = "reman"
	var told: Array = []
	g.say = func(t: String, _hold: float = 2.6) -> void: told.append(t)
	if not g.take("eclipse") or g.take("eclipse") or not g.take("reman") or g.take("almighty") or g.take("mercian"):
		wrong.append("a day's gifts went %s" % [g.spent])
	g.day = 1
	if not g.ready("eclipse") or not g.ready("reman"):
		wrong.append("the calendar turned and they didn't come back")
	if told != [g.line("eclipse"), g.line("reman")] or g.line("reman") != "THE PICK HOLDS.":
		wrong.append("the glass said %s" % [told])
	if Gifts.new().has("") or Gifts.new().ready("eclipse"):
		wrong.append("Hesk has a gift")

	# a fight's hand, and a man in front of you
	var world := Node3D.new()
	root.add_child(world)
	var player := CharacterBody3D.new()
	world.add_child(player)
	var cam := Camera3D.new()
	player.add_child(cam)
	steel = Steel.open(player, cam, func(_a: Variant = null) -> void: pass, "gifts_check", "Gifts check")
	if steel == null:
		print("gifts check: no sim -- %s" % SimBridge.why)
		quit(1)
		return
	world.add_child(steel)
	var man := Node3D.new()
	world.add_child(man)
	man.position = Vector3(0.0, 0.0, -0.8)
	steel.add_foe(0, man, null, "a dockhand", {"weapon": "cudgel"}, null)
	var f: Dictionary = steel.foes[0]

	# a blow that lands, without a gift and with SHIELD DRILL
	var roll := _landing_roll(f)
	if roll < 0:
		wrong.append("no roll lands a blow")
		_done()
		return
	steel.gifts = Gifts.new()
	steel.gifts.say = func(_t: String, _hold: float = 2.6) -> void: pass
	f["roll"] = roll
	steel.hp = steel.hp_max
	steel._lands(f, true)
	var bare := steel.hp_max - steel.hp
	steel.gifts.land = "trojian"
	steel.hp = steel.hp_max
	steel._lands(f, true)
	var drilled := steel.hp_max - steel.hp
	if bare <= 0 or drilled >= bare or not steel.gifts.spent.has("trojian"):
		wrong.append("SHIELD DRILL: %d on you bare, %d drilled" % [bare, drilled])
	steel.hp = steel.hp_max
	steel._lands(f, true)
	if steel.hp_max - steel.hp != bare:
		wrong.append("SHIELD DRILL went twice in a day")

	# the offering night: a blow that'd put you down doesn't
	steel.gifts.omen = "offering_night"
	steel.hp = 1
	steel.down = false
	steel._lands(f, true)
	if steel.hp != 1 or steel.down:
		wrong.append("the offering night left you at %d, down %s" % [steel.hp, steel.down])
	steel._lands(f, true)
	if steel.hp > 0 and not steel.down:
		wrong.append("the offering night went twice in a day")
	steel.down = false

	# BLOOD UP: under half, and the next blow that lands lands twice
	steel.gifts.land = "frandian"
	steel.hp = steel.hp_max / 2 + bare / 2
	steel._lands(f, true)
	if not steel._blood:
		wrong.append("under half (%d of %d) and the blood didn't come up" % [steel.hp, steel.hp_max])
	steel.hp = steel.hp_max

	# the almighty: winded, and the wind comes back whole
	steel.gifts.omen = "almighty"
	steel.sim.call("wind_spend", 100000)
	steel.step(false, false, false, false)
	if steel.wind[2] == 1 or steel.wind[0] != steel.wind[1] or not steel.gifts.spent.has("almighty"):
		wrong.append("winded under the almighty, and the wind is %s" % [steel.wind])

	# A STEADY DRAW: a man who hadn't marked you takes it twice over
	steel.gifts.land = "mercian"
	steel._blood = false
	var before := int(f["hp_max"])
	f["awake"] = false
	f["dead"] = false
	_swing_until_landed(f)
	if not steel.gifts.spent.has("mercian"):
		wrong.append("A STEADY DRAW didn't go on a man who hadn't marked you (he has %d of %d)" % [f["hp"], before])
	_done()


## A roll the dockhand's blow lands on.
func _landing_roll(f: Dictionary) -> int:
	for roll in range(0, 4000, 37):
		var r: PackedInt32Array = steel.sim.call("strike", f["weapon"], 100, 100, roll, 0, steel.rule[Steel.Rule.TERM_FULL],
				steel.rule[Steel.Rule.CHARGE], -1)
		if r[0] != 0 and r[1] >= 4:
			return roll
	return -1


func _swing_until_landed(f: Dictionary) -> void:
	for k in 40:
		steel.gifts.spent.erase("mercian")
		f["awake"] = false
		f["dead"] = false
		f["hp"] = f["hp_max"]
		f["rally"] = 0
		steel.state = Steel.CHARGING
		steel.charge = 0
		steel.tick += 1
		steel._swing()
		if steel.gifts.spent.has("mercian"):
			return


func _done() -> void:
	if wrong.is_empty():
		print("gifts check: ok")
		quit(0)
	else:
		for w in wrong:
			print("gifts check: ", w)
		quit(1)
