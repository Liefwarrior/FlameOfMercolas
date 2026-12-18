extends Node3D
## Builds a scene out of a placement list (tools/unity_scene_to_json.py) and either walks it or shoots it.
##
##   godot --path godot                                  walk the default scene
##   godot --path godot -- --scene=res://licensed/scenes/x.json
##   godot --path godot -- --shots=C:/abs/dir            one PNG per camera in the list, then quit
##   godot --path godot -- --look=toon                   the banded look instead of the plain lit one
##
## The art it points at is licensed and lives under res://licensed (never in git).

const DEFAULT_SCENE := "res://licensed/scenes/knights_demo.json"
const ART_ROOT := "res://licensed/synty/"
const EYE := 1.68                # the eye, above the feet
const CROUCH_EYE := 1.05         # and crouched
const LIFT_REACH := 1.8          # metres: two tiles, how near a hand in a coat has to be (tavern.hpp's kReachQ8)
const STEP := 0.34               # the tallest thing walked up without a jump
const ARRIVE := 18.1    # the hour you step ashore, where a cell doesn't say: the evening the quay's lit for
const MORNING := 7.4    # and the hour the morning after
const RISE := 5.5       # sunup and sundown, and how high it gets between
const SET := 19.5
const PEAK := 62.0
const START_HAND := "cudgel"   # what's in your hand when you step off the boat
const START_CRAFT := "knit_the_skin"   # and the crafting you know: the old build's starter mend
const START := ["tarwalk_gull", "arrival"]   # where a new game puts you: ashore off a boat, facing the Gull
const BREATH := 4.5              # seconds stood where the way out put you, before the cards
# what --have= can put in your hand: an item out of the raws, and the kit's piece for it [fbx, mesh, material].
# The knife is the one the Old Stone's three carry.
## What a thing in the raws looks like in your hand: a kit piece by name, and how much to cut it
## along each axis. Only the pieces the cells already use are named, so they're known to be in the
## kit; anything else is a plain stick (_plain_arm) until somebody picks it a piece.
const LOOKS := {"knife": ["SM_Wep_Knife_Small_01"], "dagger": ["SM_Wep_Knife_Small_01"],
		"sleeve_knife": ["SM_Wep_Knife_Small_01"], "cudgel": ["SM_Prop_TorchStick_01", [0.9, 0.4, 0.9]]}
const HANDS := {"knife": ["PolygonDungeonRealms/Models/SM_Wep_Knife_Small_01.fbx", "SM_Wep_Knife_Small_01", "PolygonDungeonRealms_01_A"]}

var _args: Dictionary = {}
var _script_tries := 0          # how many looks a play's leg has had at the thing it's stood in front of
var _script_punch := false      # a play's punch leg has the left button: press, let go, press
var _script_mark: Node3D = null # and who it's for: the button's let go the step they're down, so nobody else gets one
var _room := ""                 # the sort of room this cell is, off tools/interiors.py's list; "" for the rest
var _meshes: Dictionary = {}
var _materials: Dictionary = {}
var _cams: Array = []
var _camera: Camera3D
var _player: CharacterBody3D
var _yaw := 0.0
var _pitch := 0.0
var _sun: DirectionalLight3D
var _env: Environment
var _psm: ProceduralSkyMaterial
var _hour := -1.0                # the run's clock, 0 to 24
var _lit := -1.0                 # the hour the light was last set for
var _boards: Array[AABB] = []    # what's timber to walk on: see _step_on
var _step_def := "stone"         # what the rest of the cell is underfoot
var _stride := 0.0               # how far you've come since your last footfall
var _sea := -10000.0             # where the water is, if the cell has any
var _day_min := 1440             # real minutes to a whole day and night
var _open_sky := false           # this cell is out under it, so the hour shows
var _sun0 := Vector2(-112.0, 19.0)   # the cell's own sun, where it was lit: azimuth, elevation
var _gold := 18.1                # the hour that sun belongs to
var _lamps: Array = []           # [lamp, how bright it was set], for turning down by day
var _day_glass: Array = []       # [material, its glow, its colour]: a window's pane, lit by the sun and not by itself
var _day_lamps: Array = []       # [lamp, how bright by day, its colour, where it is in _lamps]: the daylight a window lets in
var _smoke_fade: Gradient
var _faces := PackedVector3Array()
var _weight := {}   # piece name -> [how many of it, triangles each], for --weigh
var _places: Dictionary = {}     # name -> the cell's named place (what the sim will be handed)
var _drive: Array = []           # --drive=place,place,...: walk the player there, one leg at a time
var _leg_t := 0.0
var _sink := 0.0                # how far the eye is still behind the feet after a step up
var _eye := EYE                 # where the eye is, on its way up or down
var _crouched := false          # Ctrl: down on your haunches, half the pace, quiet feet (R15)
var _stealth: PackedInt32Array   # the sim's stealth_rules: what moving costs you in noise, the crouch's pace
var _drive_ms := PackedFloat32Array()
var _drive_why := PackedStringArray()   # and for each of those frames, where the time went
var _fight_timed := false          # a fight leg that isn't stopping for frames keeps the frame times too
var _rate_name := ""               # ...and so does a stretch of a talk drive between two rate legs
var _snap_skip := 0                # frames a picture was saved in aren't the game's, and aren't counted
var _rigs: Dictionary = {}       # rig file -> its bare skeleton, its bodies by name, its clips
var _unsettled: Array = []       # people still waiting to be stood on the ground
var _steps := 0
var _need_ground := true
var _people: Array = []          # {node, tags, yaw}: everybody in the cell, in file order
var _talk: Talk
var _panel: TalkPanel
var _focus := -1                 # who the player is looking at, as an index into _people
var _with := -1                  # who the player is speaking to
var _script: Array = []          # --talk=who:topic,topic;who:topic -- conversations to run without hands
var _script_t := 0.0
var _script_busy := false
var _script_who := ""
var _script_at := -1             # which of the people the drive has walked up to
var _script_n := 0               # how many of the ending's cards the drive has saved
var _book: Casebook
var _page: CasebookPanel
var _marks: Dictionary = {}      # index into _people -> the mark over their head
var _doors: Array = []           # the doors of this cell that go somewhere: the cell's record, plus node and open
var _door := -1                  # the door the player is looking at
var _shut := ""                  # what a door that doesn't open says for itself, while you look at it
var _door_marks: Dictionary = {} # index into _doors -> the mark over the lintel
var _clues: Array = []           # the things in this cell you read by looking: the cell's record, plus node
var _clue := -1                  # the one the player is looking at
var _clue_marks: Dictionary = {} # index into _clues -> the mark over it
var _reading := -1               # the one the player is bent over
var _shade: ColorRect            # the dark a door closes on
var _leaving := false
var _gates_armed := false        # a gate takes you only once you have stood clear of every gate
var _rooms: Array = []           # the named parts of this cell: name, and the box it fills
var _room_seen: Dictionary = {}  # index into _rooms -> true once the corner has said its name
var _title := ""                 # what this cell is called
var _where := ""                 # and what part of the city it's in
var _areas: Array = []           # the parts of a street the map names: name, and the box it covers
var _here := ""                  # this cell's file
var _grid: WalkGrid              # the cell in the sim's squares, read off the collision as it's needed
var _walkers: Array = []         # the people with somewhere to be: {i, legs, lens, waits, leg, along, seg, wait, speed}
var _water_y := -1000.0
var _sim_map: SimMap             # the cell as the sim reads it (game/sim_map.gd)
var _sim: Object                 # the C++ sim, when it's been built (game/sim_bridge.gd)
var _bounds := Rect2()           # where the cell ends for the sim, if it says
var _steel: Steel                # the fight, and the two bars (game/steel.gd). Null till the sim's built.
var _ring: Ring                  # the Ring of Illusion: its faces, and what the Watch has on each (game/ring.gd)
var _crimes: Crimes              # what's on your own name: the sim's crime ledger (game/crimes.gd)
var _offer: Object               # a hook's E (game/hooks.gd) that's up on the prompt, if one is
var _offer_said := ""
var _offer_at: Dictionary = {}
var _street: Street              # what the street does about a face, and about a blade (game/street.gd)
var _trade: Trade                # your purse, your pack and the ward's counters (game/trade.gd)
var _shop: TradePanel            # a counter on screen, opened out of a conversation
var _pack: PackPanel             # what's on you, on I (game/pack_panel.gd)
var _search: Search              # what's on the bodies and in the stashes, and what you've had out of them
var _ward: Ward                  # the street's purses: who's eating, drinking, working, abed (game/ward.gd)
var _lodging: Lodging            # a room at the Gull, if Venn's let you one (game/lodging.gd)
var _looting: SearchPanel        # a body or a stash, opened (game/search_panel.gd)
var _picking: LockPanel          # a locked stash with the wire in it (game/lock_panel.gd)
var _sheet: Sheet                # your skills, on the cell's sim (game/sheet.gd)
var _standing: Standing          # where you stand with the guilds, on the cell's sim (game/standing.gd)
var _paper: SheetPanel           # the sheet on K: the body, the skills, where you stand
var _stashes: Array = []         # this cell's stashes: their raws row and the look-box over them
var _stash := -1                 # the one the player is looking at
var _lying: Rest                 # where you can lie down here, and the wait page's rules (game/rest.gd)
var _beds: Array = []            # this cell's beds and lie-ups: their raws row and the look-box over them
var _bed := -1                   # the one the player is looking at
var _hud: Hud
var _paged := false              # a page was up over the world last frame
var _map: MapPage               # M: the cell from above, and everybody in it (game/map_page.gd)                    # the compass, the clock, the purse and the dot (game/hud.gd)
var _body := -1                  # the body the player is stood over, as the fight counts its foes
var _lifting := false            # crouched at somebody in reach: E is a hand in their coat, not a word
var _kit_index: Variant = null   # licensed/kit/index.json once it's been read, for making things to hold
var _guard_t := 0.0              # a drive's guard leg: how much longer the guard is held up
var _script_walk := false        # a drive's walk leg has the feet: what's next waits till you're there
var _pad: Pad                    # a gamepad, standing in for the keys (game/pad.gd)
var _cast_once := false          # the no-hands drive pressing C for one step
var _hung: Array = []            # what hangs on a chain: where it pivots, the way it faces, whether it's woken
var _hung_at: Dictionary = {}    # a hook, as text -> its place in _hung
var _hung_t := 0.0
var _foes: Array = []            # who the cell says has it in for you: {i, rec, arm}
var _arm := -1                   # the dropped thing the player is looking at, as the fight counts them
var _ember := false              # Gabri's ember would open on somebody if E went down now
var _plate: Label                # the two lines you're put down under
var _passage: Passage           # the boats and the carts: the stands, the fares, the hours (game/passage.gd)
var _stand := -1                 # the stage you're stood at, in hail of its hand
var _run: Dictionary = {}        # what's happened that the world shows: {"ended": true} once the last card's read
var _ending: Ending              # the cards, the credits and what next (game/ending.gd)
var _front: Front                # the title, the pause page and what hangs off them (game/front.gd)
var _titled := false             # this is the quay behind the title, and nobody's stood on it
var _title_at := Transform3D()   # where the title looks from
var _who: Dictionary = {}        # who stepped ashore: a name and the four numbers (game/front.gd)
var _made: Dictionary = {}       # what the homeland's trait and the past came to for them (game/making.gd)
var _played := 0.0               # seconds of this run
var _thumb: Image                # what was on the glass as the pause page came up
var _mat_recs: Dictionary = {}   # this cell's materials as its file has them: what a save needs to make a thing again
static var _snaps := 0           # how many menu frames the drive has saved, every cell together
## What comes through a door with you: the talk, the casebook, where you arrive, what's left of a
## hands-free run. A door loads the next cell by starting this scene over, and this is all that stays.
static var _carry: Dictionary = {}
var _mark_mat: StandardMaterial3D


## --trace: say each step of getting a cell up, for when one won't load and you want to know
## how far it got.
func _trace(step: String) -> void:
	if _args.has("trace"):
		print("init: ", step)


func _ready() -> void:
	Hooks.reset()   # a new cell: nobody listening, nothing offering, and the save's parts come back
	Saves.arrive(_carry.get("parts", {}))
	World.attach(self)   # the weather and what the map remembers (game/world.gd)
	for a in OS.get_cmdline_user_args():
		if a.begins_with("--"):
			var kv := a.substr(2).split("=", true, 1)
			_args[kv[0]] = kv[1] if kv.size() > 1 else "1"
	_trace("args read")
	if _args.has("saves"):   # --saves=dir: a drive keeps its saves and its settings somewhere of its own
		Saves.dir = String(_args["saves"])
	Saves.apply(Saves.settings())
	Sound.start(get_tree(), _args)
	if _args.has("check-build"):   # --check-build: what a build has with it, said and gone, no window needed
		_check_build.call_deferred()
		return
	_pad = Pad.new()
	_trace("pad")
	_pad.process_mode = Node.PROCESS_MODE_ALWAYS   # pages stop the world, and a pad still works them
	_pad.other = func() -> Key:   # X on a page: the pack drops, a body or stash gives it all up, a lock's forced
		if _pack != null and _pack.open: return Actions.key(&"page_drop")
		if _looting != null and _looting.open: return Actions.key(&"page_all")
		if _picking != null and _picking.open: return Actions.key(&"page_force")
		return KEY_NONE
	add_child(_pad)
	Controls.start()   # the keys as they were left (game/controls.gd), and F12 and the quick ring
	add_child(Controls.new(self))
	# run with nothing asked for and you get the title, over the quay you'll step ashore on
	_titled = _carry.get("title", false) or (_carry.is_empty() and (_args.has("title") \
			or (not _args.has("scene") and not _args.has("shots"))))
	# the title's always over the quay, whatever cell the run was started in
	var path: String = _start_file() if _titled else String(_carry.get("scene", _args.get("scene", DEFAULT_SCENE)))
	_who = _carry.get("who", {})
	_played = float(_carry.get("played", 0.0))
	if _carry.has("run"):
		_run = _carry["run"]
	else:   # --run=ended: a cell walked on its own, the way it is after
		for flag in String(_args.get("run", "")).split(",", false):
			_run[flag] = true
	if _carry.has("spawn"):
		_args["spawn"] = _carry["spawn"]
	_here = path
	var been: Dictionary = _run.get("been", {})   # the cells you've stood in: what a waterman can be asked for
	been[_here.get_file().get_basename()] = true
	_run["been"] = been
	_trace("controls")
	_passage = Passage.new()
	if not _passage.load_all():
		_passage = null
	var text := FileAccess.get_file_as_string(path)
	if text.is_empty():
		push_error("no scene list at %s" % path)
		get_tree().quit(2)
		return
	_trace("scene list read, %d bytes" % text.length())
	var data: Dictionary = JSON.parse_string(text)
	_trace("scene list parsed")
	for key: String in ["placements", "prims", "lights", "clues"]:
		if data.has(key):
			data[key] = (data[key] as Array).filter(_holds)
	# a cell can name its own mood, sun and look; the command line still wins
	var pinned := _args.has("mood") or _args.has("sun")   # asked for one light: that's the light, all day
	var defaults: Dictionary = data.get("defaults", {})
	for k in defaults:
		if not _args.has(k):
			_args[k] = str(defaults[k])
	_open_sky = String(_args.get("sky", "")) == "open" and not pinned
	# what the cell sounds like: its air, its music, and what's underfoot. A cell can say; the
	# street and a room are what you get if it doesn't.
	var outside := String(_args.get("sky", "")) == "open"
	Sound.place(String(_args.get("bed", "harbour" if outside else "interior")),
			String(_args.get("music", "docks" if outside else "interior")))
	_step_def = String(_args.get("step", "stone"))
	_day_min = maxi(1, int(_args["day"])) if _args.has("day") else Saves.day_minutes(Saves.settings())
	_hour = float(_carry.get("hour", _args.get("hour", "-1")))   # -1: whatever hour this cell was lit for
	var t0 := Time.get_ticks_msec()
	_need_ground = not _args.has("shots") or not data.get("people", []).is_empty() \
			or _args.has("sim-map")   # the cameras alone don't need a floor; the bake does
	_mat_recs = data.get("materials", {})
	_build_materials(_mat_recs)
	_build_placements(data.get("placements", []))
	_build_prims(data.get("prims", []))
	_build_sky_and_sun(data.get("lights", []))
	if _hour < 0.0:
		_hour = ARRIVE
	print("hour %.2f, a day is %d minutes%s" % [_hour, _day_min, ", and it shows here" if _open_sky else ""])
	if data.has("water"):
		_build_water(data["water"])
		_env.ssr_enabled = true
		_env.ssr_max_steps = 96
		_env.ssr_fade_in = 0.12
		_env.ssr_fade_out = 2.4
		_env.ssr_depth_tolerance = 0.6
	_build_smoke(data.get("smokes", []))
	_build_people(data.get("people", []))
	_build_doors(data.get("doors", []))
	if data.has("bounds"):
		var e: Array = data["bounds"]
		_bounds = Rect2(e[0], e[1], e[2] - e[0], e[3] - e[1])
	_build_clues(data.get("clues", []))
	_search = Search.new()
	if _carry.has("search"):
		_search.take_back(_carry["search"])
	_search.add(path.get_file().get_basename(), data.get("stashes", []))
	_room = String(data.get("kind", ""))
	_build_stashes(path.get_file().get_basename())
	_show_hours()   # a cell that's only being looked at (--shots) keeps its hours as well
	_lying = Rest.new()
	_build_beds(path.get_file().get_basename())
	_rooms = data.get("rooms", [])
	_title = String(data.get("title", ""))
	_where = String(data.get("where", ""))
	_areas = data.get("areas", [])
	for l in data.get("labels", []):
		var lab := Label3D.new()
		lab.text = l["text"]
		lab.position = Vector3(l["pos"][0], l["pos"][1], l["pos"][2])
		lab.billboard = BaseMaterial3D.BILLBOARD_ENABLED
		lab.pixel_size = 0.009
		lab.outline_size = 10
		add_child(lab)
	for pl in data.get("places", []):
		_places[pl["name"]] = pl
	for c in data.get("cameras", []):
		var t := _xform(c["x"])
		_cams.append({"name": c["name"], "fov": c["fov"], "x": t if c.get("godot", false) else _unity_forward(t)})
	print("built %d placements, %d meshes, %d materials, %d people in %d ms" % [
		data.get("placements", []).size(), _meshes.size(), _materials.size(),
		data.get("people", []).size(), Time.get_ticks_msec() - t0])
	if _args.has("weigh"):   # what there is to walk into, heaviest first
		var names := _weight.keys()
		names.sort_custom(func(a, b): return _weight[a][0] * _weight[a][1] > _weight[b][0] * _weight[b][1])
		print("weigh: %d triangles to walk into" % (_faces.size() / 3))
		for n: String in names.slice(0, int(_args["weigh"]) if str(_args["weigh"]).is_valid_int() else 12):
			print("weigh: %6d  %s  x%d, %d each, %s m" % [_weight[n][0] * _weight[n][1], n, _weight[n][0], _weight[n][1], _weight[n][2]])

	_trace("built, camera next")
	_camera = Camera3D.new()
	_camera.far = 6000.0
	_camera.near = 0.08
	if _args.has("shots"):
		add_child(_camera)
		_camera.make_current()
		_build_collision(_faces)
		_shoot.call_deferred()
	elif _titled:   # the quay with nobody stood on it yet, and the title over it
		add_child(_camera)
		_camera.make_current()
		_build_collision(_faces)
		_title_at = _cams[0]["x"] if not _cams.is_empty() else Transform3D(Basis(), Vector3(0, 2, 0))
		_camera.fov = 58.0
		for c: Dictionary in _cams:
			if c["name"] == "title":
				_title_at = c["x"]
				_camera.fov = c["fov"]
		if _args.has("eye"):  # --eye=x,y,z,yawdeg,pitchdeg: try the title from somewhere else
			var v := String(_args["eye"]).split(",")
			_title_at = Transform3D(Basis.from_euler(Vector3(deg_to_rad(float(v[4])), deg_to_rad(float(v[3])), 0.0)),
				Vector3(float(v[0]), float(v[1]), float(v[2])))
		_camera.global_transform = _title_at
		_front = Front.new()
		add_child(_front)
		_front.chose.connect(_on_front)
		_front.moved.connect(_on_setting)
		_take_script()
		_front.open_title(String(_carry.get("page", "")))
		_carry = {}
	else:
		_build_collision(_faces)
		_trace("collision")
		_spawn_player()
		_trace("player")
		if _carry.has("stand"):   # out of a save: stood where you were, facing the way you were
			var stood: Array = _carry["stand"]
			_player.global_position = Vector3(stood[0], float(stood[1]) + 0.05, stood[2])
			_yaw = float(stood[3])
			_pitch = float(stood[4])
		var arrived := _carry.has("talk")
		if not String(_carry.get("thud", "")).is_empty():
			Sound.play(String(_carry["thud"]), 0.7)
		var ashore := _carry.has("who") and not arrived   # a new game's first breath
		if arrived:
			_talk = _carry["talk"]
			_book = _carry["book"]
		else:
			_talk = Talk.new()
			_talk.load_all()
			_book = Casebook.new()
			_book.load_all()
			_talk.book = _book
		_trace("book and talk")
		_panel = TalkPanel.new()
		_panel.talk = _talk
		_panel.closed.connect(_on_talk_closed)
		add_child(_panel)
		_shop = TradePanel.new()
		add_child(_shop)
		_pack = PackPanel.new()
		add_child(_pack)
		_pack.closed.connect(_on_pack_closed)
		_looting = SearchPanel.new()
		add_child(_looting)
		_looting.closed.connect(_on_pack_closed)
		_picking = LockPanel.new()
		add_child(_picking)
		_picking.closed.connect(_on_pack_closed)
		_picking.opened.connect(_on_lock_opened)
		_paper = SheetPanel.new()
		add_child(_paper)
		_paper.closed.connect(_on_pack_closed)
		_trace("pages")
		_map = MapPage.new()
		add_child(_map)
		_map.read = _map_now
		_map.closed.connect(_on_pack_closed)
		_map.running.connect(func(on: bool) -> void: get_tree().paused = not on)
		_talk.trade = null   # till this cell's sim has the counters on it
		_lodging = Lodging.new()
		if _carry.get("lodging") is Dictionary:
			_lodging.take_back(_carry["lodging"])
		_lodging.clock = _ward_now
		_talk.lodging = _lodging
		_talk.standing = null   # and its guilds
		_page = CasebookPanel.new()
		_page.book = _book
		add_child(_page)
		_front = Front.new()
		add_child(_front)
		_front.chose.connect(_on_front)
		_front.moved.connect(_on_setting)
		_front.tick = _run_script   # a stopped world doesn't run the drive, so the page does
		_trace("front")
		_hud = Hud.new()
		add_child(_hud)
		get_tree().process_frame.connect(_read_hud)   # every frame, a page that stops the world or not
		_book.changed.connect(_refresh_marks)
		for cl: Dictionary in _clues:   # a lead that lies in this cell is read here from now on
			if cl.has("lead"):
				_book.sited[cl["lead"]] = true
		var layer := CanvasLayer.new()
		layer.layer = 30
		_shade = ColorRect.new()
		_shade.color = Color(TalkPanel.INK, 1.0 if arrived or ashore else 0.0)
		_shade.set_anchors_preset(Control.PRESET_FULL_RECT)
		_shade.mouse_filter = Control.MOUSE_FILTER_IGNORE
		layer.add_child(_shade)
		_plate = Label.new()
		_plate.add_theme_font_override("font", TalkPanel.face())
		_plate.add_theme_font_size_override("font_size", 38)
		_plate.add_theme_color_override("font_color", TalkPanel.PAPER)
		_plate.add_theme_constant_override("line_spacing", 14)
		_plate.horizontal_alignment = HORIZONTAL_ALIGNMENT_CENTER
		_plate.vertical_alignment = VERTICAL_ALIGNMENT_CENTER
		_plate.set_anchors_preset(Control.PRESET_FULL_RECT)
		_plate.visible = false
		layer.add_child(_plate)
		add_child(layer)
		var called := String(data.get("title", path.get_file().get_basename().replace("_", " ")))
		_steel = Steel.open(_player, _camera, _way, path, called, _who)
		if _steel == null:
			if not _foes.is_empty():
				push_warning("steel: %s; nobody in this cell will fight" % SimBridge.why)
		else:
			_steel.tell = _args.has("fight-log")
			_steel.set_dial(int(_args["dial"]) if _args.has("dial") else int(Saves.settings().get("dial", 0)))
			add_child(_steel)
			_steel.fell.connect(_put_down)
			_steel.landed.connect(func(f: Dictionary, damage: int, downed: bool) -> void:   # said for the hooks
				var who: Node3D = f.get("node")
				Hooks.on.struck.emit({"node": who, "i": int(f.get("i", -1)), "call": String(f.get("call", "")),
						"at": who.global_position if is_instance_valid(who) else Vector3.ZERO}, damage, downed))
			_steel.unhook = _unhook
			for f: Dictionary in _foes:
				var who: Dictionary = _people[f["i"]]
				_steel.add_foe(f["i"], who["node"], who["ap"], String(who["tags"].get("call", "somebody")), f["rec"],
						f["arm"], who["clip"])
			_steel.make = _held_from   # what was left lying in a cell comes back looking the way it did
			# somebody of your own: what the homeland's trait and the past put on you. Hesk's is nothing
			var made := Making.new()
			_made = made.sums(_who, Making.land(String(_who.get("homeland", ""))))
			_steel.hp_max = Steel.HEALTH + int(_made["hp"])
			_steel.hp = _steel.hp_max
			# what you were born under and what your homeland does, once a day each
			var gifts := Gifts.new()
			gifts.omen = String(_who.get("omen", ""))
			gifts.land = String(_who.get("homeland", "")) if String(_who.get("origin", "")) == "own" else ""
			if not (_run.get("gifts") is Dictionary):
				_run["gifts"] = {}
			gifts.spent = _run["gifts"]
			gifts.day = int(_run.get("day", 0))
			gifts.say = _steel.say
			_steel.gifts = gifts
			if _carry.has("steel"):
				var kept: Dictionary = _carry["steel"]
				if kept.get("held") is Dictionary and not (kept["held"] as Dictionary).is_empty():
					kept["hand"] = _held_from(kept["held"])   # out of a save: made again the way it was made
				_steel.carry_in(kept)
			_talk.craft = _steel.craft   # what Father Maell hands over goes in here
			if not arrived:   # --have=ember,knife: a cell walked on its own, with what the way here would have handed you
				for thing in String(_args.get("have", "")).split(",", false):
					if not _have(thing):
						print("have: nobody hands out a %s" % thing)
			# the ring's faces live in the sim, and what it's done so far comes in with you
			_crimes = Crimes.new()
			_crimes.bind(_steel.sim)
			Saves.part(Crimes.PART, _crimes.keep, _crimes.take)
			_ring = Ring.new()
			_ring.crimes = _crimes
			if _carry.get("ring") is Dictionary:
				_ring.take(_carry["ring"])
			if _ring.bind(_steel.sim):
				if ashore:
					_ring.raise(int(_made.get("heat", 0)))
				_street = Street.new()
				_street.room = _room
				_street.subtitles = int(Saves.settings().get("subtitles", 1)) == 1
				_street.big = int(Saves.settings().get("subtitle_size", 0)) == 1
				_street.ring = _ring
				_street.steel = _steel
				_street.namer = _talk.name_of
				_street.tile = _steel.tile
				_street.tell = _args.has("street-log")
				_street.light_on = _light_on
				_street.woman = String(_who.get("sex", "man")) == "woman"
				add_child(_street)
				_picking.seen = _street.picked
				_stealth = _steel.sim.call("stealth_rules")
			else:
				_ring = null
			# the purse, the pack and the shelves live in the sim too, and come in with you the same way
			_trade = Trade.new()
			if _carry.get("trade") is Dictionary:
				_trade.take(_carry["trade"])
			if _trade.bind(_steel.sim):
				if ashore:
					_trade.coin = maxi(0, _trade.coin + int(_made.get("coin", 0)))
					# everybody steps off the boat with a cudgel in hand and on the 1 (F5)
					if String(_trade.worn()[Trade.Slot.HAND]).is_empty() and _trade.give(START_HAND):
						_trade.wear(START_HAND)
						_steel.craft.quick.fill(Quick.ITEM + START_HAND)
				_talk.trade = _trade
				_shop.trade = _trade
				_panel.shop = _shop
				_pack.trade = _trade
				_pack.steel = _steel
				_pack.make_arm = _arm_for
				# a hand from before the pack kept it (an old save, a --have) goes in it, worn
				if not _steel.item.is_empty() and String(_trade.worn()[Trade.Slot.HAND]) != _steel.item:
					if _trade.give(_steel.item):
						_trade.wear(_steel.item)
				_pack.sync_hand()
				_looting.trade = _trade
				_looting.search = _search
				_picking.trade = _trade
				_picking.search = _search
				_picking.gifts = _steel.gifts
			else:
				_trade = null
			# the street's purses ride on the same sim: everybody here joins it, with what's in their coat
			_ward = Ward.new()
			if _carry.get("ward") is Dictionary:
				_ward.take_back(_carry["ward"])
			if _ward.bind(_steel.sim):
				var cell := _cell_key()
				for p: Dictionary in _people:
					_ward.join(cell, p["tags"], _search.purse(p["tags"]))
				_ward.run_to(_ward_now())
				if _trade != null:
					_trade.ward = _ward
			else:
				_ward = null
			_show_hours()
			# your skills live on the sim as well, and come through the door with you
			_sheet = Sheet.new()
			_sheet.start = _who
			if _carry.get("sheet") is Dictionary:
				_sheet.take(_carry["sheet"])
			if _sheet.bind(_steel.sim):
				_picking.sheet = _sheet
				if _street != null:
					_street.sheet = _sheet
				if _steel.craft != null:
					_steel.craft.sheet = _sheet
					_steel.craft.meter()   # the meter's top goes by your LINKCRAFT
				if _trade != null:
					_trade.sheet = _sheet
				_paper.sheet = _sheet
				_paper.trade = _trade
				_paper.steel = _steel
				_paper.book = _book
			else:
				_sheet = null
			# you step off the boat knowing one crafting, the mend, in hand and on the 2 (R0)
			if ashore and _steel.craft != null:
				_steel.craft.know(START_CRAFT)
			# and where you stand with the ward's guilds
			_standing = Standing.new()
			_standing.start = _who
			_standing.sheet = _sheet
			if _carry.get("standing") is Dictionary:
				_standing.take(_carry["standing"])
			if _standing.bind(_steel.sim):
				_talk.standing = _standing
				if _trade != null:
					_trade.standing = _standing
				_paper.standing = _standing
			else:
				_standing = null
				_talk.standing = null
			Contraband.attach(self)   # boxes, stands, bales, scalps, the fence and the lean (game/contraband.gd)
			Climb.attach(self)   # up walls, over gaps, off ledges and onto the roofs (game/climb.gd)
			Social.attach(self)   # who remembers you and what they saw, and the deeper talk (game/social.gd)
			_steel.settled.connect(_on_settled)
			Nemesis.open(self, _steel, _people, _cell_key(), _ward, _trade, _standing, _talk)   # anybody can be hit (game/nemesis.gd)
			Work.attach(self)   # contracts, errands, the guild lines, the roll and the legend (game/work.gd)
			Forge.attach(self)   # the priest's bench and the grimoire (game/forge.gd)
			Eviction.attach(self)   # the Mission's writ and the Marrow door (game/eviction.gd)
			Tenant.attach(self)     # the Mission's sheet, and Finch out of the Gull (game/tenant.gd)
			for f: Dictionary in _steel.foes:   # whoever was settled before you came back in
				if f["boss"] and f["dead"] and _steel.is_settled(String(f["kind"])):
					_left_behind(f, false)
			if _carry.has("beat"):   # what you were handed on the way in, said once the plate's been read
				_steel.say_later(_carry["beat"], 2.6)
		if arrived or ashore:   # the dark lifts and the place says what it's called
			_refresh_marks()
			var tw := create_tween()
			tw.tween_interval(0.5 if ashore else 0.15)
			tw.tween_property(_shade, "color:a", 0.0, 1.8 if ashore else 0.55)
			if data.has("title"):
				# a door can have first words of its own, and a cell with rooms says the one you're stood in
				var under := String(_carry.get("says", ""))
				if under.is_empty():
					under = String(data.get("sub", ""))
				var room := _room_at(_player.global_position)
				if room >= 0:
					_room_seen[room] = true
					_page.say(_title.to_upper(), _rooms[room]["name"], under)
				else:
					_page.say(String(data.get("where", "")).to_upper(), _title, under)
			# a new game's first breath: the keys nobody would guess, named the once, as the dark lifts
			if ashore and _steel != null and not _steel.keys_told:
				_steel.keys_told = true
				tw.tween_callback(_hud.teach_keys)
		if not arrived:   # and then what you came about goes in the book
			_book.begin()
			_refresh_marks()
		_take_script()
		var legs: Array = _carry["drive"] if _carry.has("drive") else Array(String(_args.get("drive", "")).split(",", false))
		var beyond := false  # past a gate the names belong to the cell it opens on
		for n: String in legs:
			if beyond or _places.has(n):
				_drive.append(n)
			elif _gate_called(n) >= 0:
				_drive.append(n)
				beyond = true
			else:
				print("drive: this cell has no place called ", n)
		if _carry.has("drive") and _drive.is_empty():
			print("drive: through the gate and nowhere further to walk")
			get_tree().quit()
		var ends: bool = _carry.get("ends", false)
		# kept for you at every door, and as you step ashore. Not by a drive, unless it has its own folder
		var keep_it: bool = (arrived or _carry.has("who")) and not _carry.has("stand") \
				and (_args.has("saves") or (_script.is_empty() and _drive.is_empty()))
		_carry = {}
		if ends:
			_the_ending()
		elif keep_it:
			_autosave()


