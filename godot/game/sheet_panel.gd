class_name SheetPanel
extends CanvasLayer
## Who you are on paper. The old build's sheet, three columns across: the body, the skills, and
## where you stand. K opens it, K or Esc shuts it. The world's stopped while it's up.
##
## The body is the four numbers you stepped ashore with, your health and your wind. The skills
## go the way the old sheet put them: the six you're best at are your major skills, the next six
## your minor ones, and the rest under other skills, each with how far it is to the next level
## and the attribute that governs it. Standing is the five guilds, what each thinks of you, your rung
## or OUTSIDE, and where the next rung is; the ward under it is your coin, your heat with the Watch,
## your load and what's in the casebook. Under the body, the legend (game/work.gd): five tracks and
## what the quay calls you; under a guild you're sworn to, what your rung opens.

signal closed

const INK := TalkPanel.INK
const PAPER := TalkPanel.PAPER
const DIM := TalkPanel.DIM
const AMBER := TalkPanel.AMBER
const WORSE := Color(0.78, 0.33, 0.27)   # a number gone the wrong way: a guild that's down on you
const NUMBERS := [["MIGHT", "might"], ["AGILITY", "agility"], ["VIGOR", "vigor"], ["WIT", "wit"]]
const CEILING := 100   # attributes.hpp's kAttributeCeiling
const MAJOR := 6
const MINOR := 6

var sheet: Sheet
var trade: Trade
var standing: Standing
var steel: Steel
var book: Casebook
var who: Dictionary = {}
var open := false

var _serif: SystemFont
var _italic: SystemFont
var _root: Control
var _title: Label
var _cols: Array[VBoxContainer] = []
var _tight := 0              # how many steps smaller it's drawn to fit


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
	top.anchor_left = 0.06
	top.anchor_right = 0.94
	top.anchor_top = 0.05
	top.anchor_bottom = 0.14
	_root.add_child(top)
	_title = _label(40, AMBER, _serif)
	top.add_child(_title)
	var rule := ColorRect.new()
	rule.color = Color(AMBER, 0.55)
	rule.custom_minimum_size = Vector2(0, 2)
	top.add_child(rule)
	for c in 3:
		var col := VBoxContainer.new()
		col.anchor_left = 0.06 + c * 0.30
		col.anchor_right = 0.06 + c * 0.30 + 0.27
		col.anchor_top = 0.15
		col.anchor_bottom = 0.90
		col.add_theme_constant_override("separation", 3)
		_root.add_child(col)
		_cols.append(col)
	_cols[0].anchor_bottom = 1.0
	_cols[0].offset_bottom = -Steel.CORNER.y   # the bars are down there under it
	var keys := _label(18, DIM, _serif)
	keys.anchor_left = 0.66
	keys.anchor_right = 0.94
	keys.anchor_top = 0.92
	keys.horizontal_alignment = HORIZONTAL_ALIGNMENT_RIGHT
	keys.text = "K  ESC  done"
	_root.add_child(keys)


func _label(size: int, color: Color, font: SystemFont) -> Label:
	var l := Label.new()
	l.add_theme_font_override("font", font)
	l.add_theme_font_size_override("font_size", size)
	l.add_theme_color_override("font_color", color)
	return l


func begin() -> void:
	open = true
	_tight = 0
	_title.text = String(who.get("name", "")).to_upper() if not String(who.get("name", "")).is_empty() else "YOURSELF"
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


