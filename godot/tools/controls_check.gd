extends SceneTree
## Do the controls work? No cell, no art: a key moved onto another verb and taken off the one that
## had it, a verb's last key refused, the pad's half, the controls file written and read back,
## Reset keys, the mouse and pad settings, tap-or-hold crouch, the arrows' turn, the quick ring's
## pick, the ward's ten questions adding up the old way, the door saves turning over, a save
## deleted, and the Controls page doing all that from its rows.
##
##     godot --headless --path godot --script res://tools/controls_check.gd
##
## Says "controls check: ok" or what was wrong, exit 1 if anything was.

var wrong: PackedStringArray = []


func _init() -> void:
	_run.call_deferred()


func _key(code: Key) -> InputEventKey:
	var k := InputEventKey.new()
	k.physical_keycode = code
	k.keycode = code
	k.pressed = true
	return k


func _pad(b: JoyButton) -> InputEventJoypadButton:
	var j := InputEventJoypadButton.new()
	j.button_index = b
	j.pressed = true
	return j


func _first(action: StringName) -> Key:
	var k := Controls.keys_of(action)
	if k.is_empty() or not k[0] is InputEventKey:
		return KEY_NONE
	return (k[0] as InputEventKey).physical_keycode


func _has_key(action: StringName, code: Key) -> bool:
	for e: InputEvent in Controls.keys_of(action):
		if e is InputEventKey and (e as InputEventKey).physical_keycode == code:
			return true
	return false


func _run() -> void:
	Saves.dir = OS.get_user_data_dir().path_join("controls_check")
	DirAccess.make_dir_recursive_absolute(Saves.dir)
	for f in [Controls.path(), Saves.path(Saves.AUTO), Saves.path(Saves.OLDER), Saves.path("3")]:
		if FileAccess.file_exists(f):
			DirAccess.remove_absolute(f)
	Controls.start()
	_keys()
	_file()
	_feel()
	_hold()
	_ring()
	_quiz()
	_saves()
	await _page()
	Controls.reset_keys()
	for f in [Controls.path(), Saves.path(Saves.AUTO), Saves.path(Saves.OLDER), Saves.path("3")]:
		if FileAccess.file_exists(f):
			DirAccess.remove_absolute(f)
	if wrong.is_empty():
		print("controls check: ok")
		quit(0)
	else:
		for w in wrong:
			print("controls check: " + w)
		quit(1)


# ---------------------------------------------------------------- binding
func _keys() -> void:
	for row: Array in Controls.ROWS:
		if not InputMap.has_action(row[0]):
			wrong.append("%s is on the page but not in the project" % row[0])
		elif Controls.keys_of(row[0]).is_empty():
			wrong.append("%s ships with no key" % row[0])
	if not _has_key(&"forward", KEY_UP) or not _has_key(&"back", KEY_DOWN):
		wrong.append("the arrows aren't second keys on forward and back")
	if _first(&"turn_left") != KEY_LEFT or _first(&"look_up") != KEY_PAGEUP or _first(&"screenshot") != KEY_F12 \
			or _first(&"quick_radial") != KEY_Q:
		wrong.append("the new verbs ship on %s, %s, %s, %s" % [_first(&"turn_left"), _first(&"look_up"),
				_first(&"screenshot"), _first(&"quick_radial")])

	# a free key onto a verb: its first key goes, the second stays
	var got := Controls.bind(&"forward", _key(KEY_O))
	if not got["ok"] or _first(&"forward") != KEY_O or not _has_key(&"forward", KEY_UP) or _has_key(&"forward", KEY_W):
		wrong.append("O onto forward leaves %s (%s)" % [Controls.shown(&"forward"), got])
	if Controls.holder(_key(KEY_W)) != &"":
		wrong.append("W still belongs to %s" % Controls.holder(_key(KEY_W)))

	# one another verb has: taken off it, and said
	var jump_had := Controls.keys_of(&"vertical").size()
	got = Controls.bind(&"vertical", _key(KEY_UP))
	if not got["ok"] or _first(&"vertical") != KEY_UP or _has_key(&"forward", KEY_UP):
		wrong.append("Up onto jump leaves jump %s, forward %s" % [Controls.shown(&"vertical"), Controls.shown(&"forward")])
	if String(got["note"]) != "Up was on Walk on -- taken off it.":
		wrong.append("stealing Up says '%s'" % got["note"])
	if Controls.keys_of(&"vertical").size() != jump_had:
		wrong.append("jump's keys went from %d to %d" % [jump_had, Controls.keys_of(&"vertical").size()])

	# a verb's last key: not taken, and why
	var before := Controls.shown(&"forward")
	got = Controls.bind(&"vertical", _key(KEY_O))
	if got["ok"] or _first(&"forward") != KEY_O or not String(got["note"]).contains("all Walk on has"):
		wrong.append("taking forward's only key went %s, forward %s" % [got, Controls.shown(&"forward")])
	if Controls.shown(&"forward") != before:
		wrong.append("a refused bind still moved forward to %s" % Controls.shown(&"forward"))

	# the same key again
	got = Controls.bind(&"forward", _key(KEY_O))
	if not got["ok"] or not String(got["note"]).ends_with("already."):
		wrong.append("O onto forward twice says %s" % got)

	# a mouse button's a key; a pad button goes in the pad half, and the key half stays
	got = Controls.bind(&"interact", _mouse(MOUSE_BUTTON_MIDDLE))
	if not got["ok"] or not (Controls.keys_of(&"interact")[0] is InputEventMouseButton):
		wrong.append("the middle button onto interact leaves %s" % Controls.shown(&"interact"))
	var keys_before := Controls.keys_of(&"crouch").size()
	got = Controls.bind(&"crouch", _pad(JOY_BUTTON_Y))
	var p := Controls.pad_of(&"crouch")
	if not got["ok"] or p == null or (p as InputEventJoypadButton).button_index != JOY_BUTTON_Y \
			or Controls.keys_of(&"crouch").size() != keys_before:
		wrong.append("Y onto crouch leaves %s" % Controls.shown(&"crouch"))
	if not Controls.shown(&"crouch").contains("     "):
		wrong.append("the row doesn't show the pad half: '%s'" % Controls.shown(&"crouch"))
	got = Controls.bind(&"page_take", _key(KEY_K))
	if got["ok"]:
		wrong.append("a verb that isn't on the page took a key")