## --talk=who[:topic,topic][;who:topic...]  [--snap=dir], or what's left of it from the last cell.
## --play=file is the same legs kept in a file: one to a line (or several with ; between), and
## anything after a # is a note to whoever reads it next.
func _take_script() -> void:
	if _carry.has("script"):
		_script = _carry["script"]
		return
	var legs := PackedStringArray()
	if _args.has("play"):
		var f := FileAccess.open(String(_args["play"]), FileAccess.READ)
		if f == null:
			print("play: no file at %s" % _args["play"])
		else:
			for line in f.get_as_text().split("\n"):
				for leg in line.get_slice("#", 0).split(";", false):
					if not leg.strip_edges().is_empty():
						legs.append(leg.strip_edges())
			print("play: %d legs out of %s" % [legs.size(), String(_args["play"]).get_file()])
	elif _args.has("talk"):
		legs = String(_args["talk"]).split(";", false)
	for leg in legs:
		var parts := leg.split(":", true, 1)
		_script.append("@" + parts[0])
		if parts.size() > 1:
			_script.append_array(parts[1].split(",", false))
	if _args.has("play") or _args.has("talk"):
		_script.append("@")


## What a build can find of what it needs, for the export script to read back: the sim, the raws
## beside it, the cells and the kit in the pack, and the sound (Sound says its own line). Exit 1
## if anything it can't play without is missing.
func _check_build() -> void:
	await get_tree().process_frame
	var missing: Array[String] = []
	print("build: %s, res:// is %s" % ["exported" if OS.has_feature("template") else "run from the editor",
			ProjectSettings.globalize_path("res://")])
	var sim := SimBridge.open()
	print("build: the sim %s" % ("is in" if sim != null else "isn't -- " + SimBridge.why))
	if sim == null:
		missing.append("the sim")
	var raws := Talk.raws()
	var barks := DirAccess.get_files_at(raws.path_join("barks")).size()
	print("build: the raws at %s, %d bark files" % [raws, barks])
	if barks == 0:
		missing.append("the raws")
	var cells := 0
	for f in DirAccess.get_files_at("res://licensed/scenes"):
		cells += 1 if f.ends_with(".json") else 0
	print("build: %d cells, the first one %s" % [cells, "there" if FileAccess.file_exists(_start_file()) else "missing"])
	if not FileAccess.file_exists(_start_file()):
		missing.append("the cells")
	if not FileAccess.file_exists("res://licensed/kit/index.json"):
		missing.append("the kit's index")
	print("build: ok" if missing.is_empty() else "build: missing %s" % ", ".join(missing))
	get_tree().quit(0 if missing.is_empty() else 1)


func _start_file() -> String:
	return "res://licensed/scenes/%s.json" % START[0]


# ---------------------------------------------------------------- build
func _xform(a: Array) -> Transform3D:
	return Transform3D(
		Basis(Vector3(a[0], a[1], a[2]), Vector3(a[3], a[4], a[5]), Vector3(a[6], a[7], a[8])),
		Vector3(a[9], a[10], a[11]))


## Unity cameras and lights point down +Z, ours down -Z.
func _unity_forward(t: Transform3D) -> Transform3D:
	return Transform3D(t.basis.orthonormalized() * Basis(Vector3.UP, PI), t.origin)


func _build_materials(table: Dictionary) -> void:
	var toon: bool = _args.get("look", "lit") == "toon"
	for mat_name in table:
		var m: Dictionary = table[mat_name]
		var tex: Texture2D = null
		if m.get("tex") != null:
			tex = load(ART_ROOT + String(m["tex"]))
		var c: Array = m.get("color", [1, 1, 1, 1])
		var e: Array = m.get("emission", [0, 0, 0])
		var glows: bool = e[0] + e[1] + e[2] > 0.01
		var etex: Texture2D = null
		if glows and m.get("emission_tex") != null:
			etex = load(ART_ROOT + String(m["emission_tex"]))
		if m.get("additive", false):
			# light shafts and glows: no surface, just added light
			var fx := StandardMaterial3D.new()
			var t: Array = m.get("tint", [1, 1, 1, 1])
			fx.shading_mode = BaseMaterial3D.SHADING_MODE_UNSHADED
			fx.transparency = BaseMaterial3D.TRANSPARENCY_ALPHA
			fx.blend_mode = BaseMaterial3D.BLEND_MODE_ADD
			fx.cull_mode = BaseMaterial3D.CULL_DISABLED
			fx.albedo_texture = tex
			fx.albedo_color = Color(t[0], t[1], t[2], clampf(float(t[3]) * 2.0, 0.0, 1.0))
			_materials[mat_name] = fx
			continue
		var alpha := Image.ALPHA_NONE
		if tex != null and tex.get_image() != null:
			alpha = tex.get_image().detect_alpha()
		if toon and alpha == Image.ALPHA_NONE and not glows:
			var sm := ShaderMaterial.new()
			sm.shader = load("res://shaders/toon.gdshader")
			sm.set_shader_parameter("albedo_tex", tex)
			sm.set_shader_parameter("tint", Color(c[0], c[1], c[2], 1.0))
			_materials[mat_name] = sm
			continue
		var s := StandardMaterial3D.new()
		s.albedo_texture = tex
		s.albedo_color = Color(c[0], c[1], c[2], 1.0)
		s.metallic = clampf(float(m.get("metallic", 0.0)), 0.0, 1.0)
		s.roughness = clampf(1.0 - float(m.get("smoothness", 0.2)), 0.3, 1.0)
		s.metallic_specular = 0.35
		s.texture_filter = BaseMaterial3D.TEXTURE_FILTER_LINEAR_WITH_MIPMAPS_ANISOTROPIC
		if alpha == Image.ALPHA_BIT or alpha == Image.ALPHA_BLEND:
			s.transparency = BaseMaterial3D.TRANSPARENCY_ALPHA_SCISSOR
			s.alpha_scissor_threshold = 0.4
			s.cull_mode = BaseMaterial3D.CULL_DISABLED
		if glows:
			s.emission_enabled = true
			s.emission = Color(e[0], e[1], e[2])
			s.emission_energy_multiplier = 2.6
			if etex != null and etex != tex:
				s.emission_texture = etex
				s.emission_operator = BaseMaterial3D.EMISSION_OP_MULTIPLY
			elif etex != null:
				s.emission_enabled = false  # a cobweb "emitting" its own picture is just a bright cobweb
		_materials[mat_name] = s


func _mesh_for(fbx: String, mesh_name: String) -> Mesh:
	var key := fbx + "|" + mesh_name
	if _meshes.has(key):
		return _meshes[key]
	var found: Mesh = null
	var ps: PackedScene = load(ART_ROOT + fbx)
	if ps != null:
		var root := ps.instantiate()
		var node := root.find_child(mesh_name, true, false)
		if root.name == mesh_name and root is MeshInstance3D:
			node = root
		if not (node is MeshInstance3D):
			for n in root.find_children("*", "MeshInstance3D", true, false):
				node = n
				break
		if node is MeshInstance3D:
			found = node.mesh
		root.free()
	if found == null:
		push_warning("no mesh %s in %s" % [mesh_name, fbx])
	_meshes[key] = found
	return found


func _build_placements(list: Array) -> void:
	var want_faces := _need_ground
	var holder := Node3D.new()
	holder.name = "Placed"
	add_child(holder)
	for p in list:
		var mesh := _mesh_for(p["fbx"], p["mesh"])
		if mesh == null:
			continue
		var mi := MeshInstance3D.new()
		mi.mesh = mesh
		mi.transform = _xform(p["x"])
		var mats: Array = p.get("mats", [])
		for i in mesh.get_surface_count():
			var mat_name = mats[min(i, mats.size() - 1)] if mats.size() > 0 else null
			if mat_name != null and _materials.has(mat_name):
				mi.set_surface_override_material(i, _materials[mat_name])
		if p.has("hung"):
			_hang(mi, p)
		else:
			mi.gi_mode = GeometryInstance3D.GI_MODE_STATIC
			holder.add_child(mi)
		if want_faces and not p.get("ghost", false):
			for word: String in TIMBER_UNDERFOOT:
				if String(p["mesh"]).contains(word):
					_boards.append(mi.transform * mesh.get_aabb())
					break
			var faces := mesh.get_faces()
			_faces.append_array(mi.transform * faces)
			if not _weight.has(p["mesh"]):
				_weight[p["mesh"]] = [0, faces.size() / 3, mesh.get_aabb().size.snappedf(0.01)]
			_weight[p["mesh"]][0] += 1


## Something on a chain. `rec` says where its hook is, and everything hung from one hook turns as
## one. With a `front` it's somebody, and it can be woken (see _stir_hung).
func _hang(piece: Node3D, rec: Dictionary) -> void:
	var at: Array = rec["hung"]
	var key := "%.2f,%.2f,%.2f" % [at[0], at[1], at[2]]
	if not _hung_at.has(key):
		var pivot := Node3D.new()
		pivot.position = Vector3(at[0], at[1], at[2])
		add_child(pivot)
		_hung_at[key] = _hung.size()
		_hung.append({"pivot": pivot, "front": Vector3.ZERO, "phase": _hung.size() * 1.7, "woken": false})
	var h: Dictionary = _hung[_hung_at[key]]
	var pivot: Node3D = h["pivot"]
	if rec.has("front"):
		h["front"] = Vector3(rec["front"][0], 0.0, rec["front"][1]).normalized()
	var stood := piece.transform
	pivot.add_child(piece)
	piece.transform = Transform3D(stood.basis, stood.origin - pivot.position)


## A body off its chain (F7): whatever hung from that hook goes. The chain stays.
func _unhook(at: Array) -> void:
	if at.size() < 3:
		return
	var key := "%.2f,%.2f,%.2f" % [at[0], at[1], at[2]]
	if _hung_at.has(key):
		(_hung[_hung_at[key]]["pivot"] as Node3D).visible = false


## What hangs turns a little in the draught, each in its own time. Somebody hung is woken when a
## light you're holding reaches them, and from then on turns to keep their face to you. It's all
## they do: the sim has no hung, so there's no fight in them.
func _stir_hung(delta: float) -> void:
	if _hung.is_empty() or _player == null:
		return
	_hung_t += delta
	var reach := _steel.light_reach() * 0.6 if _steel != null else 0.0   # found: well inside it, not at its last reach
	var woke := 0
	for h: Dictionary in _hung:
		var pivot: Node3D = h["pivot"]
		var to := _player.global_position - pivot.global_position
		to.y = 0.0
		var far := to.length()
		var front: Vector3 = h["front"]
		if not h["woken"] and front != Vector3.ZERO and reach > 0.0 and far < reach:
			h["woken"] = true
			woke += 1
		var want := sin(_hung_t * 0.21 + h["phase"]) * 0.10
		var quick := 0.4
		if h["woken"] and far > 0.3 and far < 14.0:
			want = front.signed_angle_to(to / far, Vector3.UP)
			quick = 0.8
		pivot.rotation.y = lerp_angle(pivot.rotation.y, want, 1.0 - exp(-delta * quick))
		pivot.rotation.x = sin(_hung_t * 0.47 + h["phase"] * 1.3) * 0.012
		pivot.rotation.z = cos(_hung_t * 0.39 + h["phase"]) * 0.012
	if woke > 0:
		var all := 0
		for h: Dictionary in _hung:
			if h["woken"]:
				all += 1
		print("hung: %d more turned to the light at step %d, %d woken" % [woke, _steps, all])


## One rig file holds every body in its pack with most of them switched off. So the rig is taken apart
## once -- a bare skeleton, and each body and hung-on bit by name -- and a person is a copy of the
## skeleton wearing only what their record names.
func _rig(rel: String) -> Dictionary:
	if _rigs.has(rel):
		return _rigs[rel]
	var out := {}
	var ps: PackedScene = load(ART_ROOT + rel)
	if ps != null:
		var root := ps.instantiate()
		var sk: Skeleton3D = null
		for n in root.find_children("*", "Skeleton3D", true, false):
			sk = n
			break
		if sk != null:
			var parts := {}
			for c in sk.get_children():
				sk.remove_child(c)
				parts[String(c.name)] = c
			sk.get_parent().remove_child(sk)
			out = {"skeleton": sk, "parts": parts}
			var clips := "res://licensed/anims/baked/" + rel.get_basename().replace("/", "__") + ".res"
			if ResourceLoader.exists(clips):
				out["clips"] = load(clips)
		root.free()
	if out.is_empty():
		push_warning("no rig at %s" % rel)
	_rigs[rel] = out
	return out


## The cell's people: where each one stands, which way they face (0 looks north, same as the player),
## what they wear and the clip they are in the middle of.
func _build_people(list: Array) -> void:
	if list.is_empty():
		return
	var holder := Node3D.new()
	holder.name = "People"
	add_child(holder)
	var solid := not _args.has("shots")
	var i := 0
	for p in list:
		i += 1
		if p.has("body"):
			_build_critter(holder, p, i, solid)
			continue
		var rig := _rig(p["rig"])
		if rig.is_empty():
			continue
		var who := Node3D.new()
		who.name = "%s_%d" % [String(p.get("name", p.get("kind", "person"))).validate_node_name(), i]
		var pos: Array = p["pos"]
		var s := float(p.get("scale", 1.0))
		who.transform = Transform3D(
			Basis(Vector3.UP, deg_to_rad(float(p.get("yaw", 0.0)) + 180.0)).scaled(Vector3(s, s, s)),
			Vector3(pos[0], pos[1], pos[2]))
		holder.add_child(who)
		var sk: Skeleton3D = rig["skeleton"].duplicate()
		sk.name = "Skeleton3D"
		who.add_child(sk)
		var show: Dictionary = p.get("show", {})
		for part_name in show:
			var src: Node = rig["parts"].get(part_name)
			if src == null:   # Synty's presets call a woman's brow one thing and the model calls it another
				src = rig["parts"].get(String(part_name).replace("Chr_Female_Eyebrow_", "Chr_Eyebrow_Female_"))
			if src == null:
				push_warning("%s has no part called %s" % [p["rig"], part_name])
				continue
			var part := src.duplicate()
			sk.add_child(part)
			var mat = _materials.get(show[part_name])
			var drawn: Array = part.find_children("*", "MeshInstance3D", true, false)
			if part is MeshInstance3D:
				drawn.append(part)
			for mi: MeshInstance3D in drawn:
				mi.gi_mode = GeometryInstance3D.GI_MODE_DYNAMIC
				if mat != null and mi.mesh != null:
					for surface in mi.mesh.get_surface_count():
						mi.set_surface_override_material(surface, mat)
		var ap: AnimationPlayer = null
		if rig.has("clips"):
			ap = AnimationPlayer.new()
			who.add_child(ap)
			ap.add_animation_library("", rig["clips"])
			var clip := String(p.get("clip", "idle"))
			if ap.has_animation(clip):
				ap.play(clip)
				# nobody in a crowd breathes in step
				ap.seek(fposmod(float(p.get("at", i * 0.37)), 1.0) * ap.get_animation(clip).length, true)
				ap.speed_scale = 0.92 + 0.16 * fposmod(i * 0.61, 1.0)
			else:
				push_warning("no clip called %s for %s" % [clip, p["rig"]])
		if not p.get("seated", false):   # a sitter is on the bench, not stood on top of it
			_unsettled.append(who)
		var tags := {"id": who.name}
		for key in ["who", "job", "call", "name", "only", "teaches"]:
			if p.has(key):
				tags[key] = p[key]
		_people.append({"node": who, "tags": tags, "yaw": who.rotation.y, "scale": s, "ap": ap,
			"clip": String(p.get("clip", "idle")), "beat": p.get("beat", []),
			"linger": float(p.get("linger", 6.0)), "pace": float(p.get("pace", 1.0)),
			"seated": bool(p.get("seated", false)), "hours": p.get("hours", []),
			"night": p.get("night", {}), "day_at": who.transform})
		if p.has("foe"):
			_foes.append({"i": _people.size() - 1, "rec": p["foe"], "arm": _in_hand(sk, p["foe"].get("arm", []))})
		if solid:
			var body := StaticBody3D.new()
			body.collision_layer = 2   # so the ray that finds the ground under people never finds people
			body.set_meta("person", _people.size() - 1)
			var shape := CollisionShape3D.new()
			var capsule := CapsuleShape3D.new()
			capsule.radius = 0.28
			capsule.height = 1.7
			shape.shape = capsule
			shape.position = Vector3(0, 0.85, 0)
			body.add_child(shape)
			who.add_child(body)


## Something with no rig: the game builds its body (a rat is game/rat.gd). It's one of the cell's
## people all the same, so steel and the drive find it where they find everybody.
func _build_critter(holder: Node3D, p: Dictionary, i: int, solid: bool) -> void:
	var who: Node3D
	match String(p["body"]):
		"rat":
			who = Rat.new()
		_:
			push_warning("no body called %s" % p["body"])
			return
	who.name = "%s_%d" % [String(p["body"]), i]
	var pos: Array = p["pos"]
	var s := float(p.get("scale", 1.0))
	who.transform = Transform3D(
		Basis(Vector3.UP, deg_to_rad(float(p.get("yaw", 0.0)) + 180.0)).scaled(Vector3(s, s, s)),
		Vector3(pos[0], pos[1], pos[2]))
	holder.add_child(who)
	_unsettled.append(who)
	var tags := {"id": who.name}
	if p.has("call"):
		tags["call"] = p["call"]
	_people.append({"node": who, "tags": tags, "yaw": who.rotation.y, "scale": s, "ap": null,
		"clip": "idle", "beat": [], "linger": 6.0, "pace": 1.0})
	if p.has("foe"):
		_foes.append({"i": _people.size() - 1, "rec": p["foe"], "arm": null})
	if solid:
		var body := StaticBody3D.new()
		body.collision_layer = 2
		body.set_meta("person", _people.size() - 1)
		var shape := CollisionShape3D.new()
		var ball := SphereShape3D.new()
		ball.radius = 0.17
		shape.shape = ball
		shape.position = Vector3(0, 0.17, 0)
		body.add_child(shape)
		who.add_child(body)


const GRIP_TURN := Vector3(-PI * 0.5, 0.0, 0.0)      # what turns an upright blade to lie in a closed fist
const GRIP_AT := Vector3(-0.055, 0.015, -0.03)       # metres from the wrist to the middle of the fist, in the hand's own space


## The thing in somebody's hand: the kit piece the cell named, hung on the bone.
func _in_hand(sk: Skeleton3D, parts: Array) -> Node3D:
	if parts.is_empty() or sk.find_bone("Hand_R") < 0:
		return null
	var arm := _arm_of(parts)
	var hand := BoneAttachment3D.new()
	hand.bone_name = "Hand_R"
	sk.add_child(hand)
	hand.add_child(arm)
	# the kit's blades stand upright with the grip at the origin: turned to point out past the thumb
	arm.transform = Transform3D(Basis.from_euler(GRIP_TURN), Vector3.ZERO)
	_fit_hand.call_deferred(arm, hand)
	return arm


## The kit pieces a held thing is made of, as one thing. It remembers how it was made (the
## pieces, and their materials as the cell's file has them), so a save can make it again in a
## cell that never had it.
func _arm_of(parts: Array) -> Node3D:
	var arm := Node3D.new()
	arm.name = "Arm"
	var recs := {}
	for part: Dictionary in parts:
		var mesh := _mesh_for(part["fbx"], part["mesh"])
		if mesh == null:
			continue
		var mi := MeshInstance3D.new()
		mi.mesh = mesh
		mi.transform = _xform(part["x"])
		var mats: Array = part.get("mats", [])
		for surface in mesh.get_surface_count():
			var mat_name = mats[min(surface, mats.size() - 1)] if mats.size() > 0 else null
			if mat_name != null and _materials.has(mat_name):
				mi.set_surface_override_material(surface, _materials[mat_name])
				if _mat_recs.has(mat_name):
					recs[mat_name] = _mat_recs[mat_name]
		arm.add_child(mi)
	arm.set_meta("made", {"parts": parts, "mats": recs})
	return arm


