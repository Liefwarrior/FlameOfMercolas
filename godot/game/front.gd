class_name Front
extends CanvasLayer
## The front pages: the title, who steps ashore, the pause page, settings, keys, save and load.
##
## One column down the left of the glass and the world left showing past it: the quay behind the
## title, the place you're stood behind the pause page. Every page is the same four things --
## what it's called, a line under that, a list, and what the row under the cursor has to say for
## itself -- so they read as one page with several faces.
##
## The title's words are the old build's (native/src/render/session_save.cpp): the name, its
## second name, and the novel's own line on where the city really lives. Who steps ashore reads
## content/raws/companions/hesk.json and content/raws/chargen/. Nothing here makes up a name,
## a land or a trade.
##
## W and S move, E picks, A and D change a row that holds a value, Esc goes back. The mouse does
## the same by pointing. A drive does it by a row's id: point(), press(), set_row().
##
## Controls is the old build's CONTROLS tab: the mouse's speed, invert Y and the pad's deadzone,
## then a row a verb -- E on one and the next key, mouse button, pad button or trigger goes on it
## (game/controls.gd says how) -- and Reset keys. On the save and load lists Backspace (X on a
## pad) deletes the one under the cursor, asking first. Who steps ashore can answer the ward's ten
## questions for a trade (game/quiz.gd), the old build's Answer for yourself, as well as pick one.

signal chose(what: String, arg: Variant)   # resume, new (the sheet), load (slot), save (slot), title, quit, wait (hours)
signal moved(what: String, value: int)     # a setting, as it's changed

const INK := TalkPanel.INK
const PAPER := TalkPanel.PAPER
const DIM := TalkPanel.DIM
const AMBER := TalkPanel.AMBER

const GAME := "GRANADAD"
const SECOND := "The Darkstreets"
const EPIGRAPH := "Outside the inner walls was where the true character of the city was."
const BASE := 40                 # what everybody has of each before a trade or a homeland adds to it
const NUMBERS := [["MGT", "might", "Might"], ["AGI", "agility", "Agility"], ["VIG", "vigor", "Vigor"], ["WIT", "wit", "Wit"]]
const NAME_MOST := 14
const NAMED := ["Gabri", "Flame", "Hesk", "Granadad", "Trojia", "Trojian", "Mercia", "Mercian", "Rema", "Reman",
		"Frandia", "Frandian", "Watch", "Illusion"]   # what keeps its capital when a line out of the raws is set in this build's case
const SURE := {
	"quit": "Again to quit. Anything not saved goes with it.",
	"title": "Again for the title. Anything not saved goes with it.",
	"load": "Again to load it. Anything not saved goes with it.",
	"over": "Again to write over it.",
	"reset": "Again to put every key back where it shipped.",
}

static var erasing := false      # a save or load list's up: X on a pad is delete

var open := false
var tick: Callable               # the scene's no-hands drive: run from here, because a stopped world doesn't run it
var playing := false             # there's a game stood behind the page
var ending := false              # ...and it's past where a save means anything
var no_save := ""                # why this isn't a moment you can save in, if it isn't
var hour := -1.0                 # the clock behind the page, for the wait page's rows
var no_wait := ""                # why this isn't anywhere safe to stand still in, if it isn't
var settings: Dictionary = {}

var _stack: Array = []           # the pages, the one on show last
var _who: Dictionary = {}        # the sheet being made: name, and which homeland and trade
var _typing := false
var _hesk: Dictionary = {}
var _lands: Array = []
var _trades: Array = []
var _making: Making
var _quiz: Quiz
var _said: Array = []            # the ward's questions answered so far, by the raws' own order of answers
var _root: Control
var _shade: ColorRect
var _head: VBoxContainer
var _list: VBoxContainer
var _foot: VBoxContainer
var _key: Label
var _picture: TextureRect
var _frame: ColorRect
var _rows: Array = []            # the row on show for each of the page's rows: {box, mark, text, right, pips}
var _wide: FontVariation
var _fitting := false            # a fit's waiting on the boxes to settle
var _turned := [false, false]    # a long page that's turned over: more before the part on show, more after


func _ready() -> void:
	layer = 45
	process_mode = Node.PROCESS_MODE_ALWAYS
	visible = false
	settings = Saves.settings()
	_wide = FontVariation.new()
	_wide.base_font = TalkPanel.face()
	_wide.spacing_glyph = 12
	_root = Control.new()
	_root.set_anchors_preset(Control.PRESET_FULL_RECT)
	_root.mouse_filter = Control.MOUSE_FILTER_IGNORE
	add_child(_root)
	_shade = ColorRect.new()
	_shade.color = Color(INK, 0.0)
	_shade.set_anchors_preset(Control.PRESET_FULL_RECT)
	_shade.mouse_filter = Control.MOUSE_FILTER_IGNORE
	_root.add_child(_shade)
	var fall := TextureRect.new()   # the dark the column stands on, thinning out to nothing past it
	var g := Gradient.new()
	g.offsets = PackedFloat32Array([0.0, 0.5, 1.0])
	g.colors = PackedColorArray([Color(INK, 0.95), Color(INK, 0.80), Color(INK, 0.0)])
	var gt := GradientTexture2D.new()
	gt.gradient = g
	gt.width = 256
	gt.height = 4
	fall.texture = gt
	fall.expand_mode = TextureRect.EXPAND_IGNORE_SIZE
	fall.stretch_mode = TextureRect.STRETCH_SCALE
	fall.anchor_right = 0.66
	fall.anchor_bottom = 1.0
	fall.mouse_filter = Control.MOUSE_FILTER_IGNORE
	_root.add_child(fall)
	_head = _box(0.07, 0.14, 0.52, 10)
	_list = _box(0.07, 0.455, 0.45, 4)
	_foot = _box(0.07, 0.765, 0.45, 8)
	_key = _label(false, 18, DIM)
	_key.anchor_left = 0.07
	_key.anchor_right = 0.6
	_key.anchor_top = 0.935
	_key.anchor_bottom = 0.935
	_root.add_child(_key)
	_frame = ColorRect.new()      # a save's picture, and the thin line round it
	_frame.color = Color(DIM, 0.55)
	_frame.anchor_left = 0.585
	_frame.anchor_right = 0.925
	_frame.anchor_top = 0.30
	_frame.anchor_bottom = 0.64
	_frame.mouse_filter = Control.MOUSE_FILTER_IGNORE
	_frame.visible = false
	_root.add_child(_frame)
	_picture = TextureRect.new()
	_picture.set_anchors_preset(Control.PRESET_FULL_RECT)
	_picture.offset_left = 2
	_picture.offset_top = 2
	_picture.offset_right = -2
	_picture.offset_bottom = -2
	_picture.expand_mode = TextureRect.EXPAND_IGNORE_SIZE
	_picture.stretch_mode = TextureRect.STRETCH_KEEP_ASPECT_COVERED
	_picture.mouse_filter = Control.MOUSE_FILTER_IGNORE
	_frame.add_child(_picture)
	_read_raws()
	get_viewport().size_changed.connect(_refit)


func _box(left: float, top: float, right: float, gap: int) -> VBoxContainer:
	var b := VBoxContainer.new()
	b.anchor_left = left
	b.anchor_right = right
	b.anchor_top = top
	b.anchor_bottom = top
	b.grow_vertical = Control.GROW_DIRECTION_END
	b.add_theme_constant_override("separation", gap)
	b.mouse_filter = Control.MOUSE_FILTER_IGNORE
	_root.add_child(b)
	return b


func _label(italic: bool, size: int, colour: Color) -> Label:
	var l := Label.new()
	l.add_theme_font_override("font", TalkPanel.face(italic))
	l.add_theme_font_size_override("font_size", size)
	l.add_theme_color_override("font_color", colour)
	l.autowrap_mode = TextServer.AUTOWRAP_WORD_SMART
	l.mouse_filter = Control.MOUSE_FILTER_IGNORE
	return l


func _json(rel: String) -> Dictionary:
	var file := Talk.raws().path_join(rel)
	if not FileAccess.file_exists(file):
		push_warning("front: nothing at %s" % rel)
		return {}
	var got: Variant = JSON.parse_string(FileAccess.get_file_as_string(file))
	return got if got is Dictionary else {}


