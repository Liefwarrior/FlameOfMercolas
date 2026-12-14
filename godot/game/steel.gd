class_name Steel
extends CanvasLayer
## A fight: you, whoever in the cell has it in for you, the two bars, and what's in your hand.
##
## WHAT a blow does is the sim's: strike(), what a guard keeps of it, what an NPC's swing roll says
## about that swing, the wind pool, and every step count the rhythm runs on come over the bridge
## (native/godot/gdext_fight.cpp), the same rules the tavern fights on. WHEN is this file's: it has
## the bodies and the clock. One step() is one sim step -- sixty a second, Godot's physics tick.
##
## The rhythm, in the sim's words: press and let go to swing, hold past the hard threshold and it
## goes in hard (twice the blow, more wind, a longer recovery). A man telegraphs before he swings.
## Catch him inside his wind-up, or hit him hard, and he's knocked off it. A blow into a guard keeps
## part of itself; tap into a guard and your arm recoils, go in hard and the guard breaks. Yours
## works the same way against him.
##
## Two clocks, both the sim's. Somebody on the street fights on the tavern's roster rhythm: a swing
## timer, a wind-up whose roll says whether it comes hard and whether his hands stay up after. The
## people under the ward (a foe the cell gives a `kind`) fight on the Outfall's (dungeon.hpp): he
## sees you only in front of him, hears you only close, takes a beat to turn and draw, comes off
## his post no further than his leash, and a fight near the others brings them one at a time. In
## reach he winds up, and for the last half second of it he is visibly drawn back. Step out and he
## has to start again.
##
## THE ANSWER, down there: take his blow on a raised guard and the guard holds, or he swings at a
## raised guard and misses, and he's over-reached. For most of a second he's open, and a blow that
## lands in it lands three times over and rocks him. Not a rat. Rats don't fence.
##
## The two the case is about talk first: neither is up till you've come near enough to be spoken
## to, or hit him. The Thin Fellow takes anything on the blade while he's set and above half his
## blood, and it half lands. Answer him. At half, a hard blow or an answer breaks his guard. Steel
## and fists bleed him to 1 and no further, and a link does no better. What ends it is Gabri's
## ember (give(), open_ember()): opened in his face once he's worn to a third, or while his guard
## is broken, it catches, and settled() says so. Opened sooner he slaps it shut and the next blow
## is his. All of that is dungeon.cpp's landOnFoe and openEmberOn, a line at a time.
##
## No sim built, no fight: Steel.open() hands back null and everybody just stands there.

signal fell(top: String, bottom: String)
signal settled(who: String, i: int)   # one of the two under the ward is done with: thin, merle
signal took(what: String)             # something small went in a pocket: the ring
signal landed(foe: Dictionary, damage: int, downed: bool)   # a blow of yours that landed, and what it took

## what rules() hands back, in its order (gdext_fight.cpp). Add at the END, there and here.
enum Rule { STEPS, HARD_HOLD, RECOVERY, CHARGE, HARD_CHARGE, TERM_FULL, HARD_RECOVERY, SWING_COST,
	HARD_COST, CATCH_COST, REACH, HALF_WIDTH, NPC_INTERVAL, NPC_OFFSET, NPC_RETRY, STAGGER, RECOIL,
	BLOCK_STAGGER, DEATH_HOLD, HEALTH, BOUNCER_HEALTH, BLOODIED_NUM, BLOODIED_DEN, MM_PER_TILE }
## and under_rules(), the Outfall's clock
enum Under { WAKE, HEAR, RALLY, RALLY_DELAY, LEASH, STEP_EVERY, NOTICE, WINDUP, TELL, STAGGER, KNIFE, RAT,
	MERLE, THIN, GUARD_BROKEN, WORN_NUM, WORN_DEN, BREAKS_NUM, BREAKS_DEN, THIN_HP, MERLE_HP, ANSWER_OPEN,
	ANSWER_REEL, ANSWER_Q8, REACH_TILES }
enum { IDLE, CHARGING, RECOVERY }
## The bottom-left corner the bars and the lines over and under them take up, on the 1920 x 1080
## the glass is laid out against. A page drawn over the street keeps its words out of it.
const CORNER := Vector2(300, 140)
const GRAZE := 4   # a blow that takes this or less is a graze, and sounds like one (the old build's band)
const KINDS := {"knife": Under.KNIFE, "rat": Under.RAT, "merle": Under.MERLE, "thin": Under.THIN}
## the two the case is about: what each has for blood, and his first words by their name in the raws
const BOSSES := {"thin": [Under.THIN_HP, "thinFellowOpen", "thinFellowEscape"],
	"merle": [Under.MERLE_HP, "merleOpen", "merleDefeated"]}
## What the sim's Outfall says as the Thin Fellow's fight goes (dungeon.cpp, landOnFoe and
## openEmberOn). They're written into its source, not its raws, so they're copied: change one
## there, change it here.
const THIN_FLOORED := "STEEL AND FISTS WON'T FINISH IT. IT JUST GRINS."
const THIN_WORN := "HE STAGGERS, BLEEDING BLACK. NOW THE EMBER."
const THIN_BROKEN := "HIS GUARD BREAKS. THE EMBER -- NOW."
const THIN_ANSWERED := "IN UNDER HIS BLADE. HE REELS."
const THIN_HELD := "HE TAKES IT ON THE BLADE. HIS GUARD HOLDS."
const THIN_LINK := "HE TAKES THE LINK ACROSS THE CHEEK AND LAUGHS. IT ISN'T THE FLAME."
const TOO_SOON := "HE SLAPS THE SHUTTER SHUT. \"TOO SOON, APPRENTICE.\""
# THE DUEL'S LESSON (R16), the old build's (session_duel.cpp), once a game: the Thin Fellow's first
# draw-back holds the fight and asks for your guard, his blade turning on it holds it again and asks
# for the answer, and the answer landing says that's the whole of it.
const LESSON_HOLD := 180     # kDuelTeachHoldSteps: the fight held still while it asks
const LESSON_SHOW := 150     # kDuelTeachShowSteps: how long the last word stays up
const GUARD_HEAD := "GUARD"
const GUARD_BODY := "HE'S DRAWN BACK. HOLD THE RIGHT BUTTON. TAKE IT ON YOURS."
const SWING_HEAD := "NOW -- SWING"
const SWING_BODY := "HIS BLADE TURNED ON YOURS. HE'S OPEN. THE LEFT BUTTON."
const LEARNED_HEAD := "GUARD, THEN ANSWER"
const LEARNED_BODY := "THAT'S THE WHOLE OF IT. BLEED HIM AND THE EMBER TAKES HIM."
const OPEN_LINE := "HIS %s TURNED ON YOURS. HE'S OPEN."   # the old build's lesson plate (session_duel.cpp), which only had blades
const OPEN_WITH := ["HAND", "BLOW", "CUDGEL", "CUDGEL", "BLADE"]   # what turned, by brawl.hpp's Weapon
const EMBER_HELD := "GABRI'S EMBER, SHUTTERED"
## The glare off the ember: a burn round the edge of the frame and nothing over the middle, so the
## man it caught stays clear in it and you can see him go. Orange, not cream: it's fire in your eye,
## not a page turning white.
const GLARE := """shader_type canvas_item;
uniform float glare = 0.0;
void fragment() {
	vec2 d = (SCREEN_UV - vec2(0.5, 0.45)) * vec2(1.5, 1.0);
	float edge = smoothstep(0.42, 0.95, length(d));
	COLOR = vec4(1.0, 0.58, 0.22, glare * 0.72 * edge);
}
"""

const CLASSES := {"fists": 0, "improvised": 1, "blunt": 2, "evictor": 3, "edged": 4}   # brawl.hpp's Weapon
const BY := ["BARE HANDS", "WHAT CAME TO HAND", "THE CUDGEL", "THE CUDGEL", "STEEL"]   # the epitaph's weapon word
const HEALTH := 100          # the player's; the tavern has it as a bare number too
const STAND := 1.05          # how close a man comes before he plants his feet (inside his reach, not in your face)
const PACE := 2.3            # metres a second, closing
const INK := Color("0d0a08")
const PAPER := Color("eadfc4")
const BLOOD := Color("8f2a1e")
const WIND := Color("b9b08f")
const LINK := Color("e0a24a")   # the link meter, ember-coloured: it's the Flame's
## where a thing sits in the hand at rest, cocked back, across the body on guard, and through a swing
const HAND := Vector3(0.30, -0.27, -0.50)

var sim: Object
var map: SimMap              # the cell as the sim reads it, handed to `sim` too: who sees who is its
var rule := PackedInt32Array()
var under := PackedInt32Array()
var tile := 0.9
var reach := 1.125
var half_width := 0.45
var hp := HEALTH
var gifts: Gifts             # what you were born under and what your homeland does, once a day each
var _blood := false          # the Frandians' BLOOD UP: your next blow that lands lands twice
var _numbers := [40, 40, 40] # might, agility, vigor, as who stepped ashore had them: the pool's own
var hp_max := HEALTH
var wind := PackedInt32Array([160, 160, 0, 320])   # points, most, winded, the term a blow is powered by
var item := ""               # what's in the hand, by its id in the item raws; nothing is fists
var weapon := 0
var state := IDLE
var charge := 0
var recovery := 0
var recoil := 0
var broken := 0              # steps your guard is still broken for
var guarding := false
var down := false
var tick := 0
var swings := 0
var world_seed := 0
var foes: Array = []         # {i, node, ap, id, call, hp, hp_max, weapon, item, arm, pro, wakes, awake, dead, ...}
var lying: Array = []        # what's been dropped: {item, node}
var cell_name := ""          # the cell this fight is in
var fallen: Dictionary = {}  # cell -> {"down": {who: where they lie}, "left": [[item, where], ...]}: the put down stay down
var auto: Dictionary = {}    # the no-hands drive, while it's fighting: {hard, guard}
var where := ""              # the cell, as the epitaph names it
var craft: Craft             # what you've been taught and what's running off it (game/craft.gd)
var ember := 0               # Gabri's: 0 you haven't got it, 1 it's in your hand and shut, 2 it's been opened on him
var done: Dictionary = {}    # which of the two under the ward are settled: {"thin": true, "merle": true}
var trinkets: Array = []     # what's in your pockets that isn't a thing to hit with: ["ring_of_illusion"]
var spoken: Dictionary = {}  # and which have said their piece. It's said once
var lines: Dictionary = {}   # the Outfall's own words, out of content/raws/quests/dungeon_outfall.json
var tell := false            # print every blow
var dial := 0                # the difficulty dial, -100 to +100 (difficulty.hpp). 0 is the game as tuned
var said := ""               # the last line that went up on the glass
## A page that's read where the line goes is up (somebody talked to, something looked at): the
## line goes over it, up above where its words start, so nothing said is said under it.
var over_page := false:
	set(on):
		if on != over_page:
			over_page = on
			_place_line()
var keys_told := false       # the keys have been named the once, on the way ashore (game/hud.gd's plate)

var make: Callable           # the cell's way of making a held thing again from how it was made, or none
var crouched := false        # down on your haunches: under the ward a crouched step isn't heard (R15)
var unhook: Callable         # the cell's way of taking a body off its chain: unhook([x, y, z]) (F7's traps)
var folk: Dictionary = {}    # the cell's people who aren't out for you, by their place in its list, for if you go for them
var nemesis: Object          # game/nemesis.gd: the brawl's rules, the door, and who's put you down
var lethal := false          # the brawl's gone lethal: steel's out, somebody means to kill, or there's blood and harm meant
var intent := 0              # yours, brawl.hpp's Intent: you mean to subdue till your first hard swing says harm
var beaten_by: Dictionary = {}   # who put you down last and what it made them, if they had a name to rise on

var _player: CharacterBody3D
var _camera: Camera3D
var _way: Callable
var _items: Dictionary = {}
var _was := false
var _under0: PackedInt32Array   # the Outfall's clock at FAIR, before the dial's had it
var _hand: Node3D            # the thing in view
var _swing_t := -1.0
var _swing_hard := false
var _hurt := 0.0
var _hp_bar: ColorRect
var _wind_bar: ColorRect
var _link_bar: ColorRect     # the link meter: what's left to open craftings with
var _flash: ColorRect
var _line: Label
var _line_plate: Plate       # what the line sits on
var _line_layer: CanvasLayer # ...and what that's drawn on: over the read pages while one's up
var _bars: Control           # the corner: the bars and the lines over and under them
var _line_t := 0.0
var _bar_w := 240.0
var _cast_was := false
var _craft_line: Label       # what's in hand to cast, under the bars
var _wisp: OmniLight3D       # the light you're holding, if you are
var _wisp_t := 0.0
var _said_ms := 0            # when the line that's up went up (ticks), so a page can tell it's old
var _queue: Array = []       # lines waiting their turn on the glass: [text, seconds]
var _ember_line: Label
var _glare := 0.0            # the ember, opened
var _glare_rect: ColorRect   # and what it does to your eyes
var lesson := 0              # the duel's lesson: 0 not yet, 1 asking for the guard, 2 for the answer, 3 learned
var _lesson_hold := 0        # steps the fight's still held for the lesson
var _lesson_show := 0        # steps the last word's still up
var _swing_asked := false    # the answer's been asked for with the fight held, the once
var _plate: Plate
var _plate_head: Label
var _plate_body: Label
var _opened := false         # whether the long way of saying he's open has been said