## What each column says, as rows: {head}, {gap}, {line, dim}, {name, value, have, need, note}.
## Kept apart from the drawing so a check can read it.
func columns() -> Array:
	var body: Array = [{"head": "ATTRIBUTES"}]
	for n: Array in NUMBERS:
		var v := int(who.get(n[1], 40))
		body.append({"name": n[0], "value": str(v), "have": v, "need": CEILING, "note": ""})
	body.append({"gap": true})
	body.append({"head": "THE BODY"})
	if steel != null:
		body.append({"name": "HEALTH", "value": str(steel.hp), "have": steel.hp, "need": steel.hp_max,
				"note": "/%d" % steel.hp_max})
		body.append({"name": "WIND", "value": str(steel.wind[0]), "have": steel.wind[0], "need": steel.wind[1],
				"note": "/%d" % steel.wind[1]})
	# the legend (game/work.gd): what the ward's made of what you've done, a track a bar
	var legend: Dictionary = Work.here.legend() if Work.here != null else {}
	if not legend.is_empty():
		body.append({"gap": true})
		body.append({"head": "THE LEGEND"})
		for r: Dictionary in legend["rows"]:
			var next := int(r["next"])
			body.append({"name": String(r["name"]).trim_prefix("THE "), "value": str(r["score"]), "have": int(r["score"]),
					"need": next if next > 0 else maxi(1, int(r["score"])), "note": "/%d" % next if next > 0 else "TOP"})
		body.append({"line": "THE QUAY CALLS YOU %s." % String(legend["title"]), "dim": int(legend["total"]) == 0})

	var skills: Array = []
	if sheet != null:
		var worked: Array = []
		for id: String in sheet.ids():
			var r := sheet.row(id)
			if not r.is_empty():
				r["id"] = id
				worked.append(r)
		# the best first, the most worked at breaking a tie: on a fresh body that IS the designation
		worked.sort_custom(func(a: Dictionary, b: Dictionary) -> bool:
			return a["level"] > b["level"] if a["level"] != b["level"] else a["uses"] > b["uses"])
		var blocks := [["MAJOR SKILLS", 0, MAJOR], ["MINOR SKILLS", MAJOR, MAJOR + MINOR],
				["OTHER SKILLS", MAJOR + MINOR, worked.size()]]
		for b: Array in blocks:
			if int(b[1]) >= worked.size():
				continue
			if not skills.is_empty():
				skills.append({"gap": true})
			skills.append({"head": b[0]})
			var part := worked.slice(int(b[1]), mini(int(b[2]), worked.size()))
			if int(b[1]) > 0:
				part.sort_custom(func(a: Dictionary, c: Dictionary) -> bool:
					return sheet.name_of(a["id"]) < sheet.name_of(c["id"]))
			for r: Dictionary in part:
				var need := maxi(1, int(r["need"]))
				skills.append({"name": sheet.name_of(r["id"]).to_upper(), "value": str(r["level"]),
						"have": mini(int(r["uses"]), need) if int(r["need"]) > 0 else 1, "need": need,
						"note": r["governs"]})

	var stand: Array = [{"head": "STANDING"}]
	var listed := 0
	if standing != null:
		for id: String in standing.ids():
			var g := standing.row(id)
			if g.is_empty():
				continue
			var now := int(g["standing"])
			var next := int(g["next_standing"])
			stand.append({"name": standing.name_of(id).trim_prefix("The ").to_upper(), "value": str(now),
					"have": maxi(0, now), "need": maxi(1, next) if next >= 0 else maxi(1, now),
					"note": "", "worse": now < 0})
			# the rung under the name, and where the next one is, dim on the right: TAKEN ON AT for an
			# outsider, NEXT AT for a member (the old sheet's words)
			var rung := ""
			if next >= 0:
				rung = ("NEXT AT %d" if g["member"] else "TAKEN ON AT %d") % next
			elif int(g["rank"]) > 0:
				rung = "THE TOP"
			stand.append({"name": "   " + (String(g["title"]).to_upper() if g["member"] else "OUTSIDE"),
					"value": rung, "note": "", "dim": true, "lit": g["member"]})
			if g["member"]:
				for said: String in opens(id, int(g["rank"])):
					stand.append({"line": said, "dim": true})
			listed += 1
	if listed == 0:
		stand.append({"line": "NOBODY IN THE WARD KNOWS YOUR NAME YET.", "dim": true})
	stand.append({"gap": true})
	stand.append({"head": "THE WARD"})
	if trade != null:
		var w := trade.weight()
		stand.append({"name": "COIN", "value": str(trade.coin), "note": ""})
		stand.append({"name": "HEAT WITH THE WATCH", "value": str(trade.heat), "note": ""})
		stand.append({"name": "LOAD", "value": "%d/%d DRAMS" % [w.x, w.y], "note": ""})
	if book != null:
		stand.append({"name": "LEADS FOLLOWED", "value": str(_followed()), "note": ""})
		stand.append({"name": "THE CASE", "value": "SHUT" if book.closed else "OPEN", "note": ""})
	if steel != null and steel.craft != null:
		stand.append({"name": "CRAFTINGS KNOWN", "value": str(steel.craft.known.size()), "note": ""})
	return [body, skills, stand]


