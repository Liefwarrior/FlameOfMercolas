class_name Controls
extends Node
## The controls: which key does what, and how the mouse and the pad feel. The old build's
## ControlSettings (native/src/render/controls.hpp), its granadad-controls.cfg and its CONTROLS
## tab, on Godot's InputMap.
##
## Every key the game reads is an action in project.godot (game/actions.gd). The keys page (the
## Controls row off the title and the pause page, game/front.gd) rebinds them here, and what you
## set goes in controls.cfg in user:// -- or wherever --saves= points, beside the settings, so a
## no-hands drive never touches yours. It's plain text, one line a verb, so a hand can edit it too.
##
## The old build's rules, kept:
##   A key another verb has is taken off it, and the page says which ("Q was on Last slot -- taken
##   off it"). Two verbs on one key is a game where one of them quietly stops working.
##   Except when it's the other verb's only key: that's refused, and the page says so. (The old
##   build refused the same, without saying. A verb needs a key here even with a pad button on it,
##   since the pad presses the key -- game/pad.gd -- so a verb with only a button does nothing.)
##   A key goes in the half of the verb it belongs to: a key or a mouse button over the first key,
##   a pad button or a trigger over the pad's.
##   Reset keys puts every verb back on what it shipped with and leaves the mouse and the pad be.
##   A file that names three verbs leaves the rest as they shipped; a line this build doesn't know
##   is skipped; a verb a file leaves with no key at all gets its shipped one back.
##
## And the feel: mouse speed (the old 1..200, 14 the turn the game's always had), invert Y (the
## pad's right stick follows it), the pad deadzone (0..60 percent, 18 as shipped). Crouch is the
## old HoldToggle: tap it and it stays down, hold it and you're up again when you let go. The arrows
## turn and PgUp/PgDn tilt for whoever plays without a mouse, at the old build's rates.
##
## Made as a node in the street, it's the F12 picture (user://shots) and it holds the quick ring
## (game/radial.gd).

const FILE := "controls.cfg"
const SHOTS := "user://shots"

## Every verb the page rebinds, in the old keys page's order (moving, the hands, the pages, the
## quick bar), with what the row calls it and the line it says for itself.
const ROWS := [
	[&"forward", "Walk on", "Walk. Hold run with it to go faster."],
	[&"back", "Walk back", "Backwards, slower than you came, and with no idea what's behind you."],
	[&"strafe_left", "Step left", "Sidestep left without turning your head. Worth knowing in a doorway and in a fight."],
	[&"strafe_right", "Step right", "Sidestep right without turning your head."],
	[&"turn_left", "Turn left", "Turn on the spot. The mouse does it better; the arrows are here for playing without one."],
	[&"turn_right", "Turn right", "Turn on the spot, for whoever plays without a mouse."],
	[&"look_up", "Look up", "Tilt your head up. The mouse does it better; the key's here for playing without one."],
	[&"look_down", "Look down", "Tilt your head down -- at the rat by your boots, say -- without a mouse."],
	[&"sprint", "Run", "Hold it to run. Let go to walk. Crouched is the quiet walk."],
	[&"crouch", "Crouch", "Down on your haunches: quieter, slower, and what a hand in somebody's coat goes off. Tap it and you stay down, hold it and you're up when you let go."],
	[&"vertical", "Jump / climb", "Up onto a ledge, over a gap, down off an edge, or a jump."],
	[&"attack", "Swing", "One press brings the hands up and swings. Hold it for the hard one."],
	[&"block", "Guard", "Held, never latched. Takes the worst off what lands on you."],
	[&"cast", "Cast", "Casts the crafting in hand. It says so out loud if it can't."],
	[&"interact", "Use", "One key for everything in reach: it talks, opens, reads, takes, and by your stance, lifts."],
	[&"ring", "Ring", "Turn the ring, once it's on your hand."],
	[&"craft_next", "Next crafting", "Turn to the next crafting you know."],
	[&"menu", "Casebook", "What you've found out, and who you're after."],
	[&"journal", "Journal", "Everything you've heard of and who told you. On the casebook page the pack key turns to it too."],
	[&"pack", "Pack", "What you carry."],
	[&"sheet", "Yourself", "The sheet: your body, what you're good at, where you stand."],
	[&"work", "Work", "The jobs and errands on you, the guilds' lines, and what the quay calls you."],
	[&"grimoire", "Grimoire", "Every crafting you know: what it does, what it costs, which slot it's on."],
	[&"map", "Map", "The map of where you're stood."],
	[&"wait", "Wait", "Pass the hours somewhere safe. The pause page's Wait row is the same door."],
	[&"pause", "Pause", "Resume, wait, save, load, settings, quit."],
	[&"quick_1", "Slot 1", "Does what the first slot on the quick bar holds."],
	[&"quick_2", "Slot 2", "The second slot on the quick bar."],
	[&"quick_3", "Slot 3", "The third slot on the quick bar."],
	[&"quick_4", "Slot 4", "The fourth slot on the quick bar."],
	[&"quick_5", "Slot 5", "The fifth slot on the quick bar."],
	[&"quick_6", "Slot 6", "The sixth slot on the quick bar."],
	[&"quick_7", "Slot 7", "The seventh slot on the quick bar."],
	[&"quick_8", "Slot 8", "The eighth slot on the quick bar."],
	[&"quick_9", "Slot 9", "The ninth slot on the quick bar."],
	[&"quick_0", "Slot 10", "The tenth slot on the quick bar."],
	[&"quick_next", "Next slot", "Steps the quick bar on. The wheel does it without looking down; so does the pad's D-pad right."],
	[&"quick_prev", "Last slot", "Steps the quick bar back."],
	[&"quick_radial", "Quick ring", "Hold it for the quick slots in a ring. Lean the mouse or the stick toward one and let go to take it up."],
	[&"screenshot", "Picture", "Writes a picture of the glass into the shots folder. Not a thing you do in the game."],
	[&"fullscreen", "Full screen", "The window, or the whole screen. Same as the Window setting."],
]
## The old build's second keys that project.godot doesn't carry: the arrows walk as well as WASD.
const SECOND := {&"forward": KEY_UP, &"back": KEY_DOWN}