func _mouse(b: MouseButton) -> InputEventMouseButton:
	var m := InputEventMouseButton.new()
	m.button_index = b
	m.pressed = true
	return m


# ---------------------------------------------------------------- the file
func _file() -> void:
	Controls.set_setting("sensitivity", 40)
	Controls.set_setting("invert", 1)
	Controls.set_setting("deadzone", 25)
	var was := {}
	for row: Array in Controls.ROWS:
		was[row[0]] = Controls.shown(row[0])
	if not Controls.save() or not FileAccess.file_exists(Controls.path()):
		wrong.append("the controls file didn't write to %s" % Controls.path())
		return
	if not Controls.path().begins_with(Saves.dir):
		wrong.append("the file's at %s, not beside the saves" % Controls.path())
	var text := FileAccess.get_file_as_string(Controls.path())
	for line in ["bind forward O\n", "bind vertical Up", "bind interact MOUSE3", "PAD_Y", "set sensitivity 40",
			"set invert_y 1", "set pad_deadzone 25"]:
		if not text.contains(line):
			wrong.append("the file hasn't '%s'" % line)
	Controls.reset_keys()
	Controls.set_setting("sensitivity", Controls.SPEED)
	Controls.set_setting("invert", 0)
	Controls.set_setting("deadzone", Controls.DEAD)
	if _first(&"forward") != KEY_W or not _has_key(&"forward", KEY_UP) or _first(&"vertical") == KEY_UP:
		wrong.append("Reset keys leaves forward %s, jump %s" % [Controls.shown(&"forward"), Controls.shown(&"vertical")])
	Controls.load_file()
	for a: StringName in was:
		if Controls.shown(a) != was[a]:
			wrong.append("%s came back from the file as %s, not %s" % [a, Controls.shown(a), was[a]])
	if Controls.speed != 40 or not Controls.invert_y or Controls.dead != 25:
		wrong.append("the settings came back %d, %s, %d" % [Controls.speed, Controls.invert_y, Controls.dead])

	# a hand-edited file: unknown lines skipped, a verb left keyless gets its own back, a stolen
	# key comes off the verb that had it
	Controls.from_text("bind forward none\nbind nothing_like_it X\nbind map W\nbogus line\nset sensitivity 999\n")
	if _first(&"map") != KEY_W or Controls.keys_of(&"forward").is_empty():
		wrong.append("the hand-edited file leaves map %s, forward %s" % [Controls.shown(&"map"), Controls.shown(&"forward")])
	if Controls.speed != Controls.SPEED_MOST:
		wrong.append("a speed of 999 reads as %d, not the top" % Controls.speed)
	if _first(&"vertical") != KEY_SPACE:
		wrong.append("a verb the file doesn't mention moved: jump %s" % Controls.shown(&"vertical"))
	Controls.from_text("")
	Controls.reset_keys()


