class_name PackPanel
extends CanvasLayer
## What's on you: the seven worn rows, then everything you're carrying grouped the tavern's way
## (weapons, armour, things you eat or drink, gear, goods), the purse and the load under it.
##
## I opens it and the world stops while it's up. W and S pick a row, E does the row's own thing
## (eat it, drink it, put it on, take it off), X puts one down at your feet, I or Esc shuts it.
## Every line and every refusal is the tavern's (game/trade.gd over the sim's Kit). What goes in or
## out of your hand goes in or out of the fight's hand too (game/steel.gd).
##
## 1 through 0 put the row's thing on that number of the quick bar (game/quick.gd), if it's a thing
## for the hand or a thing you use; the same number again takes it off.

signal closed

const INK := TalkPanel.INK
const PAPER := TalkPanel.PAPER
const DIM := TalkPanel.DIM
const AMBER := TalkPanel.AMBER

var trade: Trade
var steel: Steel
var make_arm: Callable       # the cell's way of making a thing to hold, by its id
var open := false

var _serif: SystemFont
var _italic: SystemFont
var _root: Control
var _sub: Label
var _list: VBoxContainer
var _what: Label
var _desc: Label
var _facts: Label
var _said: Label
var _rows: Array = []        # {head} | {slot, id} | {id, count, stolen}
var _sel := 0


func _ready() -> void:
	layer = 11
	process_mode = Node.PROCESS_MODE_ALWAYS   # the world's stopped under it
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

	var left := VBoxContainer.new()
	left.anchor_left = 0.10
	left.anchor_right = 0.52
	left.anchor_top = 0.08
	left.anchor_bottom = 1.0
	left.offset_bottom = -Steel.CORNER.y   # clear of the bars, which are still up under it
	left.add_theme_constant_override("separation", 8)
	_root.add_child(left)
	var title := _label(44, AMBER, _serif)
	title.text = "What's on you"
	left.add_child(title)
	_sub = _label(22, DIM, _italic)
	left.add_child(_sub)
	var rule := ColorRect.new()
	rule.color = Color(AMBER, 0.55)
	rule.custom_minimum_size = Vector2(0, 2)
	left.add_child(rule)
	var scroll := ScrollContainer.new()
	scroll.size_flags_vertical = Control.SIZE_EXPAND_FILL
	scroll.horizontal_scroll_mode = ScrollContainer.SCROLL_MODE_DISABLED
	left.add_child(scroll)
	_list = VBoxContainer.new()
	_list.size_flags_horizontal = Control.SIZE_EXPAND_FILL
	_list.add_theme_constant_override("separation", 0)
	scroll.add_child(_list)
	_said = _label(24, DIM, _italic)
	_said.autowrap_mode = TextServer.AUTOWRAP_WORD_SMART
	left.add_child(_said)
	var keys := _label(18, DIM, _serif)
	keys.text = "W S  pick     E  use, wear or take off     1-0  on the bar     X  put down     I  ESC  shut"
	left.add_child(keys)

	var right := VBoxContainer.new()
	right.anchor_left = 0.56
	right.anchor_right = 0.90
	right.anchor_top = 0.20
	right.anchor_bottom = 0.86
	right.add_theme_constant_override("separation", 12)
	_root.add_child(right)
	_what = _label(30, PAPER, _serif)
	_what.autowrap_mode = TextServer.AUTOWRAP_WORD_SMART
	right.add_child(_what)
	_desc = _label(23, DIM, _italic)
	_desc.autowrap_mode = TextServer.AUTOWRAP_WORD_SMART
	right.add_child(_desc)
	_facts = _label(22, PAPER, _serif)
	_facts.autowrap_mode = TextServer.AUTOWRAP_WORD_SMART
	right.add_child(_facts)


func _label(size: int, color: Color, font: SystemFont) -> Label:
	var l := Label.new()
	l.add_theme_font_override("font", font)
	l.add_theme_font_size_override("font_size", size)
	l.add_theme_color_override("font_color", color)
	return l