## The fight for this cell, or null when the sim isn't built (SimBridge.why says what's wrong).
static func open(player: CharacterBody3D, camera: Camera3D, way: Callable, cell: String, title: String,
		who: Dictionary = {}) -> Steel:
	var s: Object = SimBridge.open()
	if s == null:
		return null
	var st := Steel.new()
	st.sim = s
	st.rule = s.call("rules")
	st.under = s.call("under_rules")
	st._under0 = st.under.duplicate()
	st.tile = st.rule[Rule.MM_PER_TILE] / 1000.0
	st.reach = st.rule[Rule.REACH] / 256.0 * st.rule[Rule.MM_PER_TILE] / 1000.0
	st.half_width = st.rule[Rule.HALF_WIDTH] / 256.0 * st.rule[Rule.MM_PER_TILE] / 1000.0
	# who stepped ashore, as the sim reads them: might, agility, vigor. Nobody in particular is 40s.
	st._numbers = [int(who.get("might", 40)), int(who.get("agility", 40)), int(who.get("vigor", 40))]
	st.wind = s.call("wind_reset", st._numbers[0], st._numbers[1], st._numbers[2])
	st.craft = Craft.new()
	st.craft.bind(s)
	st.world_seed = hash(cell) & 0x7fffffff
	st.cell_name = cell
	st.where = title.to_upper()
	st._player = player
	st._camera = camera
	st._way = way
	for file: String in ["items/items.json", "items/items_gear.json", "items/items_artifacts.json"]:
		var doc = JSON.parse_string(FileAccess.get_file_as_string(Talk.raws().path_join(file)))
		if doc is Dictionary:
			for it: Dictionary in doc.get("items", []):
				st._items[it["id"]] = it
	var outfall = JSON.parse_string(FileAccess.get_file_as_string(Talk.raws().path_join("quests/dungeon_outfall.json")))
	if outfall is Dictionary:
		st.lines = outfall
	return st


func _ready() -> void:
	layer = 6
	var serif := TalkPanel.face()
	_flash = ColorRect.new()
	_flash.color = Color(BLOOD, 0.0)
	_flash.set_anchors_preset(Control.PRESET_FULL_RECT)
	_flash.mouse_filter = Control.MOUSE_FILTER_IGNORE
	add_child(_flash)
	# the ember's glare: hard at the edges of your eye and thin in the middle, where he is
	_glare_rect = ColorRect.new()
	_glare_rect.set_anchors_preset(Control.PRESET_FULL_RECT)
	_glare_rect.mouse_filter = Control.MOUSE_FILTER_IGNORE
	var sh := Shader.new()
	sh.code = GLARE
	_glare_rect.material = ShaderMaterial.new()
	(_glare_rect.material as ShaderMaterial).shader = sh
	_glare_rect.visible = false
	add_child(_glare_rect)
	var bars := Control.new()
	_bars = bars
	bars.set_anchors_preset(Control.PRESET_BOTTOM_LEFT)
	bars.position = Vector2(44, -94)
	bars.mouse_filter = Control.MOUSE_FILTER_IGNORE
	add_child(bars)
	_hp_bar = _bar(bars, 0.0, BLOOD)
	_wind_bar = _bar(bars, 20.0, WIND)
	_link_bar = _bar(bars, 40.0, LINK)   # the link meter, once you know a crafting
	_craft_line = Label.new()
	_craft_line.add_theme_font_override("font", serif)
	_craft_line.add_theme_font_size_override("font_size", 17)
	_craft_line.add_theme_color_override("font_color", PAPER)
	_craft_line.add_theme_color_override("font_outline_color", INK)
	_craft_line.add_theme_constant_override("outline_size", 6)
	_craft_line.position = Vector2(-3, 56)
	_craft_line.visible = false
	bars.add_child(_craft_line)
	_ember_line = Label.new()
	_ember_line.add_theme_font_override("font", serif)
	_ember_line.add_theme_font_size_override("font_size", 17)
	_ember_line.add_theme_color_override("font_color", Color("f0c98a"))
	_ember_line.add_theme_color_override("font_outline_color", INK)
	_ember_line.add_theme_constant_override("outline_size", 6)
	_ember_line.position = Vector2(-3, -34)
	_ember_line.text = EMBER_HELD
	_ember_line.visible = false
	bars.add_child(_ember_line)
	# what the fight and the street say, on a plate at the foot of the glass, clear of the bars; its
	# own layer, so it can go over a page that's read when it has to (over_page)
	_line_layer = CanvasLayer.new()
	_line_layer.layer = layer
	add_child(_line_layer)
	_line_plate = Plate.new()
	_line_plate.visible = false
	_line_layer.add_child(_line_plate)
	_line = _line_plate.line(26, PAPER, false, true)
	_place_line()
	# the lesson, high up the middle of the glass
	_plate = Plate.new()
	_plate.most = 1100.0
	_plate.visible = false
	add_child(_plate)
	_plate.box.add_theme_constant_override("separation", 6)
	_plate_head = _plate.line(40, TalkPanel.AMBER, false, true)
	_plate_body = _plate.line(24, PAPER, false, true)
	_plate.pin(0.5, 0.2, Vector2.ZERO, Control.GROW_DIRECTION_BOTH, Control.GROW_DIRECTION_END)
	_show()


## The corner -- the bars, and the lines over and under them -- shown or put away. A read page's
## dark doesn't cover it, so it goes while one's up rather than show through.
func show_corner(on: bool) -> void:
	if _bars != null:
		_bars.visible = on


## Where the line goes: at the foot of the glass, the top of its words where they've always started
## (between the prompt and the quick bar), or, with a read page up, over it -- its foot just above
## where the page's words begin, so it's read first and never under it.
func _place_line() -> void:
	if _line_plate == null:
		return
	var glass := get_viewport().get_visible_rect().size if is_inside_tree() else Vector2(1920, 1080)
	_line_plate.most = maxf(400.0, glass.x - 660.0)
	_line_layer.layer = 12 if over_page else layer
	if over_page:
		_line_plate.pin(0.5, TalkPanel.WORDS_AT, Vector2(0, -18), Control.GROW_DIRECTION_BOTH, Control.GROW_DIRECTION_BEGIN)
	else:
		_line_plate.pin(0.5, 1.0, Vector2(0, -150 - Plate.PAD.y), Control.GROW_DIRECTION_BOTH, Control.GROW_DIRECTION_END)


func _bar(on: Control, y: float, colour: Color) -> ColorRect:
	var back := ColorRect.new()
	back.color = Color(INK, 0.78)
	back.position = Vector2(-3, y - 3)
	back.size = Vector2(_bar_w + 6, 16)
	on.add_child(back)
	var fill := ColorRect.new()
	fill.color = colour
	fill.position = Vector2(0, y)
	fill.size = Vector2(_bar_w, 10)
	on.add_child(fill)
	return fill


# ---------------------------------------------------------------- who's in it
## Somebody the cell says has it in for you. `rec` is their foe record out of the cell file, `arm`
## the thing in their hand (or null), `ap` their clips.
func add_foe(i: int, who: Node3D, ap: AnimationPlayer, called: String, rec: Dictionary, arm: Node3D,
		rest: String = "idle") -> void:
	var thing: Dictionary = _items.get(rec.get("weapon", ""), {})
	var kind := String(rec.get("kind", ""))
	if not kind.is_empty() and not KINDS.has(kind):
		push_warning("steel: the sim has no kind of foe called %s" % kind)
		kind = ""
	var most := int(rec.get("hp", under[BOSSES[kind][0]] if BOSSES.has(kind) else rule[Rule.HEALTH]))
	foes.append({"i": i, "node": who, "ap": ap, "id": foes.size() + 1, "call": called,
		"hp": most, "hp_max": most, "item": String(rec.get("weapon", "")),
		"weapon": int(CLASSES.get(thing.get("class", "fists"), 0)), "arm": arm,
		"pro": bool(rec.get("pro", false)), "wakes": float(rec.get("wakes", 9.0)),
		"awake": false, "dead": false, "timer": 0, "windup": 0, "stagger": 0, "guard": false,
		"guard_next": false, "hard": false, "roll": 0, "swings": 0, "clip": "", "held": 0,
		"route": PackedVector3Array(), "at": 0, "routed": -1000,
		# the Outfall's clock
		"kind": kind, "every": under[KINDS[kind]] if not kind.is_empty() else 0, "swing_in": 0, "notice": 0,
		"gives": String(rec.get("gives", "")),
		"sleeve": bool(rec.get("sleeve", false)), "rally": 0, "post": who.global_position, "post_yaw": who.rotation.y, "rest": rest, "telling": false,
		# THE ANSWER's window, and the two who talk first
		"open": 0, "boss": BOSSES.has(kind), "provoked": false,
		# somebody sat at a table has a spot he gets up to, clear of it: [x, z]
		"up": rec.get("up"), "rising": false,
		# one of the hung that isn't dead (F7): off his chain and at you once you're clear of the door
		"trap": rec.get("trap", {}), "sprung": not rec.has("trap"), "spring_in": -1,
		"pace": (tile * 60.0 / under[Under.STEP_EVERY]) if not kind.is_empty() else PACE})
	if arm != null and bool(rec.get("sleeve", false)):
		arm.visible = false   # up his sleeve until he turns on you
	if rec.has("trap"):
		who.visible = false   # he's the body on the chain till he isn't
		for body: StaticBody3D in who.find_children("*", "StaticBody3D", true, false):
			body.collision_layer = 0


## How many are up and after you.
func standing() -> int:
	var n := 0
	for f: Dictionary in foes:
		if f["awake"] and not f["dead"]:
			n += 1
	return n


func foe_of(i: int) -> Dictionary:
	for f: Dictionary in foes:
		if f["i"] == i:
			return f
	return {}


## What you carry out of one cell and into the next.
func carried() -> Dictionary:
	_note_fallen()
	if _hand != null and _hand.get_parent() != null:
		_hand.get_parent().remove_child(_hand)   # or it goes when the cell does
	return {"hp": hp, "item": item, "hand": _hand, "craft": craft, "fallen": fallen, "ember": ember, "done": done,
			"spoken": spoken, "trinkets": trinkets, "lesson": 3 if lesson >= 3 else 0, "keys": keys_told}


## What a save holds of the fight. The same as carried(), but nothing leaves your hand: the thing
## in it goes down as how it was made, and the shelf as what's on it.
func keep() -> Dictionary:
	_note_fallen()
	var made: Dictionary = _hand.get_meta("made", {}) if _hand != null else {}
	return {"hp": hp, "item": item, "held": made, "craft": craft.keep(), "fallen": fallen, "ember": ember,
			"done": done, "spoken": spoken, "trinkets": trinkets, "lesson": 3 if lesson >= 3 else 0, "keys": keys_told}


## Who's down in this cell and what's lying by them, kept for when you come back through.
func _note_fallen() -> void:
	var down := {}
	for f: Dictionary in foes:
		if f["dead"]:
			down[int(f["i"])] = (f["node"] as Node3D).global_transform
	var left: Array = []
	for l: Dictionary in lying:
		var n = l["node"]
		if n is Node3D and is_instance_valid(n):
			left.append([String(l["item"]), (n as Node3D).global_transform, (n as Node3D).get_meta("made", {})])
	if down.is_empty() and left.is_empty():
		fallen.erase(cell_name)
		return
	fallen[cell_name] = {"down": down, "left": left}