## What was in your hand when you saved, made again.
func _held_from(made: Dictionary) -> Node3D:
	if made.has("plain"):
		return _plain_arm(String(made["plain"]))
	var need := {}
	var recs: Dictionary = made.get("mats", {})
	for mat_name in recs:
		if not _materials.has(mat_name):
			need[mat_name] = recs[mat_name]
			_mat_recs[mat_name] = recs[mat_name]
	_build_materials(need)
	return _arm_of(made.get("parts", []))


## The rigs are built in centimetres and the kit's blades in metres: once he's stood in the world,
## what's in his hand is put back to its own size.
func _fit_hand(arm, hand) -> void:   # untyped: one already picked up off him is gone by now, and that's fine
	if not is_instance_valid(arm) or not is_instance_valid(hand) or arm.get_parent() != hand:
		return
	var s: Vector3 = hand.global_transform.basis.get_scale()
	if s.x > 0.0001 and absf(s.x - 1.0) > 0.01:
		arm.scale = Vector3.ONE / s
	arm.position = GRIP_AT / maxf(s.x, 0.0001)


## Plain blocks for what no kit piece covers: the ground under the cobbles, a terrace, a seawall core.
## A cell has hundreds of them (a dungeon over a thousand) and every one its own shade, so they're
## drawn as a batch: one metre cube, stretched and tinted per block, one draw for the lot. Drawn
## one by one, every shadowed lamp drew the whole cell again whenever it came into view.
func _build_prims(list: Array) -> void:
	var want_faces := _need_ground
	var unit := BoxMesh.new()
	var unit_faces := unit.get_faces()
	var batch := {false: [], true: []}   # stone and timber, and iron: [where, what colour]
	var cache := {}
	for p in list:
		var at: Transform3D = _xform(p["x"]).scaled_local(Vector3(p["size"][0], p["size"][1], p["size"][2]))
		var hung: bool = p.has("hung")
		if want_faces and not hung:
			_faces.append_array(at * unit_faces)
			var tint: Array = p.get("color", [0.4, 0.4, 0.4])
			if _timber(tint[0], tint[1], tint[2]) and float(p["size"][0]) * float(p["size"][2]) >= 0.1:
				_boards.append(at * AABB(Vector3(-0.5, -0.5, -0.5), Vector3.ONE))
		if p.get("unseen", false):   # nobody sees it, it only keeps you out of somewhere
			continue
		var c: Array = p.get("color", [0.4, 0.4, 0.4])
		var metal: bool = p.get("metal", false)
		var glow := float(p.get("glow", 0.0))
		if glow <= 0.0 and not hung:
			(batch[metal] as Array).append([at, Color(c[0], c[1], c[2])])
			continue
		# the few that give off light of their own, or hang and turn, stay as they were
		var mi := MeshInstance3D.new()
		mi.mesh = unit
		mi.transform = at
		var days: bool = p.get("day", false)
		var key := "%.3f,%.3f,%.3f,%s,%.2f,%s" % [c[0], c[1], c[2], metal, glow, days]
		if not cache.has(key):
			var m := _block_material(metal)
			m.albedo_color = Color(c[0], c[1], c[2])
			if glow > 0.0:
				m.emission_enabled = true
				m.emission = Color(c[0], c[1], c[2])
				m.emission_energy_multiplier = glow
				if days:
					_day_glass.append([m, glow, Color(c[0], c[1], c[2])])
			cache[key] = m
		mi.material_override = cache[key]
		if hung:
			_hang(mi, p)
			continue
		mi.gi_mode = GeometryInstance3D.GI_MODE_STATIC
		add_child(mi)
	for metal: bool in batch:
		var blocks: Array = batch[metal]
		if blocks.is_empty():
			continue
		var mm := MultiMesh.new()
		mm.transform_format = MultiMesh.TRANSFORM_3D
		mm.use_colors = true
		mm.mesh = unit
		mm.instance_count = blocks.size()
		for i in blocks.size():
			mm.set_instance_transform(i, blocks[i][0])
			mm.set_instance_color(i, blocks[i][1])
		var m := _block_material(metal)
		m.vertex_color_use_as_albedo = true   # the tint is the block's colour...
		m.vertex_color_is_srgb = true         # ...and it's written the way albedo is
		var all := MultiMeshInstance3D.new()
		all.name = "Iron" if metal else "Blocks"
		all.multimesh = mm
		all.material_override = m
		all.gi_mode = GeometryInstance3D.GI_MODE_STATIC
		add_child(all)


func _block_material(metal: bool) -> StandardMaterial3D:
	var m := StandardMaterial3D.new()
	m.roughness = 0.34 if metal else 0.95
	m.metallic = 1.0 if metal else 0.0
	m.metallic_specular = 0.5 if metal else 0.2
	return m


func _build_water(w: Dictionary) -> void:
	_sea = float(w.get("y", -1.0))
	var plane := PlaneMesh.new()
	plane.size = Vector2(w.get("size", [900, 900])[0], w.get("size", [900, 900])[1])
	var mi := MeshInstance3D.new()
	mi.mesh = plane
	var c: Array = w.get("center", [0, 0])
	mi.position = Vector3(c[0], float(w.get("y", -1.0)), c[1])
	_water_y = mi.position.y
	var sm := ShaderMaterial.new()
	sm.shader = load("res://shaders/water.gdshader")
	for pair in [["ripple_a", 0.9, 11], ["ripple_b", 0.5, 29]]:
		var n := FastNoiseLite.new()
		n.noise_type = FastNoiseLite.TYPE_SIMPLEX_SMOOTH
		n.frequency = 0.02 * float(pair[1])
		n.fractal_octaves = 4
		n.seed = int(pair[2])
		var t := NoiseTexture2D.new()
		t.width = 512
		t.height = 512
		t.seamless = true
		t.as_normal_map = true
		t.bump_strength = 5.0
		t.generate_mipmaps = true
		t.noise = n
		sm.set_shader_parameter(pair[0], t)
	if w.has("deep"):
		sm.set_shader_parameter("deep", Color(w["deep"][0], w["deep"][1], w["deep"][2]))
	if w.has("shallow"):
		sm.set_shader_parameter("shallow", Color(w["shallow"][0], w["shallow"][1], w["shallow"][2]))
	mi.material_override = sm
	mi.cast_shadow = GeometryInstance3D.SHADOW_CASTING_SETTING_OFF
	add_child(mi)


## Chimney smoke: a slow soft column that leans with the wind.
func _build_smoke(list: Array) -> void:
	if list.is_empty():
		return
	var blob := Gradient.new()
	blob.offsets = PackedFloat32Array([0.0, 0.55, 1.0])
	blob.colors = PackedColorArray([Color(1, 1, 1, 1), Color(1, 1, 1, 0.45), Color(1, 1, 1, 0)])
	var tex := GradientTexture2D.new()
	tex.gradient = blob
	tex.fill = GradientTexture2D.FILL_RADIAL
	tex.fill_from = Vector2(0.5, 0.5)
	tex.fill_to = Vector2(0.5, 0.0)
	tex.width = 96
	tex.height = 96
	var mat := StandardMaterial3D.new()
	mat.transparency = BaseMaterial3D.TRANSPARENCY_ALPHA
	mat.shading_mode = BaseMaterial3D.SHADING_MODE_UNSHADED
	mat.billboard_mode = BaseMaterial3D.BILLBOARD_PARTICLES
	mat.billboard_keep_scale = true
	mat.vertex_color_use_as_albedo = true
	mat.albedo_texture = tex
	mat.disable_fog = false
	var quad := QuadMesh.new()
	quad.size = Vector2(1.6, 1.6)
	quad.material = mat
	var fade := Gradient.new()
	fade.offsets = PackedFloat32Array([0.0, 0.12, 0.6, 1.0])
	var tone: Color = _env.fog_light_color.lerp(Color(0.62, 0.60, 0.62), 0.55)
	fade.colors = PackedColorArray([Color(tone, 0.0), Color(tone, 0.17), Color(tone, 0.09), Color(tone, 0.0)])
	_smoke_fade = fade
	if _open_sky and _sun != null:   # the hour gets a say in it, now there's smoke to have a say in
		_light(_hour)
	var fade_tex := GradientTexture1D.new()
	fade_tex.gradient = fade
	var grow := Curve.new()
	grow.add_point(Vector2(0.0, 0.25))
	grow.add_point(Vector2(1.0, 1.0))
	var grow_tex := CurveTexture.new()
	grow_tex.curve = grow
	var pm := ParticleProcessMaterial.new()
	pm.direction = Vector3(0.25, 1.0, 0.1)
	pm.spread = 9.0
	pm.initial_velocity_min = 0.55
	pm.initial_velocity_max = 0.95
	pm.gravity = Vector3(0.20, 0.05, 0.07)
	pm.scale_min = 1.3
	pm.scale_max = 2.4
	pm.scale_curve = grow_tex
	pm.color_ramp = fade_tex
	pm.angle_min = 0.0
	pm.angle_max = 360.0
	for sdef in list:
		var p := GPUParticles3D.new()
		p.amount = 44
		p.lifetime = 11.0
		p.preprocess = 11.0
		p.randomness = 0.6
		p.process_material = pm
		p.draw_pass_1 = quad
		p.position = Vector3(sdef["pos"][0], sdef["pos"][1], sdef["pos"][2])
		p.scale = Vector3.ONE * float(sdef.get("size", 1.0))
		p.visibility_aabb = AABB(Vector3(-12, -2, -12), Vector3(24, 30, 24))
		p.cast_shadow = GeometryInstance3D.SHADOW_CASTING_SETTING_OFF
		add_child(p)


func _build_collision(faces: PackedVector3Array) -> void:
	if faces.is_empty():
		return
	var shape := ConcavePolygonShape3D.new()
	shape.set_faces(faces)
	var body := StaticBody3D.new()
	body.name = "World"
	var cs := CollisionShape3D.new()
	cs.shape = shape
	body.add_child(cs)
	add_child(body)


## The kit's pieces that are timber to stand on, by a word in their name.
const TIMBER_UNDERFOOT := ["Wood_Floor", "Prop_Plank", "Camp_Plank", "Camp_Platform", "Wood_Stairs", "Hanging_Platform"]
## What a cell can say it is underfoot ("step" in its defaults), and the event that is.
const STEPS := {"stone": "FootstepStone", "wood": "FootstepWood", "wet": "FootstepWet", "earth": "FootstepEarth"}

const MOODS := {
	"noon": {"top": Color(0.20, 0.42, 0.78), "hor": Color(0.74, 0.83, 0.90), "sun": Color(1.0, 0.957, 0.839), "energy": 1.7,
		"amb": Color(0.62, 0.70, 0.86), "amb_e": 0.75, "fog": Color(0.70, 0.79, 0.88), "dens": 0.0016, "el": -1.0, "scatter": 0.0},
	"gold": {"top": Color(0.23, 0.36, 0.60), "hor": Color(0.98, 0.76, 0.52), "sun": Color(1.0, 0.80, 0.56), "energy": 2.3,
		"amb": Color(0.52, 0.50, 0.70), "amb_e": 0.80, "fog": Color(0.93, 0.74, 0.56), "dens": 0.0042, "el": 24.0, "scatter": 0.35},
	"cave": {"top": Color(0.02, 0.02, 0.04), "hor": Color(0.03, 0.03, 0.05), "sun": Color(0.6, 0.7, 1.0), "energy": 0.5,
		"amb": Color(0.22, 0.26, 0.44), "amb_e": 0.30, "fog": Color(0.05, 0.06, 0.09), "dens": 0.012, "el": -1.0, "scatter": 0.0},
	# indoors: no sky and no sun; the lamps and the windows do all of it
	"room": {"top": Color(0.02, 0.02, 0.02), "hor": Color(0.03, 0.025, 0.02), "sun": Color(1.0, 0.9, 0.75), "energy": 0.0,
		"amb": Color(0.56, 0.47, 0.38), "amb_e": 0.16, "fog": Color(0.10, 0.08, 0.06), "dens": 0.0, "el": -1.0, "scatter": 0.0},
	"dusk": {"top": Color(0.10, 0.12, 0.30), "hor": Color(0.92, 0.46, 0.30), "sun": Color(1.0, 0.56, 0.34), "energy": 1.9,
		"amb": Color(0.34, 0.32, 0.56), "amb_e": 0.85, "fog": Color(0.62, 0.42, 0.44), "dens": 0.0060, "el": 9.0, "scatter": 0.5},
	# the hours between, for a cell under the open sky
	"dawn": {"top": Color(0.16, 0.20, 0.40), "hor": Color(0.90, 0.58, 0.48), "sun": Color(1.0, 0.66, 0.50), "energy": 1.5,
		"amb": Color(0.40, 0.40, 0.58), "amb_e": 0.75, "fog": Color(0.66, 0.54, 0.56), "dens": 0.0065, "el": 4.0, "scatter": 0.45},
	"morning": {"top": Color(0.22, 0.40, 0.70), "hor": Color(0.92, 0.80, 0.66), "sun": Color(1.0, 0.88, 0.70), "energy": 2.0,
		"amb": Color(0.56, 0.60, 0.78), "amb_e": 0.78, "fog": Color(0.84, 0.78, 0.70), "dens": 0.0034, "el": 19.0, "scatter": 0.25},
	"night": {"top": Color(0.010, 0.016, 0.040), "hor": Color(0.055, 0.075, 0.140), "sun": Color(0.56, 0.66, 1.0), "energy": 0.0,
		"amb": Color(0.22, 0.28, 0.50), "amb_e": 0.42, "fog": Color(0.045, 0.060, 0.105), "dens": 0.0050, "el": 34.0, "scatter": 0.0},
}


func _build_sky_and_sun(lights: Array) -> void:
	# --mood=noon (the pack's own clear day) | gold (low warm sun, long haze) | dusk
	var mood: String = _args.get("mood", "gold")
	var m: Dictionary = MOODS.get(mood, MOODS["gold"])

	_env = Environment.new()
	var sky := Sky.new()
	var psm := ProceduralSkyMaterial.new()
	psm.sky_top_color = m["top"]
	psm.sky_horizon_color = m["hor"]
	psm.sky_curve = 0.13
	psm.ground_bottom_color = (m["hor"] as Color) * 0.62
	psm.ground_horizon_color = m["hor"]
	psm.ground_curve = 0.02
	psm.sun_angle_max = 26.0
	psm.sun_curve = 0.07
	var noise := FastNoiseLite.new()
	noise.noise_type = FastNoiseLite.TYPE_SIMPLEX_SMOOTH
	noise.frequency = 0.006
	noise.fractal_octaves = 5
	noise.fractal_gain = 0.55
	noise.seed = 15
	var ramp := Gradient.new()
	ramp.offsets = PackedFloat32Array([0.0, 0.52, 0.74, 1.0])
	ramp.colors = PackedColorArray([Color(0, 0, 0, 1), Color(0, 0, 0, 1), Color(0.55, 0.52, 0.5, 1), Color(1, 0.96, 0.9, 1)])
	var cover := NoiseTexture2D.new()
	cover.width = 2048
	cover.height = 1024
	cover.seamless = true
	cover.noise = noise
	cover.color_ramp = ramp
	psm.sky_cover = cover
	psm.sky_cover_modulate = (m["hor"] as Color).lerp(Color(1, 1, 1), 0.55) * 0.55
	sky.sky_material = psm
	_psm = psm
	_env.background_mode = Environment.BG_SKY
	_env.sky = sky
	_env.ambient_light_source = Environment.AMBIENT_SOURCE_COLOR
	_env.ambient_light_color = m["amb"]
	_env.ambient_light_sky_contribution = 0.35
	_env.ambient_light_energy = m["amb_e"]
	_env.reflected_light_source = Environment.REFLECTION_SOURCE_SKY
	_env.tonemap_mode = Environment.TONE_MAPPER_FILMIC
	_env.tonemap_white = 5.0
	_env.ssao_enabled = true
	_env.ssao_radius = 1.6
	_env.ssao_intensity = 2.4
	_env.ssil_enabled = true
	_env.sdfgi_enabled = _args.get("bounce", "on") != "off"   # --bounce=off: the lamps and the sky and nothing off the walls
	_env.sdfgi_use_occlusion = true
	_env.sdfgi_energy = 1.15
	_env.glow_enabled = true
	_env.glow_intensity = 0.6
	_env.glow_bloom = 0.05
	_env.glow_hdr_threshold = 1.05
	_env.fog_enabled = true
	_env.fog_light_color = m["fog"]
	_env.fog_density = m["dens"]
	_env.fog_aerial_perspective = 0.5
	_env.fog_sky_affect = 0.15
	_env.fog_sun_scatter = m["scatter"]
	_env.adjustment_enabled = true
	_env.adjustment_saturation = 1.10
	_env.adjustment_contrast = 1.07
	Saves.light(_env, Saves.settings())   # the Brightness setting: nothing at all at 5
	var we := WorldEnvironment.new()
	we.environment = _env
	add_child(we)

	var has_sun := false
	var lamps := 0
	for l in lights:
		if int(l["type"]) == 1:
			has_sun = true
		elif int(l["type"]) == 2:
			var o := OmniLight3D.new()
			var lc: Array = l["color"]
			o.position = _xform(l["x"]).origin
			o.light_color = Color(lc[0], lc[1], lc[2])
			o.omni_range = float(l["range"])
			o.light_energy = float(l["energy"]) if l.has("energy") else clampf(float(l["intensity"]) * 0.6, 1.2, 12.0)
			o.omni_attenuation = float(l.get("fall", 1.4))
			o.light_size = 0.12
			o.shadow_enabled = l.get("shadow", true)
			o.shadow_bias = 0.06
			o.light_volumetric_fog_energy = 0.8
			add_child(o)
			_lamps.append([o, o.light_energy])
			if l.get("day", false):
				_day_lamps.append([o, o.light_energy, o.light_color, _lamps.size() - 1])
			lamps += 1
		elif int(l["type"]) == 0 and l.get("godot", false):   # a shaft: the day through a hole, and the dust in it
			var s := SpotLight3D.new()
			var sc: Array = l["color"]
			s.transform = _xform(l["x"])
			s.light_color = Color(sc[0], sc[1], sc[2])
			s.spot_range = float(l["range"])
			s.spot_angle = float(l.get("angle", 20.0))
			s.spot_attenuation = float(l.get("fall", 0.5))
			s.spot_angle_attenuation = 0.7
			s.light_energy = float(l["energy"])
			s.light_size = 0.3
			s.shadow_enabled = l.get("shadow", true)
			s.shadow_bias = 0.06
			s.light_volumetric_fog_energy = float(l.get("dust", 1.5))
			add_child(s)
			lamps += 1
	print("lamps %d, sun %s, mood %s" % [lamps, has_sun, mood])
	if mood == "cave":
		_env.background_mode = Environment.BG_COLOR
		_env.background_color = Color(0.012, 0.014, 0.022)
		_env.ambient_light_source = Environment.AMBIENT_SOURCE_COLOR
		_env.ambient_light_sky_contribution = 0.0
		_env.volumetric_fog_enabled = true
		_env.volumetric_fog_density = 0.0045
		_env.volumetric_fog_albedo = Color(0.82, 0.80, 0.86)
		_env.volumetric_fog_length = 90.0
		_env.fog_aerial_perspective = 0.0
		_env.glow_intensity = 0.85
		_env.glow_hdr_threshold = 0.95
		if not has_sun:
			return
	if mood == "room":
		_env.background_mode = Environment.BG_COLOR
		_env.background_color = Color(0.02, 0.016, 0.012)
		_env.ambient_light_sky_contribution = 0.0
		_env.reflected_light_source = Environment.REFLECTION_SOURCE_DISABLED
		_env.fog_enabled = false
		_env.volumetric_fog_enabled = true     # a little dust for the window light to stand in
		_env.volumetric_fog_density = 0.012
		_env.volumetric_fog_albedo = Color(0.95, 0.88, 0.76)
		_env.volumetric_fog_length = 40.0
		_env.glow_intensity = 0.8
		_env.glow_hdr_threshold = 1.0
		# a cell under the ground can ask for more of the room's own murk ("fill", the ambient) and
		# a touch more exposure, so the dark is dark but you can still read what's in it. Half the
		# lift where the bounce is on: the walls are already giving some back there
		if _args.has("fill"):
			var lift := maxf(0.0, float(_args["fill"]) - float(m["amb_e"]))
			if _env.sdfgi_enabled and RenderingServer.get_current_rendering_method() != "gl_compatibility":
				lift *= 0.5
			_env.ambient_light_energy = float(m["amb_e"]) + lift
		if _args.has("exposure"):
			_env.tonemap_exposure = float(_args["exposure"])
		return
	_sun = DirectionalLight3D.new()
	for l in lights:
		if int(l["type"]) == 1:
			_sun.transform = _unity_forward(_xform(l["x"]))
			break
	# --sun=azimuth,elevation in degrees overrides the scene's own sun; a mood can lower it
	var el: float = m["el"]
	var az := rad_to_deg(_sun.rotation.y)
	if _args.has("sun"):
		var v := String(_args["sun"]).split(",")
		az = float(v[0])
		el = float(v[1])
	if el < 0.0 and not has_sun:
		az = 38.0  # a cell with no sun of its own gets a plain high one
		el = 50.0
	if el >= 0.0:
		_sun.rotation = Vector3(deg_to_rad(-el), deg_to_rad(az), 0.0)
		_sun0 = Vector2(az, el)
	_sun.light_color = m["sun"]
	_sun.light_energy = m["energy"]
	_sun.shadow_enabled = true
	_sun.directional_shadow_mode = DirectionalLight3D.SHADOW_PARALLEL_4_SPLITS
	_sun.directional_shadow_max_distance = 220.0
	_sun.directional_shadow_blend_splits = true
	_sun.light_angular_distance = 0.7
	_sun.shadow_bias = 0.04
	_sun.shadow_normal_bias = 1.4
	add_child(_sun)
	if _open_sky:   # that was the day at one hour of it; now whatever hour the run's got to
		_gold = SET - (SET - RISE) * asin(clampf(_sun0.y / PEAK, 0.05, 1.0)) / PI
		if _hour < 0.0:
			_hour = _gold
		_light(_hour)


## The hour, on a cell under the open sky: where the sun's got to, what colour the day is, and how
## much the lamps count for. The cell's own light is the day at `_gold`, and a run starts on it.
func _light(h: float) -> void:
	_lit = h
	var keys: Array = [[0.0, "night"], [4.4, "night"], [5.5, "dawn"], [6.9, "morning"], [9.5, "noon"],
			[15.5, "noon"], [_gold, "gold"], [_gold + 0.8, "dusk"], [_gold + 2.4, "night"], [24.0, "night"]]
	var a: Array = keys[0]
	var b: Array = keys[1]
	for i in keys.size() - 1:
		if h >= float(keys[i][0]) and h <= float(keys[i + 1][0]):
			a = keys[i]
			b = keys[i + 1]
			break
	var t := clampf(inverse_lerp(float(a[0]), float(b[0]), h), 0.0, 1.0) if float(b[0]) > float(a[0]) else 0.0
	t = t * t * (3.0 - 2.0 * t)
	var ma: Dictionary = MOODS[a[1]]
	var mb: Dictionary = MOODS[b[1]]
	var hor: Color = (ma["hor"] as Color).lerp(mb["hor"], t)
	var fog: Color = (ma["fog"] as Color).lerp(mb["fog"], t)
	_psm.sky_top_color = (ma["top"] as Color).lerp(mb["top"], t)
	_psm.sky_horizon_color = hor
	_psm.ground_bottom_color = hor * 0.62
	_psm.ground_horizon_color = hor
	_psm.sky_cover_modulate = hor.lerp(Color(1, 1, 1), 0.55) * 0.55
	_env.ambient_light_color = (ma["amb"] as Color).lerp(mb["amb"], t)
	_env.ambient_light_energy = lerpf(ma["amb_e"], mb["amb_e"], t)
	_env.fog_light_color = fog
	_env.fog_density = lerpf(ma["dens"], mb["dens"], t)
	_env.fog_sun_scatter = lerpf(ma["scatter"], mb["scatter"], t)
	# up over the water at midday, down in the west by evening; under the quay all night
	var el: float
	if h >= RISE and h <= SET:
		el = PEAK * sin(PI * (h - RISE) / (SET - RISE))
	else:
		el = -38.0 * sin(PI * fposmod(h - SET, 24.0) / (24.0 - (SET - RISE)))
	var az := _sun0.x + (h - _gold) * 180.0 / (SET - RISE)
	if el > -3.0:
		_sun.rotation = Vector3(deg_to_rad(-maxf(el, 1.5)), deg_to_rad(az), 0.0)
		_sun.light_color = (ma["sun"] as Color).lerp(mb["sun"], t)
		_sun.light_energy = lerpf(ma["energy"], mb["energy"], t) * clampf(inverse_lerp(-1.0, 5.0, el), 0.0, 1.0)
	else:   # the moon, off over the water, once the sun's well gone
		_sun.rotation = Vector3(deg_to_rad(-float(MOODS["night"]["el"])), deg_to_rad(_sun0.x - 50.0), 0.0)
		_sun.light_color = MOODS["night"]["sun"]
		_sun.light_energy = 0.38 * clampf(inverse_lerp(-3.0, -12.0, el), 0.0, 1.0)
	var lamp := lerpf(1.0, 0.18, clampf(inverse_lerp(22.0, 42.0, el), 0.0, 1.0))
	for l: Array in _lamps:
		(l[0] as Light3D).light_energy = float(l[1]) * lamp
	if _smoke_fade != null:   # smoke's the colour of the air it's in, and at night that's nearly none
		var lit := lerpf(0.14, 1.0, clampf(inverse_lerp(-8.0, 8.0, el), 0.0, 1.0))
		var air: Color = fog.lerp(Color(0.62, 0.60, 0.62) * lit, 0.55)
		_smoke_fade.colors = PackedColorArray([Color(air, 0.0), Color(air, 0.17), Color(air, 0.09), Color(air, 0.0)])
	Weather.dress(self)   # and the weather over the hour (game/weather.gd)


# ---------------------------------------------------------------- shoot
func _shoot() -> void:
	var dir: String = _args["shots"]
	DirAccess.make_dir_recursive_absolute(dir)
	var settle := int(_args.get("settle", "90"))
	var extra: Array = []
	if _args.has("eye"):  # --eye=x,y,z,yawdeg,pitchdeg
		var v := String(_args["eye"]).split(",")
		var t := Transform3D(Basis.from_euler(Vector3(deg_to_rad(float(v[4])), deg_to_rad(float(v[3])), 0.0)),
			Vector3(float(v[0]), float(v[1]), float(v[2])))
		extra.append({"name": "eye", "fov": 70.0, "x": t})
	var list: Array = extra if not extra.is_empty() else _cams
	var only := String(_args.get("cams", "")).split(",", false)   # --cams=title,plaza: just these, by name or number
	for i in list.size():
		var c: Dictionary = list[i]
		if not only.is_empty() and not only.has(str(i)) \
				and not only.has(String(c["name"]).to_snake_case().replace(" ", "_")):
			continue
		_camera.global_transform = c["x"]
		_camera.fov = c["fov"]
		for f in settle:
			await get_tree().process_frame
		await RenderingServer.frame_post_draw
		var img := get_viewport().get_texture().get_image()
		var file := "%s/%02d-%s.png" % [dir, i, String(c["name"]).to_snake_case().replace(" ", "_")]
		img.save_png(file)
		print("shot %s %dx%d  fps %d" % [file, img.get_width(), img.get_height(), Engine.get_frames_per_second()])
	get_tree().quit()


