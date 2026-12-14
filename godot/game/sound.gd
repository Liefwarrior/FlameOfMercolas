class_name Sound
extends Node
## Everything you hear. There's one of these for the whole run and it hangs off the root, not the
## cell, so walking through a door doesn't cut the music. Anything in the game says
## Sound.play("DoorOpen") or Sound.play_at("FootstepStone", where) and that's all the wiring is.
##
## What plays for what isn't in here. It's the old build's sound map,
## content/raws/audio/sound_map.json, read the way the old build read it: an event has tiers, the
## first tier with a file on disk wins, and one of that tier's files is picked each time. The
## licensed sets (Kenney, the Lord of Trojia audio) aren't in the repo -- they sit in
## godot/licensed/audio/<root>, or where the old build kept them under content/art -- so a fresh
## checkout falls through to the Little Robot tier where the map has one, and says nothing where
## it hasn't. Change a sound in the map, not here.
##
## Three things run on their own. A bed for the kind of place you're in (BEDS): a loop, and a few
## things that happen now and then, with the wind and the water made under it (game/hiss.gd). The
## music for it (TUNES). And the fades between them. The
## docks and a roof are the old build's pick, unchanged: one track for the docks at peace, one
## for the docks in a fight, one under a roof. Under the ward is new, because that's where the
## fighting is now: the roof's track at peace, the docks' fight track when it starts, and in
## the Parlour the one the old build kept back for the end and never played.
##
## --sound-log prints every event as it plays. --hear=C:/some/file.wav keeps what came out of the
## master bus for the whole run, which is how a drive gets listened to afterwards.

## loop: the event, how loud by day, how loud by night.
## now: the event, the shortest and longest wait between two of them in seconds, how loud by day
## and by night. They come from somewhere round you, not from the middle of your head.
const BEDS := {
	"harbour": {"loop": ["AmbienceCoastal", 0.72, 0.86], "now": [
		["WaterDrip", 5.0, 13.0, 0.22, 0.32], ["WadeSplash", 9.0, 22.0, 0.16, 0.12], ["HarbourBell", 50.0, 140.0, 0.10, 0.05]]},
	"interior": {"loop": ["AmbienceStone", 0.11, 0.13], "now": [["Creak", 9.0, 25.0, 0.28, 0.35]]},
	"underground": {"loop": ["AmbienceCave", 0.8, 0.8], "now": [["WaterDrip", 3.0, 9.0, 0.30, 0.30]]},
}
## A zone's two tracks, at peace and in a fight, each with the trim in dB that sits it under the
## steps and the voices of the place. They're files under the lot root's music folder.
const TUNES := {
	"docks": [["music/13_whispers_of_the_abyss_loop.ogg", 5.5], ["music/14_chains_of_the_damned_loop.ogg", 2.0]],
	"interior": [["music/35_tomb_of_echoes_loop.ogg", -3.0], ["music/35_tomb_of_echoes_loop.ogg", -3.0]],
	"under": [["music/35_tomb_of_echoes_loop.ogg", -3.0], ["music/14_chains_of_the_damned_loop.ogg", 2.0]],
	"parlour": [["music/35_tomb_of_echoes_loop.ogg", -3.0], ["music/15_the_final_eclipse_loop.ogg", 5.0]],
}
const TUNE_ROOT := "lot"
const FADE := 2.5       # the music's crossfade, both ways
const BED_FADE := 1.4   # and one place's air into the next
const CALM := 10.0      # seconds with nobody up and no blow thrown before the fight's track gives way
const FLAT := 10
const PLACED := 14

static var _it: Sound

