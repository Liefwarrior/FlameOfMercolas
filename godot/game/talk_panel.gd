class_name TalkPanel
extends CanvasLayer
## The conversation on screen: who you're speaking to, what they said, and what you can ask.
## Also owns the small "E  Master Venn" prompt you get for looking at somebody.
##
## The answer's box is always a whole number of its lines tall, at either text size, and it only
## ever stops scrolled to the top of a line: so no line shows cut in half at its foot, and no line
## shows the feet of its letters under the rule. A long one turns over with Page Up and Page Down,
## or the right stick, as well as the wheel; W and S are the topics.

signal closed

const INK := Color("0d0a08")
const PAPER := Color("eadfc4")
const DIM := Color("9c8f74")
const AMBER := Color("e3a23c")
const FACES := ["Palatino Linotype", "Book Antiqua", "Constantia", "Georgia"]   # stand-ins until the game has its own face
const SIZES := [17, 18, 20, 22, 23, 24, 25, 26, 27, 28, 30, 38, 40, 44, 58, 88]   # every size anything is set in
## How far down the glass the words start: who it is on the left, what to ask on the right. Half
## way, so an answer has room for more than a line or two with the text large.
const WORDS_AT := 0.5
const SIZE := 28                 # the answer's words
const LEADING := 7               # between its lines
const FOOT := 48.0               # what's left under the words at the foot of the glass (the asks stop there too)
const STEP := 0.12               # the right stick held over: a line every this many seconds
const PROMPT_FOOT := -174.0      # the prompt plate's foot, up from the foot of the glass

var talk: Talk
var tags: Dictionary = {}
var open := false
var shop: TradePanel   # where Trade goes, when somebody keeps a counter

var _serif: SystemFont
var _italic: SystemFont
static var _kept: Array = [null, null]   # the upright and the italic, made the once
var _root: Control
var _prompt: Plate        # "E  Master Venn", on the plate everything else said on the glass sits on
var _prompt_line: Label
var _name: Label
var _sub: Label
var _text: RichTextLabel
var _list: VBoxContainer
var _entries: Array = []     # [{ask, text}]
var _choices: Array = []     # topic ids as listed, "" is farewell
var _sel := 0
var _reading := false        # the box is showing a thing looked at, not somebody speaking
var _asks_head: Label
var _asks_rule: ColorRect
var _said: VBoxContainer
var _more: Label             # the keys that turn a long answer over, when it's longer than its box
var _stick_t := 0.0


## The game's face, upright or italic: one of each for the whole run. A face made new for every
## cell has every letter to draw again the first time it's shown, and that was a tenth of a second
## gone the moment you bent over anything. The letters it'll want are drawn here, in the dark.
static func face(italic: bool = false) -> SystemFont:
	var k := 1 if italic else 0
	if _kept[k] == null:
		var f := SystemFont.new()
		f.font_names = PackedStringArray(FACES)
		f.font_italic = italic
		_kept[k] = f
		var ts := TextServerManager.get_primary_interface()
		for rid: RID in f.get_rids():
			for size: int in SIZES:
				ts.font_render_range(rid, Vector2i(size, 0), 32, 126)
	return _kept[k]


