class_name Hud
extends CanvasLayer
## What's on the glass while you walk: the compass along the top, the clock and the purse under it
## when there's news in them, and the dot in the middle that says whether E has anything to act on.
##
## The old build's street HUD (native/src/render/hud.cpp), and its rule that text prints when it
## changes, when it's aimed at, or when you're stood waiting on it -- never just because it's true.
## So the compass is always up (it's a way to look, not a line to read), and the clock comes up for
## a couple of seconds when the hour turns, after a wait or a sleep, and while the pause page is up.
## The purse comes up when coin goes in or out.
##
## The quick bar's strip (game/quick.gd) sits along the bottom and comes up for a couple of seconds
## each time a number or the wheel picks a slot, the picked one inverted, then goes again. The
## first two times it comes up it says the wheel steps it, the old build's tutor line, and then it
## doesn't.
##
## Stepping ashore, the once a game, a plate in the top right corner names the keys nobody would
## guess -- talk, the casebook, the pack, yourself, the map, the wait -- by whatever's plugged in,
## keys or a pad. A row goes the first time its key's pressed, and the plate goes when they all
## have or when it's been up a while, whichever's first. Whether it's been told rides on the steel
## with the duel's lesson, so a save keeps it told. A page up over the world (the map, the sheet,
## the pack, the casebook, a talk, the pause page...) puts the plate away till it's shut again, and
## its time doesn't run under one.
##
## The compass is the old ribbon: half the circle at a time scrolling under a fixed notch, the eight
## points on it, and a tick in amber over each thing the casebook wants you at -- the same things
## that carry a lozenge in the world. 0 looks north, the same as the player and the cells.

const INK := TalkPanel.INK
const PAPER := TalkPanel.PAPER
const DIM := TalkPanel.DIM
const AMBER := TalkPanel.AMBER
const POINTS := ["N", "NE", "E", "SE", "S", "SW", "W", "NW"]
const SPAN := 180.0              # degrees the ribbon shows
const WIDE := 560.0              # how wide it's drawn, in pixels
const NEWS := 2.5                # seconds a row stays up for its news
const CELL := 92.0               # one slot of the strip, in pixels
const TOLD := 2                  # how many risings the wheel line rides on
## the keys the plate names, in its order, and what each one's for
const KEYS := [[&"interact", "Talk"], [&"menu", "Casebook"], [&"pack", "Pack"], [&"sheet", "You"], [&"map", "Map"],
		[&"wait", "Wait"]]   # by action, so the plate reads whatever they're bound to
const KEYS_UP := 14.0            # seconds walking about that the plate's up for, at most

var heading := 0.0               # degrees clockwise from north, the way you're looking
var ticks: Array = []            # bearings (degrees) of what the casebook wants you at
var aimed := false               # something's on the dot that E acts on
var hour := -1.0                 # the clock, or -1 for no clock here
var coin := -1                   # the purse, or -1 for no purse here
var pinned := false              # the clock's up for as long as this is (the pause page)
## a page is up over the world: the keys' plate goes under it, not through it
var paged := false:
	set(on):
		paged = on
		if _keys != null:
			_keys.visible = _keys_on and not on

var _ribbon: Control
var _clock: Label
var _purse: Label
var _dot: ColorRect
var _clock_t := 0.0
var _purse_t := 0.0
var _last_hour := -1
var _last_coin := -1
var _letters: Array = []         # one Label per point, moved along the ribbon
var _marks: Array = []           # the tick rects, reused
var _bar: Control
var _cells: Array = []           # {back, num, name} per slot
var _hint: Label
var _bar_t := 0.0
var _risen := 0                  # how many times the strip has come up
var _keys: Plate                 # the keys, named the once
var _key_rows: Dictionary = {}   # a key -> its row on the plate
var _keys_t := 0.0
var _keys_on := false            # the plate's been put up and hasn't gone yet (a page may be over it)
var _keys_pad := false           # what the rows name: a pad's buttons, or the keys


