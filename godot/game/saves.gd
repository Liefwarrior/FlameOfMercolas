class_name Saves
extends RefCounted
## Where a run is kept between sittings, and the settings.
##
## A save is one file of plain text: slot-1.json to slot-5.json, and slot-auto.json for the one
## the game keeps for you. It's Godot's own typed JSON (JSON.from_native), so a whole number
## comes back a whole number and where somebody fell comes back a place, and nothing in a save
## can make an object when it's read. A slot's picture is the jpg beside it.
##
## What's in one is the scene script's business (its _save and _load). This only knows the
## envelope: the version, when it was written, and the few lines a list of saves shows.
##
## The parts. Something with its own state to keep goes in a save, and through a door, without
## the scene's _save and _load knowing about it: it says part("its name", keep, take) once it's
## made in a cell, and its keep() goes in under "parts" with everything else. What comes back is
## handed to its take() -- straight away if it's already there, or when it says part(). A save
## from before there were parts has none, and loads the same as it always did.
##
## The one kept for you goes round by run, the old build's two autosaves: the first time a run
## (a new game, or a load) writes it, the one already there -- some other run's -- moves to
## slot-older.json first, and every write after that in the same run goes over it in place. So
## loading something old and walking through a door can't eat a newer game, and a new game never
## costs the last one its door. Any save can be deleted off the save and load lists.
##
## Settings are settings.json in the same folder. --saves=dir points all of it somewhere else,
## which is what a no-hands drive does so it never writes over anybody's game.

const VERSION := 1
const HAND := ["1", "2", "3", "4", "5"]     # the slots you save into yourself
const AUTO := "auto"                        # the one written for you at a door
const OLDER := "older"                      # ...and the one before it, from the run before this one
const DEFAULTS := {"volume": 8, "effects": 8, "music": 6, "day": 1440, "dial": 0,
		"window": 0, "window_size": 0, "brightness": 5, "view": 78, "text": 0, "subtitles": 1, "subtitle_size": 0}
## The old build's VIDEO rows (native controls.hpp). The window: 0 a window, 1 the whole screen
## (the desktop as it is, no mode switch). Its size while it's a window: 0 leaves it as it opened.
const WINDOWS := [[0, "Windowed"], [1, "Full screen"]]
const SIZES := [[0, "As opened"], [1, "1280 x 720"], [2, "1600 x 900"], [3, "1920 x 1080"], [4, "2560 x 1440"]]
## Brightness 0 to 10, 5 the picture as it's lit. Each step either side is a tenth on the gamma,
## the old build's brightnessGamma: 0.5 to 1.5 end to end.
const LIT := 5
## The view angle, up and down, in degrees. 78 is what the game's always had.
const VIEWS := [50, 100, 2]
## Text size. Large is every page and the HUD a size up: the whole of what's drawn flat on the
## glass, by this much. The pages are laid out to take it at 1280 x 720 (tools/layout_check.gd).
const TEXT_SIZES := [[0, "Normal"], [1, "Large"]]
const LARGE := 1.25
const SWITCH := [[0, "Off"], [1, "On"]]
const SUB_SIZES := [[0, "Small"], [1, "Large"]]
## What everything flat is laid out against: the project's own size, stretched to the window.
const CANVAS := Vector2(1920, 1080)
## How long a whole day and night takes, in real minutes. Longest first, and the first is the
## clock on your wall.
const DAYS := [[1440, "24 hours"], [720, "12 hours"], [360, "6 hours"], [120, "2 hours"], [60, "1 hour"],
		[30, "30 minutes"]]
const BUSES := [["Master", "volume"], ["Effects", "effects"], ["Music", "music"]]
const MONTHS := ["Jan", "Feb", "Mar", "Apr", "May", "Jun", "Jul", "Aug", "Sep", "Oct", "Nov", "Dec"]

static var dir := "user://saves"
static var _parts: Dictionary = {}     # name -> [keep, take], this cell's
static var _pending: Dictionary = {}   # name -> what came back for a part that hasn't said part() yet
static var _sized := false       # the window's been given its size once this run
static var _gamma: Dictionary = {}   # brightness step -> its curve, made once
static var _rotated := false     # this run's moved the last run's door save along already


## A part of the save, by its name. `keep` gives what goes in (anything JSON.from_native takes),
## `take` gets it back. If something came back for it already it's taken now.
static func part(name: String, keep: Callable, take: Callable) -> void:
	_parts[name] = [keep, take]
	if _pending.has(name):
		var got: Variant = _pending[name]
		_pending.erase(name)
		take.call(got)


## What came back, out of a save or through a door: {name: what its keep gave}. A part that's
## there already takes its own now; the rest wait for theirs.
static func arrive(parts: Variant) -> void:
	_pending.clear()
	if not parts is Dictionary:
		return
	for name: String in (parts as Dictionary):
		if _parts.has(name):
			((_parts[name] as Array)[1] as Callable).call(parts[name])
		else:
			_pending[name] = parts[name]


