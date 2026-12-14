extends SceneTree
## Is the sim that's been built the one these scripts can talk to?
##
##     godot --headless --path godot --script res://tools/sim_check.gd
##
## Hands it a map small enough to check by hand -- three squares of floor, the third a ramp,
## three more a level up -- and asks the things the game asks. Then the fight's rules: the
## numbers the rhythm runs on, the wind pool, and a few hundred blows whose answers are known
## from the roll (a knife does 11 to 13, twice that thrown hard, and misses one roll in eight
## on a full pool). Then the cast's: the shelf out of the raws, the order a priest hands craftings
## over in, what each costs, and a few hundred casts whose answers are known from the roll.
## Then the ring's: the four faces out of the raws, what each one carries, whose name a seen act
## goes down under, what takes a face off you, and the save image there and back.
## Then the counter's: buying and selling at Brann's and Fenner's, the load, the haggle slider,
## a day's restock, and the pack and the shelves saved and back.
## tools/build_sim.ps1 runs this last. Says "sim check: ok" or what was wrong, and exits 1 if anything was.

const Bridge := preload("res://game/sim_bridge.gd")   # by path, so this runs before any import has
# the sim's own numbers (content::TileForm, and what step_band says for "no")
const O := 1
const F := 2
const R := 4
const NONE := -9999


func _init() -> void:
	var wrong: PackedStringArray = []
	var sim := Bridge.open()
	if sim == null:
		print("sim check: no sim -- %s" % Bridge.why)
		quit(1)
		return
	# 6 east, 3 south, 4 up. The row that matters is south = 1.
	var sx := 6
	var sy := 3
	var sz := 4
	var forms := PackedByteArray()
	forms.resize(sx * sy * sz)
	forms.fill(O)
	for x in 3:
		forms[x + 1 * sx + 0 * sx * sy] = R if x == 2 else F
	for x in range(3, 6):
		forms[x + 1 * sx + 1 * sx * sy] = F
	var stands := int(sim.call("load_map", sx, sy, sz, forms))
	if stands != 6:
		wrong.append("it stands on %d squares of 6" % stands)
	var asks := [
		[[0, 1, 0, 1, 1], 0, "along the flat"],
		[[2, 1, 0, 3, 1], 1, "up off the ramp"],
		[[3, 1, 1, 2, 1], 0, "back down onto it"],
		[[1, 1, 0, 1, 0], NONE, "onto a square with no floor"],
		[[0, 1, 0, -1, 1], NONE, "off the edge of the map"],
	]
	for a: Array in asks:
		var got := int(sim.callv("step_band", a[0]))
		if got != a[1]:
			wrong.append("%s: step_band%s said %d, should be %d" % [a[2], a[0], got, a[1]])
	if int(sim.call("standable", 4, 1, 1)) != 1 or int(sim.call("standable", 4, 1, 0)) != 0:
		wrong.append("standable is wrong about the upper floor")
	var way: PackedInt32Array = sim.call("find", 0, 1, 0, 5, 1, 1, 0)
	if int(sim.call("found")) != 1 or way != PackedInt32Array([1, 1, 0, 2, 1, 0, 3, 1, 1, 4, 1, 1, 5, 1, 1]):
		wrong.append("find went %s" % [way])
	sim.call("find", 0, 1, 0, 0, 0, 0, 0)
	if int(sim.call("found")) != 0:
		wrong.append("find found a way to a square nobody can stand on")
	wrong.append_array(_the_fight(sim))
	wrong.append_array(_the_cast(sim))
	wrong.append_array(_the_ring(sim))
	wrong.append_array(_the_counter(sim))
	# made and dropped a lot of times: Godot counts these, and a miscount shows up as a crash
	# here or as leaks in --verbose
	for i in 2000:
		var other := Bridge.open()
		other.call("load_map", sx, sy, sz, forms)
	if wrong.is_empty():
		print("sim check: ok (abi %d)" % int(sim.call("abi")))
	else:
		print("sim check: WRONG\n  " + "\n  ".join(wrong))
	sim = null
	quit(0 if wrong.is_empty() else 1)


