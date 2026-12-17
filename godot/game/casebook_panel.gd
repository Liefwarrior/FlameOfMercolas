class_name CasebookPanel
extends CanvasLayer
## The casebook page (J), and the few words in the corner that say something just went into it.

signal closed

const INK := TalkPanel.INK
const PAPER := TalkPanel.PAPER
const DIM := TalkPanel.DIM
const AMBER := TalkPanel.AMBER
const SOFT := Color("b9ad92")   # the page's quieter words: DIM brought up off the dark, so they read at a glance
const NOTE_TOP := 72.0     # where the note's plate starts down the glass: clear of the compass's foot (48)
const LONG_NOTE := 48      # a line longer than this in the note is something read, not a name
const GROUPS := [[Casebook.OPEN, "TO LOOK AT"], [Casebook.FOLLOWED, "LOOKED AT"], [Casebook.COLD, "WENT COLD"]]

var book: Casebook
var open := false

var _serif: SystemFont
var _italic: SystemFont
var _root: Control
var _title: Label
var _hook: Label
var _scroll: ScrollContainer
var _list: VBoxContainer
var _entry: RichTextLabel
var _top: VBoxContainer
var _under: Control
var _ids: Array = []          # lead ids in the order the list shows them
var _rows: Array = []         # the button for each
var _sel := 0
var _note: Plate
var _note_head: Label
var _note_line: Label
var _note_sub: Label
var _waiting: Array = []      # notes still to show: [head, line, sub]
var _showing := false
var _note_ms := 0             # when the note that's up went up (ticks)
var _note_tw: Tween           # and what's taking it up and down


func _face(italic: bool) -> SystemFont:
	return TalkPanel.face(italic)


func _label(font: Font, size: int, colour: Color, outline := 0) -> Label:
	var l := Label.new()
	l.add_theme_font_override("font", font)
	l.add_theme_font_size_override("font_size", size)
	l.add_theme_color_override("font_color", colour)
	if outline > 0:   # words that sit straight on the world
		l.add_theme_color_override("font_outline_color", Color(INK, 0.85))
		l.add_theme_constant_override("outline_size", outline)
		l.add_theme_color_override("font_shadow_color", Color(INK, 0.7))
		l.add_theme_constant_override("shadow_offset_y", 2)
		l.add_theme_constant_override("shadow_outline_size", outline + 6)
	return l


