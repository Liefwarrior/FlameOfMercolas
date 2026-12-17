extends SceneTree
## Does the deeper talk hold (game/social.gd, game/talk.gd, game/journal.gd)? No cell, no art: the
## sim's DialogueDirector and social ledger across the bridge (native/godot/gdext_talk.cpp), with
## the game's own raws.
##
##     godot --headless --path godot --script res://tools/talk_depth_check.gd
##
## Crell turned to: a stranger, so NEUTRAL, with TELL ME ABOUT, a drink and the dial on his list.
## A drink stood: 2c out of the purse, his number up the old build's 12, his guild warmer. Down
## the tree to A PERSON and the feud he's party to; heard out, his number up the talk's little.
## The dial: POLITE, and the Watch's answer on the Saltgate Watch goes from the neutral row to the
## warm one without a coin changing hands; at a counter the keeper's attitude is the ledger's.
## Somebody who saw a hand in a coat remembers it, and so does the ward; whoever was robbed turns
## you down HOSTILE. The journal has it all, by topic and by person; a save takes it all back.
## Says "talk depth check: ok" or what was wrong, exit 1 if anything was.

var wrong: PackedStringArray = []


func _init() -> void:
	_run.call_deferred()


func _run() -> void:
	Hooks.reset()
	var world := Node3D.new()
	root.add_child(world)
	var player := CharacterBody3D.new()
	world.add_child(player)
	var cam := Camera3D.new()
	player.add_child(cam)
	var steel := Steel.open(player, cam, func(_a: Variant = null) -> void: pass, "talk_depth_check", "Talk depth check")
	if steel == null:
		print("talk depth check: no sim -- %s" % SimBridge.why)
		quit(1)
		return
	world.add_child(steel)
	var sim := steel.sim
	var sheet := Sheet.new()
	sheet.start = {"origin": "hesk"}
	sheet.bind(sim)
	var trade := Trade.new()
	trade.bind(sim)
	var standing := Standing.new()
	standing.sheet = sheet
	if not standing.bind(sim):
		wrong.append("the standings won't bind")
	var ring := Ring.new()
	ring.bind(sim)
	var crimes := ring.crimes
	var talk := Talk.new()
	talk.load_all()
	talk.trade = trade
	talk.standing = standing
	var crell := {"id": "crell_0", "who": "crell", "job": "trade", "name": "Crell", "call": "Weighmaster"}
	var watch := {"id": "watch_1", "job": "watch", "name": "Watchman", "call": "Watchman"}
	var bram := {"id": "bram_2", "job": "serf", "name": "Bram", "call": "Docker"}
	var mate := {"id": "mate_3", "job": "maritime", "name": "A mate", "call": "Deckhand"}
	var people := [crell, watch, bram, mate].map(func(t: Dictionary) -> Dictionary: return {"node": null, "tags": t})

	var s := Social.new()
	s.people = people
	s.cell = "talk_depth_check"
	s.talk = talk
	s.trade = trade
	if not s.bind(sim):
		print("talk depth check: the sim has no talk in it")
		quit(1)
		return
	world.add_child(s)
	s.open_cell()
	if talk.social != s:
		wrong.append("the talk wasn't handed the ledger")
	var n: PackedInt32Array = sim.call("talk_load", Sheet.content_dir().to_utf8_buffer())
	print("  raws: %d notables, %d histories, %d topics" % [n[0], n[1], n[2]])
	if n[0] < 30 or n[1] < 10 or n[2] < 20:
		wrong.append("the director read too little: %s" % [n])

	_drink_and_tree(talk, s, trade, standing, crell)
	_tone(talk, s, watch)
	_counter(trade, s, crell)
	_licence(s, crell, bram)
	_witness(talk, s, crimes, people, mate, bram)
	_journal(talk, s)
	_pages(talk, s, crell)
	_saves(s, sim, steel, world, player, cam, crell, mate)
	_done()


func _done() -> void:
	if wrong.is_empty():
		print("talk depth check: ok")
		quit(0)
	else:
		for w in wrong:
			print("talk depth check: ", w)
		quit(1)


