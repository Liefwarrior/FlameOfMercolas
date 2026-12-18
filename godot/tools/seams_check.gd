extends SceneTree
## Do the seams hold? The places a new piece plugs in without the scene being opened up: the
## crime ledger across the bridge (game/crimes.gd) and the ring putting your own name's heat on
## it, the hooks (game/hooks.gd) said, an E offered and the feet taken, the save's parts (game/saves.gd) there and
## back and an old save with none, a topic from somewhere other than the raws (game/talk.gd), and
## every key the game reads coming out of InputMap (game/actions.gd).
##
##     godot --headless --path godot --script res://tools/seams_check.gd
##
## Says "seams check: ok" or what was wrong, exit 1 if anything was.

var wrong: PackedStringArray = []


class Offer extends RefCounted:
	var say := ""
	var took := 0
	func prompt(_at: Dictionary) -> String:
		return say
	func interact(_at: Dictionary) -> bool:
		took += 1
		return true


class Feet extends RefCounted:
	var on := false
	var asked := 0
	func move(at: Dictionary, _delta: float) -> bool:
		asked += 1
		return on and at.get("wish") == Vector3.FORWARD


class Charge extends RefCounted:
	func topics_for(tags: Dictionary) -> Array:
		return ["the-charge"] if tags.get("who", "") == "venn" else []
	func title_of(_topic: String, _tags: Dictionary) -> String:
		return "The charge"
	func answer(_topic: String, _tags: Dictionary) -> Variant:
		return {"text": "Ask about {the-bloodletter|the bloodletter} if you like.", "charge": 2}


func _init() -> void:
	_run.call_deferred()


func _run() -> void:
	Hooks.reset()
	_actions()
	var sim := SimBridge.open()
	if sim == null:
		wrong.append("no sim -- %s" % SimBridge.why)
	else:
		_crimes(sim)
		_ring()
	_hooks()
	_saves()
	_talk()
	if wrong.is_empty():
		print("seams check: ok")
		quit(0)
	else:
		for w in wrong:
			print("seams check: ", w)
		quit(1)


func _actions() -> void:
	for a: StringName in Actions.WORLD + Actions.PAGE:
		if not InputMap.has_action(a):
			wrong.append("no %s in InputMap" % a)
	var keys := {&"interact": KEY_E, &"crouch": KEY_CTRL, &"vertical": KEY_SPACE, &"ring": KEY_R, &"cast": KEY_C,
			&"pack": KEY_I, &"sheet": KEY_K, &"menu": KEY_J, &"map": KEY_M, &"wait": KEY_T, &"pause": KEY_ESCAPE,
			&"forward": KEY_W, &"back": KEY_S, &"strafe_left": KEY_A, &"strafe_right": KEY_D, &"sprint": KEY_SHIFT,
			&"craft_next": KEY_X, &"fullscreen": KEY_F11, &"page_take": KEY_ENTER, &"page_back": KEY_ESCAPE,
			&"page_up": KEY_UP, &"page_down": KEY_DOWN, &"page_drop": KEY_X, &"page_all": KEY_R, &"page_force": KEY_F}
	for a: StringName in keys:
		if Actions.key(a) != keys[a]:
			wrong.append("%s is on %s, not %s" % [a, OS.get_keycode_string(Actions.key(a)),
					OS.get_keycode_string(keys[a])])
	var e := InputEventKey.new()
	e.physical_keycode = KEY_W
	e.pressed = true
	if not Actions.pressed(e, &"forward") or not Actions.pressed(e, &"page_up") or Actions.pressed(e, &"interact"):
		wrong.append("W down isn't forward and up a page, or it's E too")
	e.echo = true
	if Actions.pressed(e, &"page_up") or not Actions.pressed(e, &"page_up", true):
		wrong.append("a held key going again isn't told from a press")
	e = InputEventKey.new()
	e.physical_keycode = KEY_E
	e.pressed = true
	e.shift_pressed = true   # running and reaching for somebody
	if not Actions.pressed(e, &"interact"):
		wrong.append("E with Shift down isn't E")
	var b := InputEventJoypadButton.new()
	b.button_index = JOY_BUTTON_A
	b.pressed = true
	if Actions.pressed(b, &"interact"):
		wrong.append("a pad button counts on its own, and it'd go in twice with the key the pad presses")
	e = InputEventKey.new()
	e.physical_keycode = KEY_0
	e.pressed = true
	if Actions.slot(e) != 9 or Quick.slot_of(KEY_1) != 0:
		wrong.append("the number row's slots are %d and %d" % [Actions.slot(e), Quick.slot_of(KEY_1)])
	var w := InputEventMouseButton.new()
	w.button_index = MOUSE_BUTTON_WHEEL_UP
	w.pressed = true
	if not Actions.pressed(w, &"quick_prev") or Actions.pressed(w, &"quick_next"):
		wrong.append("the wheel doesn't step the quick bar the right way")
	if Actions.of_button(JOY_BUTTON_A, false) != &"interact" or Actions.of_button(JOY_BUTTON_A, true) != &"page_take":
		wrong.append("A is %s in the world and %s on a page" % [Actions.of_button(JOY_BUTTON_A, false),
				Actions.of_button(JOY_BUTTON_A, true)])
	if Hud.key_name(&"interact") != ("A" if Pad.plugged() else "E"):
		wrong.append("the keys' plate calls E %s" % Hud.key_name(&"interact"))


