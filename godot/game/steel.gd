class_name Steel
extends CanvasLayer
## A fight: you, whoever in the cell has it in for you, the two bars, and what's in your hand.
##
## WHAT a blow does is the sim's: strike(), what a guard keeps of it, what an NPC's swing roll says
## about that swing, the wind pool, and every step count the rhythm runs on come over the bridge
## (native/godot/granadad_gdext.cpp), the same rules the tavern fights on. WHEN is this file's: it has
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
## No sim built, no fight: Steel.open() hands back null and everybody just stands there.

signal fell(top: String, bottom: String)

## what rules() hands back, in its order (granadad_gdext.cpp). Add at the END, there and here.
enum Rule { STEPS, HARD_HOLD, RECOVERY, CHARGE, HARD_CHARGE, TERM_FULL, HARD_RECOVERY, SWING_COST,
	HARD_COST, CATCH_COST, REACH, HALF_WIDTH, NPC_INTERVAL, NPC_OFFSET, NPC_RETRY, STAGGER, RECOIL,
	BLOCK_STAGGER, DEATH_HOLD, HEALTH, BOUNCER_HEALTH, BLOODIED_NUM, BLOODIED_DEN, MM_PER_TILE }
## and under_rules(), the Outfall's clock
enum Under { WAKE, HEAR, RALLY, RALLY_DELAY, LEASH, STEP_EVERY, NOTICE, WINDUP, TELL, STAGGER, KNIFE, RAT,
	MERLE, THIN }
enum { IDLE, CHARGING, RECOVERY }
const KINDS := {"knife": Under.KNIFE, "rat": Under.RAT, "merle": Under.MERLE, "thin": Under.THIN}

const CLASSES := {"fists": 0, "improvised": 1, "blunt": 2, "evictor": 3, "edged": 4}   # brawl.hpp's Weapon
const BY := ["BARE HANDS", "WHAT CAME TO HAND", "THE CUDGEL", "THE CUDGEL", "STEEL"]   # the epitaph's weapon word
const HEALTH := 100          # the player's; the tavern has it as a bare number too
const STAND := 1.05          # how close a man comes before he plants his feet (inside his reach, not in your face)
const PACE := 2.3            # metres a second, closing
const INK := Color("0d0a08")
const PAPER := Color("eadfc4")
const BLOOD := Color("8f2a1e")
const WIND := Color("b9b08f")
## where a thing sits in the hand at rest, cocked back, across the body on guard, and through a swing
const HAND := Vector3(0.30, -0.27, -0.50)

var sim: Object
var rule := PackedInt32Array()
var under := PackedInt32Array()
var tile := 0.9
var reach := 1.125
var half_width := 0.45
var hp := HEALTH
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
var tell := false            # print every blow
var said := ""               # the last line that went up on the glass

var _player: CharacterBody3D
var _camera: Camera3D
var _way: Callable
var _items: Dictionary = {}
var _was := false
var _hand: Node3D            # the thing in view
var _swing_t := -1.0
var _swing_hard := false
var _hurt := 0.0
var _hp_bar: ColorRect
var _wind_bar: ColorRect
var _flash: ColorRect
var _line: Label
var _line_t := 0.0
var _bar_w := 240.0
var _cast_was := false
var _craft_line: Label       # what's in hand to cast, under the bars
var _wisp: OmniLight3D       # the light you're holding, if you are
var _wisp_t := 0.0


