class_name MapPage
extends CanvasLayer
## M: the map. The cell you're in from straight above, drawn off the same squares the sim walks
## people on (game/sim_map.gd), with its parts named over it and every door named at its door --
## the buildings by what they're called, the ways out by where they go.
##
## And everybody in it, where they are this moment: the world stops under the page like the pack,
## so what's on it is the street as it stood when you opened it. Space lets the street run on under
## the page and stops it again, so you can watch it go about its business from above. Put the
## pointer on somebody and the side says who they are, what they do and what they're at; on a door,
## what's behind it; on a part of the street, its name. The wheel goes in and out, a drag moves it.
##
## The old build's ward map (native/src/render/session_map.cpp) was the whole ward on one sheet.
## This one is the cell you're stood in, because that's the piece of the city that's built.

signal closed
signal running(on: bool)   # Space: the scene lets the world go (or stops it) under the page

const INK := TalkPanel.INK
const PAPER := TalkPanel.PAPER
const DIM := TalkPanel.DIM
const AMBER := TalkPanel.AMBER
const FOE := Color(0.78, 0.28, 0.22)
const TILE := 0.9          # a sim square, in metres
const PAD := 4.0           # metres of margin round what's drawn
const NEAR := 16.0         # how close the pointer has to be to a thing, in pixels
const ZOOM_MIN := 1.0
const ZOOM_MAX := 5.0
const GROUND := Color("1c150e")   # round the floors: dark, warm, like the casebook's backing
const EDGE := 8.0                 # pixels the names keep off the sheet's edge
const AREA_SIZE := 28             # a part's name on the sheet: big and faint (19 px at 720)
const DOOR_SIZE := 21             # a door's name over its door (14 px at 720, still reads)
const LIST_SIZES := [22, 20, 19, 18, 17]   # the side's list, its rows: as big as fits, then it turns over
## The plan's pixels are a square each, so drawn big they're a blur. This puts them on the sheet as
## paper: hard-ish edges where the floor stops, an ink line along them, the low ground darker.
const LOOK := """
shader_type canvas_item;
uniform vec4 low : source_color;
uniform vec4 high : source_color;
uniform vec4 line : source_color;
void fragment() {
	vec4 t = texture(TEXTURE, UV);
	vec3 c = t.a > 0.001 ? t.rgb / t.a : vec3(0.0);
	float lift = clamp((dot(c, vec3(0.3, 0.59, 0.11)) - 0.33) / 0.28, 0.0, 1.0);
	float fill = smoothstep(0.42, 0.62, t.a);
	float edge = smoothstep(0.12, 0.42, t.a);
	vec3 paper = mix(low.rgb, high.rgb, lift);
	COLOR = vec4(mix(line.rgb, paper, fill), max(fill, edge * 0.9));
}
"""

var open := false
var live := false          # the street's running under the page
## What the scene hands over each frame: {you: Vector3, heading: degrees, hour: float,
## people: [{name, job, doing, state, at: Vector3, foe, down, wanted}], street: [line]}
var read: Callable

var title := ""
var where := ""
var floors: Array = []     # Vector3 where a body stands, one per sim square
var areas: Array = []      # {name, box: [x0, z0, x1, z1]}
var doors: Array = []      # {name, at: Vector3, wanted, shut, way}
var world := Rect2()       # metres: x east, y south, the part of the cell the page covers
var zoom := 1.0
var pan := Vector2.ZERO    # metres the middle of the page is off the middle of `world`

var _serif: SystemFont
var _italic: SystemFont
var _root: Control
var _sheet: Control        # what the plan is drawn on: the ground, then the plan, then the marks
var _ground: Control       # the plan, through LOOK
var _marks: Control        # the names, the doors, the people, you
var _plan: ImageTexture
var _head: Label
var _sub: Label
var _what: Label
var _line: RichTextLabel
var _keys: Label
var _now: Dictionary = {}  # the last read
var _hover := {}           # {kind: person|door|area, i}
var _drag := false
var _taken: Array = []     # the names already put down on the sheet this frame: Rect2s
var _list_long := false    # it doesn't fit even small: Page Up and Page Down turn it over
var _list_top := 0         # the line it's turned to
## Tab: the ward (game/ward_map.gd) in place of the cell. `ward` gives its view; left unset it's
## asked of the scene the page is on.
var ward: Callable
var on_ward := false
var _local := {}           # the cell's view, as it came, fog and all
var _ward := {}            # the ward's, made the first time it's asked for this opening
var _pick := 0             # the ward's index: the row W and S are on, the one E turns you to
var _seen := -1            # the part of the cell's floors you've seen, 0..100, or -1 with no fog