## The fight's rules, asked the way game/steel.gd asks them.
func _the_fight(sim: Object) -> PackedStringArray:
	var wrong: PackedStringArray = []
	var rules: PackedInt32Array = sim.call("rules")
	var known := {0: 60, 1: 15, 2: 36, 3: 256, 4: 512, 5: 320, 6: 54, 10: 320, 12: 66, 23: 900}
	if rules.size() != 24:
		wrong.append("rules() gave %d numbers, the scripts name 24" % rules.size())
		return wrong
	for i: int in known:
		if rules[i] != known[i]:
			wrong.append("rule %d is %d, should be %d" % [i, rules[i], known[i]])
	var under: PackedInt32Array = sim.call("under_rules")
	if under.size() != 25 or under[0] != 6 or under[1] != 2 or under[3] != 90 or under[7] != 36 \
			or under[8] != 30 or under[10] != 90 or under[14] != 90 or under[19] != 48 or under[20] != 40 \
			or under[21] != 54 or under[23] != 768 or under[24] != 4:
		wrong.append("the Outfall's clock is %s" % [under])
	var wind: PackedInt32Array = sim.call("wind_reset", 40, 40, 40)
	if wind != PackedInt32Array([160, 160, 0, 320]):
		wrong.append("a base sheet's wind is %s" % [wind])
	if int(sim.call("wind_spend", 10)) != 320:
		wrong.append("a swing off a full pool wasn't powered by a full pool")
	wind = sim.call("wind_step", 0, 0)
	if wind[0] != 150 or wind[3] >= 320:
		wrong.append("ten points spent left %s" % [wind])
	if int(sim.call("melee_bonus")) != 0:
		wrong.append("a base sheet's arm adds something")
	if int(sim.call("draw", 7, 1, 2, 3)) != int(sim.call("draw", 7, 1, 2, 3)) \
			or int(sim.call("draw", 7, 1, 2, 3)) == int(sim.call("draw", 7, 1, 2, 4)):
		wrong.append("draw isn't a function of its four numbers")
	var missed := 0
	var hards := 0
	for i in 400:
		var roll := int(sim.call("draw", 20261212, 0, 9, i))
		var open: PackedInt32Array = sim.call("strike", 4, 24, 24, roll, 0, 320, 256, -1)
		var hard: PackedInt32Array = sim.call("strike", 4, 24, 24, roll, 0, 320, 512, -1)
		var caught: PackedInt32Array = sim.call("strike", 4, 24, 24, roll, 0, 320, 256, 0)
		var should_miss := (roll & 7) == 0
		if (open[0] == 0) != should_miss:
			wrong.append("roll %d: landed %d" % [roll, open[0]])
			break
		if should_miss:
			missed += 1
			if open[1] != 0 or open[2] != 24:
				wrong.append("a miss did %d" % open[1])
				break
			continue
		if open[1] < 11 or open[1] > 13 or open[2] != 24 - open[1] or open[6] != 0:
			wrong.append("a knife did %s" % [open])
			break
		if hard[1] != open[1] * 2 or hard[4] != (1 if hard[1] >= 24 else 0):
			wrong.append("a knife thrown hard did %s against %s" % [hard, open])
			break
		if caught[6] != 1 or caught[1] < 1 or caught[1] >= open[1] or caught[2] != 24 - caught[1]:
			wrong.append("a guard kept %s of %s" % [caught, open])
			break
		var swing: PackedInt32Array = sim.call("npc_swing", roll, 0)
		hards += swing[0]
		if swing[2] != (30 if swing[0] == 1 else 18):
			wrong.append("an NPC's tell ran %d steps" % swing[2])
			break
	if missed < 25 or missed > 80:
		wrong.append("%d of 400 full-wind swings missed, wants about 50" % missed)
	if hards < 25 or hards > 100:
		wrong.append("%d of 400 NPC swings came hard, wants about 60" % hards)
	return wrong