func _drink_and_tree(talk: Talk, s: Social, trade: Trade, standing: Standing, crell: Dictionary) -> void:
	trade.add_coin(10 - trade.coin)
	var g := standing.faction_of(crell)
	var guild := standing.standing(g)
	var hello := talk.greet(crell)
	var f := s.feels(crell)
	print("  crell, first words: %s (attitude %d, disposition %d, talks %d)" % [hello["text"], f["attitude"], f["disposition"], f["talks"]])
	if int(f["attitude"]) != Social.Attitude.NEUTRAL or int(f["talks"]) != 1:
		wrong.append("a stranger opened %s" % [f])
	var list := talk.topics_for(crell)
	for want: String in [Talk.ABOUT, Talk.DRINK, Talk.TONE]:
		if not list.has(want):
			wrong.append("%s isn't on his list: %s" % [want, list])
	if talk.title_of(Talk.DRINK) != "Buy them a drink (2c)" or talk.title_of(Talk.TONE) != "Tone: Normal":
		wrong.append("the root's own read %s / %s" % [talk.title_of(Talk.DRINK), talk.title_of(Talk.TONE)])

	var before := int(f["disposition"])
	var got := talk.ask(crell, Talk.DRINK)
	f = s.feels(crell)
	print("  a drink: %s  coin %d, disposition %d -> %d, %s %d -> %d" % [got["text"], trade.coin, before,
			f["disposition"], g, guild, standing.standing(g)])
	if trade.coin != 8 or int(f["disposition"]) - before != 12 or not String(got["text"]).contains("TAKES THE DRINK."):
		wrong.append("a drink: coin %d, disposition %d from %d, said %s" % [trade.coin, f["disposition"], before, got["text"]])
	if not g.is_empty() and standing.standing(g) <= guild:
		wrong.append("his guild never heard of the drink: %d from %d" % [standing.standing(g), guild])
	trade.add_coin(1 - trade.coin)
	got = talk.ask(crell, Talk.DRINK)
	if trade.coin != 1 or not String(got["text"]).contains("YOUR PURSE WILL NOT COVER IT."):
		wrong.append("a drink you can't pay for: coin %d, said %s" % [trade.coin, got["text"]])

	# down the tree
	got = talk.ask(crell, Talk.ABOUT)
	var branches: Array = talk.topics_for(crell).map(func(id: String) -> String: return talk.title_of(id))
	print("  tell me about: ", ", ".join(branches))
	if not got.get("quiet", false) or not branches.has("A person") or branches.back() != "Back":
		wrong.append("the tree's first list: %s" % [branches])
	var person := _tree_id(talk, crell, "A person")
	talk.ask(crell, person)
	var leaves: Array = talk.topics_for(crell).map(func(id: String) -> String: return talk.title_of(id))
	print("  a person: ", ", ".join(leaves))
	if not leaves.has("Gilt and Crell"):
		wrong.append("his feud with Gilt isn't under A PERSON: %s" % [leaves])
	before = int(s.feels(crell)["disposition"])
	got = talk.ask(crell, _tree_id(talk, crell, "Gilt and Crell"))
	var after := int(s.feels(crell)["disposition"])
	print("  gilt and crell: %s  (%d -> %d)" % [got["text"], before, after])
	if String(got["text"]).is_empty() or after <= before:
		wrong.append("heard out on the feud: said %s, %d from %d" % [got["text"], after, before])
	talk.ask(crell, _tree_id(talk, crell, "Back"))
	talk.ask(crell, _tree_id(talk, crell, "Back"))
	if not talk.tree.is_empty() or not talk.topics_for(crell).has(Talk.ABOUT):
		wrong.append("two Backs didn't land on the root: %s" % [talk.tree])
	talk.bye(crell)


func _tree_id(talk: Talk, tags: Dictionary, title: String) -> String:
	for id: String in talk.topics_for(tags):
		if talk.title_of(id) == title:
			return id
	wrong.append("no %s on the list" % title)
	return ""


## The dial: POLITE reads you a band warmer for what's said, so the Watch's warm row comes out.
## A drink first: 15 is NEUTRAL said plainly, and WARM said politely (dialogue.cpp's 15 either way).
func _tone(talk: Talk, s: Social, watch: Dictionary) -> void:
	talk.trade.add_coin(10 - talk.trade.coin)
	talk.known["saltgate-watch"] = "a watchman"   # heard of, the way you'd have to have
	talk.greet(watch)
	talk.ask(watch, Talk.DRINK)
	var neutral := talk.ask(watch, "saltgate-watch")
	var said := talk.ask(watch, Talk.TONE)
	var polite := talk.ask(watch, "saltgate-watch")
	print("  the watch, plain: %s" % neutral["text"])
	print("  %s  the watch, polite: %s  (disposition %d)" % [said["text"], polite["text"], s.feels(watch)["disposition"]])
	if s.tone() != Social.Tone.POLITE or talk.title_of(Talk.TONE) != "Tone: Polite" or not String(said["text"]).contains("MANNERS"):
		wrong.append("the dial didn't turn to POLITE: %d, %s" % [s.tone(), said["text"]])
	if not String(neutral["text"]).contains("king's peace") or not String(polite["text"]).contains("square with us"):
		wrong.append("the tone didn't move the Watch's gate: %s / %s" % [neutral["text"], polite["text"]])
	talk.ask(watch, Talk.TONE)
	talk.ask(watch, Talk.TONE)
	if s.tone() != Social.Tone.NORMAL:
		wrong.append("the dial didn't come round to NORMAL")
	talk.bye(watch)


