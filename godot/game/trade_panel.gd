class_name TradePanel
extends CanvasLayer
## A counter on screen: what's on the shelf and what they'd take off you, with the haggle under it.
##
## Opened out of a conversation (TalkPanel's Trade) and shut back into it. W and S pick a row, Tab
## goes between the shelf and your pack, A and D slide the haggle, E strikes it, Esc steps back to
## the talk. The slider at nought is the keeper's own price; push it and the price moves your way
## until it's past how far they'll go, and then there's no deal. Every price and every refusal is
## the sim's (game/trade.gd).

signal closed

const INK := TalkPanel.INK
const PAPER := TalkPanel.PAPER
const DIM := TalkPanel.DIM
const AMBER := TalkPanel.AMBER
const STEP := 10   # one press of A or D on the slider

var trade: Trade
var counter := ""
var open := false
var selling := false
var slider := 0

var _serif: SystemFont
var _italic: SystemFont
var _root: Control
var _name: Label
var _sub: Label
var _tabs: Label
var _list: VBoxContainer
var _deal: Label
var _bar: ProgressBar
var _said: Label
var _rows: Array = []
var _sel := 0


func _ready() -> void:
	layer = 11
	_serif = TalkPanel.face()
	_italic = TalkPanel.face(true)
	_root = Control.new()
	_root.set_anchors_preset(Control.PRESET_FULL_RECT)
	_root.mouse_filter = Control.MOUSE_FILTER_IGNORE
	_root.visible = false
	add_child(_root)

	var shade := ColorRect.new()
	shade.color = Color(INK, 0.88)
	shade.set_anchors_preset(Control.PRESET_FULL_RECT)
	shade.mouse_filter = Control.MOUSE_FILTER_IGNORE
	_root.add_child(shade)

	var col := VBoxContainer.new()
	col.anchor_left = 0.18
	col.anchor_right = 0.82
	col.anchor_top = 0.10
	col.anchor_bottom = 1.0
	col.offset_bottom = -Steel.CORNER.y   # clear of the bars
	col.add_theme_constant_override("separation", 8)
	_root.add_child(col)

	_name = _label(44, AMBER, _serif)
	col.add_child(_name)
	_sub = _label(22, DIM, _italic)
	col.add_child(_sub)
	var rule := ColorRect.new()
	rule.color = Color(AMBER, 0.55)
	rule.custom_minimum_size = Vector2(0, 2)
	col.add_child(rule)
	_tabs = _label(20, DIM, _serif)
	col.add_child(_tabs)

	var scroll := ScrollContainer.new()
	scroll.size_flags_vertical = Control.SIZE_EXPAND_FILL
	scroll.horizontal_scroll_mode = ScrollContainer.SCROLL_MODE_DISABLED
	col.add_child(scroll)
	_list = VBoxContainer.new()
	_list.size_flags_horizontal = Control.SIZE_EXPAND_FILL
	_list.add_theme_constant_override("separation", 0)
	scroll.add_child(_list)

	var rule2 := ColorRect.new()
	rule2.color = Color(DIM, 0.5)
	rule2.custom_minimum_size = Vector2(0, 1)
	col.add_child(rule2)
	_deal = _label(27, PAPER, _serif)
	col.add_child(_deal)
	_bar = ProgressBar.new()
	_bar.min_value = 0
	_bar.max_value = Trade.SLIDE_MAX
	_bar.show_percentage = false
	_bar.custom_minimum_size = Vector2(0, 6)
	var fill := StyleBoxFlat.new()
	fill.bg_color = AMBER
	var back := StyleBoxFlat.new()
	back.bg_color = Color(DIM, 0.35)
	_bar.add_theme_stylebox_override("fill", fill)
	_bar.add_theme_stylebox_override("background", back)
	col.add_child(_bar)
	_said = _label(24, DIM, _italic)
	_said.autowrap_mode = TextServer.AUTOWRAP_WORD_SMART
	col.add_child(_said)
	var keys := _label(18, DIM, _serif)
	keys.text = "W S  pick     A D  haggle     E  deal     TAB  shelf or pack     ESC  back"
	col.add_child(keys)


func _label(size: int, color: Color, font: SystemFont) -> Label:
	var l := Label.new()
	l.add_theme_font_override("font", font)
	l.add_theme_font_size_override("font_size", size)
	l.add_theme_color_override("font_color", color)
	return l


## Open this counter. `who` is what the conversation calls the keeper.
func begin(at: String, who: String) -> void:
	counter = at
	open = true
	selling = false
	slider = 0
	_sel = 0
	_name.text = trade.counter_name(counter)
	_name.text = _name.text.substr(0, 1).to_upper() + _name.text.substr(1)
	_said.text = ""
	_sub_line(who)
	_refresh()
	Sound.play("UiOpen")
	_root.modulate.a = 0.0
	_root.visible = true
	create_tween().tween_property(_root, "modulate:a", 1.0, 0.2)


func _sub_line(who: String = "") -> void:
	var l := trade.weight()
	var keeper: String = who if not who.is_empty() else String(_sub.get_meta("who", ""))
	_sub.set_meta("who", keeper)
	_sub.text = "%s     your purse %dc     %d of %d drams on you" % [keeper, trade.coin, l.x, l.y]


