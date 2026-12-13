extends SceneTree
## Does every page fit? The front pages and the panels you open in the street, built bare and
## looked at in a 1280 x 720, 1600 x 900, 1920 x 1080 and 2560 x 1440 window, each with the text
## normal and large. No cell, no art; the sim if it's built, for the panels that need it.
##
##     godot --headless --path godot --script res://tools/layout_check.gd
##
## The window's stretched the way the game stretches it (project.godot, Saves.apply_window), so
## what's measured is what you'd get. On every page, and on every row of the pages where what's
## under the cursor says more, no two lines of words may sit over each other and none may run
## off the glass. A line scrolled out of a list doesn't count, it's not on show, but one cut at the
## side of its list does: that's a word with its end off ("wounc"). The health bars count as words
## here: a page that writes over them is as bad as one that writes over itself.
##
## What it can't see headless: how the type actually draws (it's the font's own sizes, not the
## pixels), the world behind the pages, and anything only the cell's drive puts up. Says
## "layout check: ok" or what was wrong, exit 1 if anything was.

const SIZES := [Vector2i(1280, 720), Vector2i(1600, 900), Vector2i(1920, 1080), Vector2i(2560, 1440)]
const MOST := 600                   # wrongs said before it stops saying them

var wrong: PackedStringArray = []
var looks := 0
var _seen: Dictionary = {}          # a wrong once, not once per size
var _at := ""                       # the window and text size being looked at
var _sim: Object
var _bars: Array = []               # the health bars' rects, for the panels that sit over them
var _steel: Steel


func _init() -> void:
	_run.call_deferred()


func _run() -> void:
	Saves.dir = OS.get_user_data_dir().path_join("layout_check")
	DirAccess.make_dir_recursive_absolute(Saves.dir)
	Saves.write("2", {"title": "The Tarwalk", "room": "The Gilded Gull", "who": {"name": "Ysolde of the long name"},
			"played": 4000.0})
	Saves.write(Saves.AUTO, {"title": "The Outfall", "room": "", "who": {"name": "Hesk"}, "played": 61.0})
	_sim = SimBridge.open()
	if _sim == null:
		print("layout check: no sim (%s) -- the panels that need it are skipped" % SimBridge.why)
	var front := Front.new()
	root.add_child(front)
	var built := await _street_things()
	for size: Vector2i in SIZES:
		for large: bool in [false, true]:
			root.size = size
			Saves.apply_window({"text": 1 if large else 0})
			_at = "%dx%d%s" % [size.x, size.y, " large" if large else ""]
			var want := Saves.canvas(size, large)
			await process_frame
			await process_frame
			if root.get_visible_rect().size.distance_to(want) > 1.0:
				_wrong("the glass is %s, not the %s it should stretch to" % [root.get_visible_rect().size, want])
			await _front_pages(front)
			if not built.is_empty():
				await _panels(built)
	for slot: String in ["2", Saves.AUTO]:
		DirAccess.remove_absolute(Saves.path(slot))
	if wrong.is_empty():
		print("layout check: ok (%d looks)" % looks)
		quit(0)
	else:
		for w in wrong.slice(0, MOST):
			print("layout check: %s  [%s]" % [w, ", ".join(_seen[w])])
		if wrong.size() > MOST:
			print("layout check: ...and %d more" % (wrong.size() - MOST))
		print("layout check: %d wrong in %d looks" % [wrong.size(), looks])
		quit(1)


func _wrong(what: String) -> void:
	if _seen.has(what):
		if not (_seen[what] as Array).has(_at):
			(_seen[what] as Array).append(_at)
		return
	_seen[what] = [_at]
	wrong.append(what)


# ---------------------------------------------------------------- looking
## Every line of words on show under `nodes`, with the rect it takes up on the glass, clipped to
## the scroll it's in.
func _words(nodes: Array) -> Array:
	var out: Array = []
	for n: Node in nodes:
		_gather(n, out, Rect2(), 1.0)
	return out


