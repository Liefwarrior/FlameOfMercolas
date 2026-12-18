class_name GrimoirePanel
extends CanvasLayer
## The grimoire (G): every crafting you know, in the order you came by them. The old build's
## Grimoire page (session_panels.cpp's grimoireRows): the name, what opening it costs, the slot
## it's on, IN HAND on the one C opens, and YOURS on one you composed at the bench. Under the
## list, the one under the cursor in the bench's own words: what it moves, how, how much, how
## long and across what, and why it won't open if it won't.
##
## W S walk the list, Enter takes the one under the cursor in hand, a number puts it on that slot
## (the same number again takes it off), Esc or G shuts the book. The world's stopped while it's
## up. Nothing here casts: the shelf is game/craft.gd's and the words are the sim's, through
## game/forge.gd.

signal closed

const INK := TalkPanel.INK
const PAPER := TalkPanel.PAPER
const DIM := TalkPanel.DIM
const AMBER := TalkPanel.AMBER
const EMPTY := "NOTHING IN IT YET. THE PRIEST OF THE FLAME TEACHES."

var forge: Forge
var open := false
var cursor := 0

var _serif: SystemFont
var _italic: SystemFont
var _root: Control
var _count: Label
var _list: VBoxContainer
var _what: RichTextLabel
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
	title.text = "THE GRIMOIRE"
	top.add_child(title)
	var rule := ColorRect.new()
	rule.color = Color(AMBER, 0.55)
	rule.custom_minimum_size = Vector2(0, 2)
	top.add_child(rule)
	_count = _label(18, DIM, _italic)
	top.add_child(_count)
	_list = VBoxContainer.new()
	_list.anchor_left = 0.2
	_list.anchor_right = 0.8
	_list.anchor_top = 0.2
	_list.anchor_bottom = 0.64
	_list.add_theme_constant_override("separation", 6)
	_root.add_child(_list)
	_what = RichTextLabel.new()
	_what.bbcode_enabled = true
	_what.fit_content = true
	_what.scroll_active = false
	_what.anchor_left = 0.2
	_what.anchor_right = 0.8
	_what.anchor_top = 0.67
	_what.anchor_bottom = 0.9
	_what.add_theme_font_override("normal_font", _serif)
	_what.add_theme_font_override("italics_font", _italic)
	_what.add_theme_font_size_override("normal_font_size", 19)
	_what.add_theme_font_size_override("italics_font_size", 18)
	_what.add_theme_color_override("default_color", PAPER)
	_root.add_child(_what)
	_keys = _label(18, DIM, _serif)
	_keys.anchor_left = 0.2
	_keys.anchor_right = 0.8
	_keys.anchor_top = 0.92
	_keys.horizontal_alignment = HORIZONTAL_ALIGNMENT_RIGHT
	_keys.text = "W S  the crafting   ENTER  in hand   1-0  on a slot   ESC  shut"
	_root.add_child(_keys)


func _label(size: int, color: Color, font: SystemFont) -> Label:
	var l := Label.new()
	l.add_theme_font_override("font", font)
	l.add_theme_font_size_override("font_size", size)
	l.add_theme_color_override("font_color", color)
	return l


# ---------------------------------------------------------------- what's in it
## One row a crafting you know: {id, name, cost, slot, held, yours, opens}. slot is -1 off the bar.
func rows() -> Array:
	var out: Array = []
	var c := forge.craft() if forge != null else null
	if c == null:
		return out
	for id: String in c.known:
		out.append({"id": id, "name": c.name_of(id), "cost": c.cost(id), "slot": c.quick.find(Quick.CRAFT + id),
				"held": c.held == id, "yours": Craft.is_forged(id), "opens": c.why_not(id).is_empty()})
	return out


## The row as the page spells it: "MEND 3, TOUCH   COST 4   SLOT 2   IN HAND   YOURS".
static func line(r: Dictionary) -> String:
	var text := "%s   COST %d" % [String(r["name"]).to_upper(), int(r["cost"])]
	if int(r["slot"]) >= 0:
		text += "   SLOT %s" % Quick.digit(int(r["slot"]))
	if r["held"]:
		text += "   IN HAND"
	if r["yours"]:
		text += "   YOURS"
	return text