func _read_raws() -> void:
	_hesk = _json("companions/hesk.json")
	_making = Making.new()
	_quiz = Quiz.new()
	_trades = (_json("chargen/callings.json").get("callings", []) as Array).duplicate()
	_trades.append({"id": Making.OWN, "name": "One of your own",
			"oneLine": "None of those. What you lean to, two you're strong in, seven you were taught. E sets it up."})
	var lands := Talk.raws().path_join("chargen/homelands")
	var files := Array(DirAccess.get_files_at(lands))
	files.sort()
	for f: String in files:
		if f.ends_with(".json"):
			var land := _json("chargen/homelands".path_join(f))
			if land.has("id"):
				_lands.append(land)


# ---------------------------------------------------------------- opening and shutting
## The title. `at` "new" opens it already turned to who steps ashore.
func open_title(at: String = "") -> void:
	playing = false
	ending = false
	_stack = [_title_page()]
	if at == "new":
		_stack.append(_origin_page())
	_up()


func open_pause() -> void:
	playing = true
	Sound.play("UiOpen")
	_stack = [_pause_page()]
	_up()


## T, or Wait off the pause page: every hour round the clock, one pick each. `sleeping` is the same
## page off a bed that's yours. The line under the heading is why you can't, if you can't.
func open_wait(sleeping: bool) -> void:
	playing = true
	Sound.play("UiOpen")
	_stack = [_wait_page(sleeping, 0)]
	_up()


## E at a boat's or a cart's stand: where the hand goes, what it costs and how long. A row he won't
## take you to says why, and pressing it says it again.
func open_passage(heading: String, hand: String, rows: Array, coin: int) -> void:
	playing = true
	Sound.play("UiOpen")
	var all := rows.duplicate()
	if all.is_empty():
		all.append({"kind": "line", "text": "He goes nowhere you can get to yet.", "quiet": true})
	all.append({"kind": "gap"})
	all.append({"id": "back", "text": "Back"})
	_stack = [{"id": "passage", "heading": heading, "sub": "%s. You have %s." % [_cased(hand), Passage.fare_text(coin)],
			"rows": all, "sel": 0 if not rows.is_empty() else all.size() - 1, "tight": true}]
	_up()


## R, with the ring on your hand: who walks on from here. The faces and their lines are the
## raws' (game/ring.gd); what's under each is what the Watch has heard of that face.
func open_ring(ring: Ring) -> void:
	playing = true
	Sound.play("UiOpen")
	var rows: Array = []
	var at := 0
	for f: Dictionary in ring.faces:
		var face := int(f["face"])
		var about := ring.about(face)
		var detail: Array = [_cased(String(about[0]))]
		if not String(about[1]).is_empty():
			detail.append(String(about[1]))
		if face == ring.up:
			at = rows.size()
		rows.append({"id": "face.%s" % String(f["id"]), "text": _cased(String(f["name"])),
				"right": "Worn" if face == ring.up else "", "detail": detail, "face": face})
	var own := ring.about(0)
	if ring.up == 0:
		at = rows.size()
	rows.append({"id": "face.own", "text": "Your own face", "right": "Worn" if ring.up == 0 else "",
			"detail": [String(own[1])] if not String(own[1]).is_empty() else [], "face": 0})
	rows.append({"id": "back", "text": "Back"})
	_stack = [{"id": "ring", "heading": _cased(ring.called), "sub": _cased(String(ring.says.get("menuLine", ""))),
			"rows": rows, "sel": at}]
	_up()


func _up() -> void:
	settings = Saves.settings()   # F11 in the street keeps them too
	open = true
	visible = true
	_typing = false
	_shade.color.a = 0.56 if playing else 0.0
	# over a game the bars are still up in the bottom corner, so the keys line sits clear of them
	_key.anchor_top = 1.0 if playing else 0.935
	_key.anchor_bottom = _key.anchor_top
	_key.offset_top = -(Steel.CORNER.y + 30.0) if playing else 0.0
	_key.offset_bottom = _key.offset_top
	Input.mouse_mode = Input.MOUSE_MODE_VISIBLE
	_root.modulate.a = 0.0
	create_tween().tween_property(_root, "modulate:a", 1.0, 0.18)
	_show()


func shut() -> void:
	open = false
	visible = false
	_typing = false
	Controls.listening = false
	erasing = false
	_stack.clear()


## Which page is on show: title, pause, origin, make, quiz, verdict, settings, keys, credits, save, load, wait, sleep.
func page() -> String:
	return String(_stack.back()["id"]) if not _stack.is_empty() else ""


# ---------------------------------------------------------------- the pages
func _title_page() -> Dictionary:
	var rows: Array = []
	var saves := Saves.all()
	if not saves.is_empty():
		var s: Dictionary = saves[0]
		rows.append({"id": "continue", "text": "Continue", "detail": [_where(s), Saves.stamp(int(s["when"]))]})
	rows.append({"id": "new", "text": "New game", "detail": ["Gabri's apprentice, off the boat."]})
	if not saves.is_empty():
		rows.append({"id": "load", "text": "Load"})
	rows.append({"id": "settings", "text": "Settings"})
	rows.append({"id": "keys", "text": "Controls"})
	rows.append({"id": "credits", "text": "Credits"})
	rows.append({"id": "quit", "text": "Quit"})
	return {"id": "title", "heading": GAME, "big": true, "sub": SECOND, "lines": [EPIGRAPH], "rows": rows, "sel": 0}


func _pause_page() -> Dictionary:
	var rows: Array = [{"id": "resume", "text": "Resume"}]
	if not ending and hour >= 0.0:
		rows.append({"id": "wait", "text": "Wait"})
	if not ending:
		rows.append({"id": "save", "text": "Save"})
		if not Saves.all().is_empty():
			rows.append({"id": "load", "text": "Load"})
	rows.append({"id": "settings", "text": "Settings"})
	rows.append({"id": "keys", "text": "Controls"})
	rows.append({"id": "title", "text": "Back to the title", "sure": "title"})
	rows.append({"id": "quit", "text": "Quit", "sure": "quit"})
	return {"id": "pause", "heading": "Paused", "sub": "", "rows": rows, "sel": 0}


## Twelve hours to a page, the old page's, and a row to the other twelve.
func _wait_page(sleeping: bool, half: int) -> Dictionary:
	var rows: Array = []
	for k in Rest.PAGE:
		rows.append(Rest.row(hour, half * Rest.PAGE + k + 1))
	rows.append({"kind": "gap"})
	rows.append({"id": "later" if half == 0 else "sooner", "text": "Later" if half == 0 else "Sooner"})
	rows.append({"id": "back", "text": "Back"})
	var line := no_wait if not sleeping and not no_wait.is_empty() else (Rest.SLEEPS if sleeping else Rest.WAITS)
	return {"id": "sleep" if sleeping else "wait", "heading": "Sleep" if sleeping else "Wait", "sub": _cased(line),
			"rows": rows, "sel": 0, "tight": true, "half": half}


func _origin_page() -> Dictionary:
	var rows: Array = []
	if not _hesk.is_empty():
		var sheet := _hesk_sheet()
		rows.append({"id": "hesk", "text": String(_hesk.get("name", "Hesk")), "right": "Quick start",
				"detail": [_cased(String(_hesk.get("bio", ""))), _numbers(sheet)]})
	rows.append({"id": "own", "text": "Somebody of your own", "detail": ["A name, a homeland and the trade you had before Gabri."]})
	rows.append({"id": "back", "text": "Back"})
	return {"id": "origin", "heading": "Who steps ashore", "sub": "Gabri's apprentice, whoever else they are.", "rows": rows, "sel": 0}