# ---------------------------------------------------------------- the feel
func _feel() -> void:
	Controls.set_setting("sensitivity", 14)
	Controls.set_setting("invert", 0)
	var l := Controls.look(Vector2(10, 10))
	if not is_equal_approx(l.x, 0.022) or not is_equal_approx(l.y, 0.022):
		wrong.append("14 turns 10 px into %s, not the 0.022 it always was" % l)
	Controls.set_setting("sensitivity", 28)
	Controls.set_setting("invert", 1)
	l = Controls.look(Vector2(10, 10))
	if not is_equal_approx(l.x, 0.044) or not is_equal_approx(l.y, -0.044):
		wrong.append("28 inverted turns 10 px into %s" % l)
	Controls.set_setting("sensitivity", 0)
	if Controls.speed != 1:
		wrong.append("the mouse speed goes under 1")
	Controls.set_setting("sensitivity", Controls.SPEED)
	Controls.set_setting("invert", 0)
	if Controls.speeds()[0][0] != 1 or Controls.speeds()[1][0] != 2 or Controls.speeds().back()[0] != 200:
		wrong.append("the speed row runs %s .. %s" % [Controls.speeds()[0], Controls.speeds().back()])
	Controls.set_setting("deadzone", 70)
	if Controls.dead != 60 or not is_equal_approx(Controls.dead_zone(), 0.6):
		wrong.append("a deadzone of 70 reads %d" % Controls.dead)
	Controls.set_setting("deadzone", Controls.DEAD)
	if not is_equal_approx(Pad.dead(Vector2(0.17, 0)).x, 0.0) or Pad.dead(Vector2(0.5, 0)).x <= 0.0:
		wrong.append("the pad's deadzone isn't 18%")
	# 425 a step at 60 a second is 140 degrees a second; the old look keys went half the pad's 40000
	if absf(rad_to_deg(Controls.TURN) - 140.06) > 0.1 or absf(rad_to_deg(Controls.TILT) - 109.86) > 0.1:
		wrong.append("the arrows turn %.2f and tilt %.2f degrees a second" % [rad_to_deg(Controls.TURN), rad_to_deg(Controls.TILT)])
	Input.action_press(&"turn_right")
	Input.action_press(&"look_up")
	var t := Controls.turning(0.5)
	Input.action_release(&"turn_right")
	Input.action_release(&"look_up")
	if not is_equal_approx(t.x, Controls.TURN * 0.5) or not is_equal_approx(t.y, -Controls.TILT * 0.5):
		wrong.append("right and PgUp held half a second turn %s" % t)
	if Controls.turning(1.0) != Vector2.ZERO:
		wrong.append("nothing held still turns")


func _hold() -> void:
	var h := Controls.Hold.new()
	# a tap latches
	if not h.press(false, 0) or h.let_go(true, 100) or h.let_go(false, 200) or not h.on():
		wrong.append("a tap doesn't latch crouch")
	# a press while it's latched puts it off, and letting go keeps it off
	if h.press(true, 1000) or h.let_go(false, 1100) or h.on():
		wrong.append("tapping again doesn't stand you up")
	# a hold is on while it's down and off on letting go
	if not h.press(false, 2000) or not h.on() or not h.let_go(false, 2600) or h.on():
		wrong.append("holding crouch isn't on only while held")
	# down already by something else: a press stands you up
	h.clear()
	if h.press(true, 3000):
		wrong.append("pressing while crouched by something else doesn't stand you up")
	h.let_go(false, 3900)
	if h.on():
		wrong.append("a long press that stood you up crouches you again")


func _ring() -> void:
	var want := {Vector2(0, -100): 0, Vector2(100, 0): 3, Vector2(0, 100): 5, Vector2(-100, 0): 8,
			Vector2(59, -81): 1, Vector2(-20, -100): 0, Vector2(10, 10): -1}
	for v: Vector2 in want:
		if Radial.pick(v.x, v.y, Radial.LEAN_DEAD) != want[v]:
			wrong.append("the ring picks %d for %s, not %d" % [Radial.pick(v.x, v.y, Radial.LEAN_DEAD), v, want[v]])
	var r := Radial.new()
	r.hovered = 4
	r.lean_by(Vector2(0, -500))
	if r.hovered != 0 or not is_equal_approx(r.lean.length(), Radial.LEAN_MOST):
		wrong.append("a long lean up picks %d at %s" % [r.hovered, r.lean])
	r.lean_by(Vector2(0, 150))   # back inside the dead zone: keeps it
	if r.hovered != 0:
		wrong.append("back in the middle the pick went to %d" % r.hovered)
	r.lean_stick(Vector2(0.3, 0))
	if r.hovered != 0:
		wrong.append("a stick under 0.45 moved the pick")
	r.lean_stick(Vector2(0.9, 0))
	if r.hovered != 3:
		wrong.append("the stick hard right picks %d" % r.hovered)
	r.free()