func _ready() -> void:
	layer = 11
	process_mode = Node.PROCESS_MODE_ALWAYS
	_serif = TalkPanel.face()
	_italic = TalkPanel.face(true)
	_root = Control.new()
	_root.set_anchors_preset(Control.PRESET_FULL_RECT)
	_root.mouse_filter = Control.MOUSE_FILTER_IGNORE
	_root.visible = false
	add_child(_root)
	var shade := ColorRect.new()
	shade.color = Color(INK, 0.94)
	shade.set_anchors_preset(Control.PRESET_FULL_RECT)
	shade.mouse_filter = Control.MOUSE_FILTER_IGNORE
	_root.add_child(shade)
	_sheet = Control.new()
	_sheet.anchor_left = 0.04
	_sheet.anchor_right = 0.70
	_sheet.anchor_top = 0.06
	_sheet.anchor_bottom = 0.94
	_sheet.clip_contents = true
	_sheet.mouse_filter = Control.MOUSE_FILTER_IGNORE
	_sheet.draw.connect(func() -> void: _sheet.draw_rect(Rect2(Vector2.ZERO, _sheet.size), GROUND))
	_root.add_child(_sheet)
	_ground = Control.new()
	_ground.set_anchors_preset(Control.PRESET_FULL_RECT)
	_ground.mouse_filter = Control.MOUSE_FILTER_IGNORE
	var look := ShaderMaterial.new()
	look.shader = Shader.new()
	look.shader.code = LOOK
	look.set_shader_parameter("low", Color("8c7a58"))
	look.set_shader_parameter("high", Color("dccca6"))
	look.set_shader_parameter("line", Color("3a2c1c"))
	_ground.material = look
	_ground.texture_filter = CanvasItem.TEXTURE_FILTER_LINEAR
	_ground.draw.connect(_draw_ground)
	_sheet.add_child(_ground)
	_marks = Control.new()
	_marks.set_anchors_preset(Control.PRESET_FULL_RECT)
	_marks.mouse_filter = Control.MOUSE_FILTER_IGNORE
	_marks.draw.connect(_draw_sheet)
	_sheet.add_child(_marks)
	var frame := Panel.new()   # a thin amber rule round the sheet, like the panels' top edge
	frame.anchor_left = _sheet.anchor_left
	frame.anchor_right = _sheet.anchor_right
	frame.anchor_top = _sheet.anchor_top
	frame.anchor_bottom = _sheet.anchor_bottom
	frame.offset_left = -6
	frame.offset_top = -6
	frame.offset_right = 6
	frame.offset_bottom = 6
	frame.mouse_filter = Control.MOUSE_FILTER_IGNORE
	var rim := StyleBoxFlat.new()
	rim.draw_center = false
	rim.border_color = Color(AMBER, 0.45)
	rim.set_border_width_all(2)
	frame.add_theme_stylebox_override("panel", rim)
	_root.add_child(frame)
	var side := VBoxContainer.new()
	side.anchor_left = 0.73
	side.anchor_right = 0.96
	side.anchor_top = 0.08
	side.anchor_bottom = 0.92
	side.add_theme_constant_override("separation", 10)
	_root.add_child(side)
	_head = _label(40, AMBER, _serif)
	_head.autowrap_mode = TextServer.AUTOWRAP_WORD_SMART
	side.add_child(_head)
	_sub = _label(20, DIM, _italic)
	_sub.autowrap_mode = TextServer.AUTOWRAP_WORD_SMART
	side.add_child(_sub)
	var rule := ColorRect.new()
	rule.color = Color(AMBER, 0.55)
	rule.custom_minimum_size = Vector2(0, 2)
	side.add_child(rule)
	_what = _label(28, PAPER, _serif)
	_what.autowrap_mode = TextServer.AUTOWRAP_WORD_SMART
	side.add_child(_what)
	_line = RichTextLabel.new()   # takes what room the side has and no more: a long street scrolls
	_line.bbcode_enabled = true
	_line.add_theme_font_override("normal_font", _italic)
	_line.add_theme_font_override("bold_font", _serif)
	_line.add_theme_font_size_override("bold_font_size", 18)
	_line.add_theme_font_size_override("normal_font_size", 22)
	_line.add_theme_color_override("default_color", DIM)
	_line.scroll_active = false   # turned over by the keys, not the wheel: the wheel's the zoom
	_line.clip_contents = true
	_line.resized.connect(func() -> void: _fit_list.call_deferred())
	_line.mouse_filter = Control.MOUSE_FILTER_IGNORE
	_line.size_flags_vertical = Control.SIZE_EXPAND_FILL
	side.add_child(_line)
	_keys = _label(17, DIM, _serif)
	_keys.autowrap_mode = TextServer.AUTOWRAP_WORD_SMART
	side.add_child(_keys)


