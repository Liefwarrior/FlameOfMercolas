class_name Forge
extends Node
## The spellforge: composing a crafting of your own at the priest's bench, and the grimoire you
## keep them all in. The old build's workbench (DialogueDirector's Forge topic, ForgeBench,
## commitForge) and its Grimoire page (session_panels.cpp).
##
##   - the bench: what's moved (a wound, heat, tuning, light, temper), how it's moved (at once, a
##     trickle, a hold), how much, how long, and across what (yourself, a touch, open air, a bolt).
##     The sim prices it and refuses what canon says can't exist, by name, and the bench stays up
##     so a refusal is a lesson. Struck, it's yours: on the shelf, on the bar, in hand if nothing
##     is, and LINKCRAFT learns from it. The sums and the refusals are all the sim's
##     (native/godot/gdext_forge.cpp over sim/spellforge). The Temple's Acolyte rung opens it.
##   - where: E at the Mission's long table with a priest who teaches in the room, or "Compose a
##     crafting" off the priest himself, which was the old build's way in.
##   - the Disciple's Oath: its last stage wants a crafting of your own. Striking one says so
##     (Work.forged()), and if the stage is the one you're on it's put to the priest there and then,
##     the way the old bench finished it.
##   - the grimoire (G, game/grimoire_panel.gd): every crafting you know, what it does, how far it
##     reaches and what it costs, the ones you made marked as yours; pick one up, put it on a slot.
##
## What you composed is kept on the shelf (game/craft.gd's forged) and goes back on every cell's
## sim as the cell is bound. Nothing of its own goes in the save: a bench is put down on a save.

enum Bench { ACTIVE, FIELD, AXIS, MODE, SIZE, TICKS, TARGET, RANGE, DIFFICULTY, ERROR, CEILING }
enum Rule { FIELDS, SIZE_MOST, TICKS_MOST, TICKS_STEP, TUNE_MOST, LIGHT_MOST, TRICKLE, HOLD }
enum Words { LABEL, AXIS, MODE, TARGET, SPAN, WHY }
## spellforge.hpp's ForgeError, in its order.
enum Err { NONE, NO_PARTS, TOO_MANY, NO_AXIS, NO_MODE, NO_TARGET, ZERO, HELD_NEEDS_HOLD, CANNOT_HOLD,
		TUNE_OVER, SHORT, REACH, BEYOND_SKILL, BEYOND_RANK, LIGHT, TEMPER }

const TOPIC := "forge.compose"
const BARKS := ["barks/barks.json", "barks/flame_barks.json"]
## A priest's bench, by cell: the middle of the table's top, and half its width and depth. The
## Mission's long table (cells/mission.py, TX0..TX1 by TZ0..TZ1).
const BENCH := {"mission": [Vector3(1.675, 0.78, 8.6), Vector2(0.48, 1.7)]}
const REACH := 0.95   # how far off the table's edge you can be and still sit at it
## What a crafting of your own is called, by what it moves: [one way, the other way].
const NOUN := [["Warmth", "Chill"], ["Mend", "Harm"], ["Tune", "Untune"], ["Light", "Light"],
		["Calm", "Frenzy"]]
const SHORT_REACH := ["self", "touch", "air", "bolt"]

static var here: Forge

var sim: Object
var scene: Node
var steel: Steel
var standing: Standing
var talk: Talk
var cell := ""
var bench := PackedInt32Array()   # the bench as the sim has it (Bench), empty when it's down
var rule := PackedInt32Array()
var priest: Dictionary = {}      # whoever's at the bench with you
var said := ""                   # the last line, for a check
var _barks: Dictionary = {}
var _turn := 0
var _bench_page: ForgePanel
var _book: GrimoirePanel


## Onto a cell, after its standing and steel are bound (scenes/synty_scene.gd). Null if the sim
## hasn't the bench in it.
static func attach(cell_scene: Node) -> Forge:
	here = null
	var st: Steel = cell_scene.get("_steel")
	if st == null or st.sim == null or not st.sim.has_method("forge_open"):
		return null
	var f := Forge.new()
	f.name = "Forge"
	f.scene = cell_scene
	f.bind(st, cell_scene.get("_standing"), cell_scene.get("_talk"),
			String(cell_scene.get("_here")).get_file().get_basename())
	cell_scene.add_child(f)
	f.open_cell()
	return f


## The sim and the boards the bench reads. Kept apart from attach() so a check can bind one bare.
func bind(st: Steel, st_standing: Standing, st_talk: Talk, cell_name: String) -> void:
	steel = st
	sim = st.sim
	standing = st_standing
	talk = st_talk
	cell = cell_name
	rule = sim.call("forge_rules")
	if _barks.is_empty():
		_read_barks()
	here = self