var _args: Dictionary = {}
var _log := false
var _off := false
var _map: Dictionary = {}       # the map's events, as written
var _roots: Dictionary = {}     # a root's name -> the folders it might be in, first found wins
var _found: Dictionary = {}     # an event -> what it came to on this disk
var _streams: Dictionary = {}   # a file -> its stream, read the once
var _rng := RandomNumberGenerator.new()
var _flat: Array[AudioStreamPlayer] = []
var _placed: Array[AudioStreamPlayer3D] = []
var _next_flat := 0
var _next_placed := 0
var _bed: Array[AudioStreamPlayer] = []
var _bed_vol: Array[float] = [0.0, 0.0]
var _bed_on := 0
var _bed_is := "-"
var _bed_want := ""
var _now: Array = []            # the bed's now-and-thens, each with the seconds till its next
var _tune: Array[AudioStreamPlayer] = []
var _tune_vol: Array[float] = [0.0, 0.0]
var _tune_file: Array[String] = ["", ""]
var _tune_on := 0
var _tune_at: Dictionary = {}   # a track -> where it had got to when it was last faded out
var _zone := ""
var _fight := 0.0
var _day := 1.0
var _tape: AudioEffectRecord
var _hiss := Hiss.new(int(Time.get_ticks_usec()))   # the wind and the water, made as it plays
var _hiss_out: AudioStreamPlayer
var _hiss_feed: AudioStreamGeneratorPlayback
var _share: Dictionary = {}     # a bed -> how far it's faded in, for the made air
var _tape_to := ""


## The one voice of the run, made the first time a cell asks for it.
static func start(tree: SceneTree, args: Dictionary) -> Sound:
	if _it == null or not is_instance_valid(_it):
		_it = Sound.new()
		_it.name = "Sound"
		_it._args = args
		tree.root.add_child.call_deferred(_it)
	return _it


static func play(called: String, gain: float = 1.0) -> void:
	if _it != null:
		_it._say.call_deferred(called, gain, null, false)


## At a place in the world: it falls away with distance and comes from where it is.
static func play_at(called: String, at: Vector3, gain: float = 1.0) -> void:
	if _it != null:
		_it._say.call_deferred(called, gain, at, false)


## What kind of place this is. `bed` is a key of BEDS, `zone` a key of TUNES; "" is silence.
static func place(bed: String, zone: String) -> void:
	if _it != null:
		_it._bed_want = bed
		_it._zone = zone


## 1 in daylight, 0 in the dark. The beds are a little different at night.
static func day(light: float) -> void:
	if _it != null:
		_it._day = clampf(light, 0.0, 1.0)


## Where the made wind and water are, each 0..1: for the checks.
static func air_made() -> Array:
	return [0.0, 0.0] if _it == null else [_it._hiss.gain[0], _it._hiss.gain[1]]


## A blow landed or taken: the fight's track comes up, and stays till it's been quiet a while.
static func blow() -> void:
	if _it != null:
		_it._fight = CALM


## Somebody's still up and coming. Keeps a fight's track going, and doesn't start one.
static func heat() -> void:
	if _it != null and _it._fight > 0.0:
		_it._fight = CALM


static func calm() -> void:
	if _it != null:
		_it._fight = 0.0


## What an event would play here: how many files, and from which root. For the checks.
static func knows(called: String) -> int:
	return 0 if _it == null else (_it._event(called)["files"] as Array).size()


