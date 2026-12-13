extends SceneTree
## The world round you: the weather, what the map remembers, and the ward map. No art: the weather's
## own sums against the old build's pinned days, a made-up street with a wall down it put to the sim
## for the fog, and a made-up ward of two streets and a door for the ward map, named off the real
## old plan's signs. Then the map page on it, from the keys.
##
##     godot --headless --path godot --script res://tools/world_check.gd
##
## Says "world check: ok" or what was wrong, exit 1 if anything was.

var wrong: PackedStringArray = []


func _init() -> void:
	_run.call_deferred()


func _key(code: Key) -> void:
	var ev := InputEventKey.new()
	ev.physical_keycode = code
	ev.keycode = code
	ev.pressed = true
	Input.parse_input_event(ev)
	await process_frame
	var up := ev.duplicate() as InputEventKey
	up.pressed = false
	Input.parse_input_event(up)
	await process_frame


func _near(a: float, b: float, by := 0.002) -> bool:
	return absf(a - b) <= absf(b) * by + 0.0005


func _run() -> void:
	_weather()
	_fog()
	await _ward()
	if wrong.is_empty():
		print("world check: ok")
	else:
		for w in wrong:
			print("WRONG: ", w)
	quit(0 if wrong.is_empty() else 1)


# ---------------------------------------------------------------- the weather
func _weather() -> void:
	# native/tests/test_weather.cpp's pins, period by period
	var pins := [[0, 356, 1102, Weather.Kind.CLEAR, 0.0], [0, 1102, 1803, Weather.Kind.WIND, 0.5937],
			[1, 363, 1020, Weather.Kind.OVERCAST, 0.6599], [1, 1020, 1755, Weather.Kind.OVERCAST, 0.9239],
			[2, 315, 1077, Weather.Kind.CLEAR, 0.0], [2, 1077, 1787, Weather.Kind.CLEAR, 0.0],
			[3, 347, 1053, Weather.Kind.WIND, 0.8212], [3, 1053, 1577, Weather.Kind.FOG, 0.8360]]
	for p: Array in pins:
		var at := Weather.period_at(Weather.SEED, p[0], p[1] * 60)
		if int(at["start"]) != p[1] or int(at["end"]) != p[2] or int(at["kind"]) != p[3] or not _near(at["peak"], p[4]):
			wrong.append("day %d minute %d's weather is %s, the old build's %s" % [p[0], p[1], at, p])
	var small := Weather.period_at(Weather.SEED, 1, 0)
	if int(small["start"]) != 1102 - 1440 or int(small["end"]) != 363 or int(small["kind"]) != Weather.Kind.WIND:
		wrong.append("day one's small hours aren't day nought's wind: %s" % small)
	var minute := [[840, Weather.Kind.WIND, 0.8212], [1023, Weather.Kind.WIND, 0.4106], [1053, Weather.Kind.CLEAR, 0.0],
			[1083, Weather.Kind.FOG, 0.4180], [1300, Weather.Kind.FOG, 0.8360]]
	for m: Array in minute:
		var w := Weather.at(Weather.SEED, 3, m[0] * 60)
		if (int(w["kind"]) != m[1] and m[2] > 0.0) or not _near(w["amount"], m[2], 0.004):   # at the cut it's nothing, either kind
			wrong.append("day three minute %d reads %s, not %s" % [m[0], w, m])
	var gains := [[Weather.Kind.WIND, 1.0, 2.4], [Weather.Kind.WIND, 0.5, 1.7], [Weather.Kind.FOG, 1.0, 0.65],
			[Weather.Kind.OVERCAST, 1.0, 1.15], [Weather.Kind.CLEAR, 0.0, 1.0], [Weather.Kind.WIND, 0.0, 1.0]]
	for g: Array in gains:
		var got := Weather.wind_gain({"kind": g[0], "amount": g[1]})
		if not _near(got, g[2], 0.001):
			wrong.append("the wind's gain for %s at %s is %s, not %s" % [Weather.NAMES[g[0]], g[1], got, g[2]])
	# the wind bed follows it: a calm bed's wind up in a blow, down in a fog, the water left be
	var h := Hiss.new()
	var bed: String = Hiss.BEDS.keys()[0]
	Hiss.weather = 1.0
	h.want({bed: 1.0}, 1.0)
	var calm: Array = h.target.duplicate()
	Hiss.weather = Weather.wind_gain({"kind": Weather.Kind.FOG, "amount": 1.0})
	h.want({bed: 1.0}, 1.0)
	if calm[Hiss.Layer.WIND] > 0.0 and not _near(h.target[Hiss.Layer.WIND], minf(calm[Hiss.Layer.WIND] * 0.65, 1.0), 0.01):
		wrong.append("the fog doesn't still the wind: %s, was %s" % [h.target, calm])
	if h.target[Hiss.Layer.WATER] != calm[Hiss.Layer.WATER]:
		wrong.append("the weather moved the water")
	Hiss.weather = 1.0
	# a pinned run's weather, and none on a thing with no hour
	var pinned := {"_args": {"weather": "fog"}}
	var n := Weather.now(_Holder.new(pinned))
	if int(n["kind"]) != Weather.Kind.FOG or float(n["amount"]) != 1.0:
		wrong.append("--weather=fog gives %s" % n)
	if Weather.words({"kind": Weather.Kind.FOG, "amount": 1.0}).is_empty() or not Weather.words(
			{"kind": Weather.Kind.CLEAR, "amount": 0.0}).is_empty():
		wrong.append("the map's clock line says the weather wrong")