func _crimes(sim: Object) -> void:
	var heard: Array = []
	Hooks.on.crime.connect(func(act: int, seen: bool, heat: int) -> void: heard.append([act, seen, heat]))
	var c := Crimes.new()
	if not c.bind(sim) or Crimes.here != c:
		wrong.append("the ledger didn't bind")
		return
	if c.heat_of(Crimes.Act.LIFT) != 8 or c.heat_of(Crimes.Act.SMUGGLE) != 26 \
			or c.rule[Crimes.Rule.WARRANT_AT] != 60 or c.rule[Crimes.Rule.COOL_SECONDS] != 300:
		wrong.append("the ledger's numbers aren't crime.hpp's: %s" % c.rule)
	var n := c.note(Crimes.Act.LIFT, false)
	if int(n["tally"]) != 1 or c.heat() != 0:
		wrong.append("an unseen lift: tally %d, heat %d" % [n["tally"], c.heat()])
	n = c.note(Crimes.Act.LIFT, true)
	if int(n["tally"]) != 2 or c.heat() != 8 or c.warrant():
		wrong.append("a seen lift: tally %d, heat %d" % [n["tally"], c.heat()])
	if heard != [[Crimes.Act.LIFT, false, 0], [Crimes.Act.LIFT, true, 8]]:
		wrong.append("the hooks heard %s" % [heard])
	if c.note(99, true).get("tally", -1) != 0 or c.tally(Crimes.Act.LIFT) != 2:
		wrong.append("an act that isn't one went on the books")
	c.heat_up(60)
	if c.heat() != 68 or not c.warrant():
		wrong.append("68 heat and no paper (%d, %s)" % [c.heat(), c.warrant()])
	c.cool(299)
	c.cool(1500)   # five points, the remainder still owed
	if c.heat() != 63:
		wrong.append("five cool periods took it to %d" % c.heat())
	c.cool(1799)
	if c.heat() != 63:
		wrong.append("a period not up yet cooled it to %d" % c.heat())
	c.cool(1800)
	if c.heat() != 62:
		wrong.append("the period owed didn't cool it: %d" % c.heat())
	var rate := c.fence_rate(0, 0)
	@warning_ignore("integer_division")
	var worth := 3 * c.rule[Crimes.Rule.LOOT_VALUE] * rate / 100
	if rate <= 0 or c.loot(3) != 3 or c.sell_loot(3, rate) != worth or c.loot() != 0:
		wrong.append("the loot went in and out wrong (a fence gives %d percent)" % rate)
	# through a door: a new sim, the same ledger
	var kept := c.keep()
	var next := SimBridge.open()
	var d := Crimes.new()
	d.take(kept)
	d.bind(next)
	if d.heat() != 62 or not d.warrant() or d.tally(Crimes.Act.LIFT) != 2 or d.fresh():
		wrong.append("through a door: heat %d, paper %s, %d lifts" % [d.heat(), d.warrant(), d.tally(Crimes.Act.LIFT)])
	d.quash()
	if d.warrant() or d.heat() != 62:
		wrong.append("quashed and %d, %s" % [d.heat(), d.warrant()])
	d.murder(1)
	if not d.warrant() or int(d.state()[Crimes.State.MURDERER]) != 1:
		wrong.append("a seen killing and no paper, or no murderer on the books")
	d.lie_low()
	if d.heat() != 0 or d.warrant():
		wrong.append("gone to ground and still %d" % d.heat())
	# an old save's heat by hand, put on a clean one
	var e := Crimes.new()
	e.bind(SimBridge.open())
	e.seed(30, true, 0)
	if e.heat() != 30 or not e.warrant():
		wrong.append("an old save's 30 with paper out came back as %d, %s" % [e.heat(), e.warrant()])
	e.seed(5, false, 0)
	if e.heat() != 30:
		wrong.append("seeded twice")


