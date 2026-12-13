class_name Ending
extends CanvasLayer
## The end of the Outfall case: what the ward says after, a card a line, then who made it, then
## what you do next.
##
## The seven lines are the old build's (native/include/granadad/render/epilogue.hpp), set in
## this build's case, so change one and change the other. Three of them have two ways of being
## said and it's the run's own casebook that picks: who told you about the Thin Fellow, whether
## you know Tam as the clerk who stopped coming to work, whether you've read Maell's flagstones.
## The last one is what the quay calls you: the legend's title off its best track (game/work.gd),
## with what the old build said after it, or nobody if no track's climbed a rung.
##
## The credits are this build's and only say what's true of it. The sound pages are back now that
## there's sound (Little Robot's licence asks for the credit where the credits are). The old
## build's icons and the fire's art still aren't here because neither is in yet.

signal chose(what: String)     # "continue" or "new"

const INK := TalkPanel.INK
const PAPER := TalkPanel.PAPER
const DIM := TalkPanel.DIM
const AMBER := TalkPanel.AMBER

const CASE := "He was crew. He refused the burn and was going to the Mission, so the Thin Fellow fed on him and the crew tipped him in the drain for the ebb."
const WHO_SAW := {
	true: "Tarry Jek sleeps under a roof again. He says the Thin Fellow went over the Ropewynd roofs with the Flame's mark across his face.",
	false: "The Gullet says a thin fellow with a burnt face was on the Ropewynd roofs last night. The Gullet says a lot.",
}
const SKIN := {
	true: "The skin in the Parlour was Tam Sedge's -- the clerk who stopped coming to work. His aunt buries it in his good coat.",
	false: "The skin in the Parlour was Tam Sedge's, a counting-house clerk. His aunt buries it in his good coat.",
}
const FLOOR := "Merle's lift floor is nailed down. He was crew, burn and all. Nobody on the quay will say his name."
const CRATE := "The second crate went up Saltgate Rise that night. The gate never asked, and whoever signed for it doesn't drink on the quay."
const PRIEST := {
	true: "Father Maell writes a fourth letter to the monastery. This time he uses the word.",
	false: "Father Maell writes to the monastery. He uses the word nobody on the quay will.",
}
const NOBODY := "The quay still calls you nobody. Gabri says good -- nobody gets followed home."
## What follows the title, by the track it's off (epilogue.hpp's legendLine).
const CALLED := {
	"wire": ", and keeps a hand on its purse when you pass.",
	"roofs": ". Nobody sees you come, and nobody sees you go.",
	"flame": ". Gabri says don't let it go to your head. He says it twice.",
	"trade": ". Half the ward owes you coin and the other half owes you a favour.",
	"law": ", and the Watch nods when you pass. The Gullet doesn't.",
}
const SMALL := ["the", "to", "of", "in", "for", "and"]

const PAGES := [
	["Made by Liefwarrior, after the novel Lord of Trojia.", "The ward, the case and every word said on the quay."],
	["The ward built from Synty Studios' POLYGON packs.", "The bodies move on Malbers Animations."],
	["Sound in part by Kenney.", "kenney.nl"],
	["Sound effects in part by Little Robot Sound Factory.", "www.littlerobotsoundfactory.com. Under CC-BY 3.0, creativecommons.org/licenses/by/3.0/"],
	["Built on Godot Engine.", "Copyright the Godot Engine contributors, Juan Linietsky and Ariel Manzur. godotengine.org/license"],
	["The Outfall case is shut. Saltgate Rise isn't.", "Thanks for walking the docks."],
]
const NEXT := [["continue", "Continue in the district"], ["new", "New game"]]
const GAME := "GRANADAD"

var open := false

var _shade: ColorRect
var _card: Control          # one line of what the ward says
var _line: Label
var _page: Control          # one page of who made it
var _top: Label
var _under: Label
var _ask: Control           # what next
var _rows: Array = []
var _key: Label             # E, and what it does
var _cards: Array = []
var _at := -1               # which card, then which page past the cards; one past everything is what next
var _sel := 0
var _busy := true
var _shown: Control