func _make_page() -> Dictionary:
	if _who.is_empty():
		_who = {"name": "", "sex": 0, "land": 0, "omen": 0, "trade": 0,
				"own": {"axis": "", "favoured": [], "majors": []}, "past": {}}
	var rows: Array = [
		{"id": "name", "kind": "name", "text": "Name"},
		{"id": "sex", "kind": "choice", "text": "A man or a woman", "key": "sex", "from": Making.SEXES},
		{"id": "homeland", "kind": "choice", "text": "Homeland", "key": "land", "from": _lands},
		{"id": "omen", "kind": "choice", "text": "Born under", "key": "omen", "from": _making.omens},
		{"id": "calling", "kind": "choice", "text": "Trade", "key": "trade", "from": _trades},
		{"id": "quiz", "text": "Answer for yourself", "live": "quiz",
			"detail": ["Ten things the ward would ask you, and the trade your answers add up to. Or pick one by eye above."]},
		{"id": "past", "text": "Your past", "live": "past",
			"detail": ["Twelve things the ward could know about you. Answer any of them, all of them, or none."]},
		{"id": "begin", "text": "Step ashore"},
		{"id": "back", "text": "Back"},
	]
	if not _quiz.loaded():
		rows = rows.filter(func(r: Dictionary) -> bool: return r.get("id", "") != "quiz")
	return {"id": "make", "heading": "Somebody of your own", "sub": "", "rows": rows, "sel": 0}


## A calling of your own: what you lean to, two you're strong in, and seven you were taught, three
## pages of them, one for each of the leanings' skills.
func _own_trade_page() -> Dictionary:
	var rows: Array = [{"id": "axis", "kind": "choice", "text": "You lean to", "key": "axis", "from": _making.axes}]
	rows.append({"kind": "gap"})
	for a: Array in Making.ATTRS:
		rows.append({"id": "fav-" + a[0], "text": "Strong in %s" % a[1].to_lower(), "live": "fav", "attr": a[0],
				"detail": ["Twelve on top of it. Two of the four."]})
	rows.append({"kind": "gap"})
	for a: Dictionary in _making.axes:
		rows.append({"id": "taught-" + a["code"], "text": "Taught: %s" % String(a["name"]).capitalize(), "live": "taught",
				"axis": a["code"], "detail": [String(a["meaning"])]})
	rows.append({"kind": "gap"})
	rows.append({"id": "back", "text": "Done"})
	return {"id": "own", "heading": "A calling of your own", "sub": "", "rows": rows, "sel": 0, "tight": true}


func _taught_page(code: String) -> Dictionary:
	var a := _making.axis(code)
	var rows: Array = []
	for id: String in a.get("skills", []):
		rows.append({"id": "major-" + id, "text": _making.skill_name(id), "live": "major", "skill": id})
	rows.append({"kind": "gap"})
	rows.append({"id": "back", "text": "Back"})
	return {"id": "taught", "heading": "Taught: %s" % String(a.get("name", "")).capitalize(), "sub": String(a.get("meaning", "")),
			"rows": rows, "sel": 0, "tight": true}


## The past: the twelve, and what you answered to each. Leave any of them.
func _past_page() -> Dictionary:
	var rows: Array = []
	for i in _making.past.size():
		var q: Dictionary = _making.past[i]
		var said: Dictionary = _who["past"]
		var answer := ""
		if said.has(String(q["id"])):
			answer = String((q["answers"][int(said[String(q["id"])])] as Dictionary).get("text", ""))
		rows.append({"id": "q-" + String(q["id"]), "text": String(q.get("prompt", "")), "q": i,
				"detail": [answer if not answer.is_empty() else "Unsaid."]})
	rows.append({"kind": "gap"})
	rows.append({"id": "back", "text": "Done"})
	var n := (_who["past"] as Dictionary).size()
	return {"id": "past", "heading": "Your past", "rows": rows, "sel": 0, "tight": true, "small": true,
			"sub": "%d of %d said. All of it, some of it, or none." % [n, _making.past.size()]}


func _question_page(i: int) -> Dictionary:
	var q: Dictionary = _making.past[i]
	var rows: Array = []
	var given: Array = q.get("answers", [])
	for k in given.size():
		var a: Dictionary = given[k]
		var mine: bool = int((_who["past"] as Dictionary).get(String(q["id"]), -1)) == k
		rows.append({"id": "a-%d" % k, "text": String(a.get("text", "")), "answer": k, "q": i,
				"detail": ["What you said." if mine else "", _making.said(a.get("effects", []))]})
	rows.append({"kind": "gap"})
	rows.append({"id": "unsay", "text": "Leave it unsaid", "q": i})
	rows.append({"id": "back", "text": "Back"})
	var at := int((_who["past"] as Dictionary).get(String(q["id"]), 0))
	return {"id": "question", "heading": String(q.get("prompt", "")), "sub": "", "rows": rows, "sel": at, "tight": true, "small": true}


func _settings_page() -> Dictionary:
	var rows: Array = [
		{"id": "volume", "kind": "level", "text": "Volume", "detail": ["All of it."]},
		{"id": "effects", "kind": "level", "text": "Effects", "detail": ["Steps, doors, steel, the quay."]},
		{"id": "music", "kind": "level", "text": "Music", "detail": ["All the way down turns it off."]},
		{"id": "day", "kind": "pick", "text": "Day length", "from": Saves.DAYS,
			"detail": ["A whole day and night, by your own clock."]},
		{"id": "dial", "kind": "pick", "text": "Difficulty", "from": _dials(),
			"detail": ["What a blow's worth, yours and theirs, and how long a man winds up before he swings. Never whether it lands."]},
		{"kind": "gap"},
		{"id": "window", "kind": "pick", "text": "Window", "from": Saves.WINDOWS,
			"detail": ["Full screen takes the desktop as it is. No change of resolution, and Alt-Tab stays quick. F11 does the same."]},
		{"id": "window_size", "kind": "pick", "text": "Window size", "from": Saves.SIZES,
			"detail": ["How big the window is while it's a window. Full screen always takes the whole desktop."]},
		{"id": "brightness", "kind": "level", "text": "Brightness", "zero": "0",
			"detail": ["Lift it till the alleys read at night and the sky still looks like night. Five is the ward as it's lit."]},
		{"id": "view", "kind": "pick", "text": "View angle", "from": Saves.views(),
			"detail": ["How much you see, up and down. Wider shows more of the street and makes it look longer. 78 is as it was made."]},
		{"id": "text", "kind": "pick", "text": "Text size", "from": Saves.TEXT_SIZES,
			"detail": ["Large sets every page and the HUD a size up. A page that runs long turns over."]},
		{"id": "subtitles", "kind": "pick", "text": "Subtitles", "from": Saves.SWITCH,
			"detail": ["What the street says, written under it. The game's own news stays up either way."]},
		{"id": "subtitle_size", "kind": "pick", "text": "Subtitle size", "from": Saves.SUB_SIZES,
			"detail": ["Large sets the street's lines in bigger letters. A long one breaks onto a second line."]},
		{"id": "back", "text": "Back"},
	]
	return {"id": "settings", "heading": "Settings", "sub": "", "rows": rows, "sel": 0, "tight": true}


## The old CONTROLS tab: how the mouse and the pad feel, then a row a verb, then Reset keys.
func _keys_page() -> Dictionary:
	var rows: Array = [
		{"id": "sensitivity", "kind": "pick", "text": "Mouse speed", "from": Controls.speeds(),
			"detail": ["How far the view turns for an inch of mouse. Raw, no smoothing and no speeding up. %d is as it was made." % Controls.SPEED]},
		{"id": "invert", "kind": "pick", "text": "Invert Y", "from": Saves.SWITCH,
			"detail": ["Push up to look down. The pad's right stick follows it too."]},
		{"id": "deadzone", "kind": "pick", "text": "Pad deadzone", "from": Controls.deadzones(),
			"detail": ["How far a stick moves before the game listens. Raise it if you drift with your hands off. %d%% as it was made." % Controls.DEAD]},
		{"kind": "gap"},
	]
	for r: Array in Controls.ROWS:
		rows.append({"id": "bind." + String(r[0]), "kind": "bind", "text": r[1], "action": r[0],
				"detail": [r[2]]})
	rows.append({"kind": "gap"})
	rows.append({"id": "reset", "text": "Reset keys", "sure": "reset",
			"detail": ["Every key back where it shipped. The mouse, the pad's deadzone and the sound stay as they are."]})
	rows.append({"id": "back", "text": "Back"})
	return {"id": "keys", "heading": "Controls", "sub": "", "rows": rows, "sel": 0, "tight": true, "small": true}