## At a counter, what the keeper thinks of you is the ledger's, and a deal there goes on it.
func _counter(trade: Trade, s: Social, crell: Dictionary) -> void:
	trade.add_coin(10 - trade.coin)
	s.talk.greet(crell)
	s.talk.ask(crell, Talk.DRINK)   # WARM now
	s.talk.bye(crell)
	trade.mark("weighhouse", crell)
	var att := trade.attitude("weighhouse")
	var before := int(s.feels(crell)["disposition"])
	trade.settled("weighhouse", 2)
	var after := int(s.feels(crell)["disposition"])
	print("  crell's counter: attitude %d; a hard haggle %d -> %d" % [att, before, after])
	if att != int(s.feels(crell)["attitude"]) or att == Trade.STRANGER or after - before != -4:
		wrong.append("the counter: attitude %d, haggle %d from %d" % [att, after, before])


## The ward's common talk goes by who's licensed to repeat it: Crell's in the Weighhouse's secret.
func _licence(s: Social, crell: Dictionary, bram: Dictionary) -> void:
	s.open(crell)
	var his := s.resolve("weighhouse-ledger")
	s.open(bram)
	var theirs := s.resolve("weighhouse-ledger")
	s.close()
	print("  the weighhouse ledger: crell's tier %d, a docker's %d" % [his["tier"], theirs["tier"]])
	if int(his["tier"]) == Social.Tier.DEFLECTION or int(his["tier"]) == Social.Tier.NONE or int(theirs["tier"]) != Social.Tier.DEFLECTION:
		wrong.append("the rumour licence: crell %d, docker %d" % [his["tier"], theirs["tier"]])


## A hand in Bram's coat he catches, with the mate looking on: both remember, the ward hears.
func _witness(talk: Talk, s: Social, crimes: Crimes, people: Array, mate: Dictionary, bram: Dictionary) -> void:
	var rep := Social.reputation()
	crimes.victim = 2
	crimes.seers = [3]
	crimes.note(Crimes.Act.LIFT, true)
	var b := s.feels(bram)
	var m := s.feels(mate)
	print("  a lift seen: bram %d (%s), the mate %d, the ward %d -> %d (%s)" % [b["disposition"],
			Social.ATTITUDES[int(b["attitude"])], m["disposition"], rep, Social.reputation(), s.ward_label()])
	if int(b["disposition"]) != -45 or int(b["injuries"]) != 1 or int(m["disposition"]) != -30 or Social.reputation() >= rep:
		wrong.append("after the lift: bram %s, the mate %s, ward %d" % [b, m, Social.reputation()])
	if s.saw(mate).size() != 1 or not s.witnesses(Crimes.Act.LIFT).has(s.key_of(mate)) or not crimes.seers.is_empty():
		wrong.append("what the mate saw: %s, witnesses %s" % [s.saw(mate), s.witnesses(Crimes.Act.LIFT)])
	# he turns you down the way a man you've robbed would
	talk.greet(bram)
	var no := talk.ask(bram, "the-skyrunners")
	print("  bram, asked: %s" % no["text"])
	var hostile := []
	for r: Dictionary in _rows("dialogue/deflections.json", "deflections") + _rows("dialogue/deflections_short.json", "deflections") \
			+ _rows("dialogue/deflections_said.json", "deflections"):
		if r.get("attitude", "") == "hostile" and r.get("tone", "") == "normal":
			hostile.append(String(r["text"]))
	if not hostile.any(func(t: String) -> bool: return String(no["text"]).begins_with(t.substr(0, 12))):
		wrong.append("a robbed man's brush-off wasn't a hostile one: %s" % no["text"])
	talk.bye(bram)


func _rows(file: String, key: String) -> Array:
	var d: Variant = JSON.parse_string(FileAccess.get_file_as_string(Talk.raws().path_join(file)))
	return (d as Dictionary).get(key, []) if d is Dictionary else []


