extends SceneTree
## Do the roofs hold (game/climb.gd)? No cell's art: a yard of plain blocks with the sim's own rules
## across the bridge (gdext_vertical.cpp), and then the east end's own boards out of its cell file.
##
##     godot --headless --path godot --script res://tools/climb_check.gd
##
## The landings first, straight off the sim: a storey 7, two 50, three 109 (sim/human_scale.hpp's
## own three), less taught and less into water. Then a body in a yard: up a 2.3 m shed with Space
## (wind spent, a use of SKYRUNNING), not up a 5 m wall (that's a jump), not up anything winded
## ("NO WIND LEFT FOR THE CLIMB."), up the shed again just by walking into it, but not crouched.
## Up the loft onto the boards: a roof run on the ledger, nobody saw it, the roofs 2 warmer. Over
## the gap: "OVER 3 TILES.", on the far loft, no second run at the same height. Off the edge:
## "DOWN 2 LEVELS. - 4M - N HURT" with N the sim's and off your blood. Then the roofs' rung: four
## tiles of reach and a softer landing. Last, the east end's own shed and lofts out of
## licensed/scenes/east_end.json, walked the same way.
## Says "climb check: ok" or what was wrong, exit 1 if anything was.

const DT := 1.0 / 60.0

var wrong: PackedStringArray = []
var world: Node3D
var player: CharacterBody3D
var climb: Climb
var held := {"jump": false, "crouched": false}
var wish := Vector3.ZERO


func _init() -> void:
	_run.call_deferred()


func _block(parent: Node3D, x0: float, y0: float, z0: float, x1: float, y1: float, z1: float) -> void:
	var b := StaticBody3D.new()
	var cs := CollisionShape3D.new()
	var box := BoxShape3D.new()
	box.size = Vector3(x1 - x0, y1 - y0, z1 - z0)
	cs.shape = box
	b.position = Vector3((x0 + x1) / 2.0, (y0 + y1) / 2.0, (z0 + z1) / 2.0)
	b.add_child(cs)
	parent.add_child(b)


## The scene's own body: the same capsule, the same feet.
func _body() -> CharacterBody3D:
	var p := CharacterBody3D.new()
	var cs := CollisionShape3D.new()
	var cap := CapsuleShape3D.new()
	cap.radius = 0.32
	cap.height = 1.8
	cs.shape = cap
	cs.position.y = 0.9
	p.add_child(cs)
	p.collision_mask = 3
	p.floor_snap_length = 0.35
	p.floor_max_angle = deg_to_rad(50.0)
	return p


## One physics frame the way the scene runs it: the mover first, and if it didn't take the feet,
## the scene's walk and its jump.
func _frame() -> void:
	await physics_frame
	var at := {"player": player, "wish": wish, "speed": 3.4, "run": false, "crouched": held["crouched"],
		"jump": held["jump"], "cell": "", "scene": null}
	if climb.move(at, DT):
		return
	var v := player.velocity
	v.x = move_toward(v.x, wish.x * 3.4, 14.0 * DT * 3.4)
	v.z = move_toward(v.z, wish.z * 3.4, 14.0 * DT * 3.4)
	if player.is_on_floor():
		v.y = 4.6 if held["jump"] else -0.5
	else:
		v.y -= 14.0 * DT
	player.velocity = v
	player.move_and_slide()


func _frames(n: int) -> void:
	for i in n:
		await _frame()


## Stand at `at` facing `yaw`, still, feet on whatever's under it.
func _stand(at: Vector3, yaw: float) -> void:
	player.global_position = at
	player.rotation.y = yaw
	player.velocity = Vector3.ZERO
	wish = Vector3.ZERO
	held["jump"] = false
	await _frames(20)


## Space, once, and long enough for whatever it started to finish.
func _press(settle: int = 90) -> void:
	held["jump"] = true
	await _frame()
	held["jump"] = false
	await _frames(settle)


