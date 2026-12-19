extends SceneTree
## Are the wind, the water and the street's voices back (R17)? No cell, no art: the made air
## against the old mixer's numbers, the bark picker against voice_barks.json, and a street with a
## sailor, a pair of dockhands and a cutpurse in it.
##
##     godot --headless --path godot --script res://tools/voices_check.gd
##
## Says "voices check: ok" or what was wrong, exit 1 if anything was.

var wrong: PackedStringArray = []


func _init() -> void:
	_run.call_deferred()


func _near(a: float, b: float) -> bool:
	return absf(a - b) < 0.0001


func _run() -> void:
	_air()
	_picker()
	_street()
	await _sound()
	if wrong.is_empty():
		print("voices check: ok")
		quit(0)
	else:
		for w in wrong:
			print("voices check: ", w)
		quit(1)


# ---------------------------------------------------------------- the wind and the water
func _air() -> void:
	var h := Hiss.new(12345)
	h.want({"harbour": 1.0}, 1.0)
	if not (_near(h.target[0], 0.50) and _near(h.target[1], 0.22)):
		wrong.append("the quay by day wants %s, not water .50 and wind .22" % [h.target])
	h.want({"harbour": 1.0}, 0.0)
	if not (_near(h.target[0], 0.38) and _near(h.target[1], 0.40)):
		wrong.append("the quay by night wants %s, not water .38 and wind .40" % [h.target])
	h.want({"interior": 1.0}, 0.0)
	if not (_near(h.target[0], 0.0) and _near(h.target[1], 0.09)):
		wrong.append("a room at night wants %s, not the wind through the walls alone" % [h.target])
	h.want({"underground": 1.0}, 1.0)
	if not h.quiet():
		wrong.append("under the ward has made air in it")
	h.want({"harbour": 0.5, "interior": 0.5}, 1.0)
	if not (_near(h.target[0], 0.25) and _near(h.target[1], 0.135)):
		wrong.append("halfway through a door wants %s" % [h.target])

	# it ramps to what it's told in the old 0.08 s, and what it makes is the right size of sound
	h = Hiss.new(12345)
	h.want({"harbour": 1.0}, 1.0)
	var a := h.fill(int(Hiss.RATE * Hiss.RAMP) + 2)
	if not (_near(h.gain[0], 0.50) and _near(h.gain[1], 0.22)):
		wrong.append("after the ramp the air's at %s" % [h.gain])
	var sum := 0.0
	var peak := 0.0
	var b := h.fill(int(Hiss.RATE) * 2)
	for v: Vector2 in b:
		sum += v.x * v.x
		peak = maxf(peak, absf(v.x))
		if v.x != v.y:
			wrong.append("the made air isn't in the middle")
			break
	var rms := sqrt(sum / b.size())
	if rms < 0.005 or rms > 0.5 or peak >= 1.0:
		wrong.append("two seconds of the quay come out at rms %.4f, peak %.3f" % [rms, peak])
	# the same seed is the same sound, so a recording can be listened to twice
	var h2 := Hiss.new(12345)
	h2.want({"harbour": 1.0}, 1.0)
	var a2 := h2.fill(a.size())
	if a2 != a:
		wrong.append("one seed made two different sounds")
	# and quiet is quiet
	h.want({}, 1.0)
	h.fill(int(Hiss.RATE * Hiss.RAMP) + 2)
	var tail := h.fill(64)
	if not h.quiet() or tail[63] != Vector2.ZERO:
		wrong.append("the air won't go quiet when the bed goes")


## The made air on the real Sound, fed as it plays: on by the water, gone under the ward.
func _sound() -> void:
	Sound.start(self, {})
	await process_frame
	Sound.place("harbour", "")
	for i in 150:
		await process_frame
	var on := Sound.air_made()
	if float(on[0]) <= 0.1 or float(on[1]) <= 0.05:
		wrong.append("on the quay the made air's at %s" % [on])
	Sound.place("underground", "")
	for i in 240:
		await process_frame
	var off := Sound.air_made()
	if float(off[0]) > 0.0 or float(off[1]) > 0.0:
		wrong.append("under the ward the made air's still at %s" % [off])