func _gather(n: Node, out: Array, clip: Rect2, alpha: float) -> void:
	if n is CanvasItem:
		var c := n as CanvasItem
		if not c.visible:
			return
		alpha *= c.modulate.a * c.self_modulate.a
		if alpha < 0.05:
			return
	if n is ScrollContainer:
		var r := (n as Control).get_global_rect()
		clip = r if clip.size == Vector2.ZERO else clip.intersection(r)
	if (n is Label and not (n as Label).text.strip_edges().is_empty()) \
			or (n is Button and not (n as Button).text.strip_edges().is_empty()) \
			or (n is RichTextLabel and not (n as RichTextLabel).get_parsed_text().strip_edges().is_empty()):
		var r := (n as Control).get_global_rect()
		if n is Label:
			r = _inked(n as Label, r)
		var cut := false
		if clip.size != Vector2.ZERO:
			if not clip.intersects(r):
				return
			cut = r.position.x < clip.position.x - 2.0 or r.end.x > clip.end.x + 2.0
			r = clip.intersection(r)
		var text: String = (n as Label).text if n is Label else ((n as Button).text if n is Button \
				else (n as RichTextLabel).get_parsed_text())
		cut = cut or _cut(n as Control)
		out.append({"rect": r, "text": text.strip_edges().replace("\n", " ").left(40), "cut": cut})
	for k in n.get_children():
		_gather(k, out, clip, alpha)


## A line that's wider than its box and gets cut to it: a clipped label or button that isn't wrapped.
func _cut(c: Control) -> bool:
	var text := ""
	var font: Font
	var px := 0
	var room := c.size.x
	if c is Label:
		var l := c as Label
		if l.autowrap_mode != TextServer.AUTOWRAP_OFF or not (l.clip_text or l.text_overrun_behavior != TextServer.OVERRUN_NO_TRIMMING):
			return false
		text = l.text
		font = l.get_theme_font("font")
		px = l.get_theme_font_size("font_size")
	elif c is Button:
		var b := c as Button
		if b.autowrap_mode != TextServer.AUTOWRAP_OFF or not (b.clip_text or b.text_overrun_behavior != TextServer.OVERRUN_NO_TRIMMING):
			return false
		text = b.text
		font = b.get_theme_font("font")
		px = b.get_theme_font_size("font_size")
		var box := b.get_theme_stylebox("normal")
		if box != null:
			room -= box.get_margin(SIDE_LEFT) + box.get_margin(SIDE_RIGHT)
	else:
		return false
	for line in text.split("\n"):
		if font.get_string_size(line, HORIZONTAL_ALIGNMENT_LEFT, -1, px).x > room + 2.0:
			return true
	return false


## A label that isn't wrapped takes up only as much of its row as its words do, wherever the row
## puts them; a wrapped one, the whole of its width.
func _inked(l: Label, r: Rect2) -> Rect2:
	if l.autowrap_mode != TextServer.AUTOWRAP_OFF or l.clip_text:
		return r
	var font := l.get_theme_font("font")
	var px := l.get_theme_font_size("font_size")
	var w := 0.0
	for line in l.text.split("\n"):
		w = maxf(w, font.get_string_size(line, HORIZONTAL_ALIGNMENT_LEFT, -1, px).x)
	w += l.get_theme_constant("outline_size") * 0.0
	if w >= r.size.x:
		return r
	match l.horizontal_alignment:
		HORIZONTAL_ALIGNMENT_CENTER:
			return Rect2(r.position.x + (r.size.x - w) * 0.5, r.position.y, w, r.size.y)
		HORIZONTAL_ALIGNMENT_RIGHT:
			return Rect2(r.end.x - w, r.position.y, w, r.size.y)
	return Rect2(r.position, Vector2(w, r.size.y))


## Look at what's on show: nothing over anything else, nothing off the glass. `extra` are more
## rects that count as taken: [name, rect].
func _look(where: String, nodes: Array, extra: Array = []) -> void:
	await process_frame
	looks += 1
	var glass := Rect2(Vector2.ZERO, root.get_visible_rect().size).grow(1.0)
	var all := _words(nodes)
	for e: Array in extra:
		all.append({"rect": e[1], "text": e[0]})
	for i in all.size():
		var a: Dictionary = all[i]
		var ra: Rect2 = a["rect"]
		if not glass.encloses(ra):
			_wrong("%s: '%s' runs off the glass (%s)" % [where, a["text"], _r(ra)])
		if a.get("cut", false):
			_wrong("%s: '%s' is cut at the side" % [where, a["text"]])
		for k in range(i + 1, all.size()):
			var b: Dictionary = all[k]
			var over: Rect2 = ra.intersection(b["rect"])
			if over.size.x > 2.0 and over.size.y > 2.0:
				_wrong("%s: '%s' over '%s'" % [where, a["text"], b["text"]])


func _r(r: Rect2) -> String:
	return "%d,%d %dx%d" % [r.position.x, r.position.y, r.size.x, r.size.y]