func _ready() -> void:
	layer = 5
	process_mode = Node.PROCESS_MODE_ALWAYS   # the clock stays up under the pause page, which stops the world
	var serif := TalkPanel.face()
	_ribbon = Control.new()
	_ribbon.set_anchors_preset(Control.PRESET_CENTER_TOP)
	_ribbon.position = Vector2(-WIDE * 0.5, 18)
	_ribbon.size = Vector2(WIDE, 34)
	_ribbon.mouse_filter = Control.MOUSE_FILTER_IGNORE
	add_child(_ribbon)
	var back := ColorRect.new()
	back.color = Color(INK, 0.42)
	back.position = Vector2(0, 4)
	back.size = Vector2(WIDE, 26)
	back.mouse_filter = Control.MOUSE_FILTER_IGNORE
	_ribbon.add_child(back)
	for p: String in POINTS:
		var l := _label(serif, 20 if p.length() == 1 else 17, PAPER if p.length() == 1 else DIM)
		l.text = p
		_ribbon.add_child(l)
		_letters.append(l)
	var notch := ColorRect.new()
	notch.color = AMBER
	notch.position = Vector2(WIDE * 0.5 - 1, 0)
	notch.size = Vector2(2, 34)
	notch.mouse_filter = Control.MOUSE_FILTER_IGNORE
	_ribbon.add_child(notch)
	_clock = _label(serif, 18, PAPER)
	_clock.set_anchors_preset(Control.PRESET_CENTER_TOP)
	_clock.position = Vector2(-60, 56)
	_clock.size = Vector2(120, 24)
	_clock.horizontal_alignment = HORIZONTAL_ALIGNMENT_CENTER
	add_child(_clock)
	_purse = _label(serif, 18, PAPER)
	_purse.set_anchors_preset(Control.PRESET_CENTER_TOP)
	_purse.position = Vector2(-60, 74)
	_purse.size = Vector2(120, 24)
	_purse.horizontal_alignment = HORIZONTAL_ALIGNMENT_CENTER
	add_child(_purse)
	_build_bar(serif)
	_keys = Plate.new()
	_keys.visible = false
	_keys.pin(1.0, 0.0, Vector2(-60, 110), Control.GROW_DIRECTION_BEGIN, Control.GROW_DIRECTION_END)
	add_child(_keys)
	_dot = ColorRect.new()
	_dot.set_anchors_preset(Control.PRESET_CENTER)
	_dot.mouse_filter = Control.MOUSE_FILTER_IGNORE
	add_child(_dot)
	_paint_dot()


func _build_bar(serif: Font) -> void:
	var wide := CELL * Quick.COUNT
	_bar = Control.new()
	_bar.set_anchors_preset(Control.PRESET_CENTER_BOTTOM)
	_bar.position = Vector2(-wide * 0.5, -96)
	_bar.size = Vector2(wide, 70)
	_bar.mouse_filter = Control.MOUSE_FILTER_IGNORE
	_bar.modulate.a = 0.0
	add_child(_bar)
	for n in Quick.COUNT:
		var back := ColorRect.new()
		back.position = Vector2(n * CELL + 2, 0)
		back.size = Vector2(CELL - 4, 46)
		back.mouse_filter = Control.MOUSE_FILTER_IGNORE
		_bar.add_child(back)
		var num := _label(serif, 15, DIM)
		num.text = Quick.digit(n)
		num.position = Vector2(n * CELL + 8, 1)
		_bar.add_child(num)
		var called := _label(serif, 13, PAPER)
		called.position = Vector2(n * CELL + 6, 22)
		called.size = Vector2(CELL - 12, 20)
		called.clip_text = true
		called.horizontal_alignment = HORIZONTAL_ALIGNMENT_CENTER
		_bar.add_child(called)
		_cells.append({"back": back, "num": num, "name": called})
	_hint = _label(serif, 14, DIM)
	_hint.text = "WHEEL - STEP"
	_hint.position = Vector2(0, 50)
	_hint.size = Vector2(wide, 18)
	_hint.horizontal_alignment = HORIZONTAL_ALIGNMENT_CENTER
	_bar.add_child(_hint)