## The cast's rules, asked the way game/craft.gd and game/steel.gd ask them.
func _the_cast(sim: Object) -> PackedStringArray:
	var wrong: PackedStringArray = []
	var raws := ProjectSettings.globalize_path("res://").path_join("../content/raws/spells")
	var shelf := 0
	for file: String in ["spells.json", "spells_core.json"]:
		var text := FileAccess.get_file_as_string(raws.path_join(file))
		if text.is_empty():
			wrong.append("no %s to put on the shelf" % file)
			return wrong
		shelf = int(sim.call("craft_load", text.to_utf8_buffer()))
	if shelf != 15:
		wrong.append("the shelf holds %d craftings, the raws have 15" % shelf)
	if int(sim.call("craft_find", "no_such_crafting".to_utf8_buffer())) != -1:
		wrong.append("craft_find found a crafting nobody wrote")
	# what a priest hands a beginner, in the order he hands it: cheapest link first
	var first := ["steady_the_hand", "sting", "lantern_wisp", "warm_the_hands", "draw_the_chill"]
	var at := {}
	for id: String in first:
		at[id] = int(sim.call("craft_find", id.to_utf8_buffer()))
	var offer: PackedInt32Array = sim.call("craft_offer", 0)
	var want := PackedInt32Array()
	for id: String in first:
		want.append(at[id])
	if offer != want:
		wrong.append("a beginner is offered %s, should be %s" % [offer, want])
	if (sim.call("craft_offer", 3) as PackedInt32Array).size() != 15:
		wrong.append("a level-three hand isn't offered the whole shelf")
	# [min_level, cooldown, shape, range, difficulty, wind, refusal, parts, then five a part]
	var odds := {"steady_the_hand": 69, "sting": 65, "lantern_wisp": 63}
	var hard := {"steady_the_hand": 3, "sting": 5, "lantern_wisp": 6}
	for id: String in hard:
		var row: PackedInt32Array = sim.call("craft", at[id])
		if row.size() != 8 + 5 * row[7] or row[4] != hard[id] or row[5] != 5 or row[6] != 0:
			wrong.append("%s reads %s" % [id, row])
	var wisp: PackedInt32Array = sim.call("craft", at["lantern_wisp"])
	if wisp.size() < 13 or wisp[8] != 3 or wisp[9] != 2 or wisp[11] != 600 or wisp[12] != 17:
		wrong.append("the wisp's light reads %s" % [wisp])
	if (sim.call("craft", at["warm_the_hands"]) as PackedInt32Array)[6] != 2:
		wrong.append("warming the hands isn't refused, and nothing here reads a body's heat")
	var rules: PackedInt32Array = sim.call("cast_rules")
	if rules != PackedInt32Array([10, 1, 30, 60]):
		wrong.append("the cast's clock is %s" % [rules])
	# [outcome, chance, cooldown, points, max, winded, term]: off a full pool every time
	for id: String in odds:
		var slipped := 0
		for roll in 400:
			sim.call("wind_reset", 40, 40, 40)
			var r: PackedInt32Array = sim.call("cast", at[id], 0, roll)
			var should_slip: bool = roll % 100 >= odds[id]
			if r.size() != 7 or r[1] != odds[id] or (r[0] == 1) != should_slip or r[0] > 1:
				wrong.append("%s on roll %d: %s, wants a chance of %d" % [id, roll, r, odds[id]])
				break
			if r[3] != 155 or r[2] != (30 if should_slip else (sim.call("craft", at[id]) as PackedInt32Array)[1]):
				wrong.append("%s on roll %d cost %s" % [id, roll, r])
				break
			slipped += 1 if should_slip else 0
		if slipped != 4 * (100 - odds[id]):
			wrong.append("%s slipped %d times in 400, wants %d" % [id, slipped, 4 * (100 - odds[id])])
	# no wind: said so, and nothing taken
	sim.call("wind_reset", 40, 40, 40)
	sim.call("wind_spend", 158)
	var dry: PackedInt32Array = sim.call("cast", at["sting"], 0, 0)
	if dry[0] != 2 or dry[3] != 2:
		wrong.append("a cast on an empty pool gave %s" % [dry])
	if (sim.call("cast", at["warm_the_hands"], 0, 0) as PackedInt32Array)[0] != 3:
		wrong.append("a crafting nothing reads was opened anyway")
	# a tuning moves the sheet by what's held, two at the most, and comes back off clean
	sim.call("wind_reset", 40, 40, 40)
	var tuned: PackedInt32Array = sim.call("tune", 0, 1, 0, 0)
	if tuned[1] != 161:
		wrong.append("one point of agility made the pool %s" % [tuned])
	tuned = sim.call("tune", 9, 9, 9, 9)
	if tuned[1] != 168:
		wrong.append("nine points of everything made the pool %s, the cap is two" % [tuned])
	tuned = sim.call("tune", 0, 0, 0, 0)
	if tuned[1] != 160 or tuned[0] > 160:
		wrong.append("letting go left the pool at %s" % [tuned])
	return wrong