func _label(size: int, color: Color, font: SystemFont) -> Label:
	var l := Label.new()
	l.add_theme_font_override("font", font)
	l.add_theme_font_size_override("font_size", size)
	l.add_theme_color_override("font_color", color)
	l.mouse_filter = Control.MOUSE_FILTER_IGNORE
	return l


# ---------------------------------------------------------------- open and shut
## Lay the cell out. `view` is {title, where, floors, areas, doors, bounds: Rect2 (or empty)}.
func begin(view: Dictionary) -> void:
	_local = fogged(view, World.here)
	_ward = {}
	on_ward = false
	_pick = 0
	live = false
	_show(_local)
	open = true
	Sound.play("UiOpen")
	_root.modulate.a = 0.0
	_root.visible = true
	create_tween().tween_property(_root, "modulate:a", 1.0, 0.2)


func _show(view: Dictionary) -> void:
	title = String(view.get("title", ""))
	where = String(view.get("where", ""))
	floors = view.get("floors", [])
	areas = once_each(view.get("areas", []))
	doors = view.get("doors", [])
	world = reach(floors, areas, doors, view.get("bounds", Rect2()))
	_plan = plan(floors, world)
	zoom = 1.0
	pan = Vector2.ZERO
	_hover = {}
	_read()
	_head.text = title if not title.is_empty() else "Here"
	_sub.text = where
	_say()


## The cell's view with only what you've seen in it (World, the fog): the floors, the doors by
## them, the parts of the street with anything seen in them. As it is with no fog to ask.
func fogged(view: Dictionary, w: World) -> Dictionary:
	_seen = -1
	if w == null:
		return view
	w.look()
	var known: Variant = w.seen()
	if not known is Dictionary:
		return view
	var out := view.duplicate()
	var fl: Array = []
	for p: Vector3 in view.get("floors", []):
		if (known as Dictionary).has(WalkGrid.square(p)):
			fl.append(p)
	_seen = World.share(view.get("floors", []), known)
	out["floors"] = fl
	var ds: Array = []
	for d: Dictionary in view.get("doors", []):
		var sq := WalkGrid.square(d["at"])
		var near := false
		for dx in range(-1, 2):
			for dz in range(-1, 2):
				near = near or (known as Dictionary).has(sq + Vector2i(dx, dz))
		if near:
			ds.append(d)
	out["doors"] = ds
	var ar: Array = []
	for a: Dictionary in view.get("areas", []):
		var b: Array = a["box"]
		for p: Vector3 in fl:
			if p.x >= b[0] and p.x <= b[2] and p.z >= b[1] and p.z <= b[3]:
				ar.append(a)
				break
	out["areas"] = ar
	out["known"] = known
	return out


## Tab: the ward, or back to the cell.
func swap() -> void:
	on_ward = not on_ward
	if on_ward and _ward.is_empty():
		_ward = ward.call() if ward.is_valid() else _ward_here()
	_show(_ward if on_ward else _local)
	_pick = clampi(_pick, 0, maxi(0, (_ward.get("index", []) as Array).size() - 1))
	Sound.play("UiTick")