## A slot was picked: bring the strip up with what's on each number. `names` is the ten short
## names ("" for empty), `sel` the picked one, `dim` the ones naming something you haven't got.
func show_bar(names: Array, sel: int, dim: Array = []) -> void:
	if _bar_t <= 0.0:
		_risen += 1
	_bar_t = NEWS
	_hint.visible = _risen <= TOLD
	for n in Quick.COUNT:
		var c: Dictionary = _cells[n]
		var what := String(names[n]) if n < names.size() else ""
		var on := n == sel
		var gone: bool = n < dim.size() and bool(dim[n])
		(c["back"] as ColorRect).color = Color(AMBER, 0.92) if on else Color(INK, 0.5)
		(c["num"] as Label).add_theme_color_override("font_color", INK if on else DIM)
		var l: Label = c["name"]
		l.text = what if not what.is_empty() else "-"
		l.add_theme_color_override("font_color", INK if on else (DIM if what.is_empty() or gone else PAPER))
		l.add_theme_constant_override("outline_size", 0 if on else 6)


## The keys' plate up, every row on it, for KEYS_UP seconds of walking about.
func teach_keys() -> void:
	_keys_pad = Pad.plugged()
	for c in _keys.box.get_children():
		_keys.box.remove_child(c)
		c.queue_free()
	_key_rows.clear()
	var head := _keys.line(17, DIM.lerp(PAPER, 0.55))
	head.text = "THE PAD" if _keys_pad else "KEYS"
	var wide := 0.0
	for k: Array in KEYS:
		wide = maxf(wide, TalkPanel.face().get_string_size(key_name(k[0]), HORIZONTAL_ALIGNMENT_LEFT, -1, 22).x)
	for k: Array in KEYS:
		var row := HBoxContainer.new()
		row.add_theme_constant_override("separation", 16)
		row.mouse_filter = Control.MOUSE_FILTER_IGNORE
		var cap := Label.new()
		cap.add_theme_font_override("font", TalkPanel.face())
		cap.add_theme_font_size_override("font_size", 22)
		cap.add_theme_color_override("font_color", AMBER)
		cap.custom_minimum_size.x = ceilf(wide) + 2.0
		cap.text = key_name(k[0])
		row.add_child(cap)
		var what := Label.new()
		what.add_theme_font_override("font", TalkPanel.face())
		what.add_theme_font_size_override("font_size", 22)
		what.add_theme_color_override("font_color", PAPER)
		what.text = k[1]
		row.add_child(what)
		_keys.box.add_child(row)
		_key_rows[k[0]] = row
	_keys.fit()
	_keys.modulate.a = 0.0
	_keys_on = true
	_keys.visible = not paged
	_keys_t = KEYS_UP


## A key that's been pressed out in the world: its row's done its job. The key press itself, or
## just the key.
func used(what: Variant) -> void:
	if _keys_t <= 0.0:
		return
	var gone := false
	for k: Array in KEYS:
		var hit: bool = Actions.pressed(what, k[0]) if what is InputEvent else Actions.key(k[0]) == what
		if hit and _key_rows.has(k[0]):
			(_key_rows[k[0]] as Control).visible = false
			_key_rows.erase(k[0])
			gone = true
	if not gone:
		return
	_keys.call_deferred("fit")
	if _key_rows.is_empty():
		_keys_t = 0.0


func keys_up() -> bool:
	return _keys != null and _keys_on and _keys_t > 0.0


## What an action's key is called on the glass: the pad's button for it when there's a pad in,
## else the key.
static func key_name(action: StringName) -> String:
	if Pad.plugged():
		var b := Pad.button_for_action(action)
		if not b.is_empty():
			return b
	return OS.get_keycode_string(Actions.key(action))


## Whether the strip is wanted up right now (its fade is its own business).
func bar_up() -> bool:
	return _bar_t > 0.0


## What a slot's cell reads, for the checks.
func bar_text(n: int) -> String:
	return (_cells[n]["name"] as Label).text


func hint_up() -> bool:
	return _hint.visible


func _label(font: Font, size: int, colour: Color) -> Label:
	var l := Label.new()
	l.add_theme_font_override("font", font)
	l.add_theme_font_size_override("font_size", size)
	l.add_theme_color_override("font_color", colour)
	l.add_theme_color_override("font_outline_color", INK)
	l.add_theme_constant_override("outline_size", 6)
	l.mouse_filter = Control.MOUSE_FILTER_IGNORE
	return l