## Every part's keep, and anything that came back for a part this cell never made, so it isn't
## lost on the way through.
static func kept() -> Dictionary:
	var out := _pending.duplicate(true)
	for name: String in _parts:
		var keep: Callable = (_parts[name] as Array)[0]
		if keep.is_valid():
			out[name] = keep.call()
	return out


static func has_part(name: String) -> bool:
	return _parts.has(name)


## A new cell: nobody's said part() in it yet.
static func forget_parts() -> void:
	_parts.clear()


static func path(slot: String) -> String:
	return dir.path_join("slot-%s.json" % slot)


static func picture_path(slot: String) -> String:
	return dir.path_join("slot-%s.jpg" % slot)


## A new run's starting: a new game, or a load. Its first door save moves the last run's along.
static func begin_run() -> void:
	_rotated = false


## Write a run into a slot. `picture` is what was on the glass, if anybody caught it.
static func write(slot: String, data: Dictionary, picture: Image = null) -> bool:
	DirAccess.make_dir_recursive_absolute(dir)
	if slot == AUTO and not _rotated:
		_rotated = true
		if FileAccess.file_exists(path(AUTO)):
			_move(path(AUTO), path(OLDER))
			_move(picture_path(AUTO), picture_path(OLDER))
	data["v"] = VERSION
	data["when"] = int(Time.get_unix_time_from_system())
	var f := FileAccess.open(path(slot), FileAccess.WRITE)
	if f == null:
		push_warning("saves: can't write %s (%d)" % [path(slot), FileAccess.get_open_error()])
		return false
	f.store_string(JSON.stringify(JSON.from_native(data), "\t"))
	f.close()
	if picture != null:
		var small: Image = picture.duplicate()
		small.resize(640, 360, Image.INTERPOLATE_LANCZOS)
		small.save_jpg(picture_path(slot), 0.82)
	elif FileAccess.file_exists(picture_path(slot)):
		DirAccess.remove_absolute(picture_path(slot))   # the old picture isn't of this
	return true


## Gone off the disk, picture and all. False if there was nothing there or the disk said no.
static func delete(slot: String) -> bool:
	if not FileAccess.file_exists(path(slot)):
		return false
	var ok := DirAccess.remove_absolute(path(slot)) == OK
	if FileAccess.file_exists(picture_path(slot)):
		DirAccess.remove_absolute(picture_path(slot))
	return ok


## A file to where another was, the other gone first (or a picture that isn't of it would stay).
static func _move(from: String, to: String) -> void:
	if FileAccess.file_exists(to):
		DirAccess.remove_absolute(to)
	if FileAccess.file_exists(from):
		DirAccess.rename_absolute(from, to)


## A slot's run, or nothing: no file, a file that isn't one of these, or one from another version.
static func read(slot: String) -> Dictionary:
	if not FileAccess.file_exists(path(slot)):
		return {}
	var json := JSON.new()
	if json.parse(FileAccess.get_file_as_string(path(slot))) != OK:
		return {}
	var got: Variant = JSON.to_native(json.data)
	if not got is Dictionary or int((got as Dictionary).get("v", 0)) != VERSION:
		return {}
	return got


static func picture(slot: String) -> Texture2D:
	if not FileAccess.file_exists(picture_path(slot)):
		return null
	var img := Image.load_from_file(picture_path(slot))
	return ImageTexture.create_from_image(img) if img != null else null


## Every slot with something in it, newest first: {slot, when, title, room, name, played}.
static func all() -> Array:
	var out: Array = []
	for slot: String in [AUTO, OLDER] + HAND:
		var d := read(slot)
		if d.is_empty():
			continue
		out.append({"slot": slot, "when": int(d.get("when", 0)), "title": String(d.get("title", "")),
				"room": String(d.get("room", "")), "name": String((d.get("who", {}) as Dictionary).get("name", "")),
				"played": float(d.get("played", 0.0))})
	out.sort_custom(func(a: Dictionary, b: Dictionary) -> bool: return a["when"] > b["when"])
	return out


## When a save was written, by this machine's clock: 12 Dec 06:40.
static func stamp(when: int) -> String:
	var zone: Dictionary = Time.get_time_zone_from_system()
	var t: Dictionary = Time.get_datetime_dict_from_unix_time(when + int(zone.get("bias", 0)) * 60)
	return "%d %s %02d:%02d" % [t["day"], MONTHS[int(t["month"]) - 1], t["hour"], t["minute"]]


## How long a run's been played: 0:42, 3:07.
static func span(seconds: float) -> String:
	var m := int(seconds / 60.0)
	return "%d:%02d" % [m / 60, m % 60]


# ---------------------------------------------------------------- settings
static func settings() -> Dictionary:
	var out: Dictionary = DEFAULTS.duplicate()
	var file := dir.path_join("settings.json")
	if FileAccess.file_exists(file):
		var json := JSON.new()
		if json.parse(FileAccess.get_file_as_string(file)) == OK and json.data is Dictionary:
			for k: String in json.data:
				out[k] = int(json.data[k])
	return out