# ---------------------------------------------------------------- the picker
func _picker() -> void:
	var v := Voices.new()
	if not v.load_all():
		wrong.append("nothing read out of %s" % Voices.FILE)
		return
	if Voices.chain("pass", "sailor", "maritime") != ["pass.sailor", "pass.maritime", "pass"]:
		wrong.append("a sailor's rungs are %s" % [Voices.chain("pass", "sailor", "maritime")])
	# a taproom's lines are a taproom's: a bunkhouse's landlord doesn't tell you to drink or not hover
	if Street.room_key("") != "pass.room" or Street.room_key("taphouse") != "pass.room":
		wrong.append("a taproom's passing lines come off %s" % Street.room_key("taphouse"))
	if Street.room_key("bunkhouse") != "pass.bunkhouse":
		wrong.append("a bunkhouse's passing lines come off %s" % Street.room_key("bunkhouse"))
	for kind: String in ["shop", "bunkhouse", "workshed", "house", "hut"]:
		for k: String in Voices.chain(Street.room_key(kind), "", "trade"):
			if k.begins_with("pass.room"):
				wrong.append("a %s borrows the taproom's lines (%s)" % [kind, k])
		# and each has something of its own to say, none of it about drink
		var own: Array = v.rows.get(Street.room_key(kind), [])
		if own.size() < 3 or own.any(func(r: String) -> bool: return r.to_lower().contains("drink") or r.to_lower().contains("cup")):
			wrong.append("a %s has %d passing lines of its own" % [kind, own.size()])
	if Voices.chain("pass", "", "serf") != ["pass.serf", "pass"]:
		wrong.append("a dockhand's rungs are %s" % [Voices.chain("pass", "", "serf")])
	if Voices.own_key("pass", "Petra Barnacre") != "pass.who.petra_barnacre":
		wrong.append("Petra's own lines are under %s" % Voices.own_key("pass", "Petra Barnacre"))
	for c: Array in [["Sailor", "sailor"], ["Carter's man", "carter"], ["Dockhand", ""], ["Ship's mate", ""]]:
		if v.type_of(String(c[0])) != String(c[1]):
			wrong.append("%s reads as the trade %s" % [c[0], v.type_of(String(c[0]))])
	# one mouth, one rung: a row, and the next look after it's said is a different row
	var first := v.pick(["pass.sailor"], "jack", "", 0.0)
	if not (v.rows["pass.sailor"] as Array).has(first):
		wrong.append("a sailor said %s" % first)
	v.spoke(Voices.Channel.PASS, "jack", first, 0.0)
	var again := v.pick(["pass.sailor"], "jack", "", 0.0)
	if again == first or again.is_empty():
		wrong.append("said lately and said again: %s" % again)
	# spend the rung and it falls to the next
	var spent := Voices.new()
	spent.load_all()
	for r: String in spent.rows["pass.sailor"]:
		spent.spoke(Voices.Channel.PASS, "x", r, 0.0)
	var fell := spent.pick(["pass.sailor", "pass.maritime"], "jack", "", 1.0)
	if not (spent.rows["pass.maritime"] as Array).has(fell):
		wrong.append("a spent sailor's cell didn't fall to the family's: %s" % fell)
	# two minutes on, the rows are free again
	if spent.pick(["pass.sailor"], "jack", "", Voices.ROW_MEMORY + 1.0).is_empty():
		wrong.append("the rows never come back")
	# the clocks
	if v.open(Voices.Channel.PASS, 11.0) or not v.open(Voices.Channel.PASS, 12.0):
		wrong.append("the passing line's clock isn't twelve seconds")
	if v.mouth_free(Voices.Channel.PASS, "jack", 119.0) or not v.mouth_free(Voices.Channel.PASS, "jack", 120.0):
		wrong.append("one mouth's clock isn't two minutes")
	# somebody's own lines are theirs
	if not v.pick(["pass.who.petra_barnacre"], "m", "Joss Ashenpier", 0.0).is_empty():
		wrong.append("somebody said Petra's line")
	if v.pick(["pass.who.petra_barnacre"], "m", "Petra Barnacre", 0.0).is_empty():
		wrong.append("Petra hasn't got her own line")
	# a victim's name goes in, and a row that wants one with nobody to name isn't said
	var named := v.pick(["react.serf.slew", "react.slew"], "w", "", 0.0, "Gerta")
	if named.is_empty() or named.contains("<victim>"):
		wrong.append("a killing seen came out as %s" % named)
	for k: String in v.rows:
		if k.begins_with("react.") and v.pick([k], "w", "", 0.0).contains("<victim>"):
			wrong.append("%s said <victim> out loud" % k)
	if Voices.hold("") != Voices.HOLD_MIN or Voices.hold("x".repeat(400)) != Voices.HOLD_MAX:
		wrong.append("a line's held for the wrong time")