func _run() -> void:
	Hooks.reset()
	world = Node3D.new()
	root.add_child(world)
	player = _body()
	world.add_child(player)
	var cam := Camera3D.new()
	player.add_child(cam)
	var steel := Steel.open(player, cam, func(_a: Variant = null) -> void: pass, "climb_check", "Climb check")
	if steel == null:
		print("climb check: no sim -- %s" % SimBridge.why)
		quit(1)
		return
	world.add_child(steel)
	var sim := steel.sim
	if not sim.has_method("vertical_rules"):
		print("climb check: the dll has no vertical_rules -- build it again")
		quit(1)
		return
	var ring := Ring.new()
	ring.bind(sim)
	var crimes := ring.crimes
	var sheet := Sheet.new()
	sheet.start = {"origin": "hesk"}
	sheet.bind(sim)
	var standing := Standing.new()
	standing.sheet = sheet
	if not standing.bind(sim):
		wrong.append("the standings won't bind")
	climb = Climb.new()
	climb.steel = steel
	climb.sheet = sheet
	climb.standing = standing
	climb.crimes = crimes
	climb.cell = "yard"
	if not climb.bind(sim):
		wrong.append("climb won't bind")
	world.add_child(climb)
	climb.open_cell()
	_landings(sim)
	await _yard(steel, sim, crimes, standing, sheet)
	await _east_end(steel, sim, crimes)
	if wrong.is_empty():
		print("climb check: ok")
		quit(0)
	else:
		for w in wrong:
			print("climb check: ", w)
		quit(1)


# ---------------------------------------------------------------- the sim's sums
func _landings(sim: Object) -> void:
	var r: PackedInt32Array = sim.call("vertical_rules")
	print("rules: tile %d mm, storey %d mm, reach %d tiles, %d steps a tile, arc %d mm, haul %d steps, wind %d/%d/%d" % [
			r[Climb.Rule.MM_TILE], r[Climb.Rule.MM_BAND], r[Climb.Rule.LEAP_TILES], r[Climb.Rule.LEAP_STEPS_TILE],
			r[Climb.Rule.LEAP_ARC_MM], r[Climb.Rule.HAUL_STEPS], r[Climb.Rule.JUMP_POINTS], r[Climb.Rule.HAUL_POINTS],
			r[Climb.Rule.LEAP_POINTS]])
	if r[Climb.Rule.MM_BAND] != 2700 or r[Climb.Rule.LEAP_TILES] != 3 or r[Climb.Rule.HAUL_STEPS] != 32 \
			or r[Climb.Rule.MAX_DROP_BANDS] != 3 or r[Climb.Rule.LEAP_STEPS_TILE] != 8:
		wrong.append("the rules aren't the old build's: %s" % [r])
	var want := {2700: 7, 5400: 50, 8100: 109}   # human_scale.hpp: 1 storey, 2, 3
	for mm: int in want:
		var v: PackedInt32Array = sim.call("vertical_land", mm, 0, 0, 0)
		print("a %d mm fall: %d hurt, %d storeys, dip %d mm" % [mm, v[0], v[3], v[2]])
		if v[0] != want[mm]:
			wrong.append("a %d mm fall cost %d, the old build's is %d" % [mm, v[0], want[mm]])
	var free: PackedInt32Array = sim.call("vertical_land", 1500, 0, 0, 0)
	var taught: PackedInt32Array = sim.call("vertical_land", 5400, 0, 1, 0)
	var wet: PackedInt32Array = sim.call("vertical_land", 5400, 1, 0, 0)
	print("1.5 m: %d; two storeys taught: %d, into water: %d" % [free[0], taught[0], wet[0]])
	if free[0] != 0 or taught[0] >= 50 or wet[0] >= 50 or taught[1] != 2600 or wet[1] != 3300:
		wrong.append("the cushions are off: free %s, taught %s, wet %s" % [free, taught, wet])
	var reach: PackedInt32Array = sim.call("vertical_reach", 0)
	var rung: PackedInt32Array = sim.call("vertical_reach", 1)
	if reach[0] != 3 or reach[1] != 1 or rung[0] != 4 or rung[1] != 2:
		wrong.append("reach untaught %s, taught %s (want 3/1 and 4/2)" % [reach, rung])