## The fight for this cell, or null when the sim isn't built (SimBridge.why says what's wrong).
static func open(player: CharacterBody3D, camera: Camera3D, way: Callable, cell: String, title: String) -> Steel:
	var s: Object = SimBridge.open()
	if s == null:
		return null
	var st := Steel.new()
	st.sim = s
	st.rule = s.call("rules")
	st.under = s.call("under_rules")
	st.tile = st.rule[Rule.MM_PER_TILE] / 1000.0
	st.reach = st.rule[Rule.REACH] / 256.0 * st.rule[Rule.MM_PER_TILE] / 1000.0
	st.half_width = st.rule[Rule.HALF_WIDTH] / 256.0 * st.rule[Rule.MM_PER_TILE] / 1000.0
	st.wind = s.call("wind_reset", 40, 40, 40)   # nobody has a sheet yet: everybody's the base one
	st.craft = Craft.new()
	st.craft.bind(s)
	st.world_seed = hash(cell) & 0x7fffffff
	st.cell_name = cell
	st.where = title.to_upper()
	st._player = player
	st._camera = camera
	st._way = way
	var text := FileAccess.get_file_as_string(Talk.raws().path_join("items/items.json"))
	var doc = JSON.parse_string(text)
	if doc is Dictionary:
		for it: Dictionary in doc.get("items", []):
			st._items[it["id"]] = it
	return st


func _ready() -> void:
	layer = 6
	var serif := TalkPanel.face()
	_flash = ColorRect.new()
	_flash.color = Color(BLOOD, 0.0)
	_flash.set_anchors_preset(Control.PRESET_FULL_RECT)
	_flash.mouse_filter = Control.MOUSE_FILTER_IGNORE
	add_child(_flash)
	var bars := Control.new()
	bars.set_anchors_preset(Control.PRESET_BOTTOM_LEFT)
	bars.position = Vector2(44, -74)
	bars.mouse_filter = Control.MOUSE_FILTER_IGNORE
	add_child(bars)
	_hp_bar = _bar(bars, 0.0, BLOOD)
	_wind_bar = _bar(bars, 20.0, WIND)
	_craft_line = Label.new()
	_craft_line.add_theme_font_override("font", serif)
	_craft_line.add_theme_font_size_override("font_size", 17)
	_craft_line.add_theme_color_override("font_color", PAPER)
	_craft_line.add_theme_color_override("font_outline_color", INK)
	_craft_line.add_theme_constant_override("outline_size", 6)
	_craft_line.position = Vector2(-3, 36)
	_craft_line.visible = false
	bars.add_child(_craft_line)
	_line = Label.new()
	_line.add_theme_font_override("font", serif)
	_line.add_theme_font_size_override("font_size", 26)
	_line.add_theme_color_override("font_color", PAPER)
	_line.add_theme_color_override("font_outline_color", INK)
	_line.add_theme_constant_override("outline_size", 10)
	_line.horizontal_alignment = HORIZONTAL_ALIGNMENT_CENTER
	_line.anchor_left = 0.0
	_line.anchor_right = 1.0
	_line.anchor_top = 1.0
	_line.anchor_bottom = 1.0
	_line.offset_top = -150
	_line.offset_bottom = -110
	_line.visible = false
	add_child(_line)
	_show()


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
	var most := int(rec.get("hp", rule[Rule.HEALTH]))
	var kind := String(rec.get("kind", ""))
	if not kind.is_empty() and not KINDS.has(kind):
		push_warning("steel: the sim has no kind of foe called %s" % kind)
		kind = ""
	foes.append({"i": i, "node": who, "ap": ap, "id": foes.size() + 1, "call": called,
		"hp": most, "hp_max": most, "item": String(rec.get("weapon", "")),
		"weapon": int(CLASSES.get(thing.get("class", "fists"), 0)), "arm": arm,
		"pro": bool(rec.get("pro", false)), "wakes": float(rec.get("wakes", 9.0)),
		"awake": false, "dead": false, "timer": 0, "windup": 0, "stagger": 0, "guard": false,
		"guard_next": false, "hard": false, "roll": 0, "swings": 0, "clip": "", "held": 0,
		"route": PackedVector3Array(), "at": 0, "routed": -1000,
		# the Outfall's clock
		"kind": kind, "every": under[KINDS[kind]] if not kind.is_empty() else 0, "swing_in": 0, "notice": 0,
		"sleeve": bool(rec.get("sleeve", false)), "rally": 0, "post": who.global_position, "post_yaw": who.rotation.y, "rest": rest, "telling": false,
		"pace": (tile * 60.0 / under[Under.STEP_EVERY]) if not kind.is_empty() else PACE})
	if arm != null and bool(rec.get("sleeve", false)):
		arm.visible = false   # up his sleeve until he turns on you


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
	return {"hp": hp, "item": item, "hand": _hand, "craft": craft, "fallen": fallen}