## Mouse speed: the old MouseSettings::sensitivity, BAM a count, and its bounds and step.
const SPEED_LEAST := 1
const SPEED_MOST := 200
const SPEED_STEP := 2
const SPEED := 14
## Radians a step of it turns for a count of the mouse: 14 is the 0.0022 a pixel the game's always had.
const PER_STEP := 0.0022 / 14.0
## The pad deadzone: PadSettings::deadzonePercent, 0..60, 18 as shipped.
const DEAD_MOST := 60
const DEAD := 18
## The arrows: sim::kTurnRate, 425 BAM a step at 60 steps a second, which is 140 degrees a second.
const TURN := 425.0 * 60.0 / 65536.0 * TAU
## PgUp and PgDn: half the pad's whole-push look rate, the old build's own.
const TILT := 40000.0 / 2.0 / 65536.0 * TAU
## A press no longer than this is a tap: the old HoldToggle's 15 steps, a quarter of a second.
const TAP_MS := 250

## Names in the file for what isn't a key on the keyboard.
const MOUSE := {MOUSE_BUTTON_LEFT: "MOUSE1", MOUSE_BUTTON_RIGHT: "MOUSE2", MOUSE_BUTTON_MIDDLE: "MOUSE3",
		MOUSE_BUTTON_XBUTTON1: "MOUSE4", MOUSE_BUTTON_XBUTTON2: "MOUSE5",
		MOUSE_BUTTON_WHEEL_UP: "WHEELUP", MOUSE_BUTTON_WHEEL_DOWN: "WHEELDOWN"}
const MOUSE_SAID := {MOUSE_BUTTON_LEFT: "Left button", MOUSE_BUTTON_RIGHT: "Right button",
		MOUSE_BUTTON_MIDDLE: "Middle button", MOUSE_BUTTON_XBUTTON1: "Side button", MOUSE_BUTTON_XBUTTON2: "Other side button",
		MOUSE_BUTTON_WHEEL_UP: "Wheel up", MOUSE_BUTTON_WHEEL_DOWN: "Wheel down"}