## The ward asks: question n, its three answers in that question's order, and where the answers
## so far are heading. All ten answered, it's the verdict instead.
func _quiz_page() -> Dictionary:
	var n := _said.size()
	if n >= _quiz.questions.size():
		return _verdict_page()
	var q: Dictionary = _quiz.questions[n]
	var so_far := _quiz.tally(_said)
	var heading := ""
	if not String(so_far["calling"]).is_empty():
		heading = "If it judged you now: %s." % _calling_name(String(so_far["calling"]))
	var rows: Array = []
	for k: int in Quiz.order(n):
		var a: Dictionary = q["answers"][k]
		rows.append({"id": "answer-%d" % k, "text": String(a.get("text", "")), "answer": k, "detail": [heading]})
	rows.append({"kind": "gap"})
	rows.append({"id": "back", "text": "Back" if n == 0 else "The one before"})
	return {"id": "quiz", "heading": "The ward asks", "sub": "%d of %d" % [n + 1, _quiz.questions.size()],
			"lines": [String(q.get("prompt", ""))], "rows": rows, "sel": 0, "tight": true, "small": true}


## What the ten add up to: take it, or go back and pick one by eye with the answers kept.
func _verdict_page() -> Dictionary:
	var v := _quiz.tally(_said)
	var calling := _calling(String(v["calling"]))
	var take := {"id": "take", "text": "Take the calling", "right": "Pure" if v["pure"] else "Mixed",
			"detail": [String(calling.get("oneLine", "")), _adds(calling.get("attributeBonusSpend", {}))]}
	var eye := {"id": "eye", "text": "Pick one by eye", "detail": ["Back to the trades. Your answers are kept."]}
	return {"id": "verdict", "heading": "The ward's verdict", "sub": _calling_name(String(v["calling"])),
			"lines": [_quiz.counts_line(v["counts"])],
			"rows": [take, eye, {"kind": "gap"}, {"id": "back", "text": "The one before"}], "sel": 0, "tight": true}


func _calling(id: String) -> Dictionary:
	for c: Dictionary in _trades:
		if String(c.get("id", "")) == id:
			return c
	return {}


func _calling_name(id: String) -> String:
	return String(_calling(id).get("name", id.capitalize()))


func _credits_page() -> Dictionary:
	var rows: Array = []
	for p: Array in Ending.PAGES:
		rows.append({"kind": "line", "text": p[0]})
		rows.append({"kind": "line", "text": p[1], "quiet": true})
		rows.append({"kind": "gap"})
	rows.append({"id": "back", "text": "Back"})
	return {"id": "credits", "heading": "Credits", "sub": "", "rows": rows, "sel": rows.size() - 1, "tight": true}


## The slots. To save into: the five that are yours, full or not. To load from: whatever's there,
## the one the game keeps for you among them, newest first.
func _slots_page(saving: bool) -> Dictionary:
	var rows: Array = []
	var saves := Saves.all()
	if saving:
		for slot: String in Saves.HAND:
			var row := {"id": "slot-" + slot, "slot": slot, "text": "%s     Empty" % slot}
			for s: Dictionary in saves:
				if s["slot"] == slot:
					row = _slot_row(s)
					row["sure"] = "over"
			rows.append(row)
	else:
		for s: Dictionary in saves:
			var row := _slot_row(s)
			if playing:
				row["sure"] = "load"
			rows.append(row)
	rows.append({"id": "back", "text": "Back"})
	return {"id": "save" if saving else "load", "heading": "Save" if saving else "Load", "sub": "", "rows": rows, "sel": 0}


func _slot_row(s: Dictionary) -> Dictionary:
	var slot := String(s["slot"])
	var kept := slot == Saves.AUTO   # the one the game keeps says so; yours go by their number
	var text := "Kept at the last door" if kept else "%s     %s" % [slot, s["title"]]
	if slot == Saves.OLDER:
		text = "Kept at a door, the run before"
	return {"id": "slot-" + slot, "slot": slot, "full": true, "wide": 400,
			"text": text,
			"right": Saves.stamp(int(s["when"])),
			"detail": [_where(s), "Played %s" % Saves.span(float(s["played"]))]}


func _where(s: Dictionary) -> String:
	var at := String(s["title"])
	if not String(s["room"]).is_empty() and String(s["room"]) != at:
		at = "%s, %s" % [s["room"], at]
	return "%s. %s" % [s["name"], at] if not String(s["name"]).is_empty() else at


# ---------------------------------------------------------------- the sheet
func _sheet(called: String, origin: String, land: String, trade: String, adds: Array) -> Dictionary:
	var s := {"name": called, "origin": origin, "homeland": land, "calling": trade}
	for n: Array in NUMBERS:
		var v := BASE
		for add: Dictionary in adds:
			v += int(add.get(n[0], 0))
		s[n[1]] = v
	return s


func _hesk_sheet() -> Dictionary:
	var spend: Dictionary = (_hesk.get("chargenPreset", {}) as Dictionary).get("attributeBonusSpend", {})
	return _sheet(String(_hesk.get("name", "Hesk")), "hesk", "", "", [spend])


func _own_sheet() -> Dictionary:
	var land: Dictionary = _lands[int(_who["land"])] if not _lands.is_empty() else {}
	var trade: Dictionary = _trades[int(_who["trade"])] if not _trades.is_empty() else {}
	var own: Dictionary = _who.get("own", {})
	var mine := String(trade.get("id", "")) == Making.OWN
	var s := _sheet(String(_who["name"]).strip_edges(), "own", String(land.get("id", "")), String(trade.get("id", "")),
			[Making.own_adds(own) if mine else trade.get("attributeBonusSpend", {}), land.get("attributes", {})])
	s["sex"] = String(Making.SEXES[int(_who.get("sex", 0))]["id"])
	if not _making.omens.is_empty():
		s["omen"] = String(_making.omens[int(_who.get("omen", 0))].get("id", ""))
	if mine:
		s["own"] = own.duplicate(true)
	s["past"] = (_who.get("past", {}) as Dictionary).duplicate()
	return s


func _numbers(sheet: Dictionary) -> String:
	var parts: Array = []
	for n: Array in NUMBERS:
		parts.append("%s %d" % [n[2], int(sheet[n[1]])])
	return "     ".join(parts)


func _adds(add: Dictionary) -> String:
	var parts: Array = []
	for n: Array in NUMBERS:
		if int(add.get(n[0], 0)) != 0:
			parts.append("%s +%d" % [n[2], int(add[n[0]])])
	return ", ".join(parts)


## A line the raws shout, in this build's case: sentences, and the names that keep their capital.
func _cased(text: String) -> String:
	return cased(text)


## A shouted line about somebody, cased, with their name back the way it's written ("Harl",
## "Master Venn") wherever the line has it, not lowered with the rest.
static func cased_about(text: String, name: String) -> String:
	var out := cased(text)
	name = name.strip_edges()
	if name.is_empty():
		return out
	var low := out.to_lower()
	var at := low.find(name.to_lower())
	while at >= 0:
		var before := at == 0 or not _letter(low[at - 1])
		var after := at + name.length() >= low.length() or not _letter(low[at + name.length()])
		if before and after:
			out = out.substr(0, at) + name + out.substr(at + name.length())
		at = low.find(name.to_lower(), at + name.length())
	return out


static func _letter(ch: String) -> bool:
	return ch.to_lower() != ch.to_upper()


## The same, for anything that puts a shouted line on the glass. A quote or a bracket before a
## sentence's first word doesn't take its capital off it.
static func cased(text: String) -> String:
	if text != text.to_upper():
		return text
	var out := ""
	var start := true
	for ch in text.to_lower():
		out += ch.to_upper() if start and ch != " " else ch
		if ch != " " and not "\"'(".contains(ch):
			start = ch == "." or ch == "?" or ch == "!"
	var words := out.split(" ")
	for i in words.size():
		var bare := words[i].rstrip(".,;:!?")
		var own := bare.trim_suffix("'s")
		if own.lstrip("\"'(") == "i" or own.lstrip("\"'(").begins_with("i'"):   # and you, saying it of yourself
			var at := words[i].find("i")
			words[i] = words[i].substr(0, at) + "I" + words[i].substr(at + 1)
		for n: String in NAMED:
			if own.to_lower() == n.to_lower():
				words[i] = n + words[i].substr(own.length())
	return " ".join(words)