# ---------------------------------------------------------------- walk
func _spawn_player() -> void:
	_player = CharacterBody3D.new()
	var cs := CollisionShape3D.new()
	var cap := CapsuleShape3D.new()
	cap.radius = 0.32
	cap.height = 1.8
	cs.shape = cap
	cs.position.y = 0.9
	_player.add_child(cs)
	_player.collision_mask = 3   # the world, and the people standing in it
	_player.floor_snap_length = 0.35
	_player.floor_max_angle = deg_to_rad(50.0)
	add_child(_player)
	_camera.position.y = EYE
	_camera.fov = Saves.view(Saves.settings())   # the View angle setting, 78 as made
	_player.add_child(_camera)
	_camera.make_current()
	var start := Vector3(0, 3, 0)
	var spawn: Variant = null
	for pl in _places.values():
		if pl.get("kind", "") == "spawn" and (spawn == null or pl["name"] == _args.get("spawn", "")):
			spawn = pl
	if _places.has(_args.get("spawn", "")):
		spawn = _places[_args["spawn"]]
	if spawn != null:
		start = Vector3(spawn["pos"][0], spawn["pos"][1] + 0.4, spawn["pos"][2])
		_yaw = deg_to_rad(float(spawn.get("yaw", 0.0)))
	elif not _cams.is_empty():
		var t: Transform3D = _cams[0]["x"]
		start = t.origin + Vector3(0, 0.5, 0)
		_yaw = t.basis.get_euler().y
	_player.global_position = start
	Input.mouse_mode = Input.MOUSE_MODE_CAPTURED


func _unhandled_input(event: InputEvent) -> void:
	if _hud != null and event is InputEventKey and event.pressed and not event.echo:
		_hud.used(event)   # the keys' plate, if it's up: that one's been found
	if _player == null or _with >= 0 or _reading >= 0 or _leaving:
		return
	if _ending != null and _ending.open and not (event is InputEventKey and event.is_action(&"pause")):
		return
	if Actions.pressed(event, &"menu"):
		_panel.prompt("")
		_page.toggle()
		get_viewport().set_input_as_handled()
		return
	if _page.open:
		return
	if Actions.pressed(event, &"interact") and _offer != null:   # a hook's, up on the prompt
		if Hooks.interact(_offer, _offer_at):
			get_viewport().set_input_as_handled()
			return
	if Actions.pressed(event, &"interact") and _ember:
		_steel.open_ember()
		get_viewport().set_input_as_handled()
		return
	if Actions.pressed(event, &"interact") and _focus >= 0:
		if _lifting:
			_lift(_focus)
		else:
			_speak_to(_focus)
		get_viewport().set_input_as_handled()
		return
	if Actions.pressed(event, &"interact") and _door >= 0:
		_go_through(_door)
		get_viewport().set_input_as_handled()
		return
	if Actions.pressed(event, &"interact") and _clue >= 0:
		_look_at(_clue)
		get_viewport().set_input_as_handled()
		return
	if Actions.pressed(event, &"interact") \
			and _arm < 0 and _bed >= 0:
		_lie_down(_bed)
		get_viewport().set_input_as_handled()
		return
	if Actions.pressed(event, &"crouch") \
			and _steel != null and not _steel.down:
		_crouch(Controls.crouch.press(_crouched))   # tap stays down, hold's up again on letting go
		get_viewport().set_input_as_handled()
		return
	if Actions.pressed(event, &"wait"):
		if _open_wait(false):
			get_viewport().set_input_as_handled()
			return
	if Actions.pressed(event, &"map"):
		if _open_map():
			get_viewport().set_input_as_handled()
			return
	if Actions.pressed(event, &"sheet"):
		if _open_sheet():
			get_viewport().set_input_as_handled()
			return
	if Actions.pressed(event, &"pack"):
		if _open_pack():
			get_viewport().set_input_as_handled()
			return
	if Actions.pressed(event, &"interact") \
			and _arm < 0 and (_stash >= 0 or _body >= 0):
		if _open_search():
			get_viewport().set_input_as_handled()
			return
	if Actions.pressed(event, &"interact") and _stand >= 0:
		if _open_passage():
			get_viewport().set_input_as_handled()
			return
	if Actions.pressed(event, &"interact") and _arm >= 0:
		_take_arm(_arm)
		_arm = -1
		_panel.prompt("")
		get_viewport().set_input_as_handled()
		return
	if event is InputEventMouseMotion and Input.mouse_mode == Input.MOUSE_MODE_CAPTURED:
		var turn := Controls.look(event.relative)   # the speed and invert Y on the Controls page
		_yaw -= turn.x
		_pitch = clampf(_pitch - turn.y, -1.45, 1.45)
	elif Actions.pressed(event, &"craft_next"):
		if _steel != null:
			_steel.turn_craft()
	elif Actions.slot(event) >= 0:
		if _steel != null and not _steel.down:
			_quick_pick(Actions.slot(event))
	elif Actions.pressed(event, &"ring"):
		if _turn_ring():
			get_viewport().set_input_as_handled()
	elif Actions.pressed(event, &"pause"):
		_pause()
		get_viewport().set_input_as_handled()
	elif Actions.pressed(event, &"fullscreen"):   # the Window setting, kept in step
		Saves.flip_window(_front.settings if _front != null else Saves.settings())
	elif Actions.pressed(event, &"quick_prev") or Actions.pressed(event, &"quick_next"):
		if _steel != null and not _steel.down:
			_quick_pick(_steel.craft.quick.step(-1 if Actions.pressed(event, &"quick_prev") else 1))
		elif event is InputEventMouseButton:
			Input.mouse_mode = Input.MOUSE_MODE_CAPTURED
	elif event is InputEventMouseButton and event.pressed:
		Input.mouse_mode = Input.MOUSE_MODE_CAPTURED


## Paving sits a few centimetres proud of where the cell says the ground is, and not the same few
## everywhere. So once the world is solid, everybody is dropped onto whatever is really under them.
func _settle_people() -> void:
	var space := get_world_3d().direct_space_state
	for who: Node3D in _unsettled:
		var from := who.position + Vector3(0, 1.2, 0)
		var q := PhysicsRayQueryParameters3D.create(from, from + Vector3(0, -4.0, 0), 1)
		var hit := space.intersect_ray(q)
		if not hit.is_empty():
			who.position.y = hit["position"].y
	_unsettled.clear()


# ---------------------------------------------------------------- people with somewhere to be
## Anybody the cell gave a beat: work out the way from each stop to the next, once, before anybody
## moves. The ways are found on the sim's own squares (game/walk_grid.gd), so nobody is walked
## anywhere the sim wouldn't walk them.
func _start_walkers() -> void:
	var any := false
	for p: Dictionary in _people:
		if not (p["beat"] as Array).is_empty():
			any = true
	if not any or _args.has("still"):   # --still: everybody stands where the cell stood them
		return
	var t0 := Time.get_ticks_msec()
	_grid = _new_grid()
	for p: Dictionary in _people:   # nobody walks through somebody who is stood still
		if (p["beat"] as Array).is_empty():
			_grid.shut[WalkGrid.square(p["node"].global_position)] = true
	# The sim's own path finder, on the map baked off this cell, if the sim's been built.
	# --no-sim walks everybody by the script's finder instead, to tell the two apart.
	var by_sim: SimMap = null
	var opened := 0
	var by_script := 0
	if not _args.has("no-sim"):
		_sim = SimBridge.open()
		if _sim == null:
			print("sim: %s; the script's own finder walks them" % SimBridge.why)
		else:
			by_sim = _the_sim_map()
			if by_sim.spot.is_empty():
				by_sim = null
			elif not by_sim.hand_to(_sim, _grid.shut):
				push_warning("sim: it doesn't stand on the squares the map gave it; the script's finder walks them")
				by_sim = null
	for i in _people.size():
		var p: Dictionary = _people[i]
		var beat: Array = p["beat"]
		if beat.is_empty():
			continue
		var who: Node3D = p["node"]
		var stops: Array[Vector3] = [who.global_position]
		var waits: Array[float] = [float(p["linger"])]
		for b: Dictionary in beat:
			var to = b.get("to")
			if to is String:
				if not _places.has(to):
					push_warning("walk: %s is sent to %s and the cell has no such place" % [who.name, to])
					continue
				var pos: Array = _places[to]["pos"]
				stops.append(Vector3(pos[0], pos[1], pos[2]))
			else:
				stops.append(Vector3(to[0], to[1], to[2]))
			waits.append(float(b.get("wait", 6.0)))
		var legs: Array = []
		var lens: Array = []
		for j in stops.size():
			var line := PackedVector3Array()
			if by_sim != null:
				line = by_sim.route(_sim, stops[j], stops[(j + 1) % stops.size()], i + 1)
				opened += int(_sim.call("expansions"))
				if line.size() < 2:
					by_script += 1
			if line.size() < 2:
				line = _grid.route(stops[j], stops[(j + 1) % stops.size()])
			if line.size() < 2:
				push_warning("walk: %s has no way from stop %d to the next" % [who.name, j])
				legs.clear()
				break
			line = WalkGrid.eased(line)
			var run := PackedFloat32Array([0.0])
			for k in range(1, line.size()):
				run.append(run[k - 1] + line[k - 1].distance_to(line[k]))
			legs.append(line)
			lens.append(run)
		if legs.size() < 2:
			continue
		_walkers.append({"i": i, "legs": legs, "lens": lens, "waits": waits, "leg": 0, "along": 0.0,
			"seg": 0, "wait": fposmod(i * 1.7, maxf(waits[0], 0.1)), "speed": 1.3 * float(p["pace"]), "t": 0.0})
	if by_sim != null:
		print("walk: %d on a beat, routed by the sim (%d squares opened, %d legs it had no way for), %d ms" % [
			_walkers.size(), opened, by_script, Time.get_ticks_msec() - t0])
	else:
		print("walk: %d on a beat, %d squares read, %d questions put, %d ms" % [
			_walkers.size(), _grid._floors.size(), _grid.asked, Time.get_ticks_msec() - t0])


## Who can see who is the sim's, over this cell's map: the fight's sim, the one the ring and the
## street ask, is handed it too, and the street and the steel keep it for whose square is whose.
## Without it the sim knows of nothing in anybody's way, so it's said.
func _hand_sight_map() -> void:
	if _steel == null or _steel.sim == null:
		return
	var m := _the_sim_map()
	if m.spot.is_empty():
		push_warning("sight: no map of this cell, so the sim knows of nothing in anybody's way")
		return
	if not m.hand_to(_steel.sim):
		push_warning("sight: the sim doesn't stand on the squares the map gave it")
	_steel.map = m
	if _street != null:
		_street.map = m
	print("sight: the sim has the map, %d floors" % m.spot.size())


func _new_grid() -> WalkGrid:
	var grid := WalkGrid.new(get_world_3d().direct_space_state)
	grid.wet = _water_y + 0.05
	if _player != null:
		grid.skip = [_player.get_rid()]
	return grid


## The cell as the sim reads it. Baking it is most of a second for a street, so the map is kept
## beside the cell (licensed/scenes/<cell>.simmap) and only baked again when the cell file, the
## bounds or the bake itself has changed. --bake forces it.
func _the_sim_map() -> SimMap:
	if _sim_map != null:
		return _sim_map
	var t0 := Time.get_ticks_msec()
	var kept := _here.get_basename() + ".simmap"
	var key := "%d %s %s" % [SimMap.VERSION, FileAccess.get_md5(_here), _bounds]
	if not _args.has("bake"):
		_sim_map = SimMap.load(kept, key)
	if _sim_map != null:
		print("sim map: the kept one, %d floors, %d ms" % [_sim_map.spot.size(), Time.get_ticks_msec() - t0])
		return _sim_map
	var seeds: Array = []
	for called: String in _places:
		var pos: Array = _places[called]["pos"]
		seeds.append([called, Vector3(pos[0], pos[1], pos[2])])
	for p: Dictionary in _people:
		seeds.append([String(p["node"].name), (p["node"] as Node3D).global_position])
	_sim_map = SimMap.bake(_new_grid(), seeds, _bounds)
	if _sim_map.spot.is_empty():
		push_warning("sim map: found no floor under anybody or anywhere named; not keeping that")
	else:
		_sim_map.save(kept, key)
	print(_sim_map.report)
	return _sim_map


## --sim-map: write the cell out as the sim would read it, say what that cost, and lay the
## squares over the ground so the two can be checked against each other by eye. Green is floor,
## amber a ramp, blue a floor nobody can drop onto, red a floor given up to keep the sim honest.
func _show_sim_map() -> void:
	_the_sim_map()
	if _sim_map._grid == null:   # the kept one: say again what the bake said when it was made
		print(_sim_map.report)
	# and if the sim's here, put every step to its own rule
	var sim := SimBridge.open()
	if sim == null:
		print("sim: %s; nothing to check the map against" % SimBridge.why)
	elif _sim_map.spot.is_empty():
		pass
	elif not _sim_map.hand_to(sim):
		push_warning("sim: it doesn't stand on the squares the map gave it")
	else:
		var t0 := Time.get_ticks_msec()
		var wrong := _sim_map.disagreements(sim)
		print("sim: stands on all %d squares; %d steps put to its own rule, %d answered differently; %d ms" % [
			_sim_map.spot.size(), _sim_map.spot.size() * 8, wrong, Time.get_ticks_msec() - t0])
	var quad := PlaneMesh.new()
	quad.size = Vector2(0.78, 0.78)
	var mat := StandardMaterial3D.new()
	mat.shading_mode = BaseMaterial3D.SHADING_MODE_UNSHADED
	mat.vertex_color_use_as_albedo = true
	mat.transparency = BaseMaterial3D.TRANSPARENCY_ALPHA
	mat.cull_mode = BaseMaterial3D.CULL_DISABLED
	quad.material = mat
	var mm := MultiMesh.new()
	mm.transform_format = MultiMesh.TRANSFORM_3D
	mm.use_colors = true
	mm.mesh = quad
	mm.instance_count = _sim_map.stand.size() + _sim_map.lost.size()
	var i := 0
	for c: Vector3i in _sim_map.stand:
		var tint := Color(0.35, 0.95, 0.5, 0.42)
		if _sim_map.ramp.has(c):
			tint = Color(1.0, 0.72, 0.15, 0.7)
		elif _sim_map.lid.has(Vector3i(c.x, c.y, c.z + 1)):
			tint = Color(0.3, 0.6, 1.0, 0.55)
		mm.set_instance_transform(i, Transform3D(Basis(), _sim_map.where(c) + Vector3(0, 0.06, 0)))
		mm.set_instance_color(i, tint)
		i += 1
	for c: Vector3i in _sim_map.lost:
		mm.set_instance_transform(i, Transform3D(Basis(), _sim_map.lost[c] + Vector3(0, 0.06, 0)))
		mm.set_instance_color(i, Color(1.0, 0.2, 0.15, 0.7))
		i += 1
	var shown := MultiMeshInstance3D.new()
	shown.multimesh = mm
	shown.cast_shadow = GeometryInstance3D.SHADOW_CASTING_SETTING_OFF
	add_child(shown)


func _rest(p: Dictionary) -> void:
	var ap: AnimationPlayer = p["ap"]
	if ap != null and ap.current_animation != p["clip"] and ap.has_animation(p["clip"]):
		ap.play(p["clip"], 0.3)
		ap.speed_scale = 1.0


func _walk(delta: float) -> void:
	for w: Dictionary in _walkers:
		var i: int = w["i"]
		var p: Dictionary = _people[i]
		var who: Node3D = p["node"]
		var tags: Dictionary = p["tags"]
		if _street != null and _street.has(i):   # giving you room, or coming over about a blade: the beat waits
			continue
		if _steel != null and _steel.busy(i):   # in a fight, on the floor, running from one
			continue
		w["t"] += delta
		# they stop for you: spoken to, looked at from talking distance, or stood in their road
		var held: bool = _with == i or _focus == i or (_script_at == i and (
			tags.get("who", "") == _script_who or String(tags.get("call", "")).to_snake_case() == _script_who))
		if w["wait"] > 0.0:
			if not held:
				w["wait"] -= delta
			if w["leg"] == 0 and _with != i:   # at home they stand the way they were stood
				who.rotation.y = lerp_angle(who.rotation.y, p["yaw"], minf(1.0, delta * 3.0))
			continue
		if not held and _player != null:
			var to_me := _player.global_position - who.global_position
			to_me.y = 0.0
			held = to_me.length() < 1.0 and to_me.dot(Vector3(sin(who.rotation.y), 0, cos(who.rotation.y))) > 0.2
		if held:
			_rest(p)
			continue
		var line: PackedVector3Array = w["legs"][w["leg"]]
		var run: PackedFloat32Array = w["lens"][w["leg"]]
		w["along"] += w["speed"] * delta
		if w["along"] >= run[run.size() - 1]:
			who.global_position = line[line.size() - 1]
			w["leg"] = (w["leg"] + 1) % (w["legs"] as Array).size()
			w["along"] = 0.0
			w["seg"] = 0
			w["wait"] = w["waits"][w["leg"]]
			_rest(p)
			if _args.has("walk-log"):
				print("walk: %s at stop %d (%.1f, %.1f, %.1f) after %.1f s" % [who.name, w["leg"],
					who.global_position.x, who.global_position.y, who.global_position.z, w["t"]])
			continue
		var s: int = w["seg"]
		while run[s + 1] < w["along"]:
			s += 1
		w["seg"] = s
		var dir := line[s + 1] - line[s]
		who.global_position = line[s].lerp(line[s + 1], (w["along"] - run[s]) / maxf(run[s + 1] - run[s], 0.0001))
		if Vector2(dir.x, dir.z).length() > 0.001:
			who.rotation.y = lerp_angle(who.rotation.y, atan2(dir.x, dir.z), minf(1.0, delta * 7.0))
		w["stride"] = float(w.get("stride", 0.0)) + float(w["speed"]) * delta
		if float(w["stride"]) >= 0.8:
			w["stride"] = 0.0
			if _camera != null and who.global_position.distance_squared_to(_camera.global_position) < 22.0 * 22.0:
				Sound.play_at(_step_on(who.global_position), who.global_position, 0.5)
		var ap: AnimationPlayer = p["ap"]
		if ap != null and ap.current_animation != "walk" and ap.has_animation("walk"):
			ap.play("walk", 0.25)
			ap.speed_scale = float(w["speed"]) / 1.35


# ---------------------------------------------------------------- talk
## A ray that never lands on the player. The drive casts these to find where to stand them next,
## and stood near enough to that place already, a plain ray down finds the top of their own head.
func _ray(from: Vector3, to: Vector3, mask: int) -> Dictionary:
	var q := PhysicsRayQueryParameters3D.create(from, to, mask)
	q.exclude = [_player.get_rid()]
	return get_world_3d().direct_space_state.intersect_ray(q)


## For when the no-hands drive stands somewhere and the look lands on the wrong thing: what it landed on.
func _in_the_way() -> String:
	var from := _camera.global_position
	var q := PhysicsRayQueryParameters3D.create(from, from - _camera.global_transform.basis.z * 3.2, 7)
	q.exclude = [_player.get_rid()]
	var hit := get_world_3d().direct_space_state.intersect_ray(q)
	if hit.is_empty():
		return "looking at nothing from %s" % from
	return "looking at %s at %s from %s" % [hit["collider"].get_meta_list(), hit["position"], from]


## Who is in front of the player and near enough to speak to. Sets the prompt.
func _find_focus() -> void:
	var from := _camera.global_position
	var q := PhysicsRayQueryParameters3D.create(from, from - _camera.global_transform.basis.z * 3.2, 7)
	q.exclude = [_player.get_rid()]
	var hit := get_world_3d().direct_space_state.intersect_ray(q)
	var found := -1
	var door := -1
	var clue := -1
	var stash := -1
	var bed := -1
	var shut := ""
	if not hit.is_empty() and hit["collider"].has_meta("clue"):
		clue = hit["collider"].get_meta("clue")
		for i in _doors.size():   # what you read here may since have turned into a way through
			if _doors[i]["open"] and String(_doors[i].get("over", "")) == String(_clues[clue]["name"]):
				door = i
				clue = -1
				break
	elif not hit.is_empty() and hit["collider"].has_meta("stash"):
		stash = hit["collider"].get_meta("stash")
	elif not hit.is_empty() and hit["collider"].has_meta("bed"):
		bed = hit["collider"].get_meta("bed")
	elif not hit.is_empty() and hit["collider"].has_meta("person"):
		var i: int = hit["collider"].get_meta("person")
		if _people[i]["tags"].has("job"):
			found = i
	elif not hit.is_empty() and hit["collider"].has_meta("door"):
		door = hit["collider"].get_meta("door")
		if not _doors[door]["open"]:
			# a door that waits on somebody says so only while he's still there to wait on
			var waits := String(_doors[door].get("needs", ""))
			if waits.is_empty() or _steel == null or not _steel.is_settled(waits):
				shut = String(_doors[door].get("shut", ""))
			door = -1
	if _ending != null:   # the case is ending where you stand: no door takes you out from under it
		door = -1
		shut = ""
	if _trade == null:
		stash = -1   # nothing to put it in
	if _steel == null:
		bed = -1     # nothing to mend
	var arm := -1
	var body := -1
	if found < 0 and door < 0 and clue < 0 and stash < 0 and bed < 0 and shut.is_empty() and _steel != null:
		arm = _steel.near()
		if arm < 0 and _trade != null:
			body = _steel.body_near()
	# with him in front of you and the ember in your hand, the use key is the ember's
	var ember := _steel != null and not _steel.ember_on().is_empty()
	# a hook's E (game/hooks.gd): one that goes first is asked before all of that, the rest only
	# when there's nothing else here
	var at := {"hit": hit, "collider": hit.get("collider"), "player": _player, "camera": _camera,
			"crouched": _crouched, "people": _people, "cell": _here, "scene": self}
	var offer := Hooks.offer(at, true)
	var stand := -1
	if found < 0 and door < 0 and clue < 0 and stash < 0 and bed < 0 and shut.is_empty() and arm < 0 and body < 0 \
			and not ember and offer.is_empty():
		stand = _stand_near()
		if stand < 0:
			offer = Hooks.offer(at, false)
	_offer = offer[0] if not offer.is_empty() else null
	_offer_at = at
	var offered: String = offer[1] if not offer.is_empty() else ""
	var lifting := found >= 0 and _can_lift(found)
	var fired := found != _focus or door != _door or clue != _clue or shut != _shut or arm != _arm \
			or ember != _ember or stash != _stash or body != _body or bed != _bed or lifting != _lifting \
			or offered != _offer_said
	if fired:
		_offer_said = offered
		_lifting = lifting
		_focus = found
		_door = door
		_clue = clue
		_shut = shut
		_arm = arm
		_ember = ember
		_stash = stash
		_body = body
		_bed = bed
		if not offered.is_empty():
			_panel.prompt("E    %s" % offered)
		elif ember:
			_panel.prompt("E    Open the ember")
		elif arm >= 0:
			_panel.prompt("E    %s" % _steel.name_of(arm))
		elif body >= 0:
			_panel.prompt("E    Search %s" % _called(String(_steel.foes[body]["call"])))
		elif stash >= 0:
			var lock := _search.lock_word(_search.stash(_cell_key(), _stashes[stash])) if _search != null else ""
			_panel.prompt("E    %s%s" % [_stashes[stash]["label"], "  --  " + lock if not lock.is_empty() else ""])
		elif bed >= 0:
			_panel.prompt("E    %s" % _beds[bed]["label"])
		elif found >= 0 and lifting:
			_panel.prompt("E    Lift  --  %s" % _talk.name_of(_people[found]["tags"]))
		elif found >= 0:
			_panel.prompt("E    %s" % _talk.name_of(_people[found]["tags"]))
		elif clue >= 0:
			var verb := Eviction.here.verb() if String(_clues[clue].get("act", "")) == Eviction.DOOR and Eviction.here != null else ""
			_panel.prompt("E    %s%s" % [verb + "  --  " if not verb.is_empty() else "", _clues[clue]["label"]])
		else:
			_panel.prompt(shut if door < 0 else ("%s" if _doors[door].get("walk", false) else "E    %s") % _doors[door].get("label", "Door"))
	# a boat's or a cart's stand, when there's nothing else in front of you
	if stand != _stand or (fired and stand >= 0):
		_stand = stand
		if stand >= 0:
			_panel.prompt("E    %s" % Passage.hire(String(_passage.stages[stand]["mode"])))
		elif not fired:
			_panel.prompt("")


## Down on your haunches with somebody's coat in reach (two tiles, the room's kReachQ8): a hand
## in it instead of a word. Not a foe, not somebody you're already talking to, and not with
## somebody up and after you.
func _can_lift(i: int) -> bool:
	if not _crouched or _street == null or _search == null or _trade == null or _steel == null or _steel.down:
		return false
	if not _steel.foe_of(i).is_empty() or _steel.standing() > 0:
		return false
	var who: Node3D = _people[i]["node"]
	var d := Vector2(who.global_position.x - _player.global_position.x, who.global_position.z - _player.global_position.z)
	return d.length() <= LIFT_REACH


func _lift(i: int) -> void:
	var tags: Dictionary = _people[i]["tags"]
	var key := _search.pocket(_cell_key(), tags)
	var mark := Ward.key_of(_cell_key(), tags)
	if _ward != null and not _ward.body(mark).is_empty():
		_search.holds[key]["coin"] = int(_ward.body(mark)["coin"])   # what's in it is what the street says
	var r := _street.lift(i, _search, key, _trade)
	if Contraband.here != null: Contraband.here.lifted(tags, r)   # caught: their guild has it against you
	if _ward != null and int(r["coin"]) > 0:
		_ward.take(mark, int(r["coin"]))
	if not String(r["line"]).is_empty():
		_steel.say(String(r["line"]), 3.2, String(r.get("name", "")))
	if int(r["coin"]) > 0 or not String(r["item"]).is_empty():
		Sound.play("ClothRustle", 0.5)
	_focus = -1   # the prompt's asked again next look, for what's left in there