const PAD := {JOY_BUTTON_A: "PAD_A", JOY_BUTTON_B: "PAD_B", JOY_BUTTON_X: "PAD_X", JOY_BUTTON_Y: "PAD_Y",
		JOY_BUTTON_BACK: "PAD_BACK", JOY_BUTTON_START: "PAD_START", JOY_BUTTON_LEFT_STICK: "PAD_LS",
		JOY_BUTTON_RIGHT_STICK: "PAD_RS", JOY_BUTTON_LEFT_SHOULDER: "PAD_LB", JOY_BUTTON_RIGHT_SHOULDER: "PAD_RB",
		JOY_BUTTON_DPAD_UP: "PAD_UP", JOY_BUTTON_DPAD_DOWN: "PAD_DOWN", JOY_BUTTON_DPAD_LEFT: "PAD_LEFT",
		JOY_BUTTON_DPAD_RIGHT: "PAD_RIGHT"}
const PAD_SAID := {JOY_BUTTON_LEFT_STICK: "Left stick, pressed", JOY_BUTTON_DPAD_LEFT: "D-pad left",
		JOY_BUTTON_DPAD_RIGHT: "D-pad right"}
const TRIGGERS := {JOY_AXIS_TRIGGER_LEFT: ["PAD_LT", "Left trigger"], JOY_AXIS_TRIGGER_RIGHT: ["PAD_RT", "Right trigger"]}

static var speed := SPEED
static var invert_y := false
static var dead := DEAD
static var crouch := Hold.new()
static var listening := false     # the keys page is waiting on the next key: nothing else takes it
static var _shipped: Dictionary = {}   # verb -> its events as the project ships them, SECOND and all

var _scene: Node
var _shooting := false


## Tap or hold, one key: the old HoldToggle. A press no longer than TAP_MS latches it on; a longer
## one is on only while it's held. Pressing it while it's latched turns it off there and then, and
## it stays off till that press is let go (or holding the key that turned it off would turn it
## back on). The times are milliseconds; leave them out for now.
class Hold extends RefCounted:
	var held := false
	var latched := false
	var _cancel := false
	var _at := 0

	## The key's gone down. `on_now` is whether it's on as things stand -- something else may have
	## stood you up or put you down since -- and the answer is whether it's on after.
	func press(on_now: bool, at: int = -1) -> bool:
		if held:
			return on()
		held = true
		_at = Time.get_ticks_msec() if at < 0 else at
		_cancel = on_now
		latched = false
		return on()

	## Every frame, whether the key's still down: true the frame a hold's let go, which is the one
	## time letting go stands you up. A tap's let go and stays latched.
	func let_go(down_now: bool, at: int = -1) -> bool:
		if not held or down_now:
			return false
		held = false
		var was := _cancel
		_cancel = false
		var t := Time.get_ticks_msec() if at < 0 else at
		if t - _at <= TAP_MS and not was:
			latched = true
			return false
		return not was

	func on() -> bool:
		return latched or (held and not _cancel)

	func clear() -> void:
		held = false
		latched = false
		_cancel = false


func _init(scene: Node = null) -> void:
	_scene = scene
	process_mode = Node.PROCESS_MODE_ALWAYS
	name = "Controls"
	if scene != null:
		var ring := Radial.new()
		ring.scene = scene
		add_child(ring)


func _process(_delta: float) -> void:
	if not listening and not _shooting and InputMap.has_action(&"screenshot") \
			and Input.is_action_just_pressed(&"screenshot"):
		shoot()


## F12: what's on the glass, the frame after it's drawn, into the shots folder under the time.
func shoot() -> void:
	_shooting = true
	await RenderingServer.frame_post_draw
	_shooting = false
	var tex := get_viewport().get_texture()
	var img := tex.get_image() if tex != null else null
	if img == null or img.is_empty():
		print("shot: nothing on the glass to take")
		return
	var file := shot_path()
	DirAccess.make_dir_recursive_absolute(file.get_base_dir())
	if img.save_png(file) == OK:
		print("shot: wrote %s" % ProjectSettings.globalize_path(file))
		Sound.play("UiTick")
	else:
		print("shot: couldn't write %s" % file)