func _choice_name(row: Dictionary) -> String:
	var from: Array = row["from"]
	if from.is_empty():
		return ""
	var it: Dictionary = from[_index(row)]
	if it.has("land"):
		return String(it["land"]).capitalize()
	return String(it.get("name", it.get("id", ""))).capitalize() if it.has("gift") or it.has("code") \
			else String(it.get("name", it.get("id", "")))


## Where a choice row's cursor is: the sheet's number for most, the leaning by its letter.
func _index(row: Dictionary) -> int:
	var from: Array = row["from"]
	if row["key"] == "axis":
		var code := String((_who["own"] as Dictionary).get("axis", ""))
		for i in from.size():
			if from[i]["code"] == code:
				return i
		return 0
	return clampi(int(_who[row["key"]]), 0, from.size() - 1)


func _choice_detail(row: Dictionary) -> Array:
	var from: Array = row["from"]
	if from.is_empty():
		return []
	var it: Dictionary = from[_index(row)]
	if it.has("gift"):   # an omen: what it is, and what it does
		return [String(it.get("oneLine", "")), "%s.  %s" % [_cased(String(it["gift"])), it.get("giftText", "")]]
	if it.has("code"):   # a leaning
		var names: Array = []
		for id: String in it["skills"]:
			names.append(_making.skill_name(id))
		return [String(it.get("meaning", "")), "Five more in what you were taught of: %s." % ", ".join(names)]
	if it.has("sex") or row["key"] == "sex":
		return ["%s. The ward will speak of you as %s." % [String(it["name"]), "she" if it["id"] == "woman" else "he"]]
	var line := String(it.get("oneLine", ""))
	if not line.is_empty() and not line.ends_with("."):
		line += "."
	var out: Array = [line]
	if it.has("trait"):   # a homeland: its trait, and the thing it does
		var t: Dictionary = it["trait"]
		out.append("%s.  %s" % [_cased(String(t.get("name", ""))), t.get("text", "")])
		var verb: Array = Making.VERBS.get(String(it.get("id", "")), [])
		if not verb.is_empty():
			out.append("%s.  %s" % [_cased(String(verb[0])), verb[1]])
	if String(it.get("id", "")) == Making.OWN:
		var want := Making.wanting(_who["own"])
		out.append(want if not want.is_empty() else "Set up. %s" % _taught_line())
		return out
	out.append(_adds(it.get("attributes", it.get("attributeBonusSpend", {}))))
	return out


func _taught_line() -> String:
	var own: Dictionary = _who["own"]
	var parts: Array = []
	for id: String in own.get("majors", []):
		parts.append("%s %d" % [_making.skill_name(id), _making.start_of(own, id)])
	return ", ".join(parts) + "." if not parts.is_empty() else ""


## The right-hand side of a row that's worked out as it's drawn.
func _live(r: Dictionary) -> String:
	var own: Dictionary = _who.get("own", {})
	var said: Dictionary = _who.get("past", {})
	match String(r["live"]):
		"past":
			return "%d of %d" % [said.size(), _making.past.size()] if not said.is_empty() else "Optional"
		"quiz":
			if _said.size() >= _quiz.questions.size():
				return _calling_name(String(_quiz.tally(_said)["calling"]))
			return "%d of %d" % [_said.size(), _quiz.questions.size()] if not _said.is_empty() else "Be told"
		"fav":
			return "Strong" if (own.get("favoured", []) as Array).has(r["attr"]) else ""
		"taught":
			var n := 0
			for id: String in own.get("majors", []):
				if _making.axis_of(id) == r["axis"]:
					n += 1
			return "%d taught" % n if n > 0 else ""
		"major":
			var at := _making.start_of(own, String(r["skill"]))
			return str(at) if at > 0 else ""
	return ""


# ---------------------------------------------------------------- drawing a page
func _show() -> void:
	for box: VBoxContainer in [_head, _list, _foot]:
		for c in box.get_children():
			box.remove_child(c)
			c.queue_free()
	_rows.clear()
	var p: Dictionary = _stack.back()
	var fit := int(p.get("fit", 0))
	var big: bool = p.get("big", false)
	var small: bool = p.get("small", false) or fit >= 3
	var heading := _label(false, 88 if big else (32 if small else 44), PAPER)
	if big:
		heading.add_theme_font_override("font", _wide)
	if not small:
		heading.autowrap_mode = TextServer.AUTOWRAP_OFF
	heading.text = String(p["heading"])
	_head.add_child(heading)
	var rule := ColorRect.new()
	rule.color = AMBER
	rule.custom_minimum_size = Vector2(72, 2)
	rule.size_flags_horizontal = Control.SIZE_SHRINK_BEGIN
	_head.add_child(rule)
	if not String(p.get("sub", "")).is_empty():
		var sub := _label(true, 30 if big else 22, AMBER if big else DIM)
		sub.text = String(p["sub"])
		_head.add_child(sub)
	for text: String in p.get("lines", []):
		var line := _label(true, 20, DIM)
		line.text = text
		_head.add_child(line)
	var tight: bool = p.get("tight", false)
	_list.anchor_top = 0.455 if big else (0.27 if tight else 0.33)
	_list.anchor_bottom = _list.anchor_top
	_list.offset_top = 0
	_list.offset_bottom = 0
	_list.add_theme_constant_override("separation", 2 if fit >= 2 else (7 if tight else 4))
	var rows: Array = p["rows"]
	for i in rows.size():
		_rows.append(_row(rows[i], i))
	_paint()


func _row(r: Dictionary, i: int) -> Dictionary:
	var kind := String(r.get("kind", ""))
	var fit := int(_stack.back().get("fit", 0))
	if kind == "gap":   # a breath between two lots of lines
		var gap := Control.new()
		gap.custom_minimum_size = Vector2(0, 6 if fit >= 2 else 12)
		gap.mouse_filter = Control.MOUSE_FILTER_IGNORE
		_list.add_child(gap)
		return {"box": gap}
	var box := HBoxContainer.new()
	box.add_theme_constant_override("separation", 14)
	var line := kind == "line"
	var quiet: bool = r.get("quiet", false)
	var size := (18 if quiet else 20) if line else (22 if _stack.back().get("small", false) or fit >= 2 else 28)
	if line and fit >= 3:
		size -= 2
	var mark := _label(false, size, AMBER)
	mark.autowrap_mode = TextServer.AUTOWRAP_OFF
	mark.custom_minimum_size = Vector2(22, 0)
	box.add_child(mark)
	var text := _label(quiet, size, DIM if quiet else PAPER)
	text.text = String(r.get("text", ""))
	var valued := r.has("right") or r.has("live") or kind == "level" or kind == "choice" or kind == "pick" or kind == "name" \
			or kind == "bind"
	if valued:   # what it holds sits a fixed step from what it's called, not out over the water
		text.autowrap_mode = TextServer.AUTOWRAP_OFF
		text.custom_minimum_size = Vector2(float(r.get("wide", 200 if line else 230)), 0)
	else:
		text.size_flags_horizontal = Control.SIZE_EXPAND_FILL
	box.add_child(text)
	var pips: Array = []
	if kind == "level":
		var bar := HBoxContainer.new()
		bar.add_theme_constant_override("separation", 5)
		bar.size_flags_vertical = Control.SIZE_SHRINK_CENTER
		bar.mouse_filter = Control.MOUSE_FILTER_IGNORE
		for k in 10:
			var pip := ColorRect.new()
			pip.custom_minimum_size = Vector2(12, 18)
			pip.mouse_filter = Control.MOUSE_FILTER_IGNORE
			bar.add_child(pip)
			pips.append(pip)
		box.add_child(bar)
	var right := _label(false, size if line else 22, DIM)
	right.autowrap_mode = TextServer.AUTOWRAP_OFF
	right.size_flags_vertical = Control.SIZE_SHRINK_CENTER
	right.visible = valued
	if kind == "level":
		right.custom_minimum_size = Vector2(40, 0)
		right.horizontal_alignment = HORIZONTAL_ALIGNMENT_RIGHT
	box.add_child(right)
	if not line:
		box.mouse_filter = Control.MOUSE_FILTER_STOP
		box.mouse_entered.connect(_point_at.bind(i))
		box.gui_input.connect(_clicked.bind(i))
	_list.add_child(box)
	return {"box": box, "mark": mark, "text": text, "right": right, "pips": pips}


