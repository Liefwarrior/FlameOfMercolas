class_name WardMap
extends RefCounted
## The ward map: the docks as far as the cells go, on one sheet, with where your open leads are and
## which way they lie from you. The map page (game/map_page.gd) shows it on Tab.
##
## The old build drew the ward off its one tile plan (docks_surface). Godot's cells aren't cut from
## that plan -- the Weighhouse is east of the Gull in the cell and west of it on the old plan -- so
## the ward here is laid out from the cells themselves:
##   the street cells (sky "open") go into one frame, the Tarwalk's, each put where its gate meets
##     the gate it pairs with (the Tarwalk's east gate is the Strand's west one);
##   the floors are each street cell's kept sim map (the .simmap the scene bakes beside it);
##   every other cell sits at the street door you get to it by -- the Gull at the Gull's door, the
##     Outfall and everything under it at the grate -- since inside it's another floor of the world;
##   a place is named by its site tag (cellkit's site="K17") and the old plan's sign for that site
##     (content/maps/src/docks_surface.tmx, the place_sign objects), so the names are the old names.
##
## What the map knows is what you've seen (World, the fog): a street's floors and its places only
## where you've stood near them, a door's cell once you've seen the door or been in. A lead that's
## open is on it wherever it is, with its bearing and how far, crow-flies, in paces (a pace is a
## sim square, 0.9 m), the way the old build's ward map put it.

const FIRST := "tarwalk_gull"          # the frame the ward's drawn in
const SIGNS := "maps/src/docks_surface.tmx"
const PACE := 0.9
const HERE := 2                        # paces: as near as this, it's here
const POINTS := ["N", "NNE", "NE", "ENE", "E", "ESE", "SE", "SSE", "S", "SSW", "SW", "WSW", "W", "WNW", "NW", "NNW"]
## Two sites the old plan has no K-sign for, as the cells tag them.
const SPECIAL := {
	"outfall": {"place": "The Outfall", "what": "the sewer mouth in the seawall"},
	"gullet": {"place": "The Gullet", "what": "wastrel territory: narrow, unlit"},
}

static var _cells := {}     # folder -> {cell: {title, street, doors, places, clues}}
static var _signs := {}     # site -> {place, what}
static var _floors := {}    # cell -> [origin: Vector3i, spots: PackedVector3Array, squares: PackedInt32Array]


# ---------------------------------------------------------------- what's read off disk, once
## The cells in a folder that have doors, the bits of each the ward needs.
static func cells(dir: String) -> Dictionary:
	if _cells.has(dir):
		return _cells[dir]
	var out := {}
	for f: String in DirAccess.get_files_at(dir):
		if not f.ends_with(".json"):
			continue
		var doc: Variant = JSON.parse_string(FileAccess.get_file_as_string(dir.path_join(f)))
		if not doc is Dictionary or (doc.get("doors", []) as Array).is_empty():
			continue
		var name := f.get_basename()
		var d: Dictionary = doc
		var title := String(d.get("title", ""))
		out[name] = {"title": title if not title.is_empty() else name.capitalize(),
				"street": String((d.get("defaults", {}) as Dictionary).get("sky", "")) == "open",
				"doors": d["doors"], "places": d.get("places", []), "clues": d.get("clues", []),
				"people": d.get("people", [])}
	_cells[dir] = out
	return out


## The old plan's place signs: "K17" -> {place, what}, and the two the cells tag without one.
static func signs() -> Dictionary:
	if not _signs.is_empty():
		return _signs
	_signs = SPECIAL.duplicate(true)
	var x := XMLParser.new()
	if x.open(Talk.home().path_join("../content").simplify_path().path_join(SIGNS)) != OK:
		return _signs
	var site := ""
	var props := {}
	while x.read() == OK:
		if x.get_node_type() == XMLParser.NODE_ELEMENT and x.get_node_name() == "object":
			site = ""
			props = {}
			var id := x.get_named_attribute_value_safe("name")
			if x.get_named_attribute_value_safe("type") == "place_sign" and id.begins_with("sign_") \
					and not id.begins_with("sign_w_"):
				site = id.get_slice("_", 1).to_upper()   # sign_k17_mission -> K17, sign_c2_... -> C2
		elif x.get_node_type() == XMLParser.NODE_ELEMENT and x.get_node_name() == "property" and not site.is_empty():
			props[x.get_named_attribute_value_safe("name")] = x.get_named_attribute_value_safe("value")
		elif x.get_node_type() == XMLParser.NODE_ELEMENT_END and x.get_node_name() == "object" and not site.is_empty():
			if not _signs.has(site) and props.has("place"):
				_signs[site] = {"place": String(props["place"]), "what": String(props.get("what", ""))}
			site = ""
	return _signs