## Where a bearing sits on the ribbon, in pixels from its left edge, or -1 if it's off the half
## that's showing.
static func across(bearing: float, facing: float) -> float:
	var off := wrapf(bearing - facing, -180.0, 180.0)
	if absf(off) > SPAN * 0.5:
		return -1.0
	return WIDE * 0.5 + off / SPAN * WIDE


## Degrees clockwise from north, from one place to another on the flat: north is -z, east is +x.
static func bearing(from: Vector3, to: Vector3) -> float:
	return fposmod(rad_to_deg(atan2(to.x - from.x, -(to.z - from.z))), 360.0)


## The player's yaw (radians, 0 looks north, turning left is +) as a heading.
static func facing(yaw: float) -> float:
	return fposmod(-rad_to_deg(yaw), 360.0)


## The clock's news: an hour turned, or the clock jumped (a wait, a sleep).
func told_hour() -> void:
	_clock_t = NEWS


func _process(delta: float) -> void:
	for i in POINTS.size():
		var x := across(i * 45.0, heading)
		var l: Label = _letters[i]
		# a point going off either end fades out before its letters reach the end: never half a word
		var room := minf(x - l.size.x * 0.5, WIDE - x - l.size.x * 0.5) if x >= 0.0 else -1.0
		l.visible = room > 0.0
		if l.visible:
			l.position = Vector2(x - l.size.x * 0.5, 3)
			l.modulate.a = clampf(room / 28.0, 0.0, 1.0)
	while _marks.size() < ticks.size():
		var m := ColorRect.new()
		m.color = AMBER
		m.size = Vector2(4, 8)
		m.mouse_filter = Control.MOUSE_FILTER_IGNORE
		_ribbon.add_child(m)
		_marks.append(m)
	for i in _marks.size():
		var m: ColorRect = _marks[i]
		var x := across(float(ticks[i]), heading) if i < ticks.size() else -1.0
		m.visible = x >= 0.0
		if m.visible:
			m.position = Vector2(x - 2.0, 30)
	if hour >= 0.0 and int(hour) != _last_hour:
		if _last_hour >= 0:
			_clock_t = NEWS
		_last_hour = int(hour)
	_clock_t = maxf(0.0, _clock_t - delta)
	_clock.visible = hour >= 0.0 and (pinned or _clock_t > 0.0)
	if _clock.visible:
		_clock.text = "%02d:%02d" % [int(hour), int(fposmod(hour, 1.0) * 60.0)]
	if coin >= 0 and coin != _last_coin:
		if _last_coin >= 0:
			_purse_t = NEWS
			_purse.text = "%dc  %s%d" % [coin, "+" if coin > _last_coin else "-", absi(coin - _last_coin)]
		_last_coin = coin
	_purse_t = maxf(0.0, _purse_t - delta)
	_purse.visible = _purse_t > 0.0
	_bar_t = maxf(0.0, _bar_t - delta)
	if _keys_on:
		if Pad.plugged() != _keys_pad and _keys_t > 0.0:   # a pad in or out: the plate names what's there now
			var left := _key_rows.keys()
			var t := _keys_t
			teach_keys()
			for k: int in _key_rows.keys():
				if not left.has(k):
					used(k)
			_keys_t = t
			_keys.modulate.a = 1.0
		if visible and not paged and not get_tree().paused:   # time stood in the world, not under a page
			_keys_t = maxf(0.0, _keys_t - delta)
			_keys.modulate.a = move_toward(_keys.modulate.a, 1.0 if _keys_t > 0.0 else 0.0, delta * 2.0)
		if _keys_t <= 0.0 and _keys.modulate.a <= 0.0:
			_keys_on = false
			_keys.visible = false
	_bar.modulate.a = move_toward(_bar.modulate.a, 1.0 if _bar_t > 0.0 else 0.0, delta * 6.0)
	_paint_dot()


func _paint_dot() -> void:
	var s := 6.0 if aimed else 4.0
	_dot.size = Vector2(s, s)
	_dot.position = Vector2(-s * 0.5, -s * 0.5)
	_dot.color = Color(AMBER, 0.95) if aimed else Color(PAPER, 0.45)
