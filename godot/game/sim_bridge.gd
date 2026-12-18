class_name SimBridge
extends RefCounted
## The C++ sim, when it's been built (tools/build_sim.ps1 puts it at bin/granadad_sim.dll).
## Everything that wants it asks here and gets null if it isn't there, so the game runs the same
## off a fresh clone -- people just walk by the script's own path finder (game/walk_grid.gd).

const LIB := "res://bin/granadad_sim.gdextension"
const ABI := 22

static var why := ""       # why open() said no, for the log
static var _tried := false


## A GranadadSim of your own, or null. Methods (all ints unless said):
##   load_map(size_x, size_y, size_z, forms: PackedByteArray) -> squares it will stand on, or -1
##   standable(x, y, z) -> 1 / 0
##   step_band(x, y, z, to_x, to_y) -> level, or -9999
##   find(x, y, z, to_x, to_y, to_z, salt) -> PackedInt32Array of x, y, z, ...
##   found() -> 1 / 0 for the last find, expansions() -> squares it opened
## The fight's (strike, draw, wind_*, rules ...) and the cast's (craft_*, cast, tune, cast_rules)
## are listed in the README under "The sim underneath"; game/steel.gd and game/craft.gd call them.
static func open() -> Object:
	if not ClassDB.class_exists(&"GranadadSim"):
		if _tried:
			return null
		_tried = true
		var cfg := ConfigFile.new()
		var at := LIB
		if cfg.load(at) != OK:   # a build keeps it on disk beside the game, not in the pack
			at = Talk.home().path_join("bin/granadad_sim.gdextension")
			if cfg.load(at) != OK:
				why = "no %s" % LIB
				return null
		var lib := ""
		for tag: String in cfg.get_section_keys("libraries"):
			var fits := true
			for part in tag.split("."):
				fits = fits and OS.has_feature(part)
			if fits:
				lib = cfg.get_value("libraries", tag)
				break
		if lib == "":
			why = "not built for this machine yet"
			return null
		if not FileAccess.file_exists(lib) and not FileAccess.file_exists(at.get_base_dir().path_join(lib.get_file())):
			why = "not built (tools/build_sim.ps1)"
			return null
		var status := GDExtensionManager.load_extension(at)
		if status != GDExtensionManager.LOAD_STATUS_OK \
				and status != GDExtensionManager.LOAD_STATUS_ALREADY_LOADED:
			why = "wouldn't load (status %d)" % status
			return null
		if not ClassDB.class_exists(&"GranadadSim"):
			why = "loaded, but it didn't register (older or newer Godot than it was built for)"
			return null
	var sim: Object = ClassDB.instantiate(&"GranadadSim")
	if sim == null:
		why = "couldn't make one"
		return null
	var abi := int(sim.call("abi"))
	if abi != ABI:
		why = "is ABI %d and the scripts want %d: rebuild it" % [abi, ABI]
		return null
	why = ""
	return sim
