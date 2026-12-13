class_name Pad
extends Node
## THE PAD (R10). The old build's layout (render/controls.cpp, ControlSettings::defaults), which is
## Oblivion's: the triggers are the two hands (RT swings, LT guards), RB casts, A uses, B creeps,
## Y jumps, D-pad up's the casebook, Start's the page, Back waits, and D-pad left and right step the
## quick bar. The left stick walks and the right one looks, with the old deadzone and the cubic turn.
##
## Every button just stands in for the key it'd be on a keyboard, so everything that already takes
## a key takes the pad too and nothing has to know there's one plugged in. What a button stands in
## for goes by whether a page is up (the mouse is loose) or you're stood in the world (it's held).
## The sticks and the triggers are read straight off, by the scene, through move(), look() and
## held().
##
## My calls, for the buttons the old build left free or had on pages Godot doesn't have:
##   X turns the ring, LB opens the pack, R3 the sheet, D-pad down the map.
##   L3 runs till the stick comes back to the middle (the old build read the gait off how far the
##   stick was pushed; Godot's got a walk and a run, so push it gently to walk slow).
##   On a page: the D-pad and the left stick are the arrows, A takes, B and Start back out, the
##   bumpers are left and right, Y is Space, and X is whatever the page has as its other act.

const DEAD := 0.18               # PadSettings::deadzonePercent: ignored in the middle, the whole push not each axis
const SATURATE := 0.95           # PadSettings::saturationPercent: counts as all the way
const TRIGGER := 0.12            # PadSettings::triggerDeadzonePercent: a trigger's pulled past this
const LOOK := 40000.0 / 65536.0 * TAU   # lookBamPerSecond: about 220 degrees a second, all the way over
const FIRST := 0.4               # an arrow held on a page: the first repeat
const AGAIN := 0.12              # ...and every one after

## A button in the world: the key it stands in for.
const WORLD := {
	JOY_BUTTON_A: KEY_E,
	JOY_BUTTON_B: KEY_CTRL,
	JOY_BUTTON_Y: KEY_SPACE,
	JOY_BUTTON_X: KEY_R,
	JOY_BUTTON_RIGHT_SHOULDER: KEY_C,
	JOY_BUTTON_LEFT_SHOULDER: KEY_I,
	JOY_BUTTON_RIGHT_STICK: KEY_K,
	JOY_BUTTON_DPAD_UP: KEY_J,
	JOY_BUTTON_DPAD_DOWN: KEY_M,
	JOY_BUTTON_BACK: KEY_T,
	JOY_BUTTON_START: KEY_ESCAPE,
}
## ...and on a page.
const PAGE := {
	JOY_BUTTON_A: KEY_ENTER,
	JOY_BUTTON_B: KEY_ESCAPE,
	JOY_BUTTON_START: KEY_ESCAPE,
	JOY_BUTTON_Y: KEY_SPACE,
	JOY_BUTTON_DPAD_UP: KEY_UP,
	JOY_BUTTON_DPAD_DOWN: KEY_DOWN,
	JOY_BUTTON_DPAD_LEFT: KEY_LEFT,
	JOY_BUTTON_DPAD_RIGHT: KEY_RIGHT,
	JOY_BUTTON_LEFT_SHOULDER: KEY_LEFT,
	JOY_BUTTON_RIGHT_SHOULDER: KEY_RIGHT,
}
## What the buttons are called on the glass.
const NAMES := {
	JOY_BUTTON_A: "A", JOY_BUTTON_B: "B", JOY_BUTTON_X: "X", JOY_BUTTON_Y: "Y",
	JOY_BUTTON_LEFT_SHOULDER: "Left bumper", JOY_BUTTON_RIGHT_SHOULDER: "Right bumper",
	JOY_BUTTON_RIGHT_STICK: "Right stick, pressed", JOY_BUTTON_DPAD_UP: "D-pad up",
	JOY_BUTTON_DPAD_DOWN: "D-pad down", JOY_BUTTON_BACK: "Back", JOY_BUTTON_START: "Start",
}
## The quick bar steps like the mouse wheel.
const WHEEL := {JOY_BUTTON_DPAD_LEFT: MOUSE_BUTTON_WHEEL_UP, JOY_BUTTON_DPAD_RIGHT: MOUSE_BUTTON_WHEEL_DOWN}
const ARROWS := [KEY_UP, KEY_DOWN, KEY_LEFT, KEY_RIGHT]

## The keys page, when there's a pad plugged in.
const ROWS := [
	["Left stick", "Walk. Push it gently to go slow"], ["Left stick, pressed", "Run"], ["Right stick", "Look"],
	["A", "Speak, open, read, take"], ["B", "Crouch and creep"], ["Y", "Jump"],
	["Right trigger", "Swing. Hold it for the hard one"], ["Left trigger", "Guard"],
	["Right bumper", "Cast the crafting in hand"], ["D-pad left, right", "The quick bar"],
	["X", "Turn the ring, once it's on your hand"], ["Back", "Wait"], ["Left bumper", "What you carry"],
	["Right stick, pressed", "Yourself: the sheet"], ["D-pad up", "The casebook"], ["D-pad down", "The map"],
	["Start", "This page"], ["On a page", "D-pad or stick to pick, A to take, B to back out"],
]