## Who's down in this cell and what's lying by them, kept for when you come back through.
func _note_fallen() -> void:
	var down := {}
	for f: Dictionary in foes:
		if f["dead"]:
			down[int(f["i"])] = (f["node"] as Node3D).global_transform
	if down.is_empty():
		return
	var left: Array = []
	for l: Dictionary in lying:
		var n = l["node"]
		if n is Node3D and is_instance_valid(n):
			left.append([String(l["item"]), (n as Node3D).global_transform])
	fallen[cell_name] = {"down": down, "left": left}


## Coming back into a cell: the ones you put down are where they fell, and what they dropped is
## where it was left. What you carried off isn't.
func _lay_fallen() -> void:
	var was: Dictionary = fallen.get(cell_name, {})
	var down: Dictionary = was.get("down", {})
	if down.is_empty():
		return
	var laid: Array = []
	for f: Dictionary in foes:
		if not down.has(int(f["i"])):
			continue
		f["dead"] = true
		f["awake"] = true
		var who: Node3D = f["node"]
		who.global_transform = down[int(f["i"])]
		var ap: AnimationPlayer = f["ap"]
		var clip := "die" if int(f["id"]) % 2 == 1 else "die_back"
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
				break
	for f: Dictionary in laid:
		var arm: Node3D = f["arm"]
		if arm != null:
			arm.queue_free()
			f["arm"] = null
	_tell("%d already down in here" % laid.size())


func carry_in(c: Dictionary) -> void:
	hp = int(c.get("hp", hp))
	if c.get("fallen") is Dictionary:
		fallen = c["fallen"]
		_lay_fallen()
	if c.get("craft") is Craft:
		craft = c["craft"]
		wind = craft.bind(sim)   # what you were holding goes back over the sheet
	var thing = c.get("hand")
	if thing is Node3D and is_instance_valid(thing):
		hold(String(c.get("item", "")), thing)


# ---------------------------------------------------------------- one step
## One sim step. `attack`, `guard` and `cast` are the buttons as they are held right now.
func step(attack: bool, guard: bool, moving: bool, sprinting: bool, cast: bool = false) -> void:
	tick += 1
	wind = sim.call("wind_step", 1 if moving else 0, 1 if sprinting else 0)
	var let_go := craft.step()
	if not let_go.is_empty():
		wind = let_go   # a tuning ran out, and the pool's been cut back to the sheet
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
	for f: Dictionary in foes:
		_step_foe(f)
	_show()