## Stood over, or followed all the way: either way you've been and looked.
static func read(book: Casebook, lead: String) -> bool:
	var s := book.state_of(lead)
	return s == Casebook.COLD or s == Casebook.FOLLOWED


## What the ward says after, in reading order: the dead man, the one that got away, the skin, the
## floor, the crate that went up the Rise, the priest, and you.
static func cards(book: Casebook) -> Array:
	return [CASE, WHO_SAW[read(book, "tarry-jek")], SKIN[read(book, "weighhouse-ledger")], FLOOR, CRATE,
			PRIEST[read(book, "mission-flagstones")], called(Work.here.legend() if Work.here != null else {})]


## The last card: "The quay calls you Light Fingers now, and keeps a hand on its purse when you pass."
static func called(legend: Dictionary) -> String:
	if legend.is_empty() or int(legend.get("total", 0)) <= 0:
		return NOBODY
	var best: Dictionary = (legend["rows"] as Array)[int(legend["best"])]
	return "The quay calls you %s now%s" % [titled(String(best["title"])), CALLED.get(String(best["track"]), ".")]


## A title as a name in a sentence: "GABRI'S RIGHT HAND" -> "Gabri's Right Hand", "THE WARD'S OWN
## SHADOW" -> "the Ward's Own Shadow".
static func titled(title: String) -> String:
	var words := title.to_lower().split(" ")
	for i in words.size():
		if (i > 0 and SMALL.has(words[i])) or (i == 0 and words[i] == "the"):
			continue
		var parts := words[i].split("-")
		for j in parts.size():
			parts[j] = parts[j].left(1).to_upper() + parts[j].substr(1)
		words[i] = "-".join(parts)
	return " ".join(words)


func _label(italic: bool, size: int, colour: Color) -> Label:
	var l := Label.new()
	l.add_theme_font_override("font", TalkPanel.face(italic))
	l.add_theme_font_size_override("font_size", size)
	l.add_theme_color_override("font_color", colour)
	l.horizontal_alignment = HORIZONTAL_ALIGNMENT_CENTER
	l.autowrap_mode = TextServer.AUTOWRAP_WORD_SMART
	return l


## A column down the middle of the glass, its things stacked about the centre line.
func _column(gap: int) -> VBoxContainer:
	var col := VBoxContainer.new()
	col.anchor_left = 0.21
	col.anchor_right = 0.79
	col.anchor_top = 0.0
	col.anchor_bottom = 1.0
	col.alignment = BoxContainer.ALIGNMENT_CENTER
	col.add_theme_constant_override("separation", gap)
	col.modulate.a = 0.0
	col.mouse_filter = Control.MOUSE_FILTER_IGNORE
	add_child(col)
	return col


func _rule(colour: Color) -> Control:
	var hold := CenterContainer.new()
	var bar := ColorRect.new()
	bar.color = colour
	bar.custom_minimum_size = Vector2(72, 2)
	hold.add_child(bar)
	return hold


func _ready() -> void:
	layer = 40
	_shade = ColorRect.new()
	_shade.color = Color(INK, 0.0)
	_shade.set_anchors_preset(Control.PRESET_FULL_RECT)
	_shade.mouse_filter = Control.MOUSE_FILTER_IGNORE
	add_child(_shade)

	_card = _column(34)
	_card.add_child(_rule(AMBER))
	_line = _label(false, 38, PAPER)
	_line.add_theme_constant_override("line_spacing", 12)
	_card.add_child(_line)

	_page = _column(20)
	var game := _label(false, 22, AMBER)
	game.text = GAME
	_page.add_child(game)
	_page.add_child(_rule(Color(DIM, 0.6)))
	_top = _label(false, 38, PAPER)
	_page.add_child(_top)
	_under = _label(true, 26, DIM)
	_page.add_child(_under)

	_ask = _column(10)
	for n: Array in NEXT:
		var row := _label(false, 38, DIM)
		row.text = n[1]
		_ask.add_child(row)
		_rows.append(row)

	_key = _label(false, 24, DIM)
	_key.anchor_left = 0.0
	_key.anchor_right = 1.0
	_key.anchor_top = 0.9
	_key.anchor_bottom = 0.9
	_key.modulate.a = 0.0
	add_child(_key)