## Coming back into a cell: the ones you put down are where they fell, and what they dropped is
## where it was left. What you carried off isn't.
func _lay_fallen() -> void:
	var was: Dictionary = fallen.get(cell_name, {})
	var down: Dictionary = was.get("down", {})
	if down.is_empty() and was.get("left", []).is_empty():
		return
	var laid: Array = []
	for f: Dictionary in foes:
		if not down.has(int(f["i"])):
			continue
		f["dead"] = true
		f["awake"] = true
		var who: Node3D = f["node"]
		who.global_transform = down[int(f["i"])]
		if not f["sprung"]:   # one of the hung you put down: he stays off his chain
			f["sprung"] = true
			who.visible = true
			if unhook.is_valid():
				unhook.call(f["trap"].get("hook", []))
		var ap: AnimationPlayer = f["ap"]
		var clip := "die" if int(f["id"]) % 2 == 1 else "die_back"
		if ap == null and who.has_method("pose"):
			who.call("pose", clip)
		if ap != null and ap.has_animation(clip):
			f["clip"] = clip
			ap.speed_scale = 1.0
			ap.play(clip)
			ap.seek(ap.get_animation(clip).length, true)
		for body: StaticBody3D in who.find_children("*", "StaticBody3D", true, false):
			body.collision_layer = 0
		if f["arm"] != null:
			(f["arm"] as Node3D).visible = false
		laid.append(f)
	var placed: Array = []   # which of what was left a body's own arm has stood in for
	for l: Array in was.get("left", []):
		for f: Dictionary in laid:
			var arm: Node3D = f["arm"]
			if arm != null and String(f["item"]) == String(l[0]):
				arm.get_parent().remove_child(arm)
				get_parent().add_child(arm)
				arm.global_transform = l[1]
				arm.visible = true
				lying.append({"item": f["item"], "node": arm})
				f["arm"] = null
				placed.append(l)
				break
	for f: Dictionary in laid:
		var arm: Node3D = f["arm"]
		if arm != null:
			arm.queue_free()
			f["arm"] = null
	for l: Array in was.get("left", []):   # and the rest that was left where it lay
		if placed.has(l):
			continue
		var made: Dictionary = l[2] if l.size() > 2 and l[2] is Dictionary else {}
		var thing: Node3D = null
		if _is_trinket(String(l[0])):
			thing = _trinket(String(l[0]))
		elif not made.is_empty() and make.is_valid():
			thing = make.call(made)
		if thing == null:
			thing = _bundle(String(l[0]))
		get_parent().add_child(thing)
		thing.global_transform = l[1]
		lying.append({"item": String(l[0]), "node": thing})
	if not laid.is_empty():
		_tell("%d already down in here" % laid.size())


func carry_in(c: Dictionary) -> void:
	hp = int(c.get("hp", hp))
	lesson = 3 if int(c.get("lesson", 0)) >= 3 else 0   # learned is learned, a lesson half through starts over
	keys_told = bool(c.get("keys", keys_told))
	ember = int(c.get("ember", ember))
	if c.get("done") is Dictionary:
		done = c["done"]
	if c.get("spoken") is Dictionary:
		spoken = c["spoken"]
	if c.get("trinkets") is Array:
		trinkets = c["trinkets"]
	if c.get("fallen") is Dictionary:
		fallen = c["fallen"]
		_lay_fallen()
	if c.get("craft") is Craft:
		craft = c["craft"]
		wind = craft.bind(sim)   # what you were holding goes back over the sheet
	elif c.get("craft") is Dictionary:   # out of a save
		craft.take(c["craft"])
		wind = craft.bind(sim)
	var thing = c.get("hand")
	if thing is Node3D and is_instance_valid(thing):
		hold(String(c.get("item", "")), thing)


# ---------------------------------------------------------------- one step
## One sim step. `attack`, `guard` and `cast` are the buttons as they are held right now.
func step(attack: bool, guard: bool, moving: bool, sprinting: bool, cast: bool = false) -> void:
	tick += 1
	for f: Dictionary in foes:
		if f["awake"] and not f["dead"]:
			Sound.heat()   # somebody's still up: the fight's track doesn't go quiet on them
			break
	wind = sim.call("wind_step", 1 if moving else 0, 1 if sprinting else 0)
	if wind[2] == 1 and gifts != null and gifts.take("almighty"):
		# SECOND WIND: the pool whole again, and whatever you're holding back over it
		sim.call("wind_reset", _numbers[0], _numbers[1], _numbers[2])
		wind = craft.bind(sim)
	var let_go := craft.step()
	if not let_go.is_empty():
		wind = let_go   # a tuning ran out, and the pool's been cut back to the sheet
	if craft.mend != 0:
		if not down:
			hp = clampi(hp + craft.mend, craft.rule[Craft.Rule.FLOOR], hp_max)
		craft.mend = 0
	if cast and not _cast_was and not down:
		_cast()
	_cast_was = cast
	if recoil > 0:
		recoil -= 1
	if broken > 0:
		broken -= 1
	if state == CHARGING:
		if charge < rule[Rule.HARD_HOLD]:   # holding is free, and past the threshold nothing changes
			charge += 1
	elif state == RECOVERY:
		recovery -= 1
		if recovery <= 0:
			recovery = 0
			state = IDLE
	if not down:
		if attack and not _was:
			# a recoiling arm and a broken guard refuse the press the way recovery does: dropped, not kept
			if state == IDLE and recoil == 0 and broken == 0:
				state = CHARGING
				charge = 0
		elif _was and not attack:
			_swing()
		guarding = guard and state == IDLE and broken == 0 and recoil == 0
	_was = attack
	_teach()
	if _lesson_hold > 0:   # the lesson holds the fight still while it asks
		_lesson_hold -= 1
		_show()
		return
	_spring_traps()
	for f: Dictionary in foes:
		_step_foe(f)
	_show()


## The Thin Fellow, if he's up and the duel's on: {} otherwise.
func _duelling() -> Dictionary:
	for f: Dictionary in foes:
		if String(f["kind"]) == "thin" and f["awake"] and f["provoked"] and not f["dead"]:
			return f
	return {}


## THE DUEL'S LESSON, a step at a time (the old build's stepDuelFeel). Once a game.
func _teach() -> void:
	if _lesson_show > 0:
		_lesson_show -= 1
	if lesson >= 3:
		return
	var t := _duelling()
	if t.is_empty():
		_lesson_hold = 0   # he went down, or you ran: the lesson waits for the next time
		return
	match lesson:
		0:
			if t["telling"]:
				lesson = 1
				_lesson_hold = LESSON_HOLD
				_teach_says(GUARD_HEAD, GUARD_BODY)
		1:
			if guarding:
				_lesson_hold = 0   # the guard's up: let him swing
			if t["open"] > 0:
				lesson = 2
				_lesson_hold = 0 if _swing_asked else LESSON_HOLD
				_swing_asked = true
				_teach_says(SWING_HEAD, SWING_BODY)
			elif t["telling"]:
				_teach_says(GUARD_HEAD, GUARD_BODY)
		2:
			if t["open"] == 0 and t["stagger"] == 0:   # the window shut without the answer: it stands
				lesson = 1
				_lesson_hold = 0
				_teach_says(GUARD_HEAD, GUARD_BODY)


func _teach_says(head: String, body: String) -> void:
	if _plate_head != null:
		_plate_head.text = Front.cased(head)
		_plate_body.text = Front.cased(body)
		_plate.fit()
	_tell("the lesson: %s -- %s" % [head, body])


func _swing() -> void:
	if state != CHARGING:
		return   # a release with no charge behind it throws nothing
	if lesson == 2:
		_lesson_hold = 0   # a swing thrown lets the fight go on
	var hard := charge >= rule[Rule.HARD_HOLD]
	if hard and wind[2] == 1:
		state = IDLE   # nothing thrown, nothing to recover from
		charge = 0
		say("TOO WINDED TO SWING HARD.")
		return
	state = RECOVERY
	recovery = rule[Rule.HARD_RECOVERY] if hard else rule[Rule.RECOVERY]
	charge = 0
	swings += 1
	_swing_t = 0.0
	_swing_hard = hard
	if hard:
		Sound.play("WhooshHard")
	# the blow is powered by the wind it was thrown on: the term is read before the cost is paid
	var term := int(sim.call("wind_spend", rule[Rule.HARD_COST] if hard else rule[Rule.SWING_COST]))
	var roll := int(sim.call("draw", world_seed, tick, 0, swings))
	var f := _in_front()
	if f.is_empty():
		_tell("you swing%s at nothing" % (" hard" if hard else ""))
		if not hard:
			Sound.play("Whoosh")
		return
	var caught: bool = f["guard"] and f["stagger"] == 0 and f["windup"] == 0
	var was_winding: bool = f["windup"] > 0
	var r: PackedInt32Array = sim.call("strike", weapon, f["hp"], f["hp_max"], roll,
			int(sim.call("melee_bonus")), term, rule[Rule.HARD_CHARGE] if hard else rule[Rule.CHARGE],
			0 if caught else -1)
	var was_awake: bool = f["awake"] or f["rally"] > 0
	var anybody: bool = f.get("folk", false) and nemesis != null
	if anybody:
		nemesis.call("swung_at", f, hard)   # the door hears of it, and in a house he's in it now
	elif not f["awake"]:
		_wake(f)
	if r[0] == 0:
		_tell("you swing%s at %s and miss" % [" hard" if hard else "", f["call"]])
		Sound.play("GrazeLight", 0.35)
		if anybody:
			nemesis.call("struck", f, false, false, false)
		return
	# the dial on your own blow: same roll, same whiff, same crown, only what it's worth moves
	if r[5] == 0 and r[1] > 0 and dial != 0:
		r[1] = _dialled(2, r[1])
		r[2] = maxi(0, int(f["hp"]) - r[1])
		r[4] = 1 if r[2] <= 0 else 0
	# A STEADY DRAW on somebody who hadn't marked you, or the blood that's up: it lands twice over
	var twice := not was_awake and gifts != null and gifts.take("mercian")
	if not twice and _blood:
		_blood = false
		twice = true
	if twice:
		r[2] = maxi(0, int(f["hp"]) - 2 * (int(f["hp"]) - r[2]))
		r[1] *= 2
		if r[2] == 0:
			r[4] = 1
	if not String(f["kind"]).is_empty():
		var before := int(f["hp"])
		_land_under(f, r[2], hard, was_awake)
		landed.emit(f, before - int(f["hp"]), int(f["hp"]) <= 0)
		return
	f["hp"] = r[2]
	landed.emit(f, r[1], r[4] == 1)
	_tell("you hit %s%s for %d%s, he has %d of %d" % [f["call"], " hard" if hard else "", r[1],
			" on his guard" if r[6] == 1 else "", f["hp"], f["hp_max"]])
	Sound.blow()
	Sound.play("PunchHeavy" if r[4] == 1 else ("SwordClash" if r[6] == 1 else ("GrazeLight" if r[1] <= GRAZE else "PunchMedium")))
	if anybody:
		nemesis.call("struck", f, true, r[4] == 1, r[5] == 1)   # floored, killed, or what he does about it
		if r[4] == 1:
			return
	if r[4] == 1:
		_drop(f)
	elif r[6] == 1:
		if hard:   # a guard doesn't hold against that
			_knock(f, rule[Rule.BLOCK_STAGGER])
		else:
			recoil = rule[Rule.RECOIL]
			_pose(f, "block", 0.2, true, 24)
	elif hard or was_winding:
		_knock(f, rule[Rule.STAGGER])
	else:
		_pose(f, "hit_left" if swings % 2 == 0 else "hit_right", 0.0, true, 16)


## A hand blow that's landed on somebody under the ward: the sim's landOnFoe (dungeon.cpp), in its
## order. `after` is what strike() left him with.
func _land_under(f: Dictionary, after: int, hard: bool, was_awake: bool) -> void:
	var kind := String(f["kind"])
	var before := int(f["hp"])
	var most := int(f["hp_max"])
	after = clampi(after, 0, most)
	# THE ANSWER: his blow turned on your guard and he's open. It lands that many times over.
	var answered: bool = f["open"] > 0 and after < before
	if answered and lesson == 2 and String(f["kind"]) == "thin":
		lesson = 3
		_lesson_hold = 0
		_lesson_show = LESSON_SHOW
		_teach_says(LEARNED_HEAD, LEARNED_BODY)
	if answered:
		after = maxi(0, before - (((before - after) * under[Under.ANSWER_Q8] + 128) >> 8))
		f["open"] = 0
	# a blow he never saw coming, on a knife or a rat still on his post, lands twice
	if not was_awake and not f["boss"] and after < before:
		after = maxi(0, before - 2 * (before - after))
	# a hard blow that lands rocks him, and so does an answer, hard or not
	var staggers := (hard or answered) and after < before
	# not the Thin Fellow while he's set and has his blood: he takes it on the blade, and it half lands
	var held := false
	if kind == "thin" and not answered and f["stagger"] == 0 and after < before and not _breaks(before, most):
		staggers = false
		held = true
		@warning_ignore("integer_division")
		after = before - (before - after + 1) / 2
	var reel := 0
	if staggers:
		if kind == "thin":   # at half his blood or under it's his guard that goes: the ember's window
			reel = under[Under.GUARD_BROKEN] if _breaks(after if answered else before, most) else under[Under.ANSWER_REEL]
		else:
			reel = under[Under.STAGGER] if hard else under[Under.ANSWER_REEL]
	var line := ""
	if kind == "thin":
		var worn_before := _worn(before, most)
		after = maxi(after, 1)   # steel and fists wear him down and no further
		if after == 1:
			line = THIN_FLOORED
		elif not worn_before and _worn(after, most):
			line = THIN_WORN
		elif staggers and ember == 1 and reel == under[Under.GUARD_BROKEN]:
			line = THIN_BROKEN
		elif answered:
			line = THIN_ANSWERED
		elif held:
			line = THIN_HELD
	f["hp"] = after
	_tell("you hit %s%s for %d%s, he has %d of %d" % [f["call"], " hard" if hard else "", before - after,
			" in under his blade" if answered else (" on the blade" if held else ""), after, most])
	Sound.blow()
	if after <= 0:
		# a rat's a smaller thing to end than a man: no grave blow, and what it says about it
		if String(f["kind"]) == "rat":
			Sound.play("PunchMedium")
			Sound.play_at("RatSqueak", (f["node"] as Node3D).global_position, 0.8)
		else:
			Sound.play("HitGrave")
	elif held:
		Sound.play("SwordClash")
	elif answered or staggers:
		Sound.play("PunchHeavy")
	else:
		Sound.play("GrazeLight" if before - after <= GRAZE else "PunchMedium")
	if after <= 0:
		_drop(f)
		if f["boss"]:
			_settle(f)
		return
	if staggers:
		_knock(f, reel)
	elif held:
		_pose(f, "block", 0.2, true, 24)
	else:
		_pose(f, "hit_left" if swings % 2 == 0 else "hit_right", 0.0, not f["telling"], 12)
	if not line.is_empty():
		say(line)