func _swing() -> void:
	if state != CHARGING:
		return   # a release with no charge behind it throws nothing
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
	# the blow is powered by the wind it was thrown on: the term is read before the cost is paid
	var term := int(sim.call("wind_spend", rule[Rule.HARD_COST] if hard else rule[Rule.SWING_COST]))
	var roll := int(sim.call("draw", world_seed, tick, 0, swings))
	var f := _in_front()
	if f.is_empty():
		_tell("you swing%s at nothing" % (" hard" if hard else ""))
		return
	var caught: bool = f["guard"] and f["stagger"] == 0 and f["windup"] == 0
	var was_winding: bool = f["windup"] > 0
	var r: PackedInt32Array = sim.call("strike", weapon, f["hp"], f["hp_max"], roll,
			int(sim.call("melee_bonus")), term, rule[Rule.HARD_CHARGE] if hard else rule[Rule.CHARGE],
			0 if caught else -1)
	if not f["awake"]:
		_wake(f)
	if r[0] == 0:
		_tell("you swing%s at %s and miss" % [" hard" if hard else "", f["call"]])
		return
	f["hp"] = r[2]
	_tell("you hit %s%s for %d%s, he has %d of %d" % [f["call"], " hard" if hard else "", r[1],
			" on his guard" if r[6] == 1 else "", f["hp"], f["hp_max"]])
	if r[4] == 1:
		_drop(f)
	elif r[6] == 1:
		if hard:   # a guard doesn't hold against that
			_knock(f, rule[Rule.BLOCK_STAGGER])
		else:
			recoil = rule[Rule.RECOIL]
			_pose(f, "block", 0.2, true, 24)
	elif not String(f["kind"]).is_empty():
		if hard:   # under the ward only a hard blow rocks a man
			_knock(f, under[Under.STAGGER])
		else:
			_pose(f, "hit_left" if swings % 2 == 0 else "hit_right", 0.0, not f["telling"], 12)
	elif hard or was_winding:
		_knock(f, rule[Rule.STAGGER])
	else:
		_pose(f, "hit_left" if swings % 2 == 0 else "hit_right", 0.0, true, 16)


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
		return
	if craft.cooling() > 0:
		say("THE LINK IS STILL COOLING. %s." % Craft.span(craft.cooling_ticks()))
		return
	var no := craft.why_not(id)
	if not no.is_empty():
		say(no)
		return
	var row := craft.row(id)
	var f := {}
	if row[Craft.Row.SHAPE] == Craft.Shape.TOUCH:
		f = _in_front()   # one way of picking a body, two verbs: the swing's
		if f.is_empty():
			say("NOBODY IN REACH TO LINK.")
			return
	var roll := int(sim.call("draw", world_seed, tick, 1000, craft.casts))
	var r: PackedInt32Array = sim.call("cast", craft.at(id), Craft.LINKCRAFT, roll)
	wind = r.slice(3)
	if r[0] == Craft.Cast.NO_WIND:
		say("NO WIND LEFT TO HOLD THE LINK.")
		return
	if r[0] == Craft.Cast.CANT:
		say(Craft.NOT_HERE)
		return
	craft.casts += 1
	craft.cool_for(r[2])
	var called := craft.name_of(id).to_upper()
	if r[0] == Craft.Cast.SLIPPED:
		say("THE LINK SLIPS.")
		_tell("%s slipped on a chance of %d in 100" % [called, r[1]])
		return
	for k in row[Craft.Row.PARTS]:
		var p := craft.part(id, k)
		if p[Craft.Part.MODE] == Craft.Mode.HELD:
			wind = craft.lay(id, p)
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
	_tell("%s opened on a chance of %d in 100, the link cools in %d" % [called, r[1], r[2]])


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
		var fall := Gradient.new()
		fall.set_color(0, Color(1.0, 0.86, 0.60, 0.55))
		fall.set_color(1, Color(1.0, 0.80, 0.50, 0.0))
		fall.add_point(0.35, Color(1.0, 0.82, 0.54, 0.12))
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
		if f["dead"]:
			continue
		var to: Vector3 = (f["node"] as Node3D).global_position - from
		if absf(to.y) > 1.2:
			continue
		var along := to.x * dir.x + to.z * dir.z
		var across := absf(to.x * dir.z - to.z * dir.x)
		if along > 0.0 and along <= reach and across <= half_width and along < best_along:
			best = f
			best_along = along
	return best