class _Holder:
	extends RefCounted
	var _args := {}
	var _run := {}
	var _hour := -1.0

	func _init(d: Dictionary) -> void:
		_args = d.get("_args", {})


# ---------------------------------------------------------------- the fog
func _fog() -> void:
	var sim: Object = SimBridge.open()
	if sim == null:
		wrong.append("no sim library to put the fog to: %s" % SimBridge.why)
		return
	if not sim.has_method("fog_look"):
		wrong.append("the sim library hasn't the fog (an old granadad_sim?)")
		return
	# 40 squares by 10, one level: floor everywhere, a wall down x = 20 with a gap at y = 9
	var sx := 40
	var sy := 10
	var forms := PackedByteArray()
	forms.resize(sx * sy * 2)   # the level, and the air over it
	for y in sy:
		for x in sx:
			forms[x + y * sx] = SimMap.WALL if x == 20 and y < 9 else SimMap.FLOOR
			forms[x + y * sx + sx * sy] = SimMap.WALL if x == 20 and y < 9 else SimMap.OPEN
	var loaded := int(sim.call("load_map", sx, sy, 2, forms))
	if loaded <= 0:
		wrong.append("the made-up street didn't load: %d" % loaded)
		return
	sim.call("fog_clear")
	var before: PackedInt32Array = sim.call("fog_seen", "street".to_utf8_buffer())
	if before.size() != 3 or before[2] != 0:
		wrong.append("a street never looked at has something seen: %s" % [before.slice(0, 3)])
	var r: PackedInt32Array = sim.call("fog_look", "street".to_utf8_buffer(), 10, 4, 0)
	if r.size() != 4 or r[0] <= 0 or r[1] != r[0]:
		wrong.append("looking round the first time saw %s" % [r])
	var again: PackedInt32Array = sim.call("fog_look", "street".to_utf8_buffer(), 10, 4, 0)
	if again[0] != 0 or again[1] != r[1]:
		wrong.append("looking again from the same square saw more: %s" % [again])
	var seen: PackedInt32Array = sim.call("fog_seen", "street".to_utf8_buffer())
	var w := seen[0]
	var at := func(x: int, y: int) -> int: return seen[3 + x + y * w]
	if seen[2] != r[1]:
		wrong.append("the map says %d seen, the look said %d" % [seen[2], r[1]])
	if at.call(10, 4) != 1 or at.call(4, 4) != 1:
		wrong.append("where you stand isn't seen")
	if at.call(20, 4) != 1:
		wrong.append("the wall that stopped the look isn't on the map")
	if at.call(24, 4) != 0:
		wrong.append("the far side of a wall's seen through it")
	if at.call(35, 4) != 0:
		wrong.append("past sixteen squares is seen")
	# kept and taken back, the way a door or a save carries it
	var kept: PackedInt32Array = sim.call("fog_keep")
	var bytes := PackedByteArray()
	bytes.resize(kept.size())
	for i in kept.size():
		bytes[i] = kept[i]
	sim.call("fog_clear")
	var gone: PackedInt32Array = sim.call("fog_seen", "street".to_utf8_buffer())
	if gone[2] != 0:
		wrong.append("clearing the fog left %d seen" % gone[2])
	if int(sim.call("fog_take", bytes)) != 1:
		wrong.append("the kept fog doesn't take back")
	var back: PackedInt32Array = sim.call("fog_seen", "street".to_utf8_buffer())
	if back != seen:
		wrong.append("the fog came back different: %d seen, was %d" % [back[2], seen[2]])
	if int(sim.call("fog_take", PackedByteArray([1, 2, 3]))) != 0:
		wrong.append("rubbish took as fog")
	# the share the map's side prints
	var fl: Array = [Vector3(0.45, 0, 0.45), Vector3(1.35, 0, 0.45), Vector3(2.25, 0, 0.45), Vector3(3.15, 0, 0.45)]
	if World.share(fl, {Vector2i(0, 0): true}) != 25:
		wrong.append("a quarter seen reads %d%%" % World.share(fl, {Vector2i(0, 0): true}))