func begin() -> void:
	open = true
	_said.text = ""
	_sel = -1
	_refresh()
	Sound.play("UiOpen")
	_root.modulate.a = 0.0
	_root.visible = true
	create_tween().tween_property(_root, "modulate:a", 1.0, 0.2)


func end() -> void:
	if not open:
		return
	open = false
	_root.visible = false
	Sound.play("UiClose")
	closed.emit()


# ---------------------------------------------------------------- the rows
func _build() -> Array:
	var out: Array = [{"head": "WORN"}]
	var on := trade.worn()
	for slot: int in Trade.SLOTS:
		out.append({"slot": slot, "id": String(on[slot])})
	var carried: Array = []
	for r: Dictionary in trade.carried():
		var count: int = int(r["count"]) - (1 if r["worn"] else 0)
		if count > 0:
			var i := trade.info(r["id"])
			carried.append({"id": r["id"], "count": count, "stolen": int(r["stolen"]) > 0, "group": int(i.get("group", 3))})
	# grouped the tavern's way, the raws' order inside a group
	var sorted: Array = []
	for g in Trade.GROUPS.size():
		sorted.append_array(carried.filter(func(r: Dictionary) -> bool: return r["group"] == g))
	out.append({"head": ""})
	out.append({"head": "CARRIED"})
	if sorted.is_empty():
		out.append({"head": "    nothing but the clothes you stand in"})
	var group := -1
	for r: Dictionary in sorted:
		if int(r["group"]) != group:
			group = int(r["group"])
			out.append({"head": "  " + String(Trade.GROUPS[group])})
		out.append(r)
	return out


func _pickable(r: Dictionary) -> bool:
	return not r.has("head")


func _refresh() -> void:
	# the row you were on follows the thing: put the coat on and you're on the body row after
	var was := String(_rows[_sel].get("id", "")) if _sel >= 0 and _sel < _rows.size() else ""
	var was_slot := int(_rows[_sel].get("slot", -1)) if _sel >= 0 and _sel < _rows.size() else -1
	_rows = _build()
	for c in _list.get_children():
		_list.remove_child(c)
		c.queue_free()
	if not was.is_empty():
		var to := -1
		for i in _rows.size():
			if String(_rows[i].get("id", "")) == was:
				to = i
				break
		if to < 0 and was_slot >= 0:
			to = _sel   # it's gone off the slot (took it off, ate the last): stay on the slot
		_sel = to if to >= 0 else _sel
	if _sel < 0 or _sel >= _rows.size() or not _pickable(_rows[_sel]):
		_sel = _next(-1, 1)
	for i in _rows.size():
		var l := _label(25, PAPER, _serif)
		_list.add_child(l)
	_mark()
	var load := trade.weight()
	var legs: PackedInt32Array = trade.sim.call("pack_load") if trade.sim != null else PackedInt32Array([0, 0, 256, 0])
	_sub.text = "purse %dc     %d of %d drams%s     DR %d     %d of %d blood" % [trade.coin, load.x, load.y,
			"  (it slows you)" if legs[2] < 256 else "", legs[3], steel.hp if steel != null else 0,
			steel.hp_max if steel != null else 0]


func _next(from: int, way: int) -> int:
	var i := from
	for n in _rows.size():
		i = (i + way + _rows.size()) % _rows.size()
		if _pickable(_rows[i]):
			return i
	return -1


## A thing in the hand on its row, the way the side writes it: "Cudgel 7-9 impact".
func _hand_line(i: Dictionary) -> String:
	if not i.has("lo"):
		return String(i["name"])
	return "%s %d-%d %s" % [String(i["name"]), i["lo"], i["hi"], "edge" if i["edge"] else "impact"]