# ---------------------------------------------------------------- the front pages
## Every face of the front page, and every row of it that says something of its own.
func _front_pages(front: Front) -> void:
	front.hour = 5.4
	front.no_wait = ""
	front.open_title()
	await _rows(front, "title")
	front.press_id("new")
	await _rows(front, "origin")
	front.press_id("own")
	await _rows(front, "make")
	for id: String in ["sex", "homeland", "omen", "calling"]:   # every choice a row can hold says its own lines
		front.point(id)
		var n: int = (front.row(id)["from"] as Array).size()
		for k in n:
			await _look("make, %s %d" % [id, k], [front])
			front._change(1)
	front.set_row("calling", "own")
	front.press_id("calling")
	await _rows(front, "own")
	for code: String in ["A", "B", "C"]:
		if front.press_id("taught-" + code):
			await _rows(front, "taught " + code)
			front.back()
	front.back()
	front.press_id("past")
	await _rows(front, "past")
	for q: Dictionary in front._making.past:
		if front.press_id("q-" + String(q["id"])):
			await _rows(front, "question " + String(q["id"]))
			front.back()
	front.back()
	if front.press_id("quiz"):   # the ward's ten, each answer the first, then the verdict
		front._said.clear()
		front._stack[front._stack.size() - 1] = front._quiz_page()
		front._show()   # the page swapped under it, so draw it again
		for n in 10:
			await _rows(front, "the ward asks %d" % (n + 1))
			front.press_id("answer-%d" % (n % 3))
		await _rows(front, "the ward's verdict")
		front.press_id("eye")
	front.back()
	front.back()
	front.press_id("settings")
	await _rows(front, "settings")
	front.back()
	front.press_id("keys")
	await _rows(front, "keys")
	front.back()
	front.press_id("credits")
	await _rows(front, "credits")
	front.back()
	front.press_id("load")
	await _rows(front, "load")
	front.shut()
	front.open_pause()
	await _rows(front, "pause")
	front.press_id("save")
	await _rows(front, "save")
	front.shut()
	front.open_wait(false)
	await _rows(front, "wait")
	front.press_id("later")
	await _rows(front, "wait, later")
	front.shut()
	front.open_wait(true)
	await _rows(front, "sleep")
	front.shut()
	front.open_passage("Harl's boat", "Harl", [
			{"id": "stage.1", "text": "The Tarwalk", "right": "4c", "stage": 1, "detail": ["Half an hour, with the tide."]},
			{"id": "stage.2", "text": "The Outfall's mouth", "right": "9c", "stage": 2, "no": "He won't go there after dark.",
				"detail": ["An hour, against it. He won't go there after dark."]}], 23)
	await _rows(front, "passage")
	front.shut()


## Every row of the page that's up, each under the cursor in turn.
func _rows(front: Front, where: String) -> void:
	var rows: Array = front._stack.back()["rows"]
	var any := false
	for i in rows.size():
		if not (rows[i] as Dictionary).has("id"):
			continue
		any = true
		front._point_at(i)
		await _look("%s, %s" % [where, String(rows[i]["id"])], [front], _bar_rects() if front.playing else [])
	if not any:
		await _look(where, [front], _bar_rects() if front.playing else [])


# ---------------------------------------------------------------- the street's panels
func _key(code: Key) -> void:
	var ev := InputEventKey.new()
	ev.physical_keycode = code
	ev.keycode = code
	ev.pressed = true
	Input.parse_input_event(ev)
	await process_frame
	var up := ev.duplicate() as InputEventKey
	up.pressed = false
	Input.parse_input_event(up)
	await process_frame