## Where the next picture goes: the date and the time, and a number after if two land in a second.
static func shot_path() -> String:
	var t := Time.get_datetime_dict_from_system()
	var stem := "shot-%04d%02d%02d-%02d%02d%02d" % [t["year"], t["month"], t["day"], t["hour"], t["minute"], t["second"]]
	var file := SHOTS.path_join(stem + ".png")
	var n := 2
	while FileAccess.file_exists(file):
		file = SHOTS.path_join("%s-%d.png" % [stem, n])
		n += 1
	return file


# ---------------------------------------------------------------- the feel
## A mouse movement as a turn: x round, y up and down, in radians, by the speed and the invert.
static func look(relative: Vector2) -> Vector2:
	return Vector2(relative.x, -relative.y if invert_y else relative.y) * float(speed) * PER_STEP


## The arrows and PgUp/PgDn this frame, the same way round as look(): x round, y down.
static func turning(delta: float) -> Vector2:
	var way := (1.0 if Actions.held(&"turn_right") else 0.0) - (1.0 if Actions.held(&"turn_left") else 0.0)
	var tilt := (1.0 if Actions.held(&"look_down") else 0.0) - (1.0 if Actions.held(&"look_up") else 0.0)
	return Vector2(way * TURN, tilt * TILT) * delta


## The deadzone as a part of the stick's whole push.
static func dead_zone() -> float:
	return float(dead) / 100.0


## A setting by its row: sensitivity, invert, deadzone.
static func setting(id: String) -> int:
	match id:
		"sensitivity":
			return speed
		"invert":
			return 1 if invert_y else 0
		"deadzone":
			return dead
	return 0


static func is_setting(id: String) -> bool:
	return id in ["sensitivity", "invert", "deadzone"]


static func set_setting(id: String, v: int) -> void:
	match id:
		"sensitivity":
			speed = clampi(v, SPEED_LEAST, SPEED_MOST)
		"invert":
			invert_y = v != 0
		"deadzone":
			dead = clampi(v, 0, DEAD_MOST)


## The mouse speed row's stops: the old slider's, two a step from 14 and 1 at the bottom.
static func speeds() -> Array:
	var out: Array = [[SPEED_LEAST, str(SPEED_LEAST)]]
	var at := SPEED_STEP
	while at <= SPEED_MOST:
		out.append([at, str(at)])
		at += SPEED_STEP
	return out


static func deadzones() -> Array:
	var out: Array = []
	for d in DEAD_MOST + 1:
		out.append([d, "%d%%" % d])
	return out


# ---------------------------------------------------------------- the keys
## Once, before anything reads a key: what the project ships is kept, then the file's laid over it.
static func start() -> void:
	ship()
	load_file()


## What every verb ships on, kept the first time, with the old build's second keys added.
static func ship() -> void:
	if not _shipped.is_empty():
		return
	for row: Array in ROWS:
		var a: StringName = row[0]
		if not InputMap.has_action(a):
			continue
		var evs: Array = []
		for e: InputEvent in InputMap.action_get_events(a):
			evs.append(e.duplicate())
		if SECOND.has(a) and not _holds(evs, _key(SECOND[a])):
			evs.append(_key(SECOND[a]))
		_shipped[a] = evs
	_put_back()


static func _put_back() -> void:
	for a: StringName in _shipped:
		InputMap.action_erase_events(a)
		for e: InputEvent in _shipped[a]:
			InputMap.action_add_event(a, e.duplicate())


## Every verb on what it shipped with. The mouse and the pad's feel stay as they are.
static func reset_keys() -> void:
	ship()
	_put_back()


static func label_of(action: StringName) -> String:
	for row: Array in ROWS:
		if row[0] == action:
			return row[1]
	return String(action)


static func rebinds(action: StringName) -> bool:
	for row: Array in ROWS:
		if row[0] == action:
			return true
	return false


## A key or a mouse button: the half of a verb a keyboard has.
static func is_key(e: InputEvent) -> bool:
	return e is InputEventKey or e is InputEventMouseButton


