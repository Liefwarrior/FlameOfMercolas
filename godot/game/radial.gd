class_name Radial
extends CanvasLayer
## The quick ring: hold Q (or the D-pad's down on a pad) and the ten quick slots stand in a ring
## over the street, the mouse or the right stick leans toward one, and letting go takes it up.
##
## The old build's quick wheel (native/src/render/radial_view.cpp, Session::openRadial): a view of
## the slots the number row already reaches, nothing of its own. It opens on the slot last picked,
## so a tap with no lean puts nothing new in your hand; a lean has to get past a flick of the wrist
## (36 counts of the mouse, under half the stick) before it picks, and letting the mouse settle back
## doesn't drop what it picked. Letting go goes through the number row's own pick (game/quick.gd),
## so the strip, the hand and the next number all agree. Slot 1 sits at twelve o'clock and they go
## round clockwise, the way the number row reads.
##
## Only stood in the street with the mouse held: not on a page, not while you're down.

const INK := TalkPanel.INK
const PAPER := TalkPanel.PAPER
const DIM := TalkPanel.DIM
const AMBER := TalkPanel.AMBER
const SLOTS := 10
const LEAN_MOST := 160.0         # kRadialLeanMax: how far the mouse's lean runs from the middle
const LEAN_DEAD := 36.0          # kRadialDeadZone: how far before it picks
const STICK_DEAD := 0.45         # radialStick's: a stick under half over leaves the pick be

static var up := false           # the ring's out: the right stick's leaning, not looking

var scene: Node                  # the street, for the bar and the pick
var hovered := -1
var lean := Vector2.ZERO
var names: Array = []
var _held_slot := -1
var _canvas: Control
var _fade := 0.0


func _ready() -> void:
	layer = 40
	process_mode = Node.PROCESS_MODE_ALWAYS
	_canvas = Control.new()
	_canvas.set_anchors_preset(Control.PRESET_FULL_RECT)
	_canvas.mouse_filter = Control.MOUSE_FILTER_IGNORE
	_canvas.draw.connect(_draw_ring)
	add_child(_canvas)
	visible = false


## Which slot a lean toward (dx, dy) points at: the one whose bearing's nearest, from twelve
## o'clock round clockwise, +y down. -1 inside the dead zone. The old radialPick.
static func pick(dx: float, dy: float, dead_zone: float) -> int:
	if dx * dx + dy * dy < dead_zone * dead_zone:
		return -1
	var a := atan2(dx, -dy)
	if a < 0.0:
		a += TAU
	var step := TAU / SLOTS
	return int(floor((a + step * 0.5) / step)) % SLOTS


## The mouse moved while it's out: the lean goes with it, no further than LEAN_MOST from the middle,
## and picks once it's past the dead zone. Back inside it keeps what it had.
func lean_by(d: Vector2) -> void:
	lean += d
	if lean.length() > LEAN_MOST:
		lean = lean.normalized() * LEAN_MOST
	var p := pick(lean.x, lean.y, LEAN_DEAD)
	if p >= 0:
		hovered = p


## The stick, -1..1 each way: past STICK_DEAD it picks and sets the lean; at rest it keeps the pick.
func lean_stick(s: Vector2) -> void:
	var p := pick(s.x, s.y, STICK_DEAD)
	if p >= 0:
		hovered = p
		lean = s * LEAN_MOST


func is_open() -> bool:
	return up and visible


## Whether it may come out: stood in the street, the mouse held, nothing on the glass, not down.
func _can() -> bool:
	if scene == null or not is_instance_valid(scene) or Controls.listening:
		return false
	if Input.mouse_mode != Input.MOUSE_MODE_CAPTURED or get_tree().paused:
		return false
	var steel: Variant = scene.get("_steel")
	return steel != null and not bool(steel.get("down"))


func _process(delta: float) -> void:
	if not up:
		if InputMap.has_action(&"quick_radial") and Input.is_action_just_pressed(&"quick_radial") and _can():
			open()
	elif not Input.is_action_pressed(&"quick_radial"):
		shut(true)
	elif not _can():
		shut(false)
	else:
		lean_stick(Pad.right_stick())
	_fade = move_toward(_fade, 1.0 if up else 0.0, delta * 6.0)
	visible = _fade > 0.0
	if visible:
		_canvas.queue_redraw()