func _ready() -> void:
	layer = 10
	_serif = face()
	_italic = face(true)

	# the prompt: on the words' plate like the rest, so it reads on a bright wall, its foot a little
	# clear of the steel's line under it (Steel._place_line) and the street's plate over it
	_prompt = Plate.new()
	_prompt.visible = false
	add_child(_prompt)
	_prompt_line = _prompt.line(28, PAPER, false, true)
	_prompt.pin(0.5, 1.0, Vector2(0, PROMPT_FOOT), Control.GROW_DIRECTION_BOTH, Control.GROW_DIRECTION_BEGIN)

	_root = Control.new()
	_root.set_anchors_preset(Control.PRESET_FULL_RECT)
	_root.mouse_filter = Control.MOUSE_FILTER_IGNORE
	_root.visible = false
	add_child(_root)

	# the dark the words sit on: nothing at the top of it, near black at the foot of the screen
	var shade := TextureRect.new()
	var grad := Gradient.new()
	grad.offsets = PackedFloat32Array([0.0, 0.42, 1.0])
	grad.colors = PackedColorArray([Color(INK, 0.0), Color(INK, 0.80), Color(INK, 0.95)])
	var gt := GradientTexture2D.new()
	gt.gradient = grad
	gt.fill_from = Vector2(0, 0)
	gt.fill_to = Vector2(0, 1)
	shade.texture = gt
	shade.stretch_mode = TextureRect.STRETCH_SCALE
	shade.anchor_left = 0.0
	shade.anchor_right = 1.0
	shade.anchor_top = WORDS_AT - 0.14
	shade.anchor_bottom = 1.0
	shade.mouse_filter = Control.MOUSE_FILTER_IGNORE
	_root.add_child(shade)

	var said := VBoxContainer.new()
	said.anchor_left = 0.10
	said.anchor_right = 0.60
	said.anchor_top = WORDS_AT
	said.anchor_bottom = 1.0
	said.offset_bottom = -FOOT   # the bars go while you're talking, so the words have it down to here
	said.add_theme_constant_override("separation", 6)
	_root.add_child(said)
	_said = said

	_name = Label.new()
	_name.add_theme_font_override("font", _serif)
	_name.add_theme_font_size_override("font_size", 44)
	_name.add_theme_color_override("font_color", AMBER)
	said.add_child(_name)

	_sub = Label.new()
	_sub.add_theme_font_override("font", _italic)
	_sub.add_theme_font_size_override("font_size", 22)
	_sub.add_theme_color_override("font_color", DIM)
	said.add_child(_sub)

	var rule := ColorRect.new()
	rule.color = Color(AMBER, 0.55)
	rule.custom_minimum_size = Vector2(0, 2)
	said.add_child(rule)

	_text = RichTextLabel.new()
	_text.bbcode_enabled = true
	_text.scroll_following = false   # a new answer is read from its first word, not its last
	_text.size_flags_vertical = Control.SIZE_SHRINK_BEGIN   # whole lines of it (_fit_lines); the rest's left under
	_text.add_theme_font_override("normal_font", _serif)
	_text.add_theme_font_override("italics_font", _italic)
	_text.add_theme_font_size_override("normal_font_size", SIZE)
	_text.add_theme_font_size_override("italics_font_size", 24)
	_text.add_theme_color_override("default_color", PAPER)
	_text.add_theme_constant_override("line_separation", LEADING)
	_text.meta_underlined = false
	_text.meta_clicked.connect(func(meta: Variant) -> void: _pick(String(meta)))
	said.add_child(_text)
	_text.get_v_scroll_bar().value_changed.connect(func(_v: float) -> void: _snap.call_deferred())
	var rest := Control.new()
	rest.size_flags_vertical = Control.SIZE_EXPAND_FILL
	rest.mouse_filter = Control.MOUSE_FILTER_IGNORE
	said.add_child(rest)
	_more = Label.new()
	_more.add_theme_font_override("font", _serif)
	_more.add_theme_font_size_override("font_size", 18)
	_more.add_theme_color_override("font_color", DIM)
	_more.horizontal_alignment = HORIZONTAL_ALIGNMENT_RIGHT
	_more.visible = false
	said.add_child(_more)
	said.resized.connect(func() -> void: _fit_lines.call_deferred())

	var asks := VBoxContainer.new()
	asks.anchor_left = 0.66
	asks.anchor_right = 0.90
	asks.anchor_top = WORDS_AT
	asks.anchor_bottom = 0.955
	asks.add_theme_constant_override("separation", 2)
	_root.add_child(asks)

	_asks_head = Label.new()
	_asks_head.text = "ASK ABOUT"
	_asks_head.add_theme_font_override("font", _serif)
	_asks_head.add_theme_font_size_override("font_size", 18)
	_asks_head.add_theme_color_override("font_color", DIM)
	asks.add_child(_asks_head)
	_asks_rule = ColorRect.new()
	_asks_rule.color = Color(DIM, 0.5)
	_asks_rule.custom_minimum_size = Vector2(0, 1)
	asks.add_child(_asks_rule)

	var scroll := ScrollContainer.new()
	scroll.size_flags_vertical = Control.SIZE_EXPAND_FILL
	scroll.horizontal_scroll_mode = ScrollContainer.SCROLL_MODE_DISABLED
	asks.add_child(scroll)
	_list = VBoxContainer.new()
	_list.size_flags_horizontal = Control.SIZE_EXPAND_FILL
	_list.add_theme_constant_override("separation", 0)
	scroll.add_child(_list)


func prompt(text: String) -> void:
	_prompt_line.text = text
	_prompt.visible = not text.is_empty() and not open


func begin(with: Dictionary) -> void:
	tags = with
	Sound.play("UiOpen")
	_reading = false
	open = true
	_prompt.visible = false
	_entries.clear()
	var first := talk.greet(tags)
	_name.text = talk.name_of(tags)
	_sub.text = talk.notables.get(tags.get("who", ""), {}).get("epithet", tags.get("call", ""))
	_sub.visible = _sub.text != _name.text and not _sub.text.is_empty()
	if not String(first["text"]).is_empty():
		_entries.append({"ask": "", "text": first["text"]})
	_refresh()
	_root.modulate.a = 0.0
	_root.visible = true
	create_tween().tween_property(_root, "modulate:a", 1.0, 0.25)
	Input.mouse_mode = Input.MOUSE_MODE_VISIBLE


