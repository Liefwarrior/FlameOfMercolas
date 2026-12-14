class_name CourtPanel
extends CanvasLayer
## The bench. The old build's court page (render/session_court.cpp), drawn off the ledger the way
## that one was: who laid the paper, what the ward has you for, what the paper asks for, the
## priest's words, and the rows.
##
##     1  I DID IT.          a confession, weighed as it's given
##     2  I DID NOT.         a denial, with the priest's own doubt in it
##     3  HEAR THE PAPER     the sheet in words, before you speak (0 or Esc goes back)
##
## A row takes two presses: the first arms it ("-- SURE?"), the second says it. Moving off it
## calls it off, and so does Esc. There's no leaving the bench. Once it's said, the weighing's put
## up in numbers, the answer under it, and after a breath the one row that serves it.
##
##     W / S, the pad's up and down    move      E, Space    press the row      Esc    call it off
##
## Everything it shows is game/justice.gd's page(); everything it does goes back through there.

const INK := TalkPanel.INK
const PAPER := TalkPanel.PAPER
const DIM := TalkPanel.DIM
const AMBER := TalkPanel.AMBER
const NUMBER := Color("9ccf7a")      # SPARED in the number green
const RED := Color("e0573f")         # the hand and the rope in the tag's red

var justice: Justice
var open := false
var cursor := 0
var armed := -1
var paper_open := false
var offered := false
var last: Dictionary = {}            # the page as last drawn, for a check to read

var _hold := 0.0
var _serif: SystemFont
var _italic: SystemFont
var _root: Control
var _readout: Label
var _laid: Label
var _charge: Label
var _asks: Label
var _officer: Label
var _priest: Label
var _sums: Label
var _verdict: Label
var _sentence: Label
var _rows: Label
var _consequence: Label
var _keys: Label


func _ready() -> void:
	layer = 32
	process_mode = Node.PROCESS_MODE_ALWAYS
	_serif = TalkPanel.face()
	_italic = TalkPanel.face(true)
	_root = Control.new()
	_root.set_anchors_preset(Control.PRESET_FULL_RECT)
	_root.mouse_filter = Control.MOUSE_FILTER_IGNORE
	_root.visible = false
	add_child(_root)
	var shade := ColorRect.new()
	shade.color = Color(INK, 0.94)
	shade.set_anchors_preset(Control.PRESET_FULL_RECT)
	shade.mouse_filter = Control.MOUSE_FILTER_IGNORE
	_root.add_child(shade)
	_readout = _label(20, DIM, _serif)
	_readout.anchor_left = 0.6
	_readout.anchor_right = 0.94
	_readout.anchor_top = 0.05
	_readout.horizontal_alignment = HORIZONTAL_ALIGNMENT_RIGHT
	_root.add_child(_readout)
	var col := VBoxContainer.new()
	col.anchor_left = 0.18
	col.anchor_right = 0.82
	col.anchor_top = 0.09
	col.anchor_bottom = 0.95
	col.add_theme_constant_override("separation", 12)
	_root.add_child(col)
	_laid = _label(20, DIM, _serif)
	col.add_child(_laid)
	_charge = _label(30, PAPER, _serif)
	col.add_child(_charge)
	_asks = _label(24, AMBER, _serif)
	col.add_child(_asks)
	var rule := ColorRect.new()
	rule.color = Color(AMBER, 0.55)
	rule.custom_minimum_size = Vector2(0, 2)
	col.add_child(rule)
	_officer = _label(22, DIM, _italic)
	col.add_child(_officer)
	_priest = _label(26, PAPER, _italic)
	col.add_child(_priest)
	_sums = _label(22, DIM, _serif)
	col.add_child(_sums)
	_verdict = _label(44, AMBER, _serif)
	col.add_child(_verdict)
	_sentence = _label(26, PAPER, _serif)
	col.add_child(_sentence)
	_rows = _label(28, PAPER, _serif)
	col.add_child(_rows)
	_consequence = _label(20, DIM, _serif)
	col.add_child(_consequence)
	_keys = _label(18, DIM, _serif)
	col.add_child(_keys)


func _label(size: int, color: Color, font: SystemFont) -> Label:
	var l := Label.new()
	l.add_theme_font_override("font", font)
	l.add_theme_font_size_override("font_size", size)
	l.add_theme_color_override("font_color", color)
	l.autowrap_mode = TextServer.AUTOWRAP_WORD_SMART
	return l


## Up, for the hearing on the ledger. A hearing that's already judged holds its badge the beat a
## fresh one does.
func begin() -> void:
	open = true
	cursor = 0
	armed = -1
	paper_open = false
	offered = false
	_hold = justice.rule[Justice.Rule.HOLD] / 60.0 if _judged() else 0.0
	Sound.play("UiOpen")
	_root.visible = true
	refresh()


func end() -> void:
	open = false
	_root.visible = false


func _judged() -> bool:
	var h := justice.hearing()
	return h.size() > 0 and h[Justice.Hearing.STAGE] == Justice.Stage.JUDGED


func _process(delta: float) -> void:
	if not open or offered or not _judged():
		return
	_hold -= delta
	if _hold <= 0.0:
		offered = true
		refresh()


