class_name ForgePanel
extends CanvasLayer
## The priest's bench: the old build's workbench page. His words at the top, the five questions
## under them (what's moved, how, how much, how long, across what), what it would cost against the
## most your hands can compose tonight, and what's wrong with it if anything is, in the forge's own
## words. W S walk the questions, A D change the answer, Enter strikes it, Esc puts the tools
## down. The world's stopped while it's up. The rules are all game/forge.gd's, off the sim.

signal closed

const INK := TalkPanel.INK
const PAPER := TalkPanel.PAPER
const DIM := TalkPanel.DIM
const AMBER := TalkPanel.AMBER

var forge: Forge
var open := false
var struck := false   # the last Enter struck one: his words stand till the next key

var _serif: SystemFont
var _italic: SystemFont
var _root: Control
var _who: Label
var _words: RichTextLabel
var _rows: VBoxContainer
var _cost: Label
var _fill: ColorRect
var _mark: ColorRect
var _why: Label
var _keys: Label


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
	shade.color = Color(INK, 0.92)
	shade.set_anchors_preset(Control.PRESET_FULL_RECT)
	shade.mouse_filter = Control.MOUSE_FILTER_IGNORE
	_root.add_child(shade)
	var top := VBoxContainer.new()
	top.anchor_left = 0.2
	top.anchor_right = 0.8
	top.anchor_top = 0.06
	top.anchor_bottom = 0.16
	_root.add_child(top)
	var title := _label(40, AMBER, _serif)
	title.text = "THE BENCH"
	top.add_child(title)
	var rule := ColorRect.new()
	rule.color = Color(AMBER, 0.55)
	rule.custom_minimum_size = Vector2(0, 2)
	top.add_child(rule)
	_who = _label(18, DIM, _italic)
	top.add_child(_who)
	_words = RichTextLabel.new()
	_words.bbcode_enabled = true
	_words.fit_content = true
	_words.scroll_active = false
	_words.anchor_left = 0.2
	_words.anchor_right = 0.8
	_words.anchor_top = 0.19
	_words.anchor_bottom = 0.40
	_words.add_theme_font_override("normal_font", _serif)
	_words.add_theme_font_override("italics_font", _italic)
	_words.add_theme_font_size_override("normal_font_size", 20)
	_words.add_theme_font_size_override("italics_font_size", 18)
	_words.add_theme_color_override("default_color", PAPER)
	_root.add_child(_words)
	_rows = VBoxContainer.new()
	_rows.anchor_left = 0.24
	_rows.anchor_right = 0.76
	_rows.anchor_top = 0.42
	_rows.anchor_bottom = 0.70
	_rows.add_theme_constant_override("separation", 6)
	_root.add_child(_rows)
	var under := VBoxContainer.new()
	under.anchor_left = 0.24
	under.anchor_right = 0.76
	under.anchor_top = 0.72
	under.anchor_bottom = 0.88
	under.add_theme_constant_override("separation", 4)
	_root.add_child(under)
	_cost = _label(19, PAPER, _serif)
	under.add_child(_cost)
	var track := ColorRect.new()
	track.color = Color(DIM, 0.35)
	track.custom_minimum_size = Vector2(0, 4)
	under.add_child(track)
	_fill = ColorRect.new()
	_fill.color = AMBER
	_fill.anchor_bottom = 1.0
	track.add_child(_fill)
	_mark = ColorRect.new()   # where the ceiling is, when the cost runs past it
	_mark.color = PAPER
	_mark.anchor_bottom = 1.0
	_mark.custom_minimum_size = Vector2(2, 0)
	track.add_child(_mark)
	_why = _label(18, Color(0.86, 0.42, 0.30), _italic)
	_why.autowrap_mode = TextServer.AUTOWRAP_WORD_SMART
	under.add_child(_why)
	_keys = _label(18, DIM, _serif)
	_keys.anchor_left = 0.2
	_keys.anchor_right = 0.8
	_keys.anchor_top = 0.92
	_keys.horizontal_alignment = HORIZONTAL_ALIGNMENT_RIGHT
	_root.add_child(_keys)


func _label(size: int, color: Color, font: SystemFont) -> Label:
	var l := Label.new()
	l.add_theme_font_override("font", font)
	l.add_theme_font_size_override("font_size", size)
	l.add_theme_color_override("font_color", color)
	return l


func begin(line: String) -> void:
	open = true
	struck = false
	_who.text = "%s, ACROSS THE TABLE" % String(forge.priest.get("name", "THE PRIEST")).to_upper()
	_words.text = line
	_refresh()
	Sound.play("BookOpen")
	_root.visible = true


func end() -> void:
	if not open:
		return
	open = false
	forge.close()
	_root.visible = false
	Sound.play("BookClose")
	closed.emit()


func _refresh() -> void:
	for k in _rows.get_children():
		_rows.remove_child(k)
		k.queue_free()
	for r: Dictionary in forge.rows():
		var line := HBoxContainer.new()
		var on: bool = r["on"]
		var mark := _label(20, AMBER, _serif)
		mark.text = ">" if on else ""
		mark.custom_minimum_size = Vector2(22, 0)
		line.add_child(mark)
		var called := _label(20, PAPER if on else DIM, _serif)
		called.text = String(r["label"])
		called.custom_minimum_size = Vector2(170, 0)
		line.add_child(called)
		var value := _label(20, AMBER if on else PAPER, _serif)
		value.text = ("<  %s  >" if on else "%s") % String(r["value"])
		line.add_child(value)
		_rows.add_child(line)
	var c := forge.cost()
	_cost.text = "COST %d.  YOUR HANDS HOLD UP TO %d TONIGHT." % [c.x, c.y]
	var most := float(maxi(c.x, c.y))
	_fill.anchor_right = clampf(float(c.x) / maxf(most, 1.0), 0.0, 1.0)
	_fill.color = AMBER if c.x <= c.y else Color(0.86, 0.42, 0.30)
	_mark.visible = c.x > c.y
	_mark.anchor_left = clampf(float(c.y) / maxf(most, 1.0), 0.0, 1.0)
	_mark.anchor_right = _mark.anchor_left
	_why.text = forge.problem()
	_keys.text = "ENTER  another   ESC  done" if struck else "W S  the question   A D  the answer   ENTER  strike it   ESC  tools down"


func _unhandled_input(event: InputEvent) -> void:
	if not open or not (event is InputEventKey and event.pressed):
		return
	get_viewport().set_input_as_handled()
	if Actions.pressed(event, &"page_back"):
		end()
		return
	if struck:
		if Actions.pressed(event, &"page_take"):
			struck = false
			forge.again()
			_words.text = forge.bark(["forge.opened"])
			Sound.play("UiConfirm")
			_refresh()
		return
	if Actions.pressed(event, &"page_up", true):
		forge.move(-1)
		Sound.play("UiTick")
	elif Actions.pressed(event, &"page_down", true):
		forge.move(1)
		Sound.play("UiTick")
	elif Actions.pressed(event, &"page_left", true):
		forge.adjust(-1)
		Sound.play("UiTick")
	elif Actions.pressed(event, &"page_right", true):
		forge.adjust(1)
		Sound.play("UiTick")
	elif Actions.pressed(event, &"page_take"):
		var got := forge.commit()
		_words.text = String(got["text"])
		struck = got["ok"]
	else:
		return
	_refresh()