func _ready() -> void:
	process_mode = Node.PROCESS_MODE_ALWAYS   # the pause page clicks, and the music doesn't stop for it
	_log = _args.has("sound-log")
	_off = _args.has("shots")                 # a set of frames is taken in silence
	_rng.randomize()
	var fx := &"Effects" if AudioServer.get_bus_index("Effects") >= 0 else &"Master"
	var music := &"Music" if AudioServer.get_bus_index("Music") >= 0 else &"Master"
	for i in FLAT:
		var p := AudioStreamPlayer.new()
		p.bus = fx
		add_child(p)
		_flat.append(p)
	for i in PLACED:
		var p := AudioStreamPlayer3D.new()
		p.bus = fx
		p.unit_size = 5.0
		p.max_distance = 34.0
		add_child(p)
		_placed.append(p)
	for i in 2:
		var b := AudioStreamPlayer.new()
		b.bus = fx
		add_child(b)
		_bed.append(b)
		var t := AudioStreamPlayer.new()
		t.bus = music
		add_child(t)
		_tune.append(t)
	_read()
	# the wind and the water aren't files: they're made here, the way the old mixer made them
	if not _off:
		_hiss.trim = clampf(float(_args.get("hiss", "1")), 0.0, 4.0)
		var gen := AudioStreamGenerator.new()
		gen.mix_rate = Hiss.RATE
		gen.buffer_length = 0.2
		_hiss_out = AudioStreamPlayer.new()
		_hiss_out.bus = fx
		_hiss_out.stream = gen
		add_child(_hiss_out)
		_hiss_out.play()
		_hiss_feed = _hiss_out.get_stream_playback() as AudioStreamGeneratorPlayback
	# nothing leaves the game louder than full: a kill on top of a door on top of the music, with
	# every dial at ten, gets held under the ceiling and doesn't crackle
	var held := false
	for i in AudioServer.get_bus_effect_count(0):
		held = held or AudioServer.get_bus_effect(0, i) is AudioEffectHardLimiter
	if not held:
		var lid := AudioEffectHardLimiter.new()
		lid.ceiling_db = -0.5
		AudioServer.add_bus_effect(0, lid)
	if _args.has("hear") and not _off:
		_tape = AudioEffectRecord.new()
		AudioServer.add_bus_effect(0, _tape)
		_tape.set_recording_active(true)
		_tape_to = String(_args["hear"])


func _read() -> void:
	var content := Talk.home().path_join("../content").simplify_path()
	var d: Variant = JSON.parse_string(FileAccess.get_file_as_string(content.path_join("raws/audio/sound_map.json")))
	if not (d is Dictionary):
		print("sound: no sound map to read, so nothing plays")
		return
	_map = d.get("events", {})
	var mine := Talk.home().path_join("licensed/audio")   # a build has the sets copied in beside it
	var roots: Dictionary = d.get("roots", {})
	for r: String in roots:
		_roots[r] = [mine.path_join(r), content.path_join(String(roots[r]))]
	var with := 0
	var from := {}
	for called: String in _map:
		var e := _event(called)
		if not (e["files"] as Array).is_empty():
			with += 1
			from[e["tier"]] = int(from.get(e["tier"], 0)) + 1
	var tunes := 0
	for zone: String in TUNES:
		for t: Array in TUNES[zone]:
			tunes += 1 if not _tune_path(String(t[0])).is_empty() else 0
	print("sound: %d of %d events have something to play (%s), %d of %d tracks" % [with, _map.size(),
			", ".join(from.keys().map(func(k: String) -> String: return "%s %d" % [k, from[k]])), tunes, TUNES.size() * 2])


## An event as it comes to on this disk: the first tier with a file in it, and its files.
func _event(called: String) -> Dictionary:
	if _found.has(called):
		return _found[called]
	var e: Dictionary = _map.get(called, {})
	var out := {"files": [], "gain": float(e.get("gain", 1.0)), "vol": e.get("volume", [1.0, 1.0]),
			"pitch": e.get("pitch", [1.0, 1.0]), "with": e.get("with", []), "last": -1, "tier": ""}
	for t: Dictionary in e.get("tiers", []):
		var db := float(t["gainDb"]) if t.get("gainDb") != null else 0.0
		for f: Variant in t.get("files", []):
			var rel := String(f["file"]) if f is Dictionary else String(f)
			var own := float(f["gainDb"]) if f is Dictionary and f.get("gainDb") != null else db
			for base: String in _roots.get(String(t.get("root", "")), []):
				if FileAccess.file_exists(base.path_join(rel)):
					(out["files"] as Array).append([base.path_join(rel), db_to_linear(own)])
					break
		if not (out["files"] as Array).is_empty():
			out["tier"] = String(t.get("root", ""))
			break
	_found[called] = out
	return out


func _stream(path: String, looped: bool = false) -> AudioStream:
	var key := path + ("#loop" if looped else "")
	if not _streams.has(key):
		var s := AudioStreamOggVorbis.load_from_file(path)
		if s != null:
			s.loop = looped
		_streams[key] = s
	return _streams[key]


