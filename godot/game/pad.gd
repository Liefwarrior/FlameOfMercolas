class_name Pad
extends Node
## THE PAD (R10). The old build's layout (render/controls.cpp, ControlSettings::defaults), which is
## Oblivion's: the triggers are the two hands (RT swings, LT guards), RB casts, A uses, B creeps,
## Y jumps, D-pad up's the casebook, Start's the page, Back waits, and D-pad left and right step the
## quick bar. The left stick walks and the right one looks, with the old deadzone and the cubic turn.
##
## Every button just stands in for the key it'd be on a keyboard, so everything that already takes
## a key takes the pad too and nothing has to know there's one plugged in. Which key is InputMap's:
## the button's action (game/actions.gd, project.godot's [input]) and the first key or mouse button
## that action's on. What a button stands in for goes by whether a page is up (the mouse is loose)
## or you're stood in the world (it's held). The sticks and the triggers are read straight off, by
## the scene, through move(), look() and held().
##
## My calls, for the buttons the old build left free or had on pages Godot doesn't have:
##   X turns the ring, LB opens the pack, R3 the sheet, D-pad down the map.
##   L3 runs till the stick comes back to the middle (the old build read the gait off how far the
##   stick was pushed; Godot's got a walk and a run, so push it gently to walk slow).
##   On a page: the D-pad and the left stick are the arrows, A takes, B and Start back out, the
##   bumpers are left and right, Y is Space, and X is whatever the page has as its other act (on
##   the save and load lists that's delete, the old build's X).
##
## The deadzone's the Controls setting (game/controls.gd), and invert Y turns the right stick over
## too. A button two verbs share in the world is a tap for the first and a hold for the second:
## D-pad down is the map tapped and the quick ring held, the old build's quarter-second tap. While
## the keys page is listening for a button, a button's left alone for it to take.

const DEAD := 0.18               # PadSettings::deadzonePercent as shipped (Controls.dead holds what's set)
const SATURATE := 0.95           # PadSettings::saturationPercent: counts as all the way
const TRIGGER := 0.12            # PadSettings::triggerDeadzonePercent: a trigger's pulled past this
const LOOK := 40000.0 / 65536.0 * TAU   # lookBamPerSecond: about 220 degrees a second, all the way over
const FIRST := 0.4               # an arrow held on a page: the first repeat
const AGAIN := 0.12              # ...and every one after

## What the buttons are called on the glass.
const NAMES := {
	JOY_BUTTON_A: "A", JOY_BUTTON_B: "B", JOY_BUTTON_X: "X", JOY_BUTTON_Y: "Y",
	JOY_BUTTON_LEFT_SHOULDER: "Left bumper", JOY_BUTTON_RIGHT_SHOULDER: "Right bumper",
	JOY_BUTTON_RIGHT_STICK: "Right stick, pressed", JOY_BUTTON_DPAD_UP: "D-pad up",
	JOY_BUTTON_DPAD_DOWN: "D-pad down", JOY_BUTTON_BACK: "Back", JOY_BUTTON_START: "Start",
}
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
var _tapping := {}               # a shared button down, not yet a hold: button -> [tap's key, hold's key, how long]


static func plugged() -> bool:
	return not Input.get_connected_joypads().is_empty()


## The button that stands in for a key in the world, by its name on the glass: "" if none does.
static func button_for(k: Key) -> String:
	for a: StringName in Actions.WORLD:
		if Actions.key(a) == k and Actions.button(a) >= 0:
			return String(NAMES.get(Actions.button(a), ""))
	return ""


## The same for an action.
static func button_for_action(action: StringName) -> String:
	return String(NAMES.get(Actions.button(action), "")) if Actions.button(action) >= 0 else ""


## The world's buttons and the key each one presses, out of InputMap.
static func world() -> Dictionary:
	var out := {}
	for b: int in range(JOY_BUTTON_SDL_MAX):
		var k := key_for(b as JoyButton, false)
		if k != KEY_NONE:
			out[b] = k
	return out


## The world's buttons that step the quick bar like the wheel, and which way.
static func wheel() -> Dictionary:
	var out := {}
	for b: int in range(JOY_BUTTON_SDL_MAX):
		var e := Actions.stand_in(Actions.of_button(b as JoyButton, false))
		if e is InputEventMouseButton:
			out[b] = (e as InputEventMouseButton).button_index
	return out


## The four arrows a page is walked with: up, down, left, right.
static func arrows() -> Array:
	return [Actions.key(&"page_up"), Actions.key(&"page_down"), Actions.key(&"page_left"), Actions.key(&"page_right")]