## A thing looked at, in the box a conversation uses: what it is, where, and what you see.
## `text` is rich text already (Talk.seen), so its keywords are links like anybody's.
func read(title: String, sub: String, text: String) -> void:
	tags = {}
	Sound.play("UiOpen")
	_reading = true
	open = true
	_prompt.visible = false
	_entries.clear()
	_name.text = title
	_sub.text = sub
	_sub.visible = not sub.is_empty()
	_entries.append({"ask": "", "text": text})
	_refresh()
	_root.modulate.a = 0.0
	_root.visible = true
	create_tween().tween_property(_root, "modulate:a", 1.0, 0.25)
	Input.mouse_mode = Input.MOUSE_MODE_VISIBLE


func end() -> void:
	if not open:
		return
	open = false
	if not _reading:
		talk.bye(tags)
	_root.visible = false
	Sound.play("UiClose")
	Input.mouse_mode = Input.MOUSE_MODE_CAPTURED
	closed.emit()


func ask(topic: String) -> void:
	_pick(topic)


func _pick(topic: String) -> void:
	if topic.is_empty() or _reading:
		end()
		return
	if topic == Talk.TRADE:
		if Nemesis.barred():   # the counter's shut to you, and says so in the talk
			Sound.play("UiError")
			_entries.append({"ask": talk.title_of(topic), "text": Talk.report(Nemesis.PUT_OUT)})
			_refresh()
			return
		_to_counter()
		return
	Sound.play("UiConfirm")
	var asked := talk.title_of(topic)
	var got := talk.ask(tags, topic)
	if not got.get("quiet", false) and not String(got["text"]).is_empty():
		_entries.append({"ask": "" if topic == Talk.DRINK or topic == Talk.TONE else asked, "text": got["text"]})
	if not talk.tree.is_empty() or got.get("quiet", false):
		_sel = 0   # a new list: from its top
	_refresh()


## The talk steps aside for the counter, and comes back where it was when you step back.
func _to_counter() -> void:
	if shop == null or talk.trade == null or talk.trade.counter_of(tags).is_empty():
		return
	if not shop.closed.is_connected(_from_counter):
		shop.closed.connect(_from_counter)
	_root.visible = false
	talk.trade.mark(talk.trade.counter_of(tags), tags)
	shop.begin(talk.trade.counter_of(tags), talk.name_of(tags))


func _from_counter() -> void:
	if open:
		_root.visible = true
		_refresh()


func _refresh() -> void:
	var bb := ""
	var newest := 0   # the paragraph the newest entry starts on
	for i in _entries.size():
		var e: Dictionary = _entries[i]
		var last := i == _entries.size() - 1
		if last:
			newest = bb.count("\n")
		var words: String = String(e["text"]).replace("[url=", "[color=#%s][url=" % AMBER.to_html(false)).replace("[/url]", "[/url][/color]")
		if not String(e["ask"]).is_empty():
			bb += "[i][color=#%s]%s[/color][/i]\n" % [DIM.to_html(false), e["ask"]]
		bb += words if last else "[color=#%s]%s[/color]" % [DIM.lerp(PAPER, 0.35).to_html(false), words]
		if not last:
			bb += "\n\n"
	_text.text = bb
	_fit_lines.call_deferred()
	_scroll_to.call_deferred(newest)

	for c in _list.get_children():
		_list.remove_child(c)
		c.queue_free()
	_choices = [] if _reading else talk.topics_for(tags)
	_choices.append("")
	_asks_head.text = "TELL ME ABOUT" if not talk.tree.is_empty() else "ASK ABOUT"
	_asks_head.visible = not _reading
	_asks_rule.visible = not _reading
	_sel = clampi(_sel, 0, _choices.size() - 1)
	for i in _choices.size():
		var id: String = _choices[i]
		var b := Button.new()
		b.flat = true
		b.alignment = HORIZONTAL_ALIGNMENT_LEFT
		b.focus_mode = Control.FOCUS_NONE
		b.add_theme_font_override("font", _serif)
		b.add_theme_font_size_override("font_size", 27)
		b.autowrap_mode = TextServer.AUTOWRAP_WORD_SMART   # a long one goes onto a second line, not off the edge
		var fresh := not id.is_empty() and talk.is_new(tags, id)
		b.text = _bye() if id.is_empty() else talk.title_of(id)
		b.add_theme_color_override("font_color", DIM if id.is_empty() else (PAPER if fresh else DIM.lerp(PAPER, 0.4)))
		b.add_theme_color_override("font_hover_color", AMBER)
		b.add_theme_color_override("font_pressed_color", AMBER)
		b.pressed.connect(_pick.bind(id))
		b.mouse_entered.connect(func() -> void:
			_sel = i
			_mark())
		_list.add_child(b)
	_mark()