# ---------------------------------------------------------------- the ward
func _cell(dir: String, name: String, doc: Dictionary, spots: Array) -> void:
	var f := FileAccess.open(dir.path_join(name + ".json"), FileAccess.WRITE)
	f.store_string(JSON.stringify(doc))
	f.close()
	if spots.is_empty():
		return
	var cells := PackedInt32Array()
	var at := PackedVector3Array()
	for s: Vector3 in spots:
		var sq := WalkGrid.square(s)
		cells.append_array([sq.x, sq.y, 0])
		at.append(s)
	var m := FileAccess.open(dir.path_join(name + ".simmap"), FileAccess.WRITE)
	m.store_var({"key": "x", "origin": Vector3i(0, 0, 0), "size": Vector3i(40, 10, 1), "spots": at, "cells": cells})
	m.close()


func _ward() -> void:
	var dir := "user://world_check"
	DirAccess.make_dir_recursive_absolute(dir)
	# the Tarwalk: 20 m of quay, its east gate at x 18, the Mission's door at (6, 0, 1), a sited door
	# for the Weighhouse at (2, 0, 8), Merle's stair at (14, 0, 8)
	var quay: Array = []
	for x in 20:
		for z in 9:
			quay.append(Vector3(x * 0.9 + 0.45, 0, z * 0.9 + 0.45))
	_cell(dir, "tarwalk_gull", {"title": "The Tarwalk", "defaults": {"sky": "open"},
			"doors": [{"name": "mission", "pos": [6, 0, 1], "to": "mission", "leads": ["mission-backroom"]},
				{"name": "east.end", "pos": [18, 0, 4], "to": "east_end", "leads": ["kings-bond"]}],
			"places": [{"name": "mission.door", "pos": [6, 0, 1.5], "site": "K17"},
				{"name": "weighhouse.door", "pos": [2, 0, 8], "site": "K01"},
				{"name": "merles.door", "pos": [14, 0, 8], "site": "K20"}]}, quay)
	# the Strand: its west gate at (0, 0, 4), so its x 0 is the Tarwalk's 18; the Bond's gate 10 m in
	var strand: Array = []
	for x in 12:
		for z in 9:
			strand.append(Vector3(x * 0.9 + 0.45, 0, z * 0.9 + 0.45))
	_cell(dir, "east_end", {"title": "The Strand", "defaults": {"sky": "open"},
			"doors": [{"name": "tarwalk", "pos": [0, 0, 4], "to": "tarwalk_gull"}],
			"places": [{"name": "bond.gate", "pos": [10, 0, 2], "site": "K12"}]}, strand)
	# the Mission, with the body's clue in it
	_cell(dir, "mission", {"title": "The Mission of the Flame", "doors": [{"name": "street", "pos": [0, 0, 0], "to": "tarwalk_gull"}],
			"places": [{"name": "mission.hall", "pos": [1, 0, 1], "site": "K17"}],
			"clues": [{"name": "flagstones", "pos": [1, 0, 1], "lead": "mission-flagstones"}]}, [])
	WardMap._cells.erase(dir)
	WardMap._floors.clear()

	var all := WardMap.cells(dir)
	var lay := WardMap.layout(all)
	if not lay.has("east_end") or (lay["east_end"]["at"] as Vector2).distance_to(Vector2(18, 0)) > 0.01:
		wrong.append("the Strand isn't put where its gate meets the Tarwalk's: %s" % [lay.get("east_end")])
	if not lay.has("mission") or lay["mission"]["street"] or (lay["mission"]["at"] as Vector2).distance_to(Vector2(6, 1)) > 0.01:
		wrong.append("the Mission isn't at its street door: %s" % [lay.get("mission")])
	var sg := WardMap.signs()
	if String(sg.get("K17", {}).get("place", "")) != "Mission of the Flame" or String(sg.get("K12", {}).get("place", "")) != "The King's Bond" \
			or String(sg.get("outfall", {}).get("place", "")) != "The Outfall":
		wrong.append("the old plan's signs read %s, %s" % [sg.get("K17"), sg.get("K12")])

	# bearings: the compass the old ward map used
	var tests := [[Vector2(0, -10), "N, 11 paces"], [Vector2(10, 0), "E, 11 paces"], [Vector2(-9, 9), "SW, 14 paces"],
			[Vector2(4, -10), "NNE, 12 paces"], [Vector2(1, 1), "HERE"]]
	for t: Array in tests:
		var got := WardMap.bearing(Vector2.ZERO, t[0])
		if got != t[1]:
			wrong.append("%s off reads %s, not %s" % [t[0], got, t[1]])

	# leads: by their clue inside, by their sign's place on a street, by the street door
	var body := {"id": "mission-flagstones", "place": "MISSION OF THE FLAME", "short": "THE FLAGS", "what": "UNDER THE BUNK"}
	var bond := {"id": "kings-bond", "place": "THE KING'S BOND", "short": "THE BOND", "what": "THE TALLY"}
	var lost := {"id": "nowhere", "place": "THE MOON", "short": "X", "what": "X"}
	var b_at: Variant = WardMap.lead_at(all, lay, body)
	if not b_at is Vector2 or (b_at as Vector2).distance_to(Vector2(6, 1)) > 0.01:
		wrong.append("the Mission's lead is at %s, not its door" % [b_at])
	var k_at: Variant = WardMap.lead_at(all, lay, bond)
	if not k_at is Vector2 or (k_at as Vector2).distance_to(Vector2(28, 2)) > 0.01:
		wrong.append("the Bond's lead is at %s, not its gate on the Strand" % [k_at])
	if WardMap.lead_at(all, lay, lost) != null:
		wrong.append("a lead nowhere in the cells got put somewhere")

	# the whole of it known
	var stands := [{"place": "Merle's Boats", "mode": "boat", "cell": "tarwalk_gull", "at": "merles.door"}]
	var v := WardMap.view(dir, {}, [body, bond], stands)
	var names := {}
	for m: Dictionary in v["index"]:
		names[String(m["name"])] = m
	for n: String in ["Mission of the Flame", "The Weighhouse", "The King's Bond", "Merle's Boats", "Merle's Boats stair"]:
		if not names.has(n):
			wrong.append("the ward hasn't %s on it: %s" % [n, names.keys()])
	if (v["floors"] as Array).size() != quay.size() + strand.size():
		wrong.append("the ward has %d floors, not %d" % [(v["floors"] as Array).size(), quay.size() + strand.size()])
	if not names.get("Mission of the Flame", {}).get("wanted", false) or not names.get("The King's Bond", {}).get("wanted", false):
		wrong.append("an open lead's place isn't marked wanted")
	if not (v["index"] as Array)[0]["wanted"]:
		wrong.append("the wanted aren't first in the index")
	var strand_floor := false
	for p: Vector3 in v["floors"]:
		strand_floor = strand_floor or p.x > 27.0
	if not strand_floor:
		wrong.append("the Strand's floors aren't moved along to its gate")

	# a little of it seen: the Tarwalk's west end only; the Strand never walked
	var known := {}
	for x in 6:
		for z in 10:
			known[Vector2i(x, z)] = true
	var foggy := WardMap.view(dir, {"tarwalk_gull": known, "east_end": {}, "mission": {}}, [bond], stands)
	var fn := {}
	for m: Dictionary in foggy["index"]:
		fn[String(m["name"])] = true
	if not fn.has("The Weighhouse") or fn.has("Mission of the Flame") or fn.has("Merle's Boats"):
		wrong.append("in the fog the ward shows %s" % [fn.keys()])
	if not fn.has("The King's Bond"):
		wrong.append("an open lead's place went under the fog")
	if (foggy["floors"] as Array).size() != 6 * 9:
		wrong.append("in the fog the ward has %d floors, not %d" % [(foggy["floors"] as Array).size(), 6 * 9])

	# the page, on the ward: Tab, the list, E to face the row
	var page := MapPage.new()
	root.add_child(page)
	await process_frame
	page.read = func() -> Dictionary:
		return {"you": Vector3(1, 0, 4), "heading": 0.0, "hour": 9.0, "people": []}
	v["you_at"] = func(p: Vector3) -> Vector2: return Vector2(p.x, p.z)
	page.ward = func() -> Dictionary: return v
	page.begin({"title": "The Tarwalk", "where": "The Docks of Granadad", "floors": quay, "areas": [],
			"doors": [], "bounds": Rect2()})
	await _key(KEY_TAB)
	if not page.on_ward or page.title != "The Docks":
		wrong.append("Tab didn't turn the page to the ward")
	var listed := page.about({})[1]
	if not listed.contains("Mission of the Flame") or not listed.contains("paces"):
		wrong.append("the ward's list reads: %s" % listed)
	await _key(KEY_S)
	if page._pick != 1:
		wrong.append("S didn't walk the list on: %d" % page._pick)
	await _key(KEY_W)
	if page._pick != 0:
		wrong.append("W didn't walk the list back: %d" % page._pick)
	var first: Dictionary = (v["index"] as Array)[0]
	var want := WardMap.bearing(Vector2(1, 4), first["at"])
	if not page.about({})[1].contains(want):
		wrong.append("the first row's bearing isn't %s" % want)
	await _key(KEY_TAB)
	if page.on_ward or page.title != "The Tarwalk":
		wrong.append("Tab didn't turn it back to the street")
	await _key(KEY_TAB)
	await _key(KEY_E)
	if page.open:
		wrong.append("E on a row didn't turn you to it and shut the map")
	page.queue_free()
	for f: String in DirAccess.get_files_at(dir):
		DirAccess.remove_absolute(dir.path_join(f))