## A street cell's floors off its kept sim map, whatever bake it was: [origin, spots, squares].
static func floors_of(dir: String, cell: String) -> Array:
	if _floors.has(cell):
		return _floors[cell]
	var out := [Vector3i.ZERO, PackedVector3Array(), PackedInt32Array()]
	var f := FileAccess.open(dir.path_join(cell + ".simmap"), FileAccess.READ)
	if f != null:
		var d: Variant = f.get_var()
		if d is Dictionary and d.has("spots"):
			out = [d["origin"], d["spots"], d["cells"]]
	_floors[cell] = out
	return out


# ---------------------------------------------------------------- the frame
## Where every cell is in the ward's frame: {cell: {at: Vector2 (metres; a street's corner, or the
## door everything else is got to by), street, via}}. A cell no door reaches isn't in it.
static func layout(all: Dictionary) -> Dictionary:
	var out := {}
	if not all.has(FIRST):
		return out
	out[FIRST] = {"at": Vector2.ZERO, "street": true, "via": ""}
	var todo: Array = [FIRST]
	while not todo.is_empty():
		var c: String = todo.pop_front()
		var from: Dictionary = out[c]
		for d: Dictionary in all[c]["doors"]:
			var to := String(d.get("to", ""))
			if not all.has(to) or out.has(to):
				continue
			var p := _xz(d["pos"])
			if from["street"] and all[to]["street"]:
				var back := Vector2.ZERO
				for b: Dictionary in all[to]["doors"]:
					if String(b.get("to", "")) == c:
						back = _xz(b["pos"])
				out[to] = {"at": (from["at"] as Vector2) + p - back, "street": true, "via": c}
			else:
				# inside: it sits where the street's door to it is, and so does all that's past it
				out[to] = {"at": (from["at"] as Vector2) + p if from["street"] else from["at"], "street": false,
						"via": c}
			todo.append(to)
	return out


## Where a spot in a cell is in the ward: a street's own spot moved into the frame, anything inside at
## its door.
static func ward_at(lay: Dictionary, cell: String, p: Vector3) -> Variant:
	if not lay.has(cell):
		return null
	return (lay[cell]["at"] as Vector2) + Vector2(p.x, p.z) if lay[cell]["street"] else lay[cell]["at"]


static func _xz(a: Array) -> Vector2:
	return Vector2(float(a[0]), float(a[2]))


static func _v3(a: Array) -> Vector3:
	return Vector3(float(a[0]), float(a[1]), float(a[2]))


# ---------------------------------------------------------------- bearings
## Which way and how far: "NE, 42 paces", or "HERE".
static func bearing(from: Vector2, to: Vector2) -> String:
	var d := to - from
	var paces := roundi(d.length() / PACE)
	if paces <= HERE:
		return "HERE"
	return "%s, %d pace%s" % [POINTS[point(d)], paces, "" if paces == 1 else "s"]


## The sixteen-point compass point a way (x east, y south) is nearest: 0 north, clockwise.
static func point(d: Vector2) -> int:
	var deg := fposmod(rad_to_deg(atan2(d.x, -d.y)), 360.0)
	return roundi(deg / 22.5) % 16


## The compass heading a way is, degrees clockwise from north.
static func heading(d: Vector2) -> float:
	return fposmod(rad_to_deg(atan2(d.x, -d.y)), 360.0)