func _speak_to(i: int) -> void:
	_with = i
	_focus = -1
	var p: Dictionary = _people[i]
	var who: Node3D = p["node"]
	var head := who.global_position + Vector3(0, 1.56 * float(p["scale"]), 0)
	var to := head - _camera.global_position
	var tw := create_tween().set_parallel().set_trans(Tween.TRANS_SINE).set_ease(Tween.EASE_OUT)
	tw.tween_property(self, "_yaw", _yaw + angle_difference(_yaw, atan2(-to.x, -to.z)), 0.45)
	# look a little under their chin, so the face sits in the top third and the words sit under it
	tw.tween_property(self, "_pitch", atan2(to.y, Vector2(to.x, to.z).length()) - 0.27, 0.45)
	tw.tween_property(_camera, "fov", 52.0, 0.6)
	# they turn to you as well; people face +z, so that's the way to point them
	var back := _camera.global_position - who.global_position
	tw.tween_property(who, "rotation:y", who.rotation.y + angle_difference(who.rotation.y, atan2(back.x, back.z)), 0.5)
	_panel.begin(p["tags"])


func _on_talk_closed() -> void:
	if _reading >= 0:
		_reading = -1
		create_tween().set_trans(Tween.TRANS_SINE).tween_property(_camera, "fov", 78.0, 0.4)
		return
	if _with < 0:
		return
	var p: Dictionary = _people[_with]
	var who: Node3D = p["node"]
	_with = -1
	var tw := create_tween().set_parallel().set_trans(Tween.TRANS_SINE).set_ease(Tween.EASE_IN_OUT)
	tw.tween_property(_camera, "fov", 78.0, 0.4)
	if (p["beat"] as Array).is_empty():
		tw.tween_property(who, "rotation:y", who.rotation.y + angle_difference(who.rotation.y, p["yaw"]), 1.2).set_delay(1.5)


## --talk: stand the player in front of somebody, open the conversation and ask each topic in turn,
## then move on to the next person. With --snap=dir the last frame of each conversation is saved and
## the run quits at the end; without it a hand takes over. The same panel and lines a hand gets.
func _run_script(delta: float) -> void:
	if _script.is_empty():   # the page ticks this while the world's stopped, played by hand or not
		return
	_script_t += delta
	if _script_busy or _script_walk or _script_t < 1.3:
		return
	_script_t = 0.0
	var step: String = _script[0]
	# menu[:row,row=value,back,...] works the page on show a row a tick; bare, it's Esc. Not till
	# whoever the last leg left you talking to has been walked away from, further down
	if step == "@menu" and (_titled or _front.open or not (_with >= 0 or _reading >= 0 or _page.open)):
		var item := ""
		if _script.size() > 1 and not String(_script[1]).begins_with("@"):
			item = _script[1]
		if not _front.open:
			if _pause() and item.is_empty():
				_script.remove_at(0)
			return
		if item.is_empty():
			_script.remove_at(0)
			return
		_script.remove_at(1)
		if _script.size() == 1 or String(_script[1]).begins_with("@"):
			_script.remove_at(0)   # that was the last of them, and the row may take the whole cell with it
		var kv := item.split("=", true, 1)
		if kv.size() == 2:
			if not _front.set_row(kv[0], kv[1]):
				print("menu: no setting %s to %s on %s" % [kv[0], kv[1], _front.page()])
			else:
				print("menu: %s is %s" % [kv[0], kv[1]])
			return
		if item != "back" and not _front.point(item):
			print("menu: %s has no row called %s" % [_front.page(), item])
			return
		if _args.has("snap"):
			_script_busy = true
			_snaps += 1
			await _snap("menu-%02d-%s" % [_snaps, item])
			_script_busy = false
		print("menu: %s on %s" % [item, _front.page()])
		if item == "back":
			_front.back()
		else:
			_front.press()
		return
	# ring[:face] is R: the ring's page, and with a face named (dockhand, watchman, priest,
	# shopkeeper, own) that row taken. Bare, the page is looked at and put away
	if step == "@ring" and not (_with >= 0 or _reading >= 0 or _page.open):
		var face := ""
		if _script.size() > 1 and not String(_script[1]).begins_with("@"):
			face = _script[1]
		if not _front.open:
			if not _turn_ring():
				print("ring: there's no ring on your hand to turn")
				_script = _script.slice(1 if face.is_empty() else 2)
			return
		_script = _script.slice(1 if face.is_empty() else 2)
		if not face.is_empty() and not _front.point("face." + face):
			print("ring: it has no face called %s" % face)
			face = ""
		if _args.has("snap"):
			_script_busy = true
			await _snap("ring-%s" % (face if not face.is_empty() else "page"))
			_script_busy = false
		if face.is_empty():
			_front.back()
		else:
			_front.press()
			var heard: Array = _ring.heard(_ring.up)
			print("ring: %s; the Watch has %d on that name%s" % [_ring.name_of(_ring.up) if _ring.up != 0 else "your own face",
					int(heard[0]), ", and paper out" if heard[1] else ""])
		return
	if _front != null and _front.open and _front.playing:   # any other leg wants the world moving
		_resume()
	if _titled:   # nothing else has anybody to do it
		if step != "@":
			print("menu: only menu legs till somebody's ashore, and this is %s" % step)
		get_tree().quit()
		return
	if not step.begins_with("@"):
		_script.remove_at(0)
		if _page.open:
			if not _page.turn_to(step):
				print("talk: %s is not in the casebook" % step)
		elif _talk.known.has(step) or _talk._provided.has(step) or step == Talk.LESSON or step == Talk.TRADE \
				or step == Standing.JOIN or step == Standing.RISE:
			_panel.ask(step)
		else:
			print("talk: %s is not on the list yet" % step)
		return
	if _with >= 0 or _reading >= 0 or _page.open:   # done with this one
		if _args.has("snap"):
			_script_busy = true
			await _snap(_script_who)
			_script_busy = false
		elif _script.size() == 1:
			_script.clear()   # the last conversation stays open for whoever is at the keys
			return
		if _page.open:
			_page.shut()
		else:
			_panel.end()
		return
	var want := step.substr(1)
	if want == "book":   # a leg called book opens the casebook; what follows are leads to turn to
		_script.remove_at(0)
		_script_who = "book"
		_panel.prompt("")
		_page.show_page()
		return
	if want == "fight":  # fight[:hard][,guard][,cast][,shots] goes at whoever's after you till they're down or you are
		var how: Array = []
		while _script.size() > 1 + how.size() and not String(_script[1 + how.size()]).begins_with("@"):
			how.append(_script[1 + how.size()])
		if _steel == null or _steel.foes.is_empty():
			print("fight: nobody in this cell to fight%s" % ("" if _steel != null else " (%s)" % SimBridge.why))
			_script = _script.slice(1 + how.size())
			return
		if not _script_who.begins_with("fight"):
			_script_who = "fight0"
			_fight_timed = not how.has("shots")   # saving a frame is a hitch of its own
			_drive_ms.clear()
			_drive_why.clear()
			_steel.auto = {"hard": how.has("hard"), "guard": how.has("guard"), "one": how.has("one"),
					"still": how.has("still"), "cast": how.has("cast"), "ember": how.has("ember"),
					"soon": how.has("soon")}
			return
		if not _steel.auto.is_empty() and not _steel.down:
			if how.has("shots") and _args.has("snap"):   # a frame every time the drive looks up
				var n := int(_script_who.substr(5)) + 1
				_script_who = "fight%d" % n
				_script_busy = true
				await _snap("fight-%02d" % n)
				_script_busy = false
			return
		_script = _script.slice(1 + how.size())
		_script_who = ""
		print("fight: over at step %d with %d of %d health and %d of %d wind, %d still up" % [_steel.tick,
				_steel.hp, _steel.hp_max, _steel.wind[0], _steel.wind[1], _steel.standing()])
		if _fight_timed:
			_fight_timed = false
			_drive_report("fight", 0)
		if _args.has("snap") and not _steel.down:
			_script_busy = true
			await _snap("fight-over")
			_script_busy = false
		return
	if want == "cast":   # cast[:crafting] presses C; with a crafting's id it turns to that one first
		var which: Array = []
		while _script.size() > 1 + which.size() and not String(_script[1 + which.size()]).begins_with("@"):
			which.append(_script[1 + which.size()])
		_script = _script.slice(1 + which.size())
		if _steel == null:
			print("cast: the sim isn't built (%s)" % SimBridge.why)
			return
		if not which.is_empty():
			if _steel.craft.known.has(which[0]):
				_steel.craft.held = which[0]
			else:
				print("cast: %s isn't one you've been taught" % which[0])
		_script_who = ""
		_steel.said = ""
		_cast_once = true   # the next step sees C go down, the one after sees it come up
		_script_busy = true
		await get_tree().create_timer(1.1).timeout
		var m := _steel.craft.points()
		print("cast: %s -- %s; %d of %d on the link meter" % [
				_steel.craft.held if not _steel.craft.held.is_empty() else "nothing in hand",
				_steel.said, m.x, m.y])
		if _args.has("snap"):
			await _snap("cast-%s" % (_steel.craft.held if not _steel.craft.held.is_empty() else "nothing"))
		_script_busy = false
		return
	if want == "rate":   # rate:name starts keeping the frame times, a bare rate says how they held up
		var called: Array = []
		while _script.size() > 1 + called.size() and not String(_script[1 + called.size()]).begins_with("@"):
			called.append(_script[1 + called.size()])
		_script = _script.slice(1 + called.size())
		if called.is_empty():
			_fight_timed = false
			_drive_report(_rate_name if not _rate_name.is_empty() else "rate", 0)
			_rate_name = ""
		else:
			_rate_name = String(called[0])
			_fight_timed = true
			_drive_ms.clear()
			_drive_why.clear()
		return
	if want == "take":   # take picks up the nearest thing somebody dropped, if it's in reach
		if _steel == null or _steel.lying.is_empty():
			print("take: nothing lying here")
			_script.remove_at(0)
			return
		if _script_who != "take":
			var nearest: Dictionary = _steel.lying[0]
			for thing: Dictionary in _steel.lying:
				if (thing["node"] as Node3D).global_position.distance_to(_player.global_position) \
						< (nearest["node"] as Node3D).global_position.distance_to(_player.global_position):
					nearest = thing
			# walk up to it the way a hand would have to: a pace short of it, on whatever's under there
			var thing_at := (nearest["node"] as Node3D).global_position
			var back := _player.global_position - thing_at
			back.y = 0.0
			if back.length() > 1.1:
				var stand := thing_at + back.normalized() * 1.0
				var down := _ray(stand + Vector3(0, 0.8, 0), stand - Vector3(0, 3.0, 0), 1)
				if not down.is_empty():
					_player.global_position = (down["position"] as Vector3) + Vector3(0, 0.05, 0)
					_player.velocity = Vector3.ZERO
			var to: Vector3 = thing_at - (_player.global_position + Vector3(0, 1.6, 0))
			_yaw = atan2(-to.x, -to.z)
			_pitch = atan2(to.y, Vector2(to.x, to.z).length())
			_script_who = "take"
			return
		_script.remove_at(0)
		_script_who = ""
		var k := _steel.near()
		if k < 0:
			print("take: it's out of reach")
			return
		_steel.take(k)
		if _args.has("snap"):
			_script_busy = true
			await _snap("took")
			_script_busy = false
		return
	if want == "page":   # page:grimoire, page:journal[,tab], page:bench or page:work puts that page up, saves how it looks, shuts it
		var how: Array = []
		while _script.size() > 1 + how.size() and not String(_script[1 + how.size()]).begins_with("@"):
			how.append(String(_script[1 + how.size()]))
		_script = _script.slice(1 + how.size())
		_script_who = ""
		var which: String = how[0] if not how.is_empty() else ""
		var forge: Forge = null
		var journal: JournalPanel = null
		var work: Work = null
		for c in get_children():
			if c is Forge:
				forge = c
			elif c is Work:
				work = c
			elif c is JournalPanel:
				journal = c
		var shut := Callable()
		if which == "grimoire" and forge != null:
			forge.open_grimoire()
			shut = forge._book.end
		elif which == "bench" and forge != null:
			var priest := {}
			for p: Dictionary in _people:
				if (p["tags"] as Dictionary).get("teaches", false):
					priest = p["tags"]
			var got := forge.open_bench(priest)
			print("page: the bench -- %s" % got["text"])
			if not got["ok"]:
				return
			shut = func() -> void:
				forge.close()
				forge._bench_page.end()
		elif which == "work" and work != null:
			work.open_page()
			shut = work._panel.end
		elif which == "journal" and journal != null:
			journal.show_page()
			var tab := Journal.FILTERS.map(func(f: String) -> String: return f.to_lower()).find(String(how[1]).to_lower() if how.size() > 1 else "all")
			journal._set_filter(maxi(tab, 0))
			shut = journal.shut
		else:
			print("page: no page called %s here" % which)
			return
		_panel.prompt("")
		_script_busy = true
		await get_tree().create_timer(0.6, true).timeout   # the page fades up, and the world's stopped under it
		if _args.has("snap"):
			await _snap("page-" + "-".join(how))
		shut.call()
		_script_busy = false
		return
	if want == "stand":  # stand:place[,yaw,pitch] puts you at that place, looking that way
		var how: Array = []
		while _script.size() > 1 + how.size() and not String(_script[1 + how.size()]).begins_with("@"):
			how.append(_script[1 + how.size()])
		_script = _script.slice(1 + how.size())
		if how.is_empty() or not _places.has(how[0]):
			print("stand: this cell has no place called %s" % ("" if how.is_empty() else how[0]))
			return
		_player.global_position = _place_at(_places[how[0]]) + Vector3(0, 0.05, 0)
		_player.velocity = Vector3.ZERO
		if how.size() > 1:
			_yaw = deg_to_rad(float(how[1]))
		if how.size() > 2:
			_pitch = deg_to_rad(float(how[2]))
		return
	if want == "ending":   # ending[:continue|new] reads the cards and the credits through, a frame each, and picks
		if _ending == null or not _ending.settled():
			_script_at += 1 if _script_who == "ending" else 0
			if _script_who != "ending":
				_script_who = "ending"
				_script_at = 0
			elif _script_at > 12:
				print("talk: waited on the ending and it never came up")
				get_tree().quit(2)
			return
		_script_at = 0
		var pick: String = _script[1] if _script.size() > 1 and not String(_script[1]).begins_with("@") else "continue"
		if _ending.choosing():
			_ending.pick(pick)
		print("ending: %s" % _ending.showing())
		if _args.has("snap"):
			_script_busy = true
			await _snap("ending-%02d" % _script_n)
			_script_busy = false
		_script_n += 1
		if _ending.choosing():
			_script = _script.slice(2 if _script.size() > 1 and not String(_script[1]).begins_with("@") else 1)
			_script_who = ""
		_ending.press()
		return
	if want == "walk":   # walk:place goes there on foot, straight at it, and what's next waits till you're there
		_script.remove_at(0)
		var where := ""
		if not _script.is_empty() and not String(_script[0]).begins_with("@"):
			where = String(_script[0])
			_script.remove_at(0)
		if not _places.has(where):
			print("walk: this cell has no place called %s" % where)
			return
		_drive = [where]
		_leg_t = 0.0
		_script_walk = true
		return
	if want == "guard":   # guard:seconds holds your guard up that long, the way the right button does, and moves on
		_script.remove_at(0)
		_guard_t = 1.0
		if not _script.is_empty() and not String(_script[0]).begins_with("@"):
			_guard_t = float(_script[0])
			_script.remove_at(0)
		return
	if want == "hours":   # hours:n waits that many hours off the wait page, where the wait page would let you
		var n := 1
		_script.remove_at(0)
		if not _script.is_empty() and not String(_script[0]).begins_with("@"):
			n = int(_script[0])
			_script.remove_at(0)
		var no := _why_no_wait()
		if not no.is_empty():
			print("talk: can't wait here (%s)" % no)
			get_tree().quit(2)
			return
		_pass_hours(n, false)
		print("hours: waited %d, and it's %02d:%02d" % [n, int(_hour), int(fposmod(_hour, 1.0) * 60.0)])
		return
	if want == "punch":   # punch:who throws the first one at somebody stood about, and keeps on till they're on the boards
		var called := String(_script[1]) if _script.size() > 1 else ""
		var k := -1
		for i in _people.size():
			var tags: Dictionary = _people[i]["tags"]
			var node: Node3D = _people[i]["node"]
			if is_instance_valid(node) and node.is_visible_in_tree() \
					and called in [String(tags.get("who", "")), String(tags.get("call", "")).to_lower()]:
				k = i
		if k < 0 or _steel == null:
			print("talk: nobody here to punch called %s (it's %02d:%02d)" % [called, int(maxf(_hour, 0.0)), int(fposmod(maxf(_hour, 0.0), 1.0) * 60.0)])
			get_tree().quit(2)
			return
		var him: Node3D = _people[k]["node"]
		_script_mark = him
		var rec := {}
		for f: Dictionary in _steel.foes:
			if f.get("node") == him:
				rec = f
		if _script_who == "":
			if not _stand_in_reach(him):
				print("talk: nowhere to stand in reach of %s" % called)
				get_tree().quit(2)
				return
			_script_who = "punch"
			_script_tries = 0
			_script_punch = true
			return
		_script_tries += 1
		if not rec.is_empty() and rec["dead"]:
			# hands don't kill till the fight's turned, and it turns when somebody who means harm is bloodied
			_script_punch = false
			_steel.auto = {}
			print("talk: went to put %s on the boards and killed them: the fight had turned lethal (%d swings thrown)" % [called, _steel.swings])
			get_tree().quit(2)
			return
		if not rec.is_empty() and int(rec.get("floored", 0)) > 0:
			_script_punch = false
			_steel.auto = {}
			_script = _script.slice(2)
			_script_who = ""
			print("punch: %s is on the boards at step %d, you've %d of %d health" % [called, _steel.tick, _steel.hp, _steel.hp_max])
			if _args.has("snap"):
				_script_busy = true
				await _snap("punch-" + called)
				_script_busy = false
			return
		if _steel.down or _script_tries > 70:
			_script_punch = false
			_steel.auto = {}
			print("talk: went for %s and %s (%d swings thrown; %s; you're %.1f m off them)" % [called,
					"was put down" if _steel.down else "never got them down", _steel.swings,
					"never touched them" if rec.is_empty() else "they've %d of %d left" % [int(rec["hp"]), int(rec["hp_max"])],
					_player.global_position.distance_to(him.global_position)])
			get_tree().quit(2)
			return
		if rec.is_empty() or (not rec["awake"] and int(rec.get("away", 0)) == 0):
			# sat where they sit, not hit yet or broke and came back to it: stood in front of them
			# with the left button going, since there's a settle and a table the fight's feet won't go round
			_steel.auto = {}
			if not _script_punch or _player.global_position.distance_to(him.global_position) > _steel.reach:
				_script_punch = _stand_in_reach(him)
			var look := him.global_position + Vector3(0, 1.2, 0) - _camera.global_position
			_yaw = atan2(-look.x, -look.z)
			_pitch = atan2(look.y, Vector2(look.x, look.z).length())
		else:   # up and in it, or running: the fight's own hands and feet, for him and nobody else
			_script_punch = false
			if _steel.auto.is_empty():
				_steel.auto = {"only": him}
		return
	if want == "hook":   # hook presses E on whatever a hook's put on the prompt (Take him up, say)
		if _offer != null and Hooks.interact(_offer, _offer_at):
			_script.remove_at(0)
			_script_who = ""
			print("hook: took it")
			if _args.has("snap"):
				_script_busy = true
				await _snap("hook")
				_script_busy = false
			return
		_script_tries = _script_tries + 1 if _script_who == "hook" else 0
		_script_who = "hook"
		if _script_tries > 20:
			print("talk: no hook ever put anything on the prompt (%s)" % _in_the_way())
			get_tree().quit(2)
		return
	if want == "wait":   # wait:seconds stands there and lets what's happening happen
		var long := 1.0
		_script.remove_at(0)
		if not _script.is_empty() and not String(_script[0]).begins_with("@"):
			long = float(_script[0])
			_script.remove_at(0)
		_script_busy = true
		await get_tree().create_timer(long).timeout
		_script_busy = false
		return
	if want == "see":    # see:name[,yaw,pitch] saves what's in front of you; with a yaw it turns first
		var turn: Array = []
		while _script.size() > 1 + turn.size() and not String(_script[1 + turn.size()]).begins_with("@"):
			turn.append(_script[1 + turn.size()])
		if turn.size() > 1 and _script_who != "see":
			_yaw = deg_to_rad(float(turn[1]))
			_pitch = deg_to_rad(float(turn[2])) if turn.size() > 2 else 0.0
			_script_who = "see"
			return
		_script = _script.slice(1 + turn.size())
		_script_who = ""
		if _args.has("snap"):
			_script_busy = true
			await _snap(turn[0] if not turn.is_empty() else "see")
			_script_busy = false
		return
	if want == "read":   # read:body walks up to that thing, looks at it, and saves what the box says
		var called: String = _script[1] if _script.size() > 1 else ""
		for i in _clues.size():
			if _clues[i]["name"] != called:
				continue
			var body: Node3D = _clues[i]["node"]
			if _script_who != "read":
				var out := body.global_transform.basis.z.normalized()
				# a tall thing is read from further back, so the frame has all of it (or the cell says how far)
				var stand := body.global_position + out * (float(_clues[i]["size"][2]) * 0.5
						+ float(_clues[i].get("back", clampf(float(_clues[i]["size"][1]) * 0.8, 1.25, 2.4))))
				var down := _ray(stand + Vector3(0, 0.8, 0), stand - Vector3(0, 3.0, 0), 1)
				_player.global_position = (down["position"] if not down.is_empty() else stand) + Vector3(0, 0.05, 0)
				_player.velocity = Vector3.ZERO
				var to := body.global_position - (_player.global_position + Vector3(0, 1.6, 0))
				_yaw = atan2(-to.x, -to.z)
				_pitch = atan2(to.y, Vector2(to.x, to.z).length())
				_script_who = "read"
			elif _clue == i:
				_script = _script.slice(2)
				_script_who = "read-" + called
				if _args.has("snap"):
					_script_busy = true
					await _snap("at-" + called)
					_script_busy = false
				_look_at(i)
			else:
				print("talk: standing at the %s and the prompt never came up (%s)" % [called, _in_the_way()])
				get_tree().quit(2)
			return
		print("talk: nothing here to read called ", called)
		get_tree().quit(2)
		return
	if want == "stash":   # stash:till walks up to that box, opens it, saves the page, takes the lot and shuts it
		var called: String = _script[1] if _script.size() > 1 else ""
		for i in _stashes.size():
			if String(_stashes[i].get("name", "")) != called:
				continue
			var body: Node3D = _stashes[i]["node"]
			if _script_who != "stash":
				# a box sits against a wall or behind a counter: the first side with floor under it and a clear look
				var at := body.global_position
				var stood := false
				for reach: float in [1.1, 0.8, 1.5]:
					for turn in 8:
						var stand := at + Vector3(sin(turn * PI / 4.0), 0, cos(turn * PI / 4.0)) * reach
						var down := _ray(stand + Vector3(0, 0.8, 0), stand - Vector3(0, 3.0, 0), 1)
						if down.is_empty() or absf(float(down["position"].y) - (at.y - 0.3)) > 0.9:
							continue
						var eye: Vector3 = down["position"] + Vector3(0, 1.6, 0)
						var sight := _ray(eye, at, 7)
						if sight.is_empty() or sight["collider"] != body:
							continue
						_player.global_position = (down["position"] as Vector3) + Vector3(0, 0.05, 0)
						_player.velocity = Vector3.ZERO
						var to := at - eye
						_yaw = atan2(-to.x, -to.z)
						_pitch = atan2(to.y, Vector2(to.x, to.z).length())
						stood = true
						break
					if stood:
						break
				if not stood:
					print("talk: nowhere to stand with a clear look at the %s" % called)
					get_tree().quit(2)
					return
				_script_who = "stash"
				_script_tries = 0
			elif _stash == i:
				_script = _script.slice(2)
				_script_who = ""
				_script_busy = true
				if _args.has("snap"):
					await _snap("at-" + called)
				if not _open_search():
					print("stash: %s wouldn't open just now" % called)
				elif _picking.open:   # locked, and no hands here to pick it: say so, save the frame, leave it
					print("stash: %s is locked (%s)" % [called, _search.lock_word(_search.stash(_cell_key(), _stashes[i]))])
					if _args.has("snap"):
						await _snap("stash-" + called)
					_picking.end()
				else:
					if _args.has("snap"):
						await _snap("stash-" + called)
					var got: Dictionary = _search.take_all(_looting.key, _trade)
					print("stash: %s -- %s" % [called, got.get("line", "")])
					_looting.end()
				_script_busy = false
			elif _script_tries < 30:
				# the bed or the wall has shouldered you a hand's width off where you were stood, and a
				# small box is easy to look past: aim again from where the eye really is
				_script_tries += 1
				var look := body.global_position - _camera.global_position
				_yaw = atan2(-look.x, -look.z)
				_pitch = atan2(look.y, Vector2(look.x, look.z).length())
			else:
				print("talk: standing at the %s and the prompt never came up (%s)" % [called, _in_the_way()])
				get_tree().quit(2)
			return
		print("talk: no stash here called ", called)
		get_tree().quit(2)
		return
	if want == "door":   # door:weighhouse walks up to that door and goes through it
		var called: String = _script[1] if _script.size() > 1 else ""
		for i in _doors.size():
			if _doors[i]["name"] != called:
				continue
			var body: Node3D = _doors[i]["node"]
			if _script_who != "door":
				var out := body.global_transform.basis.z.normalized()
				var stand := body.global_position + out * 2.6
				var down := _ray(stand + Vector3(0, 0.6, 0), stand - Vector3(0, 3.0, 0), 1)
				_player.global_position = (down["position"] if not down.is_empty() else stand) + Vector3(0, 0.05, 0)
				_player.velocity = Vector3.ZERO
				_yaw = atan2(out.x, out.z)
				_pitch = 0.12
				_script_who = "door"
			elif _door == i:
				_script = _script.slice(2)
				_script_who = ""
				if _args.has("snap"):
					_script_busy = true
					await _snap("door-" + called)
					_script_busy = false
				_go_through(i)
			elif not _doors[i]["open"] and _shut != "":
				_script = _script.slice(2)   # it isn't opening yet: say what it says, save the frame, carry on
				_script_who = ""
				print("door: %s stays shut: %s" % [called, _shut])
				if _args.has("snap"):
					_script_busy = true
					await _snap("door-" + called)
					_script_busy = false
			else:
				print("talk: standing at the %s door and the prompt never came up" % called)
				get_tree().quit(2)
			return
		print("talk: no door here called ", called)
		get_tree().quit(2)
		return
	var look_only := want.ends_with("?")   # "crell?" walks up and looks, and doesn't speak
	want = want.trim_suffix("?")
	if want.is_empty():
		_script.clear()
		print("talk: heard of ", ", ".join(_talk.known.keys()))
		if _args.has("snap"):
			get_tree().quit()
		return
	# if several answer to it, it's the nearest one that's meant; and once walked up to, that one
	var pick := -1
	var near := INF
	for i in _people.size():
		var tags: Dictionary = _people[i]["tags"]
		if tags.get("who", "") != want and String(tags.get("call", "")).to_snake_case() != want:
			continue
		if _script_who == want and i == _script_at:
			pick = i
			break
		var far: float = (_people[i]["node"] as Node3D).global_position.distance_to(_player.global_position)
		if far < near:
			near = far
			pick = i
	for i in _people.size():
		if i != pick:
			continue
		if _script_who != want:   # first: walk up to them, the way a hand would have to
			_script_at = i
			var who: Node3D = _people[i]["node"]
			var ahead := who.global_transform.basis.z.normalized()
			var chest := who.global_position + Vector3(0, 1.2, 0)
			# in front of them if there's room, else the first side with level ground and a clear look
			for turn in [0.0, 0.6, -0.6, 1.2, -1.2, 1.9, -1.9, PI]:
				var dir: Vector3 = ahead.rotated(Vector3.UP, turn)
				var stand: Vector3 = who.global_position + dir * 1.9
				var down := _ray(stand + Vector3(0, 1.5, 0), stand - Vector3(0, 1.5, 0), 1)
				if down.is_empty() or absf(down["position"].y - who.global_position.y) > 0.35:
					continue
				var eye: Vector3 = down["position"] + Vector3(0, 1.6, 0)
				var sight := _ray(eye, chest, 3)
				if sight.is_empty() or int(sight["collider"].get_meta("person", -1)) != i:
					continue
				_player.global_position = down["position"] + Vector3(0, 0.05, 0)
				_player.velocity = Vector3.ZERO
				_yaw = atan2(dir.x, dir.z)
				_pitch = -0.12
				break
			_script_who = want
		elif _focus == i and look_only:
			_script.remove_at(0)
			_script_who = ""
			if _args.has("snap"):
				_script_busy = true
				await _snap(want + "-look")
				_script_busy = false
		elif _focus == i:         # then: the prompt is up, so E does what E does
			_script.remove_at(0)
			_speak_to(i)
		else:
			print("talk: standing in front of %s and the prompt never came up" % want)
			get_tree().quit(2)
		return
	print("talk: nobody here is called ", want)
	get_tree().quit(2)