## The cursor, what each row holds right now, and what the one under the cursor says for itself.
func _paint() -> void:
	var p: Dictionary = _stack.back()
	var rows: Array = p["rows"]
	var sel := int(p["sel"])
	for i in rows.size():
		var r: Dictionary = rows[i]
		var on: Dictionary = _rows[i]
		var kind := String(r.get("kind", ""))
		if kind == "gap":
			continue
		if kind == "line":
			(on["right"] as Label).text = String(r.get("right", ""))
			continue
		var here := i == sel
		(on["mark"] as Label).text = char(0x203a) if here else ""
		(on["text"] as Label).add_theme_color_override("font_color", AMBER if here else Color(PAPER, 0.84))
		var right: Label = on["right"]
		right.add_theme_color_override("font_color", PAPER if here else DIM)
		match kind:
			"level":
				var v := int(settings.get(r["id"], 0))
				right.text = String(r.get("zero", "Off")) if v == 0 else str(v)
				for k in 10:
					(on["pips"][k] as ColorRect).color = (AMBER if here else PAPER) if k < v else Color(DIM, 0.28)
			"choice":
				right.text = "%s  %s  %s" % [char(0x2039), _choice_name(r), char(0x203a)]
			"pick":
				right.text = "%s  %s  %s" % [char(0x2039), String(r["from"][_picked(r)][1]), char(0x203a)]
			"name":
				var called := String(_who.get("name", ""))
				right.text = called + ("_" if _typing else "") if _typing or not called.is_empty() else "Nobody yet"
			"bind":
				right.text = "Press it now" if p.get("listen", &"") == r["action"] else Controls.shown(r["action"])
			_:
				right.text = _live(r) if r.has("live") else String(r.get("right", ""))
	if p.has("shown"):   # a page that runs long shows the part of it the cursor's in
		var n := int(p["shown"])
		var first := (sel / n) * n
		for i in rows.size():
			var on: Dictionary = _rows[i]
			if not on.is_empty():
				(on["box"] as Control).visible = i >= first and i < first + n
		_turned = [first > 0, first + n < rows.size()]
	else:
		_turned = [false, false]
	for c in _foot.get_children():
		_foot.remove_child(c)
		c.queue_free()
	var r: Dictionary = rows[sel]
	var detail: Array = r.get("detail", [])
	if String(r.get("kind", "")) == "choice":
		detail = _choice_detail(r)
	if p["id"] == "own" or p["id"] == "taught":
		detail = detail.duplicate()
		var want := Making.wanting(_who["own"])
		detail.append(want if not want.is_empty() else "Set up. " + _taught_line())
	if p["id"] in ["make", "own"]:
		detail = detail.duplicate()
		detail.append(_numbers(_own_sheet()))
	var note := String(p.get("note", ""))
	if not note.is_empty():
		var n := _label(false, 22, AMBER)
		n.text = note
		_foot.add_child(n)
	for k in detail.size():
		if String(detail[k]).is_empty():
			continue
		var last: bool = k == detail.size() - 1 and detail.size() > 1
		var d := _label(not last, 17 if int(p.get("fit", 0)) >= 3 else 20, Color(PAPER, 0.8) if last else DIM)
		d.text = String(detail[k])
		_foot.add_child(d)
	var pic: Texture2D = Saves.picture(String(r["slot"])) if r.get("full", false) else null
	_frame.visible = pic != null
	_picture.texture = pic
	erasing = p["id"] in ["save", "load"]
	var keys := "W  S     E  Choose"
	match String(r.get("kind", "")):
		"level", "choice", "pick":
			keys = "W  S     A  D  Change"
		"name":
			keys = "Type it.     Enter  Done" if _typing else "W  S     E  Name them"
		"bind":
			keys = "W  S     E  Rebind"
	if erasing and r.get("full", false):
		keys += "     Backspace  Delete"
	if _turned[0] or _turned[1]:
		keys = keys.replace("W  S", "W  S  %s" % ("turn over" if _turned[1] else "turn back"))
	if _stack.size() > 1 or playing:
		keys += "     Esc  %s" % ("Back" if _stack.size() > 1 else "Resume")
	if p.has("listen"):
		keys = "Press the key or the button.     Esc  Leave it"
	_key.text = keys
	_fit_soon()


# ---------------------------------------------------------------- fitting it on the glass
# The page is laid out for 1920 x 1080, where everything has room. The glass stretches it to the
# window, so a smaller window is the same page smaller -- but large text gives it a fifth less
# room, and a long list or a long say under the cursor can want more than there is. So once the
# boxes have settled: the list comes up under the heading and what the row says comes up under
# the list as far as they need to, and if that's still not enough the page is drawn again
# tighter, a step at a time. Nothing moves on a page that has the room.
const FITS := 3


func _fit_soon() -> void:
	if not _fitting:
		_fitting = true
		_settle.call_deferred(3)


## A few turns of the queue first, so every box has had its children sized and sized itself.
func _settle(turns: int) -> void:
	if turns > 0:
		_settle.call_deferred(turns - 1)
		return
	_fitting = false
	if open and not _stack.is_empty():
		_fit()


func _fit() -> void:
	var p: Dictionary = _stack.back()
	var h := _root.size.y
	var gap := 14.0
	var head_end := _head.position.y + _head.size.y
	var list_at := _list.anchor_top * h
	var foot_at := _foot.anchor_top * h
	var room := _key.position.y - 8.0
	var list_h := _list.size.y
	var foot_h := _foot.size.y if _foot.get_child_count() > 0 else 0.0
	var top := maxf(list_at, head_end + gap)          # never under the heading
	var foot := maxf(foot_at, top + list_h + gap)     # never under the list
	if foot + foot_h > room:   # up as far as it'll go: the list to the heading, the say to the list
		foot = maxf(room - foot_h, top + list_h + gap)
		if foot + foot_h > room:
			top = maxf(head_end + gap, room - foot_h - gap - list_h)
			foot = maxf(room - foot_h, top + list_h + gap)
	if foot + foot_h > room and int(p.get("fit", 0)) < FITS:
		p["fit"] = int(p.get("fit", 0)) + 1
		_show()
		return
	if foot + foot_h > room and not p.has("shown"):   # tight as it goes and still long: it turns over
		var rows: Array = p["rows"]
		var have := maxf(room - foot_h - gap - (head_end + gap), 1.0)
		p["shown"] = maxi(3, floori(rows.size() * have / maxf(list_h, 1.0)) - 1)
		_show()
		return
	_list.offset_top = top - list_at
	_list.offset_bottom = _list.offset_top
	_foot.offset_top = foot - foot_at
	_foot.offset_bottom = _foot.offset_top


## The glass changed size (the window, or the text size): every page starts from its own layout
## again and fits itself to the new room.
func _refit() -> void:
	for p: Dictionary in _stack:
		p.erase("fit")
		p.erase("shown")
	if open and not _stack.is_empty():
		_show()


# ---------------------------------------------------------------- hands
func _input(event: InputEvent) -> void:
	if not open:
		return
	if Controls.listening:
		_listen(event)
		return
	if not (event is InputEventKey):
		return
	get_viewport().set_input_as_handled()
	var key := event as InputEventKey
	if not key.pressed:
		return
	if _typing:
		_type(key)
		return
	if Actions.pressed(key, &"page_up", true):
		_step(-1)
	elif Actions.pressed(key, &"page_down", true):
		_step(1)
	elif Actions.pressed(key, &"page_left", true):
		_change(-1)
	elif Actions.pressed(key, &"page_right", true):
		_change(1)
	elif Actions.pressed(key, &"page_take"):
		press()
	elif Actions.pressed(key, &"page_erase") and erasing:
		erase()
	elif Actions.pressed(key, &"page_back") or Actions.pressed(key, &"page_erase"):
		back()
	elif Actions.pressed(key, &"fullscreen"):   # the Window row, kept in step
		Saves.flip_window(settings)
		_paint()