## The ward as the scene the page is on knows it: its cells' folder, the fog, the open leads and
## the stands you can hire at.
func _ward_here() -> Dictionary:
	var scene := get_parent()
	var here := String(scene.get("_here")) if scene != null and scene.get("_here") != null else ""
	if here.is_empty():
		return {}
	var dir := here.get_base_dir()
	var leads: Array = []
	var book: Variant = scene.get("_book")
	if book is Casebook:
		for id: String in (book as Casebook).order:
			if (book as Casebook).state_of(id) == Casebook.OPEN and (book as Casebook).leads.has(id):
				leads.append((book as Casebook).leads[id])
	var stands: Array = []
	var trips := Passage.new()
	if trips.load_all():
		for i in trips.stages.size():
			if trips.built(i):
				stands.append(trips.stages[i])
	var v := WardMap.view(dir, World.here.seen_all(dir) if World.here != null else {}, leads, stands)
	v["dir"] = dir
	v["cell"] = here.get_file().get_basename()
	return v


## Where a thing on the ward is from you, and which way: "NE, 42 paces". Empty off the ward.
func bearing_to(at: Vector2) -> String:
	var you: Variant = _now.get("you")
	return WardMap.bearing(Vector2(you.x, you.z), at) if on_ward and you is Vector3 else ""


## E on the ward: turn to face the row W and S are on, and shut the map.
func face_pick() -> bool:
	var index: Array = _ward.get("index", [])
	var you: Variant = _now.get("you")
	if not on_ward or index.is_empty() or not you is Vector3:
		return false
	var to: Vector2 = index[_pick]["at"]
	var d := to - Vector2(you.x, you.z)
	if d.length() < WardMap.PACE * WardMap.HERE:
		return false
	var scene := get_parent()
	if scene != null and scene.get("_yaw") != null:
		scene.set("_yaw", -deg_to_rad(WardMap.heading(d)))   # Hud.facing's other way round
	end()
	return true


func end() -> void:
	if not open:
		return
	open = false
	if live:
		live = false
		running.emit(false)
	_root.visible = false
	Sound.play("UiClose")
	closed.emit()


# ---------------------------------------------------------------- the sums
## The part of the cell the page covers: everything there's a floor, a name or a door for, and no
## further out than the cell says it goes.
static func reach(at: Array, named: Array, ways: Array, edge: Rect2 = Rect2()) -> Rect2:
	var r := Rect2()
	var any := false
	var points: Array[Vector2] = []
	for p: Vector3 in at:
		points.append(Vector2(p.x, p.z))
	for a: Dictionary in named:
		var b: Array = a["box"]
		points.append(Vector2(b[0], b[1]))
		points.append(Vector2(b[2], b[3]))
	for d: Dictionary in ways:
		var w: Vector3 = d["at"]
		points.append(Vector2(w.x, w.z))
	for p: Vector2 in points:
		if not any:
			r = Rect2(p, Vector2.ZERO)
			any = true
		else:
			r = r.expand(p)
	if not any:
		return Rect2(-20, -20, 40, 40)
	r = r.grow(PAD)
	if edge.has_area():
		r = r.intersection(edge.grow(PAD))
	return r


## The floors as a picture, one pixel to a square: the higher the ground the lighter, so the tiers
## read without a key. Transparent where there's no floor (inside a building, the water).
static func plan(at: Array, over: Rect2) -> ImageTexture:
	var w := maxi(1, ceili(over.size.x / TILE))
	var h := maxi(1, ceili(over.size.y / TILE))
	var img := Image.create_empty(w, h, false, Image.FORMAT_RGBA8)
	img.fill(Color(0, 0, 0, 0))
	var lo := INF
	var hi := -INF
	for p: Vector3 in at:
		lo = minf(lo, p.y)
		hi = maxf(hi, p.y)
	for p: Vector3 in at:
		var px := floori((p.x - over.position.x) / TILE)
		var py := floori((p.z - over.position.y) / TILE)
		if px < 0 or py < 0 or px >= w or py >= h:
			continue
		var t := 0.0 if hi - lo < 0.1 else (p.y - lo) / (hi - lo)
		img.set_pixel(px, py, Color(PAPER, 1.0).darkened(0.62 - 0.32 * t))
	return ImageTexture.create_from_image(img)


## How many pixels a metre is on a sheet `size` across, and where the world's corner lands.
func scale_for(size: Vector2) -> float:
	if world.size.x <= 0.0 or world.size.y <= 0.0:
		return 1.0
	return minf(size.x / world.size.x, size.y / world.size.y) * zoom