func _line(r: Dictionary) -> String:
	if r.has("head"):
		return r["head"]
	if r.has("slot"):
		var word: String = Trade.SLOT_WORD[int(r["slot"])]
		var it: String = String(r["id"])
		if it.is_empty() and int(r["slot"]) == Trade.Slot.TRINKET and steel != null and not steel.trinkets.is_empty():
			return "%-9s %s" % [word, ", ".join(steel.trinkets.map(func(t: String) -> String: return trade.name_of(t)))]
		if it.is_empty():
			return "%-9s %s" % [word, "fists" if int(r["slot"]) == Trade.Slot.HAND else "-"]
		var i := trade.info(it)
		var dr: String = "  DR %d" % i["dr"] if int(i["dr"]) > 0 else ""
		var on := _bar_slot(it)
		return "%-9s %s%s%s" % [word, _hand_line(i) if int(r["slot"]) == Trade.Slot.HAND else String(i["name"]), dr,
				"     [%s]" % Quick.digit(on) if on >= 0 else ""]
	var info := trade.info(r["id"])
	var on := _bar_slot(String(r["id"]))
	return "    %s%s%s     %d dr%s" % [info["name"], " x%d" % r["count"] if int(r["count"]) > 1 else "",
			"  (not yours)" if r["stolen"] else "", int(info["drams"]) * int(r["count"]),
			"     [%s]" % Quick.digit(on) if on >= 0 else ""]


func _mark() -> void:
	var kids := _list.get_children()
	for i in mini(kids.size(), _rows.size()):
		var l := kids[i] as Label
		var r: Dictionary = _rows[i]
		l.text = ("›  " if i == _sel else "   ") + _line(r)
		var colour := PAPER
		if r.has("head"):
			colour = AMBER if r["head"] in ["WORN", "CARRIED"] else DIM
		elif i == _sel:
			colour = AMBER
		elif r.has("slot") and String(r["id"]).is_empty():
			colour = DIM
		l.add_theme_color_override("font_color", colour)
	_show()


func _show() -> void:
	_what.text = ""
	_desc.text = ""
	_facts.text = ""
	if _sel < 0:
		return
	var r: Dictionary = _rows[_sel]
	var id := String(r.get("id", ""))
	if id.is_empty():
		_what.text = String(Trade.SLOT_WORD[int(r["slot"])]).capitalize()
		_desc.text = "Nothing on it."
		return
	var i := trade.info(id)
	_what.text = String(i["name"])
	var desc := String(i["desc"])
	_desc.text = desc.substr(0, 1) + desc.substr(1).to_lower()   # the raws shout it
	var facts: PackedStringArray = []
	if int(i["slot"]) == Trade.Slot.HAND:
		facts.append("%d-%d %s" % [i["lo"], i["hi"], "edge" if i["edge"] else "impact"])
	if int(i["dr"]) > 0:
		facts.append("turns %d" % i["dr"])
	if not String(i["says"]).is_empty():
		facts.append("%s: %s" % [String(i["verb"]).to_lower(), String(i["says"]).to_lower()])
	var on := _bar_slot(id)
	if on >= 0:
		facts.append("on the bar: %s" % Quick.digit(on))
	facts.append("%d drams" % i["drams"])
	if int(i["royals"]) > 0:
		facts.append("worth %dc" % i["royals"])   # the counters price in c, and so does this
	_facts.text = "\n".join(facts)


# ---------------------------------------------------------------- doing things
func _act() -> void:
	if _sel < 0:
		return
	var r: Dictionary = _rows[_sel]
	var id := String(r.get("id", ""))
	if id.is_empty():
		Sound.play("UiTick")
		return
	var got := apply(id)
	_said.text = got["line"]
	Sound.play("UiConfirm" if got["done"] else "UiTick")
	_refresh()


## Do the thing's own thing: eat it, drink it, put it on or take it off. {done, line}. The quick bar
## comes through here too, so a number key and E on the row are the same act.
func apply(id: String) -> Dictionary:
	var i := trade.info(id)
	var got: Dictionary
	if usable(i):
		got = trade.use(id, steel.hp, steel.hp_max)
		if got["done"]:
			steel.hp = got["hp"]
			for h: Array in got["holds"]:
				steel.wind = steel.craft.lay("%s:%d" % [id, h[0]],
						PackedInt32Array([Craft.Kind.ATTRIBUTE, Craft.Mode.HELD, h[1], h[2], h[0]]))
	else:
		got = trade.wear(id)
		if got["done"]:
			sync_hand()
	return got


