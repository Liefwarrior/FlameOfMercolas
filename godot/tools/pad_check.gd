extends SceneTree
## Does the pad stand in for the keys the way the old build laid it out (R10)? The deadzone and the
## cubic turn, the buttons in the world and on a page (out of InputMap now), a button held and let go, the quick bar's
## steps, and the keys page's own rows. No pad needed: the buttons are pressed by hand.
##
##     godot --headless --path godot --script res://tools/pad_check.gd
##
## Says "pad check: ok" or what was wrong, exit 1 if anything was.

var wrong: PackedStringArray = []


func _init() -> void:
	_run.call_deferred()


func _run() -> void:
	# the deadzone's the whole push, not an axis at a time
	if Pad.dead(Vector2(0.1, 0.1)) != Vector2.ZERO:
		wrong.append("a nudge inside the deadzone moved you")
	var diag := Pad.dead(Vector2(0.15, 0.15))
	if diag == Vector2.ZERO or not is_equal_approx(diag.x, diag.y):
		wrong.append("a small diagonal went square or nowhere: %s" % diag)
	if not is_equal_approx(Pad.dead(Vector2(0.0, -1.0)).length(), 1.0):
		wrong.append("all the way forward isn't all the way: %s" % Pad.dead(Vector2(0.0, -1.0)))
	if not is_equal_approx(Pad.dead(Vector2(0.96, 0.0)).x, 1.0):
		wrong.append("past the edge isn't counted as the edge")
	var half := Pad.dead(Vector2(0.565, 0.0)).x
	if absf(half - 0.5) > 0.01:
		wrong.append("halfway between the deadzone and the edge reads %.3f" % half)
	# the cubic: a quarter push turns at a sixty-fourth
	if not is_equal_approx(Pad.cubic(Vector2(0.25, -0.25)).x, 1.0 / 64.0) \
			or not is_equal_approx(Pad.cubic(Vector2(0.25, -0.25)).y, -1.0 / 64.0):
		wrong.append("the turn isn't cubic")
	if absf(Pad.LOOK - deg_to_rad(219.7)) > 0.01:
		wrong.append("the full turn is %.1f degrees a second" % rad_to_deg(Pad.LOOK))

	# the old build's layout, in the world
	var world := {JOY_BUTTON_A: KEY_E, JOY_BUTTON_B: KEY_CTRL, JOY_BUTTON_Y: KEY_SPACE,
			JOY_BUTTON_RIGHT_SHOULDER: KEY_C, JOY_BUTTON_DPAD_UP: KEY_J, JOY_BUTTON_START: KEY_ESCAPE,
			JOY_BUTTON_BACK: KEY_T, JOY_BUTTON_X: KEY_R, JOY_BUTTON_LEFT_SHOULDER: KEY_I,
			JOY_BUTTON_RIGHT_STICK: KEY_K, JOY_BUTTON_DPAD_DOWN: KEY_M}
	for b: JoyButton in world:
		if Pad.key_for(b, false) != world[b]:
			wrong.append("in the world button %d is %d, wants %d" % [b, Pad.key_for(b, false), world[b]])
	# and on a page
	var page := {JOY_BUTTON_A: KEY_ENTER, JOY_BUTTON_B: KEY_ESCAPE, JOY_BUTTON_START: KEY_ESCAPE,
			JOY_BUTTON_DPAD_UP: KEY_UP, JOY_BUTTON_DPAD_DOWN: KEY_DOWN, JOY_BUTTON_LEFT_SHOULDER: KEY_LEFT,
			JOY_BUTTON_RIGHT_SHOULDER: KEY_RIGHT}
	for b: JoyButton in page:
		if Pad.key_for(b, true) != page[b]:
			wrong.append("on a page button %d is %d, wants %d" % [b, Pad.key_for(b, true), page[b]])
	if Pad.key_for(JOY_BUTTON_X, true, KEY_R) != KEY_R or Pad.key_for(JOY_BUTTON_X, true) != KEY_NONE:
		wrong.append("X on a page isn't the page's own")
	# nothing in the world is doubled up on one button, and the triggers aren't buttons at all
	var seen := {}
	var in_world := Pad.world()
	for b: int in in_world:
		if seen.has(in_world[b]):
			wrong.append("two buttons in the world press %d" % in_world[b])
		seen[in_world[b]] = true
	if in_world.size() != world.size():
		wrong.append("the world has %d buttons on keys, wants %d" % [in_world.size(), world.size()])
	var steps := Pad.wheel()
	if steps.get(JOY_BUTTON_DPAD_LEFT, -1) != MOUSE_BUTTON_WHEEL_UP \
			or steps.get(JOY_BUTTON_DPAD_RIGHT, -1) != MOUSE_BUTTON_WHEEL_DOWN \
			or steps.has(JOY_BUTTON_DPAD_UP) or in_world.has(JOY_BUTTON_DPAD_LEFT):
		wrong.append("the quick bar's steps are on the wrong D-pad")
	# the D-pad and the stick walk a page with the arrows
	if Pad.arrows() != [KEY_UP, KEY_DOWN, KEY_LEFT, KEY_RIGHT]:
		wrong.append("a page's arrows aren't the arrows: %s" % [Pad.arrows()])
	# the keys page names the same buttons InputMap has
	if Pad.button_for(KEY_E) != "A" or Pad.button_for(KEY_J) != "D-pad up":
		wrong.append("E reads %s and J %s on the glass" % [Pad.button_for(KEY_E), Pad.button_for(KEY_J)])

	# a button pressed and let go presses and lets go of its key
	var pad := Pad.new()
	root.add_child(pad)
	var page_up := Pad.in_page()
	var b := JOY_BUTTON_A
	var k := Pad.key_for(b, page_up)
	pad._input(_button(b, true))
	await _settle()
	if not Input.is_physical_key_pressed(k):
		wrong.append("A down and %s isn't" % OS.get_keycode_string(k))
	pad._input(_button(b, false))
	await _settle()
	if Input.is_physical_key_pressed(k):
		wrong.append("A let go and %s's still down" % OS.get_keycode_string(k))
	# a held arrow on a page goes again
	if page_up:
		pad._input(_button(JOY_BUTTON_DPAD_DOWN, true))
		for t in 20:
			pad._process(0.05)   # a second
		pad._input(_button(JOY_BUTTON_DPAD_DOWN, false))
		await _settle()
		if pad._arrow != KEY_NONE:
			wrong.append("the D-pad let go and the arrow's still held")
		if Input.is_physical_key_pressed(KEY_DOWN):
			wrong.append("the D-pad let go and down's still down")

	if Pad.ROWS.size() < 15:
		wrong.append("the keys page only has %d rows for the pad" % Pad.ROWS.size())

	if wrong.is_empty():
		print("pad check: ok%s" % ("" if page_up else " (the world's buttons)"))
		quit(0)
	else:
		for w in wrong:
			print("pad check: ", w)
		quit(1)


func _button(b: JoyButton, down: bool) -> InputEventJoypadButton:
	var e := InputEventJoypadButton.new()
	e.button_index = b
	e.pressed = down
	return e



## A pressed key goes in with the input of a frame or two on, like a real one does.
func _settle() -> void:
	await process_frame
	await process_frame