func _snap(called: String) -> void:
	await RenderingServer.frame_post_draw
	DirAccess.make_dir_recursive_absolute(_args["snap"])
	var file := "%s/%s.png" % [_args["snap"], called]
	get_viewport().get_texture().get_image().save_png(file)
	_snap_skip = 3
	print("snap ", file)


func _physics_process(delta: float) -> void:
	_steps += 1
	if _steps == 3:
		if not _unsettled.is_empty():
			_settle_people()
		_start_walkers()
		_hand_sight_map()
		if _args.has("sim-map"):
			_show_sim_map()
	if _player == null:
		if _titled and not _script.is_empty():
			_run_script(delta)
		return
	_player.rotation.y = _yaw
	_camera.rotation.x = _pitch
	if not _script.is_empty() and not _leaving:
		_run_script(delta)
	if _with >= 0 or _reading >= 0 or _page.open or _leaving or (_ending != null and _ending.open) \
			or (_map != null and _map.open):   # the map can let the street run, not you
		_player.velocity = Vector3.ZERO
		return
	if _steps > 4 and _drive.is_empty():
		_find_focus()
	_note_room()
	if _steps > 4 and _through_a_gate():
		return
	var wish := Vector3.ZERO
	var push := 1.0   # how far over the stick is: a gentle push walks slow
	var run := Actions.held(&"sprint")
	if not _drive.is_empty():
		# a leg is a place to stand, or a gate to walk through into the next cell
		var gate := -1 if _places.has(_drive[0]) else _gate_called(_drive[0])
		var goal := Vector3.ZERO
		if gate >= 0:
			goal = (_doors[gate]["node"] as Node3D).global_position
		elif _places.has(_drive[0]):
			var pos: Array = _places[_drive[0]]["pos"]
			goal = Vector3(pos[0], 0.0, pos[2])
		else:
			print("drive: this cell has no place called ", _drive[0])
			_drive_report()
			get_tree().quit()
			return
		var to := Vector3(goal.x, 0.0, goal.z) - Vector3(_player.global_position.x, 0.0, _player.global_position.z)
		_leg_t += delta
		if gate < 0 and to.length() < 0.9:
			print("drive: reached %s in %.1f s, standing at %s" % [_drive[0], _leg_t, _player.global_position.snappedf(0.01)])
			_drive.remove_at(0)
			_leg_t = 0.0
			if _drive.is_empty():
				if _script_walk:   # a walk leg out of --talk or a play: it goes on from here
					_script_walk = false
				else:
					_drive_report()
					get_tree().quit()
		elif _leg_t > 60.0:
			print("drive: STUCK on the way to %s, standing at %s" % [_drive[0], _player.global_position.snappedf(0.01)])
			if _script_walk:
				_script_walk = false
				_drive.clear()
			else:
				_drive_report()
				get_tree().quit()
		else:
			wish = to.normalized()
			_yaw = lerp_angle(_yaw, atan2(-to.x, -to.z), 0.1)
			run = not _script_walk   # --drive is in a hurry. A play walks
	else:
		if Actions.held(&"forward"): wish.z -= 1.0
		if Actions.held(&"back"): wish.z += 1.0
		if Actions.held(&"strafe_left"): wish.x -= 1.0
		if Actions.held(&"strafe_right"): wish.x += 1.0
		if _pad != null and Input.mouse_mode == Input.MOUSE_MODE_CAPTURED:
			var turn := (_pad.look() * Pad.LOOK + Controls.turning(1.0)) * delta   # and the arrows, PgUp, PgDn
			_yaw -= turn.x
			_pitch = clampf(_pitch - turn.y, -1.45, 1.45)
			var s := _pad.move()
			if wish == Vector3.ZERO and s != Vector2.ZERO:
				wish = Vector3(s.x, 0.0, s.y)
				push = minf(1.0, s.length())
				run = run or _pad.running
		wish = (_player.global_transform.basis * wish)
		wish.y = 0.0
		wish = wish.normalized() * push
	var attack := false
	var guard := false
	var cast := _cast_once
	_cast_once = false
	var fighting := _steel != null and _steps > 4
	if fighting:
		if not _steel.auto.is_empty():   # the drive's fight leg has the hands and the feet
			var hands := _steel.drive()
			attack = hands["attack"]
			guard = hands["guard"]
			cast = cast or hands.get("cast", false)
			if hands.get("ember", false):
				var caught := _steel.open_ember()
				if _args.has("snap"):
					_snap.call_deferred("ember" if caught else "too-soon")
			wish = hands["wish"]
			_yaw = lerp_angle(_yaw, hands["yaw"], 0.3)
			_pitch = lerpf(_pitch, hands["pitch"], 0.15)
			run = false
		elif _script_punch:   # a play's first punch: a quick one, over and over, at whoever it's stood in front of
			attack = _steps % 14 < 3 and _punch_up()
		elif _drive.is_empty() and Input.mouse_mode == Input.MOUSE_MODE_CAPTURED:
			attack = Actions.held(&"attack")   # the left button, or the right trigger
			guard = Actions.held(&"block")   # the right button, or the left trigger
			cast = cast or Actions.held(&"cast")
		if _guard_t > 0.0:   # a drive's guard leg has the right button down
			_guard_t -= delta
			guard = true
		# winded, there's no sprint till the pool is some of the way back (the sim says when)
		if _drive.is_empty() and (_steel.wind[2] == 1 or guard):
			run = false
	if Controls.crouch.let_go(Actions.held(&"crouch")):   # a held crouch, let go
		_crouch(false)
	if _crouched:
		run = false
	var speed := 6.5 if run else 3.4
	if _crouched:
		speed *= (_stealth[3] if _stealth.size() > 3 else 50) / 100.0
	# a hook that moves you its own way this frame -- up a wall, over a roof (game/hooks.gd)
	var carried := Hooks.moving() and Hooks.move({"player": _player, "camera": _camera, "wish": wish, "speed": speed, "run": run,
			"crouched": _crouched, "jump": Actions.held(&"vertical"), "cell": _here, "scene": self}, delta)
	if not carried:
		var v := _player.velocity
		var accel := 14.0 if _player.is_on_floor() else 3.0
		v.x = move_toward(v.x, wish.x * speed, accel * delta * speed)
		v.z = move_toward(v.z, wish.z * speed, accel * delta * speed)
		if _player.is_on_floor():
			v.y = 4.6 if Actions.held(&"vertical") else -0.5
		else:
			v.y -= 14.0 * delta
		_player.velocity = v
		_keep_shallow(delta)
		_step_up(delta)
		_player.move_and_slide()
		if _player.is_on_floor():
			_stride += Vector2(_player.velocity.x, _player.velocity.z).length() * delta
			if _stride >= (2.15 if run else 1.6):   # about two footfalls a second at a walk, three at a run
				_stride = 0.0
				Sound.play(_step_on(_player.global_position), 0.75 if run else (0.18 if _crouched else 0.55))
	if fighting:
		var moving := Vector2(_player.velocity.x, _player.velocity.z).length() > 0.5
		if _street != null:
			_street.crouched = _crouched
			_street.noise = _noise_of(moving, moving and run)
		_steel.step(attack, guard, moving, moving and run and _drive.is_empty(), cast)
		if _street != null:
			_street.step(delta, _people, _player, _yaw, _open_sky, _with)
	_sink = move_toward(_sink, 0.0, delta * maxf(1.2, _sink * 9.0))
	_eye = move_toward(_eye, CROUCH_EYE if _crouched else EYE, delta * 3.0)
	_camera.position.y = _eye - _sink
	if _player.global_position.y < -60.0:
		_player.global_position = Vector3(_player.global_position.x, 30.0, _player.global_position.z)
		_player.velocity = Vector3.ZERO


## Stairs, kerbs, thresholds. If something low is in the way, try the same stride from a step
## higher; if that goes and there's ground to come down on, you're up it. The eye follows a moment
## behind, so a flight of steps reads as a climb and not as a run of jolts.
func _step_up(delta: float) -> void:
	if not _player.is_on_floor():
		return
	var flat := Vector3(_player.velocity.x, 0.0, _player.velocity.z)
	if flat.length() < 0.3:
		return
	var stride := flat.normalized() * maxf(flat.length() * delta, 0.14)
	var here := _player.global_transform
	if not _player.test_move(here, stride):
		return   # nothing in the way
	var up := Vector3(0.0, STEP, 0.0)
	if _player.test_move(here, up):
		return   # no room overhead
	var raised := here.translated(up)
	if _player.test_move(raised, stride):
		return   # a wall, not a step
	var landing := KinematicCollision3D.new()
	var over := raised.translated(stride)
	if not _player.test_move(over, -up, landing):
		return   # nothing there to stand on
	var rise := STEP + landing.get_travel().y
	if rise < 0.02 or landing.get_normal().angle_to(Vector3.UP) > _player.floor_max_angle:
		return
	_player.global_position = over.origin + landing.get_travel()
	_sink = minf(_sink + rise, 0.5)


## Wading's fine. Walking on till the harbour shuts over your head isn't: a stride that'd put your
## feet more than DEEP under the water stops at the edge, and slides along it. Already out deep
## (knocked off a boat, say) and nothing's stopped, so you can get back in.
const DEEP := 0.9

func _shallow(at: Vector3) -> bool:
	var q := PhysicsRayQueryParameters3D.create(at + Vector3(0.0, 1.2, 0.0), at + Vector3(0.0, -4.0, 0.0))
	q.exclude = [_player.get_rid()]
	var hit := get_world_3d().direct_space_state.intersect_ray(q)
	return not hit.is_empty() and hit["position"].y > _sea - DEEP


func _keep_shallow(delta: float) -> void:
	if _sea < -9999.0:
		return
	var v := _player.velocity
	var flat := Vector3(v.x, 0.0, v.z)
	if flat.length() < 0.1:
		return
	var p := _player.global_position
	if not _shallow(p):
		return
	var reach := flat.length() * delta + 0.35
	if _shallow(p + flat.normalized() * reach):
		return
	if absf(v.x) < 0.05 or not _shallow(p + Vector3(signf(v.x) * reach, 0.0, 0.0)):
		v.x = 0.0
	if absf(v.z) < 0.05 or not _shallow(p + Vector3(0.0, 0.0, signf(v.z) * reach)):
		v.z = 0.0
	_player.velocity = v


## What's under a pair of feet stood at `at`. In the water it's a splash. Stood on top of
## something timber it's boards: a plank piece of the kit, or a block painted the brown of wood.
## Anywhere else it's what the cell says it is, and a cell that doesn't say is stone.
func _step_on(at: Vector3) -> String:
	if at.y < _sea - 0.05:
		return "WadeSplash"
	for b: AABB in _boards:
		if at.x >= b.position.x and at.x <= b.end.x and at.z >= b.position.z and at.z <= b.end.z \
				and absf(at.y - b.end.y) < 0.2:
			return "FootstepWood"
	return STEPS.get(_step_def, "FootstepStone")


## Timber, by its paint: brown, and not the red of brick.
func _timber(r: float, g: float, b: float) -> bool:
	return r > b * 1.7 and r > g * 1.2 and r < g * 1.6


## Whether a play's punch leg still has somebody to hit: up, and not dead.
func _punch_up() -> bool:
	if _steel == null or not is_instance_valid(_script_mark):
		return false
	for f: Dictionary in _steel.foes:
		if f.get("node") == _script_mark:
			return not f["dead"] and int(f.get("floored", 0)) == 0
	return true


## A play's punch leg: stood as near somebody as there's floor for, nothing between you, looking at
## their chest. False if there's nowhere.
func _stand_in_reach(him: Node3D) -> bool:
	var at := him.global_position
	for reach: float in [0.9, 0.75, 1.05]:
		for turn in 8:
			var stand := at + Vector3(sin(turn * PI / 4.0), 0, cos(turn * PI / 4.0)) * reach
			var down := _ray(stand + Vector3(0, 0.8, 0), stand - Vector3(0, 3.0, 0), 1)
			if down.is_empty() or absf(float(down["position"].y) - at.y) > 0.5:
				continue
			var eye: Vector3 = down["position"] + Vector3(0, 1.6, 0)
			if not _ray(eye, at + Vector3(0, 1.2, 0), 1).is_empty():
				continue   # a table or a wall between you
			_player.global_position = (down["position"] as Vector3) + Vector3(0, 0.05, 0)
			_player.velocity = Vector3.ZERO
			var look := at + Vector3(0, 1.2, 0) - eye
			_yaw = atan2(-look.x, -look.z)
			_pitch = atan2(look.y, Vector2(look.x, look.z).length())
			_player.rotation.y = _yaw
			return true
	return false


## A room's windows are the day's. By day the glass is hot and throws the sun across the floor;
## after dark it's a cold slate with the moon behind it, and what lights the room is the room's own.
func _show_windows() -> void:
	if _day_glass.is_empty() and _day_lamps.is_empty():
		return
	var day := _daylight() if _hour >= 0.0 else 1.0
	var lit := lerpf(0.05, 1.0, day)
	var moon := Color(0.30, 0.38, 0.58)
	for g: Array in _day_glass:
		var m := g[0] as BaseMaterial3D
		var col := moon.lerp(g[2] as Color, day)
		m.albedo_color = col * lerpf(0.3, 1.0, day)
		m.emission = col
		m.emission_energy_multiplier = float(g[1]) * lit
	for l: Array in _day_lamps:
		var o := l[0] as OmniLight3D
		o.light_energy = float(l[1]) * lit
		o.light_color = moon.lerp(l[2] as Color, day)
		_lamps[int(l[3])][1] = o.light_energy   # and it's that much light to be seen by


## 1 in daylight and 0 in the dark, for whatever cares less than the sky does.
func _daylight() -> float:
	return smoothstep(RISE - 0.5, RISE + 1.0, _hour) * (1.0 - smoothstep(SET - 1.0, SET + 0.5, _hour))


func _process(delta: float) -> void:
	Sound.day(_daylight())
	if _titled:   # the title looks along the quay and never quite holds still
		var t := Time.get_ticks_msec() * 0.001
		if _camera != null:   # a frame can come before the cell's up
			_camera.global_transform = _title_at * Transform3D(
					Basis.from_euler(Vector3(sin(t * 0.13) * 0.006, sin(t * 0.07) * 0.03, 0.0)), Vector3.ZERO)
	else:
		_played += delta
		if not _args.has("shots"):   # a set of frames is all one hour
			var was := _hour
			_hour = fposmod(_hour + delta * 24.0 / (_day_min * 60.0), 24.0)
			if _hour < was and was >= 0.0:
				_next_day(1)
			if int(_hour) != int(was):
				if _ward != null:
					_ward.run_to(_ward_now())
				_show_hours()
			if _open_sky and _sun != null and absf(_hour - _lit) >= 0.004:
				_light(_hour)
	if _snap_skip > 0:
		_snap_skip -= 1
	elif not _drive.is_empty() or _fight_timed:
		_drive_ms.append(delta * 1000.0)
		# what the engine says the last frame cost: one step of the world (the walking and what's
		# walked into), the frame's own script, and the drawing on each side of the bus
		var view := get_viewport().get_viewport_rid()
		if _drive_ms.size() == 1:
			RenderingServer.viewport_set_measure_render_time(view, true)
		_drive_why.append("step %.1f, script %.1f, draw %.1f + %.1f" % [
			Performance.get_monitor(Performance.TIME_PHYSICS_PROCESS) * 1000.0,
			Performance.get_monitor(Performance.TIME_PROCESS) * 1000.0,
			RenderingServer.viewport_get_measured_render_time_cpu(view) + RenderingServer.get_frame_setup_time_cpu(),
			RenderingServer.viewport_get_measured_render_time_gpu(view)])
	_walk(delta)
	_stir_hung(delta)
	for i: int in _marks:
		if _marks[i].visible:
			_marks[i].position.y = 2.3 + sin(Time.get_ticks_msec() * 0.0025 + i) * 0.05
	for marks: Dictionary in [_door_marks, _clue_marks]:
		for i: int in marks:
			if marks[i].visible:
				marks[i].position.y = float(marks[i].get_meta("y")) + sin(Time.get_ticks_msec() * 0.0025 + i) * 0.05


# ---------------------------------------------------------------- the quick bar
## A number, or a click of the wheel, picked slot n (game/quick.gd), and the strip comes up.
func _quick_pick(n: int) -> void:
	var line := Quick.pick(n, _steel, _trade, _pack)
	if not line.is_empty():
		_steel.say(line)
	_show_bar()


## Bring the strip up with what's on each number.
func _show_bar() -> void:
	if _hud == null or _steel == null:
		return
	var q := _steel.craft.quick
	var have := {}
	if _trade != null:
		for r: Dictionary in _trade.carried():
			have[r["id"]] = true
	var names: Array = []
	var dim: Array = []
	for what: String in q.slots:
		var id := Quick.id_of(what)
		if what.is_empty():
			names.append("")
			dim.append(false)
		elif Quick.is_craft(what):
			names.append(_steel.craft.name_of(id).to_upper())
			dim.append(not _steel.craft.known.has(id))
		else:
			names.append(_trade.name_of(id).to_upper() if _trade != null else id.to_upper())
			dim.append(not have.has(id))
	_hud.show_bar(names, q.sel, dim)


# ---------------------------------------------------------------- the HUD
## What the compass, the clock, the purse and the dot have to show this frame. The ticks are the
## casebook's lozenges, the same ones that hang in the world.
func _read_hud() -> void:
	var busy := _with >= 0 or _reading >= 0 or _page.open or _pack.open or _looting.open or _picking.open \
			or _paper.open or _shop.open or (_map != null and _map.open) or _leaving or _args.has("shots") or (_ending != null and _ending.open)
	# the journal, the grimoire, the bench and the work page stop the world from outside this file, and the
	# compass and the bars showed through them. The pause page is the one that keeps the clock up
	if is_inside_tree() and get_tree().paused and not _front.open:
		busy = true
	_hud.visible = not busy and _player != null
	var paged := (busy and not _args.has("shots")) or _front.open
	_hud.paged = paged   # the keys' plate goes under any page, the pause page's too
	if paged and not _paged:   # what was on the glass before the page came up comes down
		if _steel != null:
			_steel.hush()
		if not _page.open:
			_page.hush()
	_paged = paged
	var reading := _with >= 0 or _reading >= 0
	if _steel != null:
		_steel.over_page = reading   # a line said now goes over what's being read, not under it
		_steel.show_corner(not paged and not reading)
	if _street != null:
		_street.hushed = busy and not _args.has("shots")
	if not _hud.visible:
		return
	_hud.heading = Hud.facing(_yaw)
	_hud.hour = _hour
	_hud.coin = _trade.coin if _trade != null else -1
	_hud.pinned = _front.open and _front.playing
	_hud.aimed = not _front.open and (_focus >= 0 or _clue >= 0 or _stash >= 0 or _bed >= 0 or _arm >= 0 \
			or _body >= 0 or _ember or (_door >= 0 and not _doors[_door].get("walk", false)))
	var at := _player.global_position
	var ticks: Array = []
	for m: Node3D in _marks.values() + _door_marks.values() + _clue_marks.values():
		if m.visible and m.is_inside_tree():
			ticks.append(Hud.bearing(at, m.global_position))
	_hud.ticks = ticks


# ---------------------------------------------------------------- the casebook's marks
## A small amber lozenge over whoever is sitting on a lead you've heard of and not yet read, and
## over the door of the place when they're inside it. In the world, behind walls like anything
## else -- it marks a person or a door, it doesn't point the way.
func _refresh_marks() -> void:
	_refresh_doors()
	for i in _people.size():
		var want := _book.wants(_people[i]["tags"].get("who", ""))
		if want and not _marks.has(i):
			_marks[i] = _new_mark(_people[i]["node"], Vector3(0, 2.3, 0), 1.0)
		if _marks.has(i):
			_marks[i].visible = want
	for i in _doors.size():
		var want := false
		for id: String in _doors[i].get("leads", []):
			want = want or _book.state_of(id) == Casebook.OPEN
		if want and not _door_marks.has(i):
			var tall := float(_doors[i].get("tall", 2.4))
			_door_marks[i] = _new_mark(_doors[i]["node"], Vector3(0, tall * 0.5 + 0.45, 0.5), 1.5)
			_door_marks[i].set_meta("y", tall * 0.5 + 0.45)
		if _door_marks.has(i):
			_door_marks[i].visible = want
	for i in _clues.size():
		var want: bool = _book.state_of(_clues[i].get("lead", "")) == Casebook.OPEN
		if want and not _clue_marks.has(i):
			var up := float(_clues[i]["size"][1]) * 0.5 + 0.5
			_clue_marks[i] = _new_mark(_clues[i]["node"], Vector3(0, up, 0), 1.0)
			_clue_marks[i].set_meta("y", up)
		if _clue_marks.has(i):
			_clue_marks[i].visible = want


func _new_mark(on: Node3D, at: Vector3, size: float) -> MeshInstance3D:
	if _mark_mat == null:
		var img := Image.create(48, 72, false, Image.FORMAT_RGBA8)
		for y in 72:
			for x in 48:
				var d := absf(x - 23.5) / 22.0 + absf(y - 35.5) / 34.0
				var c := Color("e3a23c").lerp(Color("fff1c9"), clampf(1.0 - d * 1.6, 0.0, 1.0))
				img.set_pixel(x, y, Color(c, clampf((1.0 - d) * 7.0, 0.0, 1.0)))
		_mark_mat = StandardMaterial3D.new()
		_mark_mat.albedo_texture = ImageTexture.create_from_image(img)
		_mark_mat.shading_mode = BaseMaterial3D.SHADING_MODE_UNSHADED
		_mark_mat.transparency = BaseMaterial3D.TRANSPARENCY_ALPHA
		_mark_mat.billboard_mode = BaseMaterial3D.BILLBOARD_ENABLED
		_mark_mat.cull_mode = BaseMaterial3D.CULL_DISABLED
	var quad := QuadMesh.new()
	quad.size = Vector2(0.17, 0.255) * size
	quad.material = _mark_mat
	var mark := MeshInstance3D.new()
	mark.mesh = quad
	mark.cast_shadow = GeometryInstance3D.SHADOW_CASTING_SETTING_OFF
	mark.position = at
	on.add_child(mark)
	return mark


# ---------------------------------------------------------------- doors
## A door that goes somewhere is a box the look can land on and the feet can't feel. Its yaw is the
## way you face when you stand in front of it, so its own +z is the side you use it from.
func _build_doors(list: Array) -> void:
	for d: Dictionary in list:
		var rec := d.duplicate()
		var box := BoxShape3D.new()
		box.size = Vector3(float(d.get("wide", 1.5)), float(d.get("tall", 2.4)), 0.7)
		var cs := CollisionShape3D.new()
		cs.shape = box
		var body := StaticBody3D.new()
		body.collision_layer = 4
		body.collision_mask = 0
		body.add_child(cs)
		body.position = Vector3(d["pos"][0], d["pos"][1] + box.size.y * 0.5, d["pos"][2])
		body.rotation.y = deg_to_rad(float(d.get("yaw", 0.0)))
		body.set_meta("door", _doors.size())
		add_child(body)
		rec["node"] = body
		rec["file"] = _here.get_base_dir().path_join(String(d.get("to", "")) + ".json")
		rec["built"] = FileAccess.file_exists(rec["file"])   # a door to a cell nobody has built stays a wall
		rec["open"] = rec["built"] and not d.has("after") and not d.has("needs") and _holds(d)
		if d.has("after"):
			body.collision_layer = 0   # and till its lead is followed the look goes through it, to what's read there
		_doors.append(rec)


## A door with an `after` is a wall until that lead has been followed. Then it's a door, and the
## look lands on it. A door with a `needs` is a door all along, and shut till that one's settled.
func _refresh_doors() -> void:
	for d: Dictionary in _doors:
		if not d.has("after") and not d.has("needs"):
			continue
		var ok: bool = d["built"]
		if d.has("after"):
			ok = ok and _book.state_of(String(d["after"])) == Casebook.FOLLOWED
			(d["node"] as StaticBody3D).collision_layer = 4 if ok else 0
		if d.has("needs"):
			ok = ok and _steel != null and _steel.is_settled(String(d["needs"]))
		d["open"] = ok


# ---------------------------------------------------------------- things you read by looking
## The same kind of box a door is: the look lands on it, the feet don't feel it.
func _build_clues(list: Array) -> void:
	for d: Dictionary in list:
		var rec := d.duplicate()
		var box := BoxShape3D.new()
		box.size = Vector3(d["size"][0], d["size"][1], d["size"][2])
		var cs := CollisionShape3D.new()
		cs.shape = box
		var body := StaticBody3D.new()
		body.collision_layer = 4
		body.collision_mask = 0
		body.add_child(cs)
		body.position = Vector3(d["pos"][0], d["pos"][1] + box.size.y * 0.5, d["pos"][2])
		body.rotation.y = deg_to_rad(float(d.get("yaw", 0.0)))
		body.set_meta("clue", _clues.size())
		if d.has("needs"):
			body.collision_layer = 0   # it isn't there to read till that one's settled (_left_behind)
		add_child(body)
		rec["node"] = body
		_clues.append(rec)