## A page is up when the mouse is loose: every page lets it go and the world holds it.
static func in_page() -> bool:
	return Input.mouse_mode != Input.MOUSE_MODE_CAPTURED


## A stick with the deadzone taken out and the edge rescaled, the old build's applyDeadzone: the
## whole push measured, so a diagonal isn't a D-pad, and 0..1 from the deadzone to the edge.
static func dead(raw: Vector2) -> Vector2:
	var zone := Controls.dead_zone()
	var push := raw.length()
	if push <= zone:
		return Vector2.ZERO
	var live := minf(push, SATURATE) - zone
	return raw / push * (live / (SATURATE - zone)) if SATURATE > zone else Vector2.ZERO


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


## The right stick through the cubic, x right and y down: times LOOK for radians a second. Invert Y
## turns it over; the quick ring out has it leaning, not looking.
func look() -> Vector2:
	if Radial.up:
		return Vector2.ZERO
	var s := cubic(_stick(JOY_AXIS_RIGHT_X, JOY_AXIS_RIGHT_Y))
	return Vector2(s.x, -s.y) if Controls.invert_y else s


## The right stick with the deadzone out, for the quick ring to lean on.
static func right_stick() -> Vector2:
	return _stick(JOY_AXIS_RIGHT_X, JOY_AXIS_RIGHT_Y)


## A trigger pulled: JOY_AXIS_TRIGGER_RIGHT swings, JOY_AXIS_TRIGGER_LEFT guards.
static func held(trigger: JoyAxis) -> bool:
	return _axis(trigger) > TRIGGER


## The key a button stands in for, on a page or in the world. X on a page is the page's own.
static func key_for(b: JoyButton, paged: bool, page_other: Key = KEY_NONE) -> Key:
	if paged and b == JOY_BUTTON_X:
		return page_other if page_other != KEY_NONE or not Front.erasing else Actions.key(&"page_erase")
	var a := Actions.of_button(b, paged)
	return Actions.key(a) if a != &"" and Actions.stand_in(a) is InputEventKey else KEY_NONE


func _input(event: InputEvent) -> void:
	if not event is InputEventJoypadButton or Controls.listening:
		return
	var b: JoyButton = event.button_index
	get_viewport().set_input_as_handled()
	if not event.pressed:
		if _tapping.has(b):   # let go before it was a hold: the tap's
			_key(_tapping[b][0], true)
			_key(_tapping[b][0], false)
			_tapping.erase(b)
			return
		if _held.has(b):
			_key(_held[b], false)
			_held.erase(b)
		var was := key_for(b, true)
		if arrows().has(was) and _arrow == was and not _arrow_by_stick:
			_arrow = KEY_NONE
		return
	if b == JOY_BUTTON_LEFT_STICK and not in_page():
		running = true
		return
	if not in_page():
		var two := shared(b)
		if not two.is_empty():
			_tapping[b] = [Actions.key(two[0]), Actions.key(two[1]), 0.0]
			return
		var w := Actions.stand_in(Actions.of_button(b, false))
		if w is InputEventMouseButton:   # the quick bar's steps: the wheel, and no letting go of it
			w.pressed = true
			Input.parse_input_event(w)
			return
	var k := key_for(b, in_page(), other.call() if other.is_valid() else KEY_NONE)
	if k == KEY_NONE:
		return
	_key(k, true)
	_held[b] = k
	if arrows().has(k):
		_arrow = k
		_arrow_by_stick = false
		_arrow_t = FIRST


## The two verbs a button's on in the world, tap's first, if it's on two that each have a key: [].
static func shared(b: JoyButton) -> Array:
	var on: Array = []
	for a: StringName in Actions.WORLD:
		if Actions.button(a) == b and Actions.stand_in(a) is InputEventKey:
			on.append(a)
	return on.slice(0, 2) if on.size() >= 2 else []


func _process(delta: float) -> void:
	for b: int in _tapping.keys():   # held past a tap: it's the hold's, down till it's let go
		_tapping[b][2] += delta
		if _tapping[b][2] * 1000.0 > Controls.TAP_MS:
			_key(_tapping[b][1], true)
			_held[b] = _tapping[b][1]
			_tapping.erase(b)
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
		var four := arrows()
		if absf(s.x) > absf(s.y):
			by = four[3] if s.x > 0.0 else four[2]
		else:
			by = four[1] if s.y > 0.0 else four[0]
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