## A place in the world (x, z) to a point on the sheet, and back.
func to_sheet(at: Vector2, size: Vector2) -> Vector2:
	var k := scale_for(size)
	return size * 0.5 + (at - world.get_center() - pan) * k


func to_world(p: Vector2, size: Vector2) -> Vector2:
	var k := scale_for(size)
	return (p - size * 0.5) / k + world.get_center() + pan


## Which thing is under a point on the sheet: a person first (they're small and they move), then a
## door, then the part of the street it's in. {} for nothing.
func pick(p: Vector2, size: Vector2) -> Dictionary:
	var best := {}
	var d := NEAR
	var people: Array = _now.get("people", [])
	for i in people.size():
		var at: Vector3 = people[i]["at"]
		var e := to_sheet(Vector2(at.x, at.z), size).distance_to(p)
		if e < d:
			d = e
			best = {"kind": "person", "i": i}
	if not best.is_empty():
		return best
	d = NEAR
	for i in doors.size():
		var at: Vector3 = doors[i]["at"]
		var e := to_sheet(Vector2(at.x, at.z), size).distance_to(p)
		if e < d:
			d = e
			best = {"kind": "door", "i": i}
	if not best.is_empty():
		return best
	var w := to_world(p, size)
	for i in areas.size():
		var b: Array = areas[i]["box"]
		if w.x >= b[0] and w.x <= b[2] and w.y >= b[1] and w.y <= b[3]:
			return {"kind": "area", "i": i}
	return {}


## What the side says about the thing under the pointer: [name, line].
func about(h: Dictionary) -> PackedStringArray:
	if h.is_empty() and on_ward:
		return PackedStringArray(["The ward", index_text()])
	if h.is_empty():
		# nothing under the pointer: how the street's doing, this hour
		if _now.has("list"):
			var list := listed(_now["list"])
			return PackedStringArray(["The street", list]) if not list.is_empty() else PackedStringArray(["", ""])
		var street: Array = _now.get("street", [])
		return PackedStringArray(["The street", "\n".join(street)]) if not street.is_empty() else PackedStringArray(["", ""])
	match String(h["kind"]):
		"person":
			var p: Dictionary = _now.get("people", [])[int(h["i"])]
			var job := String(p.get("job", ""))
			var line := String(p.get("doing", ""))
			if not job.is_empty():
				line = "%s. %s" % [job.capitalize(), line] if not line.is_empty() else job.capitalize()
			if not String(p.get("state", "")).is_empty():
				line += "\n" + String(p["state"])
			if p.get("wanted", false):
				line += "\nThe casebook wants a word."
			return PackedStringArray([String(p.get("name", "Somebody")), line])
		"door":
			var d: Dictionary = doors[int(h["i"])]
			if on_ward:
				var bits: PackedStringArray = [bearing_to(Vector2(d["at"].x, d["at"].z))]
				if not String(d.get("what", "")).is_empty():
					bits.append(String(d["what"]).capitalize() + ".")
				if not String(d.get("lead", "")).is_empty():
					bits.append("The casebook: " + String(d["lead"]).to_lower() + ".")
				return PackedStringArray([String(d["name"]), "\n".join(bits)])
			var line := "Shut." if d.get("shut", false) else ("A way out." if d.get("way", false) else "A door.")
			if d.get("wanted", false):
				line += "\nSomething the casebook wants is in there."
			return PackedStringArray([String(d["name"]), line])
		"area":
			return PackedStringArray([String(areas[int(h["i"])]["name"]), ""])
	return PackedStringArray(["", ""])


## The street's list (Ward.street_list) as the side shows it: a small amber head over each lot, the
## place in paper and what it's at in the dim.
## The ward's index as the side shows it: what the casebook wants first, in amber, then the rest,
## each with which way it is from you; the row W and S are on marked.
func index_text() -> String:
	var out: PackedStringArray = []
	var index: Array = _ward.get("index", [])
	if index.is_empty():
		return "Nowhere you've been is on it yet."
	for i in index.size():
		var m: Dictionary = index[i]
		var c := AMBER if m["wanted"] else PAPER
		var row := "[color=#%s]%s%s[/color]  %s" % [c.to_html(false), "> " if i == _pick else "", _bare(String(m["name"])),
				bearing_to(m["at"])]
		out.append("[b]%s[/b]" % row if i == _pick else row)
	return "\n".join(out)


