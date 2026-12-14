class_name LockPanel
extends CanvasLayer
## A locked stash, with the wire in it. The old build's lock minigame on the sim's own
## Lockpicking (lockpick.hpp, through the bridge's lock_* calls): find each pin's depth, one
## probe at a time, before the wire gives.
##
##     W / S       hold the pick higher or lower
##     E, Space    probe where it's held
##     F           put your boot through it: open, loud, and half of what's in it bent
##     Esc         leave it. A lock let go of relocks itself.
##
## The picks are the ones in your pack: a snapped one comes out of it. No wire on you, or the
## wards ruined, and it's the boot or nothing.

signal opened(key: String, line: String)   # picked or forced: the search page goes up next
signal closed                               # left shut

const INK := TalkPanel.INK
const PAPER := TalkPanel.PAPER
const DIM := TalkPanel.DIM
const AMBER := TalkPanel.AMBER
const PINS := 3         # lockpick.hpp's kStrongboxPins
const DEPTHS := 9       # lockpick.hpp's kPinDepths
const CRACKSMAN := "cracksmanship"   # what buys the feel (which way you were wrong) and some slack

enum Feel { IDLE, SET, TOO_SHALLOW, TOO_DEEP, NO_FEEL, BROKE, JAMMED, OPEN, FORCED, NOTHING }

var search: Search
var trade: Trade
var sheet: Sheet          # your CRACKSMANSHIP. None bound, you're an apprentice at it
var gifts: Gifts          # a Reman's pick holds, once a day
var seen: Callable        # the street's, told when the wire goes in: somebody may be looking
var heard: Callable       # game/contraband.gd's, told the lid went: " SEEN." if somebody heard it, else ""
var open := false
var key := ""

var _serif: SystemFont
var _italic: SystemFont
var _root: Control
var _title: Label
var _gauge: Label
var _state: Label
var _said: Label
var _keys: Label
var _wired := false       # the wire's in and working
var _depth := 0
var _set := 0
var _pins := PINS
var _strain := 0
var _limit := 0


func _ready() -> void:
	layer = 11
	process_mode = Node.PROCESS_MODE_ALWAYS
	_serif = TalkPanel.face()
	_italic = TalkPanel.face(true)
	_root = Control.new()
	_root.set_anchors_preset(Control.PRESET_FULL_RECT)
	_root.mouse_filter = Control.MOUSE_FILTER_IGNORE
	_root.visible = false
	add_child(_root)
	var shade := ColorRect.new()
	shade.color = Color(INK, 0.9)
	shade.set_anchors_preset(Control.PRESET_FULL_RECT)
	shade.mouse_filter = Control.MOUSE_FILTER_IGNORE
	_root.add_child(shade)
	var col := VBoxContainer.new()
	col.anchor_left = 0.25
	col.anchor_right = 0.75
	col.anchor_top = 0.14
	col.anchor_bottom = 0.92
	col.add_theme_constant_override("separation", 14)
	_root.add_child(col)
	_title = _label(40, AMBER, _serif)
	col.add_child(_title)
	var rule := ColorRect.new()
	rule.color = Color(AMBER, 0.55)
	rule.custom_minimum_size = Vector2(0, 2)
	col.add_child(rule)
	_gauge = _label(26, PAPER, _serif)
	col.add_child(_gauge)
	_state = _label(22, DIM, _serif)
	col.add_child(_state)
	_said = _label(26, PAPER, _italic)
	_said.autowrap_mode = TextServer.AUTOWRAP_WORD_SMART
	col.add_child(_said)
	_keys = _label(18, DIM, _serif)
	col.add_child(_keys)


func _label(size: int, color: Color, font: SystemFont) -> Label:
	var l := Label.new()
	l.add_theme_font_override("font", font)
	l.add_theme_font_size_override("font_size", size)
	l.add_theme_color_override("font_color", color)
	return l


## The stash's hold key and what it's called. Puts the wire in if there's any to put.
func begin(k: String, what: String) -> void:
	key = k
	open = true
	_title.text = "%s  --  %s" % [what, search.lock_word(k)]
	_wired = false
	_depth = 0
	_set = 0
	_strain = 0
	var picks := trade.count("picks")
	if search.jammed(k):
		_said.text = "THE WARDS ARE RUINED. FORCE IT OR LEAVE IT."
	elif picks <= 0:
		_said.text = "NO WIRE LEFT."
	else:
		var craft := sheet.level(CRACKSMAN) if sheet != null else 0
		var v: PackedInt32Array = trade.sim.call("lock_begin", Search.SEED, search.lock_id(k), PINS, search.wards(k), craft)
		_pins = v[0]
		_limit = v[1]
		_wired = true
		_said.text = "WIRE IN. %d PINS, %d PICKS." % [_pins, picks]
		if seen.is_valid():
			seen.call()
	_refresh()
	Sound.play("UiOpen")
	_root.visible = true