func _tune_path(rel: String) -> String:
	for base: String in _roots.get(TUNE_ROOT, []):
		if FileAccess.file_exists(base.path_join(rel)):
			return base.path_join(rel)
	return ""


## `around` is for the bed's now-and-thens: a side to come from and no falling away.
func _say(called: String, gain: float, at: Variant, around: bool, depth: int = 0) -> void:
	if _off:
		return
	var e := _event(called)
	if depth < 2:
		for more: String in e["with"]:
			_say(more, gain, at, around, depth + 1)
	var files: Array = e["files"]
	if files.is_empty():
		if _log:
			print("sound: %s -- nothing on this disk plays it" % called)
		return
	var k := _rng.randi_range(0, files.size() - 1)
	if files.size() > 1 and k == int(e["last"]):
		k = (k + 1) % files.size()   # never the same one twice running
	e["last"] = k
	var s := _stream(String(files[k][0]))
	if s == null:
		return
	var vol: Array = e["vol"]
	var pitch: Array = e["pitch"]
	var db := linear_to_db(maxf(0.0001, gain * float(e["gain"]) * float(files[k][1])
			* _rng.randf_range(float(vol[0]), float(vol[1]))))
	var rate := _rng.randf_range(float(pitch[0]), float(pitch[1]))
	if at == null:
		var p := _free_of(_flat, _next_flat) as AudioStreamPlayer
		_next_flat = (_flat.find(p) + 1) % FLAT
		p.stream = s
		p.volume_db = db
		p.pitch_scale = rate
		p.play()
	else:
		var p3 := _free_of(_placed, _next_placed) as AudioStreamPlayer3D
		_next_placed = (_placed.find(p3) + 1) % PLACED
		p3.stream = s
		p3.volume_db = db
		p3.pitch_scale = rate
		p3.attenuation_model = (AudioStreamPlayer3D.ATTENUATION_DISABLED if around
				else AudioStreamPlayer3D.ATTENUATION_INVERSE_DISTANCE)
		p3.global_position = at
		p3.play()
	if _log:
		print("sound: %s (%s, %s)%s" % [called, e["tier"], String(files[k][0]).get_file(),
				"" if at == null or around else " at %.0f, %.0f" % [(at as Vector3).x, (at as Vector3).z]])


## One that's not busy, or failing that the one that's been busy longest.
func _free_of(pool: Array, from: int) -> Node:
	for i in pool.size():
		var p: Node = pool[(from + i) % pool.size()]
		if not p.call("is_playing"):
			return p
	return pool[from % pool.size()]


func _process(delta: float) -> void:
	if _off:
		return
	_air(delta)
	_made(delta)
	_music(delta)


## The bed: one place's loop fades into the next, and the now-and-thens keep their own time.
func _air(delta: float) -> void:
	if _bed_want != _bed_is:
		_bed_is = _bed_want
		_bed_on = 1 - _bed_on
		_now = []
		var here: AudioStreamPlayer = _bed[_bed_on]
		here.stop()
		_bed_vol[_bed_on] = 0.0
		if BEDS.has(_bed_is):
			var files: Array = _event(String(BEDS[_bed_is]["loop"][0]))["files"]
			if not files.is_empty():
				here.stream = _stream(String(files[0][0]), true)
				here.volume_db = -80.0
				here.play()
			for row: Array in BEDS[_bed_is]["now"]:
				_now.append([row, _rng.randf_range(float(row[1]), float(row[2])) * _rng.randf_range(0.3, 1.0)])
			if _log:
				print("sound: the air is %s%s" % [_bed_is, "" if not files.is_empty() else " -- and there's no loop for it here"])
		elif _log:
			print("sound: the air is nothing")
	for i in 2:
		var want := 0.0
		if i == _bed_on and BEDS.has(_bed_is):
			var loop: Array = BEDS[_bed_is]["loop"]
			want = lerpf(float(loop[2]), float(loop[1]), _day)
		_bed_vol[i] = move_toward(_bed_vol[i], want, delta / BED_FADE)
		var b: AudioStreamPlayer = _bed[i]
		if b.playing:
			b.volume_db = linear_to_db(maxf(0.0001, _bed_vol[i]))
			if i != _bed_on and _bed_vol[i] <= 0.0:
				b.stop()
	var cam := get_viewport().get_camera_3d()
	for n: Array in _now:
		n[1] = float(n[1]) - delta
		if float(n[1]) > 0.0:
			continue
		var row: Array = n[0]
		n[1] = _rng.randf_range(float(row[1]), float(row[2]))
		var gain := lerpf(float(row[4]), float(row[3]), _day)
		if cam == null:
			_say(String(row[0]), gain, null, false)
		else:
			var way := _rng.randf_range(0.0, TAU)
			_say(String(row[0]), gain, cam.global_position + Vector3(cos(way), 0.2, sin(way)) * 6.0, true)


