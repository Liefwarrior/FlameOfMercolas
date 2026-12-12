extends SceneTree
## Does waiting, sleeping and lying up work? No cell, no art: the wait page's rows and rules, the
## Mission's end bunk being a Disciple's, the bedroll and the basin, and the page itself.
##
##     godot --headless --path godot --script res://tools/rest_check.gd
##
## The page is every hour round the clock and lands on the top of the one it says. It won't open
## onto anything but standing still somewhere safe: not from the floor, not with your fists up, not
## with somebody awake and close. The end bunk is NO BED HERE IS YOURS till Maell's oath, and a
## bedroll mends you whole for an hour and won't while you're whole already.
## Says "rest check: ok" or what was wrong, exit 1 if anything was.

const Bridge := preload("res://game/sim_bridge.gd")

const MAELL := {"who": "maell", "job": "clergy", "call": "Priest of the Flame", "teaches": true, "known": true}

var wrong: PackedStringArray = []
var _chose: Array = []


func _init() -> void:
	_run.call_deferred()


func _run() -> void:
	var rest := Rest.new()

	# the clock: a row is the hour you'd get up at, its name, and how far off
	var r1 := Rest.row(5.4, 1)
	if r1["text"] != "06:00  Dawn" or r1["right"] != "1 hour" or int(r1["hours"]) != 1:
		wrong.append("an hour on from 05:24 reads %s" % [r1])
	var r24 := Rest.row(23.9, 13)
	if r24["text"] != "12:00  Noon" or r24["right"] != "13 hours":
		wrong.append("thirteen on from 23:54 reads %s" % [r24])
	if Rest.target(22.5, 3) != 1 or Rest.seconds_to(22.5, 1) != 9000 or Rest.seconds_to(6.0, 6) != 86400:
		wrong.append("the clock's sums are off: %d, %d, %d" % [Rest.target(22.5, 3), Rest.seconds_to(22.5, 1),
				Rest.seconds_to(6.0, 6)])
	if Rest.woke(true, 6) != "SLEPT UNTIL 06:00." or Rest.woke(false, 18) != "WAITED UNTIL 18:00.":
		wrong.append("the page says %s and %s after" % [Rest.woke(true, 6), Rest.woke(false, 18)])

	# the raws: the end bunk, the Holdout's bedroll, the kept bed, the basin
	var bunk: Dictionary = _named(rest.beds("mission"), "end_bunk")
	var roll: Dictionary = _named(rest.beds("outfall"), "holdout_roll")
	var basin: Dictionary = _named(rest.beds("parlour"), "basin")
	if bunk.is_empty() or roll.is_empty() or basin.is_empty() or _named(rest.beds("drowned_hold"), "kept_bed").is_empty():
		wrong.append("the beds aren't all where they should be")

	# may you stand still here
	var steel := Steel.new()
	root.add_child(steel)
	var at := Vector3.ZERO
	if Rest.refusal(steel, at, true) != "":
		wrong.append("standing still on your own says %s" % Rest.refusal(steel, at, true))
	if Rest.refusal(steel, at, false) != Rest.AIR:
		wrong.append("off the ground says %s" % Rest.refusal(steel, at, false))
	steel.guarding = true
	if Rest.refusal(steel, at, true) != Rest.FISTS:
		wrong.append("with your guard up says %s" % Rest.refusal(steel, at, true))
	steel.guarding = false
	var man := Node3D.new()
	root.add_child(man)
	man.global_position = Vector3(4.0, 0.0, 0.0)
	steel.foes = [{"node": man, "awake": true, "dead": false, "kind": ""}]
	if Rest.refusal(steel, at, true) != Rest.ENEMY:
		wrong.append("a man awake four metres off says %s" % Rest.refusal(steel, at, true))
	steel.foes[0]["kind"] = "cutthroat"
	if Rest.refusal(steel, at, true) != Rest.KNIFE:
		wrong.append("a knife four metres off, under the ward, says %s" % Rest.refusal(steel, at, true))
	man.global_position = Vector3(7.0, 0.0, 0.0)
	if Rest.refusal(steel, at, true) != "":
		wrong.append("a man seven metres off is still too close: %s" % Rest.refusal(steel, at, true))
	steel.down = true
	if Rest.refusal(steel, at, true) != Rest.FLOOR:
		wrong.append("on the floor says %s" % Rest.refusal(steel, at, true))
	steel.down = false

	# lying up: not with him awake at seven metres, whole on the spot once he's down, not while whole
	steel.hp = 3
	steel.hp_max = 20
	var lay := Rest.lie(roll, steel, at)
	if lay["ok"] or lay["line"] != Rest.KNIFE or steel.hp != 3:
		wrong.append("the bedroll with a knife seven metres off: %s" % [lay])
	steel.foes[0]["dead"] = true
	lay = Rest.lie(roll, steel, at)
	if not lay["ok"] or int(lay["seconds"]) != 3600 or steel.hp != 20 \
			or lay["line"] != "AN HOUR ON A STRANGER'S BEDROLL. YOU GET UP WHOLE.":
		wrong.append("the bedroll: %s, %d health" % [lay, steel.hp])
	lay = Rest.lie(roll, steel, at)
	if lay["ok"] or lay["line"] != "YOU'RE WHOLE. THE BEDROLL CAN WAIT.":
		wrong.append("the bedroll when whole: %s" % [lay])
	steel.hp = 9
	man.global_position = Vector3(30.0, 0.0, 0.0)
	steel.foes = [{"node": man, "awake": true, "dead": false, "kind": "thin_fellow"}]
	lay = Rest.lie(basin, steel, at)
	if lay["ok"] or lay["line"] != "NOT WITH HIM IN THE ROOM.":
		wrong.append("the basin with him up: %s" % [lay])
	steel.foes.clear()
	lay = Rest.lie(basin, steel, at)
	if not lay["ok"] or int(lay["seconds"]) != 1200 or steel.hp != 20:
		wrong.append("the basin: %s, %d health" % [lay, steel.hp])

	# the end bunk is a Disciple's
	var sim := Bridge.open()
	if sim == null:
		print("rest check: no sim -- %s" % Bridge.why)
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
		wrong.append("the sim has no standings in it")
	elif Rest.whose(bunk, standing) != Rest.NOT_YOURS:
		wrong.append("a stranger's told %s at the end bunk" % Rest.whose(bunk, standing))
	else:
		var oath := standing.ask(Standing.JOIN, MAELL)
		if not oath.get("ok", false):
			wrong.append("Maell's oath didn't take: %s" % [oath])
		elif Rest.whose(bunk, standing) != "":
			wrong.append("a Disciple's told %s at the end bunk" % Rest.whose(bunk, standing))
	if Rest.whose(roll, null) != "":
		wrong.append("a stranger's bedroll is somebody's")

	# the page: every hour, twelve to a side, a pick says how many
	var front := Front.new()
	root.add_child(front)
	front.chose.connect(func(what: String, arg: Variant) -> void: _chose.append([what, arg]))
	front.hour = 5.4
	front.open_wait(false)
	if front.page() != "wait" or not front.point("hour.12") or front.point("hour.13"):
		wrong.append("the wait page is %s, with the wrong hours on its first side" % front.page())
	if front.point("later"):
		front.press()
	if not front.point("hour.13") or not front.point("hour.24"):
		wrong.append("the wait page's other side hasn't the later hours")
	front.point("hour.13")
	front.press()
	if _chose != [["wait", 13]]:
		wrong.append("picking thirteen hours sent %s" % [_chose])
	front.shut()
	_chose.clear()
	front.open_wait(true)
	front.point("hour.1")
	front.press()
	if front.page() != "sleep" or _chose != [["sleep", 1]]:
		wrong.append("the sleep page is %s and sent %s" % [front.page(), _chose])
	front.shut()
	front.no_wait = Rest.ENEMY
	front.ending = false
	front.open_pause()
	if not front.point("wait"):
		wrong.append("the pause page has no Wait on it")
	front.press()
	if front.page() != "wait":
		wrong.append("Wait off the pause page went to %s" % front.page())
	front.shut()
	front.hour = -1.0
	front.open_pause()
	if front.point("wait"):
		wrong.append("the pause page offers a wait with no clock behind it")
	front.shut()

	if wrong.is_empty():
		print("rest check: ok")
		quit(0)
	else:
		for w in wrong:
			print("rest check: %s" % w)
		quit(1)


func _named(rows: Array, name: String) -> Dictionary:
	for b: Dictionary in rows:
		if String(b.get("name", "")) == name:
			return b
	return {}