## The Ring of Illusion: persona.hpp's one rule, asked the way game/ring.gd asks it.
func _the_ring(sim: Object) -> PackedStringArray:
	var wrong: PackedStringArray = []
	var text := FileAccess.get_file_as_string(
			ProjectSettings.globalize_path("res://").path_join("../content/raws/persona/guises.json"))
	if text.is_empty():
		wrong.append("no guises.json to cut the faces from")
		return wrong
	if not sim.has_method("faces_load"):
		wrong.append("this sim has no ring in it")
		return wrong
	if int(sim.call("faces_load", text.to_utf8_buffer())) != 4:
		wrong.append("the ring holds something other than four faces")
		return wrong
	# [face, fits (a bit to an act), frisked, the Watch's own, posture], in the raws' order
	var rows := [
		[1, (1 << 6) | (1 << 2) | (1 << 5), 1, 0, 0],   # dockhand: brawl, smuggle, roofrun
		[2, (1 << 6) | (1 << 7) | (1 << 4), 0, 1, 1],   # watchman: brawl, steel, extort. The street parts
		[3, 0, 0, 0, 2],                                # priest: nothing. Heads bow
		[4, (1 << 3) | (1 << 2), 1, 0, 0],              # shopkeeper: fence, smuggle
	]
	for i in rows.size():
		if sim.call("face_row", i) != PackedInt32Array(rows[i]):
			wrong.append("face %d reads %s" % [i, sim.call("face_row", i)])
	if not (sim.call("face_row", 4) as PackedInt32Array).is_empty():
		wrong.append("there's a fifth face")
	if sim.call("street_rules") != PackedInt32Array([6, 10, 8, 100, 60, 20, 300, 12]):
		wrong.append("the Watch's numbers for the street are %s" % [sim.call("street_rules")])
	# no face: a seen act is yours, an unseen one is nobody's, and nothing's kept
	if int(sim.call("face")) != 0 or not (sim.call("faces_keep") as PackedInt32Array).is_empty():
		wrong.append("a ring nobody's turned has a face up, or something to save")
	var v: PackedInt32Array = sim.call("street_act", 7, 10, 1, 0)
	if v != PackedInt32Array([2, 0, 0, 0]):
		wrong.append("steel in your own face, seen: %s" % [v])
	v = sim.call("street_act", 7, 10, 0, 0)
	if v != PackedInt32Array([0, 0, 0, 0]):
		wrong.append("steel nobody saw: %s" % [v])
	# a face the ring doesn't have is refused
	if int(sim.call("put_face", 3)) != 3 or int(sim.call("put_face", 9)) != 3 or int(sim.call("put_face", 0)) != 0:
		wrong.append("put_face took a face that isn't one, or wouldn't give yours back")
	# the ward cools from when a face is first heard of: a point every 300 seconds
	sim.call("faces_cool", 1000)
	sim.call("put_face", 2)
	v = sim.call("street_act", 7, 10, 1, 0)
	if v != PackedInt32Array([1, 0, 2, 10]) or int(sim.call("face")) != 2:
		wrong.append("a watchman's coat with steel out: %s" % [v])
	sim.call("faces_cool", 1900)
	if sim.call("face_heat", 2) != PackedInt32Array([7, 0, 0]):
		wrong.append("900 seconds on, the watchman's face has %s on it" % [sim.call("face_heat", 2)])
	sim.call("faces_cool", 2199)
	if (sim.call("face_heat", 2) as PackedInt32Array)[0] != 7:
		wrong.append("the ward forgot a point a second early")
	# paper at sixty, and it stays out till the face is back under twenty
	for n in 6:
		v = sim.call("street_act", 7, 10, 1, 0)
	if sim.call("face_heat", 2) != PackedInt32Array([67, 1, 0]):
		wrong.append("67 on the watchman's face reads %s" % [sim.call("face_heat", 2)])
	# the image of that, into another sim and back out the same
	var kept: PackedInt32Array = sim.call("faces_keep")
	var other := Bridge.open()
	other.call("faces_load", text.to_utf8_buffer())
	if kept.is_empty() or int(other.call("faces_take", PackedByteArray(Array(kept)))) != 1 \
			or int(other.call("face")) != 2 or other.call("face_heat", 2) != PackedInt32Array([67, 1, 0]) \
			or other.call("faces_keep") != kept:
		wrong.append("the persona didn't come back out of its own save image")
	if int(other.call("faces_take", PackedByteArray([7, 7, 7]))) != 0 or int(other.call("face")) != 2:
		wrong.append("a save image that's rubbish was taken, or broke what was there")
	if int(other.call("faces_take", PackedByteArray())) != 1 or int(other.call("face")) != 0:
		wrong.append("an empty image isn't a ring nobody's turned")
	# a killing fits no coat: yours, and the face is gone
	v = sim.call("street_act", 8, 0, 1, 0)
	if v != PackedInt32Array([2, 1, 2, 67]) or int(sim.call("face")) != 0:
		wrong.append("a killing in a watchman's coat: %s" % [v])
	if (sim.call("face_heat", 0) as PackedInt32Array)[2] != 1:
		wrong.append("a face came off and nobody counted it")
	# a priest's white carries nothing at all
	sim.call("put_face", 3)
	v = sim.call("street_act", 7, 10, 1, 0)
	if v != PackedInt32Array([2, 1, 3, 0]) or int(sim.call("face")) != 0:
		wrong.append("steel in a priest's white: %s" % [v])
	# a dockhand brawls and nobody blinks -- till a priest is watching
	sim.call("put_face", 1)
	v = sim.call("street_act", 6, 4, 1, 0)
	if v != PackedInt32Array([1, 0, 1, 4]):
		wrong.append("a dockhand in a brawl: %s" % [v])
	v = sim.call("street_act", 6, 4, 1, 1)
	if v != PackedInt32Array([2, 2, 1, 4]) or int(sim.call("face")) != 0:
		wrong.append("a dockhand in a brawl with a priest looking: %s" % [v])
	if (sim.call("face_heat", 0) as PackedInt32Array)[2] != 3:
		wrong.append("three faces came off and the count is %s" % [sim.call("face_heat", 0)])
	# and with nobody looking, nothing is anybody's
	sim.call("put_face", 3)
	v = sim.call("street_act", 7, 10, 0, 1)
	if v != PackedInt32Array([0, 0, 3, 0]) or int(sim.call("face")) != 3:
		wrong.append("steel in a priest's white with nobody there: %s" % [v])
	sim.call("faces_take", PackedByteArray())
	# G2: the Skyrunner's face, out of guises_extra.json, is the one a wire in a lock fits
	var doc: Dictionary = JSON.parse_string(text)
	var more: Dictionary = JSON.parse_string(FileAccess.get_file_as_string(
			ProjectSettings.globalize_path("res://").path_join("../content/raws/persona/guises_extra.json")))
	(doc["guises"] as Array).append_array(more.get("guises", []))
	if int(sim.call("faces_load", JSON.stringify(doc).to_utf8_buffer())) != 5 \
			or sim.call("face_row", 4) != PackedInt32Array([5, (1 << 9) | (1 << 5), 1, 0, 0]):
		wrong.append("the skyrunner's face reads %s" % [sim.call("face_row", 4)])
	sim.call("put_face", 5)
	v = sim.call("street_act", 9, 10, 1, 0)
	if v != PackedInt32Array([1, 0, 5, 10]) or int(sim.call("face")) != 5:
		wrong.append("a skyrunner's wire in a lock, seen: %s" % [v])
	sim.call("put_face", 1)
	v = sim.call("street_act", 9, 10, 1, 0)
	if int(v[1]) == 0 or int(sim.call("face")) != 0:
		wrong.append("a dockhand's wire in a lock, seen, and the face stayed: %s" % [v])
	kept = sim.call("faces_keep")
	other = Bridge.open()
	other.call("faces_load", JSON.stringify(doc).to_utf8_buffer())
	if int(other.call("faces_take", PackedByteArray(Array(kept)))) != 1 or other.call("face_heat", 5) != sim.call("face_heat", 5):
		wrong.append("the skyrunner's heat didn't come back out of a save image")
	sim.call("faces_take", PackedByteArray())
	sim.call("faces_load", text.to_utf8_buffer())
	return wrong