# ---------------------------------------------------------------- the ward
func _quiz() -> void:
	var q := Quiz.new()
	if not q.loaded() or q.questions.size() != 10:
		wrong.append("the ward's questions didn't load (%d)" % q.questions.size())
		return
	# answer k scores q.answers[k]'s axis; these raws have A, B, C in that order every time
	var a := func(codes: String) -> Array:
		var out: Array = []
		for ch in codes:
			for k in 3:
				if q.axis_of(out.size(), k) == ch:
					out.append(k)
					break
		return out
	var cases := [["AAAAAABBCC", "dockhand", true], ["AAAAABBBCC", "deckhand", false],
			["AAAAACCCBB", "watch_runner", false], ["AAAABBBBCC", "deckhand", false],   # a tie, the last on neither: the first of the two
			["AAAACCBBBB", "netter", false],   # a tie, the last on the mudlark: the mudlark, with the hand
			["BBBBAAAACC", "deckhand", false], ["CCCCCCAAAB", "almsbearer", true],
			["AAABBBCCCC", "stallkeep", false], ["CCCAAABBB", "netter", false]]   # nine of ten, all level: where it's heading
	for c: Array in cases:
		var v := q.tally(a.call(c[0]))
		if String(v["calling"]) != c[1] or bool(v["pure"]) != c[2]:
			wrong.append("%s comes to %s%s, not %s" % [c[0], v["calling"], " (pure)" if v["pure"] else "", c[1]])
	# a tie on the top goes to what the last answer scored
	var tie := q.tally(a.call("AAAACCBBBB"))
	if tie["dominant"] != "B":
		wrong.append("a tie between the hand and the mudlark with the last on the mudlark goes to %s" % tie["dominant"])
	if q.tally([])["calling"] != "":
		wrong.append("no answers still has a verdict")
	var seen := {}
	for n in 6:
		seen[str(Quiz.order(n))] = true
	if seen.size() != 6 or Quiz.order(6) != Quiz.order(0):
		wrong.append("the answers don't go round all six orders")


# ---------------------------------------------------------------- the saves
func _saves() -> void:
	Saves.begin_run()
	Saves.write(Saves.AUTO, {"title": "first", "who": {"name": "a"}})
	Saves.write(Saves.AUTO, {"title": "second", "who": {"name": "a"}})
	if FileAccess.file_exists(Saves.path(Saves.OLDER)):
		wrong.append("two door saves in one run made an older one")
	Saves.begin_run()
	Saves.write(Saves.AUTO, {"title": "third", "who": {"name": "a"}})
	if String(Saves.read(Saves.OLDER).get("title", "")) != "second" or String(Saves.read(Saves.AUTO).get("title", "")) != "third":
		wrong.append("a new run's first door save left older '%s', auto '%s'" % [Saves.read(Saves.OLDER).get("title", ""),
				Saves.read(Saves.AUTO).get("title", "")])
	var slots := Saves.all().map(func(s: Dictionary) -> String: return s["slot"])
	if not slots.has(Saves.OLDER):
		wrong.append("the older door save isn't listed: %s" % [slots])
	Saves.write("3", {"title": "hand", "who": {"name": "a"}})
	if not Saves.delete("3") or FileAccess.file_exists(Saves.path("3")) or Saves.delete("3"):
		wrong.append("deleting slot 3 didn't")


