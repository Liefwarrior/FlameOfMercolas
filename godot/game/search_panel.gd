class_name SearchPanel
extends CanvasLayer
## A body or a stash, split down the middle against your own pack: what's on him or in it on the
## left, what you carry on the right. The old build's container page, near enough.
##
##     W / S       pick a row
##     A / D, Tab  the other side
##     E           take one, or put one in
##     R           take all of it
##     Esc         done
##
## The holds and the lines are game/search.gd's. The world's stopped while it's up.

signal closed

const INK := TalkPanel.INK
const PAPER := TalkPanel.PAPER
const DIM := TalkPanel.DIM
const AMBER := TalkPanel.AMBER

var search: Search
var trade: Trade
var open := false
var key := ""
var side := 0                # 0 theirs, 1 your pack

var _serif: SystemFont
var _italic: SystemFont
var _root: Control
var _title: Label
var _heads: Array[Label] = []
var _lists: Array[VBoxContainer] = []
var _said: Label
var _load: Label
var _rows: Array = [[], []]  # per side: {coin} | {id, count, theirs}
var _sel := [0, 0]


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
	var top := VBoxContainer.new()
	top.anchor_left = 0.10
	top.anchor_right = 0.90
	top.anchor_top = 0.08
	top.anchor_bottom = 0.20
	_root.add_child(top)
	_title = _label(44, AMBER, _serif)
	top.add_child(_title)
	var rule := ColorRect.new()
	rule.color = Color(AMBER, 0.55)
	rule.custom_minimum_size = Vector2(0, 2)
	top.add_child(rule)
	var body := VBoxContainer.new()   # the two sides, then what's said and the keys under them
	body.anchor_left = 0.10
	body.anchor_right = 0.90
	body.anchor_top = 0.21
	body.anchor_bottom = 1.0
	body.offset_bottom = -Steel.CORNER.y   # clear of the bars
	body.add_theme_constant_override("separation", 12)
	_root.add_child(body)
	var sides := HBoxContainer.new()
	sides.size_flags_vertical = Control.SIZE_EXPAND_FILL
	sides.add_theme_constant_override("separation", 110)
	body.add_child(sides)
	for s in 2:
		var col := VBoxContainer.new()
		col.size_flags_horizontal = Control.SIZE_EXPAND_FILL
		col.add_theme_constant_override("separation", 6)
		sides.add_child(col)
		var head := _label(24, DIM, _serif)
		col.add_child(head)
		_heads.append(head)
		var scroll := ScrollContainer.new()
		scroll.size_flags_vertical = Control.SIZE_EXPAND_FILL
		scroll.horizontal_scroll_mode = ScrollContainer.SCROLL_MODE_DISABLED
		col.add_child(scroll)
		var list := VBoxContainer.new()
		list.size_flags_horizontal = Control.SIZE_EXPAND_FILL
		scroll.add_child(list)
		_lists.append(list)
	var foot := VBoxContainer.new()
	body.add_child(foot)
	_said = _label(24, DIM, _italic)
	_said.autowrap_mode = TextServer.AUTOWRAP_WORD_SMART
	foot.add_child(_said)
	_load = _label(20, DIM, _serif)
	foot.add_child(_load)
	var keys := _label(18, DIM, _serif)
	keys.text = "W S  pick     A D  other side     E  take, put in     R  take all     ESC  done"
	foot.add_child(keys)


func _label(size: int, color: Color, font: SystemFont) -> Label:
	var l := Label.new()
	l.add_theme_font_override("font", font)
	l.add_theme_font_size_override("font_size", size)
	l.add_theme_color_override("font_color", color)
	return l


## `what` is the title: the body's call, or the stash's label. `body` says which heading it gets.
## `said` is a line to open on: how the lid came up, if it had to.
func begin(k: String, what: String, body: bool, said: String = "") -> void:
	key = k
	open = true
	side = 0
	_sel = [0, 0]
	_title.text = what
	_heads[0].text = "ON THE BODY" if body else "IN IT"
	_heads[1].text = "YOUR PACK"
	_said.text = said
	_refresh()
	Sound.play("UiOpen")
	_root.visible = true