# ---------------------------------------------------------------- them
func _step_foe(f: Dictionary) -> void:
	if f["dead"]:
		return
	if not String(f["kind"]).is_empty():
		_step_under(f)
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
			f["windup"] = s[2]
			f["guard"] = false
			# the clip is started far enough in that the blade comes round as the tell runs out
			var clip := "swing_hard" if f["hard"] else ("swing" if f["swings"] % 2 == 1 else "swing_back")
			_pose(f, clip, maxf(0.0, _strike_at(clip) - s[2] / 60.0), true, s[2] + 22)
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
		if f["rally"] > 0:   # he heard it, and he's on his way
			f["rally"] -= 1
			if f["rally"] == 0:
				_wake(f, false)
			return
		# SEEN in the half of the room he's facing, HEARD close whichever way he faces, or a
		# fight a few tiles off. Whichever it is, there has to be a clear line between you.
		var ahead := to.dot(Vector3(sin(who.rotation.y), 0.0, cos(who.rotation.y))) > 0.0
		var seen := ahead and dist <= under[Under.WAKE] * tile
		var heard := dist <= under[Under.HEAR] * tile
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
	if down:
		_pose(f, "guard")
		return
	if f["stagger"] > 0:
		f["stagger"] -= 1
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


## Where in a swing clip the blade is across the body, in seconds.
func _strike_at(clip: String) -> float:
	return {"swing": 0.42, "swing_back": 0.48, "swing_hard": 0.55}.get(clip, 0.4)


func _lands(f: Dictionary, in_reach: bool) -> void:
	f["timer"] = rule[Rule.NPC_INTERVAL]
	f["guard"] = f["guard_next"]
	if not in_reach:
		_tell("%s swings at air" % f["call"])
		return
	var caught := guarding and broken == 0
	# the roll was drawn when he started his wind-up and kept: the blow reads the same one
	var r: PackedInt32Array = sim.call("strike", f["weapon"], hp, hp_max, f["roll"], 0, rule[Rule.TERM_FULL],
			rule[Rule.HARD_CHARGE] if f["hard"] else rule[Rule.CHARGE], 0 if caught else -1)
	if r[0] == 0:
		_tell("%s swings and misses" % f["call"])
		return
	hp = r[2]
	if caught:
		sim.call("wind_spend", rule[Rule.CATCH_COST])
		if f["hard"]:
			broken = rule[Rule.BLOCK_STAGGER]
			guarding = false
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
		fell.emit("PUT DOWN IN %s." % where, "BY %s. BY %s." % [String(f["call"]).to_upper(), BY[f["weapon"]]])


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
	f["rally"] = 0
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
				and (other["node"] as Node3D).global_position.distance_to(at) < 8.0:
			_wake(other)


func _sees(who: Node3D) -> bool:
	var q := PhysicsRayQueryParameters3D.create(who.global_position + Vector3(0, 1.5, 0),
			_player.global_position + Vector3(0, 1.5, 0), 1)
	q.exclude = [_player.get_rid()]
	return _player.get_world_3d().direct_space_state.intersect_ray(q).is_empty()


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


func _pose(f: Dictionary, clip: String, from: float = 0.0, force: bool = false, hold_for: int = 0) -> void:
	var ap: AnimationPlayer = f["ap"]
	if ap == null or not ap.has_animation(clip):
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
	var dir := -_camera.global_transform.basis.z
	var best := -1
	var best_d := 1.9
	for k in lying.size():
		var to: Vector3 = (lying[k]["node"] as Node3D).global_position - from
		var flat := Vector3(to.x, 0.0, to.z)
		if absf(to.y) > 1.0 or flat.length() > best_d:
			continue
		if flat.length() > 0.5 and flat.normalized().dot(Vector3(dir.x, 0.0, dir.z).normalized()) < 0.5:
			continue
		best = k
		best_d = flat.length()
	return best


func name_of(k: int) -> String:
	return String(_items.get(lying[k]["item"], {}).get("name", lying[k]["item"])).capitalize()