# ---------------------------------------------------------------- where a lead is
## A lead's place in the ward, or null: its clue where a cell has one, else the place its sign names,
## else the street door that's tagged with it.
static func lead_at(all: Dictionary, lay: Dictionary, lead: Dictionary) -> Variant:
	var id := String(lead.get("id", ""))
	for c: String in all:
		for k: Dictionary in all[c]["clues"]:
			if String(k.get("lead", "")) == id and lay.has(c):
				return ward_at(lay, c, _v3(k["pos"]))
	var want := String(lead.get("place", "")).to_upper()
	var sg := signs()
	var best: Variant = null
	for c: String in all:
		if not lay.has(c):
			continue
		for p: Dictionary in all[c]["places"]:
			var site := String(p.get("site", ""))
			if site.is_empty() or not sg.has(site) or String(sg[site]["place"]).to_upper() != want:
				continue
			if lay[c]["street"]:
				return ward_at(lay, c, _v3(p["pos"]))   # out on a street: as near as it gets
			if best == null:
				best = ward_at(lay, c, _v3(p["pos"]))
	if best != null:
		return best
	# whoever the lead's about, where they stand in a street (Jek on the Strand)
	var who := String(lead.get("who", ""))
	for c: String in all:
		if who.is_empty() or not lay.has(c) or not lay[c]["street"]:
			continue
		for p: Dictionary in all[c]["people"]:
			if String(p.get("who", "")) == who and p.has("pos"):
				return ward_at(lay, c, _v3(p["pos"]))
	for c: String in all:
		if not lay.has(c) or not lay[c]["street"]:
			continue
		for d: Dictionary in all[c]["doors"]:
			var to := String(d.get("to", ""))
			if id in d.get("leads", []) and not (all.has(to) and all[to]["street"]):
				return ward_at(lay, c, _v3(d["pos"]))
	return null


# ---------------------------------------------------------------- the sheet
## The ward as the map page lays it out. `seen` is {cell: {Vector2i square: true}} (null for a cell
## means the map knows all of it: no fog to ask); `leads` the open leads, the casebook's rows;
## `stands` the passage's built stages ({place, mode, cell, at}). Gives {title, where, floors,
## areas, doors, bounds, index}: index is every mark, [{name, what, at: Vector2, wanted}].
static func view(dir: String, seen: Dictionary, leads: Array, stands: Array = []) -> Dictionary:
	var all := cells(dir)
	var lay := layout(all)
	var sg := signs()
	var floors: Array = []
	var areas: Array = []
	var marks := {}   # name -> {name, what, at, wanted}, one a place
	for c: String in lay:
		if not lay[c]["street"]:
			continue
		var fl := floors_of(dir, c)
		var spots: PackedVector3Array = fl[1]
		var sq: PackedInt32Array = fl[2]   # the cell's own squares, which the fog's are too
		var know: Variant = seen.get(c, null)
		var at: Vector2 = lay[c]["at"]
		var r := Rect2()
		var any := false
		for i in spots.size():
			if know is Dictionary and not (know as Dictionary).has(Vector2i(sq[i * 3], sq[i * 3 + 1])):
				continue
			var p := spots[i]
			floors.append(Vector3(p.x + at.x, p.y, p.z + at.y))
			r = r.expand(Vector2(p.x + at.x, p.z + at.y)) if any else Rect2(Vector2(p.x + at.x, p.z + at.y), Vector2.ZERO)
			any = true
		if any:
			areas.append({"name": all[c]["title"], "box": [r.position.x, r.position.y, r.end.x, r.end.y]})
	# the places: by the old plan's name, where you've seen them (or been in)
	for c: String in lay:
		var street: bool = lay[c]["street"]
		var home: String = c if street else _street_of(lay, c)
		var know: Variant = seen.get(home, null)
		var been: bool = not street and seen.get(c, null) is Dictionary and not (seen[c] as Dictionary).is_empty()
		for p: Dictionary in all[c]["places"]:
			var site := String(p.get("site", ""))
			if site.is_empty() or not sg.has(site):
				continue
			var name := String(sg[site]["place"])
			var w: Vector2 = ward_at(lay, c, _v3(p["pos"]))
			var spot_at := WalkGrid.square(Vector3(p["pos"][0], 0, p["pos"][2])) if street else Vector2i.ZERO
			if not street:
				var door: Vector3 = _door_into(all, lay, c)
				spot_at = WalkGrid.square(door)
			var known: bool = know == null or (know as Dictionary).has(spot_at) or been
			if not known or marks.has(name):
				continue
			marks[name] = {"name": name, "what": String(sg[site]["what"]), "at": w, "wanted": false}
		# a cell nobody's tagged still has its door: the Gull's guest floor, the Tide-Run
		if not street:
			var door: Vector3 = _door_into(all, lay, c)
			var known: bool = know == null or (know as Dictionary).has(WalkGrid.square(door)) or been
			var tagged := false
			for p: Dictionary in all[c]["places"]:
				tagged = tagged or sg.has(String(p.get("site", "")))
			if known and not tagged and not marks.has(String(all[c]["title"])) and _street_of(lay, c) == lay[c]["via"]:
				marks[String(all[c]["title"])] = {"name": all[c]["title"], "what": "", "at": lay[c]["at"], "wanted": false}
	# where to hire a boat or a cart
	for s: Dictionary in stands:
		var c := String(s.get("cell", ""))
		if not lay.has(c):
			continue
		for p: Dictionary in all[c]["places"]:
			if String(p.get("name", "")) != String(s.get("at", "")):
				continue
			var know: Variant = seen.get(c, null)
			if know is Dictionary and not (know as Dictionary).has(WalkGrid.square(_v3(p["pos"]))):
				continue
			var name := "%s %s" % [String(s.get("place", "")), "stair" if String(s.get("mode", "")) == "boat" else "carts"]
			marks[name] = {"name": name, "what": "a waterman's stair: boats for hire" if String(s.get("mode", "")) == "boat" \
					else "a carter's stop: carts for hire", "at": ward_at(lay, c, _v3(p["pos"])), "wanted": false,
					"stand": true}
	# the open leads, known or not: that's what a lead's for
	for l: Dictionary in leads:
		var w: Variant = lead_at(all, lay, l)
		if w == null:
			continue
		# onto the place of the same name, where it's put (a clue's nearer the thing than the sign);
		# else onto whatever place it's on top of
		var on: Variant = null
		var want := String(l.get("place", "")).to_upper().replace("-", " ")
		for k: String in marks:
			if not marks[k].get("stand", false) and k.to_upper().replace("-", " ") == want:
				on = k
				marks[k]["at"] = w
		if on == null:
			for k: String in marks:
				if not marks[k].get("stand", false) and (marks[k]["at"] as Vector2).distance_to(w) < 1.5:
					on = k
		var line := "%s: %s" % [String(l.get("short", "")).capitalize(), String(l.get("what", "")).capitalize()]
		if on != null:
			marks[on]["wanted"] = true
			marks[on]["lead"] = line
		else:
			var name := _titled(String(l.get("place", "")))
			if marks.has(name):
				name = "%s (%s)" % [name, String(l.get("short", "")).capitalize()]
			marks[name] = {"name": name, "what": "", "at": w, "wanted": true, "lead": line}
	var index: Array = marks.values()
	index.sort_custom(func(a: Dictionary, b: Dictionary) -> bool:
		if a["wanted"] != b["wanted"]:
			return a["wanted"]
		return String(a["name"]).naturalnocasecmp_to(String(b["name"])) < 0)
	var doors: Array = []
	for m: Dictionary in index:
		var at: Vector2 = m["at"]
		doors.append({"name": m["name"], "at": Vector3(at.x, 0, at.y), "shut": false, "way": false,
				"wanted": m["wanted"], "what": m["what"], "lead": m.get("lead", "")})
	return {"title": "The Docks", "where": "The ward, as far as you've walked it", "floors": floors,
			"areas": areas, "doors": doors, "bounds": Rect2(), "index": index}