func _ready() -> void:
	layer = 11
	_serif = _face(false)
	_italic = _face(true)

	# the note in the corner, on a plate: its top well under the compass, its right edge short of
	# the middle, where the clock and the purse come up
	_note = Plate.new()
	_note.modulate.a = 0.0
	add_child(_note)
	_note_head = _note.line(17, DIM.lerp(PAPER, 0.55))
	_note_line = _note.line(30, AMBER)
	_note_sub = _note.line(23, PAPER, true)
	_place_note()

	# the page
	_root = Control.new()
	_root.set_anchors_preset(Control.PRESET_FULL_RECT)
	_root.visible = false
	add_child(_root)
	var dark := ColorRect.new()
	dark.color = Color(INK, 0.94)
	dark.set_anchors_preset(Control.PRESET_FULL_RECT)
	_root.add_child(dark)

	# one column down the page, so however long the case's own line runs the list starts under it
	var page := VBoxContainer.new()
	page.anchor_left = 0.10
	page.anchor_right = 0.90
	page.anchor_top = 0.085
	page.anchor_bottom = 1.0
	page.offset_bottom = -Steel.CORNER.y   # clear of the bars
	page.add_theme_constant_override("separation", 0)
	_root.add_child(page)
	var top := VBoxContainer.new()
	top.add_theme_constant_override("separation", 4)
	page.add_child(top)
	var kicker := _label(_serif, 18, SOFT)
	kicker.text = "CASEBOOK"
	top.add_child(kicker)
	_title = _label(_serif, 58, AMBER)
	top.add_child(_title)
	_hook = _label(_italic, 26, PAPER)
	_hook.autowrap_mode = TextServer.AUTOWRAP_WORD_SMART
	top.add_child(_hook)

	var rule := ColorRect.new()
	rule.color = Color(AMBER, 0.55)
	rule.custom_minimum_size = Vector2(0, 2)
	page.add_child(rule)
	var under := Control.new()   # the breath between the rule and the list
	page.add_child(under)
	_top = top
	_under = under
	_root.resized.connect(_room)

	var cols := HBoxContainer.new()
	cols.size_flags_vertical = Control.SIZE_EXPAND_FILL
	cols.add_theme_constant_override("separation", 0)
	page.add_child(cols)
	_scroll = ScrollContainer.new()
	_scroll.size_flags_horizontal = Control.SIZE_EXPAND_FILL
	_scroll.size_flags_stretch_ratio = 0.32
	_scroll.horizontal_scroll_mode = ScrollContainer.SCROLL_MODE_DISABLED
	cols.add_child(_scroll)
	_list = VBoxContainer.new()
	_list.size_flags_horizontal = Control.SIZE_EXPAND_FILL
	_list.add_theme_constant_override("separation", 0)
	_scroll.add_child(_list)
	var between := Control.new()
	between.size_flags_horizontal = Control.SIZE_EXPAND_FILL
	between.size_flags_stretch_ratio = 0.06
	cols.add_child(between)

	_entry = RichTextLabel.new()
	_entry.bbcode_enabled = true
	_entry.size_flags_horizontal = Control.SIZE_EXPAND_FILL
	_entry.size_flags_stretch_ratio = 0.42
	_entry.add_theme_font_override("normal_font", _serif)
	_entry.add_theme_font_override("italics_font", _italic)
	_entry.add_theme_font_size_override("normal_font_size", 28)
	_entry.add_theme_font_size_override("italics_font_size", 25)
	_entry.add_theme_color_override("default_color", PAPER)
	_entry.add_theme_constant_override("line_separation", 7)
	cols.add_child(_entry)

	var foot := _label(_serif, 18, SOFT)
	foot.text = "J    close"
	foot.anchor_left = 0.70
	foot.anchor_right = 0.90
	foot.anchor_top = 0.925
	foot.horizontal_alignment = HORIZONTAL_ALIGNMENT_RIGHT
	_root.add_child(foot)

	book.opened.connect(_on_opened)
	book.looked.connect(_on_looked)
	book.turned.connect(_on_turned)


## The rule sits where it always has, a sixth of the way down, unless the case's own line runs
## past it; then it's under the line, and the list under that.
func _room() -> void:
	_top.custom_minimum_size.y = 0.16 * _root.size.y
	_under.custom_minimum_size.y = 0.035 * _root.size.y


# ---------------------------------------------------------------- the note
func _place_note() -> void:
	var glass := get_viewport().get_visible_rect().size if is_inside_tree() else Vector2(1920, 1080)
	_note.most = 0.395 * glass.x
	_note.pin(0.055, 0.0, Vector2(0, NOTE_TOP), Control.GROW_DIRECTION_END, Control.GROW_DIRECTION_END)


func _on_opened(id: String) -> void:
	_waiting.append(["NEW IN THE CASEBOOK", book.text(id, "place"), book.text(id, "what"), true])
	_next_note()
	if open:
		_refresh()


func _on_turned(id: String) -> void:
	_waiting.append(["BACK IN THE CASEBOOK", book.text(id, "place"), "It went nowhere. Look again.", true])
	_next_note()
	if open:
		_refresh()


func _on_looked(id: String, fresh: Array) -> void:
	var to: Array = fresh.map(func(o: String) -> String: return book.text(o, "place"))
	_waiting.append(["CASEBOOK    " + book.text(id, "place").to_upper(), book.text(id, "found"),
			"" if to.is_empty() else "It points to " + ", ".join(to) + ".", true])
	_next_note()
	if open:
		_refresh()


## A few words in the corner that aren't about a lead: where you've just walked into.
func say(head: String, line: String, sub := "", news := false) -> void:
	_waiting.append([head, line, sub, news])
	_next_note()