## The last one up went down: what the fight was telling you goes with it. The lesson's last word
## and a line about how he's standing (he's open, his guard holds) were about a man who's on the
## floor now. Anything else that's up or waiting -- what he says going down, a find -- stays.
func _fight_done(down: Dictionary) -> void:
	if String(down.get("kind", "")) == "thin" or lesson >= 3:   # the lesson was him
		_lesson_show = 0
		if _plate != null:
			_plate.visible = false
	for f: Dictionary in foes:
		if f["awake"] and not f["dead"]:
			return
	_lesson_show = 0   # nobody left to answer: whatever the plate was teaching is done with
	if _plate != null:
		_plate.visible = false
	if _line_t > 0.0 and said in _fight_lines():
		_line_t = 0.001   # its time's up: the next frame takes it down, or puts up what's waiting


func _fight_lines() -> Array:
	var out := ["HE'S OPEN.", THIN_FLOORED, THIN_WORN, THIN_BROKEN, THIN_ANSWERED, THIN_HELD, "TOO WINDED TO SWING HARD."]
	for w: String in OPEN_WITH:
		out.append(OPEN_LINE % w)
	return out


## Worn: the ember will take him. And the point a guard breaks at. Both the sim's fractions.
func _worn(blood: int, most: int) -> bool:
	return blood * under[Under.WORN_DEN] <= most * under[Under.WORN_NUM]


func _breaks(blood: int, most: int) -> bool:
	return blood * under[Under.BREAKS_DEN] <= most * under[Under.BREAKS_NUM]


## One of the two is done with: the Thin Fellow marked and gone, Merle on his boards.
func _settle(f: Dictionary) -> void:
	var kind := String(f["kind"])
	done[kind] = true
	say_beats(String(lines.get(BOSSES[kind][2], "")))   # the way the old build read it: a sentence at a time
	_tell("%s is settled" % f["call"])
	settled.emit(kind, int(f["i"]))


func is_settled(who: String) -> bool:
	return done.has(who)


## The one of that kind in this cell, or {}.
func boss(kind: String) -> Dictionary:
	for f: Dictionary in foes:
		if String(f["kind"]) == kind:
			return f
	return {}


# ---------------------------------------------------------------- the ember
## Gabri's ember, put in your hand at the bars. False if you've had it already.
func give(what: String) -> bool:
	if _is_trinket(what):   # the ring, already on your hand when you walk in
		if trinkets.has(what):
			return false
		trinkets.append(what)
		_tell("the %s is on your hand" % what)
		return true
	if what != "ember" or ember != 0:
		return false
	ember = 1
	_tell("Gabri's ember is in your hand")
	return true


## Who the ember would be opened on if you went for it now: him, up, in front of you at arm's
## reach. Or {}.
func ember_on() -> Dictionary:
	if ember != 1 or down:
		return {}
	var f := _in_front()
	if f.is_empty() or String(f["kind"]) != "thin" or not f["provoked"]:
		return {}
	return f


## Whether it would catch: he's worn, or his guard is broken and he's bled to half (emberWouldCatch).
func ember_catches(f: Dictionary) -> bool:
	return ember == 1 and not f["dead"] and f["provoked"] and (_worn(f["hp"], f["hp_max"])
			or (f["stagger"] > 0 and _breaks(f["hp"], f["hp_max"])))


## The use key, with him in front of you. True if it caught.
func open_ember() -> bool:
	var f := ember_on()
	if f.is_empty():
		return false
	if not ember_catches(f):
		# TOO SOON. Fresh, he sees the shutter coming and knocks it to. It's still in your hand and
		# still lit, and the moment's his: his next swing comes now.
		f["swing_in"] = 0
		f["notice"] = 0       # whatever he was in the middle of saying
		f["telling"] = true   # so nothing poses him out of it
		_pose(f, "swing", maxf(0.0, _strike_at("swing") - 0.12), true, 20)
		say(TOO_SOON, 3.4)
		return false
	# THE FLAME CATCHES HIM. He sheds the skin and goes by the gap, marked. The only way it ends.
	ember = 2
	Sound.play("EmberOpen")
	f["hp"] = maxi(1, int(f["hp"]))
	f["stagger"] = 0
	f["open"] = 0
	_glare = 1.0
	_catch_light(f["node"])
	_drop(f)
	_settle(f)
	return true


## Where it caught him: a breath of the Flame's own light on his face, so the moment's lit on him
## and not only on the glass.
func _catch_light(who: Node3D) -> void:
	if who == null or _player == null or _player.get_parent() == null:
		return
	var burn := OmniLight3D.new()
	burn.light_color = Color(1.0, 0.70, 0.36)
	burn.omni_range = 3.4
	burn.omni_attenuation = 1.2
	burn.shadow_enabled = false
	burn.light_energy = 0.9   # a glow on him, not a lamp in his face: any more and the face goes white
	_player.get_parent().add_child(burn)
	var toward := _player.global_position - who.global_position
	toward.y = 0.0
	burn.global_position = who.global_position + toward.normalized() * 0.9 + Vector3(0, 1.3, 0)
	var tw := burn.create_tween()
	tw.tween_property(burn, "light_energy", 0.0, 0.9).set_trans(Tween.TRANS_QUAD).set_ease(Tween.EASE_OUT)
	tw.tween_callback(burn.queue_free)


# ---------------------------------------------------------------- the cast
## C: open the crafting in hand. The tavern's order (Tavern::playerCastEquipped): every refusal
## first and out loud, with nothing spent; then the wind, paid before the roll; then the roll.
func _cast() -> void:
	if state == CHARGING:   # a cast takes the arm back off the swing
		state = IDLE
		charge = 0
	var id := craft.held
	if id.is_empty():
		say(Craft.NONE_HELD)
		Sound.play("UiError")
		return
	var no := craft.why_not(id)
	if not no.is_empty():
		say(no)
		Sound.play("UiError")
		return
	var row := craft.row(id)
	var f := {}
	if row[Craft.Row.SHAPE] == Craft.Shape.TOUCH:
		f = _in_front()   # one way of picking a body, two verbs: the swing's
		if f.is_empty():
			say("NOBODY IN REACH TO LINK.")
			Sound.play("UiError")
			return
	var roll := int(sim.call("draw", world_seed, tick, 1000, craft.casts))
	# off the link meter, and nothing cools after it (F8): the wind's your legs' and your arm's
	var r: PackedInt32Array = sim.call("cast_link", craft.at(id), craft.level(), roll, craft.link)
	if r[0] == Craft.Cast.NO_WIND:
		say("NOT ENOUGH ON THE LINK. %s WANTS %d." % [craft.name_of(id).to_upper(), r[3] / 256])
		Sound.play("UiError")
		return
	if r[0] == Craft.Cast.CANT:
		say(Craft.NOT_HERE)
		Sound.play("UiError")
		return
	craft.link = r[2]
	craft.casts += 1
	var called := craft.name_of(id).to_upper()
	if r[0] == Craft.Cast.SLIPPED:
		say("THE LINK SLIPS.")
		Sound.play("CastFizzle")
		_tell("%s slipped on a chance of %d in 100" % [called, r[1]])
		return
	if craft.sheet != null:   # linkcraft's learned by links that open, never by a slip
		var rose := craft.sheet.use("linkcraft")
		if not rose.is_empty():
			say_after(rose)
		craft.meter()
	Sound.play("Whoosh")
	for k in row[Craft.Row.PARTS]:
		var p := craft.part(id, k)
		if p[Craft.Part.MODE] == Craft.Mode.HELD:
			wind = craft.lay(id, p)
		elif p[Craft.Part.MODE] == Craft.Mode.OVER_TIME and f.is_empty():
			craft.trickle(id, p)   # a mend on you, a dose at a time
		elif f.is_empty():   # a dose never takes a body under the floor, yours either
			hp = clampi(hp + p[Craft.Part.SIZE], craft.rule[Craft.Rule.FLOOR], hp_max)
		else:
			f["hp"] = clampi(int(f["hp"]) + p[Craft.Part.SIZE], craft.rule[Craft.Rule.FLOOR], int(f["hp_max"]))
			if not f["awake"]:
				_wake(f)
			if p[Craft.Part.SIZE] < 0:
				_pose(f, "hit_left" if craft.casts % 2 == 0 else "hit_right", 0.0, not f.get("telling", false), 12)
	if f.is_empty():
		say("%s HOLDS." % called)
	else:
		say("%s, ON %s." % [called, String(f["call"]).to_upper()])
		_tell("he has %d of %d" % [f["hp"], f["hp_max"]])
		if String(f["kind"]) == "thin" and int(f["hp"]) <= 1:
			say_after(THIN_LINK, 3.6)   # a link is the Source, and the Source never kills
	_tell("%s opened on a chance of %d in 100, %d left on the link" % [called, r[1], craft.points().x])


## Turn to the next crafting you know.
func turn_craft() -> void:
	if craft.known.size() < 2:
		return
	say("%s, TO HAND." % craft.name_of(craft.turn()).to_upper())


## How far the light you're holding throws, in metres. Nothing held, nothing.
func light_reach() -> float:
	if craft == null:
		return 0.0
	var lit := craft.light()
	return 2.5 + lit.x * 0.42 if lit.x > 0 else 0.0


## The light you're holding, hung at your shoulder: there while the hold is, gone when it isn't.
func _hold_wisp(delta: float) -> void:
	if craft == null:
		return
	var lit := craft.light()   # how bright (the sim's 0..31), and the steps it has left
	if lit.x <= 0:
		if _wisp != null:
			_wisp.queue_free()
			_wisp = null
		return
	if _wisp == null:
		_wisp = OmniLight3D.new()
		_wisp.light_color = Color(1.0, 0.84, 0.58)
		_wisp.shadow_enabled = true
		_wisp.shadow_bias = 0.08
		_wisp.light_energy = 0.0
		# what you see of it: a point no bigger than a barleycorn, and the haze round it
		var glow := StandardMaterial3D.new()
		glow.shading_mode = BaseMaterial3D.SHADING_MODE_UNSHADED
		glow.albedo_color = Color(1.0, 0.95, 0.82)
		var ball := SphereMesh.new()
		ball.radius = 0.006
		ball.height = 0.012
		ball.radial_segments = 10
		ball.rings = 5
		ball.material = glow
		var mote := MeshInstance3D.new()
		mote.mesh = ball
		mote.cast_shadow = GeometryInstance3D.SHADOW_CASTING_SETTING_OFF
		_wisp.add_child(mote)
		# the falloff's in the colour, not the alpha: it's added on, so black is nothing. Faded by
		# alpha, any room with a lamp or two in it drew the whole card as a lit square on the wall
		var fall := Gradient.new()
		fall.set_color(0, Color(0.55, 0.47, 0.33))
		fall.set_color(1, Color(0.0, 0.0, 0.0))
		fall.add_point(0.18, Color(0.30, 0.24, 0.15))
		fall.add_point(0.5, Color(0.07, 0.055, 0.035))
		var disc := GradientTexture2D.new()
		disc.gradient = fall
		disc.fill = GradientTexture2D.FILL_RADIAL
		disc.fill_from = Vector2(0.5, 0.5)
		disc.fill_to = Vector2(1.0, 0.5)
		disc.width = 64
		disc.height = 64
		var haze := StandardMaterial3D.new()
		haze.shading_mode = BaseMaterial3D.SHADING_MODE_UNSHADED
		haze.transparency = BaseMaterial3D.TRANSPARENCY_ALPHA
		haze.blend_mode = BaseMaterial3D.BLEND_MODE_ADD
		haze.billboard_mode = BaseMaterial3D.BILLBOARD_ENABLED
		haze.albedo_texture = disc
		haze.disable_receive_shadows = true
		var card := QuadMesh.new()
		card.size = Vector2(0.11, 0.11)
		card.material = haze
		var halo := MeshInstance3D.new()
		halo.mesh = card
		halo.cast_shadow = GeometryInstance3D.SHADOW_CASTING_SETTING_OFF
		_wisp.add_child(halo)
		_player.add_child(_wisp)
		_wisp_t = 0.0
	_wisp_t += delta
	_wisp.omni_range = light_reach()
	# up over a breath when it opens, down over the last few seconds of the hold
	var full := lit.x / 13.0
	var out := clampf(lit.y / (4.0 * craft.rule[Craft.Rule.STEPS]), 0.0, 1.0)
	_wisp.light_energy = full * minf(_wisp_t / 0.6, 1.0) * out * (1.0 + 0.035 * sin(_wisp_t * 9.1) * sin(_wisp_t * 2.3))
	_wisp.position = Vector3(0.40, 1.86 + 0.03 * sin(_wisp_t * 1.7), -0.52)