func end() -> void:
	if not open:
		return
	open = false
	_root.visible = false
	Sound.play("UiClose")
	closed.emit()


func _refresh() -> void:
	_rows = trade.wanted(counter) if selling else trade.wares(counter)
	var can_sell := trade.buys(counter)
	_tabs.text = ("BUY     [ SELL ]" if selling else "[ BUY ]     SELL") if can_sell else "[ BUY ]"
	for c in _list.get_children():
		_list.remove_child(c)
		c.queue_free()
	_sel = clampi(_sel, 0, maxi(0, _rows.size() - 1))
	for i in _rows.size():
		var b := Button.new()
		b.flat = true
		b.alignment = HORIZONTAL_ALIGNMENT_LEFT
		b.focus_mode = Control.FOCUS_NONE
		b.add_theme_font_override("font", _serif)
		b.add_theme_font_size_override("font_size", 27)
		b.add_theme_color_override("font_hover_color", AMBER)
		b.pressed.connect(func() -> void:
			_sel = i
			_strike())
		b.mouse_entered.connect(func() -> void:
			if _sel != i:
				_sel = i
				slider = 0
				_mark())
		_list.add_child(b)
	_mark()


func _line(r: Dictionary) -> String:
	if selling:
		var what := "%s%s" % [r["name"], " x%d" % r["count"] if int(r["count"]) > 1 else ""]
		if int(r["offer"]) <= 0:
			return "%s     won't take it" % what
		return "%s%s     %dc" % [what, "  (theirs)" if r["stolen"] else "", r["offer"]]
	if int(r["stock"]) <= 0:
		return "%s     out" % r["name"]
	return "%s     %dc     %d on the shelf" % [r["name"], r["price"], r["stock"]]


func _mark() -> void:
	var kids := _list.get_children()
	for i in mini(kids.size(), _rows.size()):
		var b := kids[i] as Button
		var r: Dictionary = _rows[i]
		var dead := (int(r["offer"]) <= 0) if selling else (int(r["stock"]) <= 0)
		b.text = ("›  " if i == _sel else "    ") + _line(r)
		b.add_theme_color_override("font_color", AMBER if i == _sel else (DIM if dead else PAPER))
	_show_deal()


func _show_deal() -> void:
	_bar.value = slider
	if _rows.is_empty():
		_deal.text = "Nothing you've got that they'd take." if selling else "The shelf's bare."
		return
	var r: Dictionary = _rows[_sel]
	if selling and int(r["offer"]) <= 0:
		_deal.text = String(r["why"]).capitalize() if not String(r["why"]).is_empty() else "They won't take it."
		return
	var d := trade.deal(counter, r, not selling, slider)
	if slider == 0:
		_deal.text = "%s at their price, %dc" % [r["name"], d["price"]]
	elif d["struck"]:
		_deal.text = "%s at %dc%s" % [r["name"], d["price"], ", hard won" if int(d["effort"]) >= 2 else ""]
	else:
		_deal.text = "%s at %dc?  Not that far." % [r["name"], d["low"] + (d["high"] - d["low"]) * slider / Trade.SLIDE_MAX]


func _strike() -> void:
	if _rows.is_empty():
		return
	var r: Dictionary = _rows[_sel]
	if selling and int(r["offer"]) <= 0:
		_said.text = String(r["why"])
		Sound.play("UiTick")
		return
	var d := trade.deal(counter, r, not selling, slider)
	if not d["struck"]:
		_said.text = "NOT THAT FAR."
		Sound.play("UiTick")
		return
	var got := trade.sell(counter, r["id"], d["price"]) if selling else trade.buy(counter, r["id"], d["price"])
	_said.text = got["line"]
	if got["done"]:
		var rose := trade.settled(counter, int(d["effort"]))
		if not rose.is_empty():
			_said.text += "  " + rose
	Sound.play("UiConfirm" if got["done"] else "UiTick")
	slider = 0
	_sub_line()
	_refresh()


func _unhandled_input(event: InputEvent) -> void:
	if not open or not (event is InputEventKey and event.pressed):
		return
	var key: int = event.physical_keycode
	if key == KEY_ESCAPE:
		end()
	elif key == KEY_TAB and not event.echo:
		if trade.buys(counter):
			selling = not selling
			slider = 0
			_sel = 0
			_said.text = ""
			Sound.play("UiTick")
			_refresh()
	elif (key == KEY_DOWN or key == KEY_S) and not _rows.is_empty():
		_sel = (_sel + 1) % _rows.size()
		slider = 0
		Sound.play("UiTick")
		_mark()
	elif (key == KEY_UP or key == KEY_W) and not _rows.is_empty():
		_sel = (_sel - 1 + _rows.size()) % _rows.size()
		slider = 0
		Sound.play("UiTick")
		_mark()
	elif key == KEY_D or key == KEY_RIGHT:
		slider = mini(Trade.SLIDE_MAX, slider + STEP)
		_show_deal()
	elif key == KEY_A or key == KEY_LEFT:
		slider = maxi(0, slider - STEP)
		_show_deal()
	elif (key == KEY_E or key == KEY_ENTER or key == KEY_KP_ENTER or key == KEY_SPACE) and not event.echo:
		_strike()
	else:
		return
	get_viewport().set_input_as_handled()