static func listed(list: Array) -> String:
	var out: PackedStringArray = []
	for part: Dictionary in list:
		var rows: Array = part.get("rows", [])
		if rows.is_empty():
			continue
		if not out.is_empty():
			out.append("")
		out.append("[b][color=#%s]%s[/color][/b]" % [AMBER.to_html(false), String(part["head"]).to_upper()])
		for r: Array in rows:
			var what := String(r[1])
			out.append("[color=#%s]%s[/color]%s" % [PAPER.to_html(false), _bare(String(r[0])),
					"  " + _bare(what) if not what.is_empty() else ""])
	return "\n".join(out)


static func _bare(s: String) -> String:
	return s.replace("[", "[lb]")


# ---------------------------------------------------------------- every frame
func _process(_delta: float) -> void:
	if not open:
		return
	_read()
	var size := _sheet.size
	_hover = pick(_sheet.get_local_mouse_position(), size) if size.x > 0.0 else {}
	_say()
	_ground.queue_redraw()
	_marks.queue_redraw()


func _read() -> void:
	_now = read.call() if read.is_valid() else {}
	if on_ward:
		var you: Variant = _now.get("you")
		var at: Variant = null
		if you is Vector3 and _ward.has("dir"):
			at = WardMap.you_at(String(_ward["dir"]), String(_ward["cell"]), you)
		elif you is Vector3 and _ward.has("you_at"):
			at = (_ward["you_at"] as Callable).call(you)
		_now["you"] = Vector3(at.x, 0, at.y) if at is Vector2 else null
		_now["people"] = []
		_now.erase("list")
		_now.erase("street")


func _say() -> void:
	var a := about(_hover)
	_what.text = a[0]
	if _line.text != a[1]:
		_line.text = a[1]
		_fit_list.call_deferred()
	var hour := float(_now.get("hour", -1.0))
	var clock := "%02d:%02d  " % [int(hour), int(fposmod(hour, 1.0) * 60.0)] if hour >= 0.0 else ""
	var sky := Weather.words(Weather.now(get_parent())) if get_parent() != null else ""
	var seen := "" if on_ward or _seen < 0 else "\n%d%% of it seen" % _seen
	_sub.text = "%s\n%s%s%s%s" % [where, clock, "the street's going about its business" if live else "the street stood still",
			"\n" + sky if not sky.is_empty() else "", seen]
	if on_ward:
		_keys.text = "W  S  the list     E  face it\nWHEEL  in and out     DRAG  move it\nTAB  the street     M or ESC  shut"
	else:
		_keys.text = "SPACE  %s     WHEEL  in and out\nDRAG  move it     TAB  the ward\nM or ESC  shut%s" % [
				"stop it" if live else "let it run", "\nPG UP  PG DN  the list" if _list_long else ""]


## The side's list as big as it'll go and still fit under the heading; at its smallest, if it still
## runs past the keys, it turns over a screen at a time on Page Up and Page Down instead.
func _fit_list() -> void:
	if not open or _line.size.y <= 0.0:
		return
	var room := _line.size.y
	var fits := false
	for px: int in LIST_SIZES:
		_line.add_theme_font_size_override("normal_font_size", px)
		_line.add_theme_font_size_override("bold_font_size", px - 4)
		if _line.get_content_height() <= room + 0.5:
			fits = true
			break
	_list_long = not fits
	_list_top = 0
	_line.scroll_to_line(0)


## The list a screen on (+1) or back (-1), when it's longer than the side.
func turn_list(way: int) -> void:
	if not _list_long:
		return
	var shown := maxi(1, _line.get_visible_line_count())
	_list_top = clampi(_list_top + way * maxi(1, shown - 1), 0, maxi(0, _line.get_line_count() - shown))
	_line.scroll_to_line(_list_top)


func _draw_ground() -> void:
	if _plan == null:
		return
	var size := _sheet.size
	_ground.draw_texture_rect(_plan, Rect2(to_sheet(world.position, size), world.size * scale_for(size)), false)


