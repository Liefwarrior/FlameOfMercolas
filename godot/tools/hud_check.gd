extends SceneTree
## Does the HUD read right? No cell, no art: the compass's sums, the clock and the purse coming up
## for their news and going again, and E only acting on what's on the dot (G7).
##
##     godot --headless --path godot --script res://tools/hud_check.gd
##
## Says "hud check: ok" or what was wrong, exit 1 if anything was.

var wrong: PackedStringArray = []


func _init() -> void:
	_run.call_deferred()


func _run() -> void:
	# the compass: 0 looks north, turning left is +, east is +x
	if not is_equal_approx(Hud.facing(0.0), 0.0) or not is_equal_approx(Hud.facing(-PI * 0.5), 90.0) \
			or not is_equal_approx(Hud.facing(PI * 0.5), 270.0):
		wrong.append("facing reads %.1f, %.1f, %.1f" % [Hud.facing(0.0), Hud.facing(-PI * 0.5), Hud.facing(PI * 0.5)])
	var o := Vector3.ZERO
	if not is_equal_approx(Hud.bearing(o, Vector3(0, 0, -5)), 0.0) or not is_equal_approx(Hud.bearing(o, Vector3(5, 0, 0)), 90.0) \
			or not is_equal_approx(Hud.bearing(o, Vector3(0, 0, 5)), 180.0) or not is_equal_approx(Hud.bearing(o, Vector3(-5, 0, 0)), 270.0):
		wrong.append("the bearings are off")
	if not is_equal_approx(Hud.across(0.0, 0.0), Hud.WIDE * 0.5) or not is_equal_approx(Hud.across(90.0, 0.0), Hud.WIDE) \
			or Hud.across(180.0, 0.0) >= 0.0 or not is_equal_approx(Hud.across(350.0, 10.0), Hud.WIDE * 0.5 - Hud.WIDE * 20.0 / 180.0):
		wrong.append("the ribbon puts north at %.0f, east at %.0f, south at %.0f" % [Hud.across(0.0, 0.0),
				Hud.across(90.0, 0.0), Hud.across(180.0, 0.0)])

	# the rows: up for news, gone after
	var hud := Hud.new()
	root.add_child(hud)
	hud.hour = 17.9
	hud.coin = 40
	hud._process(0.016)
	if hud._clock.visible or hud._purse.visible:
		wrong.append("the clock or the purse is up with no news")
	hud.hour = 18.01
	hud.coin = 52
	hud._process(0.016)
	if not hud._clock.visible or hud._clock.text != "18:00" or not hud._purse.visible or hud._purse.text != "52c  +12":
		wrong.append("the news reads %s / %s" % [hud._clock.text, hud._purse.text])
	hud._process(Hud.NEWS + 0.1)
	if hud._clock.visible or hud._purse.visible:
		wrong.append("the news doesn't go")
	hud.pinned = true
	hud._process(0.016)
	if not hud._clock.visible:
		wrong.append("the clock isn't up under the pause page")
	hud.pinned = false
	hud.told_hour()
	hud._process(0.016)
	if not hud._clock.visible:
		wrong.append("a wait doesn't bring the clock up")

	# the dot: E only on what's on it
	var steel := Steel.new()
	root.add_child(steel)
	var cam := Camera3D.new()
	root.add_child(cam)
	cam.global_position = Vector3(0, 1.6, 0)
	cam.look_at(Vector3(0, 0.1, -1.4))
	steel._camera = cam
	if not steel.on_dot(Vector3(0, 0.1, -1.4), 0.32):
		wrong.append("what you're looking straight at isn't on the dot")
	if steel.on_dot(Vector3(0.6, 0.1, -1.4), 0.32):
		wrong.append("a thing beside where you're looking is on the dot")
	if steel.on_dot(Vector3(0, 0.1, 1.4), 0.32):
		wrong.append("a thing behind you is on the dot")

	if wrong.is_empty():
		print("hud check: ok")
		quit(0)
	else:
		for w in wrong:
			print("hud check: %s" % w)
		quit(1)