func _ring() -> void:
	var sim := SimBridge.open()
	var ring := Ring.new()
	ring.take({"image": [], "own": 25, "wanted": false, "cooled": 0})   # a save from before the ledger
	if not ring.bind(sim):
		wrong.append("the ring didn't bind")
		return
	if ring.crimes == null or ring.heard(0) != [25, false]:
		wrong.append("an old save's own heat came back as %s" % [ring.heard(0)])
	if ring.keep().has("own"):
		wrong.append("the ring still keeps your own name's heat")
	var v := ring.act(Ring.Act.STEEL, 10, true, Ring.Seer.STRANGER)
	if int(v["report"]) != Ring.Report.TRUE or ring.heard(0)[0] != 35:
		wrong.append("steel seen with no face up: %s, %s on you" % [v, ring.heard(0)])
	v = ring.act(Ring.Act.LIFT, ring.crimes.heat_of(Crimes.Act.LIFT), true, Ring.Seer.STRANGER, Crimes.Act.LIFT)
	if ring.heard(0)[0] != 43 or ring.crimes.tally(Crimes.Act.LIFT) != 1 or int(v["heat"]) != 43:
		wrong.append("a seen lift on your own name: %s, %d lifts" % [ring.heard(0), ring.crimes.tally(Crimes.Act.LIFT)])
	ring.act(Ring.Act.LIFT, 0, false, Ring.Seer.STRANGER, Crimes.Act.LIFT)
	if ring.heard(0)[0] != 43 or ring.crimes.tally(Crimes.Act.LIFT) != 2:
		wrong.append("an unseen lift: %s, %d lifts" % [ring.heard(0), ring.crimes.tally(Crimes.Act.LIFT)])
	ring.raise(20)
	if ring.heard(0) != [63, true]:
		wrong.append("a past that came ashore: %s" % [ring.heard(0)])
	ring.cool(600)
	if ring.heard(0)[0] != 61:
		wrong.append("two periods cooled it to %s" % [ring.heard(0)])


func _hooks() -> void:
	var hit: Array = []
	Hooks.on.struck.connect(func(t: Dictionary, dmg: int, down: bool) -> void: hit.append([t["i"], dmg, down]))
	Hooks.on.struck.emit({"i": 3}, 12, false)
	Hooks.on.defeated.connect(func(top: String, _bottom: String) -> void: hit.append(top))
	Hooks.on.defeated.emit("HERE LIES", "")
	if hit != [[3, 12, false], "HERE LIES"]:
		wrong.append("the hooks heard %s" % [hit])
	var late := Offer.new()
	late.say = "Read the notice"
	var early := Offer.new()
	early.say = "Answer the charge"
	Hooks.add_interact(late)
	Hooks.add_interact(early, true)
	var at := {"cell": "here"}
	var o := Hooks.offer(at, true)
	if o.is_empty() or o[0] != early or o[1] != "Answer the charge":
		wrong.append("the one that goes first wasn't offered first: %s" % [o])
	o = Hooks.offer(at, false)
	if o.is_empty() or o[0] != late:
		wrong.append("the one that goes after wasn't there after")
	early.say = ""
	if not Hooks.offer(at, true).is_empty():
		wrong.append("a provider with nothing to say was offered")
	if not Hooks.interact(late, at) or late.took != 1:
		wrong.append("E on an offer didn't reach it")
	var feet := Feet.new()
	var more := Feet.new()
	more.on = true
	if Hooks.moving():
		wrong.append("somebody's feet before anybody added any")
	Hooks.add_mover(feet)
	Hooks.add_mover(more)
	if not Hooks.move({"wish": Vector3.FORWARD}, 0.1) or feet.asked != 1 or more.asked != 1:
		wrong.append("the mover that wanted the frame didn't get it")
	feet.on = true
	if not Hooks.move({"wish": Vector3.FORWARD}, 0.1) or more.asked != 1:
		wrong.append("the first mover to take the frame didn't keep it from the next")
	if Hooks.move({"wish": Vector3.BACK}, 0.1):
		wrong.append("a frame nobody wanted was taken")
	Hooks.reset()
	if Hooks.moving():
		wrong.append("a new cell kept the last one's movers")
	if not Hooks.offer(at, false).is_empty() or Crimes.here != null:
		wrong.append("a new cell kept the last one's offers or ledger")
	Hooks.on.struck.emit({"i": 4}, 1, true)
	if hit.size() != 2:
		wrong.append("a new cell's hooks went to the last one's listeners")