## A crafting in the bench's own words, a part a line, then how far it reaches and what's
## stopping it if anything is.
func describe(id: String) -> String:
	var c := forge.craft() if forge != null else null
	if c == null or c.row(id).is_empty():
		return ""
	var r := c.row(id)
	var lines: PackedStringArray = []
	for k in r[Craft.Row.PARTS]:
		var p := c.part(id, k)
		if p.size() < 5:
			continue
		var text := "MOVES %s, %s" % [forge.words(Forge.Words.AXIS, p[Craft.Part.KIND]),
				forge.words(Forge.Words.MODE, p[Craft.Part.MODE])]
		if p[Craft.Part.KIND] != Craft.Kind.MORALE:
			text += ", %d" % p[Craft.Part.SIZE]
		if p[Craft.Part.TICKS] > 0:
			text += ", FOR %s" % forge.words(Forge.Words.SPAN, p[Craft.Part.TICKS])
		lines.append(text + ".")
	var reach := "ACROSS %s" % forge.words(Forge.Words.TARGET, r[Craft.Row.SHAPE])
	if r[Craft.Row.SHAPE] > Craft.Shape.TOUCH and r[Craft.Row.RANGE] > 0:
		reach += ", %d OUT" % r[Craft.Row.RANGE]
	lines.append("%s.  HARD %d." % [reach, r[Craft.Row.DIFFICULTY]])
	var out := "\n".join(lines)
	var no := c.why_not(id)
	if not no.is_empty():
		out += "\n[i][color=#%s]%s[/color][/i]" % [DIM.to_html(false), no]
	return out


# ---------------------------------------------------------------- what you do with it
## The one under the cursor goes in hand: it's what C opens. Returns its id, "" on an empty book.
func take() -> String:
	var c := forge.craft() if forge != null else null
	var all := rows()
	if c == null or all.is_empty():
		return ""
	var id := String(all[clampi(cursor, 0, all.size() - 1)]["id"])
	c.held = id
	return id


## The one under the cursor onto slot n (0 to 9). The same slot again takes it off. True if it's
## on the bar after.
func put(n: int) -> bool:
	var c := forge.craft() if forge != null else null
	var all := rows()
	if c == null or all.is_empty():
		return false
	return c.quick.bind(n, Quick.CRAFT + String(all[clampi(cursor, 0, all.size() - 1)]["id"]))


func step(way: int) -> void:
	var n := rows().size()
	cursor = posmod(cursor + way, n) if n > 0 else 0


func begin() -> void:
	open = true
	var all := rows()
	cursor = 0
	for i in all.size():   # open on the one in hand
		if all[i]["held"]:
			cursor = i
	_refresh()
	Sound.play("BookOpen")
	_root.visible = true


func end() -> void:
	if not open:
		return
	open = false
	_root.visible = false
	Sound.play("BookClose")
	closed.emit()


func _refresh() -> void:
	for k in _list.get_children():
		_list.remove_child(k)
		k.queue_free()
	var all := rows()
	var c := forge.craft() if forge != null else null
	var yours := c.crafted() if c != null else 0
	if all.is_empty():
		_count.text = ""
		_what.text = EMPTY
		return
	_count.text = "%d CRAFTING%s, %d OF YOUR OWN MAKING" % [all.size(), "" if all.size() == 1 else "S", yours]
	if c != null and c.link_most > 0:   # the HUD keeps to two bars, so what's left to open them with is said here
		_count.text += "      LINK %d OF %d" % [(c.link_most if c.link < 0 else c.link) / 256, c.link_most / 256]
	cursor = clampi(cursor, 0, all.size() - 1)
	for i in all.size():
		var r: Dictionary = all[i]
		var on := i == cursor
		var row := HBoxContainer.new()
		var mark := _label(20, AMBER, _serif)
		mark.text = ">" if on else ""
		mark.custom_minimum_size = Vector2(22, 0)
		row.add_child(mark)
		var color := AMBER if on else (PAPER if r["opens"] else DIM)
		var text := _label(20, color, _serif)
		text.text = line(r)
		row.add_child(text)
		_list.add_child(row)
	_what.text = describe(String(all[cursor]["id"]))


func _unhandled_input(event: InputEvent) -> void:
	if not open or not (event is InputEventKey and event.pressed):
		return
	get_viewport().set_input_as_handled()
	if Actions.pressed(event, &"page_back") or Actions.pressed(event, &"grimoire"):
		end()
		return
	if Actions.pressed(event, &"page_up", true):
		step(-1)
		Sound.play("UiTick")
	elif Actions.pressed(event, &"page_down", true):
		step(1)
		Sound.play("UiTick")
	elif Actions.pressed(event, &"page_take"):
		if not take().is_empty():
			Sound.play("UiConfirm")
	elif Actions.slot(event) >= 0:
		put(Actions.slot(event))
		Sound.play("UiConfirm")
	else:
		return
	_refresh()