func _input(event: InputEvent) -> void:
	if up and event is InputEventMouseMotion:
		lean_by((event as InputEventMouseMotion).relative)
		get_viewport().set_input_as_handled()   # leaning, not looking


## Out it comes, on the slot last picked, with every slot's name read once.
func open() -> void:
	var steel: Variant = scene.get("_steel") if scene != null else null
	if steel == null:
		return
	var q: Quick = steel.craft.quick
	names = slot_names(steel, scene.get("_trade"))
	_held_slot = q.sel
	hovered = q.sel
	lean = Vector2.ZERO
	up = true
	Sound.play("UiOpen")


## Away again. `take`: what it leans on goes to hand, if it's not what was there.
func shut(take: bool) -> void:
	if not up:
		return
	up = false
	var p := hovered
	if take and p >= 0 and p != _held_slot and scene != null and scene.has_method("_quick_pick"):
		scene.call("_quick_pick", p)


## What each slot holds, as the strip calls it: "" for an empty one.
static func slot_names(steel: Variant, trade: Variant) -> Array:
	var out: Array = []
	var q: Quick = steel.craft.quick
	for what: String in q.slots:
		var id := Quick.id_of(what)
		if what.is_empty():
			out.append("")
		elif Quick.is_craft(what):
			out.append(String(steel.craft.name_of(id)))
		else:
			out.append(String(trade.name_of(id)) if trade != null else id)
	return out


## Where slot n's middle sits on glass this size: an ellipse a third of the height tall, wider
## than that, the cells clear of each other and of the edge.
static func cell_at(size: Vector2, n: int, cell: Vector2) -> Vector2:
	var ry := size.y * 0.33
	var step := TAU / SLOTS
	var clear := (cell.x + 8.0) / sin(step)
	var edge := size.x * 0.5 - cell.x * 0.5 - 24.0
	var rx := minf(maxf(ry * 1.5, clear), edge)
	var a := step * n
	return size * 0.5 + Vector2(rx * sin(a), -ry * cos(a))


func _draw_ring() -> void:
	var size := _canvas.size
	var f := _fade
	_canvas.draw_rect(Rect2(Vector2.ZERO, size), Color(INK, 0.45 * f))
	var face := TalkPanel.face()
	var cell := Vector2(200, 64)
	for n in SLOTS:
		var at := cell_at(size, n, cell)
		var r := Rect2(at - cell * 0.5, cell)
		var on := n == hovered
		var empty := n >= names.size() or String(names[n]).is_empty()
		_canvas.draw_rect(r, Color(INK, (0.82 if on else 0.66) * f))
		var rule := AMBER if on else (DIM if empty else PAPER)
		_canvas.draw_rect(r, Color(rule, (0.95 if on else (0.4 if empty else 0.6)) * f), false, 3.0 if on else 1.5)
		_canvas.draw_string(face, r.position + Vector2(10, 24), Quick.digit(n), HORIZONTAL_ALIGNMENT_LEFT, -1, 20,
				Color(AMBER if on else DIM, 0.95 * f))
		if n == _held_slot:   # what's in the hand: a bar under its number
			_canvas.draw_rect(Rect2(r.position + Vector2(9, 30), Vector2(14, 3)), Color(AMBER, 0.9 * f))
		var said := "Empty" if empty else String(names[n])
		_canvas.draw_string(face, r.position + Vector2(34, 40), said, HORIZONTAL_ALIGNMENT_LEFT, cell.x - 42, 22,
				Color(DIM if empty else (AMBER if on else PAPER), 0.95 * f))
	if hovered >= 0 and hovered < names.size() and not String(names[hovered]).is_empty():
		var big := String(names[hovered])
		var w := face.get_string_size(big, HORIZONTAL_ALIGNMENT_LEFT, -1, 40).x
		var at := size * 0.5 - Vector2(w * 0.5, -12)
		_canvas.draw_rect(Rect2(at + Vector2(-14, -40), Vector2(w + 28, 56)), Color(INK, 0.7 * f))
		_canvas.draw_string(face, at, big, HORIZONTAL_ALIGNMENT_LEFT, -1, 40, Color(AMBER, 0.98 * f))