## The counter: what you carry, your purse, and the ward's shelves, priced the sim's own way
## (shops.hpp, barter.hpp), asked the way a trade panel asks.
func _the_counter(sim: Object) -> PackedStringArray:
	var wrong: PackedStringArray = []
	var raws := ProjectSettings.globalize_path("res://").path_join("../content/raws")
	var items := FileAccess.get_file_as_string(raws.path_join("items/items.json"))
	var shops := FileAccess.get_file_as_string(raws.path_join("shops/shops.json"))
	if items.is_empty() or shops.is_empty():
		wrong.append("no items.json or shops.json to stock the counters from")
		return wrong
	if not sim.has_method("shelf"):
		wrong.append("this sim has no counters in it")
		return wrong
	if int(sim.call("items_load", items.to_utf8_buffer())) != 23 or int(sim.call("shops_load", shops.to_utf8_buffer())) != 3:
		wrong.append("the raws didn't come in as 23 things and 3 counters")
		return wrong
	var lantern := int(sim.call("item_find", "lantern".to_utf8_buffer()))
	var dagger := int(sim.call("item_find", "dagger".to_utf8_buffer()))
	var rope := int(sim.call("item_find", "rope".to_utf8_buffer()))
	var branns := int(sim.call("shop_find", "branns".to_utf8_buffer()))
	var fenners := int(sim.call("shop_keeper", "fenner".to_utf8_buffer()))
	if lantern < 0 or dagger < 0 or rope < 0 or int(sim.call("item_find", "nothing".to_utf8_buffer())) != -1:
		wrong.append("item_find lost a lantern, a dagger or a rope, or found nothing")
		return wrong
	if branns < 0 or fenners != int(sim.call("shop_find", "fenners".to_utf8_buffer())) \
			or int(sim.call("shop_keeper", "nobody".to_utf8_buffer())) != -1:
		wrong.append("Brann's or Fenner's counter can't be found, or a nobody keeps one")
		return wrong
	# a lantern: 30 drams, 9 royals, carried in no slot, gear (category 3)
	var v: PackedInt32Array = sim.call("item", lantern)
	if v.size() != 13 or v[0] != 30 or v[1] != 9 or v[2] != 0 or v[12] != 3:
		wrong.append("the lantern reads %s" % [v])
	# Brann's shelf starts three deep, marked at the lantern's own 9 to a stranger, 18 percent
	# over to somebody he's cold on (9 x 118, rounded: 11)
	v = sim.call("shelf", branns, 2, 0, 0, 0)
	if v.size() != 20 or v.slice(0, 3) != PackedInt32Array([lantern, 3, 9]):
		wrong.append("Brann's shelf to a stranger reads %s" % [v])
	if (sim.call("shelf", branns, 1, 0, 0, 0) as PackedInt32Array)[2] != 11:
		wrong.append("Brann cold on you marks the lantern at %d" % (sim.call("shelf", branns, 1, 0, 0, 0) as PackedInt32Array)[2])
	# nothing in the purse: no lantern, nothing moves
	if sim.call("buy", branns, lantern, 9) != PackedInt32Array([2, 0]) or not (sim.call("pack") as PackedInt32Array).is_empty():
		wrong.append("a lantern went out on an empty purse")
	if int(sim.call("purse", -1)) != -1 or int(sim.call("purse", 20)) != 20:
		wrong.append("the purse went under nothing, or wouldn't take 20")
	# 20 in it: the lantern's yours, 11 left, and the shelf is one down
	if sim.call("buy", branns, lantern, 9) != PackedInt32Array([0, 11]) \
			or sim.call("pack") != PackedInt32Array([lantern, 1, 0, 0]) \
			or (sim.call("shelf", branns, 2, 0, 0, 0) as PackedInt32Array)[1] != 2:
		wrong.append("buying the lantern: %s, pack %s" % [sim.call("buy", branns, lantern, 9), sim.call("pack")])
	if (sim.call("buy", fenners, lantern, 9) as PackedInt32Array)[0] != 4:
		wrong.append("Fenner sold a lantern he hasn't got")
	# 160 drams and two a point of might (40 on a sheet nobody's rolled): fifty ropes won't go
	if sim.call("pack_load") != PackedInt32Array([30, 240, 256, 0]) \
			or sim.call("pack_give", rope, 50, 0) != PackedInt32Array([1, 0]):
		wrong.append("the load reads %s, or fifty ropes went on" % [sim.call("pack_load")])
	# Brann doesn't buy. Fenner pays half: a 14-royal dagger is 7 to a stranger, 10 at the most
	# (one under the least he'd ever sell it for)
	if (sim.call("sell", branns, lantern, 9) as PackedInt32Array)[0] != 3 or not (sim.call("pawn", branns, 2, 0, 0, 0, 0) as PackedInt32Array).is_empty():
		wrong.append("Brann bought something")
	sim.call("pack_give", dagger, 1, 0)
	v = sim.call("pawn", fenners, 2, 0, 0, 0, 0)
	if v.slice(0, 6) != PackedInt32Array([dagger, 1, 0, 0, 7, 10]):
		wrong.append("Fenner on a dagger: %s" % [v])
	# worn, it's not for sale; off again, it sells and goes on his shelf (three to four)
	if int(sim.call("pack_wear", dagger)) != 1 or (sim.call("sell", fenners, dagger, 7) as PackedInt32Array)[0] != 2:
		wrong.append("a dagger in your hand went over the counter")
	if int(sim.call("pack_bare", 1)) != dagger or sim.call("sell", fenners, dagger, 7) != PackedInt32Array([0, 18]):
		wrong.append("the dagger didn't come off and sell for 7")
	v = sim.call("shelf", fenners, 2, 0, 0, 0)
	for i in range(0, v.size(), 4):
		if v[i] == dagger and v[i + 1] != 4:
			wrong.append("Fenner's shelf has %d daggers after one sold to him" % v[i + 1])
	# a lifted one: Fenner won't touch it (SaleCheck 1), and it can't be sold over his head
	sim.call("pack_give", dagger, 1, 1)
	v = sim.call("pawn", fenners, 2, 0, 0, 0, 0)
	if v.slice(0, 6) != PackedInt32Array([dagger, 1, 1, 1, 0, 0]):
		wrong.append("Fenner on a lifted dagger: %s" % [v])
	sim.call("pack_drop", dagger, 1)
	# the slider: at nought it's his price, at fifty 8 and hard won, past his reach of 55 no deal
	if sim.call("haggle", 1, 9, 0, 2, 0, 0, 0, 0) != PackedInt32Array([1, 9, 55, 0, 9, 7]) \
			or sim.call("haggle", 1, 9, 0, 2, 0, 0, 0, 50) != PackedInt32Array([1, 8, 55, 2, 9, 7]) \
			or (sim.call("haggle", 1, 9, 0, 2, 0, 0, 0, 100) as PackedInt32Array)[0] != 0:
		wrong.append("haggling a 9-royal lantern: %s %s %s" % [sim.call("haggle", 1, 9, 0, 2, 0, 0, 0, 0),
				sim.call("haggle", 1, 9, 0, 2, 0, 0, 0, 50), sim.call("haggle", 1, 9, 0, 2, 0, 0, 0, 100)])
	# day one tops Brann's shelves up a unit a row, and day one twice does nothing
	if int(sim.call("restock", 1, 5)) <= 0 or int(sim.call("restock", 1, 5)) != 0 \
			or (sim.call("shelf", branns, 2, 0, 0, 0) as PackedInt32Array)[1] != 3:
		wrong.append("the day's restock didn't put Brann's lantern back")
	# the pack and the shelves into another sim and back out the same
	var other := Bridge.open()
	other.call("items_load", items.to_utf8_buffer())
	other.call("shops_load", shops.to_utf8_buffer())
	var kept: PackedInt32Array = sim.call("pack_keep")
	var shelves: PackedInt32Array = sim.call("shelves_keep")
	if int(other.call("pack_take", PackedByteArray(Array(kept)))) != 1 or other.call("pack") != sim.call("pack") \
			or int(other.call("shelves_take", PackedByteArray(Array(shelves)))) != 1 \
			or other.call("shelf", fenners, 2, 0, 0, 0) != sim.call("shelf", fenners, 2, 0, 0, 0):
		wrong.append("the pack or the shelves didn't come back out of their own save images")
	if int(other.call("pack_take", PackedByteArray([7, 7, 7]))) != 0 or other.call("pack") != sim.call("pack"):
		wrong.append("a pack image that's rubbish was taken, or broke what was there")
	# eat, drink, bind: one gone per use, a mend tops out, nothing spent on a body that's well
	var eats := Bridge.open()
	eats.call("items_load", items.to_utf8_buffer())
	eats.call("items_add", FileAccess.get_file_as_string(raws.path_join("items/items_consumables.json")).to_utf8_buffer())
	var bandage := int(eats.call("item_find", "bandage".to_utf8_buffer()))
	var ale := int(eats.call("item_find", "ale".to_utf8_buffer()))
	var lamp := int(eats.call("item_find", "lantern".to_utf8_buffer()))
	eats.call("pack_give", bandage, 1, 0)
	eats.call("pack_give", ale, 1, 0)
	eats.call("pack_give", lamp, 1, 0)
	if eats.call("pack_use", bandage, 100, 100) != PackedInt32Array([3, 100]) \
			or eats.call("pack_use", bandage, 50, 100) != PackedInt32Array([0, 80]) \
			or eats.call("pack_use", bandage, 50, 100) != PackedInt32Array([1, 50]):
		wrong.append("a bandage on 50 of 100 didn't mend 30, once, and leave a well body alone")
	if eats.call("pack_use", ale, 98, 100) != PackedInt32Array([0, 100, 0, 1, 300]):
		wrong.append("the ale didn't mend to the top and lay might +1 for 300 seconds: %s" % eats.call("pack"))
	if eats.call("pack_use", lamp, 50, 100) != PackedInt32Array([2, 50]):
		wrong.append("a lantern got used")
	return wrong