## The day length the settings hold, as one of DAYS: the nearest, if a hand's been at the file.
static func day_minutes(s: Dictionary) -> int:
	var want := int(s.get("day", DEFAULTS["day"]))
	var best := int(DAYS[0][0])
	for d: Array in DAYS:
		if absi(int(d[0]) - want) < absi(best - want):
			best = int(d[0])
	return best


static func keep_settings(s: Dictionary) -> void:
	DirAccess.make_dir_recursive_absolute(dir)
	var f := FileAccess.open(dir.path_join("settings.json"), FileAccess.WRITE)
	if f != null:
		f.store_string(JSON.stringify(s, "\t"))
		f.close()


## Everything heard goes out through one of three buses: all of it, the world's own noises, and
## the music. Each is 0 to 10, and 0 is off. And the window and the text size, while it's at it.
static func apply(s: Dictionary) -> void:
	for pair: Array in BUSES:
		var bus := AudioServer.get_bus_index(pair[0])
		if bus < 0:
			AudioServer.add_bus()
			bus = AudioServer.bus_count - 1
			AudioServer.set_bus_name(bus, pair[0])
			AudioServer.set_bus_send(bus, "Master")
		var level := clampi(int(s.get(pair[1], DEFAULTS[pair[1]])), 0, 10)
		AudioServer.set_bus_mute(bus, level == 0)
		AudioServer.set_bus_volume_db(bus, linear_to_db(pow(maxf(level, 1.0) / 10.0, 2.0)))
	apply_window(s)


## The text size and the window, as the settings hold them. Cheap enough to call on every page:
## the text is one number on the window, and the window's only touched when it's not already so.
## Its size is only set the first time and when the row's changed (`sized`), so a window somebody's
## dragged bigger stays that way through a door.
static func apply_window(s: Dictionary, sized: bool = false) -> void:
	var tree := Engine.get_main_loop() as SceneTree
	if tree == null:
		return
	var w := tree.root
	w.content_scale_factor = LARGE if int(s.get("text", 0)) == 1 else 1.0
	if DisplayServer.get_name() == "headless":
		return
	var full := int(s.get("window", 0)) == 1
	if full and w.mode != Window.MODE_FULLSCREEN:
		w.mode = Window.MODE_FULLSCREEN
	elif not full and (w.mode == Window.MODE_FULLSCREEN or w.mode == Window.MODE_EXCLUSIVE_FULLSCREEN):
		w.mode = Window.MODE_WINDOWED
	var pick := clampi(int(s.get("window_size", 0)), 0, SIZES.size() - 1)
	if full or pick == 0 or (_sized and not sized):
		_sized = true
		return
	_sized = true
	var want := window_size(pick)
	var screen := DisplayServer.screen_get_usable_rect(w.current_screen)
	if w.size != want:
		w.size = want
		w.position = screen.position + (screen.size - want) / 2


## The window's size for a row of SIZES.
static func window_size(pick: int) -> Vector2i:
	var words := String(SIZES[clampi(pick, 1, SIZES.size() - 1)][1]).split(" x ")
	return Vector2i(int(words[0]), int(words[1]))


## F11: the other way from how it is now, kept, and done.
static func flip_window(s: Dictionary) -> void:
	var tree := Engine.get_main_loop() as SceneTree
	var full := tree != null and tree.root.mode == Window.MODE_FULLSCREEN
	s["window"] = 0 if full else 1
	keep_settings(s)
	apply_window(s)


## What the flat things on the glass are laid out against, for a window this size: the project's
## 1920 x 1080 stretched to fit it, and a fifth less of it again with large text.
static func canvas(window: Vector2i, large: bool) -> Vector2:
	var k := minf(window.x / CANVAS.x, window.y / CANVAS.y) * (LARGE if large else 1.0)
	return Vector2(window) / k


## Brightness on the world's light: nothing at all at 5, so the picture's as graded, and a gamma
## curve either side of it through the environment's colour correction.
static func light(env: Environment, s: Dictionary) -> void:
	if env == null:
		return
	var step := clampi(int(s.get("brightness", LIT)), 0, 10)
	if step == LIT:
		env.adjustment_color_correction = null
		return
	if not _gamma.has(step):
		var g := 1.0 + 0.1 * float(step - LIT)
		var grad := Gradient.new()
		var at := PackedFloat32Array()
		var cols := PackedColorArray()
		for i in 33:
			var x := float(i) / 32.0
			var y := pow(x, 1.0 / g)
			at.append(x)
			cols.append(Color(y, y, y))
		grad.offsets = at
		grad.colors = cols
		var tex := GradientTexture1D.new()
		tex.gradient = grad
		tex.width = 256
		_gamma[step] = tex
	env.adjustment_enabled = true
	env.adjustment_color_correction = _gamma[step]


## The view angle the settings hold, as one of VIEWS' stops.
static func view(s: Dictionary) -> float:
	return float(clampi(int(s.get("view", DEFAULTS["view"])), VIEWS[0], VIEWS[1]))


## VIEWS as a pick row's list.
static func views() -> Array:
	var out: Array = []
	var at: int = VIEWS[0]
	while at <= VIEWS[1]:
		out.append([at, "%d degrees" % at])
		at += VIEWS[2]
	return out
