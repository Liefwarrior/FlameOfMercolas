class_name JournalPanel
extends CanvasLayer
## The journal page: the index of everything you've heard and everybody who told you (game/journal.gd).
##
## L (the journal key) opens it out in the street; on the casebook page, I or the pad's Y turns over
## to it, the way the old build's did. Tabs along the top (A and D, the arrows, Tab, the pad's
## D-pad or shoulders) pick All, Topics, People, Places or Leads; W and S go down the list, E or
## Enter reads one, and a link in what's read goes to that entry. Typing a letter that isn't one
## of those keys starts a search of the titles, and / starts one with any letter (Backspace takes a
## letter off, Esc lets it go; the arrows still work while you type). Shift and a letter jumps
## the list to it. Esc steps back
## out of an entry, then out of a search, then shuts the page.

signal closed

const INK := TalkPanel.INK
const PAPER := TalkPanel.PAPER
const DIM := TalkPanel.DIM
const AMBER := TalkPanel.AMBER
const SOFT := CasebookPanel.SOFT

var journal: Journal
var casebook: CasebookPanel   # the page it's turned to from, if any
var scene: Node               # to ask whether the world's free to open it over
var open := false

var _root: Control
var _tabs: HBoxContainer
var _search: Label
var _scroll: ScrollContainer
var _list: VBoxContainer
var _entry: RichTextLabel
var _foot: Label
var _filter := 0
var _needle := ""
var _shown: Array = []    # the entries the list has, in order
var _rows: Array = []
var _sel := 0
var _reading := false     # an entry's up big; Esc comes back to the list
var _from_book := false   # opened off the casebook: shutting it goes back there
var _hunting := false     # / was pressed: every letter's the search's now, the list's keys too


func _ready() -> void:
	layer = 12
	process_mode = Node.PROCESS_MODE_ALWAYS   # the world stops under it
	var serif := TalkPanel.face()
	var italic := TalkPanel.face(true)
	_root = Control.new()
	_root.set_anchors_preset(Control.PRESET_FULL_RECT)
	_root.visible = false
	add_child(_root)
	var dark := ColorRect.new()
	dark.color = Color(INK, 0.95)
	dark.set_anchors_preset(Control.PRESET_FULL_RECT)
	_root.add_child(dark)

	var page := VBoxContainer.new()
	page.anchor_left = 0.10
	page.anchor_right = 0.90
	page.anchor_top = 0.085
	page.anchor_bottom = 0.92
	page.add_theme_constant_override("separation", 8)
	_root.add_child(page)
	var kicker := _label(serif, 18, SOFT)
	kicker.text = "JOURNAL"
	page.add_child(kicker)
	_tabs = HBoxContainer.new()
	_tabs.add_theme_constant_override("separation", 34)
	page.add_child(_tabs)
	for i in Journal.FILTERS.size():
		var t := Button.new()
		t.flat = true
		t.focus_mode = Control.FOCUS_NONE
		t.add_theme_font_override("font", serif)
		t.add_theme_font_size_override("font_size", 30)
		t.text = Journal.FILTERS[i]
		t.pressed.connect(func() -> void: _set_filter(i))
		_tabs.add_child(t)
	_search = _label(italic, 22, SOFT)
	page.add_child(_search)
	var rule := ColorRect.new()
	rule.color = Color(AMBER, 0.55)
	rule.custom_minimum_size = Vector2(0, 2)
	page.add_child(rule)

	var cols := HBoxContainer.new()
	cols.size_flags_vertical = Control.SIZE_EXPAND_FILL
	page.add_child(cols)
	_scroll = ScrollContainer.new()
	_scroll.size_flags_horizontal = Control.SIZE_EXPAND_FILL
	_scroll.size_flags_stretch_ratio = 0.34
	_scroll.horizontal_scroll_mode = ScrollContainer.SCROLL_MODE_DISABLED
	cols.add_child(_scroll)
	_list = VBoxContainer.new()
	_list.size_flags_horizontal = Control.SIZE_EXPAND_FILL
	_list.add_theme_constant_override("separation", 0)
	_scroll.add_child(_list)
	var between := Control.new()
	between.size_flags_horizontal = Control.SIZE_EXPAND_FILL
	between.size_flags_stretch_ratio = 0.05
	cols.add_child(between)
	_entry = RichTextLabel.new()
	_entry.bbcode_enabled = true
	_entry.size_flags_horizontal = Control.SIZE_EXPAND_FILL
	_entry.size_flags_stretch_ratio = 0.50
	_entry.add_theme_font_override("normal_font", serif)
	_entry.add_theme_font_override("italics_font", italic)
	_entry.add_theme_font_size_override("normal_font_size", 26)
	_entry.add_theme_font_size_override("italics_font_size", 24)
	_entry.add_theme_color_override("default_color", PAPER)
	_entry.add_theme_constant_override("line_separation", 6)
	# the title's set bigger than the body, and its top was cut off at the rule without this
	var room := StyleBoxEmpty.new()
	room.content_margin_top = 12.0
	_entry.add_theme_stylebox_override("normal", room)
	_entry.meta_underlined = false
	_entry.meta_clicked.connect(func(meta: Variant) -> void: _follow(String(meta)))
	cols.add_child(_entry)

	_foot = _label(serif, 18, SOFT)
	_foot.anchor_left = 0.10
	_foot.anchor_right = 0.90
	_foot.anchor_top = 0.94
	_foot.horizontal_alignment = HORIZONTAL_ALIGNMENT_RIGHT
	_root.add_child(_foot)