static func is_pad(e: InputEvent) -> bool:
	return e is InputEventJoypadButton or (e is InputEventJoypadMotion and TRIGGERS.has((e as InputEventJoypadMotion).axis))


## The verb's keys and mouse buttons, first first.
static func keys_of(action: StringName) -> Array:
	return Actions.events(action).filter(func(e: InputEvent) -> bool: return is_key(e))


## The verb's pad button or trigger, or null.
static func pad_of(action: StringName) -> InputEvent:
	for e: InputEvent in Actions.events(action):
		if is_pad(e):
			return e
	return null


## Whether two events are the same key, button or trigger.
static func same(a: InputEvent, b: InputEvent) -> bool:
	if a is InputEventKey and b is InputEventKey:
		return (a as InputEventKey).physical_keycode == (b as InputEventKey).physical_keycode
	if a is InputEventMouseButton and b is InputEventMouseButton:
		return (a as InputEventMouseButton).button_index == (b as InputEventMouseButton).button_index
	if a is InputEventJoypadButton and b is InputEventJoypadButton:
		return (a as InputEventJoypadButton).button_index == (b as InputEventJoypadButton).button_index
	if a is InputEventJoypadMotion and b is InputEventJoypadMotion:
		return (a as InputEventJoypadMotion).axis == (b as InputEventJoypadMotion).axis
	return false


static func _holds(evs: Array, e: InputEvent) -> bool:
	return evs.any(func(x: InputEvent) -> bool: return same(x, e))


## Every rebindable verb that has this key, button or trigger. Mostly one; D-pad down ships on
## two (a tap's the map, a hold's the quick ring, pad.gd sorts which).
static func holders(e: InputEvent) -> Array:
	var out: Array = []
	for row: Array in ROWS:
		if _holds(Actions.events(row[0]), e):
			out.append(row[0])
	return out


static func _take_off(action: StringName, e: InputEvent) -> void:
	for x: InputEvent in Actions.events(action):
		if same(x, e):
			InputMap.action_erase_event(action, x)


## Whether two verbs ship sharing this one: then a file that has it on both isn't a clash.
static func _ship_shared(a: StringName, b: StringName, e: InputEvent) -> bool:
	return _holds(_shipped.get(a, []), e) and _holds(_shipped.get(b, []), e)


## Which rebindable verb has this key, button or trigger: &"" if none.
static func holder(e: InputEvent) -> StringName:
	for row: Array in ROWS:
		if _holds(Actions.events(row[0]), e):
			return row[0]
	return &""


## Put a key, a mouse button, a pad button or a trigger on a verb, in its half. Whatever the verb
## had in that half goes; whatever other verb had this one loses it, unless it's that verb's only
## key, which is refused. {ok, note}: the note's what the page says about it, "" for nothing.
static func bind(action: StringName, e: InputEvent) -> Dictionary:
	if not rebinds(action) or not (is_key(e) or is_pad(e)):
		return {"ok": false, "note": ""}
	var bare := plain(e)
	var mine := keys_of(action)
	if _holds(Actions.events(action), bare) and (not is_key(bare) or same(mine[0], bare)):
		return {"ok": true, "note": "%s is on %s already." % [said(bare), label_of(action)]}
	var others := holders(bare).filter(func(a: StringName) -> bool: return a != action)
	var note := ""
	for had: StringName in others:
		if is_key(bare) and keys_of(had).size() <= 1:
			return {"ok": false, "note": "%s is all %s has. Give it another key first." % [said(bare), label_of(had)]}
	for had: StringName in others:
		_take_off(had, bare)
	if not others.is_empty():
		note = "%s was on %s -- taken off it." % [said(bare), " and ".join(others.map(func(a: StringName) -> String: return label_of(a)))]
	_set_half(action, bare)
	return {"ok": true, "note": note}


## The verb's half that `e` belongs in, set to `e`: over the first key, or over the pad's.
static func _set_half(action: StringName, e: InputEvent) -> void:
	var evs := Actions.events(action)
	var out: Array = []
	var placed := false
	for x: InputEvent in evs:
		if same(x, e):
			continue   # it's going in its own place
		if is_key(e) and is_key(x) and not placed:
			out.append(e)
			placed = true
		elif is_pad(e) and is_pad(x):
			if not placed:
				out.append(e)
				placed = true
		else:
			out.append(x)
	if not placed:
		out.append(e)
	InputMap.action_erase_events(action)
	for x: InputEvent in out:
		InputMap.action_add_event(action, x)


