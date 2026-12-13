class_name WorkPanel
extends CanvasLayer
## What you're doing and what it's made of you: the old build's journal page, three columns. The
## work on you -- every job you've taken and how many nights it has left, every errand and who
## it's for; the guild lines, each one's next stage and what it wants, and the journal's log under
## them; and the legend, each track's rung and how far to the next, and the title the quay has for
## you. L opens it (game/work.gd), L or Esc shuts it. The world's stopped while it's up.

signal closed

const INK := TalkPanel.INK
const PAPER := TalkPanel.PAPER
const DIM := TalkPanel.DIM
const AMBER := TalkPanel.AMBER
const LOG_LINES := 6   # the journal's newest, the rest are kept

var work: Work
var open := false

var _serif: SystemFont
var _italic: SystemFont
var _root: Control
var _cols: Array[VBoxContainer] = []
var _tight := 0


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
	var title := _label(40, AMBER, _serif)
	title.text = "THE WORK"
	top.add_child(title)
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
	var keys := _label(18, DIM, _serif)
	keys.anchor_left = 0.66
	keys.anchor_right = 0.94
	keys.anchor_top = 0.92
	keys.horizontal_alignment = HORIZONTAL_ALIGNMENT_RIGHT
	keys.text = "L  ESC  done"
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


## What each column says, as rows: {head}, {gap}, {line, dim}, {name, value, have, need}. Kept
## apart from the drawing so a check can read it.
static func columns_of(w: Work) -> Array:
	var on: Array = [{"head": "ON YOU"}]
	var lines: Array = [{"head": "THE LINES"}]
	var fame: Array = [{"head": "THE LEGEND"}]
	if w == null:
		return [on, lines, fame]
	var today := w.day()
	var jobs := 0
	for c: Dictionary in w.contracts():
		if int(c["state"]) != Work.Deal.TAKEN:
			continue
		var left := int(c["due"]) - today
		var when := "DUE TONIGHT" if left <= 0 else ("1 NIGHT" if left == 1 else "%d NIGHTS" % left)
		on.append({"name": String(c["label"]), "value": "%d/%d" % [mini(int(c["have"]), int(c["units"])), int(c["units"])],
				"have": mini(int(c["have"]), int(c["units"])), "need": maxi(1, int(c["units"]))})
		var under := when
		if c["needs_mark"]:
			under += ", WANTS THE FLAME'S MARK"
		on.append({"line": under, "dim": true})
		jobs += 1
	for e: Dictionary in w.errands():
		if int(e["state"]) != 1:
			continue
		if e["fetch"]:
			on.append({"name": "%s %s" % [String(e["verb"]), w.goods(int(e["good"]), int(e["units"]))],
					"value": "%d/%d" % [mini(int(e["have"]), int(e["units"])), int(e["units"])],
					"have": mini(int(e["have"]), int(e["units"])), "need": maxi(1, int(e["units"]))})
			on.append({"line": "FOR " + String(e["giver_name"]).to_upper(), "dim": true})
		else:
			on.append({"name": "CARRY WORD TO " + String(e["target_name"]).to_upper(), "value": ""})
			on.append({"line": "FROM " + String(e["giver_name"]).to_upper(), "dim": true})
		jobs += 1
	if jobs == 0:
		on.append({"line": "NOTHING ON YOU. VENN, FINCH AND THE WATCH HAVE WORK, AND THE STREET HAS ERRANDS.", "dim": true})

	for q: Dictionary in w.quests():
		if q.is_empty() or not q["started"]:
			continue
		lines.append({"name": String(q["title"]).to_upper(), "value": "%d/%d" % [int(q["stage"]), int(q["stages"])],
				"have": int(q["stage"]), "need": maxi(1, int(q["stages"]))})
		if q["done"]:
			lines.append({"line": "DONE.", "dim": true})
			continue
		var label := String(q["label"])
		if int(q["kind"]) in [Work.Kind.ALMS, Work.Kind.TALLY]:
			label += "  %d/%d" % [mini(int(q["counter"]), int(q["count"])), int(q["count"])]
		lines.append({"line": label, "dim": false})
		lines.append({"line": String(q["objective"]), "dim": true})
	if lines.size() == 1:
		lines.append({"line": "NO GUILD HAS SWORN YOU YET. MAELL AND FINCH BOTH HAVE A WAY IN.", "dim": true})
	var kept := w.journal()
	if not kept.is_empty():
		lines.append({"gap": true})
		lines.append({"head": "THE JOURNAL"})
		for i in range(kept.size() - 1, maxi(-1, kept.size() - 1 - LOG_LINES), -1):
			lines.append({"line": String(kept[i]), "dim": i < kept.size() - 1})

	var l := w.legend()
	if not l.is_empty():
		for r: Dictionary in l["rows"]:
			var next := int(r["next"])
			fame.append({"name": String(r["name"]).trim_prefix("THE "), "value": "%d/%s" % [int(r["score"]),
					str(next) if next > 0 else "TOP"], "have": int(r["score"]), "need": next if next > 0 else maxi(1, int(r["score"]))})
			fame.append({"line": String(r["title"]), "dim": int(r["rung"]) == 0})
		fame.append({"gap": true})
		fame.append({"head": "THE QUAY CALLS YOU"})
		fame.append({"line": String(l["title"]), "dim": false})
		var boons: Array = []
		if int(l["picks"]) > 0:
			boons.append("%d MORE PICK%s A SET" % [int(l["picks"]), "" if int(l["picks"]) == 1 else "S"])
		if int(l["look"]) > 0:
			boons.append("YOU SEE %d FURTHER" % int(l["look"]))
		if int(l["price"]) < 0:
			boons.append("%d PERCENT OFF AT A COUNTER" % -int(l["price"]))
		if not boons.is_empty():
			fame.append({"line": ", ".join(boons) + ".", "dim": true})
	return [on, lines, fame]