# ---------------------------------------------------------------- a yard of blocks
## The ground, a 2.3 m shed, a 5 m wall, a loft at 4.6 with its top a roof, a 1.8 m gap, the same
## loft again, and a 3 m wall with a beam over it.
func _yard(steel: Steel, sim: Object, crimes: Crimes, standing: Standing, sheet: Sheet) -> void:
	var yard := Node3D.new()
	world.add_child(yard)
	_block(yard, -30, -1, -30, 30, 0, 30)
	_block(yard, -2, 0, -6, 2, 2.3, -4)          # the shed, its face at z -4
	_block(yard, 6, 0, -6, 10, 5.0, -4)          # a wall
	_block(yard, -2, 0, -9, 2, 4.6, -6)          # the loft, its face over the shed at z -6
	_block(yard, -2, 0, -14, 2, 4.6, -10.8)      # over the gap, the far one
	climb.roofs = [{"name": "loft", "box": [-2, -9, 2, -6], "y": [4.6, 4.6]},
			{"name": "far", "box": [-2, -14, 2, -10.8], "y": [4.6, 4.6]}]
	await _frames(4)

	# up the shed with Space
	await _stand(Vector3(0, 0.05, -3.4), 0.0)
	var wind0: PackedInt32Array = sim.call("wind_step", 0, 0)
	var uses0 := int(sheet.row(Climb.SKILL).get("uses", 0))
	await _press(60)
	var wind1: PackedInt32Array = sim.call("wind_step", 0, 0)
	print("up the shed: at %s, %s, wind %d -> %d" % [player.global_position.snappedf(0.01), climb.last, wind0[0], wind1[0]])
	if absf(player.global_position.y - 2.3) > 0.1 or climb.last["move"] != "haul":
		wrong.append("Space at a 2.3 m shed left you at %s (%s)" % [player.global_position, climb.last])
	if wind1[0] >= wind0[0]:
		wrong.append("the haul cost no wind (%d -> %d)" % [wind0[0], wind1[0]])
	if int(sheet.row(Climb.SKILL).get("uses", 0)) <= uses0 and int(sheet.row(Climb.SKILL).get("level", 0)) == 0:
		wrong.append("the haul wasn't a use of SKYRUNNING")
	if steel.said != "UP ONTO THE LEDGE.":
		wrong.append("the haul said '%s'" % steel.said)

	# not up a wall twice that tall: that's a jump
	await _stand(Vector3(8, 0.05, -3.4), 0.0)
	held["jump"] = true
	await _frame()
	await _frame()
	held["jump"] = false
	var hopped := player.velocity.y > 1.0 or player.global_position.y > 0.1
	await _frames(70)
	print("a 5 m wall: %s, hopped %s, at %s" % [climb.last["refused"], hopped, player.global_position.snappedf(0.01)])
	if player.global_position.y > 0.3 or not hopped:
		wrong.append("Space at a 5 m wall: %s, hopped %s" % [climb.last, hopped])

	# winded, nothing hauls, and it says so
	await _stand(Vector3(0, 0.05, -3.4), 0.0)
	sim.call("wind_spend", 10000)
	await _press(40)
	print("winded: %s, '%s'" % [climb.last["refused"], steel.said])
	if player.global_position.y > 1.0 or steel.said != "NO WIND LEFT FOR THE CLIMB.":
		wrong.append("a winded haul went, or said '%s'" % steel.said)
	sim.call("wind_reset", 40, 40, 40)

	# walked into: up it, no key. Crouched: no
	await _stand(Vector3(0, 0.05, -3.0), 0.0)
	held["crouched"] = true
	wish = Vector3(0, 0, -1)
	await _frames(60)
	if player.global_position.y > 1.0:
		wrong.append("crouched, walking into the shed hauled you up it")
	held["crouched"] = false
	await _frames(70)
	wish = Vector3.ZERO
	print("walked into the shed: at %s" % [player.global_position.snappedf(0.01)])
	if absf(player.global_position.y - 2.3) > 0.1:
		wrong.append("walking into the shed didn't take you up it (%s)" % player.global_position)

	# up the loft onto the boards: a roof run
	var runs := crimes.tally(Crimes.Act.ROOF_RUN)
	var heat := crimes.heat()
	var roofs := standing.standing(Climb.ROOFS)
	await _stand(Vector3(0, 2.35, -5.4), 0.0)
	await _press(60)
	print("up the loft: at %s, %s; roof runs %d -> %d, heat %d -> %d, the roofs %d -> %d" % [
			player.global_position.snappedf(0.01), climb.last, runs, crimes.tally(Crimes.Act.ROOF_RUN), heat,
			crimes.heat(), roofs, standing.standing(Climb.ROOFS)])
	if absf(player.global_position.y - 4.6) > 0.1:
		wrong.append("Space at the loft from the shed left you at %s" % player.global_position)
	if crimes.tally(Crimes.Act.ROOF_RUN) != runs + 1 or crimes.heat() != heat or not climb.last["roof_run"]:
		wrong.append("up on the boards: %d roof runs from %d, heat %d from %d" % [crimes.tally(Crimes.Act.ROOF_RUN), runs,
				crimes.heat(), heat])
	if standing.standing(Climb.ROOFS) - roofs != crimes.rule[Crimes.Rule.STANDING_ROOF_RUN]:
		wrong.append("the roofs moved %d on a roof run, not %d" % [standing.standing(Climb.ROOFS) - roofs,
				crimes.rule[Crimes.Rule.STANDING_ROOF_RUN]])

	# over the gap
	await _stand(Vector3(0, 4.65, -8.6), 0.0)
	var leap_wind: PackedInt32Array = sim.call("wind_step", 0, 0)
	held["jump"] = true
	await _frame()
	held["jump"] = false
	var said := steel.said
	var mid := false
	for i in 30:
		await _frame()
		mid = mid or climb.busy()
	await _frames(30)
	var after_leap: PackedInt32Array = sim.call("wind_step", 0, 0)
	print("over the gap: '%s', in the air %s, at %s, wind %d -> %d, %s" % [said, mid, player.global_position.snappedf(0.01),
			leap_wind[0], after_leap[0], climb.last])
	if said != "OVER 3 TILES." or player.global_position.z > -10.9 or absf(player.global_position.y - 4.6) > 0.1:
		wrong.append("the leap: '%s', ended at %s" % [said, player.global_position])
	if crimes.tally(Crimes.Act.ROOF_RUN) != runs + 1:
		wrong.append("a second roof the same height was another roof run")
	if after_leap[0] >= leap_wind[0]:
		wrong.append("the leap cost no wind")

	# off the far edge: the yard's a storey and a bit down, so it's a leap down, the old build's second
	# pass (a body dropping out of a jump doesn't choose its roof), and the landing's charged
	steel.hp = steel.hp_max
	var hp := steel.hp
	await _stand(Vector3(1.7, 4.65, -12.0), -PI / 2.0)
	held["jump"] = true
	await _frame()
	held["jump"] = false
	var off_said := steel.said
	await _frames(120)
	var fell: PackedInt32Array = sim.call("vertical_land", climb.last["fell_mm"], 0, 0, steel.dial)
	print("off the edge: '%s', hp %d -> %d, at %s, %s" % [off_said, hp, steel.hp, player.global_position.snappedf(0.01),
			climb.last])
	if off_said != "OVER 1 TILE." or player.global_position.y > 0.2 or player.global_position.x < 2.3:
		wrong.append("Space at the loft's edge: '%s', to %s" % [off_said, player.global_position])
	elif hp - steel.hp != fell[0] or fell[0] < 30 or climb.last["fell_mm"] < 4400:
		wrong.append("the leap down took %d (the sim says %d for %d mm)" % [hp - steel.hp, fell[0], climb.last["fell_mm"]])

	# winded, there's no leap in you: Space lets you down off the edge instead
	steel.hp = steel.hp_max
	hp = steel.hp
	await _stand(Vector3(1.7, 4.65, -12.0), -PI / 2.0)
	sim.call("wind_spend", 10000)
	await _press(120)
	sim.call("wind_reset", 40, 40, 40)
	fell = sim.call("vertical_land", climb.last["fell_mm"], 0, 0, steel.dial)
	print("winded off the edge: '%s', hp %d -> %d, at %s, %s" % [steel.said, hp, steel.hp,
			player.global_position.snappedf(0.01), climb.last])
	if player.global_position.y > 0.2 or climb.last["move"] != "drop":
		wrong.append("winded, Space at the loft's edge didn't put you down: %s" % [climb.last])
	elif not steel.said.begins_with("DOWN 2 LEVELS. - 4M - %d HURT" % fell[0]) or hp - steel.hp != fell[0] or fell[0] < 30:
		wrong.append("the drop said '%s' and took %d (the sim says %d for %d mm)" % [steel.said, hp - steel.hp, fell[0],
				climb.last["fell_mm"]])

	# a beam over a 2 m wall: you can't stand up into it
	_block(yard, -12, 0, -6, -8, 2.0, -4)
	_block(yard, -12, 2.8, -3.6, -8, 3.0, -2.0)
	await _frames(3)
	await _stand(Vector3(-10, 0.05, -3.4), 0.0)
	await _press(40)
	print("under a beam: %s at %s" % [climb.last["refused"], player.global_position.snappedf(0.01)])
	if player.global_position.y > 1.5:
		wrong.append("hauled up through a beam overhead")

	# the roofs' rung: four tiles, and a softer landing
	sim.call("skills_add", "skyrunning".to_utf8_buffer(), 6)
	standing.add(Climb.ROOFS, 30)
	sim.call("standing_join", Climb.ROOFS.to_utf8_buffer())
	if not climb.taught():
		wrong.append("joining the roofs didn't give the roof rung: %s" % [standing.row(Climb.ROOFS)])
	var r: PackedInt32Array = climb.reach()
	print("on the roofs' rung: reach %d tiles, %d storeys safe" % [r[0], r[1]])
	if r[0] != 4 or r[1] != 2:
		wrong.append("the roofs' rung gave reach %s" % [r])
	yard.queue_free()
	await _frames(3)