## Everything the panels need, made once: {} if there's no sim to make it with.
func _street_things() -> Dictionary:
	var t := {}
	var hud := Hud.new()
	root.add_child(hud)
	t["hud"] = hud
	var book := Casebook.new()
	book.load_all()
	for id: String in book.leads:   # every lead in the book, so the list's as long as it gets
		book._open(id, "")
	var case := CasebookPanel.new()
	case.book = book
	root.add_child(case)
	t["case"] = case
	var map := MapPage.new()
	root.add_child(map)
	t["map"] = map
	var ending := Ending.new()
	root.add_child(ending)
	t["ending"] = ending
	if _sim == null:
		return t
	var world := Node3D.new()
	root.add_child(world)
	var player := CharacterBody3D.new()
	world.add_child(player)
	var cam := Camera3D.new()
	player.add_child(cam)
	_steel = Steel.open(player, cam, func(_a: Variant = null) -> void: pass, "layout_check", "Layout check")
	if _steel == null:
		return t
	world.add_child(_steel)
	var street := Street.new()
	root.add_child(street)
	t["street"] = street
	var trade := Trade.new()
	trade.bind(_steel.sim)
	for id: String in ["bread", "ale", "coat", "knife", "cudgel", "picks", "lantern", "rope", "bandage"]:
		trade.give(id)
	var sheet := Sheet.new()
	sheet.start = {"origin": "hesk"}
	sheet.bind(_steel.sim)
	trade.sheet = sheet
	var pack := PackPanel.new()
	pack.trade = trade
	pack.steel = _steel
	pack.make_arm = func(id: String) -> Node3D:
		var n := Node3D.new()
		n.set_meta("made", {"plain": id})
		return n
	root.add_child(pack)
	t["pack"] = pack
	var paper := SheetPanel.new()
	paper.sheet = sheet
	paper.trade = trade
	paper.book = book
	paper.who = {"name": "Ysolde of the long name", "might": 44, "agility": 40, "vigor": 46, "wit": 40}
	root.add_child(paper)
	t["sheet"] = paper
	var talk := Talk.new()
	talk.load_all()
	talk.trade = trade
	talk.book = book
	var panel := TalkPanel.new()
	panel.talk = talk
	var shop := TradePanel.new()
	shop.trade = trade
	panel.shop = shop
	root.add_child(panel)
	root.add_child(shop)
	t["talk"] = panel
	t["shop"] = shop
	var search := Search.new()
	var looting := SearchPanel.new()
	looting.search = search
	looting.trade = trade
	root.add_child(looting)
	t["search"] = looting
	t["body"] = search.body("old_stone", {"i": 3, "call": "A one-scar knife", "kind": "knife", "item": "knife"})
	search.holds["x/stash:box"] = {"items": [], "coin": 1, "lock": {"wards": 0, "open": false, "jammed": false}}
	var lock := LockPanel.new()
	lock.search = search
	lock.trade = trade
	lock.sheet = sheet
	root.add_child(lock)
	t["lock"] = lock
	await process_frame
	return t


## The health bars, where they are on the glass now.
func _bar_rects() -> Array:
	var out: Array = []
	if _steel == null:
		return out
	for n in _steel.get_children():
		if n is Control and not (n is Label) and (n as Control).get_child_count() > 0 and n.get_child(0) is ColorRect \
				and (n as Control).anchor_top == 1.0:
			for k in n.get_children():
				if k is ColorRect and (k as ColorRect).visible and (k as ColorRect).size.y > 12.0:
					out.append(["the health bars", (k as Control).get_global_rect()])
	return out


## S down a panel, a look at every row.
func _down(where: String, nodes: Array, presses: int, extra: Array = []) -> void:
	await _look(where, nodes, extra)
	for n in presses:
		await _key(KEY_S)
		await _look("%s, row %d" % [where, n + 1], nodes, extra)