## The first body on the line you're looking down: within reach, inside a body's half-width of it.
func _in_front() -> Dictionary:
	var from := _player.global_position
	var dir := -_player.global_transform.basis.z
	dir.y = 0.0
	dir = dir.normalized()
	var best := {}
	var best_along := INF
	for f: Dictionary in foes:
		if f["dead"] or not f["sprung"] or int(f.get("floored", 0)) > 0:
			continue
		var to: Vector3 = (f["node"] as Node3D).global_position - from
		if absf(to.y) > 1.2:
			continue
		var along := to.x * dir.x + to.z * dir.z
		var across := absf(to.x * dir.z - to.z * dir.x)
		if along > 0.0 and along <= reach and across <= half_width and along < best_along:
			best = f
			best_along = along
	var anybody := -1   # and anybody at all: the old build's swing hit whoever was in front of it
	for i: int in folk:
		var who: Node3D = folk[i]["node"]
		if not foe_of(i).is_empty() or not is_instance_valid(who) or not who.is_visible_in_tree():
			continue
		var to: Vector3 = who.global_position - from
		if absf(to.y) > 1.2:
			continue
		var along := to.x * dir.x + to.z * dir.z
		var across := absf(to.x * dir.z - to.z * dir.x)
		if along > 0.0 and along <= reach and across <= half_width and along < best_along:
			anybody = i
			best_along = along
	if anybody >= 0:
		best = enlist(anybody)
	return best


# ---------------------------------------------------------------- anybody at all
## The cell's people who aren't out for you can still be gone for (game/nemesis.gd has the rules:
## who swings back, who runs, the door, the floor and the dead). What's here is the moving of them.
const FLOOR_STEPS := 360     # kStreetFloorSeconds: six seconds on the boards, then up at a quarter
const RUN_STEPS := 300       # somebody who breaks and runs keeps at it five seconds
const COWER_STEPS := 240     # and somebody who cowers keeps their hands up four
const BACK_STEPS := 90       # a step or two back from steel, a second and a half of it


## Somebody of the cell's, handed over in case you go for them. `pro` keeps a guard up like it's
## their trade (a bouncer, the Watch).
func add_folk(i: int, who: Node3D, ap: AnimationPlayer, called: String, tags: Dictionary, clip: String = "idle",
		pro: bool = false) -> void:
	folk[i] = {"node": who, "ap": ap, "call": called, "tags": tags, "clip": clip, "pro": pro}


## Whether the steel has one of them in hand -- in the fight, on the floor, dead, running, cowering
## or stood back -- so their own beat waits.
func busy(i: int) -> bool:
	var f := foe_of(i)
	if f.is_empty() or not f.get("folk", false):
		return false
	return f["awake"] or f["dead"] or int(f["floored"]) > 0 or int(f["away"]) > 0


## One of them made somebody the steel moves, the first time they're in anything. The same record
## a foe has, and they fight on the street's clock (_step_foe) once they're in it.
func enlist(i: int) -> Dictionary:
	var f := foe_of(i)
	if not f.is_empty() or not folk.has(i):
		return f
	var p: Dictionary = folk[i]
	add_foe(i, p["node"], p["ap"], String(p["call"]), {"wakes": -1.0, "pro": bool(p["pro"])}, null, String(p["clip"]))
	f = foes[foes.size() - 1]
	f["folk"] = true
	f["tags"] = p["tags"]
	f["floored"] = 0        # steps left on the boards
	f["away"] = 0           # steps left running, cowering or stood back
	f["away_to"] = Vector3.INF   # where to; nowhere is cowering where they stand
	f["fight_for"] = -1     # the step a street fight runs out on; -1 is till somebody's down
	f["intent"] = 1         # brawl.hpp's Intent: harm, once they've been hit
	f["layers"] = []
	return f


## In it: they come at you on the street's clock.
func fight(f: Dictionary, steps: int = -1) -> void:
	f["away"] = 0
	f["fight_for"] = tick + steps if steps > 0 else -1
	if f["awake"]:
		return
	f["awake"] = true
	f["provoked"] = true
	f["timer"] = int(f["id"]) % rule[Rule.NPC_OFFSET]   # so two don't swing as one
	Sound.blow()
	_tell("%s is onto you" % f["call"])


## Broke and ran: away from you, the way they're facing from you.
func run_from(f: Dictionary, steps: int = RUN_STEPS) -> void:
	var who: Node3D = f["node"]
	var off := who.global_position - _player.global_position
	off.y = 0.0
	if off.length() < 0.01:
		off = Vector3.RIGHT
	f["awake"] = false
	f["away"] = steps
	f["away_to"] = who.global_position + off.normalized() * 6.0
	f["pace"] = PACE * 1.3
	_tell("%s runs" % f["call"])


## Hands up where they stand.
func cower(f: Dictionary, steps: int = COWER_STEPS) -> void:
	f["awake"] = false
	f["away"] = steps
	f["away_to"] = Vector3.INF
	_pose(f, "block", 0.0, true, steps)
	_tell("%s cowers" % f["call"])


## A step or two back from steel: `to` is where, on their own level.
func stand_back(f: Dictionary, to: Vector3) -> void:
	f["away"] = BACK_STEPS
	f["away_to"] = to
	f["pace"] = PACE


## Down on the boards and not dead: up again at a quarter in FLOOR_STEPS, and done with it.
func floor_them(f: Dictionary) -> void:
	f["awake"] = false
	f["away"] = 0
	f["floored"] = FLOOR_STEPS
	f["windup"] = 0
	f["guard"] = false
	f["layers"] = []
	for body: StaticBody3D in (f["node"] as Node3D).find_children("*", "StaticBody3D", true, false):
		f["layers"].append([body, body.collision_layer])
		body.collision_layer = 0
	_pose(f, "die" if int(f["id"]) % 2 == 1 else "die_back", 0.0, true, FLOOR_STEPS)
	Sound.play_at("ThudHeavy", (f["node"] as Node3D).global_position, 0.8)
	_tell("%s is on the floor" % f["call"])
	_fight_done(f)


## Dead. The same as a foe going down, and they don't get up.
func kill(f: Dictionary) -> void:
	f["away"] = 0
	f["floored"] = 0
	_drop(f)


## Out of it: their own beat again.
func calm(f: Dictionary) -> void:
	f["awake"] = false
	f["away"] = 0
	f["fight_for"] = -1
	f["windup"] = 0
	f["stagger"] = 0
	f["guard"] = false
	f["held"] = 0
	_pose(f, String(f["rest"]), 0.0, true)
	if nemesis != null:
		nemesis.call("left", f)


## Laid where they died, coming back into the cell (game/nemesis.gd keeps where).
func lay_dead(i: int, at: Transform3D) -> void:
	var f := enlist(i)
	if f.is_empty():
		return
	f["dead"] = true
	var who: Node3D = f["node"]
	who.global_transform = at
	var clip := "die" if int(f["id"]) % 2 == 1 else "die_back"
	var ap: AnimationPlayer = f["ap"]
	if ap != null and ap.has_animation(clip):
		f["clip"] = clip
		ap.play(clip)
		ap.seek(ap.get_animation(clip).length, true)
	for body: StaticBody3D in who.find_children("*", "StaticBody3D", true, false):
		body.collision_layer = 0


## One step of one of them that the steel has in hand, if it isn't the fight itself: true if it
## was, and _step_foe's clock is left alone.
func _step_folk(f: Dictionary) -> bool:
	if int(f["floored"]) > 0:
		f["floored"] -= 1
		if f["floored"] == 0:   # up, at a quarter, and it's over for them (standUp)
			f["hp"] = maxi(1, int(f["hp_max"]) / 4)
			for l: Array in f["layers"]:
				if is_instance_valid(l[0]):
					(l[0] as StaticBody3D).collision_layer = l[1]
			f["layers"] = []
			f["held"] = 0
			calm(f)
		return true
	if int(f["away"]) > 0:
		f["away"] -= 1
		var to: Vector3 = f["away_to"]
		if to != Vector3.INF:
			_close(f, to, 0.0)
			if (f["node"] as Node3D).global_position.distance_to(Vector3(to.x, (f["node"] as Node3D).global_position.y, to.z)) < 0.2:
				f["away"] = mini(int(f["away"]), 1)
		if f["away"] == 0:
			f["pace"] = PACE
			calm(f)
		return true
	if not f["awake"]:
		return true
	if not down and int(f["fight_for"]) >= 0 and tick >= int(f["fight_for"]):
		calm(f)   # the street's fight clock ran out on him
		return true
	if lethal and tick % 10 == 0 and nemesis != null and bool(nemesis.call("routs", f)):
		run_from(f)
		if nemesis != null:
			nemesis.call("left", f)
		return true
	return false


# ---------------------------------------------------------------- them
## F7: the hung that aren't dead. Once you're far enough in from the door they came by, they
## come off their chains one after another and at you. Till then they're the bodies on the chains.
func _spring_traps() -> void:
	if down:
		return
	var next := 0
	for f: Dictionary in foes:
		if f["sprung"] or f["dead"]:
			continue
		if f["spring_in"] < 0:
			var trap: Dictionary = f["trap"]
			var door: Array = trap.get("door", [0.0, 0.0])
			var off := Vector2(_player.global_position.x - float(door[0]), _player.global_position.z - float(door[1]))
			if off.length() < float(trap.get("clear", 6.0)):
				return   # still in the doorway: nothing moves
			f["spring_in"] = next * int(trap.get("apart", 50))
			next += 1
		elif f["spring_in"] > 0:
			f["spring_in"] -= 1
		if f["spring_in"] == 0:
			_spring(f)


## One of them off his chain: the body leaves the hook, he drops to the floor under it, takes a
## beat to get his feet, and he's at you.
func _spring(f: Dictionary) -> void:
	f["sprung"] = true
	var who: Node3D = f["node"]
	var trap: Dictionary = f["trap"]
	if unhook.is_valid():
		unhook.call(trap.get("hook", []))
	var floor_at := who.global_position
	var hook: Array = trap.get("hook", [floor_at.x, floor_at.y + 1.0, floor_at.z])
	who.global_position = Vector3(floor_at.x, maxf(floor_at.y, float(hook[1]) - 1.9), floor_at.z)
	who.visible = true
	for body: StaticBody3D in who.find_children("*", "StaticBody3D", true, false):
		body.collision_layer = 2
	var fall := create_tween()
	fall.tween_property(who, "global_position", floor_at, 0.45).set_trans(Tween.TRANS_QUAD).set_ease(Tween.EASE_IN)
	_pose(f, "hit", 0.0, true, 40)
	Sound.play_at("ThudHeavy", floor_at)
	_wake(f, true)
	_tell("%s comes down off his chain" % f["call"])