## What the rung you hold opens, in so many words, and what it names that nothing in the ward reads
## yet (ranks.json declares them; the old build never read them either).
func opens(id: String, rank: int) -> Array:
	var ranks: Array = standing._ladder.get(id, {}).get("ranks", []) if standing != null else []
	if rank < 1 or rank > ranks.size():
		return []
	var words: Array = []
	var idle: Array = []
	for t: Variant in (ranks[rank - 1] as Dictionary).get("unlocks", []):
		if Work.OPENS.has(String(t)):
			words.append(String(Work.OPENS[String(t)]).to_upper())
		else:
			idle.append(String(t).to_upper())
	var out: Array = []
	if not words.is_empty():
		out.append("      OPENS " + ", ".join(words) + ".")
	if not idle.is_empty():
		out.append("      ON THE LADDER, NOT READ YET: " + ", ".join(idle) + ".")
	return out


func _followed() -> int:
	var n := 0
	for id: String in book.order:
		if book.state_of(id) == Casebook.FOLLOWED:
			n += 1
	return n


func _refresh() -> void:
	var cols := columns()
	for c in 3:
		var col := _cols[c]
		for k in col.get_children():
			col.remove_child(k)
			k.queue_free()
		for r: Dictionary in cols[c]:
			col.add_child(_row(r))
	_settle.call_deferred(3)


## Once the columns have sized themselves: a column that's longer than the page is drawn again
## smaller, a step at a time (large text, a short window). Twenty skills is a long column.
func _settle(turns: int) -> void:
	if turns > 0:
		_settle.call_deferred(turns - 1)
		return
	if not open or _tight >= 2:
		return
	for col in _cols:
		var room := _root.size.y * (col.anchor_bottom - col.anchor_top) + col.offset_bottom - col.offset_top
		if col.get_combined_minimum_size().y > room + 1.0:
			_tight += 1
			_refresh()
			return


func _row(r: Dictionary) -> Control:
	var less := 2 * _tight   # a step smaller for each time it didn't fit
	if r.has("gap"):
		var gap := Control.new()
		gap.custom_minimum_size = Vector2(0, 14 - 4 * _tight)
		return gap
	if r.has("head"):
		return _head(String(r["head"]))
	if r.has("line"):
		var l := _label(19 - less, DIM if r.get("dim", false) else PAPER, _italic)
		l.autowrap_mode = TextServer.AUTOWRAP_WORD_SMART
		l.text = String(r["line"])
		return l
	var box := VBoxContainer.new()
	box.add_theme_constant_override("separation", 0)
	var line := HBoxContainer.new()
	var dim: bool = r.get("dim", false)
	var called := _label((16 if dim else 20) - less, (PAPER if r.get("lit", false) else DIM) if dim else PAPER, _serif)
	called.text = String(r["name"])
	called.size_flags_horizontal = Control.SIZE_EXPAND_FILL
	called.clip_text = true
	line.add_child(called)
	var value := _label((16 if dim else 20) - less, DIM if dim else (WORSE if r.get("worse", false) else AMBER), _serif)
	value.text = String(r["value"])
	line.add_child(value)
	if not String(r.get("note", "")).is_empty():
		var note := _label(16 - less, DIM, _serif)
		note.text = "  " + String(r["note"])
		note.custom_minimum_size = Vector2(52, 0)
		line.add_child(note)
	box.add_child(line)
	if r.has("need"):
		var track := ColorRect.new()
		track.color = Color(DIM, 0.35)
		track.custom_minimum_size = Vector2(0, 3)
		var fill := ColorRect.new()
		fill.color = WORSE if r.get("worse", false) else AMBER
		fill.anchor_bottom = 1.0
		fill.anchor_right = clampf(float(r["have"]) / maxf(1.0, float(r["need"])), 0.0, 1.0)
		track.add_child(fill)
		box.add_child(track)
	return box


func _head(text: String) -> Label:
	var l := _label(24 - 2 * _tight, AMBER, _serif)
	l.text = text
	return l


func _unhandled_input(event: InputEvent) -> void:
	if not open or not (event is InputEventKey and event.pressed):
		return
	if Actions.pressed(event, &"page_back") or Actions.pressed(event, &"sheet"):
		end()
	get_viewport().set_input_as_handled()