func columns() -> Array:
	return columns_of(work)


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


## A column longer than the page is drawn again smaller, a step at a time.
func _settle(turns: int) -> void:
	if turns > 0:
		_settle.call_deferred(turns - 1)
		return
	if not open or _tight >= 2:
		return
	for col in _cols:
		var room := _root.size.y * (col.anchor_bottom - col.anchor_top)
		if col.get_combined_minimum_size().y > room + 1.0:
			_tight += 1
			_refresh()
			return


func _row(r: Dictionary) -> Control:
	var less := 2 * _tight
	if r.has("gap"):
		var gap := Control.new()
		gap.custom_minimum_size = Vector2(0, 14 - 4 * _tight)
		return gap
	if r.has("head"):
		var h := _label(24 - less, AMBER, _serif)
		h.text = String(r["head"])
		return h
	if r.has("line"):
		var l := _label(17 - less, DIM if r.get("dim", false) else PAPER, _italic)
		l.autowrap_mode = TextServer.AUTOWRAP_WORD_SMART
		l.text = String(r["line"])
		return l
	var box := VBoxContainer.new()
	box.add_theme_constant_override("separation", 0)
	var line := HBoxContainer.new()
	var called := _label(19 - less, PAPER, _serif)
	called.text = String(r["name"])
	called.size_flags_horizontal = Control.SIZE_EXPAND_FILL
	called.clip_text = true
	line.add_child(called)
	var value := _label(19 - less, AMBER, _serif)
	value.text = String(r.get("value", ""))
	line.add_child(value)
	box.add_child(line)
	if r.has("need"):
		var track := ColorRect.new()
		track.color = Color(DIM, 0.35)
		track.custom_minimum_size = Vector2(0, 3)
		var fill := ColorRect.new()
		fill.color = AMBER
		fill.anchor_bottom = 1.0
		fill.anchor_right = clampf(float(r["have"]) / maxf(1.0, float(r["need"])), 0.0, 1.0)
		track.add_child(fill)
		box.add_child(track)
	return box


func _unhandled_input(event: InputEvent) -> void:
	if not open or not (event is InputEventKey and event.pressed):
		return
	if Actions.pressed(event, &"page_back") or Actions.pressed(event, &"work"):
		end()
	get_viewport().set_input_as_handled()