func _scroll_to(paragraph: int) -> void:
	await get_tree().process_frame
	_text.scroll_to_paragraph(paragraph)
	_snap()


## One of the answer's lines, top to the next one's top: every line's the same, an asked line in
## the smaller italic too (the line's as tall as the face it's set in).
func pitch() -> float:
	return _serif.get_height(SIZE) + LEADING


## The box as many whole lines tall as there's room for under the name, and the keys that turn it
## over named under it when there's more than fits.
func _fit_lines() -> void:
	if _said == null or not _root.visible:
		return
	var p := pitch()
	var sep := float(_said.get_theme_constant("separation"))
	var hint := _more.get_combined_minimum_size().y + sep
	var room := _said.size.y - _text.position.y - hint
	var lines := maxi(1, int(floor((room + 0.5) / p)))
	if not is_equal_approx(_text.custom_minimum_size.y, lines * p):
		_text.custom_minimum_size.y = lines * p
	var long := _text.get_content_height() > lines * p + 1.0
	_more.text = ("RIGHT STICK  read on" if Pad.plugged() else "PG UP  PG DN  read on") if long else ""
	_more.visible = long
	_snap()


## Whole lines only: wherever the wheel or a key left it, the box stops on the top of a line.
func _snap() -> void:
	var bar := _text.get_v_scroll_bar()
	var p := pitch()
	var at := minf(roundf(bar.value / p), floorf(maxf(0.0, bar.max_value - bar.page) / p + 0.001)) * p
	if not is_equal_approx(at, bar.value):
		bar.value = at


## A line or a box's worth on, down (+) or up (-).
func _turn(lines: int) -> void:
	var bar := _text.get_v_scroll_bar()
	bar.value = clampf(bar.value + lines * pitch(), 0.0, maxf(0.0, bar.max_value - bar.page))
	_snap()


## How many whole lines the box shows.
func lines_shown() -> int:
	return int(roundf(_text.size.y / pitch()))


func _process(delta: float) -> void:
	if not open or not _root.visible or (shop != null and shop.open):
		return
	var y := Pad._stick(JOY_AXIS_RIGHT_X, JOY_AXIS_RIGHT_Y).y if Pad.plugged() else 0.0
	if absf(y) < 0.5:
		_stick_t = 0.0
		return
	_stick_t -= delta
	if _stick_t <= 0.0:
		_stick_t = STEP
		_turn(1 if y > 0.0 else -1)


func _mark() -> void:
	var kids := _list.get_children()
	for i in mini(kids.size(), _choices.size()):
		var id: String = _choices[i]
		(kids[i] as Button).text = ("\u203a  " if i == _sel else "    ") + (_bye() if id.is_empty() else talk.title_of(id))


## Back a level in the tree: its own Back, so the director knows where you are.
func _up() -> void:
	for id: String in _choices:
		if id.begins_with(Talk.TREE) and talk.title_of(id) == "Back":
			_pick(id)
			return
	talk.tree = []
	_refresh()


func _bye() -> String:
	return "Step back" if _reading else "Farewell"


func _unhandled_input(event: InputEvent) -> void:
	if not open or not (event is InputEventKey and event.pressed) or (shop != null and shop.open):
		return
	if Actions.pressed(event, &"page_back", true) and not talk.tree.is_empty():
		_up()
	elif Actions.pressed(event, &"page_back", true) or Actions.pressed(event, &"page_tab", true):
		end()
	elif Actions.pressed(event, &"page_down", true):
		_sel = (_sel + 1) % _choices.size()
		Sound.play("UiTick")
		_mark()
	elif Actions.pressed(event, &"page_up", true):
		_sel = (_sel - 1 + _choices.size()) % _choices.size()
		Sound.play("UiTick")
		_mark()
	elif Actions.pressed(event, &"page_take"):
		_pick(_choices[_sel])
	elif Actions.pressed(event, &"page_read_down", true):
		_turn(maxi(1, lines_shown() - 1))
	elif Actions.pressed(event, &"page_read_up", true):
		_turn(-maxi(1, lines_shown() - 1))
	else:
		return
	get_viewport().set_input_as_handled()