func _draw_sheet() -> void:
	var size := _sheet.size
	_taken.clear()
	# the parts of the street, by name, faint and big under everything; one wider than its part
	# goes onto two lines, and none sits on another's
	for i in areas.size():
		var b: Array = areas[i]["box"]
		var mid := to_sheet(Vector2((b[0] + b[2]) * 0.5, (b[1] + b[3]) * 0.5), size)
		var wide := absf(b[2] - b[0]) * scale_for(size)
		var on: bool = _hover.get("kind", "") == "area" and int(_hover.get("i", -1)) == i
		_text(String(areas[i]["name"]), mid, AREA_SIZE, Color(AMBER, 1.0) if on else Color(AMBER, 0.8), _italic, wide)
	# the doors, and what's behind them
	for i in doors.size():
		var d: Dictionary = doors[i]
		var at: Vector3 = d["at"]
		var p := to_sheet(Vector2(at.x, at.z), size)
		var on: bool = _hover.get("kind", "") == "door" and int(_hover.get("i", -1)) == i
		var c := AMBER if on or d.get("wanted", false) else (DIM if d.get("shut", false) else PAPER)
		_marks.draw_rect(Rect2(p - Vector2(6, 6), Vector2(12, 12)), INK)   # an ink edge, so it holds on the paper
		_marks.draw_rect(Rect2(p - Vector2(4, 4), Vector2(8, 8)), c)
		_text(String(d["name"]), p + Vector2(0, -16), DOOR_SIZE, c, _serif)
		if on_ward and i == _pick:
			_marks.draw_arc(p, 11.0, 0.0, TAU, 24, AMBER, 2.0)   # the row the list's on
	# everybody, where they are
	var people: Array = _now.get("people", [])
	for i in people.size():
		var who: Dictionary = people[i]
		var at: Vector3 = who["at"]
		var p := to_sheet(Vector2(at.x, at.z), size)
		var on: bool = _hover.get("kind", "") == "person" and int(_hover.get("i", -1)) == i
		var c := PAPER
		if who.get("foe", false):
			c = DIM if who.get("down", false) else FOE
		elif who.get("wanted", false):
			c = AMBER
		_marks.draw_circle(p, 7.0 if on else 5.5, INK)
		_marks.draw_circle(p, 5.0 if on else 3.5, c)
		if on:
			_marks.draw_arc(p, 9.0, 0.0, TAU, 20, AMBER, 1.5)
	# you: an arrow the way you're facing
	var you: Variant = _now.get("you")
	if you is Vector3:
		var p := to_sheet(Vector2(you.x, you.z), size)
		var h := deg_to_rad(float(_now.get("heading", 0.0)))
		var fwd := Vector2(sin(h), -cos(h))
		var across := Vector2(-fwd.y, fwd.x)
		var arrow := PackedVector2Array([p + fwd * 11.0, p - fwd * 6.0 + across * 6.0,
				p - fwd * 3.0, p - fwd * 6.0 - across * 6.0])
		_marks.draw_colored_polygon(arrow, AMBER)
		arrow.append(arrow[0])
		_marks.draw_polyline(arrow, INK, 2.0, true)


func _text(s: String, at: Vector2, size: int, c: Color, font: Font, wide := INF) -> void:
	var lines := split_name(s, font, size, wide)
	var w := 0.0
	for l: String in lines:
		w = maxf(w, font.get_string_size(l, HORIZONTAL_ALIGNMENT_LEFT, -1, size).x)
	var tall := size * 1.15 * lines.size()
	var spot := clear_of(_taken, name_at(at, Vector2(w, tall), _sheet.size), Vector2(w, tall))
	_taken.append(Rect2(spot - Vector2(w, tall) * 0.5, Vector2(w, tall)))
	for k in lines.size():
		var lw := font.get_string_size(lines[k], HORIZONTAL_ALIGNMENT_LEFT, -1, size).x
		var o := spot + Vector2(-lw * 0.5, -tall * 0.5 + size * 1.15 * k + size * 0.85)
		_marks.draw_string_outline(font, o, lines[k], HORIZONTAL_ALIGNMENT_LEFT, -1, size, 5, INK)
		_marks.draw_string(font, o, lines[k], HORIZONTAL_ALIGNMENT_LEFT, -1, size, c)


## The parts to name, each once: a cell can give a part as a room (the corner says it) and as an
## area (the map names it), and the scene hands both, so the Gull's rooms came out twice.
static func once_each(parts: Array) -> Array:
	var out: Array = []
	var seen := {}
	for a: Dictionary in parts:
		var key := "%s %s" % [a.get("name", ""), a.get("box", [])]
		if not seen.has(key):
			seen[key] = true
			out.append(a)
	return out