func _label(font: Font, size: int, colour: Color) -> Label:
	var l := Label.new()
	l.add_theme_font_override("font", font)
	l.add_theme_font_size_override("font_size", size)
	l.add_theme_color_override("font_color", colour)
	return l


## Whether the world's free to put the page over: nobody talking, no other page up.
func _free() -> bool:
	if scene == null:
		return true
	if scene.get("_player") == null or scene.get("_with") is int and int(scene.get("_with")) >= 0 \
			or scene.get("_reading") is int and int(scene.get("_reading")) >= 0 or scene.get("_leaving") == true:
		return false
	for k: String in ["_front", "_ending", "_pack", "_looting", "_picking", "_paper", "_map", "_shop"]:
		var p: Variant = scene.get(k)
		if p is Object and is_instance_valid(p) and (p as Object).get("open") == true:
			return false
	var steel: Variant = scene.get("_steel")
	return not (steel is Object and is_instance_valid(steel) and (steel as Object).get("down") == true)


## A lead's been looked at: if it keeps paper you can read now, the corner says so, once.
func _on_looked(id: String, _fresh: Array) -> void:
	if journal == null or journal.letters == null or casebook == null:
		return
	var note := journal.letters.news(id, journal.book)
	if not note.is_empty():
		casebook.say(note[0], note[1], note[2], true)


func show_page(from_book := false) -> void:
	if journal == null:
		return
	journal.catch_up()
	open = true
	_from_book = from_book
	_reading = false
	_hunting = false
	Sound.play("BookOpen")
	var panel: Variant = scene.get("_panel") if scene != null else null
	if panel is TalkPanel:
		(panel as TalkPanel).prompt("")
	# the casebook's corner note comes off the glass while it's up (the scene takes the compass and
	# the bars down itself, for any page that stops the world)
	if casebook != null:
		casebook.visible = false
	get_tree().paused = true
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
	get_tree().paused = false
	if casebook != null:
		casebook.visible = true
	if _from_book and casebook != null:
		casebook.show_page()
	else:
		Input.mouse_mode = Input.MOUSE_MODE_CAPTURED
	closed.emit()


func _set_filter(i: int) -> void:
	_filter = posmod(i, Journal.FILTERS.size())
	_sel = 0
	_reading = false
	Sound.play("BookFlip")
	_refresh()


func _refresh() -> void:
	var keep: String = String(_shown[_sel]["key"]) if _sel < _shown.size() else ""
	for i in _tabs.get_child_count():
		var t := _tabs.get_child(i) as Button
		t.add_theme_color_override("font_color", AMBER if i == _filter else SOFT)
		t.add_theme_color_override("font_hover_color", AMBER)
	_search.text = ("Looking for:  " + _needle + "_") if _hunting or not _needle.is_empty() else "/  to look for something"
	for c in _list.get_children():
		_list.remove_child(c)
		c.queue_free()
	_rows.clear()
	_shown = journal.entries(_filter, _needle)
	var serif := TalkPanel.face()
	var last := ""
	for i in _shown.size():
		var e: Dictionary = _shown[i]
		var l := Journal.letter(e)
		if l != last:
			var h := _label(serif, 17, SOFT)
			h.text = l
			_list.add_child(h)
			last = l
		var b := Button.new()
		b.flat = true
		b.alignment = HORIZONTAL_ALIGNMENT_LEFT
		b.focus_mode = Control.FOCUS_NONE
		b.add_theme_font_override("font", serif)
		b.add_theme_font_size_override("font_size", 27)
		b.add_theme_color_override("font_color", PAPER if e.get("new", false) else SOFT.lerp(PAPER, 0.5))
		b.add_theme_color_override("font_hover_color", AMBER)
		b.pressed.connect(func() -> void:
			_sel = i
			_reading = true
			_mark())
		_list.add_child(b)
		_rows.append(b)
	_sel = 0
	for i in _shown.size():
		if String(_shown[i]["key"]) == keep:
			_sel = i
	_mark()