func _journal(talk: Talk, s: Social) -> void:
	var j := Journal.new()
	j.social = s
	j.talk = talk
	var all := j.entries(0, "")
	var people := j.entries(2, "")
	var watch := j.entries(0, "saltgate")
	print("  the journal: %d entries, %d people; saltgate: %s" % [all.size(), people.size(),
			", ".join(watch.map(func(e: Dictionary) -> String: return "%s (%d said)" % [e["title"], e["said"].size()]))])
	if all.is_empty() or people.is_empty() or watch.is_empty() or (watch[0]["said"] as Array).size() < 2:
		wrong.append("the journal: %d, %d people, %s" % [all.size(), people.size(), watch])
	var page := j.page(watch[0]) if not watch.is_empty() else ""
	if not page.contains("WATCHMAN") or not page.contains("square with us"):
		wrong.append("the saltgate page doesn't say who said what: %s" % page)
	var names: Array = people.map(func(e: Dictionary) -> String: return String(e["title"]).to_upper())
	if not names.has("DOCKER") or not names.has("WATCHMAN"):
		wrong.append("the people tab: %s" % [names])


## The two pages, driven the way the keys would: the talk's list down the tree and back, and the
## journal searched.
func _pages(talk: Talk, s: Social, crell: Dictionary) -> void:
	var panel := TalkPanel.new()
	panel.talk = talk
	root.add_child(panel)
	panel.begin(crell)
	var top: Array = panel._choices.duplicate()
	panel.ask(Talk.ABOUT)
	var tree: Array = panel._choices.duplicate()
	var head := panel._asks_head.text
	panel._up()
	var back: Array = panel._choices.duplicate()
	print("  the talk page: %d on the root, %d in the tree (%s), %d back out" % [top.size(), tree.size(),
			head, back.size()])
	if head != "TELL ME ABOUT" or not top.has(Talk.ABOUT) or tree.is_empty() or not String(tree[0]).begins_with(Talk.TREE) or back != top:
		wrong.append("the talk page's lists: %s / %s / %s" % [top, tree, back])
	panel.end()
	if s.opened(crell) or not talk.tree.is_empty():
		wrong.append("the director's still open on him after the page shut")
	panel.queue_free()

	var page := JournalPanel.new()
	page.journal = Journal.new()
	page.journal.social = s
	page.journal.talk = talk
	root.add_child(page)
	page.show_page()
	var all := page._shown.size()
	for c in "/salt":
		var k := InputEventKey.new()
		k.pressed = true
		k.unicode = c.unicode_at(0)
		k.keycode = KEY_SLASH if c == "/" else (OS.find_keycode_from_string(c.to_upper()))
		page._unhandled_input(k)
	var found := page._shown.size()
	var esc := InputEventKey.new()
	esc.pressed = true
	esc.keycode = KEY_ESCAPE
	esc.physical_keycode = KEY_ESCAPE
	page._unhandled_input(esc)   # lets the search go
	page._unhandled_input(esc)   # shuts it
	print("  the journal page: %d entries, %d for \"salt\", %s after two Escs" % [all, found, "shut" if not page.open else "still up"])
	if all < 3 or found != 1 or page.open or paused:
		wrong.append("the journal page: %d, %d for salt, open %s, paused %s" % [all, found, page.open, paused])
	page.queue_free()


## Out through a door and back: a new sim takes the image, and everybody remembers the same.
func _saves(s: Social, sim: Object, steel: Steel, world: Node3D, player: Node3D, cam: Camera3D,
		crell: Dictionary, mate: Dictionary) -> void:
	s.set_tone(Social.Tone.BLUNT)
	var kept := s.keep()
	var crell_was := s.feels(crell)
	var total := int(s.index(0, "")["total"])
	var rep := Social.reputation()
	var steel2 := Steel.open(player, cam, func(_a: Variant = null) -> void: pass, "talk_depth_check2", "Talk depth check")
	world.add_child(steel2)
	var s2 := Social.new()
	s2.cell = s.cell
	s2.people = s.people
	if not s2.bind(steel2.sim):
		wrong.append("the second sim won't take the talk")
		return
	s2.take(JSON.parse_string(JSON.stringify(kept)))
	print("  through a door: %d bytes; crell %d -> %d, ward %d -> %d, journal %d -> %d, tone %s" % [
			Marshalls.base64_to_raw(String(kept["image"])).size(), crell_was["disposition"],
			s2.feels(crell)["disposition"], rep, int(s2.ward()[0]), total, int(s2.index(0, "")["total"]), s2.tone_name()])
	if s2.feels(crell) != crell_was or int(s2.ward()[0]) != rep or int(s2.index(0, "")["total"]) != total \
			or s2.tone() != Social.Tone.BLUNT or s2.saw(mate).size() != 1:
		wrong.append("a save lost something: %s / %s" % [s2.feels(crell), crell_was])