func open_cell() -> void:
	here = self
	Hooks.add_interact(self)
	Talk.provide(self)
	_bench_page = ForgePanel.new()
	_bench_page.forge = self
	_bench_page.closed.connect(_on_page_closed)
	add_child(_bench_page)
	_book = GrimoirePanel.new()
	_book.forge = self
	_book.closed.connect(_on_page_closed)
	add_child(_book)


func craft() -> Craft:
	return steel.craft if steel != null else null


func _read_barks() -> void:
	for file: String in BARKS:
		var doc: Variant = JSON.parse_string(FileAccess.get_file_as_string(Talk.raws().path_join(file)))
		if not doc is Dictionary:
			continue
		for t: Variant in (doc as Dictionary).get("tables", []):
			if t is Dictionary and not _barks.has(String(t.get("key", ""))):
				_barks[String(t.get("key", ""))] = t.get("rows", [])


## The first of `keys` with a line, `turn` picking the row. "" if none has.
func bark(keys: Array, turn: int = -1) -> String:
	for k: String in keys:
		var rows: Array = _barks.get(k, [])
		if not rows.is_empty():
			if turn < 0:
				turn = _turn
				_turn += 1
			return String(rows[absi(turn) % rows.size()])
	return ""


## The bench's words for a thing (Words), the sim's own: never the raws' keys.
func words(what: int, value: int) -> String:
	if sim == null:
		return ""
	var codes: PackedInt32Array = sim.call("forge_words", what, value)
	return _string(codes)


static func _string(codes: PackedInt32Array) -> String:
	var bytes := PackedByteArray()
	bytes.resize(codes.size())
	for i in codes.size():
		bytes[i] = codes[i]
	return bytes.get_string_from_utf8()


# ---------------------------------------------------------------- who and where
## Whoever teaches and is in the room to sit with you, or {}.
func priest_here() -> Dictionary:
	var people: Variant = scene.get("_people") if scene != null else null
	if not people is Array:
		return {}
	for p: Variant in people:
		if not p is Dictionary or not (p as Dictionary).get("tags", {}).get("teaches", false):
			continue
		var who: Variant = (p as Dictionary).get("node")
		if who is Node3D and is_instance_valid(who) and (who as Node3D).is_visible_in_tree():
			return (p as Dictionary)["tags"]
	return {}


## Whether they'll have you at the bench at all: one of their guild's, on the rung that opens it
## (the Temple's Acolyte, the old build's 'forge' unlock).
func opens_to(tags: Dictionary) -> bool:
	if standing == null or tags.is_empty() or not tags.get("teaches", false):
		return false
	return standing.unlocked(standing.faction_of(tags), "forge")


func _at_bench(at: Dictionary) -> bool:
	var player: Variant = at.get("player")
	if not BENCH.has(cell) or not player is Node3D:
		return false
	var b: Array = BENCH[cell]
	var mid: Vector3 = b[0]
	var half: Vector2 = b[1]
	var p := (player as Node3D).global_position
	var dx := maxf(0.0, absf(p.x - mid.x) - half.x)
	var dz := maxf(0.0, absf(p.z - mid.z) - half.y)
	return Vector2(dx, dz).length() <= REACH and absf(p.y - mid.y) < 1.6


# ---------------------------------------------------------------- E (Hooks)
func prompt(at: Dictionary) -> String:
	if steel == null or steel.down or not _at_bench(at):
		return ""
	var p := priest_here()
	if p.is_empty() or standing == null or not standing.member(standing.faction_of(p)):
		return ""
	return "Compose a crafting  --  the priest's bench"


func interact(at: Dictionary) -> bool:
	if prompt(at).is_empty():
		return false
	open_bench(priest_here())
	return true


# ---------------------------------------------------------------- talk (Talk.provide)
func topics_for(tags: Dictionary) -> Array:
	return [TOPIC] if opens_to(tags) and steel != null and not steel.down else []


func title_of(_topic: String, _tags: Dictionary) -> String:
	return "Compose a crafting"


func is_new(_topic: String, _tags: Dictionary) -> bool:
	return false


## Asked of the priest: the talk steps aside and the bench comes up, his own words on it.
func answer(_topic: String, tags: Dictionary) -> Variant:
	var panel: Variant = scene.get("_panel") if scene != null else null
	if panel is TalkPanel and (panel as TalkPanel).open:
		(panel as TalkPanel).end.call_deferred()
		_from_talk.call_deferred(tags)
		return {"text": ""}
	var got := open_bench(tags)
	return {"text": String(got["text"])}