func _step_foe(f: Dictionary) -> void:
	if not f["sprung"]:
		return
	if f["dead"]:
		return
	if not String(f["kind"]).is_empty():
		_step_under(f)
		return
	if f.get("folk", false) and _step_folk(f):
		return
	var who: Node3D = f["node"]
	var to := _player.global_position - who.global_position
	var rise := absf(to.y)
	to.y = 0.0
	var dist := to.length()
	if f["held"] > 0:
		f["held"] -= 1
	if not f["awake"]:
		if down or dist > f["wakes"] or rise > 2.0 or (tick + int(f["id"])) % 6 != 0 or not _sees(who):
			return
		_wake(f)
	if down:
		_pose(f, "guard")
		return
	if dist > 0.01:
		who.rotation.y = lerp_angle(who.rotation.y, atan2(to.x, to.z), 0.2)
	# knocked off his rhythm he neither closes nor swings nor guards, and his timer waits too
	if f["stagger"] > 0:
		f["stagger"] -= 1
		return
	var in_reach := dist <= reach and rise < 1.2
	if f["windup"] > 0:
		# the tell runs down and the swing is committed: step back and he swings at air
		f["windup"] -= 1
		if f["windup"] == 0:
			_lands(f, in_reach)
		return
	f["timer"] -= 1
	if f["timer"] <= 0:
		if in_reach:
			f["swings"] += 1
			f["roll"] = int(sim.call("draw", world_seed, tick, f["id"], f["swings"]))
			var s: PackedInt32Array = sim.call("npc_swing", f["roll"], 1 if f["pro"] else 0)
			f["hard"] = s[0] == 1
			f["guard_next"] = s[1] == 1
			f["windup"] = _dialled(3, s[2])
			f["guard"] = false
			# the clip is started far enough in that the blade comes round as the tell runs out
			var clip := "swing_hard" if f["hard"] else ("swing" if f["swings"] % 2 == 1 else "swing_back")
			_pose(f, clip, maxf(0.0, _strike_at(clip) - int(f["windup"]) / 60.0), true, int(f["windup"]) + 22)
			return
		f["timer"] = rule[Rule.NPC_RETRY]
	if dist > STAND:
		_close(f, _player.global_position, STAND)
	else:
		_pose(f, "block" if f["guard"] else "guard", 0.3 if f["guard"] else 0.0)


## One step of somebody on the Outfall's clock.
func _step_under(f: Dictionary) -> void:
	var who: Node3D = f["node"]
	var to := _player.global_position - who.global_position
	var rise := absf(to.y)
	to.y = 0.0
	var dist := to.length()
	if f["held"] > 0:
		f["held"] -= 1
	if not f["awake"]:
		if down:
			return
		if f["boss"]:
			# the two the case is about talk first. He's up once you've come near enough to be
			# spoken to and he can see you. Or once you've hit him, which is _wake's business
			if rise < 2.0 and dist <= under[Under.REACH_TILES] * tile and (tick + int(f["id"])) % 6 == 0 and _sees(who):
				_confront(f)
			return
		if f["rally"] > 0:   # he heard it, and he's on his way
			f["rally"] -= 1
			if f["rally"] == 0:
				_wake(f, false)
			return
		# SEEN in the half of the room he's facing, HEARD close whichever way he faces, or a
		# fight a few tiles off. Whichever it is, there has to be a clear line between you.
		var ahead := to.dot(Vector3(sin(who.rotation.y), 0.0, cos(who.rotation.y))) > 0.0
		var seen := ahead and dist <= under[Under.WAKE] * tile
		var heard := not crouched and dist <= under[Under.HEAR] * tile   # a crouched step makes no sound
		var rallied := String(f["kind"]) != "rat" and dist <= under[Under.RALLY] * tile and _fight_on()
		if rise >= 2.0 or not (seen or heard or rallied):
			return
		if (tick + int(f["id"])) % 6 != 0 or not _sees(who):
			return
		if seen or heard:
			_wake(f)
		else:   # he comes a beat behind whoever's already in it
			f["rally"] = under[Under.RALLY_DELAY] * (_coming() + 1)
			_tell("%s has heard it and comes in %d steps" % [f["call"], f["rally"]])
		return
	if f["rising"]:   # out of his chair and clear of the table, whatever else he's doing
		var up: Array = f["up"]
		var clear := Vector3(float(up[0]), who.global_position.y, float(up[1]))
		who.global_position = who.global_position.move_toward(clear, 0.04)
		f["rising"] = who.global_position.distance_to(clear) > 0.01
	if down:
		_pose(f, "guard")
		return
	if f["stagger"] > 0:
		f["stagger"] -= 1
		return
	if f["open"] > 0:
		# OPEN. His blow turned on your guard and he's off balance for the answer's window: no
		# step, and his next swing can't start winding till it's shut
		f["open"] -= 1
		if f["swing_in"] > under[Under.TELL] + 1:
			f["swing_in"] -= 1
		return
	if f["notice"] > 0:   # the beat he takes to turn and draw
		f["notice"] -= 1
		if dist > 0.01:
			who.rotation.y = lerp_angle(who.rotation.y, atan2(to.x, to.z), 0.14)
		_pose(f, "guard")
		return
	var post: Vector3 = f["post"]
	var chasing := rise < 2.0 and Vector2(post.x - _player.global_position.x,
			post.z - _player.global_position.z).length() <= (under[Under.LEASH] + 1) * tile
	if not chasing:
		# past his leash he loses you and walks back to where he was stood
		f["telling"] = false
		if Vector2(post.x - who.global_position.x, post.z - who.global_position.z).length() < 0.15:
			f["awake"] = false
			f["swing_in"] = 0
			if f["boss"]:   # and he's as he was before you came. It starts over
				f["provoked"] = false
				f["hp"] = f["hp_max"]
				f["open"] = 0
			if f["sleeve"] and f["arm"] != null:
				(f["arm"] as Node3D).visible = false
			who.rotation.y = f["post_yaw"]
			_pose(f, f["rest"], 0.0, true)
			_tell("%s is back on his post" % f["call"])
			return
		_close(f, post, 0.0)
		return
	if dist > 0.01:
		who.rotation.y = lerp_angle(who.rotation.y, atan2(to.x, to.z), 0.2)
	if dist <= reach and rise < 1.2:
		if f["swing_in"] > 0:
			f["swing_in"] -= 1
		if f["swing_in"] <= 0:
			f["swings"] += 1
			f["roll"] = int(sim.call("draw", world_seed, tick, f["id"], f["swings"]))
			f["hard"] = false
			f["guard_next"] = false
			f["swing_in"] = f["every"]
			f["telling"] = false
			_lands(f, true)
		elif f["swing_in"] <= under[Under.TELL] and not f["telling"]:
			# THE TELL: drawn back, and the blade comes round as the wind-up runs out
			f["telling"] = true
			var clip := "swing" if f["swings"] % 2 == 0 else "swing_back"
			_pose(f, clip, 0.0, true, int(f["swing_in"]) + 20)
			if f["ap"] != null:
				(f["ap"] as AnimationPlayer).speed_scale = _strike_at(clip) / (float(f["swing_in"]) / 60.0)
		elif not f["telling"]:
			_pose(f, "guard")
		return
	# out of reach he closes, and whatever wind-up he had he starts again
	f["swing_in"] = maxi(f["swing_in"], under[Under.WINDUP])
	if f["telling"]:
		f["telling"] = false
		f["held"] = 0
	if dist > STAND:
		_close(f, _player.global_position, STAND)


## Turn the difficulty dial. It argues what a landed blow is worth both ways and how long a
## man winds up before he swings, never whether a blow lands: the sim's dial, asked over the
## bridge (dial_scale). The Outfall's tell and wind-up are the dungeon's own curve for it.
func set_dial(to: int) -> void:
	dial = to
	if sim == null or _under0.is_empty():
		return
	under = _under0.duplicate()
	if dial != 0:
		under[Under.TELL] = int(sim.call("dial_scale", 4, 0, dial, 0))
		under[Under.WINDUP] = int(sim.call("dial_scale", 5, 0, dial, 0))


## What the dial makes of a number. The number itself at 0.
func _dialled(kind: int, amount: int, hard := false) -> int:
	if dial == 0 or sim == null:
		return amount
	return int(sim.call("dial_scale", kind, amount, dial, 1 if hard else 0))


## Where in a swing clip the blade is across the body, in seconds.
func _strike_at(clip: String) -> float:
	return {"swing": 0.42, "swing_back": 0.48, "swing_hard": 0.55}.get(clip, 0.4)


func _lands(f: Dictionary, in_reach: bool) -> void:
	f["timer"] = rule[Rule.NPC_INTERVAL]
	f["guard"] = f["guard_next"]
	var from := (f["node"] as Node3D).global_position + Vector3(0.0, 1.2, 0.0)
	if not in_reach:
		_tell("%s swings at air" % f["call"])
		Sound.play_at("Whoosh", from)
		return
	var caught := guarding and broken == 0
	# the roll was drawn when he started his wind-up and kept: the blow reads the same one
	var r: PackedInt32Array = sim.call("strike", f["weapon"], hp, hp_max, f["roll"], 0, rule[Rule.TERM_FULL],
			rule[Rule.HARD_CHARGE] if f["hard"] else rule[Rule.CHARGE], 0 if caught else -1)
	if r[0] != 0 and not caught and gifts != null and gifts.take("trojian"):
		# SHIELD DRILL: you were ready for that one. The same blow, on your guard
		caught = true
		r = sim.call("strike", f["weapon"], hp, hp_max, f["roll"], 0, rule[Rule.TERM_FULL],
				rule[Rule.HARD_CHARGE] if f["hard"] else rule[Rule.CHARGE], 0)
	if r[0] == 0:
		_tell("%s swings and misses" % f["call"])
		Sound.play_at("Whoosh", from)
		if caught:
			_open_up(f)   # he swung at a raised guard and missed
		return
	if r[5] == 0 and r[1] > 0 and dial != 0:
		# the dial, last: what the blow that got through is worth. A caught one walks to the hard guard's end
		r[1] = _dialled(1 if caught else 0, r[1], bool(f["hard"]))
		r[2] = maxi(0, hp - r[1])
	var was := hp
	hp = r[2]
	if hp <= 0 and gifts != null and gifts.take("offering_night"):
		hp = 1   # SPARED: on your last breath, but standing
	elif hp > 0 and hp * 2 < hp_max and was * 2 >= hp_max and gifts != null and gifts.take("frandian"):
		_blood = true
	Sound.blow()
	Sound.play("SwordClash" if caught else "ThudMedium")
	if caught:
		sim.call("wind_spend", rule[Rule.CATCH_COST])
		if f["hard"]:
			broken = rule[Rule.BLOCK_STAGGER]
			guarding = false
		elif hp > 0:
			_open_up(f)   # his blade met the guard and the guard held
	_hurt = 0.5 if caught else 1.0
	_tell("%s hits you%s for %d%s, you have %d of %d" % [f["call"], " hard" if f["hard"] else "", r[1],
			" on your guard" if caught else "", hp, hp_max])
	if hp <= 0:
		down = true
		state = IDLE
		charge = 0
		guarding = false
		auto = {}
		_tell("you are put down by %s" % f["call"])
		Sound.play("ThudHeavy")
		if f.get("folk", false) and nemesis != null:
			var said: Array = nemesis.call("put_down", f)   # he rises on it, and the plate says so
			fell.emit(String(said[0]), String(said[1]))
			return
		fell.emit("PUT DOWN IN %s." % where, "BY %s. BY %s." % [String(f["call"]).to_upper(), BY[f["weapon"]]])
	elif f.get("folk", false) and nemesis != null:
		nemesis.call("classify")   # your blood's in it now too


## THE ANSWER's window: over-reached, and open for it (the sim's openFoe). Not a rat, and not
## somebody off the street, who fights on the tavern's clock and has his own way of being caught.
func _open_up(f: Dictionary) -> void:
	var kind := String(f["kind"])
	if kind.is_empty() or kind == "rat" or f["dead"] or not f["awake"] or f["stagger"] > 0:
		return
	f["open"] = under[Under.ANSWER_OPEN]
	_pose(f, "hit_right", 0.0, true, under[Under.ANSWER_OPEN])
	if not (kind == "thin" and lesson < 3):   # the lesson's plate says it for him
		say("HE'S OPEN." if _opened else OPEN_LINE % OPEN_WITH[clampi(int(f["weapon"]), 0, 4)])
		_opened = true
	_tell("%s is open for %d steps" % [f["call"], f["open"]])


## One of the two who talk first says his piece, the once, and it starts.
func _confront(f: Dictionary) -> void:
	var kind := String(f["kind"])
	var first := not spoken.has(kind)
	if first:
		spoken[kind] = true
		var line := String(lines.get(BOSSES[kind][1], ""))
		if not line.is_empty():
			say(line, 5.0)
	_wake(f)
	if first:   # nobody pressed a key to start this, so he gives you the time it takes to say it
		f["notice"] = maxi(f["notice"], 150)


func _knock(f: Dictionary, steps: int) -> void:
	f["stagger"] = steps
	f["windup"] = 0
	f["hard"] = false
	f["guard"] = false
	f["timer"] = rule[Rule.NPC_INTERVAL]
	f["telling"] = false
	f["swing_in"] = maxi(f["swing_in"], under[Under.WINDUP])
	_pose(f, "hit", 0.0, true, steps)