## A name onto two lines, at the space nearest its middle, when it's wider than `wide`.
static func split_name(s: String, font: Font, size: int, wide: float) -> PackedStringArray:
	if font.get_string_size(s, HORIZONTAL_ALIGNMENT_LEFT, -1, size).x <= wide or not s.contains(" "):
		return PackedStringArray([s])
	var best := -1
	for i in s.length():
		if s[i] == " " and (best < 0 or absi(i - s.length() / 2) < absi(best - s.length() / 2)):
			best = i
	return PackedStringArray([s.left(best), s.substr(best + 1)])


## Where a name `room` big, wanted at `at` (its middle), goes so it's on nothing already put down:
## there if it can be, else the nearest step up or down that's clear.
static func clear_of(taken: Array, at: Vector2, room: Vector2) -> Vector2:
	for k in 9:
		var dy := room.y * ceilf(k / 2.0) * (1.0 if k % 2 == 1 else -1.0)
		var r := Rect2(at + Vector2(0, dy) - room * 0.5, room).grow(2.0)
		var free := true
		for t: Rect2 in taken:
			if t.intersects(r):
				free = false
				break
		if free:
			return at + Vector2(0, dy)
	return at


## Where a name `room` big goes for a thing at `at`: on it, but slid in off the sheet's edge so the
## frame doesn't cut it. A thing that's off the sheet altogether keeps its name off it too.
static func name_at(at: Vector2, room: Vector2, sheet: Vector2) -> Vector2:
	if at.x < 0.0 or at.y < 0.0 or at.x > sheet.x or at.y > sheet.y:
		return at
	var half := room.x * 0.5 + EDGE
	var x := at.x if sheet.x < half * 2.0 else clampf(at.x, half, sheet.x - half)
	var y := clampf(at.y, room.y * 0.65 + EDGE, maxf(room.y * 0.65 + EDGE, sheet.y - room.y * 0.35 - EDGE))
	return Vector2(x, y)


# ---------------------------------------------------------------- keys
## In or out by `steps` clicks of the wheel, keeping what's under `p` where it is.
func zoom_at(p: Vector2, steps: int, size: Vector2) -> void:
	var before := to_world(p, size)
	zoom = clampf(zoom * pow(1.25, steps), ZOOM_MIN, ZOOM_MAX)
	pan += before - to_world(p, size)


func _unhandled_input(event: InputEvent) -> void:
	if not open:
		return
	if event is InputEventKey and event.pressed and not event.echo:
		if Actions.pressed(event, &"page_back") or Actions.pressed(event, &"map"):
			end()
		elif Actions.pressed(event, &"page_alt"):
			live = not live
			running.emit(live)
			Sound.play("UiTick")
		elif Actions.pressed(event, &"page_tab"):
			swap()
		elif on_ward and Actions.pressed(event, &"page_down"):
			_pick = clampi(_pick + 1, 0, maxi(0, (_ward.get("index", []) as Array).size() - 1))
		elif on_ward and Actions.pressed(event, &"page_up"):
			_pick = maxi(0, _pick - 1)
		elif on_ward and Actions.pressed(event, &"page_take"):
			face_pick()
		elif Actions.pressed(event, &"page_read_down"):
			turn_list(1)
		elif Actions.pressed(event, &"page_read_up"):
			turn_list(-1)
		get_viewport().set_input_as_handled()   # nothing else under the page hears a key
	elif event is InputEventMouseButton:
		var size := _sheet.size
		var at: Vector2 = _sheet.get_local_mouse_position()
		if event.pressed and event.button_index == MOUSE_BUTTON_WHEEL_UP:
			zoom_at(at, 1, size)
		elif event.pressed and event.button_index == MOUSE_BUTTON_WHEEL_DOWN:
			zoom_at(at, -1, size)
		elif event.button_index == MOUSE_BUTTON_LEFT:
			_drag = event.pressed
		get_viewport().set_input_as_handled()
	elif event is InputEventMouseMotion and _drag:
		pan -= event.relative / maxf(scale_for(_sheet.size), 0.001)
		get_viewport().set_input_as_handled()