var other: Callable              # the open page's other act, X on a page: the key it takes for it, KEY_NONE if none
var running := false             # L3 latched: runs till the stick comes back to the middle
var _held := {}                  # a button -> the key it pressed, so it's let go of the same one
var _arrow := KEY_NONE           # the arrow held on a page, by the D-pad or the stick
var _arrow_by_stick := false
var _arrow_t := 0.0


static func plugged() -> bool:
	return not Input.get_connected_joypads().is_empty()


## The button that stands in for a key in the world, by its name on the glass: "" if none does.
static func button_for(k: Key) -> String:
	for b: JoyButton in WORLD:
		if WORLD[b] == k:
			return String(NAMES.get(b, ""))
	return ""


## A page is up when the mouse is loose: every page lets it go and the world holds it.
static func in_page() -> bool:
	return Input.mouse_mode != Input.MOUSE_MODE_CAPTURED


## A stick with the deadzone taken out and the edge rescaled, the old build's applyDeadzone: the
## whole push measured, so a diagonal isn't a D-pad, and 0..1 from the deadzone to the edge.
static func dead(raw: Vector2) -> Vector2:
	var push := raw.length()
	if push <= DEAD:
		return Vector2.ZERO
	var live := minf(push, SATURATE) - DEAD
	return raw / push * (live / (SATURATE - DEAD))


## The cubic turn, padLook: a quarter push turns at a sixty-fourth of the rate.
static func cubic(s: Vector2) -> Vector2:
	return Vector2(s.x * s.x * s.x, s.y * s.y * s.y)


static func _axis(a: JoyAxis) -> float:
	var most := 0.0
	for d: int in Input.get_connected_joypads():
		var v := Input.get_joy_axis(d, a)
		if absf(v) > absf(most):
			most = v
	return most


static func _stick(x: JoyAxis, y: JoyAxis) -> Vector2:
	return dead(Vector2(_axis(x), _axis(y)))


## The left stick, x right and y back, 0..1 long.
func move() -> Vector2:
	return _stick(JOY_AXIS_LEFT_X, JOY_AXIS_LEFT_Y)


## The right stick through the cubic, x right and y down: times LOOK for radians a second.
func look() -> Vector2:
	return cubic(_stick(JOY_AXIS_RIGHT_X, JOY_AXIS_RIGHT_Y))


## A trigger pulled: JOY_AXIS_TRIGGER_RIGHT swings, JOY_AXIS_TRIGGER_LEFT guards.
static func held(trigger: JoyAxis) -> bool:
	return _axis(trigger) > TRIGGER


## The key a button stands in for, on a page or in the world. X on a page is the page's own.
static func key_for(b: JoyButton, paged: bool, page_other: Key = KEY_NONE) -> Key:
	if paged:
		return page_other if b == JOY_BUTTON_X else PAGE.get(b, KEY_NONE)
	return WORLD.get(b, KEY_NONE)


func _input(event: InputEvent) -> void:
	if not event is InputEventJoypadButton:
		return
	var b: JoyButton = event.button_index
	get_viewport().set_input_as_handled()
	if not event.pressed:
		if _held.has(b):
			_key(_held[b], false)
			_held.erase(b)
		if ARROWS.has(PAGE.get(b, KEY_NONE)) and _arrow == PAGE[b] and not _arrow_by_stick:
			_arrow = KEY_NONE
		return
	if b == JOY_BUTTON_LEFT_STICK and not in_page():
		running = true
		return
	if not in_page() and WHEEL.has(b):
		var w := InputEventMouseButton.new()
		w.button_index = WHEEL[b]
		w.pressed = true
		Input.parse_input_event(w)
		return
	var k := key_for(b, in_page(), other.call() if other.is_valid() else KEY_NONE)
	if k == KEY_NONE:
		return
	_key(k, true)
	_held[b] = k
	if ARROWS.has(k):
		_arrow = k
		_arrow_by_stick = false
		_arrow_t = FIRST


func _process(delta: float) -> void:
	if move() == Vector2.ZERO:
		running = false
	if not in_page():
		if _arrow != KEY_NONE and _arrow_by_stick:
			_key(_arrow, false)
		_arrow = KEY_NONE
		return
	# the stick as the arrows on a page, the way it's furthest over
	var s := move()
	var by := KEY_NONE
	if s.length() > 0.5:
		if absf(s.x) > absf(s.y):
			by = KEY_RIGHT if s.x > 0.0 else KEY_LEFT
		else:
			by = KEY_DOWN if s.y > 0.0 else KEY_UP
	if _arrow_by_stick and by != _arrow:
		_key(_arrow, false)
		_arrow = KEY_NONE
		_arrow_by_stick = false
	if by != KEY_NONE and _arrow == KEY_NONE:
		_arrow = by
		_arrow_by_stick = true
		_arrow_t = FIRST
		_key(by, true)
		return
	# an arrow held, by either, goes again like a key does
	if _arrow != KEY_NONE:
		_arrow_t -= delta
		if _arrow_t <= 0.0:
			_arrow_t = AGAIN
			_key(_arrow, true, true)


func _key(k: Key, down: bool, again: bool = false) -> void:
	var e := InputEventKey.new()
	e.keycode = k
	e.physical_keycode = k
	e.pressed = down
	e.echo = again
	Input.parse_input_event(e)