func refresh() -> void:
	last = justice.page(cursor, armed, paper_open, offered)
	cursor = int(last.get("cursor", 0))
	_readout.text = String(last.get("readout", ""))
	_laid.text = String(last.get("laid", ""))
	_charge.text = String(last.get("charge", ""))
	_asks.text = String(last.get("asks", ""))
	var view := String(last.get("view", ""))
	_officer.text = ("%s: %s" % [last["officer"], last.get("officer_says", "")]) if last.has("officer") else ""
	_officer.visible = not _officer.text.is_empty()
	_priest.text = String(last.get("priest", ""))
	_priest.visible = not _priest.text.is_empty()
	_sums.visible = view == "paper" or view == "judged"
	if view == "paper":
		_sums.text = "\n".join(PackedStringArray(last.get("paper", [])))
	elif view == "judged":
		_sums.text = "%s\n%s\n%s" % [last.get("arithmetic", ""), last.get("plea_term", ""), last.get("lines", "")]
	_verdict.visible = view == "judged"
	_sentence.visible = view == "judged"
	if view == "judged":
		_verdict.text = String(last.get("verdict", ""))
		var j := int(last.get("judgment", 0))
		_verdict.add_theme_color_override("font_color", NUMBER if j == Justice.Judgment.SPARED else
				(RED if j in [Justice.Judgment.HAND, Justice.Judgment.COMMUTED, Justice.Judgment.ROPE] else AMBER))
		_sentence.text = String(last.get("sentence", ""))
	var text := ""
	var rows: Array = last.get("rows", [])
	for k in rows.size():
		var r: Dictionary = rows[k]
		text += "%s%s - %s\n" % ["> " if k == cursor else "  ", r["key"], r["label"]]
	_rows.text = text.strip_edges(false, true)
	_consequence.text = String(last.get("consequence", ""))
	_consequence.visible = view != "judged"
	_keys.text = "" if rows.is_empty() else ("W S  move     E  press     ESC  %s" % (
			"the rows" if paper_open else ("call it off" if armed >= 0 else "--")))


## The row the cursor's on, pressed: the first press arms it, the second says it. HEAR THE PAPER
## and BACK don't arm. True if something was said.
func choose() -> bool:
	var rows: Array = last.get("rows", [])
	if rows.is_empty():
		return false
	var kind := int(rows[cursor]["kind"])
	match kind:
		Justice.Row.PAPER:
			paper_open = true
			armed = -1
			Sound.play("UiTick")
			refresh()
			return false
		Justice.Row.BACK:
			paper_open = false
			armed = -1
			cursor = 0
			Sound.play("UiTick")
			refresh()
			return false
	if armed != cursor:
		armed = cursor
		Sound.play("UiTick")
		refresh()
		return false
	armed = -1
	match kind:
		Justice.Row.GUILTY:
			_said(justice.plead(Justice.Plea.GUILTY))
		Justice.Row.NOT_GUILTY:
			_said(justice.plead(Justice.Plea.NOT_GUILTY))
		Justice.Row.NO_PLEA:
			_said(justice.plead(Justice.Plea.NO_PLEA))
		Justice.Row.SERVE:
			Sound.play("UiConfirm")
			justice.serve()
			return true
	return true


func _said(a: Dictionary) -> void:
	if not bool(a.get("heard", false)):
		Sound.play("UiError")
		refresh()
		return
	Sound.play("UiConfirm")
	paper_open = false
	cursor = 0
	offered = false
	_hold = justice.rule[Justice.Rule.HOLD] / 60.0
	refresh()


## A printed digit: the row it prints (BACK prints 0). A digit on another row than the armed one
## calls that one off.
func pick(slot: int) -> bool:
	var rows: Array = last.get("rows", [])
	for k in rows.size():
		if String(rows[k]["key"]) == str(slot):
			if armed >= 0 and armed != k:
				armed = -1
			cursor = k
			return choose()
	return false


func move(by: int) -> void:
	var rows: Array = last.get("rows", [])
	armed = -1
	if rows.is_empty():
		return
	cursor = posmod(cursor + by, rows.size())
	Sound.play("UiTick")
	refresh()


## Esc: the armed row called off, or the paper put down. Nothing leaves the bench.
func back() -> void:
	if armed >= 0:
		armed = -1
	elif paper_open:
		paper_open = false
		cursor = 0
	refresh()


func _unhandled_input(event: InputEvent) -> void:
	if not open or not (event is InputEventKey and event.pressed):
		return
	var slot := Actions.slot(event)
	if slot >= 0:
		pick((slot + 1) % 10)   # the 1 key is slot 0, and the 0 key's slot 9 prints 0
	elif Actions.pressed(event, &"page_back"):
		back()
	elif Actions.pressed(event, &"page_up", true):
		move(-1)
	elif Actions.pressed(event, &"page_down", true):
		move(1)
	elif Actions.pressed(event, &"page_take"):
		choose()
	if is_inside_tree():   # a row that moved you on has the cell gone already
		get_viewport().set_input_as_handled()