func _from_talk(tags: Dictionary) -> void:
	open_bench(tags)


# ---------------------------------------------------------------- the bench
## Sit down at it with this priest. Turned away if the workshop isn't open to you, in his guild's
## words. Returns {ok, text}; the page comes up when there's a tree to put it on.
func open_bench(tags: Dictionary) -> Dictionary:
	var c := craft()
	if c == null or sim == null:
		return {"ok": false, "text": ""}
	if not opens_to(tags):
		var faction := standing.faction_of(tags) if standing != null else ""
		var no := bark(["faction.%s.blocked" % faction, "faction.blocked"])
		if no.is_empty():
			no = words(Words.WHY, Err.BEYOND_RANK)
		_say(no)
		return {"ok": false, "text": no}
	priest = tags
	bench = sim.call("forge_open", c.level())
	var line := bark(["forge.opened"])
	said = line if not line.is_empty() else "COMPOSE."
	if _bench_page != null and is_inside_tree():
		_show(_bench_page)
		_bench_page.begin(said)
	return {"ok": true, "text": said}


func up() -> bool:
	return bench.size() > Bench.ACTIVE and bench[Bench.ACTIVE] == 1


## The cursor a field up or down.
func move(delta: int) -> void:
	if up():
		bench = sim.call("forge_move", delta, craft().level())


## The field under the cursor nudged.
func adjust(delta: int) -> void:
	if up():
		bench = sim.call("forge_adjust", delta, craft().level())


## Lay a composition straight on: axis, mode, size, ticks, target (a check, or the mouse).
func lay(axis: int, mode: int, size: int, ticks: int, target: int) -> void:
	bench = sim.call("forge_set", axis, mode, size, ticks, target, craft().level())


## What it would cost to open, and the most these hands can compose tonight.
func cost() -> Vector2i:
	return Vector2i(bench[Bench.DIFFICULTY], bench[Bench.CEILING]) if up() else Vector2i.ZERO


## What's wrong with it as it stands, in so many words, or "".
func problem() -> String:
	if not up() or bench[Bench.ERROR] == Err.NONE:
		return ""
	return words(Words.WHY, bench[Bench.ERROR])


## The five fields as the page draws them: [{label, value, on}].
func rows() -> Array:
	var out: Array = []
	if not up():
		return out
	for i in rule[Rule.FIELDS]:
		var value := ""
		match i:
			0: value = words(Words.AXIS, bench[Bench.AXIS])
			1: value = words(Words.MODE, bench[Bench.MODE])
			2: value = ("+%d" if bench[Bench.SIZE] > 0 and bench[Bench.AXIS] in [1, 2, 4] else "%d") % bench[Bench.SIZE]
			3: value = words(Words.SPAN, bench[Bench.TICKS])
			4: value = words(Words.TARGET, bench[Bench.TARGET])
		out.append({"label": words(Words.LABEL, i), "value": value, "on": i == bench[Bench.FIELD]})
	return out


## What a composition's called on the shelf: what it does, how much, and how far ("Mend 3, touch").
static func name_for(b: PackedInt32Array) -> String:
	var axis := clampi(b[Bench.AXIS], 0, NOUN.size() - 1)
	var size := b[Bench.SIZE]
	var noun: String = NOUN[axis][0 if size >= 0 else 1]
	if axis == 1 and b[Bench.MODE] == 1:
		noun = "Slow " + noun.to_lower()
	var how := "" if axis == 4 else " %d" % absi(size)
	return "%s%s, %s" % [noun, how, SHORT_REACH[clampi(b[Bench.TARGET], 0, SHORT_REACH.size() - 1)]]