## The keys page waiting on a key: the next key down, mouse button, pad button or trigger pulled
## goes on the verb. Esc leaves it as it was.
func _listen(event: InputEvent) -> void:
	var got: InputEvent = null
	if event is InputEventKey and event.pressed and not event.echo:
		got = event
	elif event is InputEventMouseButton and event.pressed:
		got = event
	elif event is InputEventJoypadButton and event.pressed:
		got = event
	elif event is InputEventJoypadMotion and Controls.TRIGGERS.has(event.axis) and event.axis_value > 0.5:
		got = event
	if event is InputEventKey or event is InputEventMouseButton or event is InputEventJoypadButton:
		get_viewport().set_input_as_handled()
	if got == null:
		return
	if got is InputEventKey and (got as InputEventKey).physical_keycode == KEY_ESCAPE:
		hear(null)
	else:
		hear(got)


## What the keys page heard: on the verb it was listening for, and what came of it said. Null
## leaves it.
func hear(event: InputEvent) -> void:
	if _stack.is_empty() or not _stack.back().has("listen"):
		return
	var p: Dictionary = _stack.back()
	var action: StringName = p["listen"]
	p.erase("listen")
	Controls.listening = false
	if event == null:
		p.erase("note")
		Sound.play("UiClose")
		_paint()
		return
	var got := Controls.bind(action, event)
	if got["ok"]:
		Controls.save()
		Sound.play("UiConfirm")
	else:
		Sound.play("UiError")
	p["note"] = String(got["note"])
	_paint()


## Backspace on a save or load list: the one under the cursor, gone, once it's been asked twice.
func erase() -> void:
	if _stack.is_empty():
		return
	var p: Dictionary = _stack.back()
	var r: Dictionary = p["rows"][int(p["sel"])]
	if not r.has("slot"):
		return
	var slot := String(r["slot"])
	if not r.get("full", false):
		p["note"] = "That one's empty."
		Sound.play("UiError")
		_paint()
		return
	if p.get("erase", "") != slot:
		p["erase"] = slot
		p.erase("armed")
		p["note"] = "Again to delete it. It doesn't come back."
		Sound.play("UiTick")
		_paint()
		return
	var ok := Saves.delete(slot)
	var fresh := _slots_page(p["id"] == "save")
	fresh["note"] = ("Deleted: %s." % _slot_said(slot)) if ok else "That wouldn't delete. The disk said no."
	Sound.play("UiConfirm" if ok else "UiError")
	fresh["sel"] = mini(int(p["sel"]), (fresh["rows"] as Array).size() - 1)
	_stack[_stack.size() - 1] = fresh
	_show()


func _slot_said(slot: String) -> String:
	match slot:
		Saves.AUTO: return "the one kept at the last door"
		Saves.OLDER: return "the one kept from the run before"
	return "slot %s" % slot


func _physics_process(delta: float) -> void:
	if open and tick.is_valid() and get_tree().paused:
		tick.call(delta)


func _type(key: InputEventKey) -> void:
	var called := String(_who.get("name", ""))
	match key.keycode:
		KEY_ENTER, KEY_KP_ENTER, KEY_ESCAPE, KEY_TAB:
			_typing = false
			_who["name"] = called.strip_edges()
		KEY_BACKSPACE:
			_who["name"] = called.left(-1) if not called.is_empty() else ""
		_:
			var ch := char(key.unicode) if key.unicode > 0 else ""
			var fits := called.length() < NAME_MOST and (ch == " " or ch == "'" or ch == "-" \
					or (ch.to_lower() != ch.to_upper() and key.unicode < 0x250))
			if fits and not (called.is_empty() and ch == " "):
				_who["name"] = called + ch
	_paint()


func _step(by: int) -> void:
	var p: Dictionary = _stack.back()
	var rows: Array = p["rows"]
	var at := int(p["sel"])
	for n in rows.size():
		at = posmod(at + by, rows.size())
		if rows[at].has("id"):
			break
	_point_at(at)


func _point_at(i: int) -> void:
	if _typing or _stack.is_empty():
		return
	var p: Dictionary = _stack.back()
	if int(p["sel"]) == i:
		return
	p["sel"] = i
	p.erase("armed")
	p.erase("erase")
	p.erase("note")
	Sound.play("UiTick")
	_paint()


func _clicked(event: InputEvent, i: int) -> void:
	if event is InputEventMouseButton and event.pressed and not _typing:
		_point_at(i)
		var kind := String((_stack.back()["rows"][i] as Dictionary).get("kind", ""))
		if kind == "level" or kind == "choice" or kind == "pick":
			_change(-1 if event.button_index == MOUSE_BUTTON_RIGHT else 1)
		elif event.button_index == MOUSE_BUTTON_LEFT:
			press()


func _change(by: int) -> void:
	var p: Dictionary = _stack.back()
	var r: Dictionary = p["rows"][int(p["sel"])]
	match String(r.get("kind", "")):
		"level":
			_set_level(String(r["id"]), int(settings.get(r["id"], 0)) + by)
		"choice":
			var from: Array = r["from"]
			if from.is_empty():
				pass
			elif r["key"] == "axis":
				_who["own"]["axis"] = from[posmod(_index(r) + (by if not String(_who["own"].get("axis", "")).is_empty() else 0), from.size())]["code"]
			else:
				_who[r["key"]] = posmod(int(_who[r["key"]]) + by, from.size())
		"pick":
			var from: Array = r["from"]
			_set_pick(String(r["id"]), from[clampi(_picked(r) + by, 0, from.size() - 1)][0])
	Sound.play("UiTick")
	_paint()


## The difficulty dial's stops, gentlest first, in the sim's own words for them ("FAIR",
## "HARD +40"). Just FAIR when the sim isn't built, since nothing's there to turn.
func _dials() -> Array:
	var sim: Object = SimBridge.open()
	if sim == null:
		return [[0, "Fair"]]
	var rules: PackedInt32Array = sim.call("dial_rules")
	var out: Array = []
	var at := rules[0]
	while at <= rules[1]:
		var codes: PackedInt32Array = sim.call("dial_label", at)
		var word := ""
		for c in codes:
			word += char(c)
		var parts := word.split(" ", false, 1)   # the word as the page writes words, the number as it is
		out.append([at, parts[0].capitalize() + ("" if parts.size() < 2 else " " + parts[1].strip_edges())])
		at += rules[2]
	return out


## Which of a pick row's values the settings hold: the nearest, if it's none of them.
func _picked(r: Dictionary) -> int:
	var from: Array = r["from"]
	var want := Controls.setting(r["id"]) if Controls.is_setting(r["id"]) else int(settings.get(r["id"], from[0][0]))
	var at := 0
	for i in from.size():
		if absi(int(from[i][0]) - want) < absi(int(from[at][0]) - want):
			at = i
	return at


func _set_pick(id: String, to: int) -> void:
	if Controls.is_setting(id):   # the mouse and the pad: the controls file's, not the settings'
		if to != Controls.setting(id):
			Controls.set_setting(id, to)
			Controls.save()
			moved.emit(id, to)
		return
	if to == int(settings.get(id, -1)):
		return
	settings[id] = to
	Saves.keep_settings(settings)
	if id in ["window", "window_size", "text"]:   # these are the window's, and there's a window on the title too
		Saves.apply_window(settings, id == "window_size")
	if id == "text":
		_refit()
	moved.emit(id, to)


func _set_level(id: String, to: int) -> void:
	var v := clampi(to, 0, 10)
	if v == int(settings.get(id, -1)):
		return
	settings[id] = v
	Saves.keep_settings(settings)
	Saves.apply(settings)
	moved.emit(id, v)


func _push(p: Dictionary) -> void:
	_stack.append(p)
	_show()


## Esc: the page before this one, and off the first page of a pause, back to the game.
func back() -> void:
	if _typing:
		_typing = false
		_paint()
		return
	if Controls.listening:
		hear(null)
		return
	if not _stack.is_empty() and _stack.back()["id"] in ["quiz", "verdict"] and not _said.is_empty():
		_said.pop_back()   # one answer back, the old quiz's own back
		Sound.play("UiClose")
		_stack[_stack.size() - 1] = _quiz_page()
		_show()
		return
	if _stack.size() > 1 or playing:
		Sound.play("UiClose")
	if _stack.size() > 1:
		_stack.pop_back()
		var p: Dictionary = _stack.back()
		p.erase("armed")
		p.erase("note")
		if p["id"] == "title":   # what's saved may have changed while you were away from it
			_stack[_stack.size() - 1] = _title_page()
		elif p["id"] == "past":   # ...and what you've said of yourself
			var again := _past_page()
			again["sel"] = p["sel"]
			_stack[_stack.size() - 1] = again
		_show()
	elif playing:
		chose.emit("resume", null)