# ---------------------------------------------------------------- the east end's boards
## The cell's own blocks round the back lane, and the same walk: up the coal shed, up the first
## loft (a roof run), over to the second, and off it into the lane.
func _east_end(steel: Steel, sim: Object, crimes: Crimes) -> void:
	var path := "res://licensed/scenes/east_end.json"
	if not FileAccess.file_exists(path):
		print("east end: no licensed cell here, the yard will have to do")
		return
	var doc: Dictionary = JSON.parse_string(FileAccess.get_file_as_string(path))
	var roofs: Array = doc.get("roofs", [])
	if roofs.size() < 2:
		wrong.append("the east end marks %d roofs" % roofs.size())
		return
	var near := AABB(Vector3(96, -6, 0), Vector3(24, 20, 16))
	var lane := Node3D.new()
	world.add_child(lane)
	var n := 0
	for p: Dictionary in doc.get("prims", []):
		if p.has("hung"):
			continue
		var a: Array = p["x"]
		var xf := Transform3D(Vector3(a[0], a[1], a[2]), Vector3(a[3], a[4], a[5]), Vector3(a[6], a[7], a[8]),
				Vector3(a[9], a[10], a[11]))
		var size := Vector3(p["size"][0], p["size"][1], p["size"][2])
		if not near.intersects(xf * AABB(-size / 2.0, size)):
			continue
		var b := StaticBody3D.new()
		var cs := CollisionShape3D.new()
		var box := BoxShape3D.new()
		box.size = size
		cs.shape = box
		b.transform = xf
		b.add_child(cs)
		lane.add_child(b)
		n += 1
	climb.roofs = roofs
	climb.cell = "east_end"
	await _frames(4)
	var foot := Vector3.ZERO
	for pl: Dictionary in doc.get("places", []):
		if pl["name"] == "boards.foot":
			foot = Vector3(pl["pos"][0], pl["pos"][1], pl["pos"][2])
	var runs := crimes.tally(Crimes.Act.ROOF_RUN)
	# from the lane, walk north at the shed and Space it
	await _stand(foot + Vector3(0, 0.05, 0), PI)
	wish = Vector3(0, 0, 1)
	await _frames(40)
	wish = Vector3.ZERO
	await _frames(2)
	await _press(60)
	var on_shed := player.global_position
	# east at the loft
	player.rotation.y = -PI / 2.0
	wish = Vector3(1, 0, 0)
	await _frames(40)
	wish = Vector3.ZERO
	await _press(60)
	var on_loft := player.global_position
	# to the loft's east edge, and over
	await _stand(Vector3(108.65, on_loft.y + 0.05, 9.0), -PI / 2.0)
	held["jump"] = true
	await _frame()
	held["jump"] = false
	var said := steel.said
	await _frames(60)
	var over := player.global_position
	# to the far one's lane edge, and off it
	await _stand(Vector3(112.0, over.y + 0.05, 7.95), 0.0)
	held["jump"] = true
	await _frame()
	held["jump"] = false
	var off := steel.said
	await _frames(120)
	var down := player.global_position
	print("east end: %d blocks; shed %s, loft %s, '%s' to %s, down to %s ('%s'); roof runs %d -> %d" % [n,
			on_shed.snappedf(0.01), on_loft.snappedf(0.01), said, over.snappedf(0.01), down.snappedf(0.01), off,
			runs, crimes.tally(Crimes.Act.ROOF_RUN)])
	if absf(on_shed.y - 4.7) > 0.15:
		wrong.append("east end: the coal shed didn't take (%s)" % on_shed)
	if absf(on_loft.y - 7.0) > 0.15:
		wrong.append("east end: the first loft didn't take (%s)" % on_loft)
	if not said.begins_with("OVER") or over.x < 110.8 or absf(over.y - 7.0) > 0.15:
		wrong.append("east end: the leap to the second loft: '%s' to %s" % [said, over])
	if crimes.tally(Crimes.Act.ROOF_RUN) != runs + 1:
		wrong.append("east end: %d roof runs on the boards, want 1" % (crimes.tally(Crimes.Act.ROOF_RUN) - runs))
	if absf(down.y - 2.4) > 0.15 or off != "OVER 1 TILE.":
		wrong.append("east end: off the far loft to %s, '%s'" % [down, off])
	lane.queue_free()
