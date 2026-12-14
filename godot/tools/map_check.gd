extends SceneTree
## Does the map read right? No cell, no art: a made-up street of floors, two named parts, a door and
## two people, and the page's own sums -- what it covers, the plan off the floors, where a place
## lands on the sheet and back, what's under the pointer, what the side says, the wheel keeping
## what's under it where it is, and Space and M from the keys.
##
##     godot --headless --path godot --script res://tools/map_check.gd
##
## Says "map check: ok" or what was wrong, exit 1 if anything was.

var wrong: PackedStringArray = []
var _ran: Array = []
var _shut := 0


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


func _run() -> void:
	# a street 20 m by 9, the west half on the quay and the east half up a tier
	var floors: Array = []
	for x in 22:
		for z in 10:
			floors.append(Vector3(x * 0.9 + 0.45, 0.0 if x < 11 else 2.4, z * 0.9 + 0.45))
	var areas := [{"name": "The Tarwalk", "box": [0, 0, 9.9, 9]}, {"name": "Ropewynd", "box": [9.9, 0, 19.8, 9]}]
	var doors := [{"name": "The Gilded Gull", "at": Vector3(5, 0, 0), "shut": false, "way": false, "wanted": true}]
	var people := [{"name": "Hesk", "job": "dockhand", "doing": "Walking.", "at": Vector3(5, 0, 1.0), "foe": false,
			"down": false, "wanted": false},
			{"name": "Rat-catcher", "job": "", "doing": "After you.", "at": Vector3(15, 2.4, 6), "foe": true,
			"down": false, "wanted": false}]

	var r := MapPage.reach(floors, areas, doors)
	if not r.has_point(Vector2(0.45, 0.45)) or not r.has_point(Vector2(19.35, 8.55)) or r.size.x > 19.8 + MapPage.PAD * 2 + 0.1:
		wrong.append("the page covers %s" % r)
	var edged := MapPage.reach(floors, areas, doors, Rect2(0, 0, 10, 9))
	if edged.end.x > 10 + MapPage.PAD + 0.01:
		wrong.append("the page goes past the cell's edge: %s" % edged)
	var tex := MapPage.plan(floors, r)
	var img := tex.get_image()
	var quay := img.get_pixel(floori((0.45 - r.position.x) / 0.9), floori((0.45 - r.position.y) / 0.9))
	var tier := img.get_pixel(floori((19.35 - r.position.x) / 0.9), floori((0.45 - r.position.y) / 0.9))
	var none := img.get_pixel(0, 0)
	if quay.a < 0.9 or tier.a < 0.9 or none.a > 0.01 or tier.v <= quay.v:
		wrong.append("the plan reads quay %s, tier %s, nothing %s" % [quay, tier, none])

	var page := MapPage.new()
	root.add_child(page)
	await process_frame
	page.read = func() -> Dictionary:
		return {"you": Vector3(10, 0, 4), "heading": 90.0, "hour": 16.5, "people": people}
	page.running.connect(func(on: bool) -> void: _ran.append(on))
	page.closed.connect(func() -> void: _shut += 1)
	page.begin({"title": "The Tarwalk", "where": "The Docks of Granadad", "floors": floors, "areas": areas,
			"doors": doors, "bounds": Rect2()})
	if not page.open:
		wrong.append("the page didn't open")
	var size := Vector2(800, 600)
	var there := Vector2(5, 1)
	if page.to_world(page.to_sheet(there, size), size).distance_to(there) > 0.001:
		wrong.append("a place doesn't come back off the sheet where it went on")
	var at_hesk := page.to_sheet(Vector2(5, 1.0), size)
	var h := page.pick(at_hesk, size)
	if h.get("kind", "") != "person" or int(h["i"]) != 0:
		wrong.append("on Hesk the pointer finds %s" % [h])
	var on_door := page.to_sheet(Vector2(5, -0.3), size)   # nearer the door than Hesk
	h = page.pick(on_door, size)
	if h.get("kind", "") != "door":
		wrong.append("on the Gull's door the pointer finds %s" % [h])
	h = page.pick(page.to_sheet(Vector2(15, 2), size), size)
	if h.get("kind", "") != "area" or page.areas[int(h["i"])]["name"] != "Ropewynd":
		wrong.append("up the tier the pointer finds %s" % [h])
	var said := page.about({"kind": "person", "i": 0})
	if said[0] != "Hesk" or said[1] != "Dockhand. Walking.":
		wrong.append("Hesk's side reads %s" % [said])
	said = page.about({"kind": "door", "i": 0})
	if said[0] != "The Gilded Gull" or not said[1].contains("casebook"):
		wrong.append("the Gull's side reads %s" % [said])

	# the street's side, as a list under heads; a name with a bracket in it stays a name
	var list := MapPage.listed([{"head": "To eat", "rows": [["The [Hardtack] Oven", "2c a meal, plenty left"]]},
			{"head": "To drink", "rows": []}, {"head": "Tonight so far", "rows": [["Nobody sleeping rough", ""]]}])
	var shown := RichTextLabel.new()
	shown.bbcode_enabled = true
	shown.text = list
	var plain := shown.get_parsed_text()
	shown.free()
	if not plain.contains("TO EAT") or plain.contains("TO DRINK") or not plain.contains("The [Hardtack] Oven  2c a meal") \
			or not plain.contains("TONIGHT SO FAR\nNobody sleeping rough"):
		wrong.append("the street's list reads %s" % plain.c_escape())
	var named := MapPage.name_at(Vector2(3, 300), Vector2(200, 15), Vector2(800, 600))
	if named.x - 100.0 < 0.0:
		wrong.append("a name at the sheet's edge starts off it, at %s" % named)
	# two rooms side by side: their names don't run into each other, and a name wider than its room
	# goes onto two lines
	var taken: Array = []
	var first := MapPage.clear_of(taken, Vector2(300, 200), Vector2(220, 32))
	taken.append(Rect2(first - Vector2(110, 16), Vector2(220, 32)))
	var second := MapPage.clear_of(taken, Vector2(420, 200), Vector2(220, 32))
	if Rect2(second - Vector2(110, 16), Vector2(220, 32)).intersects(taken[0]):
		wrong.append("two names side by side sit on each other (%s, %s)" % [first, second])
	var two := MapPage.split_name("The north-west room", TalkPanel.face(true), MapPage.AREA_SIZE, 120.0)
	if two.size() != 2 or two[0] + " " + two[1] != "The north-west room":
		wrong.append("a long room's name splits as %s" % [two])
	if MapPage.AREA_SIZE * 720.0 / 1080.0 < 16.0 or MapPage.DOOR_SIZE * 720.0 / 1080.0 < 13.0:
		wrong.append("the sheet's names are %d and %d px at 720" % [MapPage.AREA_SIZE * 2 / 3, MapPage.DOOR_SIZE * 2 / 3])

	# a part given as a room and as an area is named once
	var room := {"name": "The north-west room", "box": [0.0, 0.0, 3.0, 5.0]}
	if MapPage.once_each([room, {"name": "The passage", "box": [3.0, 0.0, 4.0, 9.0]}, room.duplicate(true)]).size() != 2:
		wrong.append("a room handed twice is named twice on the map")

	# the wheel: in on Hesk and he stays under the pointer
	page.zoom_at(at_hesk, 3, size)
	if page.zoom <= 1.0 or page.to_sheet(Vector2(5, 1.0), size).distance_to(at_hesk) > 0.01:
		wrong.append("going in moved what was under the pointer (zoom %.2f)" % page.zoom)
	page.zoom_at(at_hesk, -20, size)
	if not is_equal_approx(page.zoom, MapPage.ZOOM_MIN):
		wrong.append("going all the way out stops at %.2f" % page.zoom)

	# Space lets it run and stops it; M shuts it
	await _key(KEY_SPACE)
	await _key(KEY_SPACE)
	if _ran != [true, false]:
		wrong.append("Space twice sent %s" % [_ran])
	await _key(KEY_M)
	if page.open or _shut != 1:
		wrong.append("M didn't shut it")

	if wrong.is_empty():
		print("map check: ok")
		quit(0)
	else:
		for w in wrong:
			print("map check: %s" % w)
		quit(1)