## A fight is on: somebody under the ward is up, and you're still inside his leash.
func _fight_on() -> bool:
	for f: Dictionary in foes:
		if f["awake"] and not f["dead"] and not String(f["kind"]).is_empty():
			var post: Vector3 = f["post"]
			if Vector2(post.x - _player.global_position.x, post.z - _player.global_position.z).length() \
					<= (under[Under.LEASH] + 1) * tile:
				return true
	return false


## How many knives are already in it or on their way.
func _coming() -> int:
	var n := 0
	for f: Dictionary in foes:
		if String(f["kind"]) == "knife" and not f["dead"] and (f["awake"] or f["rally"] > 0):
			n += 1
	return n


func _wake(f: Dictionary, turning: bool = true) -> void:
	if f["awake"]:
		return
	f["awake"] = true
	if String(f["kind"]) == "rat":
		Sound.play_at("RatSqueak", (f["node"] as Node3D).global_position)
	else:
		Sound.blow()   # a man coming at you is a fight already, before anybody's landed one
	f["rally"] = 0
	f["provoked"] = true
	f["rising"] = f["up"] is Array
	f["timer"] = int(f["id"]) % rule[Rule.NPC_OFFSET]   # so two men don't swing as one
	if f["arm"] != null:
		(f["arm"] as Node3D).visible = true   # out of the sleeve
	_tell("%s is onto you" % f["call"])
	if not String(f["kind"]).is_empty():
		f["notice"] = under[Under.NOTICE] if turning else 0
		f["swing_in"] = under[Under.WINDUP]
		return   # under the ward the others come by the rally rule, in their own time
	var at: Vector3 = (f["node"] as Node3D).global_position
	for other: Dictionary in foes:   # and whoever's near enough to hear it
		if not other["awake"] and not other["dead"] and String(other["kind"]).is_empty() \
				and not other.get("folk", false) and (other["node"] as Node3D).global_position.distance_to(at) < 8.0:
			_wake(other)


## Whether he's got a line to you. The sim's, over the cell's own map, from his square to yours:
## not a ray through the cell's collision.
func _sees(who: Node3D) -> bool:
	var a := SimMap.square_at(map, who.global_position)
	var b := SimMap.square_at(map, _player.global_position)
	return int(sim.call("sight_line", a.x, a.y, a.z, b.x, b.y, b.z)) == 1


func _close(f: Dictionary, goal: Vector3, stop: float) -> void:
	var who: Node3D = f["node"]
	var to := goal - who.global_position
	to.y = 0.0
	var dist := to.length()
	if dist < 0.001:
		return
	var stride := float(f["pace"]) / 60.0
	var aim := to / dist
	var blind := PhysicsRayQueryParameters3D.create(who.global_position + Vector3(0, 1.0, 0), goal + Vector3(0, 1.0, 0), 1)
	blind.exclude = [_player.get_rid()]
	if dist > 2.5 and not _player.get_world_3d().direct_space_state.intersect_ray(blind).is_empty():
		# round the corner by the cell's own squares
		if tick - int(f["routed"]) > 30:
			f["route"] = _way.call(who.global_position, goal, int(f["id"]))
			f["at"] = 1
			f["routed"] = tick
		var line: PackedVector3Array = f["route"]
		while f["at"] < line.size() - 1 and Vector2(line[f["at"]].x - who.global_position.x,
				line[f["at"]].z - who.global_position.z).length() < 0.25:
			f["at"] += 1
		if f["at"] < line.size():
			var next := line[f["at"]] - who.global_position
			next.y = 0.0
			if next.length() > 0.01:
				aim = next.normalized()
				who.rotation.y = lerp_angle(who.rotation.y, atan2(aim.x, aim.z), 0.3)
	var go := aim * minf(stride, maxf(dist - stop, 0.0))
	for other: Dictionary in foes:   # shoulder room
		if is_same(other, f) or other["dead"]:
			continue
		var apart: Vector3 = who.global_position - (other["node"] as Node3D).global_position
		apart.y = 0.0
		if apart.length() < 0.75 and apart.length() > 0.001:
			go += apart.normalized() * stride * 0.8
	var p := who.global_position + go
	var q := PhysicsRayQueryParameters3D.create(p + Vector3(0, 0.7, 0), p - Vector3(0, 0.9, 0), 1)
	var hit := _player.get_world_3d().direct_space_state.intersect_ray(q)
	if hit.is_empty():
		return   # no floor that way
	var wall := PhysicsRayQueryParameters3D.create(who.global_position + Vector3(0, 0.9, 0),
			p + go.normalized() * 0.3 + Vector3(0, 0.9, 0), 1)
	if go.length() > 0.0001 and not _player.get_world_3d().direct_space_state.intersect_ray(wall).is_empty():
		return
	p.y = hit["position"].y
	who.global_position = p
	if stop <= 0.0:
		who.rotation.y = lerp_angle(who.rotation.y, atan2(aim.x, aim.z), 0.2)
	_pose(f, "guard_walk" if float(f["pace"]) < 3.0 else "jog")


func _drop(f: Dictionary) -> void:
	f["dead"] = true
	_fight_done(f)
	if String(f.get("kind", "")) != "rat":
		Sound.play_at("ThudHeavy", (f["node"] as Node3D).global_position, 0.8)
	f["windup"] = 0
	f["guard"] = false
	_pose(f, "die" if int(f["id"]) % 2 == 1 else "die_back", 0.0, true)
	var who: Node3D = f["node"]
	for body: StaticBody3D in who.find_children("*", "StaticBody3D", true, false):
		body.collision_layer = 0   # a body on the floor is stepped over
	_tell("%s is down" % f["call"])
	var arm: Node3D = f["arm"]
	if arm != null and not String(f["item"]).is_empty():
		# what he had lands by him, and it's yours if you want it
		var at := who.global_position + who.global_transform.basis.x.normalized() * 0.55 + Vector3(0, 0.04, 0)
		arm.get_parent().remove_child(arm)
		get_parent().add_child(arm)
		arm.global_transform = Transform3D(Basis(Vector3.UP, who.rotation.y + 1.1) * Basis(Vector3.RIGHT, PI * 0.5), at)
		lying.append({"item": f["item"], "node": arm})
		f["arm"] = null
	if not String(f["gives"]).is_empty():
		# and what was on his hand comes off it, the other side of him
		var small := _trinket(String(f["gives"]))
		get_parent().add_child(small)
		small.global_position = who.global_position - who.global_transform.basis.x.normalized() * 0.6 + Vector3(0, 0.02, 0)
		lying.append({"item": String(f["gives"]), "node": small})


func _is_trinket(what: String) -> bool:
	return String(_items.get(what, {}).get("slot", "")) == "trinket"


## Something small enough to lie on a floor and be missed. The kit has no ring: it's a band of warm
## metal and enough of a glow off it to be found by.
func _trinket(what: String) -> Node3D:
	var n := Node3D.new()
	n.name = what
	var band := TorusMesh.new()
	band.inner_radius = 0.018
	band.outer_radius = 0.03
	band.rings = 14
	band.ring_segments = 6
	var mi := MeshInstance3D.new()
	mi.mesh = band
	var gold := StandardMaterial3D.new()
	gold.albedo_color = Color(0.80, 0.56, 0.24)
	gold.metallic = 0.9
	gold.roughness = 0.32
	gold.emission_enabled = true
	gold.emission = Color(1.0, 0.62, 0.26)
	gold.emission_energy_multiplier = 0.9
	mi.material_override = gold
	mi.position.y = 0.008
	n.add_child(mi)
	var warm := OmniLight3D.new()
	warm.light_color = Color(1.0, 0.66, 0.34)
	warm.light_energy = 0.22
	warm.omni_range = 1.1
	warm.position.y = 0.12
	n.add_child(warm)
	return n


func _pose(f: Dictionary, clip: String, from: float = 0.0, force: bool = false, hold_for: int = 0) -> void:
	var ap: AnimationPlayer = f["ap"]
	if ap == null:   # a body with no clips does what it can with the name of one (game/rat.gd)
		if (f["node"] as Node3D).has_method("pose") and (force or f["clip"] != clip):
			f["clip"] = clip
			(f["node"] as Node3D).call("pose", clip)
		return
	if not ap.has_animation(clip):
		return
	if not force and (f["held"] > 0 or f["clip"] == clip):
		return
	f["clip"] = clip
	f["held"] = hold_for
	ap.speed_scale = 1.0
	ap.play(clip, 0.12)
	if from > 0.0:
		ap.seek(from, true)
	if clip == "guard_walk":
		ap.speed_scale = PACE / 1.46
	elif clip == "jog":
		ap.speed_scale = float(f["pace"]) / 3.35
	elif clip == "block":
		ap.speed_scale = 0.05   # hands up and held there


# ---------------------------------------------------------------- what's in your hand
## The thing lying nearest in front of you that you could pick up, as an index into `lying`, or -1.
func near() -> int:
	var from := _player.global_position
	var best := -1
	var best_d := 1.9
	for k in lying.size():
		var to: Vector3 = (lying[k]["node"] as Node3D).global_position - from
		var flat := Vector3(to.x, 0.0, to.z)
		if absf(to.y) > 1.0 or flat.length() > best_d:
			continue
		if not on_dot((lying[k]["node"] as Node3D).global_position + Vector3(0, 0.08, 0), 0.32):
			continue
		best = k
		best_d = flat.length()
	return best


## Whether `at` is on the dot in the middle of the glass: the line out of the eye passes within
## `give` metres of it, in front of you and inside arm's reach. E acts on what's on the dot and
## nothing else (G7), so nothing on the floor beside you is picked up by mistake.
func on_dot(at: Vector3, give: float) -> bool:
	var eye := _camera.global_position
	var dir := -_camera.global_transform.basis.z
	var along := (at - eye).dot(dir)
	if along < 0.1 or along > 3.0:
		return false
	return (eye + dir * along).distance_to(at) <= give


func name_of(k: int) -> String:
	return String(_items.get(lying[k]["item"], {}).get("name", lying[k]["item"])).capitalize()


## The body you're stood over and facing, as an index into foes, or -1. Rats aren't searched.
func body_near() -> int:
	var from := _player.global_position
	var best := -1
	var best_d := 1.7
	for k in foes.size():
		var f: Dictionary = foes[k]
		if not f["dead"] or String(f["kind"]) == "rat" or not is_instance_valid(f["node"]):
			continue
		var to: Vector3 = (f["node"] as Node3D).global_position - from
		var flat := Vector3(to.x, 0.0, to.z)
		if absf(to.y) > 1.2 or flat.length() > best_d:
			continue
		if not on_dot((f["node"] as Node3D).global_position + Vector3(0, 0.25, 0), 0.6):
			continue
		best = k
		best_d = flat.length()
	return best


## Pick it up. What you had, if anything, is left where this was -- unless `stow`, when it's gone
## into your pack and only the thing in view goes (the pack keeps the item: see game/trade.gd).
func take(k: int, stow: bool = false) -> void:
	var got: Dictionary = lying[k]
	Sound.play("ItemTake")
	var node: Node3D = got["node"]
	var left := node.global_transform
	lying.remove_at(k)
	if _is_trinket(String(got["item"])):
		# it goes on a finger, not in the hand you hit with: what you're holding stays held
		trinkets.append(String(got["item"]))
		node.queue_free()
		var thing: Dictionary = _items.get(got["item"], {})
		say(String(thing.get("name", got["item"])), 2.2)
		say_after(String(thing.get("desc", "")), 5.0)
		_tell("you take the %s" % got["item"])
		took.emit(String(got["item"]))
		return
	if _hand != null and stow:
		_hand.queue_free()
		_hand = null
	elif _hand != null:
		_hand.get_parent().remove_child(_hand)
		get_parent().add_child(_hand)
		_hand.global_transform = left
		lying.append({"item": item, "node": _hand})
		_hand = null
	_tell("you take the %s" % got["item"])
	hold(got["item"], node)


## Off the floor and into the pack: it's not held, so it's just gone from where it lay.
func pick_up(k: int) -> String:
	var got: Dictionary = lying[k]
	lying.remove_at(k)
	Sound.play("ItemTake")
	(got["node"] as Node3D).queue_free()
	_tell("you pack the %s" % got["item"])
	return String(got["item"])


## The thing in view, or null.
func held() -> Node3D:
	return _hand


## Empty the hand: what was in view goes back in the pack. Fists from here.
func put_away() -> void:
	if _hand != null:
		_hand.queue_free()
		_hand = null
	item = ""
	weapon = 0