func end() -> void:
	if not open:
		return
	open = false
	_root.visible = false
	Sound.play("UiClose")
	closed.emit()


func _refresh() -> void:
	var theirs: Array = []
	if search.coin(key) > 0:
		theirs.append({"coin": search.coin(key)})
	theirs.append_array(search.rows(key))
	var mine: Array = []
	for c: Dictionary in trade.carried():
		var n := int(c["count"]) - (1 if c["worn"] else 0)
		if n > 0:
			mine.append({"id": c["id"], "count": n, "theirs": int(c["stolen"]) > 0})
	_rows = [theirs, mine]
	for s in 2:
		_sel[s] = clampi(_sel[s], 0, maxi(0, (_rows[s] as Array).size() - 1))
		var list := _lists[s]
		for c in list.get_children():
			list.remove_child(c)
			c.queue_free()
		if (_rows[s] as Array).is_empty():
			var l := _label(25, DIM, _italic)
			l.text = "   nothing left." if s == 0 else "   nothing on you."
			list.add_child(l)
			continue
		for i in (_rows[s] as Array).size():
			var r: Dictionary = _rows[s][i]
			var on: bool = s == side and i == _sel[s]
			var l := _label(25, AMBER if on else PAPER, _serif)
			l.text = ("›  " if on else "   ") + _line(r)
			list.add_child(l)
	var w := trade.weight()
	_load.text = "LOAD %d/%d     PURSE %dC" % [w.x, w.y, trade.coin]
	if search.thief != null and is_instance_valid(search.thief):
		var bag := String(search.thief.call("sack_said"))
		if not bag.is_empty():
			_load.text += "     " + bag


func _line(r: Dictionary) -> String:
	if r.has("coin"):
		return "Loose coin, %d" % r["coin"]
	var i := trade.info(r["id"])
	return "%s%s%s" % [i.get("name", r["id"]), " x%d" % r["count"] if int(r["count"]) > 1 else "",
			"  (theirs)" if r["theirs"] else ""]


func _act() -> void:
	var rows: Array = _rows[side]
	if rows.is_empty():
		Sound.play("UiTick")
		return
	var r: Dictionary = rows[_sel[side]]
	var got: Dictionary
	if side == 0:
		got = search.take_coin(key, trade) if r.has("coin") else search.take(key, String(r["id"]), trade)
	else:
		got = search.put(key, String(r["id"]), trade)
	_said.text = got["line"]
	Sound.play("ItemTake" if got["done"] and side == 0 else ("UiConfirm" if got["done"] else "UiTick"))
	_refresh()


func _all() -> void:
	var got := search.take_all(key, trade)
	_said.text = got["line"]
	Sound.play("ItemTake" if got["done"] else "UiTick")
	_refresh()


func _unhandled_input(event: InputEvent) -> void:
	if not open or not (event is InputEventKey and event.pressed):
		return
	if Actions.pressed(event, &"page_back"):
		end()
	elif Actions.pressed(event, &"page_down", true):
		_sel[side] = mini(_sel[side] + 1, maxi(0, (_rows[side] as Array).size() - 1))
		Sound.play("UiTick")
		_refresh()
	elif Actions.pressed(event, &"page_up", true):
		_sel[side] = maxi(_sel[side] - 1, 0)
		Sound.play("UiTick")
		_refresh()
	elif Actions.pressed(event, &"page_left") or Actions.pressed(event, &"page_right") or Actions.pressed(event, &"page_tab"):
		side = 1 - side
		Sound.play("UiTick")
		_refresh()
	elif Actions.pressed(event, &"page_take"):
		_act()
	elif Actions.pressed(event, &"page_all"):
		_all()
	get_viewport().set_input_as_handled()