# ---------------------------------------------------------------- the page
func _page() -> void:
	var front := Front.new()
	root.add_child(front)
	await process_frame
	front.open_title()
	await process_frame
	if not front.row("keys").get("text", "") == "Controls":
		wrong.append("the title's row says '%s'" % front.row("keys").get("text", ""))
	front.press_id("keys")
	if front.page() != "keys":
		wrong.append("Controls opened %s" % front.page())
		return
	for row: Array in Controls.ROWS:
		if front.row("bind." + String(row[0])).is_empty():
			wrong.append("the page has no row for %s" % row[0])
	for id in ["sensitivity", "invert", "deadzone", "reset"]:
		if front.row(id).is_empty():
			wrong.append("the page has no %s row" % id)

	front.set_row("sensitivity", "30")
	if Controls.speed != 30 or not FileAccess.get_file_as_string(Controls.path()).contains("set sensitivity 30"):
		wrong.append("the speed row didn't reach the file (%d)" % Controls.speed)

	front.press_id("bind.vertical")
	if not Controls.listening:
		wrong.append("E on a key row isn't listening")
	front.hear(_key(KEY_UP))   # forward's second key
	if Controls.listening or _first(&"vertical") != KEY_UP or Controls.holder(_key(KEY_UP)) != &"vertical":
		wrong.append("Up heard for jump leaves %s" % Controls.shown(&"vertical"))
	var note := String(front._stack.back().get("note", ""))
	if note != "Up was on Walk on -- taken off it.":
		wrong.append("the page says '%s'" % note)
	front.press_id("bind.forward")
	front.hear(_key(KEY_W))   # its own key: said, nothing moved
	if not String(front._stack.back().get("note", "")).ends_with("already."):
		wrong.append("W heard for forward says '%s'" % front._stack.back().get("note", ""))
	front.press_id("bind.strafe_left")
	front.hear(_key(KEY_W))   # forward's only key now: refused
	if _first(&"forward") != KEY_W or not String(front._stack.back().get("note", "")).contains("all Walk on has"):
		wrong.append("taking forward's last key on the page left %s, '%s'" % [Controls.shown(&"forward"),
				front._stack.back().get("note", "")])
	if not FileAccess.get_file_as_string(Controls.path()).contains("bind vertical Up"):
		wrong.append("a rebind didn't save")

	front.press_id("bind.crouch")
	front.back()   # Esc: leave it be
	if Controls.listening or _first(&"crouch") != KEY_CTRL:
		wrong.append("Esc while listening changed crouch to %s" % Controls.shown(&"crouch"))
	if front.page() != "keys":
		wrong.append("Esc while listening left the page")

	front.press_id("reset")
	if _first(&"vertical") == KEY_SPACE:
		wrong.append("Reset keys went on the first E, it should ask")
	front.press_id("reset")
	if _first(&"vertical") != KEY_SPACE or String(front._stack.back().get("note", "")) != "Every key's back where it shipped.":
		wrong.append("Reset keys leaves jump %s" % Controls.shown(&"vertical"))
	if Controls.speed != 30:
		wrong.append("Reset keys moved the mouse speed")
	Controls.set_setting("sensitivity", Controls.SPEED)
	front.back()

	# the ward's questions, off the making page
	front.press_id("new")
	await process_frame
	if not front.press_id("own"):
		wrong.append("no making your own off %s" % front.page())
		return
	if not front.press_id("quiz"):
		wrong.append("no Answer for yourself on the making page")
		return
	for n in 10:
		if front.page() != "quiz":
			wrong.append("question %d is on %s" % [n + 1, front.page()])
			return
		if n == 3:   # one back, then on again
			front.back()
			if front._said.size() != 2:
				wrong.append("the one before leaves %d answered" % front._said.size())
			front.press_id("answer-0")
		front.press_id("answer-0")
	if front.page() != "verdict" or front._said.size() != 10:
		wrong.append("ten answered and it's %s with %d" % [front.page(), front._said.size()])
		return
	if front.row("take").get("right", "") != "Pure":
		wrong.append("ten hands isn't pure: %s" % front.row("take"))
	front.press_id("take")
	if front.page() != "make" or String(front._trades[int(front._who["trade"])].get("id", "")) != "dockhand":
		wrong.append("taking the calling leaves %s on %s" % [front._trades[int(front._who["trade"])].get("id", ""), front.page()])

	# delete off the load page
	front.shut()
	Saves.write("3", {"title": "hand", "who": {"name": "a"}})
	front.open_title()
	front.press_id("load")
	if not Front.erasing:
		wrong.append("the load page doesn't take Backspace")
	_point_slot(front, "3")
	front.erase()
	if not FileAccess.file_exists(Saves.path("3")):
		wrong.append("one Backspace deleted it")
	front.erase()
	if FileAccess.file_exists(Saves.path("3")) or not String(front._stack.back().get("note", "")).begins_with("Deleted: slot 3"):
		wrong.append("two Backspaces left slot 3 (%s)" % front._stack.back().get("note", ""))
	front.shut()
	if Front.erasing or Controls.listening:
		wrong.append("shutting the page left it erasing or listening")
	front.free()


func _point_slot(front: Front, slot: String) -> void:
	var rows: Array = front._stack.back()["rows"]
	for i in rows.size():
		if String(rows[i].get("slot", "")) == slot:
			front._point_at(i)
			return
	wrong.append("slot %s isn't on the load page" % slot)