# ---------------------------------------------------------------- what the two under the ward leave
## One of them is done with. The doors that waited on him open, and what he leaves is laid out.
func _on_settled(who: String, i: int) -> void:
	var where: Vector3 = (_people[i]["node"] as Node3D).global_position
	print("settled: %s at %.1f, %.1f" % [who, where.x, where.z])
	for f: Dictionary in _steel.foes:
		if int(f["i"]) == i:
			_left_behind(f, true)
	_refresh_marks()
	if who == "thin" and _book.close():
		# the case shuts the moment he's settled. The book says so once the going's been read
		print("case: closed")
		get_tree().create_timer(9.0).timeout.connect(func() -> void:
			_page.say("CASEBOOK    " + _book.title().to_upper(), "Closed.", _book.closing(), true))


## What's on the floor once he's gone. `now` is the moment itself: it happens in front of you.
## Coming back in later it's just lying there.
func _left_behind(f: Dictionary, now: bool) -> void:
	var kind := String(f["kind"])
	var who: Node3D = f["node"]
	var at := who.global_position
	for cl: Dictionary in _clues:   # what's there to read now lies where he does
		if String(cl.get("needs", "")) == kind:
			var body: StaticBody3D = cl["node"]
			body.collision_layer = 4
			body.global_position = Vector3(at.x, body.global_position.y, at.z)
			if now:   # and it's read from the side you were stood on, which is floor for certain
				var you := _player.global_position - at
				body.rotation.y = atan2(you.x, you.z)
	if kind != "thin":
		return
	# THE SKIN. What's left of the clerk goes flat on the boards: there's nobody in it. (The
	# skeleton, not the whole of him: what you'd walk into can't be squashed.)
	var skin: Node3D = who.get_node("Skeleton3D")
	var flat := Vector3(1.0, 0.13, 1.0)
	var rec: Dictionary = {}
	for foe: Dictionary in _foes:
		if int(foe["i"]) == int(f["i"]):
			rec = foe["rec"]
	var goes: Dictionary = _places.get(String(rec.get("goes", "")), {})
	if not now:
		skin.scale = flat
		if not goes.is_empty():
			_smear(at, _place_at(goes), 0.0)
		return
	var tw := create_tween()
	tw.tween_interval(0.9)   # he's on the boards by then, and the glare's going off
	tw.tween_property(skin, "scale", flat, 1.3).set_trans(Tween.TRANS_SINE).set_ease(Tween.EASE_IN_OUT)
	if goes.is_empty():
		return
	# and what was in it goes low and quick for the way out, and leaves its mark across the floor
	var to := _place_at(goes)
	var shape := MeshInstance3D.new()
	var ball := SphereMesh.new()
	ball.radius = 0.34
	ball.height = 0.68
	shape.mesh = ball
	var dark := StandardMaterial3D.new()
	dark.albedo_color = Color(0.012, 0.010, 0.014)
	dark.roughness = 0.22
	dark.metallic_specular = 0.9
	shape.material_override = dark
	shape.scale = Vector3(0.9, 0.34, 1.9)
	# it went burned: where the Flame caught it is still alight, and that's what you see go
	var mark := MeshInstance3D.new()
	var coal := SphereMesh.new()
	coal.radius = 0.09
	coal.height = 0.18
	mark.mesh = coal
	var lit := StandardMaterial3D.new()
	lit.shading_mode = BaseMaterial3D.SHADING_MODE_UNSHADED
	lit.albedo_color = Color(1.0, 0.62, 0.22)
	lit.emission_enabled = true
	lit.emission = Color(1.0, 0.55, 0.18)
	lit.emission_energy_multiplier = 3.0
	mark.material_override = lit
	mark.position = Vector3(0.12, 0.62, -0.3)
	shape.add_child(mark)
	var burn := OmniLight3D.new()
	burn.light_color = Color(1.0, 0.56, 0.22)
	burn.light_energy = 1.1
	burn.omni_range = 3.2
	burn.position = Vector3(0, 1.4, 0)
	shape.add_child(burn)
	add_child(shape)
	shape.global_position = at + Vector3(0, 0.12, 0)
	shape.rotation.y = atan2(-(to.x - at.x), -(to.z - at.z))
	shape.visible = false
	var run := maxf(0.9, at.distance_to(to) / 4.2)
	var go := create_tween()
	go.tween_interval(1.2)
	go.tween_callback(func() -> void:
		shape.visible = true
		_smear(at, to, run)
		if _args.has("snap"):   # a drive turns its head the way anybody would, and keeps a frame of it going
			get_tree().create_timer(run * 0.5).timeout.connect(_watch.bind(shape, "slides")))
	go.tween_property(shape, "global_position", to + Vector3(0, 0.12, 0), run).set_trans(Tween.TRANS_QUAD).set_ease(Tween.EASE_IN)
	go.tween_property(shape, "scale", Vector3(0.3, 0.2, 0.6), 0.25)
	go.tween_callback(shape.queue_free)


func _watch(what: Node3D, called: String) -> void:
	if not is_instance_valid(what):
		return
	var to := what.global_position - _camera.global_position
	_yaw = atan2(-to.x, -to.z)
	_pitch = atan2(to.y, Vector2(to.x, to.z).length())
	for k in 3:
		await get_tree().physics_frame
	await _snap(called)


func _place_at(p: Dictionary) -> Vector3:
	return Vector3(p["pos"][0], p["pos"][1], p["pos"][2])


## The mark it leaves across the floor: black, and wet, and it doesn't dry. Drawn out over `over`
## seconds from where he fell, or just there.
func _smear(from: Vector3, to: Vector3, over: float) -> void:
	var span := Vector2(to.x - from.x, to.z - from.z).length()
	if span < 0.3:
		return
	var wet := StandardMaterial3D.new()
	wet.albedo_color = Color(0.016, 0.012, 0.016)
	wet.roughness = 0.12
	wet.metallic_specular = 1.0
	var pivot := Node3D.new()
	add_child(pivot)
	pivot.global_position = Vector3(from.x, minf(from.y, to.y) + 0.012, from.z)
	pivot.rotation.y = atan2(-(to.x - from.x), -(to.z - from.z))
	var along := 0.0
	var k := 0
	while along < span:   # a run of it, not a ruled line: it went in surges
		var length := minf(0.55 + 0.35 * fposmod(k * 0.618, 1.0), span - along)
		var piece := MeshInstance3D.new()
		var slab := BoxMesh.new()
		slab.size = Vector3(0.30 + 0.16 * fposmod(k * 0.377, 1.0), 0.016, length + 0.12)
		piece.mesh = slab
		piece.material_override = wet
		piece.position = Vector3(0.07 * sin(k * 2.1), 0.0, -(along + length * 0.5))
		piece.rotation.y = 0.10 * sin(k * 1.3)
		pivot.add_child(piece)
		if over > 0.0:
			piece.visible = false
			get_tree().create_timer(over * sqrt((along + length) / span)).timeout.connect(piece.show)
		along += length
		k += 1


## Bend over it. If a lead lies here this is where it is read; what you see comes up in the box a
## conversation uses, and anything in it worth asking about goes on your list.
func _look_at(i: int) -> void:
	var cl: Dictionary = _clues[i]
	_reading = i
	_clue = -1
	_focus = -1
	var to: Vector3 = (cl["node"] as Node3D).global_position - _camera.global_position
	var tw := create_tween().set_parallel().set_trans(Tween.TRANS_SINE).set_ease(Tween.EASE_OUT)
	tw.tween_property(self, "_yaw", _yaw + angle_difference(_yaw, atan2(-to.x, -to.z)), 0.45)
	# a little under it, so the thing sits in the top half and the words sit under it
	tw.tween_property(self, "_pitch", atan2(to.y, Vector2(to.x, to.z).length()) - 0.20, 0.45)
	tw.tween_property(_camera, "fov", 56.0, 0.6)
	var lead: String = cl.get("lead", "")
	var words: String = cl.get("see", "")
	var where := ""
	# a thing you do something at, not only look at: the Marrow door, once there's a writ out for it
	var done := Eviction.here.act() if String(cl.get("act", "")) == Eviction.DOOR and Eviction.here != null else ""
	if not done.is_empty():
		_panel.read(cl["label"], _book.text(lead, "place"), _talk.seen(done, String(cl["label"]).to_lower())["text"])
		print("act: %s -- %s" % [cl["name"], done])
		return
	if _book.leads.has(lead):
		# a shelved case's leads go in the book once the job's yours. Till then a plaque's a plaque
		var job := _book.case_of(lead)
		if (job.is_empty() or _book.taken(job)) \
				and (_book.state_of(lead) == Casebook.UNKNOWN or _book.state_of(lead) == Casebook.OPEN):
			_book.look(lead)
		where = _book.text(lead, "place")
		if words.is_empty():
			words = _book.sight(lead)
	_panel.read(cl["label"], where, _talk.seen(words, String(cl["label"]).to_lower())["text"])
	print("read: %s%s" % [cl["name"], "" if lead.is_empty() else " (%s)" % lead])


## Through the door: the light goes, the next cell is read in, and you're stood at the place it names.
## A gate is a door you go through by walking through it: no key, the arch is the prompt. It takes
## you only once you have stood clear of every gate in the cell, so arriving under one does not send
## you straight back the way you came.
## The walk-through gate of that name, or -1.
func _gate_called(n: String) -> int:
	for i in _doors.size():
		if _doors[i]["name"] == n and _doors[i].get("walk", false):
			return i
	return -1


## The named part of the cell this spot is in, or -1.
func _room_at(at: Vector3) -> int:
	for i in _rooms.size():
		var b: Array = _rooms[i]["box"]
		if at.x >= b[0] and at.x <= b[2] and at.z >= b[1] and at.z <= b[3]:
			return i
	return -1


## A cell with rooms says each one's name in the corner the first time you walk into it.
func _note_room() -> void:
	if _rooms.is_empty() or _leaving:
		return
	var i := _room_at(_player.global_position)
	if i >= 0 and not _room_seen.has(i):
		_room_seen[i] = true
		_page.say(_title.to_upper(), _rooms[i]["name"])
		print("room: %s" % _rooms[i]["name"])


func _through_a_gate() -> bool:
	var clear := true
	for i in _doors.size():
		var d: Dictionary = _doors[i]
		if not d.get("walk", false) or not d["open"]:
			continue
		var at: Vector3 = (d["node"] as Node3D).global_transform.affine_inverse() * _player.global_position
		if absf(at.x) < float(d.get("wide", 1.5)) * 0.5 and absf(at.z) < 0.6 and absf(at.y) < float(d.get("tall", 2.4)):
			clear = false
			if _gates_armed:
				_go_through(i)
				return true
	if clear:
		_gates_armed = true
	return false


func _go_through(i: int) -> void:
	if _ending != null:
		return
	var d: Dictionary = _doors[i]
	_leaving = true
	_door = -1
	_focus = -1
	_panel.prompt("")
	var leaf: bool = not d.get("walk", false)   # a gate you walk through has nothing on it to open or shut
	if leaf and not String(d.get("sound", "DoorOpen")).is_empty():
		Sound.play(String(d.get("sound", "DoorOpen")), 0.7)
	var tw := create_tween()
	tw.tween_property(_shade, "color:a", 1.0, 0.3)
	await tw.finished
	print("door: %s -> %s at %s" % [d["name"], d["to"], d.get("at", "")])
	_carry = _mine({"scene": d["file"], "spawn": d.get("at", ""), "talk": _talk, "book": _book, "run": _run})
	if leaf:
		_carry["thud"] = String(d.get("thud", "DoorClose"))   # what it sounds like shutting behind you, the far side
	if d.has("says"):
		_carry["says"] = d["says"]
	if d.get("ends", false) and not _run.get("ended", false):
		_carry["ends"] = true
	if _steel != null:
		if d.has("gives") and _steel.give(String(d["gives"])):
			_carry["beat"] = d.get("beat", [])   # handed over the once, and what's said as it is
		_carry["steel"] = _steel.carried()
	if not _script.is_empty():
		_carry["script"] = _script
	if not _drive.is_empty():
		_carry["drive"] = _drive.slice(1)   # the gate was where this leg of the walk was headed
	get_tree().reload_current_scene()


## Put down. The light goes, the two lines of the sim's own epitaph, the hush it asks for. Under the
## ward you come to where you came into the cell with what you had in your hand. Anywhere else a
## week goes by and you come to at the Mission (Rest.loses_week). Put down by somebody with a name
## (game/nemesis.gd) it costs your purse, puts them up a rung, and you come to on the Tarwalk three hours on.
func _put_down(top: String, bottom: String) -> void:
	Hooks.on.defeated.emit(top, bottom)
	var quay := Rest.on_quay(_steel)   # put down by somebody with a name: the Tarwalk, three hours on
	var week := Rest.loses_week(_here) and not quay
	_leaving = true
	_focus = -1
	_door = -1
	_panel.prompt("")
	var tw := create_tween()
	tw.tween_property(_shade, "color:a", 1.0, 0.7)
	await tw.finished
	_plate.text = "%s\n%s" % [top, bottom] + ("\n\n" + Rest.KEPT_PLATE if week else "")
	_plate.visible = true
	Sound.calm()
	print("steel: %s %s" % [top, bottom])
	if _args.has("snap"):
		await _snap("put-down")
	if not _script.is_empty():   # a drive that lost has nothing further to show
		get_tree().quit()
		return
	await get_tree().create_timer(_steel.rule[Steel.Rule.DEATH_HOLD] / 60.0).timeout
	if week:
		_skip(Rest.WEEK)   # the days, the meter, the Watch's heat: all of it moves on a week
		print("steel: a week goes by, day %d" % int(_run.get("day", 0)))
	elif quay:
		_skip(Rest.QUAY_HOURS * 3600)
	var kept := _steel.carried()
	kept.erase("hp")
	if week:
		_carry = _mine({"scene": "res://licensed/scenes/%s.json" % Rest.KEPT_CELL, "spawn": Rest.KEPT_AT,
				"talk": _talk, "book": _book, "steel": kept, "run": _run})
		_carry["hour"] = MORNING
		_carry["says"] = Rest.KEPT_SAYS
	elif quay:
		_carry = _mine({"scene": "res://licensed/scenes/%s.json" % Rest.QUAY_CELL, "spawn": Rest.QUAY_AT,
				"talk": _talk, "book": _book, "steel": kept, "run": _run})
		_carry["says"] = Rest.quay_says(_steel)
	else:
		_carry = _mine({"scene": _here, "spawn": _args.get("spawn", ""), "talk": _talk, "book": _book, "steel": kept, "run": _run})
	get_tree().reload_current_scene()


## A piece of a cell can be there only while something's so about the run: "ended" once the last
## card's been read, "!ended" till then. (cellkit: `with c.only("ended"):`)
func _holds(rec: Dictionary) -> bool:
	var w := String(rec.get("when", ""))
	if w.is_empty():
		return true
	if w.begins_with("!"):
		return not _run.get(w.substr(1), false)
	return _run.get(w, false)


## The way out of the Outfall is the end of the case. A breath stood where it put you, with the
## place to look at, and then the light goes and the ward says what came of it.
func _the_ending() -> void:
	_ending = Ending.new()
	add_child(_ending)
	_ending.chose.connect(_after_the_ending)
	await get_tree().create_timer(BREATH).timeout
	if _page.open:
		_page.shut()
	_focus = -1
	_door = -1
	_clue = -1
	_panel.prompt("")
	print("ending: the cards")
	_ending.begin(Ending.cards(_book))


## Continue in the district: the same cell again, as it is now it's over, and you stood where you
## were. New game: nothing carried, and the title turned to who steps ashore.
func _after_the_ending(what: String) -> void:
	print("ending: chose %s" % what)
	_leaving = true
	_run["ended"] = true
	if what == "new":
		_carry = {"title": true, "page": "new"}
	else:
		_carry = _mine({"scene": _here, "spawn": _args.get("spawn", ""), "talk": _talk, "book": _book, "run": _run})
		_carry["hour"] = MORNING   # the morning after
		if _steel != null:
			_carry["steel"] = _steel.carried()
	if not _script.is_empty():
		_carry["script"] = _script
	get_tree().reload_current_scene()


## A way across the cell for somebody who can't see where they're going, by its own squares.
func _way(from: Vector3, to: Vector3, _who: int) -> PackedVector3Array:
	if _grid == null:
		_grid = _new_grid()
	return _grid.route(from, to)


## How the frame rate held up over a drive: the average, the 1% low, and how many frames fell under 60.
func _drive_report(what: String = "drive", skip: int = 10) -> void:
	if _drive_ms.size() < 20:
		return
	var ms := Array(_drive_ms).slice(skip)  # a drive's first frames are the load, not the walk
	ms.sort()
	var total := 0.0
	var under := 0
	for m in ms:
		total += m
		if m > 1000.0 / 60.0 + 0.5:
			under += 1
	var worst: Array = ms.slice(ms.size() - maxi(1, ms.size() / 100))
	var worst_total := 0.0
	for m in worst:
		worst_total += m
	print("%s: %d frames, average %d fps, 1%% low %d fps, %d frames under 60" % [what,
		ms.size(), roundi(1000.0 * ms.size() / total), roundi(1000.0 * worst.size() / worst_total), under])
	if under > 0:   # and when they fell, so a hitch can be told from a slow stretch
		var when: PackedStringArray = []
		var at := 0.0
		for k in range(skip, _drive_ms.size()):
			at += _drive_ms[k]
			if _drive_ms[k] > 1000.0 / 60.0 + 0.5 and when.size() < 40:
				when.append("%.1f s (%d ms: %s)" % [at / 1000.0, roundi(_drive_ms[k]), _drive_why[k] if k < _drive_why.size() else "?"])
		print(what, ": under 60 at ", ", ".join(when))


func _exit_tree() -> void:
	for rig in _rigs.values():
		if rig.has("skeleton"):
			rig["skeleton"].free()
			for part in rig["parts"].values():
				part.free()
	if _player != null:
		print("player at %s on_floor=%s fps=%d" % [_player.position, _player.is_on_floor(), Engine.get_frames_per_second()])


# ---------------------------------------------------------------- the front pages
## What goes with you whatever happens: who you are, and how long you've been at it.
func _mine(c: Dictionary) -> Dictionary:
	c["who"] = _who
	c["played"] = _played
	c["hour"] = _hour
	if _ring != null:
		c["ring"] = _ring.keep()
	if _trade != null:
		c["trade"] = _trade.keep()
	if _search != null:
		c["search"] = _search.keep()
	if _ward != null:
		c["ward"] = _ward.keep()
	if _lodging != null:
		c["lodging"] = _lodging.keep()
	if _sheet != null:
		c["sheet"] = _sheet.keep()
	if _standing != null:
		c["standing"] = _standing.keep()
	c["parts"] = Saves.kept()   # the crimes, and anything else that's said Saves.part()
	return c


## Esc. The world stops where it is and the page comes up over it. False if this isn't a moment
## for it: mid-word with somebody, bent over something, the book open, a door closing on you.
func _pause() -> bool:
	if _front == null or _front.open or _player == null or _with >= 0 or _reading >= 0 or _page.open or _leaving:
		return false
	_thumb = get_viewport().get_texture().get_image()
	_front.ending = _ending != null
	_front.no_save = _why_no_save()
	_front.hour = _hour if _steel != null else -1.0
	_front.no_wait = _why_no_wait()
	_panel.prompt("")
	_page.visible = false   # the place's name in the corner, if it's still up, would sit under the heading
	get_tree().paused = true
	_front.open_pause()
	return true


## I. What's on you comes up over the world, and the world stops under it. False if there's no
## pack in this cell (no sim) or this isn't a moment for it: not with somebody up and after you.
func _open_pack() -> bool:
	if _trade == null or _steel == null or _steel.down:
		return false
	if _front == null or _front.open or _player == null or _with >= 0 or _reading >= 0 or _page.open or _leaving \
			or (_ending != null and _ending.open):
		return false
	if _steel.standing() > 0:
		_steel.say("NOT WITH SOMEBODY UP AND AFTER YOU.", 2.0)
		return true
	_panel.prompt("")
	_page.visible = false
	get_tree().paused = true
	Input.mouse_mode = Input.MOUSE_MODE_VISIBLE
	_pack.begin()
	return true


## M: the map, with the world stopped under it till Space lets it run. False if this isn't a moment
## for it.
func _open_map() -> bool:
	if _map == null or _player == null or _front == null or _front.open or _with >= 0 or _reading >= 0 \
			or _page.open or _leaving or (_ending != null and _ending.open) or _pack.open or _looting.open \
			or _picking.open or (_paper != null and _paper.open) or (_shop != null and _shop.open):
		return false
	if _steel != null and _steel.standing() > 0:
		_steel.say("NOT WITH SOMEBODY UP AND AFTER YOU.", 2.0)
		return true
	var floors: Array = []
	var m := _the_sim_map()
	if m != null:
		floors = m.spot.values()
	var areas: Array = _rooms.duplicate()
	areas.append_array(_areas)
	var doors: Array = []
	for d: Dictionary in _doors:
		if d.has("after") and not d["open"]:
			continue   # a way nobody's found yet isn't on anybody's map
		var called := String(d.get("label", ""))
		if not d["built"] and not String(d.get("shut", "")).is_empty():
			called = String(d["shut"])
		var wanted := false
		for id: String in d.get("leads", []):
			wanted = wanted or _book.state_of(id) == Casebook.OPEN
		var at: Array = d["pos"]
		doors.append({"name": called, "at": Vector3(at[0], at[1], at[2]), "shut": not d["open"],
				"way": d.get("walk", false), "wanted": wanted})
	_panel.prompt("")
	_page.visible = false
	get_tree().paused = true
	Input.mouse_mode = Input.MOUSE_MODE_VISIBLE
	_map.begin({"title": _title, "where": _where, "floors": floors, "areas": areas, "doors": doors, "bounds": _bounds})
	return true


## What the map shows this moment: you, the hour, and everybody in the cell -- who they are, what
## they do, what they're at, and whether they're after you.
func _map_now() -> Dictionary:
	var foes := {}
	if _steel != null:
		for f: Dictionary in _steel.foes:
			foes[f["node"]] = f
	var walking := {}
	for w: Dictionary in _walkers:
		walking[int(w["i"])] = w
	var people: Array = []
	for i in _people.size():
		var p: Dictionary = _people[i]
		var who: Node3D = p["node"]
		if not is_instance_valid(who) or not who.is_inside_tree() or not who.visible:
			continue   # nor one of the hung who's still on his chain
		var tags: Dictionary = p["tags"]
		var f: Dictionary = foes.get(who, {})
		if not f.is_empty() and not f["awake"] and not f["dead"]:
			f = {}   # nobody's a foe on the map till they're up: it doesn't give away who's lying in wait
		var doing := "Stood about."
		if not f.is_empty():
			doing = "Down." if f["dead"] else "After you."
		elif p.get("seated", false):
			doing = "Sat."
		elif walking.has(i):
			doing = "Stood a while." if float(walking[i]["wait"]) > 0.0 else "Walking."
		var state := ""
		if f.is_empty() and _ward != null:
			var mark := Ward.key_of(_cell_key(), tags)
			var street := _ward.doing_line(mark)
			if not street.is_empty():
				doing = street
				state = _ward.state_line(mark)
		people.append({"name": _talk.name_of(tags), "job": String(tags.get("job", "")), "doing": doing, "state": state,
				"at": who.global_position, "foe": not f.is_empty(), "down": not f.is_empty() and f["dead"],
				"wanted": _book.wants(String(tags.get("who", "")))})
	return {"you": _player.global_position if _player != null else null, "heading": Hud.facing(_yaw),
			"hour": _hour, "people": people, "street": _ward.street_lines() if _ward != null else [],
			"list": _ward.street_list() if _ward != null else []}


## K: the sheet, with the world stopped under it. False if this isn't a moment for it.
func _open_sheet() -> bool:
	if _paper == null or _steel == null or _steel.down:
		return false
	if _front == null or _front.open or _player == null or _with >= 0 or _reading >= 0 or _page.open or _leaving \
			or (_ending != null and _ending.open) or _pack.open or _looting.open or _picking.open:
		return false
	if _steel.standing() > 0:
		_steel.say("NOT WITH SOMEBODY UP AND AFTER YOU.", 2.0)
		return true
	_paper.who = _who
	_panel.prompt("")
	_page.visible = false
	get_tree().paused = true
	Input.mouse_mode = Input.MOUSE_MODE_VISIBLE
	_paper.begin()
	return true


## E over a body or at a stash: the search page, with the world stopped under it. False if this
## isn't a moment for it.
func _open_search() -> bool:
	if _trade == null or _search == null or _steel == null or _steel.down:
		return false
	if _front == null or _front.open or _player == null or _with >= 0 or _reading >= 0 or _page.open or _leaving \
			or (_ending != null and _ending.open):
		return false
	if _steel.standing() > 0:
		_steel.say("NOT WITH SOMEBODY UP AND AFTER YOU.", 2.0)
		return true
	var cell := _cell_key()
	if _stash >= 0:
		var rec: Dictionary = _stashes[_stash]
		var k := _search.stash(cell, rec)
		if _lodging != null and _lodging.yours(String(rec.get("room", ""))):
			_search.unlock(k)   # your own room's box: you've the key off Venn
		if _search.locked(k):
			_picking.begin(k, String(rec["label"]))
		else:
			_looting.begin(k, String(rec["label"]), false)
			Hooks.on.opened.emit(cell, String(rec.get("name", "")))
	else:
		var f: Dictionary = _steel.foes[_body]
		var job := ""
		var i := int(f["i"])
		if i >= 0 and i < _people.size():
			job = String((_people[i]["tags"] as Dictionary).get("job", ""))
		_looting.begin(_search.body(cell, f, job), _called(String(f["call"])).capitalize(), true)
	_panel.prompt("")
	_page.visible = false
	get_tree().paused = true
	Input.mouse_mode = Input.MOUSE_MODE_VISIBLE
	return true


## Is the steel moving this one about just now? Nobody's put to bed in the middle of a fight.
func _in_a_fight(p: Dictionary) -> bool:
	if _steel == null:
		return false
	for f: Dictionary in _steel.foes:
		if f.get("node") == p["node"] and (f["awake"] or f["dead"] or int(f.get("floored", 0)) > 0):
			return true
	return false


## What the holds call this cell.
func _cell_key() -> String:
	return String(_steel.cell_name).get_file().get_basename() if _steel != null else ""