## Just the key, button or trigger: no modifiers, no device, nothing pressed.
static func plain(e: InputEvent) -> InputEvent:
	if e is InputEventKey:
		return _key((e as InputEventKey).physical_keycode if (e as InputEventKey).physical_keycode != KEY_NONE \
				else (e as InputEventKey).keycode)
	if e is InputEventMouseButton:
		var m := InputEventMouseButton.new()
		m.button_index = (e as InputEventMouseButton).button_index
		return m
	if e is InputEventJoypadButton:
		var b := InputEventJoypadButton.new()
		b.button_index = (e as InputEventJoypadButton).button_index
		b.device = -1
		return b
	if e is InputEventJoypadMotion:
		var t := InputEventJoypadMotion.new()
		t.axis = (e as InputEventJoypadMotion).axis
		t.axis_value = 1.0
		t.device = -1
		return t
	return e


static func _key(code: Key) -> InputEventKey:
	var k := InputEventKey.new()
	k.physical_keycode = code
	return k


## What a key, button or trigger's called on the glass: W, Ctrl, Left button, A, Right trigger.
static func said(e: InputEvent) -> String:
	if e is InputEventKey:
		var code := (e as InputEventKey).physical_keycode
		match code:
			KEY_PAGEUP: return "PgUp"
			KEY_PAGEDOWN: return "PgDn"
		return OS.get_keycode_string(code)
	if e is InputEventMouseButton:
		return String(MOUSE_SAID.get((e as InputEventMouseButton).button_index, "Mouse button"))
	if e is InputEventJoypadButton:
		var b := (e as InputEventJoypadButton).button_index
		return String(PAD_SAID.get(b, Pad.NAMES.get(b, "Pad button %d" % b)))
	if e is InputEventJoypadMotion and TRIGGERS.has((e as InputEventJoypadMotion).axis):
		return String(TRIGGERS[(e as InputEventJoypadMotion).axis][1])
	return "--"


## A verb's row on the page: its keys, then its pad half.
static func shown(action: StringName) -> String:
	var keys: Array = keys_of(action).map(func(e: InputEvent) -> String: return said(e))
	var out := ", ".join(keys) if not keys.is_empty() else "--"
	var p := pad_of(action)
	return out + ("     " + said(p) if p != null else "")


# ---------------------------------------------------------------- the file
static func path() -> String:
	return "user://" + FILE if Saves.dir == "user://saves" else Saves.dir.path_join(FILE)


## What a key's written as in the file.
static func file_name(e: InputEvent) -> String:
	if e is InputEventKey:
		return OS.get_keycode_string((e as InputEventKey).physical_keycode).replace(" ", "_")
	if e is InputEventMouseButton:
		return String(MOUSE.get((e as InputEventMouseButton).button_index, ""))
	if e is InputEventJoypadButton:
		return String(PAD.get((e as InputEventJoypadButton).button_index, ""))
	if e is InputEventJoypadMotion and TRIGGERS.has((e as InputEventJoypadMotion).axis):
		return String(TRIGGERS[(e as InputEventJoypadMotion).axis][0])
	return ""


## And read back: null for a name this build doesn't know.
static func from_file_name(word: String) -> InputEvent:
	var up := word.to_upper()
	for b: int in MOUSE:
		if MOUSE[b] == up:
			var m := InputEventMouseButton.new()
			m.button_index = b as MouseButton
			return m
	for b: int in PAD:
		if PAD[b] == up:
			var j := InputEventJoypadButton.new()
			j.button_index = b as JoyButton
			j.device = -1
			return j
	for a: int in TRIGGERS:
		if TRIGGERS[a][0] == up:
			var t := InputEventJoypadMotion.new()
			t.axis = a as JoyAxis
			t.axis_value = 1.0
			t.device = -1
			return t
	var code := OS.find_keycode_from_string(word.replace("_", " "))
	return _key(code) if code != KEY_NONE else null