func _saves() -> void:
	Saves.dir = "user://seams_check"
	var got: Array = []
	Saves.forget_parts()
	Saves.arrive({"early": 5, "stray": [1, 2]})
	Saves.part("early", func() -> Variant: return 7, func(d: Variant) -> void: got.append(d))
	if got != [5]:
		wrong.append("a part that came back before it was made got %s" % [got])
	var kept := Saves.kept()
	if kept.get("early") != 7 or kept.get("stray") != [1, 2]:
		wrong.append("kept %s: a part's keep, and what nobody made in this cell carried on" % [kept])
	Saves.part("late", func() -> Variant: return {"n": 3}, func(d: Variant) -> void: got.append(d))
	Saves.arrive({"late": {"n": 4}})
	if got != [5, {"n": 4}]:
		wrong.append("a part that was there already took %s" % [got])
	# into a slot and back: the numbers stay numbers
	if not Saves.write("seams", {"cell": "x", "parts": Saves.kept()}):
		wrong.append("couldn't write a slot")
	var back := Saves.read("seams")
	var parts: Dictionary = back.get("parts", {})
	if typeof(parts.get("early")) != TYPE_INT or parts.get("late", {}).get("n") != 3:
		wrong.append("a slot's parts came back as %s" % [parts])
	# an old save has none
	Saves.forget_parts()
	got.clear()
	Saves.arrive(Saves.read("nothing-here").get("parts", {}))
	Saves.part("early", func() -> Variant: return 0, func(d: Variant) -> void: got.append(d))
	if not got.is_empty() or Saves.kept() != {"early": 0}:
		wrong.append("a save with no parts handed back %s" % [got])
	DirAccess.remove_absolute(Saves.path("seams"))
	Saves.forget_parts()


func _talk() -> void:
	var talk := Talk.new()
	talk.load_all()
	var venn := {"who": "venn", "call": "Moneylender", "job": "moneylender"}
	var before := talk.topics_for(venn)
	var charge := Charge.new()
	Talk.provide(charge)
	var list := talk.topics_for(venn)
	if list.size() != before.size() + 1 or list[-1] != "the-charge":
		wrong.append("the provided topic isn't last on the list: %s" % [list])
	if not talk.topics_for({"who": "bram", "job": "docker"}).filter(func(t: Variant) -> bool: return t == "the-charge").is_empty():
		wrong.append("a provided topic went to somebody it isn't for")
	talk.topics_for(venn)
	if talk.title_of("the-charge") != "The charge" or not talk.is_new(venn, "the-charge"):
		wrong.append("the provided topic reads %s, new %s" % [talk.title_of("the-charge"), talk.is_new(venn, "the-charge")])
	var said := talk.ask(venn, "the-charge")
	if int(said.get("charge", 0)) != 2 or not String(said["text"]).contains("[url=the-bloodletter]") \
			or talk.is_new(venn, "the-charge"):
		wrong.append("asked about the charge: %s" % [said])
	Talk.forget_providers()
	if talk.topics_for(venn).has("the-charge"):
		wrong.append("a forgotten provider's topic is still on the list")
	# the said pages still lie over the rest, the short ones right under them
	if not Talk.PAGES_PERSON[-1].ends_with("_said.json") or not Talk.PAGES_JOB[-1].ends_with("_said.json") \
			or not Talk.PAGES_PERSON[-2].ends_with("_short.json") or not Talk.PAGES_JOB[-2].ends_with("_short.json"):
		wrong.append("the said pages aren't the last word any more")