func _next_note() -> void:
	if _showing or _waiting.is_empty():
		return
	_showing = true
	var n: Array = _waiting.pop_front()
	if n[3]:   # the book has something new in it: a page turns. Where you've walked into is just words
		Sound.play("CaseNews")
	_note_head.text = n[0]
	_note_line.text = n[1]
	_note_sub.text = n[2]
	_note_sub.visible = not String(n[2]).is_empty()
	# a place's name is a heading; what was found there is something to read, and set like the page's
	var long := String(n[1]).length() > LONG_NOTE
	_note_line.add_theme_font_size_override("font_size", 24 if long else 30)
	_note_line.add_theme_color_override("font_color", PAPER if long else AMBER)
	_place_note()
	_note_ms = Time.get_ticks_msec()
	var tw := create_tween()
	_note_tw = tw
	tw.tween_property(_note, "modulate:a", 1.0, 0.35)
	tw.tween_interval(3.2 + 0.03 * String(n[1]).length())
	tw.tween_property(_note, "modulate:a", 0.0, 0.6)
	tw.tween_callback(func() -> void:
		_showing = false
		_next_note())


## A page just came up over the world: a note that was already up before it comes down now rather
## than sit on the new page. One that went up as the page opened (what it put in the book) stays.
func hush(older := 0.25) -> void:
	if not _showing or (Time.get_ticks_msec() - _note_ms) * 0.001 < older:
		return
	if _note_tw != null and _note_tw.is_valid():
		_note_tw.kill()
	_note.modulate.a = 0.0
	_showing = false
	_next_note.call_deferred()


# ---------------------------------------------------------------- the page
func toggle() -> void:
	if open:
		shut()
	else:
		show_page()


func show_page() -> void:
	open = true
	Sound.play("BookOpen")
	_note.visible = false
	_room()
	_title.text = book.title()
	_hook.text = book.hook() if not book.closed else "%s\n\nClosed. %s" % [book.hook(), book.closing()]
	_refresh()
	_root.modulate.a = 0.0
	_root.visible = true
	create_tween().tween_property(_root, "modulate:a", 1.0, 0.2)
	Input.mouse_mode = Input.MOUSE_MODE_VISIBLE


func shut() -> void:
	if not open:
		return
	open = false
	_root.visible = false
	Sound.play("BookClose")
	_note.visible = true
	Input.mouse_mode = Input.MOUSE_MODE_CAPTURED
	closed.emit()


## Put the page on a lead by id. False if it isn't in the book.
func turn_to(id: String) -> bool:
	var at := _ids.find(id)
	if at < 0:
		return false
	_sel = at
	_mark()
	return true


func _refresh() -> void:
	var keep: String = _ids[_sel] if _sel < _ids.size() else ""
	for c in _list.get_children():
		_list.remove_child(c)
		c.queue_free()
	_ids.clear()
	_rows.clear()
	for c: String in [""] + book.shelved():   # the case you were sent on, then whatever else the book's taken in
		if not c.is_empty():
			var room := Control.new()
			room.custom_minimum_size = Vector2(0, 34)
			_list.add_child(room)
			var name := _label(_serif, 26, AMBER)
			name.text = book.shelf_text(c, "title")
			_list.add_child(name)
			var why := _label(_italic, 19, SOFT)
			why.text = book.shelf_text(c, "close" if book.shut.has(c) else "hook")
			why.autowrap_mode = TextServer.AUTOWRAP_WORD_SMART
			_list.add_child(why)
		for g in GROUPS:
			var here: Array = book.order.filter(func(id: String) -> bool:
				return book.state[id] == g[0] and book.case_of(id) == c)
			if here.is_empty():
				continue
			var gap := Control.new()
			gap.custom_minimum_size = Vector2(0, 0 if _ids.is_empty() else 22)
			_list.add_child(gap)
			var h := _label(_serif, 17, SOFT)
			h.text = g[1]
			_list.add_child(h)
			for id: String in here:
				var i := _ids.size()
				var b := Button.new()
				b.flat = true
				b.alignment = HORIZONTAL_ALIGNMENT_LEFT
				b.focus_mode = Control.FOCUS_NONE
				b.add_theme_font_override("font", _serif)
				b.add_theme_font_size_override("font_size", 28)
				b.add_theme_color_override("font_color", PAPER if g[0] == Casebook.OPEN else SOFT.lerp(PAPER, 0.5))
				b.add_theme_color_override("font_hover_color", AMBER)
				b.pressed.connect(func() -> void:
					_sel = i
					_mark())
				_list.add_child(b)
				var what := _label(_italic, 20, SOFT)
				what.text = "      " + book.text(id, "what")
				what.autowrap_mode = TextServer.AUTOWRAP_WORD_SMART
				_list.add_child(what)
				if g[0] == Casebook.COLD:   # kept in the book, struck through
					var strike := ColorRect.new()
					strike.color = Color(DIM, 0.9)
					strike.position = Vector2(30, 23)
					strike.size = Vector2(_serif.get_string_size(book.text(id, "place"), HORIZONTAL_ALIGNMENT_LEFT, -1, 28).x + 4, 2)
					strike.mouse_filter = Control.MOUSE_FILTER_IGNORE
					b.add_child(strike)
				_ids.append(id)
				_rows.append(b)
	_sel = maxi(0, _ids.find(keep))
	_mark()


