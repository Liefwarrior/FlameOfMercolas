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
## Settings are settings.json in the same folder. --saves=dir points all of it somewhere else,
## which is what a no-hands drive does so it never writes over anybody's game.

const VERSION := 1
const HAND := ["1", "2", "3", "4", "5"]     # the slots you save into yourself
const AUTO := "auto"                        # the one written for you at a door
const DEFAULTS := {"volume": 8, "effects": 8, "music": 6, "day": 1440, "dial": 0}
## How long a whole day and night takes, in real minutes. Longest first, and the first is the
## clock on your wall.
const DAYS := [[1440, "24 hours"], [720, "12 hours"], [360, "6 hours"], [120, "2 hours"], [60, "1 hour"],
		[30, "30 minutes"]]
const BUSES := [["Master", "volume"], ["Effects", "effects"], ["Music", "music"]]
const MONTHS := ["Jan", "Feb", "Mar", "Apr", "May", "Jun", "Jul", "Aug", "Sep", "Oct", "Nov", "Dec"]

static var dir := "user://saves"


static func path(slot: String) -> String:
	return dir.path_join("slot-%s.json" % slot)


static func picture_path(slot: String) -> String:
	return dir.path_join("slot-%s.jpg" % slot)


## Write a run into a slot. `picture` is what was on the glass, if anybody caught it.
static func write(slot: String, data: Dictionary, picture: Image = null) -> bool:
	DirAccess.make_dir_recursive_absolute(dir)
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
	for slot: String in [AUTO] + HAND:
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
## the music. Each is 0 to 10, and 0 is off.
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