func _mark() -> void:
	for i in _rows.size():
		var e: Dictionary = _shown[i]
		(_rows[i] as Button).text = (char(0x203A) + "  " if i == _sel else "    ") + String(e["title"])
	_foot.text = "ESC  back to the list" if _reading else "A D  tabs    W S  list    E  read    type to look    ESC  close"
	if _shown.is_empty():
		_entry.text = "[i][color=#%s]%s[/color][/i]" % [SOFT.to_html(false),
				"Nothing under that." if not _needle.is_empty() else Journal.nothing(_filter)]
		return
	_show_sel.call_deferred()
	_entry.text = journal.page(_shown[_sel])
	_entry.scroll_to_line(0)


## The list scrolled to the one that's picked, once it's laid out (and if it's still the list's).
func _show_sel() -> void:
	if _sel < _rows.size() and is_instance_valid(_rows[_sel]) and _scroll.is_ancestor_of(_rows[_sel]):
		_scroll.ensure_control_visible(_rows[_sel])


## A link in an entry: "<kind>/<key>". Clears the search and the tab if it has to.
func _follow(link: String) -> void:
	var cut := link.find("/")
	if cut < 0:
		return
	var key := link.substr(cut + 1)
	for pass_ in 2:
		for i in _shown.size():
			if String(_shown[i]["key"]) == key:
				_sel = i
				_reading = true
				Sound.play("BookFlip")
				_mark()
				return
		_needle = ""
		_filter = 0
		_refresh()


## Shift and a letter: down the list to the first under it.
func _jump(letter: String) -> void:
	for i in _shown.size():
		if Journal.letter(_shown[i]) >= letter:
			_sel = i
			Sound.play("UiTick")
			_mark()
			return


func _unhandled_input(event: InputEvent) -> void:
	if not (event is InputEventKey and event.pressed) and not (event is InputEventJoypadButton and event.pressed):
		return
	if not open:
		if casebook != null and casebook.open and (Actions.pressed(event, &"journal") or Actions.pressed(event, &"pack")
				or Actions.pressed(event, &"page_alt")):
			casebook.shut()
			show_page(true)
			get_viewport().set_input_as_handled()
		elif Actions.pressed(event, &"journal") and (casebook == null or not casebook.open) and _free():
			show_page()
			get_viewport().set_input_as_handled()
		return
	var k := event as InputEventKey
	var typing := _hunting or not _needle.is_empty()
	if Actions.pressed(event, &"page_back", true):
		if _reading:
			_reading = false
			_mark()
		elif typing:
			_needle = ""
			_hunting = false
			_refresh()
		else:
			shut()
	elif not typing and (Actions.pressed(event, &"journal") or Actions.pressed(event, &"page_alt")):
		shut()
	elif k != null and k.keycode == KEY_BACKSPACE:
		_needle = _needle.substr(0, maxi(0, _needle.length() - 1))
		_sel = 0
		_refresh()
	elif Actions.pressed(event, &"page_tab") or (not typing and Actions.pressed(event, &"page_right", true)) \
			or (k != null and k.keycode == KEY_RIGHT):
		_set_filter(_filter + (-1 if k != null and k.shift_pressed and k.keycode == KEY_TAB else 1))
	elif (not typing and Actions.pressed(event, &"page_left", true)) or (k != null and k.keycode == KEY_LEFT):
		_set_filter(_filter - 1)
	elif (k != null and (k.keycode == KEY_ENTER or k.keycode == KEY_KP_ENTER)) or (not typing and Actions.pressed(event, &"page_take")):
		_reading = not _shown.is_empty()
		_mark()
	elif (k != null and k.keycode == KEY_DOWN) or (not typing and Actions.pressed(event, &"page_down", true)):
		if not _shown.is_empty():
			_sel = (_sel + 1) % _shown.size()
			Sound.play("UiTick")
			_mark()
	elif (k != null and k.keycode == KEY_UP) or (not typing and Actions.pressed(event, &"page_up", true)):
		if not _shown.is_empty():
			_sel = (_sel - 1 + _shown.size()) % _shown.size()
			Sound.play("UiTick")
			_mark()
	elif Actions.pressed(event, &"page_read_down", true):
		_entry.get_v_scroll_bar().value += _entry.size.y * 0.8
	elif Actions.pressed(event, &"page_read_up", true):
		_entry.get_v_scroll_bar().value -= _entry.size.y * 0.8
	elif k != null and k.unicode >= 32 and k.unicode < 127 and not k.ctrl_pressed and not k.alt_pressed:
		var c := char(k.unicode)
		if c == "/" and not typing:
			_hunting = true
			_refresh()
		elif k.shift_pressed and c.to_upper() >= "A" and c.to_upper() <= "Z":
			_jump(c.to_upper())
		else:
			_needle += c
			_sel = 0
			_refresh()
	else:
		return
	get_viewport().set_input_as_handled()
