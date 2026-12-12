extends SceneTree
## Do the guilds work? No cell, no art: the sim's own FactionLedger through the bridge, the talk
## topics that sign you on and move you up, the counter's guild price, and the sheet's column.
##
##     godot --headless --path godot --script res://tools/standing_check.gd
##
## A Trojian starts five warmer with the Watch. Venn signs you onto the Merchant Row only once
## you've standing 10 with them, and every deal at Brann's counter is a deed the Row hears about.
## Father Maell doesn't teach a stranger: his oath makes you a Disciple, and then he does. The Watch
## warming to you cools the Skyrunners by half. It all goes through a door, and the sheet lists it.
## Says "standing check: ok" or what was wrong, exit 1 if anything was.

const Bridge := preload("res://game/sim_bridge.gd")

const VENN := {"who": "venn", "job": "trade", "call": "Landlord", "known": true}
const BRANN := {"who": "brann", "job": "trade", "call": "Chandler", "known": true}
const MAELL := {"who": "maell", "job": "clergy", "call": "Priest of the Flame", "teaches": true, "known": true}

var wrong: PackedStringArray = []


func _init() -> void:
	_run.call_deferred()


func _run() -> void:
	var sim := Bridge.open()
	if sim == null:
		print("standing check: no sim -- %s" % Bridge.why)
		quit(1)
		return
	var who := {"origin": "own", "calling": "dockhand", "homeland": "trojian"}
	var sheet := Sheet.new()
	sheet.start = who
	sheet.bind(sim)
	var standing := Standing.new()
	standing.start = who
	standing.sheet = sheet
	if not standing.bind(sim):
		print("standing check: the sim has no standings in it")
		quit(1)
		return
	if standing.ids() != ["dockhands", "merchants", "skyrunners", "temple", "watch"]:
		wrong.append("the guilds are %s" % [standing.ids()])
	if standing.standing("watch") != 5 or standing.standing("skyrunners") != 0 or standing.member("watch"):
		wrong.append("a Trojian starts the Watch at %d, the Skyrunners at %d" % [standing.standing("watch"),
				standing.standing("skyrunners")])
	var t := standing.row("temple")
	if t.get("next_title", "") != "Disciple" or int(t.get("next_standing", -1)) != 10 or int(t.get("next_skill", -1)) != 0:
		wrong.append("the Temple's first rung reads %s" % [t])

	# the talk: Maell won't teach a stranger, swears you in, then teaches
	var talk := Talk.new()
	talk.load_all()
	talk.standing = standing
	var steel_craft := Craft.new()
	steel_craft.bind(sim)
	talk.craft = steel_craft
	if standing.faction_of(MAELL) != "temple" or standing.faction_of(VENN) != "merchants":
		wrong.append("Maell's guild is %s and Venn's %s" % [standing.faction_of(MAELL), standing.faction_of(VENN)])
	var topics := talk.topics_for(MAELL)
	if topics.has(Talk.LESSON):
		wrong.append("Maell teaches a stranger")
	if not topics.has(Standing.JOIN) or talk.title_of(Standing.JOIN) != "Take the disciple's oath":
		wrong.append("Maell's list is %s, the oath reads %s" % [topics, talk.title_of(Standing.JOIN)])
	var got := talk.ask(MAELL, Standing.JOIN)
	if not got.get("ranked", false) or not String(got["text"]).contains("YOU ARE A DISCIPLE OF THE TEMPLE OF THE FLAME.") \
			or standing.standing("temple") != 12 or not standing.unlocked("temple", "teaching"):
		wrong.append("the oath said %s, the Temple's at %d" % [got.get("text", ""), standing.standing("temple")])
	topics = talk.topics_for(MAELL)
	if not topics.has(Talk.LESSON) or topics.has(Standing.JOIN):
		wrong.append("a Disciple's list off Maell is %s" % [topics])
	if not topics.has(Standing.RISE) or talk.title_of(Standing.RISE) != "Ask to be made Almsbearer":
		wrong.append("the next rung off Maell reads %s" % talk.title_of(Standing.RISE))
	got = talk.ask(MAELL, Standing.RISE)
	if got.get("ranked", false) or not String(got["text"]).contains("THEY WANT STANDING 28 WITH THE TEMPLE OF THE FLAME. YOU HAVE 12."):
		wrong.append("asking to climb at 12 said %s" % got.get("text", ""))
	got = talk.ask(MAELL, Talk.LESSON)
	if String(got.get("taught", "")).is_empty():
		wrong.append("a Disciple asked for a lesson and got %s" % got.get("text", ""))

	# Brann's counter: the Row's terms, and what you do there they hear about. Venn signs you on
	var trade := Trade.new()
	trade.bind(sim)
	trade.sheet = sheet
	trade.standing = standing
	talk.trade = trade
	var counter := trade.counter_of(BRANN)
	if counter.is_empty():
		wrong.append("Brann keeps no counter")
	trade.mark(counter, BRANN)
	if trade.guild_of(counter) != "merchants":
		wrong.append("Brann's counter is the %s's" % trade.guild_of(counter))
	var stranger := trade.guild_percent(counter)
	trade.settled(counter, 0)   # at their price
	trade.settled(counter, 1)   # a fair haggle
	if standing.standing("merchants") != 3:
		wrong.append("a deal at the asking and a fair one put the Row at %d, not 3" % standing.standing("merchants"))
	trade.settled(counter, 2)   # a hard one
	if standing.standing("merchants") != 2:
		wrong.append("a hard haggle left the Row at %d, not 2" % standing.standing("merchants"))
	if talk.title_of(Standing.JOIN) == "" or not talk.topics_for(VENN).has(Standing.JOIN):
		wrong.append("Venn doesn't offer the Row's roll: %s" % [talk.topics_for(VENN)])
	if talk.title_of(Standing.JOIN) != "Sign on: The Merchant Row":
		wrong.append("Venn's roll reads %s" % talk.title_of(Standing.JOIN))
	got = talk.ask(VENN, Standing.JOIN)
	if got.get("ranked", false) or not String(got["text"]).contains("THEY WANT STANDING 10 WITH THE MERCHANT ROW. YOU HAVE 2."):
		wrong.append("signing on at 2 said %s" % got.get("text", ""))
	standing.add("merchants", 8)
	got = talk.ask(VENN, Standing.JOIN)
	if not got.get("ranked", false) or not standing.member("merchants"):
		wrong.append("signing on at 10 said %s" % got.get("text", ""))
	if trade.guild_percent(counter) >= stranger:
		wrong.append("a Stallkeep's percent at Brann's is %d, a stranger's was %d" % [trade.guild_percent(counter), stranger])

	# the mirror: the Watch warms, the Skyrunners cool by half
	standing.add("watch", 10)
	if standing.standing("watch") != 15 or standing.standing("skyrunners") != -5:
		wrong.append("ten with the Watch left it %d and the Skyrunners %d" % [standing.standing("watch"),
				standing.standing("skyrunners")])

	# through a door
	var kept := standing.keep()
	var after := Standing.new()
	after.start = {"origin": "hesk"}
	after.take(kept)
	after.bind(sim)
	var r := after.row("temple")
	if not r.get("member", false) or r.get("title", "") != "Disciple" or after.standing("skyrunners") != -5 \
			or after.standing("merchants") != standing.standing("merchants"):
		wrong.append("through a door: the Temple %s, the Skyrunners %d" % [r, after.standing("skyrunners")])
	var hesk := Standing.new()
	hesk.start = {"origin": "hesk"}
	hesk.bind(sim)
	if hesk.standing("watch") != 0 or hesk.member("temple"):
		wrong.append("Hesk starts the Watch at %d" % hesk.standing("watch"))

	# the sheet's column (Hesk had the sim last, so the one through the door takes it back)
	after.bind(sim)
	var panel := SheetPanel.new()
	panel.sheet = sheet
	panel.standing = after
	panel.trade = trade
	root.add_child(panel)
	await process_frame
	var col: Array = panel.columns()[2]
	var lines: Array = []
	for row: Dictionary in col:
		if row.has("name"):
			lines.append("%s|%s" % [String(row["name"]).strip_edges(), row["value"]])
	for want: String in ["TEMPLE OF THE FLAME|12", "DISCIPLE|NEXT AT 28", "WATCH|15", "OUTSIDE|TAKEN ON AT 10",
			"SKYRUNNERS|-5", "STALLKEEP|NEXT AT 30"]:
		if not lines.has(want):
			wrong.append("the sheet's standing has no %s: %s" % [want, lines])
	_done()


func _done() -> void:
	if wrong.is_empty():
		print("standing check: ok")
		quit(0)
	else:
		for w in wrong:
			print("standing check: " + w)
		quit(1)
