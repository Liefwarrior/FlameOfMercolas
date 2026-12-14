class_name Plate
extends PanelContainer
## The dark plate words sit on when they're out on the world and not on a page: the casebook's
## note, what somebody says as you go by, the steel's lines, the duel's lesson and the keys you
## get told the once. The pages' own look -- laid on the ink, an amber rule along the top, the
## same face, no outlines -- so a line in the street reads as the same game as the page it'd open.
##
## It hugs its words, no wider than `most`, and grows out from where it's pinned (pin()): a line
## said at the foot of the glass grows up or down from its spot, the note in the corner grows
## right and down. Every label on it wraps once it gets that wide.

const PAD := Vector2(22, 12)    # round the words, on the 1920 x 1080 the glass is laid out against

var most := 900.0               # widest it gets, plate and all, before its words break
var box: VBoxContainer          # the lines, top to bottom

var _at := Vector2.ZERO         # where it's pinned, off its anchor
var _was := "-"                 # the words it was last fitted round
static var _look: StyleBoxFlat


## The plate itself: the ink the pages are laid on, nearly as dark, and their amber rule.
static func look() -> StyleBoxFlat:
	if _look == null:
		var s := StyleBoxFlat.new()
		s.bg_color = Color(TalkPanel.INK, 0.82)
		s.border_color = Color(TalkPanel.AMBER, 0.55)
		s.border_width_top = 2
		s.content_margin_left = PAD.x
		s.content_margin_right = PAD.x
		s.content_margin_top = PAD.y
		s.content_margin_bottom = PAD.y
		_look = s
	return _look


func _init() -> void:
	add_theme_stylebox_override("panel", look())
	mouse_filter = Control.MOUSE_FILTER_IGNORE
	box = VBoxContainer.new()
	box.add_theme_constant_override("separation", 2)
	box.mouse_filter = Control.MOUSE_FILTER_IGNORE
	add_child(box)
	minimum_size_changed.connect(func() -> void: _repin.call_deferred())


## A line of words on it, in the pages' face: no outline, it's got the plate behind it.
func line(size: int, colour: Color, italic := false, centred := false) -> Label:
	var l := Label.new()
	l.add_theme_font_override("font", TalkPanel.face(italic))
	l.add_theme_font_size_override("font_size", size)
	l.add_theme_color_override("font_color", colour)
	l.autowrap_mode = TextServer.AUTOWRAP_WORD_SMART
	l.horizontal_alignment = HORIZONTAL_ALIGNMENT_CENTER if centred else HORIZONTAL_ALIGNMENT_LEFT
	l.mouse_filter = Control.MOUSE_FILTER_IGNORE
	box.add_child(l)
	return l


## Pin it to a point on the glass (`ax`, `ay` of the way across and down, then `at` pixels off
## that) and say which way it grows from there.
func pin(ax: float, ay: float, at: Vector2, h: Control.GrowDirection, v: Control.GrowDirection) -> void:
	anchor_left = ax
	anchor_right = ax
	anchor_top = ay
	anchor_bottom = ay
	grow_horizontal = h
	grow_vertical = v
	_at = at
	fit()


## The words changed: every line as wide as its longest run, up to `most`, and the plate round
## them from its pin again -- so it comes in round a short line as well as out round a long one.
func fit() -> void:
	var inner := most - PAD.x * 2.0
	var w := 0.0
	for l: Node in box.get_children():
		if not (l is Label) or not (l as Label).visible:
			continue
		var font := (l as Label).get_theme_font("font")
		var px := (l as Label).get_theme_font_size("font_size")
		for run in (l as Label).text.split("\n"):
			w = maxf(w, font.get_string_size(run, HORIZONTAL_ALIGNMENT_LEFT, -1, px).x)
	w = minf(ceilf(w) + 2.0, inner)
	for l: Node in box.get_children():
		if l is Label:
			(l as Label).custom_minimum_size.x = w
	_repin()
	self_modulate.a = 1.0 if has_words() else 0.0


func _repin() -> void:
	offset_left = _at.x
	offset_right = _at.x
	offset_top = _at.y
	offset_bottom = _at.y


## Words put straight on a line (or a line shown or hidden) get fitted round the next frame, and
## with nothing to read there's no plate either.
func _process(_delta: float) -> void:
	var now := ""
	for l: Node in box.get_children():
		if l is Label:
			now += ("%s|" % (l as Label).text) if (l as Label).visible else "-|"
	if now != _was:
		_was = now
		self_modulate.a = 1.0 if has_words() else 0.0
		fit()


## Whether there's anything on it to read.
func has_words() -> bool:
	for l: Node in box.get_children():
		if l is Label and (l as Label).visible and not (l as Label).text.strip_edges().is_empty():
			return true
	return false