func _refresh() -> void:
	if _wired:
		var marks := ""
		for d in DEPTHS:
			marks += ("[ ]" if d == _depth else " . ") + " "
		_gauge.text = "SHALLOW  %s DEEP" % marks
		_state.text = "PINS %d/%d     STRAIN %d/%d     PICKS %d" % [_set, _pins, _strain, _limit, trade.count("picks")]
		_keys.text = "W S  higher, lower     E  probe     F  force it     ESC  leave it"
	else:
		_gauge.text = ""
		_state.text = "PICKS %d" % trade.count("picks")
		_keys.text = "F  force it     ESC  leave it"


func _move(delta: int) -> void:
	if not _wired:
		return
	_depth = int(trade.sim.call("lock_move", delta))
	Sound.play("UiTick")
	_refresh()


func _probe() -> void:
	if not _wired:
		Sound.play("UiError")
		return
	var before := trade.count("picks")
	var v: PackedInt32Array = trade.sim.call("lock_probe", before)
	var feel := v[0]
	var held := feel == Feel.BROKE and gifts != null and gifts.take("reman")   # A SMALL MACHINE
	if v[1] < before and not held:
		trade.drop("picks", before - v[1])
	# the hands are charged for the attempt, not the success: you get better at locks by working
	# them, the ones that beat you too (Tavern::probeLock)
	var rose := sheet.use(CRACKSMAN) if sheet != null else ""
	_set = v[2]
	_pins = v[3]
	_depth = v[4]
	_strain = v[5]
	_limit = v[6]
	match feel:
		Feel.SET:
			_said.text = "A PIN DROPS. %d/%d." % [_set, _pins]
			Sound.play("UiConfirm")
		Feel.TOO_SHALLOW:
			_said.text = "TOO SHALLOW."
			Sound.play("UiTick")
		Feel.TOO_DEEP:
			_said.text = "TOO DEEP."
			Sound.play("UiTick")
		Feel.NO_FEEL:
			_said.text = "NOTHING. YOU CANNOT TELL WHERE."
			Sound.play("UiTick")
		Feel.BROKE:
			if held:
				_said.text = gifts.line("reman")
				Sound.play("UiTick")
			else:
				_said.text = "THE PICK SNAPS. %d LEFT." % v[1]
				Sound.play("UiError")
		Feel.JAMMED:
			_wired = false
			search.jam(key)
			_said.text = "THE LAST PICK SNAPS OFF IN THE WARDS."
			Sound.play("UiError")
		Feel.OPEN:
			_wired = false
			search.unlock(key)
			# a lock that comes open is worth more than a pin: a cracksman rises by finishing
			var more := sheet.use(CRACKSMAN, 3) if sheet != null else ""
			var said := "IT GIVES. THE BOX IS OPEN."
			for line: String in [rose, more]:
				if not line.is_empty() and not said.contains(line):
					said += "  " + line
			_finish(said)
			return
		_:
			_said.text = "IT IS ALREADY OPEN."
	if not rose.is_empty():
		_said.text += "  " + rose
	_refresh()


func _force() -> void:
	if _wired:
		trade.sim.call("lock_abandon")
		_wired = false
	search.force(key)
	Sound.play("ThudHeavy")
	_finish("THE LID GOES. LOUDLY." + (String(heard.call(key)) if heard.is_valid() else ""))


func _finish(line: String) -> void:
	open = false
	_root.visible = false
	opened.emit(key, line)


func end() -> void:
	if not open:
		return
	if _wired:
		trade.sim.call("lock_abandon")
		_wired = false
	open = false
	_root.visible = false
	Sound.play("UiClose")
	closed.emit()


func _unhandled_input(event: InputEvent) -> void:
	if not open or not (event is InputEventKey and event.pressed):
		return
	if Actions.pressed(event, &"page_back"):
		end()
	elif Actions.pressed(event, &"page_up", true):
		_move(-1)
	elif Actions.pressed(event, &"page_down", true):
		_move(1)
	elif Actions.pressed(event, &"page_take"):
		_probe()
	elif Actions.pressed(event, &"page_force"):
		_force()
	get_viewport().set_input_as_handled()