## The file as text: what toText wrote in the old build, near enough.
static func to_text() -> String:
	var out := "# Granadad: The Darkstreets -- controls.\n#\n" \
			+ "# Rebind in the game (Controls, off the title or the pause page) or here; either way this\n" \
			+ "# file's what's kept. One line a verb:\n#\n#   bind <verb> <key> [more keys] [pad button]\n#\n" \
			+ "# Keys go by their names (W, Shift, Space, PageUp), the mouse is MOUSE1 to MOUSE5, WHEELUP\n" \
			+ "# and WHEELDOWN, the pad PAD_A, PAD_LB, PAD_UP, PAD_LT and so on. A verb this file doesn't\n" \
			+ "# mention keeps what it shipped with, and a line this build doesn't know is skipped.\n\n"
	for row: Array in ROWS:
		var a: StringName = row[0]
		var words: Array = []
		for e: InputEvent in keys_of(a):
			words.append(file_name(e))
		var p := pad_of(a)
		if p != null:
			words.append(file_name(p))
		words = words.filter(func(w: String) -> bool: return not w.is_empty())
		out += "bind %s %s\n" % [a, " ".join(words) if not words.is_empty() else "none"]
	out += "\nset sensitivity %d\nset invert_y %d\nset pad_deadzone %d\n" % [speed, 1 if invert_y else 0, dead]
	return out


## Read a file's text onto the keys as they shipped: every line first, taking keys off whoever
## had them, then any verb left with no key gets its shipped one back.
static func from_text(text: String) -> void:
	ship()
	_put_back()
	speed = SPEED
	invert_y = false
	dead = DEAD
	for line: String in text.split("\n"):
		var w := line.strip_edges().split(" ", false)
		if w.is_empty() or w[0].begins_with("#"):
			continue
		if w[0] == "set" and w.size() >= 3 and w[2].is_valid_int():
			match w[1]:
				"sensitivity": set_setting("sensitivity", int(w[2]))
				"invert_y": set_setting("invert", int(w[2]))
				"pad_deadzone": set_setting("deadzone", int(w[2]))
			continue
		if w[0] != "bind" or w.size() < 3 or not rebinds(StringName(w[1])):
			continue
		var a := StringName(w[1])
		var evs: Array = []
		for k in range(2, w.size()):
			var e := from_file_name(w[k]) if w[k].to_lower() != "none" else null
			if e != null and not _holds(evs, e):
				evs.append(e)
		if evs.is_empty() and w[2].to_lower() != "none":
			continue   # nothing on the line this build knows: leave the verb be
		for e: InputEvent in evs:
			for had: StringName in holders(e):
				if had != a and not _ship_shared(a, had, e):
					_take_off(had, e)
		InputMap.action_erase_events(a)
		for e: InputEvent in evs:
			InputMap.action_add_event(a, e)
	for row: Array in ROWS:   # a verb with no key can't be reached at all, pad or not
		var a: StringName = row[0]
		if keys_of(a).is_empty() and _shipped.has(a):
			var free: Array = _shipped[a].filter(func(e: InputEvent) -> bool: return is_key(e) and holders(e).is_empty())
			if free.is_empty():   # every one of them's taken: they go on anyway, off whoever can spare them
				free = _shipped[a].filter(func(e: InputEvent) -> bool: return is_key(e))
				for e: InputEvent in free:
					for had: StringName in holders(e):
						if had != a and keys_of(had).size() > 1:
							_take_off(had, e)
			for e: InputEvent in free:
				InputMap.action_add_event(a, e.duplicate())


static func load_file() -> void:
	if FileAccess.file_exists(path()):
		from_text(FileAccess.get_file_as_string(path()))


## False if the disk said no; the game carries on either way.
static func save() -> bool:
	var file := path()
	DirAccess.make_dir_recursive_absolute(file.get_base_dir())
	var f := FileAccess.open(file, FileAccess.WRITE)
	if f == null:
		push_warning("controls: can't write %s" % file)
		return false
	f.store_string(to_text())
	f.close()
	return true