func _panels(t: Dictionary) -> void:
	var bars := _bar_rects()
	# walking: the compass, the clock and the purse, the bar, the street's line, the steel's news
	var hud: Hud = t["hud"]
	hud.hour = 21.5
	hud.coin = 40
	hud.pinned = true
	var names: Array = []
	for n in Quick.COUNT:
		names.append(["Knife", "Cudgel", "Bread", "Ale", "Lantern", "", "Rope", "", "Bandage", ""][n])
	hud.show_bar(names, 2)
	var walking: Array = [hud]
	if t.has("street"):
		var street: Street = t["street"]
		for big: bool in [false, true]:
			street.big = big
			street._name.text = "A one-scar knife"
			street._words.text = "You've the look of somebody who'd know where a man goes when the tide's out and the Watch is in."
			street._name.visible = true
			street._words.visible = true
			_steel.say("THE KNIFE GOES BACK IN THE PACK.", 60.0)
			var talk: TalkPanel = t["talk"]
			talk.prompt("E  Speak with the chandler at the Weighhouse door")
			await _look("walking, %s subtitles" % ("large" if big else "small"), [hud, street, _steel, talk])
			var gap := talk._prompt.get_global_rect().position.y - street._said_box.get_global_rect().end.y
			if gap < 8.0:
				_wrong("walking, %s subtitles: the E prompt's plate is %d px under what's said over it" % [
						"large" if big else "small", int(gap)])
			talk.prompt("")
		street._name.visible = false
		street._words.visible = false
		walking = [hud, street, _steel]
	# the keys, the once they're taught: on the glass with the place's name and the compass
	var case: CasebookPanel = t["case"]
	hud.teach_keys()
	await process_frame
	hud._keys.modulate.a = 1.0
	case.say("THE DOCKS OF GRANADAD", "The Tarwalk", "Somebody there knows the drowned man.")
	await process_frame
	case._note.modulate.a = 1.0
	await _look("walking, the keys", walking + [case])
	hud.used(KEY_E)
	await process_frame
	await _look("walking, the keys less one", walking + [case])
	hud._keys_t = 0.0
	hud._keys.visible = false
	case._note.modulate.a = 0.0
	case.say("NEW IN THE CASEBOOK", "The Mission of the Flame, and the long way round to it", "Somebody there knows the drowned man.")
	await process_frame
	case._note.modulate.a = 1.0
	await _look("walking, a note", walking + [case])
	case.show_page()
	case._root.modulate.a = 1.0
	await _down("casebook", [case], case._ids.size(), bars)
	case.shut()
	case._note.modulate.a = 0.0
	var map: MapPage = t["map"]
	var floors: Array = []
	for x in 40:
		for z in 22:
			floors.append(Vector3(x * 0.9 + 0.45, 0.0, z * 0.9 + 0.45))
	var areas := [{"name": "The Tarwalk", "box": [0, 0, 18, 20]}, {"name": "Ropewynd", "box": [18, 0, 36, 20]}]
	var doors := [{"name": "The Gilded Gull", "at": Vector3(5, 0, 0), "shut": false, "way": false, "wanted": true},
			{"name": "The Weighhouse", "at": Vector3(20, 0, 0), "shut": true, "way": false, "wanted": false}]
	var people: Array = []
	for i in 14:
		people.append({"name": "Somebody %d" % i, "job": "dockhand", "doing": "Walking the quay, slowly, as if the tide owed him.",
				"at": Vector3(2 + i * 2.2, 0, 3 + i % 5), "foe": i % 4 == 0, "down": false, "wanted": i == 3})
	var street: Array = []
	for i in 14:
		street.append("%d at work on the quay, and two of them drinking at the Gull's door already." % (i + 3))
	var list: Array = []   # the side's list as the ward gives it, long names and all
	for head: String in ["To eat", "To drink", "To sleep"]:
		var rows: Array = []
		for i in 4:
			rows.append(["The Mission of the Flame's long table %d" % i, "12c a meal, plenty left"])
		list.append({"head": head, "rows": rows})
	list.append({"head": "Tonight so far", "rows": [["Nobody sleeping rough", ""], ["3 gone hungry", ""]]})
	map.read = func() -> Dictionary:
		return {"you": Vector3(10, 0, 4), "heading": 90.0, "hour": 16.5, "people": people, "street": street,
				"list": list}
	map.begin({"title": "The Tarwalk", "where": "The Docks of Granadad", "floors": floors, "areas": areas,
			"doors": doors, "bounds": Rect2()})
	map._root.modulate.a = 1.0
	await _down("map", [map], 20)   # the bars go under any page (the scene puts the corner away)
	# the street's list on the side: it fits under the heading, or it says it turns over and does
	var side := map._line
	if side.get_content_height() > side.size.y + 1.0:
		if not map._list_long or not map._keys.text.contains("PG DN"):
			_wrong("map: the street's list runs past the side and nothing turns it over")
		else:
			await _key(KEY_PAGEDOWN)
			if map._list_top == 0:
				_wrong("map: Page Down doesn't turn the street's list over")
	map.end()
	if not t.has("pack"):
		await _ending(t["ending"])
		return
	var pack: PackPanel = t["pack"]
	pack.begin()
	pack._root.modulate.a = 1.0
	await _down("pack", [pack], pack._rows.size(), bars)
	pack.end()
	var paper: SheetPanel = t["sheet"]
	paper.begin()
	await process_frame
	paper._root.modulate.a = 1.0
	await _down("sheet", [paper], 30, bars)
	paper.end()
	var talk: TalkPanel = t["talk"]
	talk.begin({"who": "brann", "call": "Chandler", "job": "shopkeeper"})
	talk._root.modulate.a = 1.0
	await _down("talk", [talk], 8)   # the bars go while you talk (the scene puts the corner away)
	# somebody says something while you're talking, and the steel has news: the street's line
	# keeps off the page (the scene hushes it) and the steel's goes on the page, clear of the words
	if t.has("street"):
		var talker: Street = t["street"]
		talker._name.text = "A one-scar knife"
		talker._words.text = "You've the look of somebody who'd know where a man goes when the tide's out."
		talker._name.visible = true
		talker._words.visible = true
		talker.hushed = true
		_steel.over_page = true
		_steel.show_corner(false)
		_steel.say("Gabri's at the bars. He puts a shuttered lantern in your hand, lit off the Flame. It burns low and steady.", 60.0)
		for big: bool in [false, true]:
			talker.big = big
			await process_frame
			await _look("talk, %s line said over it" % ("a large" if big else "a"), [talk, talker, _steel])
		_steel.over_page = false
		_steel.show_corner(true)
		talker.hushed = false
		talker._name.visible = false
		talker._words.visible = false
		talker.big = false
	await _key(KEY_E)
	var shop: TradePanel = t["shop"]
	if shop.open:
		shop.end()
	talk.end()
	for who: String in ["onna", "maell"]:   # the two with the longest things to ask about
		talk.begin({"who": who, "call": who.capitalize(), "job": ""})
		talk._root.modulate.a = 1.0
		await _look("talk with %s" % who, [talk])
		await _whole_lines("talk with %s" % who, talk)
		talk.end()
	# a long thing read: whole lines in its box, and Page Down turns it a box at a time, still whole
	var long := ""
	for n in 9:
		long += "A stevedore, by the hands and the shoulders, laid out on a board on one of their sheets. "
	talk.read("The dead man", "Mission of the Flame", long)
	talk._root.modulate.a = 1.0
	await _look("a long read", [talk])
	await _whole_lines("a long read", talk)
	await _key(KEY_PAGEDOWN)
	await _whole_lines("a long read, a page down", talk)
	if is_zero_approx(talk._text.get_v_scroll_bar().value):
		_wrong("a long read: Page Down didn't turn it over")
	await _key(KEY_PAGEUP)
	await _whole_lines("a long read, back up", talk)
	talk.end()
	talk.begin({"who": "brann", "call": "Chandler", "job": "shopkeeper"})
	talk._root.modulate.a = 1.0
	await _key(KEY_E)
	if shop.open:
		shop._root.modulate.a = 1.0
		await _down("trade", [shop], 12, bars)
		shop.end()
	talk.end()
	var looting: SearchPanel = t["search"]
	looting.begin(t["body"], "A one-scar knife", true, "It came up hard. Somebody had nailed it.")
	await _down("search", [looting], 4, bars)
	looting.end()
	var lock: LockPanel = t["lock"]
	lock.begin("x/stash:box", "A strongbox with the Gull's mark on it")
	await _look("lock", [lock], bars)
	lock.end()
	await _ending(t["ending"])