## Down at your feet, where it can be picked up again. `node` is what it looks like: the thing that
## was in your hand, or null for a bundle (nothing in the pack has a look of its own yet).
func put_down(what: String, node: Node3D = null) -> void:
	if node == null:
		node = _bundle(what)
	if node == _hand:
		_hand = null
		item = ""
		weapon = 0
	if node.get_parent() != null:
		node.get_parent().remove_child(node)
	get_parent().add_child(node)
	var face := _camera.global_transform.basis.z
	var at := _player.global_position - Vector3(face.x, 0.0, face.z).normalized() * 0.6 + Vector3(0, 0.04, 0)
	if _is_trinket(what) or node.get_meta("bundle", false):
		node.global_transform = Transform3D(Basis(Vector3.UP, _player.rotation.y), at)
	else:
		node.global_transform = Transform3D(Basis(Vector3.UP, _player.rotation.y + 1.1) * Basis(Vector3.RIGHT, PI * 0.5), at)
	lying.append({"item": what, "node": node})
	Sound.play("ThudMedium")
	_tell("you put the %s down" % what)


## A tied bundle of sacking: what anything you put down looks like till the kit has a piece for it.
func _bundle(what: String) -> Node3D:
	var n := Node3D.new()
	n.name = what
	n.set_meta("bundle", true)
	var sack := CylinderMesh.new()
	sack.top_radius = 0.07
	sack.bottom_radius = 0.10
	sack.height = 0.16
	sack.radial_segments = 8
	var mi := MeshInstance3D.new()
	mi.mesh = sack
	var cloth := StandardMaterial3D.new()
	cloth.albedo_color = Color(0.42, 0.33, 0.22)
	cloth.roughness = 0.95
	mi.material_override = cloth
	mi.position.y = 0.08
	n.add_child(mi)
	var tie := TorusMesh.new()
	tie.inner_radius = 0.05
	tie.outer_radius = 0.065
	var knot := MeshInstance3D.new()
	knot.mesh = tie
	knot.material_override = cloth
	knot.position.y = 0.15
	n.add_child(knot)
	return n


func hold(what: String, node: Node3D) -> void:
	item = what
	weapon = int(CLASSES.get(_items.get(what, {}).get("class", "fists"), 0))
	_hand = node
	if node == null:
		return
	if node.get_parent() != null:
		node.get_parent().remove_child(node)
	_camera.add_child(node)
	for mi: MeshInstance3D in node.find_children("*", "MeshInstance3D", true, false):
		mi.cast_shadow = GeometryInstance3D.SHADOW_CASTING_SETTING_OFF
	_place_hand(0.0)


## The thing in view: at rest low on the right, drawn back while you hold the button, through and
## across on a swing, up across the body on guard, thrown wide when your arm recoils. With nobody
## up and after you it hangs at your side, point down, and most of it's under the glass.
func _place_hand(delta: float) -> void:
	if _hand == null:
		return
	var pos := HAND
	var tilt := Vector3(deg_to_rad(-12.0), deg_to_rad(8.0), deg_to_rad(-14.0))   # pitch, yaw, roll
	if _swing_t >= 0.0:
		_swing_t += delta
		var long := 0.42 if _swing_hard else 0.30
		var u := _swing_t / long
		if u >= 1.0:
			_swing_t = -1.0
		else:
			var through := sin(u * PI)
			var across := smoothstep(0.0, 0.55, u)
			pos += Vector3(lerpf(0.14, -0.46, across), 0.10 * through, -0.20 * through)
			tilt = Vector3(deg_to_rad(lerpf(-30.0, -78.0, through)), deg_to_rad(lerpf(-30.0, 64.0, across)),
					deg_to_rad(lerpf(-50.0, 40.0, across)))
	elif state == CHARGING:
		var back := float(charge) / float(rule[Rule.HARD_HOLD])
		pos += Vector3(0.10 * back, 0.10 * back, 0.14 * back)
		tilt += Vector3(deg_to_rad(26.0 * back), deg_to_rad(-22.0 * back), deg_to_rad(-30.0 * back))
	elif recoil > 0:
		pos += Vector3(0.16, 0.05, 0.10)
		tilt += Vector3(deg_to_rad(30.0), deg_to_rad(-30.0), deg_to_rad(-40.0))
	elif guarding:
		pos = Vector3(0.04, -0.20, -0.46)
		tilt = Vector3(deg_to_rad(4.0), deg_to_rad(10.0), deg_to_rad(74.0))
	elif broken > 0:
		pos += Vector3(0.10, -0.16, 0.06)
		tilt += Vector3(deg_to_rad(-30.0), 0.0, deg_to_rad(-30.0))
	elif standing() == 0:
		pos += Vector3(0.10, -0.22, 0.08)
		tilt = Vector3(deg_to_rad(-64.0), deg_to_rad(6.0), deg_to_rad(-8.0))
	var want := Transform3D(Basis.from_euler(Vector3(tilt.x, tilt.y, tilt.z)), pos)
	var k := 1.0 if delta <= 0.0 else minf(1.0, delta * (30.0 if _swing_t >= 0.0 else 14.0))
	_hand.transform = _hand.transform.interpolate_with(want, k)


# ---------------------------------------------------------------- the no-hands drive
## What the drive's hands and feet do this step: go at whoever's nearest, guard a tell if it was
## asked to, swing when he's in front, cast first if it was asked to and the link's cool.
## {attack, guard, cast, wish, yaw} -- wish is where to walk.
func drive() -> Dictionary:
	var out := {"attack": false, "guard": false, "cast": false, "ember": false, "wish": Vector3.ZERO,
			"yaw": _player.rotation.y, "pitch": -0.1}
	var mark := {}
	var mark_d := INF
	var fallen := 0
	for f: Dictionary in foes:
		if f["dead"]:
			fallen += 1
			continue
		if not f["sprung"]:
			continue
		var d: float = (f["node"] as Node3D).global_position.distance_to(_player.global_position)
		if d < mark_d:
			mark = f
			mark_d = d
	if not auto.has("fallen"):
		auto["fallen"] = fallen
	if mark.is_empty() or down or (auto.get("one", false) and fallen > int(auto["fallen"])):
		auto = {}
		return out
	var to: Vector3 = (mark["node"] as Node3D).global_position - _player.global_position
	# a man's looked at in the chest; something with no rig is down by your boots
	var chest := to + Vector3(0, 1.2 if mark["ap"] != null else 0.12, 0) - (_camera.global_position - _player.global_position)
	to.y = 0.0
	out["yaw"] = atan2(-to.x, -to.z)
	out["pitch"] = atan2(chest.y, maxf(to.length(), 0.4))
	if to.length() > reach * 0.93:
		out["wish"] = _toward((mark["node"] as Node3D).global_position, to)
		if to.length() > 4.0:   # and while he's a walk off, it looks where it's going
			var ahead: Vector3 = out["wish"]
			out["yaw"] = atan2(-ahead.x, -ahead.z)
			out["pitch"] = -0.06
	var facing := absf(angle_difference(_player.rotation.y, out["yaw"])) < 0.2
	if auto.get("still", false):   # walks up and keeps its hands down: what losing looks like
		return out
	if auto.get("soon", false) and not ember_on().is_empty():
		auto["soon"] = false   # asked to, it opens the ember the first chance it gets. Once: too soon
		out["ember"] = true
		return out
	if auto.get("ember", false) and to.length() <= reach and facing and ember_catches(mark):
		out["ember"] = true   # asked to, it opens the ember the moment it would catch
		return out
	if auto.get("guard", false) and (mark["windup"] > 0 or mark["telling"]) and state != CHARGING:
		out["guard"] = true
		return out
	if to.length() <= reach and facing:
		# asked to cast, the crafting in hand goes first whenever the link's cool
		if auto.get("cast", false) and state != CHARGING and not craft.held.is_empty() and craft.can_pay(craft.held):
			out["cast"] = not _cast_was
			return out
		if state == IDLE and recoil == 0 and broken == 0:
			out["attack"] = true
		elif state == CHARGING:
			# a man who's open gets the quick one: the window's short and it lands three times over
			out["attack"] = auto.get("hard", false) and charge < rule[Rule.HARD_HOLD] and mark["open"] == 0
	return out


## Which way the drive walks to get at him: straight at him when he's close, round the corners by
## the cell's own squares when he isn't.
func _toward(goal: Vector3, to: Vector3) -> Vector3:
	if to.length() < 3.0 or not _way.is_valid():
		return to.normalized()
	if tick - int(auto.get("routed", -1000)) > 45:
		auto["route"] = _way.call(_player.global_position, goal, 0)
		auto["routed"] = tick
		auto["at"] = 0
	var route: PackedVector3Array = auto.get("route", PackedVector3Array())
	var at := int(auto.get("at", 0))
	while at < route.size():
		var leg := route[at] - _player.global_position
		leg.y = 0.0
		if leg.length() > 0.5:
			auto["at"] = at
			return leg.normalized()
		at += 1
	return to.normalized()


# ---------------------------------------------------------------- on the glass
## `about` is whoever the line names, so their name comes back the way it's written once the
## shout is cased ("off Harl", not "off harl").
func say(text: String, hold: float = 2.6, about := "") -> void:
	said = text
	_said_ms = Time.get_ticks_msec()
	_line.text = Front.cased_about(text, about) if not about.is_empty() else Front.cased(text)
	_place_line()
	_line_plate.visible = true
	_line_t = hold
	_tell(text)


## A page just came up over the world: a line that was already up before it (said a while back,
## in the street or through the last door) comes down rather than sit on the new page, and what
## was waiting behind it goes too. A line said as the page opens stays, and goes over it.
func hush(older := 0.25) -> void:
	if _line_plate == null or not _line_plate.visible:
		return
	if (Time.get_ticks_msec() - _said_ms) * 0.001 < older:
		return
	_line_plate.visible = false
	_line_t = 0.0
	_queue.clear()


## The same, but it waits for whatever's up there to come down first.
func say_after(text: String, hold: float = 2.6) -> void:
	if _line_t > 0.0:
		_queue.append([text, hold])
	else:
		say(text, hold)


## A long one, a sentence at a time, each up for as long as it takes to read.
func say_beats(text: String) -> void:
	_queue.clear()
	var first := true
	for beat: String in text.split(". ", false):
		if not beat.ends_with(".") and not beat.ends_with("\""):
			beat += "."
		var hold := 1.5 + beat.length() / 26.0
		if first:
			say(beat, hold)
		else:
			_queue.append([beat, hold])
		first = false


## Lines that go up in a moment, one after the other: after the plate a door puts up has been read.
func say_later(texts: Array, wait: float) -> void:
	for t in texts:
		_queue.append([String(t), 1.9 + String(t).length() / 24.0])
	if _line_t <= 0.0:
		_line_t = wait


func _tell(text: String) -> void:
	if tell:
		print("steel: %d  %s" % [tick, text])


func _show() -> void:
	if _hp_bar == null:
		return
	if _plate != null:
		_plate.visible = (lesson in [1, 2] and not _duelling().is_empty()) or _lesson_show > 0
	_hp_bar.size.x = _bar_w * clampf(float(hp) / float(hp_max), 0.0, 1.0)
	_wind_bar.size.x = _bar_w * clampf(float(wind[0]) / float(maxi(wind[1], 1)), 0.0, 1.0)
	_wind_bar.color = WIND.darkened(0.45) if wind[2] == 1 else WIND
	if craft != null and _craft_line != null:
		_craft_line.visible = not craft.held.is_empty()
		if _craft_line.visible:
			_craft_line.text = craft.name_of(craft.held).to_upper()
			_craft_line.modulate.a = 1.0 if craft.can_pay(craft.held) else 0.55
	if craft != null and _link_bar != null:
		_link_bar.size.x = _bar_w * clampf(float(maxi(craft.link, 0)) / float(maxi(craft.link_most, 1)), 0.0, 1.0)
		_link_bar.get_parent().get_child(_link_bar.get_index() - 1).visible = not craft.known.is_empty()
		_link_bar.visible = not craft.known.is_empty()
	if _ember_line != null:
		_ember_line.visible = ember == 1


func _process(delta: float) -> void:
	_place_hand(delta)
	_hold_wisp(delta)
	if _hurt > 0.0:
		_hurt = maxf(0.0, _hurt - delta * 2.2)
	if _glare > 0.0:
		_glare = maxf(0.0, _glare - delta * 1.6)
	if _flash != null:
		_flash.color = Color(BLOOD, 0.34 * _hurt) if _glare <= 0.0 else Color(BLOOD, 0.0)
	if _glare_rect != null:
		# the ember opened is the Flame's own light: a breath of it round the edges, and him in the
		# middle of it, lit
		_glare_rect.visible = _glare > 0.0
		if _glare_rect.visible:
			(_glare_rect.material as ShaderMaterial).set_shader_parameter("glare", _glare * _glare)
	if _line_t > 0.0:
		_line_t -= delta
		if _line_t <= 0.0:
			if _queue.is_empty():
				_line_plate.visible = false
			else:
				var next: Array = _queue.pop_front()
				say(next[0], next[1])