func _mark() -> void:
	for i in _rows.size():
		(_rows[i] as Button).text = (char(0x203A) + "  " if i == _sel else "    ") + book.text(_ids[i], "place")
	if _ids.is_empty():
		_entry.text = ""
		return
	_scroll.ensure_control_visible.call_deferred(_rows[_sel])
	var id: String = _ids[_sel]
	var dim := SOFT.to_html(false)
	var bb := "[font_size=42][color=#%s]%s[/color][/font_size]\n" % [AMBER.to_html(false), book.text(id, "place")]
	bb += "[i][color=#%s]%s[/color][/i]\n\n" % [dim, book.text(id, "what")]
	var st := book.state_of(id)
	if st == Casebook.OPEN and book.back.has(id):   # a dead end that has turned around
		bb += "[s]%s[/s]\n\n" % book.first_found(id)
		bb += "[i][color=#%s]It went nowhere. Look again.[/color][/i]" % dim
	elif st == Casebook.OPEN:
		bb += "[i][color=#%s]Not yet looked at.[/color][/i]" % dim
	else:
		bb += book.text(id, "found") + "\n\n"
		bb += "[color=#%s]%s[/color]" % [SOFT.lerp(PAPER, 0.6).to_html(false), book.text(id, "detail")]
		if st == Casebook.COLD:
			bb += "\n\n[i][color=#%s]It went nowhere.[/color][/i]" % dim
	var from: Array = book.pointed_from(id).map(func(o: String) -> String: return book.text(o, "place"))
	if book.told_by.has(id) and not book.told_by[id] in from:
		from.push_front(book.told_by[id])
	if not from.is_empty():
		from[0] = String(from[0]).substr(0, 1).to_upper() + String(from[0]).substr(1)
		bb += "\n\n[font_size=21][color=#%s]HEARD OF FROM[/color][/font_size]\n%s" % [dim, ",  ".join(from)]
	var to: Array = []
	if st == Casebook.FOLLOWED:
		for o: String in book.leads[id].get("opens", []):
			if book.state_of(o) != Casebook.UNKNOWN:
				to.append(book.text(o, "place"))
	if not to.is_empty():
		bb += "\n\n[font_size=21][color=#%s]POINTS TO[/color][/font_size]\n%s" % [dim, ",  ".join(to)]
	_entry.text = bb


func _unhandled_input(event: InputEvent) -> void:
	if not open or not (event is InputEventKey and event.pressed):
		return
	if Actions.pressed(event, &"page_back") or Actions.pressed(event, &"page_tab") or Actions.pressed(event, &"menu"):
		shut()
	elif Actions.pressed(event, &"page_down", true) and not _ids.is_empty():
		_sel = (_sel + 1) % _ids.size()
		Sound.play("BookFlip")
		_mark()
	elif Actions.pressed(event, &"page_up", true) and not _ids.is_empty():
		_sel = (_sel - 1 + _ids.size()) % _ids.size()
		Sound.play("BookFlip")
		_mark()
	else:
		return
	get_viewport().set_input_as_handled()