## A raws name, MISSION OF THE FLAME, as the signs write them: Mission of the Flame.
static func _titled(s: String) -> String:
	var out: PackedStringArray = []
	var small := ["of", "the", "and", "a", "on", "in"]
	var words := s.to_lower().split(" ", false)
	for i in words.size():
		var w := words[i]
		out.append(w if i > 0 and w in small else w.substr(0, 1).to_upper() + w.substr(1))
	return " ".join(out)


## The street cell a cell's got to from, through however many doors.
static func _street_of(lay: Dictionary, c: String) -> String:
	var at := c
	for i in 32:
		if not lay.has(at) or lay[at]["street"]:
			return at
		at = lay[at]["via"]
	return at


## Where, in its street's own frame, the door is that a cell inside is got to by.
static func _door_into(all: Dictionary, lay: Dictionary, c: String) -> Vector3:
	var at := c
	for i in 32:
		var via := String(lay[at]["via"])
		if via.is_empty():
			break
		if lay[via]["street"]:
			for d: Dictionary in all[via]["doors"]:
				if String(d.get("to", "")) == at:
					return _v3(d["pos"])
			break
		at = via
	return Vector3.ZERO


## Where you are in the ward: on a street, where you stand; inside, at the door in.
static func you_at(dir: String, cell: String, p: Vector3) -> Variant:
	var lay := layout(cells(dir))
	return ward_at(lay, cell, p)