## The made air follows the beds the way their loops do, faded across on the same clock.
func _made(delta: float) -> void:
	if BEDS.has(_bed_is) and not _share.has(_bed_is):
		_share[_bed_is] = 0.0
	for bed: String in _share.keys():
		_share[bed] = move_toward(float(_share[bed]), 1.0 if bed == _bed_is else 0.0, delta / BED_FADE)
		if float(_share[bed]) <= 0.0 and bed != _bed_is:
			_share.erase(bed)
	_hiss.want(_share, _day)
	if _hiss_feed == null:
		return
	var frames := _hiss_feed.get_frames_available()
	if frames <= 0:
		return
	if _hiss.quiet():
		var hush := PackedVector2Array()
		hush.resize(frames)
		_hiss_feed.push_buffer(hush)
	else:
		_hiss_feed.push_buffer(_hiss.fill(frames))


## The music: the zone's track for peace or for a fight, faded across, and a track that's been
## away picks up where it left off, so coming out of a door isn't the same eight bars again.
func _music(delta: float) -> void:
	_fight = maxf(0.0, _fight - delta)
	var want := ""
	var trim := 0.0
	if TUNES.has(_zone):
		var t: Array = TUNES[_zone][1 if _fight > 0.0 else 0]
		want = _tune_path(String(t[0]))
		trim = float(t[1])
	if want != _tune_file[_tune_on]:
		var old: AudioStreamPlayer = _tune[_tune_on]
		if old.playing:
			_tune_at[_tune_file[_tune_on]] = old.get_playback_position()
		_tune_on = 1 - _tune_on
		var next: AudioStreamPlayer = _tune[_tune_on]
		if next.playing and _tune_file[_tune_on] != want:
			next.stop()
		_tune_file[_tune_on] = want
		if not want.is_empty() and not next.playing:
			var s := _stream(want, true)
			if s != null:
				next.stream = s
				next.volume_db = -80.0
				_tune_vol[_tune_on] = 0.0
				next.play(fmod(float(_tune_at.get(want, 0.0)), maxf(1.0, s.get_length())))
		next.set_meta("trim", trim)
		if _log:
			print("sound: the music is %s" % ("nothing" if want.is_empty() else want.get_file()))
	for i in 2:
		var goal := 1.0 if i == _tune_on and not _tune_file[i].is_empty() else 0.0
		_tune_vol[i] = move_toward(_tune_vol[i], goal, delta / FADE)
		var p: AudioStreamPlayer = _tune[i]
		if p.playing:
			p.volume_db = linear_to_db(maxf(0.0001, _tune_vol[i])) + float(p.get_meta("trim", 0.0))
			if i != _tune_on and _tune_vol[i] <= 0.0:
				_tune_at[_tune_file[i]] = p.get_playback_position()
				p.stop()
				_tune_file[i] = ""


func _exit_tree() -> void:
	if _tape != null and not _tape_to.is_empty():
		_tape.set_recording_active(false)
		var take := _tape.get_recording()
		if take != null:
			take.save_to_wav(_tape_to)
			print("sound: kept the run at %s" % _tape_to)
	if _it == self:
		_it = null