## Picked or forced: the lid's up, so the search page, with how it came up said on it.
func _on_lock_opened(k: String, line: String) -> void:
	for rec: Dictionary in _stashes:
		if _search.stash(_cell_key(), rec) == k:
			_looting.begin(k, String(rec["label"]), false, line)
			Hooks.on.opened.emit(_cell_key(), String(rec.get("name", "")))
			return
	_on_pack_closed()


## "A one-scar knife" as it reads after a verb: "a one-scar knife". A name stays a name.
func _called(call: String) -> String:
	if call.begins_with("A ") or call.begins_with("An ") or call.begins_with("The "):
		return call.substr(0, 1).to_lower() + call.substr(1)
	return call


## The stashes the raws put in this cell, each a look-box over the prop the cell already has
## there, the way a clue is.
func _build_stashes(cell: String) -> void:
	_stashes.clear()
	for d: Dictionary in _search.stashes(cell):
		var rec := d.duplicate()
		var box := BoxShape3D.new()
		var sz: Array = d.get("size", [0.8, 0.7, 0.8])
		box.size = Vector3(sz[0], sz[1], sz[2])
		var cs := CollisionShape3D.new()
		cs.shape = box
		var body := StaticBody3D.new()
		body.collision_layer = 4
		body.collision_mask = 0
		body.add_child(cs)
		body.position = Vector3(d["pos"][0], d["pos"][1] + box.size.y * 0.5, d["pos"][2])
		body.rotation.y = deg_to_rad(float(d.get("yaw", 0.0)))
		body.set_meta("stash", _stashes.size())
		add_child(body)
		rec["node"] = body
		_stashes.append(rec)


## The beds and lie-ups the raws put in this cell (content/raws/rest/beds.json), each a look-box
## over the bunk or the bedroll the cell already has there, the way a stash is.
func _build_beds(cell: String) -> void:
	_beds.clear()
	for d: Dictionary in _lying.beds(cell):
		var rec := d.duplicate()
		var box := BoxShape3D.new()
		var sz: Array = d.get("size", [1.0, 0.6, 2.0])
		box.size = Vector3(sz[0], sz[1], sz[2])
		var cs := CollisionShape3D.new()
		cs.shape = box
		var body := StaticBody3D.new()
		body.collision_layer = 4
		body.collision_mask = 0
		body.add_child(cs)
		body.position = Vector3(d["pos"][0], d["pos"][1] + box.size.y * 0.5, d["pos"][2])
		body.rotation.y = deg_to_rad(float(d.get("yaw", 0.0)))
		body.set_meta("bed", _beds.size())
		add_child(body)
		rec["node"] = body
		_beds.append(rec)


func _why_no_wait() -> String:
	if _steel == null or _player == null:
		return "Not now."
	if _ending != null:
		return "Not now."
	return Rest.refusal(_steel, _player.global_position, _player.is_on_floor())


## T: the wait page over the world, or off a bed of yours, the sleep page. False if this isn't a
## moment for a page at all; a moment that's only not safe gets the page with the reason on it.
func _open_wait(sleeping: bool) -> bool:
	if _steel == null or _steel.down:
		return false
	if _front == null or _front.open or _player == null or _with >= 0 or _reading >= 0 or _page.open or _leaving \
			or (_ending != null and _ending.open):
		return false
	var no := _why_no_wait()
	if sleeping and not no.is_empty():   # the bed's page has no room for a reason: say it where you stand
		_steel.say(no, 2.0)
		return true
	_thumb = get_viewport().get_texture().get_image()
	_front.ending = _ending != null
	_front.no_save = _why_no_save()
	_front.hour = _hour
	_front.no_wait = no
	_panel.prompt("")
	_page.visible = false
	get_tree().paused = true
	_front.open_wait(sleeping)
	return true


## E at a bed or a bedroll. A bed of yours is a night's sleep and its page; a bedroll or a basin is
## an hour or twenty minutes, there and then.
func _lie_down(i: int) -> void:
	var bed: Dictionary = _beds[i]
	if String(bed.get("kind", "")) == "bed":
		var no := Rest.whose(bed, _standing, _lodging)
		if not no.is_empty():
			_steel.say(no, 2.0)
			return
		_open_wait(true)
		return
	var got := Rest.lie(bed, _steel, _player.global_position)
	_steel.say(String(got["line"]), 3.0)
	if got["ok"]:
		_skip(int(got["seconds"]))
		_hud.told_hour()
		print("rest: %s, %d seconds, %d of %d health" % [bed["name"], int(got["seconds"]), _steel.hp, _steel.hp_max])


## Down on your haunches or back up (Ctrl). Half the pace, no sprint, feet you can barely hear, and
## the whole of the stealth verb: the street's eyes make you out a lot less (game/street.gd), and
## under the ward a crouched step isn't heard at all, only seen.
func _crouch(down: bool) -> void:
	if down == _crouched:
		return
	_crouched = down
	if _steel != null:
		_steel.crouched = down
		_steel.say("CROUCHED" if down else "UPRIGHT", 1.2)
	print("stealth: %s" % ("crouched" if down else "upright"))


## The noise your feet are making, on the sim's scale: still is silent, and the rest is
## stealth.hpp's walking, running and crouched walking.
func _noise_of(moving: bool, running: bool) -> int:
	if not moving or _stealth.size() < 3:
		return 0
	if _crouched:
		return _stealth[2]
	return _stealth[1] if running else _stealth[0]


## The light on you, 0..100, the way the sim weighs it: the sky at this hour (a quarter of it under
## a roof), and every lamp you're inside the reach of, as it's turned up now, falling off the sim's
## way, (1 - (d/R)^2)^2, the two put together so two lamps don't make 200. No walls in it -- the
## sim's own light doesn't cast shadows either.
func _light_on() -> int:
	if _steel == null or _steel.sim == null or _player == null:
		return 0
	var hour := _hour if _hour >= 0.0 else 12.0
	var lit: int = _steel.sim.call("sky_light", int(hour * 3600.0), 0 if _open_sky else 1)
	var at := _player.global_position + Vector3(0, 1.0, 0)
	for l: Array in _lamps:
		var lamp := l[0] as OmniLight3D
		if lamp == null or float(l[1]) <= 0.0:
			continue
		var r := lamp.omni_range
		var d := lamp.global_position.distance_to(at)
		if r <= 0.0 or d >= r:
			continue
		var k := 1.0 - (d * d) / (r * r)
		var g := int(100.0 * k * k * clampf(lamp.light_energy / float(l[1]), 0.0, 1.0))
		lit = clampi(lit + g - (lit * g) / 100, 0, 100)
	return lit


## The clock moves on `seconds` and the ward with it: the hour, the light, the craft clock the
## Watch cools on, so heat cools by what passed.
func _skip(seconds: int) -> void:
	_next_day(int((maxf(_hour, 0.0) + seconds / 3600.0) / 24.0))
	_hour = fposmod(_hour + seconds / 3600.0, 24.0)
	if _open_sky and _sun != null:
		_light(_hour)
	if _steel != null and _steel.craft != null:
		_steel.craft.now += seconds * Rest.STEPS
		_steel.craft.rest(seconds)
		if _ring != null:
			_ring.cool(int(_steel.craft.now / float(Rest.STEPS)))
	if _ward != null:
		_ward.run_to(_ward_now())
	_show_hours()


## Who's about at this hour. Somebody the cell gives `hours` is only there between them: the Gull's
## chambermaid by day, gone to bed at nine, and the master in the south-east room the other way about.
## Gone, they're not drawn, not in the way and nobody's eyes. Somebody with a `night` is in the
## cell either way: at their post by day, sat on the edge of their bed between its hours.
func _show_hours() -> void:
	_show_windows()
	var h := int(maxf(_hour, 0.0)) % 24
	for p: Dictionary in _people:
		var night: Dictionary = p.get("night", {})
		if not night.is_empty() and is_instance_valid(p["node"]) and not Tenant.gone(String((p["tags"] as Dictionary).get("who", ""))):
			var abed := Ward.about(h, int(night["hours"][0]), int(night["hours"][1]))
			if abed != bool(p.get("abed", false)) and not _in_a_fight(p):
				p["abed"] = abed
				var body: Node3D = p["node"]
				var day: Transform3D = p["day_at"]
				var at: Array = night["pos"]
				body.transform = Transform3D(Basis(Vector3.UP, deg_to_rad(float(night["yaw"]) + 180.0)).scaled(
						day.basis.get_scale()), Vector3(at[0], at[1], at[2])) if abed else day
				p["yaw"] = body.rotation.y
				p["seated"] = abed
				var clip := "sit" if abed else String(p["clip"])
				var ap: AnimationPlayer = p["ap"]
				if ap != null and ap.has_animation(clip):
					ap.play(clip)
		var span: Array = p.get("hours", [])
		var who: Node3D = p["node"]
		var taken := Tenant.gone(String((p["tags"] as Dictionary).get("who", "")))   # carried off: no hour has him
		if (span.size() != 2 and not taken) or not is_instance_valid(who):
			continue
		var on := not taken and Ward.about(h, int(span[0]), int(span[1]))
		who.visible = on
		for c in who.get_children():
			if c is StaticBody3D:
				(c as StaticBody3D).collision_layer = 2 if on else 0


## The calendar goes round: the omens and the homelands' gifts are there again, and the shelves
## fill back up off the day's deliveries.
func _next_day(days: int) -> void:
	if days <= 0:
		return
	_run["day"] = int(_run.get("day", 0)) + days
	if _steel != null and _steel.gifts != null:
		_steel.gifts.day = int(_run["day"])
	if _trade != null and _steel != null and _steel.sim != null:
		_steel.sim.call("restock", int(_run["day"]), 1)


## The street's clock: whole hours since the run's first midnight.
func _ward_now() -> int:
	return int(_run.get("day", 0)) * 24 + int(maxf(_hour, 0.0))


## A pick off the wait page, or the sleep page: checked again on the press, since somebody can come
## at you while the list is up. Sleep mends you whole and keeps a save; a wait doesn't.
func _pass_hours(hours: int, sleeping: bool) -> void:
	var no := _why_no_wait()
	if not no.is_empty():
		_front.note(no)
		return
	var to := Rest.target(_hour, hours)
	var seconds := Rest.seconds_to(_hour, to)
	_skip(seconds)
	_hour = float(to)   # on the hour, the hour the row said
	if _open_sky and _sun != null:
		_light(_hour)
	if sleeping:
		_steel.hp = _steel.hp_max
	_hud.told_hour()
	_resume()
	var line := Rest.woke(sleeping, to)
	_steel.say(line, 3.0)
	print("rest: %s, %d seconds%s" % [line, seconds, ", %d of %d health" % [_steel.hp, _steel.hp_max] if sleeping else ""])
	if sleeping and _why_no_save().is_empty():
		_save(Saves.AUTO)


func _on_pack_closed() -> void:
	_page.visible = true
	get_tree().paused = false
	Input.mouse_mode = Input.MOUSE_MODE_CAPTURED
	_focus = -2   # look again at what's in front of you: the floor may have something new on it


## E on a thing lying there. A thing to hold goes in the pack and in your hand (what you had stays
## in the pack); a ring goes on a finger; anything else goes in the pack. Too much on you and it
## stays where it is.
func _take_arm(k: int) -> void:
	var what := String(_steel.lying[k]["item"])
	if _trade == null or Ring.ID == what or _trade.info(what).is_empty():
		_steel.take(k)   # no pack in this cell, or a thing the raws haven't got: the old way
		return
	if not _trade.give(what):
		var l := _trade.weight()
		_steel.say("TOO MUCH ON YOU ALREADY. %d OF %d DRAMS." % [l.x, l.y], 2.6)
		Sound.play("UiTick")
		return
	if int(_trade.info(what)["slot"]) == Trade.Slot.HAND:
		_trade.wear(what)
		_steel.take(k, true)
	else:
		_steel.pick_up(k)
		_steel.say(_trade.name_of(what).to_upper(), 2.0)


## Something to hold, by its id: the kit's own piece where the kit has one for it (LOOKS, read out
## of licensed/kit/index.json), else a plain stick. It remembers how it was made, so a save or a
## cell it's left in can make it again.
func _arm_for(id: String) -> Node3D:
	if _kit_index == null:
		_kit_index = {}
		var text := FileAccess.get_file_as_string("res://licensed/kit/index.json")
		var doc: Variant = JSON.parse_string(text) if not text.is_empty() else null
		if doc is Dictionary:
			_kit_index = doc
	var look: Array = LOOKS.get(id, [])
	var prefabs: Dictionary = (_kit_index as Dictionary).get("prefabs", {})
	if not look.is_empty() and prefabs.has(look[0]):
		var cut: Array = look[1] if look.size() > 1 else []
		var parts: Array = []
		var recs := {}
		var kit_mats: Dictionary = (_kit_index as Dictionary).get("materials", {})
		for part: Dictionary in prefabs[look[0]].get("parts", []):
			var x: Array = part["x"]
			if not cut.is_empty():
				x = []
				for i in (part["x"] as Array).size():
					x.append(float(part["x"][i]) * float(cut[i % 3]))
			parts.append({"fbx": part["fbx"], "mesh": part["mesh"], "x": x, "mats": part.get("mats", [])})
			for m: Variant in part.get("mats", []):
				if m != null and kit_mats.has(m):
					recs[m] = kit_mats[m]
		return _held_from({"parts": parts, "mats": recs})
	if HANDS.has(id):
		var piece: Array = HANDS[id]
		return _arm_of([{"fbx": piece[0], "mesh": piece[1], "mats": [piece[2]],
				"x": [1.0, 0.0, 0.0, 0.0, 1.0, 0.0, 0.0, 0.0, 1.0, 0.0, 0.0, 0.0]}])
	return _plain_arm(id)


## A length of dark wood with a band of iron near the top: what's held when the kit has nothing
## for it. Long things are long.
func _plain_arm(id: String) -> Node3D:
	var arm := Node3D.new()
	arm.name = "Arm"
	var long := 0.42
	if _trade != null and not _trade.info(id).is_empty():
		long = clampf(0.25 + float(_trade.info(id)["drams"]) / 120.0, 0.25, 0.85)
	var shaft := BoxMesh.new()
	shaft.size = Vector3(0.035, long, 0.035)
	var wood := StandardMaterial3D.new()
	wood.albedo_color = Color(0.30, 0.21, 0.13)
	wood.roughness = 0.85
	var mi := MeshInstance3D.new()
	mi.mesh = shaft
	mi.material_override = wood
	mi.position.y = long * 0.5
	arm.add_child(mi)
	var band := BoxMesh.new()
	band.size = Vector3(0.05, 0.05, 0.05)
	var iron := StandardMaterial3D.new()
	iron.albedo_color = Color(0.28, 0.28, 0.30)
	iron.metallic = 0.8
	iron.roughness = 0.4
	var head := MeshInstance3D.new()
	head.mesh = band
	head.material_override = iron
	head.position.y = long * 0.85
	arm.add_child(head)
	arm.set_meta("made", {"plain": id})
	return arm


## R. The ring's page comes up over the world the way the pause page does. False if there's no
## ring on your hand, or this isn't a moment for it.
func _turn_ring() -> bool:
	if _ring == null or _street == null or not _steel.trinkets.has(Ring.ID) or _steel.down:
		return false
	if _front == null or _front.open or _player == null or _with >= 0 or _reading >= 0 or _page.open or _leaving \
			or (_ending != null and _ending.open):
		return false
	_panel.prompt("")
	_page.visible = false
	get_tree().paused = true
	_front.open_ring(_ring)
	return true


## --have=: one of the things the way here could have handed you. Gabri's ember, the ring off
## Merle's hand, or something to hold that the kit has a piece for.
func _have(thing: String) -> bool:
	if _steel.give(thing):
		return true
	if not HANDS.has(thing):
		return false
	var piece: Array = HANDS[thing]
	_steel.hold(thing, _arm_of([{"fbx": piece[0], "mesh": piece[1], "mats": [piece[2]],
			"x": [1.0, 0.0, 0.0, 0.0, 1.0, 0.0, 0.0, 0.0, 1.0, 0.0, 0.0, 0.0]}]))
	return true


# ---------------------------------------------------------------- paid passage (R14)
## The stand in this cell you're in hail of, nearest first, or -1. Nobody hires out to a man who's
## down, or with a cell that's not got a sim behind it.
func _stand_near() -> int:
	if _passage == null or _steel == null or _trade == null or _steel.down or _player == null:
		return -1
	var best := -1
	var near := Passage.HAIL
	for i: int in _passage.in_cell(_here.get_file().get_basename()):
		var at := String(_passage.stages[i]["at"])
		if not _places.has(at):
			continue
		var pos: Array = _places[at]["pos"]
		var d := Vector2(pos[0] - _player.global_position.x, pos[2] - _player.global_position.z).length()
		if d <= near:
			near = d
			best = i
	return best


## Why nobody here'll take you anywhere right now, before the stages are even asked about: the
## refusals that don't hang on where you're going (the old order's first three).
func _no_passage(from: int) -> Passage.No:
	var in_fight := not Rest.refusal(_steel, _player.global_position, _player.is_on_floor()).is_empty()
	var kin := _ring != null and _ring.kin()   # the boatmen and the carters won't carry the Watch (G4)
	return _passage.refusal(from, from, 0, Rest.UNDER.has(_here.get_file().get_basename()), in_fight, kin, true)


## E at a stand: the hand's page, every stage his boat or his dray goes to, with the fare and the
## hours, and why not where it's not.
func _open_passage() -> bool:
	if _front == null or _front.open or _player == null or _with >= 0 or _reading >= 0 or _page.open or _leaving \
			or (_ending != null and _ending.open) or _stand < 0:
		return false
	var from := _stand
	var st: Dictionary = _passage.stages[from]
	var mode := String(st["mode"])
	var flat := _no_passage(from)
	if flat != Passage.No.ALREADY_HERE:   # under the ward, a fight on, the Watch's face: he says so to you
		_steel.say(Passage.line(flat, mode), 2.0)
		return true
	_trade.add_coin(0)
	var been: Dictionary = _run.get("been", {})
	var rows: Array = []
	for to: int in _passage.onward(from):
		var q := _passage.quote(from, to)
		var there: Dictionary = _passage.stages[to]
		var no := _passage.refusal(from, to, _trade.coin, false, false, false, been.has(String(there["cell"])))
		var row := {"id": "stage", "stage": to, "text": String(there["place"]),
				"right": "%s, %s" % [Passage.fare_text(int(q["fare"])), Passage.hours_text(int(q["hours"]))]}
		if no != Passage.No.NONE:
			row["no"] = Passage.line(no, mode)
			row["detail"] = [row["no"]]
		rows.append(row)
	_thumb = get_viewport().get_texture().get_image()
	_front.ending = _ending != null
	_front.no_save = _why_no_save()
	_panel.prompt("")
	_stand = -1
	_page.visible = false
	get_tree().paused = true
	_front.open_passage("By boat" if mode == "boat" else "By cart", String(st["hand"]), rows, _trade.coin)
	return true


## The pick off the hand's page: asked again on the press, since things move. The fare comes out of
## the purse, the hours go by, and you're set down at the far stand.
func _take_passage(to: int) -> void:
	if _passage == null or _ending != null or _leaving:
		return
	var from := _stand_near()
	var been: Dictionary = _run.get("been", {})
	_trade.add_coin(0)
	var flat := _no_passage(from)
	var no := flat if flat != Passage.No.ALREADY_HERE and from >= 0 else _passage.refusal(from, to, _trade.coin,
			false, false, false, to >= 0 and to < _passage.stages.size() and been.has(String(_passage.stages[to].get("cell", ""))))
	var mode := String(_passage.stages[maxi(from, 0)]["mode"]) if from >= 0 else "boat"
	if no != Passage.No.NONE or not _passage.built(to):
		_steel.say(Passage.line(no if no != Passage.No.NONE else Passage.No.NOT_A_STAGE, mode), 2.0)
		return
	var q := _passage.quote(from, to)
	var there: Dictionary = _passage.stages[to]
	_trade.add_coin(-int(q["fare"]))
	_skip(int(q["hours"]) * 3600)
	print("passage: %s -> %s, %s, %s" % [_passage.stages[from]["id"], there["id"], Passage.fare_text(int(q["fare"])),
			Passage.hours_text(int(q["hours"]))])
	_leaving = true
	_panel.prompt("")
	var tw := create_tween()
	tw.tween_property(_shade, "color:a", 1.0, 0.6)
	await tw.finished
	_carry = _mine({"scene": "res://licensed/scenes/%s.json" % String(there["cell"]),
			"spawn": String(there.get("down", there["at"])), "talk": _talk, "book": _book, "run": _run})
	_carry["says"] = Passage.landed(mode, String(there["place"]), int(_hour))
	if _steel != null:
		_carry["steel"] = _steel.carried()
	get_tree().reload_current_scene()


func _resume() -> void:
	_front.shut()
	_page.visible = true
	get_tree().paused = false
	Input.mouse_mode = Input.MOUSE_MODE_CAPTURED


func _why_no_save() -> String:
	if _ending != null:
		return "Not now."
	if _steel != null and (_steel.down or _steel.standing() > 0):
		return "Not with somebody up and after you."
	return ""


func _on_front(what: String, arg: Variant) -> void:
	match what:
		"resume":
			_resume()
		"face":
			_resume()
			_street.turn(int(arg))
		"save":
			_front.saved(String(arg), _save(String(arg), _thumb))
		"wait", "sleep":
			_pass_hours(int(arg), what == "sleep")
		"passage":
			_resume()
			_take_passage(int(arg))
		"load":
			if not _load(String(arg)):
				_front.note("That one won't load.")
		"new":
			print("new: %s steps ashore" % String((arg as Dictionary).get("name", "somebody")))
			_carry = {"scene": _start_file(), "spawn": START[1], "who": arg}
			_leave()
		"title":
			_carry = {"title": true}
			_leave()
		"quit":
			get_tree().quit()


## A setting changed on the page. The volumes look after themselves; the day's length and the
## difficulty dial are ours.
func _on_setting(what: String, value: Variant) -> void:
	if what == "brightness":
		Saves.light(_env, _front.settings)
	if what == "view" and _player != null:
		_camera.fov = Saves.view(_front.settings)
	if (what == "subtitles" or what == "subtitle_size") and _street != null:
		_street.subtitles = int(_front.settings.get("subtitles", 1)) == 1
		_street.big = int(_front.settings.get("subtitle_size", 0)) == 1
	if what == "day" and not _args.has("day"):
		_day_min = maxi(1, int(value))
		print("day: a whole one is %d minutes now" % _day_min)
	if what == "dial" and not _args.has("dial") and _steel != null:
		_steel.set_dial(int(value))
		print("dial: %d" % _steel.dial)


## Off to whatever _carry says, with what's left of a drive.
func _leave() -> void:
	if not _script.is_empty():
		_carry["script"] = _script
	_leaving = true
	get_tree().paused = false
	get_tree().reload_current_scene()


## Everything a run is, into a slot: where you're stood, who you are, what's happened, what you've
## heard, the book, and what the fight has to remember.
func _save(slot: String, picture: Image = null) -> bool:
	var at := _player.global_position
	var room := _room_at(at)
	var d := {"cell": _here, "title": _title if not _title.is_empty() else _here.get_file().get_basename().replace("_", " "),
			"room": String(_rooms[room]["name"]) if room >= 0 else "", "spawn": String(_args.get("spawn", "")),
			"stand": [at.x, at.y, at.z, _yaw, _pitch], "who": _who, "run": _run, "played": _played,
			"hour": _hour,
			"talk": _talk.keep(), "book": _book.keep()}
	if _steel != null:
		d["steel"] = _steel.keep()
	if _ring != null:
		d["ring"] = _ring.keep()
	if _trade != null:
		d["trade"] = _trade.keep()
	if _search != null:
		d["search"] = _search.keep()
	if _ward != null:
		d["ward"] = _ward.keep()
	if _lodging != null:
		d["lodging"] = _lodging.keep()
	if _sheet != null:
		d["sheet"] = _sheet.keep()
	if _standing != null:
		d["standing"] = _standing.keep()
	d["parts"] = Saves.kept()
	var ok := Saves.write(slot, d, picture)
	print("save: slot %s, %s%s" % [slot, d["title"], "" if ok else " -- FAILED"])
	return ok


## A slot, back into the world: the cell it was saved in, built as the run had left it.
func _load(slot: String) -> bool:
	var d := Saves.read(slot)
	if d.is_empty() or not FileAccess.file_exists(String(d.get("cell", ""))):
		print("load: nothing to load in slot %s" % slot)
		return false
	var talk := Talk.new()
	talk.load_all()
	talk.take(d.get("talk", {}))
	var book := Casebook.new()
	book.load_all()
	book.take(d.get("book", {}))
	talk.book = book
	_carry = {"scene": d["cell"], "spawn": d.get("spawn", ""), "stand": d["stand"], "talk": talk, "book": book,
			"run": d.get("run", {}), "who": d.get("who", {}), "played": d.get("played", 0.0),
			"hour": float(d.get("hour", -1.0))}
	if d.has("steel"):
		_carry["steel"] = d["steel"]
	if d.get("ring") is Dictionary:
		_carry["ring"] = d["ring"]
	if d.get("trade") is Dictionary:
		_carry["trade"] = d["trade"]
	if d.get("search") is Dictionary:
		_carry["search"] = d["search"]
	if d.get("ward") is Dictionary:
		_carry["ward"] = d["ward"]
	if d.get("lodging") is Dictionary:
		_carry["lodging"] = d["lodging"]
	if d.get("sheet") is Dictionary:
		_carry["sheet"] = d["sheet"]
	if d.get("standing") is Dictionary:
		_carry["standing"] = d["standing"]
	if d.get("parts") is Dictionary:   # a save from before there were parts has none
		_carry["parts"] = d["parts"]
	print("load: slot %s, %s" % [slot, d.get("title", "")])
	_leave()
	return true


## The one the game keeps for you: a breath after you've come through a door, if nobody's at you.
func _autosave() -> void:
	await get_tree().create_timer(1.5, false).timeout   # a timer the pause page stops too
	if _leaving or _player == null or _front.open or not _why_no_save().is_empty():
		return
	_save(Saves.AUTO)


# ---------------------------------------------------------------- the law's way in (game/justice.gd)
## What the bench reads off the cell, and the four things it does to it.
func law() -> Dictionary:
	return {"trade": _trade, "standing": _standing, "sheet": _sheet, "steel": _steel, "cell": _cell_key(),
			"hour": maxf(_hour, 0.0), "day": int(_run.get("day", 0)), "who": _who, "open_sky": _open_sky}


func law_skip(seconds: int) -> void:
	_skip(seconds)


func law_move(file: String, spawn: String, says: String) -> void:
	_carry = _mine({"scene": file, "spawn": spawn, "talk": _talk, "book": _book, "run": _run})
	if _steel != null:
		_carry["steel"] = _steel.carried()
	if not says.is_empty():
		_carry["says"] = says
	_leave()


func law_load(slot: String) -> bool:
	return _load(slot)


func law_new() -> void:
	_carry = {"title": true, "page": "new"}
	_leave()