## The light goes, and the first card comes up out of it.
func begin(lines: Array) -> void:
	_cards = lines
	open = true
	_busy = true
	var tw := create_tween()
	tw.tween_property(_shade, "color:a", 1.0, 1.6)
	tw.tween_interval(0.5)
	tw.tween_callback(_turn)


## Nothing's fading: a key will do something.
func settled() -> bool:
	return open and not _busy


func choosing() -> bool:
	return _at >= _cards.size() + PAGES.size()


## What's up, for whoever's reading over the drive's shoulder.
func showing() -> String:
	if _at < 0:
		return ""
	if _at < _cards.size():
		return _cards[_at]
	if not choosing():
		return " / ".join(PAGES[_at - _cards.size()])
	return NEXT[_sel][0]


## E, or anything else that means go on.
func press() -> void:
	if not settled():
		return
	if choosing():
		_choose()
	else:
		_turn()


## Up or down the two things you can do next.
func pick(what: String) -> void:
	for i in NEXT.size():
		if NEXT[i][0] == what:
			_sel = i
	_mark()


func _mark() -> void:
	for i in _rows.size():
		(_rows[i] as Label).add_theme_color_override("font_color", AMBER if i == _sel else DIM)


func _turn() -> void:
	_busy = true
	Sound.play("BookFlip")
	_at += 1
	var next: Control
	if _at < _cards.size():
		next = _card
	elif not choosing():
		next = _page
	else:
		next = _ask
	var tw := create_tween()
	if _shown != null:
		tw.tween_property(_shown, "modulate:a", 0.0, 0.4)
		tw.parallel().tween_property(_key, "modulate:a", 0.0, 0.3)
		tw.tween_interval(0.25)
	tw.tween_callback(func() -> void:
		if next == _card:
			_line.text = String(_cards[_at]).replace(" -- ", " %s " % char(0x2013))   # a spaced en rule, set properly
		elif next == _page:
			var p: Array = PAGES[_at - _cards.size()]
			_top.text = p[0]
			_under.text = p[1]
		else:
			_mark()
		_key.text = "W  S     E  Choose" if next == _ask else "E  Go on"
		_shown = next)
	tw.tween_property(next, "modulate:a", 1.0, 0.8)
	tw.tween_interval(0.5)   # long enough that a key held from the last one doesn't take this one too
	tw.tween_property(_key, "modulate:a", 1.0, 0.5)
	tw.parallel().tween_callback(func() -> void: _busy = false)


func _choose() -> void:
	_busy = true
	Sound.play("UiConfirm")
	var tw := create_tween()
	tw.tween_property(_shown, "modulate:a", 0.0, 0.5)
	tw.parallel().tween_property(_key, "modulate:a", 0.0, 0.3)
	tw.tween_callback(func() -> void: chose.emit(NEXT[_sel][0]))


func _unhandled_input(event: InputEvent) -> void:
	if not open:
		return
	var go := false
	if event is InputEventKey and event.pressed and not event.echo:
		if Actions.pressed(event, &"page_take"):
			go = true
		elif Actions.pressed(event, &"page_up"):
			if settled() and choosing():
				_sel = maxi(_sel - 1, 0)
				_mark()
		elif Actions.pressed(event, &"page_down"):
			if settled() and choosing():
				_sel = mini(_sel + 1, NEXT.size() - 1)
				_mark()
		else:
			return
		get_viewport().set_input_as_handled()
	elif event is InputEventMouseButton and event.pressed and event.button_index == MOUSE_BUTTON_LEFT:
		go = Input.mouse_mode == Input.MOUSE_MODE_CAPTURED   # the first click only takes the mouse back
	if go:
		press()