## Strike it. Refused, it's the priest's word on why and the bench stays as it was to be fixed.
## Struck, it's on the shelf, the bar and maybe in hand, LINKCRAFT has learned from it, and the
## Disciple's last stage is told. Returns {ok, text, error, difficulty, id, new}.
func commit() -> Dictionary:
	var c := craft()
	if not up() or c == null:
		return {"ok": false, "text": "", "error": Err.NO_PARTS, "difficulty": 0}
	var level := c.level()
	var shape := bench.duplicate()
	var called := name_for(shape)
	var r: PackedInt32Array = sim.call("forge_commit", level, called.to_utf8_buffer())
	if r.size() < 5 or r[0] != 1:
		bench = sim.call("forge_bench", level)
		var err := r[1] if r.size() > 1 else Err.NO_PARTS
		var no := bark(["forge.refused"])
		said = no if not no.is_empty() else words(Words.WHY, err)
		Sound.play("UiError")
		return {"ok": false, "text": said, "error": err, "difficulty": r[2] if r.size() > 2 else 0}
	var id := _string(r.slice(5))
	var fresh := c.inscribe({"id": id, "name": called, "axis": shape[Bench.AXIS], "mode": shape[Bench.MODE],
			"size": shape[Bench.SIZE], "ticks": shape[Bench.TICKS], "target": shape[Bench.TARGET],
			"level": level}, r[4])
	var rose := c.sheet.use("linkcraft", 3) if c.sheet != null else ""
	c.meter()
	Work.forged()
	var text := ""
	var line := _forge_stage()
	if line >= 0:
		var got: Dictionary = Work.here.beat(line, priest)
		if got.get("ok", false):
			text = String(got["text"])
	if text.is_empty():
		text = bark(["forge.struck"])
	if text.is_empty():
		text = "MADE."
	var slot := c.quick.find(Quick.CRAFT + id)
	var note := "%s. COST %d." % [called.to_upper(), r[2]]
	if not fresh:
		note += " YOU HAD THAT ONE ALREADY."
	elif slot >= 0:
		note += " ON THE BAR AT %s." % Quick.digit(slot)
	if not rose.is_empty():
		note += " " + rose
	said = "%s\n\n%s" % [text, _dim(note)]
	bench = sim.call("forge_bench", level)   # put down: a fresh one's picked up below
	Sound.play("Whoosh")
	return {"ok": true, "text": said, "error": Err.NONE, "difficulty": r[2], "id": id, "new": fresh}


## Pick a fresh bench up after a strike, the same priest across the table.
func again() -> void:
	if not priest.is_empty() and craft() != null:
		bench = sim.call("forge_open", craft().level())


## Tools down.
func close() -> String:
	if sim != null:
		sim.call("forge_close")
	bench = PackedInt32Array()
	said = "TOOLS DOWN."
	return said


## The Disciple's last stage, if it's the one you're on and this priest is its party: its line's
## index on the work board, or -1.
func _forge_stage() -> int:
	if Work.here == null or not Work.here.live():
		return -1
	for q: Dictionary in Work.here.quests():
		if q.is_empty() or not q["started"] or q["done"] or int(q["kind"]) != Work.Kind.FORGE:
			continue
		if String(q["party"]) == String(priest.get("who", "")):
			return int(q["index"])
	return -1


static func _dim(text: String) -> String:
	return "[i][color=#%s]%s[/color][/i]" % [TalkPanel.DIM.to_html(false), text]


func _say(text: String) -> void:
	said = text
	if steel != null and not text.is_empty():
		steel.say(text, 3.2)


# ---------------------------------------------------------------- the grimoire (G)
func _unhandled_input(event: InputEvent) -> void:
	if _book == null or _book.open or not Actions.pressed(event, &"grimoire"):
		return
	if not _world_free() or steel == null or steel.down or steel.standing() > 0:
		return
	open_grimoire()
	get_viewport().set_input_as_handled()


func open_grimoire() -> void:
	if _book == null or craft() == null:
		return
	_show(_book)
	_book.begin()


## Whether nothing's over the world: no page, no talk, no menu.
func _world_free() -> bool:
	if scene == null:
		return true
	var hud: Variant = scene.get("_hud")
	var front: Variant = scene.get("_front")
	var panel: Variant = scene.get("_panel")
	if hud is CanvasLayer and not (hud as CanvasLayer).visible:
		return false
	if front != null and bool(front.get("open")):
		return false
	if panel is TalkPanel and (panel as TalkPanel).open:
		return false
	if (_bench_page != null and _bench_page.open) or (_book != null and _book.open):
		return false
	return not get_tree().paused


## A page up over the world: the world stops and the mouse is loose.
func _show(_page: CanvasLayer) -> void:
	# the casebook's corner note and the compass and bars come off the glass while it's up. The
	# scene puts the HUD back itself once the world's moving again
	for k: String in ["_page", "_hud"]:
		var under: Variant = scene.get(k) if scene != null else null
		if under is CanvasLayer:
			(under as CanvasLayer).visible = false
	if steel != null:
		steel.hush()
	get_tree().paused = true
	Input.mouse_mode = Input.MOUSE_MODE_VISIBLE


func _on_page_closed() -> void:
	if (_bench_page != null and _bench_page.open) or (_book != null and _book.open):
		return
	var hud_page: Variant = scene.get("_page") if scene != null else null
	if hud_page is CanvasLayer:
		(hud_page as CanvasLayer).visible = true
	get_tree().paused = false
	Input.mouse_mode = Input.MOUSE_MODE_CAPTURED
	if not said.is_empty() and said == "TOOLS DOWN." and steel != null:
		steel.say(said, 2.0)