## Put the cursor on the row called `id`. False if this page has no such row.
func point(id: String) -> bool:
	if _stack.is_empty():
		return false
	var rows: Array = _stack.back()["rows"]
	for i in rows.size():
		if String(rows[i].get("id", "")) == id:
			_point_at(i)
			return true
	return false


## Set a row that holds a value: a level 0..10, a homeland or a trade by its id, the name, a day
## length by its minutes.
func set_row(id: String, to: String) -> bool:
	if not point(id):
		return false
	var p: Dictionary = _stack.back()
	var r: Dictionary = p["rows"][int(p["sel"])]
	match String(r.get("kind", "")):
		"level":
			_set_level(id, int(to))
		"name":
			_who["name"] = to.left(NAME_MOST)
		"pick":
			var hit := false
			for it: Array in r["from"]:
				if str(it[0]) == to:
					_set_pick(id, int(it[0]))
					hit = true
			if not hit:
				return false
		"choice":
			var from: Array = r["from"]
			var found := false
			for i in from.size():
				if String(from[i].get("id", "")) == to:
					_who[r["key"]] = i
					found = true
			if not found:
				return false
		_:
			return false
	_paint()
	return true


## The row called `id` on the page that's up, or nothing.
func row(id: String) -> Dictionary:
	if _stack.is_empty():
		return {}
	for r: Dictionary in _stack.back()["rows"]:
		if String(r.get("id", "")) == id:
			return r
	return {}


## The cursor on the row called `id`, and E on it. False if there's no such row.
func press_id(id: String) -> bool:
	if not point(id):
		return false
	press()
	return true


## E on the row under the cursor.
func press() -> void:
	if _stack.is_empty():
		return
	var p: Dictionary = _stack.back()
	var r: Dictionary = p["rows"][int(p["sel"])]
	var id := String(r.get("id", ""))
	if id == "save" and not no_save.is_empty():
		p["note"] = no_save
		Sound.play("UiError")
		_paint()
		return
	if r.has("no"):   # a stage he won't take you to: why, again
		p["note"] = _cased(String(r["no"]))
		Sound.play("UiError")
		_paint()
		return
	if r.has("sure") and p.get("armed", "") != id:   # the ones that lose something ask twice
		p["armed"] = id
		p["note"] = SURE[r["sure"]]
		Sound.play("UiTick")
		_paint()
		return
	p.erase("armed")
	p.erase("note")
	if String(r.get("kind", "")) == "bind":   # listen for the key that goes on it
		p["listen"] = r["action"]
		Controls.listening = true
		Sound.play("UiTick")
		_paint()
		return
	if id == "begin" and String(_who.get("name", "")).strip_edges().is_empty():
		Sound.play("UiError")
	elif not (id in ["back", "homeland", "calling", "sex", "omen", "axis"]) and not id.begins_with("fav-") \
			and not id.begins_with("major-"):   # those make their own noise
		Sound.play("UiConfirm")
	if _making_press(p, r, id):
		return
	match id:
		"back":
			back()
		"resume":
			chose.emit("resume", null)
		"continue":
			Saves.begin_run()
			chose.emit("load", String(Saves.all()[0]["slot"]))
		"new":
			_push(_origin_page())
		"load":
			_push(_slots_page(false))
		"save":
			_push(_slots_page(true))
		"wait":
			_push(_wait_page(false, 0))
		"later", "sooner":
			var turned := _wait_page(p["id"] == "sleep", 1 if id == "later" else 0)
			turned["sel"] = turned["rows"].size() - 2
			_stack[_stack.size() - 1] = turned
			_show()
		"settings":
			_push(_settings_page())
		"keys":
			_push(_keys_page())
		"reset":
			Controls.reset_keys()
			Controls.save()
			var again := _keys_page()
			again["sel"] = p["sel"]
			again["note"] = "Every key's back where it shipped."
			_stack[_stack.size() - 1] = again
			_show()
		"quiz":
			_push(_quiz_page())
		"take", "eye":
			if id == "take":
				var want := String(_quiz.tally(_said)["calling"])
				for i in _trades.size():
					if String(_trades[i].get("id", "")) == want:
						_who["trade"] = i
			_stack.pop_back()
			_show()
			point("calling")
		"credits":
			_push(_credits_page())
		"title":
			chose.emit("title", null)
		"quit":
			chose.emit("quit", null)
		"hesk":
			Saves.begin_run()
			chose.emit("new", _hesk_sheet())
		"own":
			_push(_make_page())
		"name":
			_typing = true
			_paint()
		"homeland", "sex", "omen", "axis":
			_change(1)
		"calling":
			if String(_trades[int(_who["trade"])].get("id", "")) == Making.OWN:
				Sound.play("UiConfirm")
				_push(_own_trade_page())
			else:
				_change(1)
		"past":
			_push(_past_page())
		"begin":
			var mine := String(_trades[int(_who["trade"])].get("id", "")) == Making.OWN
			if String(_who.get("name", "")).strip_edges().is_empty():
				p["note"] = "Nobody steps ashore without a name."
				_paint()
			elif mine and not Making.wanting(_who["own"]).is_empty():
				p["note"] = "Your calling isn't set up. " + Making.wanting(_who["own"])
				Sound.play("UiError")
				_paint()
			else:
				Saves.begin_run()
				chose.emit("new", _own_sheet())
		_:
			if r.has("slot"):
				if p["id"] != "save":
					Saves.begin_run()
				chose.emit("save" if p["id"] == "save" else "load", String(r["slot"]))
			elif r.has("answer"):   # one of the ward's questions answered: the next, or the verdict
				_said.append(int(r["answer"]))
				_stack[_stack.size() - 1] = _quiz_page()
				_show()
			elif r.has("face"):
				chose.emit("face", int(r["face"]))
			elif r.has("hours"):
				chose.emit("sleep" if p["id"] == "sleep" else "wait", int(r["hours"]))
			elif r.has("stage"):
				chose.emit("passage", int(r["stage"]))


## The rows of a calling of your own and of the past, which go by what they're for, not one id each.
## True if it was one of them.
func _making_press(p: Dictionary, r: Dictionary, id: String) -> bool:
	if id.begins_with("fav-"):
		if Making.favour(_who["own"], String(r["attr"])):
			Sound.play("UiTick")
		else:
			p["note"] = "Two of the four, no more. Take one off first."
			Sound.play("UiError")
		_paint()
	elif id.begins_with("major-"):
		if Making.teach(_who["own"], String(r["skill"])):
			Sound.play("UiTick")
		else:
			p["note"] = "Seven, no more. Take one off first."
			Sound.play("UiError")
		_paint()
	elif id.begins_with("taught-"):
		_push(_taught_page(String(r["axis"])))
	elif id.begins_with("q-"):
		_push(_question_page(int(r["q"])))
	elif id.begins_with("a-"):
		_who["past"][String(_making.past[int(r["q"])]["id"])] = int(r["answer"])
		back()
	elif id == "unsay":
		(_who["past"] as Dictionary).erase(String(_making.past[int(r["q"])]["id"]))
		back()
	else:
		return false
	return true


## A line of amber on the page that's up: something that didn't go.
func note(text: String) -> void:
	if _stack.is_empty():
		return
	_stack.back()["note"] = _cased(text)
	Sound.play("UiError")
	_paint()


## The scene's answer to a save: the list again, with the slot as it is now, and what came of it.
func saved(slot: String, ok: bool) -> void:
	if _stack.is_empty() or _stack.back()["id"] != "save":
		return
	var fresh := _slots_page(true)
	fresh["note"] = "Saved." if ok else "That didn't save. The disk said no."
	if not ok:
		Sound.play("UiError")
	var rows: Array = fresh["rows"]
	for i in rows.size():
		if String(rows[i].get("slot", "")) == slot:
			fresh["sel"] = i
	_stack[_stack.size() - 1] = fresh
	_show()