## Something you eat, drink or bind, rather than wear.
static func usable(i: Dictionary) -> bool:
	return not i.is_empty() and not String(i["says"]).is_empty() and int(i["slot"]) == Trade.Slot.NONE


## What can go on the bar: a thing for the hand, or a thing you use.
static func barred(i: Dictionary) -> bool:
	return usable(i) or (not i.is_empty() and int(i["slot"]) == Trade.Slot.HAND)


func _bar_slot(id: String) -> int:
	if steel == null or steel.craft == null or id.is_empty():
		return -1
	return steel.craft.quick.find(Quick.ITEM + id)


## The row's thing onto number n of the bar, or off it.
func _bind(n: int) -> void:
	if _sel < 0 or steel == null or steel.craft == null:
		return
	var id := String(_rows[_sel].get("id", ""))
	if id.is_empty():
		Sound.play("UiTick")
		return
	var i := trade.info(id)
	if not barred(i):
		_said.text = "THE %s DOESN'T GO ON THE BAR." % String(i["name"]).to_upper()
		Sound.play("UiTick")
		return
	var on := steel.craft.quick.bind(n, Quick.ITEM + id)
	_said.text = "SLOT %s - %s." % [Quick.digit(n), String(i["name"]).to_upper() if on else "EMPTY"]
	Sound.play("UiConfirm")
	_refresh()


func _drop() -> void:
	if _sel < 0:
		return
	var id := String(_rows[_sel].get("id", ""))
	if id.is_empty() or trade.info(id)["sack"] or id == "picks" or id == "bale":
		_said.text = "THAT STAYS ON YOU." if not id.is_empty() else ""
		Sound.play("UiTick")
		return
	var in_hand: bool = steel != null and steel.item == id and trade.worn()[Trade.Slot.HAND] == id \
			and trade.carried().filter(func(c: Dictionary) -> bool: return c["id"] == id)[0]["count"] == 1
	if trade.drop(id) <= 0:
		_said.text = "NOTHING TO DROP."
		return
	if steel != null:
		steel.put_down(id, steel.held() if in_hand else null)
	sync_hand()
	_said.text = "DROPPED - %s." % trade.name_of(id).to_upper()
	_refresh()


## The fight's hand made to match the pack's: what's worn in HAND is what's held, nothing is fists.
func sync_hand() -> void:
	if steel == null or trade == null:
		return
	var want := String(trade.worn()[Trade.Slot.HAND])
	if steel.item == want:
		return
	steel.put_away()
	if not want.is_empty():
		steel.hold(want, make_arm.call(want) if make_arm.is_valid() else null)


func _unhandled_input(event: InputEvent) -> void:
	if not open or not (event is InputEventKey and event.pressed):
		return
	var key: int = event.physical_keycode
	if (key == KEY_ESCAPE or key == KEY_I) and not event.echo:
		end()
	elif key == KEY_DOWN or key == KEY_S:
		_sel = _next(_sel, 1)
		Sound.play("UiTick")
		_said.text = ""
		_mark()
	elif key == KEY_UP or key == KEY_W:
		_sel = _next(_sel, -1)
		Sound.play("UiTick")
		_said.text = ""
		_mark()
	elif (key == KEY_E or key == KEY_ENTER or key == KEY_KP_ENTER or key == KEY_SPACE) and not event.echo:
		_act()
	elif (key == KEY_X or key == KEY_Q) and not event.echo:
		_drop()
	elif Quick.slot_of(key) >= 0 and not event.echo:
		_bind(Quick.slot_of(key))
	else:
		return
	get_viewport().set_input_as_handled()