## Pick it up. What you had, if anything, is left where this was.
func take(k: int) -> void:
	var got: Dictionary = lying[k]
	var node: Node3D = got["node"]
	var left := node.global_transform
	lying.remove_at(k)
	if _hand != null:
		_hand.get_parent().remove_child(_hand)
		get_parent().add_child(_hand)
		_hand.global_transform = left
		lying.append({"item": item, "node": _hand})
		_hand = null
	_tell("you take the %s" % got["item"])
	hold(got["item"], node)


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
## across on a swing, up across the body on guard, thrown wide when your arm recoils.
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
	var want := Transform3D(Basis.from_euler(Vector3(tilt.x, tilt.y, tilt.z)), pos)
	var k := 1.0 if delta <= 0.0 else minf(1.0, delta * (30.0 if _swing_t >= 0.0 else 14.0))
	_hand.transform = _hand.transform.interpolate_with(want, k)


# ---------------------------------------------------------------- the no-hands drive
## What the drive's hands and feet do this step: go at whoever's nearest, guard a tell if it was
## asked to, swing when he's in front, cast first if it was asked to and the link's cool.
## {attack, guard, cast, wish, yaw} -- wish is where to walk.
func drive() -> Dictionary:
	var out := {"attack": false, "guard": false, "cast": false, "wish": Vector3.ZERO, "yaw": _player.rotation.y,
			"pitch": -0.1}
	var mark := {}
	var mark_d := INF
	var fallen := 0
	for f: Dictionary in foes:
		if f["dead"]:
			fallen += 1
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
	var chest := to + Vector3(0, 1.2, 0) - (_camera.global_position - _player.global_position)
	to.y = 0.0
	out["yaw"] = atan2(-to.x, -to.z)
	out["pitch"] = atan2(chest.y, maxf(to.length(), 0.4))
	if to.length() > reach * 0.93:
		out["wish"] = to.normalized()
	var facing := absf(angle_difference(_player.rotation.y, out["yaw"])) < 0.2
	if auto.get("still", false):   # walks up and keeps its hands down: what losing looks like
		return out
	if auto.get("guard", false) and (mark["windup"] > 0 or mark["telling"]) and state != CHARGING:
		out["guard"] = true
		return out
	if to.length() <= reach and facing:
		# asked to cast, the crafting in hand goes first whenever the link's cool
		if auto.get("cast", false) and state != CHARGING and not craft.held.is_empty() and craft.cooling() == 0:
			out["cast"] = not _cast_was
			return out
		if state == IDLE and recoil == 0 and broken == 0:
			out["attack"] = true
		elif state == CHARGING:
			out["attack"] = auto.get("hard", false) and charge < rule[Rule.HARD_HOLD]
	return out


# ---------------------------------------------------------------- on the glass
func say(text: String) -> void:
	said = text
	_line.text = text
	_line.visible = true
	_line_t = 2.6
	_tell(text)


func _tell(text: String) -> void:
	if tell:
		print("steel: %d  %s" % [tick, text])


func _show() -> void:
	if _hp_bar == null:
		return
	_hp_bar.size.x = _bar_w * clampf(float(hp) / float(hp_max), 0.0, 1.0)
	_wind_bar.size.x = _bar_w * clampf(float(wind[0]) / float(maxi(wind[1], 1)), 0.0, 1.0)
	_wind_bar.color = WIND.darkened(0.45) if wind[2] == 1 else WIND
	if craft != null and _craft_line != null:
		_craft_line.visible = not craft.held.is_empty()
		if _craft_line.visible:
			var left := craft.cooling_ticks()
			_craft_line.text = craft.name_of(craft.held).to_upper() + ("" if left == 0 else "    %d:%02d" % [left / 60, left % 60])
			_craft_line.modulate.a = 1.0 if left == 0 else 0.55


func _process(delta: float) -> void:
	_place_hand(delta)
	_hold_wisp(delta)
	if _hurt > 0.0:
		_hurt = maxf(0.0, _hurt - delta * 2.2)
	if _flash != null:
		_flash.color.a = 0.34 * _hurt
	if _line_t > 0.0:
		_line_t -= delta
		if _line_t <= 0.0:
			_line.visible = false