# ---------------------------------------------------------------- a street
func _street() -> void:
	var world := Node3D.new()
	root.add_child(world)
	var player := CharacterBody3D.new()
	world.add_child(player)
	var cam := Camera3D.new()
	player.add_child(cam)
	var steel := Steel.open(player, cam, func(_a: Variant = null) -> void: pass, "voices_check", "Voices check")
	if steel == null:
		wrong.append("no sim -- %s" % SimBridge.why)
		return
	world.add_child(steel)
	var ring := Ring.new()
	ring.bind(steel.sim)
	var street := Street.new()
	street.ring = ring
	street.steel = steel
	street.namer = func(tags: Dictionary) -> String: return String(tags.get("call", "Somebody"))
	world.add_child(street)
	var at := func(x: float, z: float, yaw: float) -> Node3D:
		var n := Node3D.new()
		world.add_child(n)
		n.global_position = Vector3(x, 0, z)
		n.rotation.y = yaw
		return n
	var people := [
		{"node": at.call(0.0, 1.2, PI), "tags": {"id": "jack", "job": "maritime", "call": "Sailor"}, "beat": [], "yaw": 0.0},
		{"node": at.call(3.0, -3.0, 0.0), "tags": {"id": "hob", "job": "serf", "call": "Dockhand"}, "beat": [], "yaw": 0.0},
		{"node": at.call(3.6, -3.0, PI), "tags": {"id": "wat", "job": "serf", "call": "Stevedore"}, "beat": [], "yaw": 0.0},
		{"node": at.call(-1.0, 2.0, 0.0), "tags": {"id": "cut", "job": "wastrel", "call": "Cutpurse"}, "beat": [], "yaw": 0.0},
	]
	steel.add_foe(3, people[3]["node"], null, "the cutpurse", {}, null)
	street._people = people
	street._player = player
	street._outside = true
	street.tile = steel.tile
	street._look()
	street._who_moved()
	street._who_moved()
	street._saw_it()
	street.now = 100.0
	street._voice()
	var pass_rows: Array = []
	for k: String in Voices.chain("pass", "sailor", "maritime"):
		pass_rows.append_array(street.voices.rows.get(k, []))
	if not pass_rows.has(street.said) or not street._ambient:
		wrong.append("walking past the sailor got %s" % street.said)
	var said_pass := street.said
	# while that's up nobody talks over it, and when it's gone the dockhands are heard
	street.now += 1.0
	street._voice()
	if street.said != said_pass:
		wrong.append("somebody talked over the sailor: %s" % street.said)
	street._words_t = 0.0
	street.now += 5.0
	street._look()
	street._voice()
	var over: Array = street.voices.rows.get("overheard.serf", []) + street.voices.rows.get("overheard", [])
	if not over.has(street.said):
		wrong.append("the two dockhands said %s" % street.said)
	# you hit the cutpurse in front of them, and somebody says so, naming him
	street._words_t = 0.0
	steel.foes[0]["hp"] = int(steel.foes[0]["hp"]) - 3
	street.now += 1.0
	street._look()
	street._saw_it()
	street._voice()
	var seen: Array = []
	for k: String in ["react.maritime.struck", "react.serf.struck", "react.struck"]:
		for r: String in street.voices.rows.get(k, []):
			seen.append(r.replace("<victim>", "Cutpurse"))
	if not seen.has(street.said) or street._ambient:
		wrong.append("a blow in front of three people got %s" % street.said)
	# and right after it, the chatter keeps its mouth shut
	var after := street.said
	street._words_t = 0.0
	street.now += 2.0
	street._voice()
	if street.said != after:
		wrong.append("chatter straight after a blow: %s" % street.said)
	# crouched, the sailor has his back to you and says nothing
	var s2 := Street.new()
	s2.ring = ring
	s2.steel = steel
	world.add_child(s2)
	(people[0]["node"] as Node3D).rotation.y = 0.0
	s2._people = [people[0]]
	s2._player = player
	s2.tile = steel.tile
	s2.crouched = true
	s2._look()
	s2.now = 500.0
	s2._voice()
	if not s2.said.is_empty():
		wrong.append("a sailor with his back to you greeted you crouched: %s" % s2.said)
	s2.woman = true
	if not s2._not_for_you("There he is.") or s2._not_for_you("Mind the rope."):
		wrong.append("the lines that call you he aren't kept from a woman")