## The answer's box is a whole number of its lines tall, it stops scrolled on the top of a line
## (nothing cut at its foot, no feet of letters showing under the rule), and a long one names the
## keys that turn it over.
func _whole_lines(where: String, talk: TalkPanel) -> void:
	await process_frame
	await process_frame
	var p := talk.pitch()
	var h := talk._text.size.y
	if absf(h / p - roundf(h / p)) > 0.02:
		_wrong("%s: the answer's box is %.2f lines tall, not whole ones" % [where, h / p])
	if h < p * 2.0:
		_wrong("%s: the answer's box has room for %d lines" % [where, int(h / p)])
	var v := talk._text.get_v_scroll_bar().value
	if absf(v / p - roundf(v / p)) > 0.02:
		_wrong("%s: the answer stops %.2f lines down, part way down a line" % [where, v / p])
	if talk._text.get_content_height() > h + 1.0 and not talk._more.visible:
		_wrong("%s: the answer runs past its box and nothing says how to turn it over" % where)


## The ending, at every size: it doesn't shut, so it's walked through once a size, sped up.
func _ending(ending: Ending) -> void:
	ending._at = -1
	ending._shown = null
	for c: Control in [ending._card, ending._page, ending._ask]:
		c.modulate.a = 0.0
	Engine.time_scale = 40.0
	ending.begin([Ending.CASE, Ending.SKIN[true], Ending.CRATE, Ending.NOBODY])
	var pages := 4 + Ending.PAGES.size()
	for n in pages + 1:
		for k in 600:
			if ending.settled():
				break
			await process_frame
		await _look("ending %d" % n, [ending])
		if n < pages:
			ending.press()
	ending.pick("new")
	await _look("ending, new game", [ending])
	Engine.time_scale = 1.0
	ending._shade.color.a = 0.0
	for c: Control in [ending._card, ending._page, ending._ask, ending._key]:
		c.modulate.a = 0.0
	ending.open = false
